// swipe.h
// Smooth swipe: while scrolling from one page to another nothing is redrawn. For each page
// there is a snapshot in PSRAM: the snapshots move, then we go back to the real page.
// - the snapshot of the open page updates by itself: every piece sent to the screen is copied into it
// - those of the nearby pages are redone while idle, when they are old
// - the dots are not in the snapshots: they are drawn on top and stay still
// The points in the snapshots already have their bytes in the order the screen wants.
// Included only by gad.ino (uses its variables).
#pragma once

// Sending to the screen runs on the other core: meanwhile LVGL draws the next strip
typedef struct {
    lv_display_t *disp;                             // NULL: swipe frame, already ready
    lv_area_t     area;
    uint8_t      *px;
    int8_t        page;                             // snapshot to update (-1 none)
    int8_t        buf;                              // which strip (only during the swipe)
} flush_job_t;
static QueueHandle_t s_flush_q;
static uint8_t      *s_buf[2];                      // the two drawing strips
static volatile bool s_buf_busy[2];
static int           s_flush_pending = 0;           // unfinished sends

static void flush_send(const flush_job_t *j)
{
    if (!j->disp) s_buf_busy[j->buf] = true;
    __atomic_add_fetch(&s_flush_pending, 1, __ATOMIC_SEQ_CST);
    xQueueSend(s_flush_q, j, portMAX_DELAY);
}

// Call before any other screen command
static void flush_wait(void) { while (__atomic_load_n(&s_flush_pending, __ATOMIC_SEQ_CST) > 0) taskYIELD(); }

extern "C" lv_result_t lv_obj_scroll_by_raw(lv_obj_t *obj, int32_t x, int32_t y);

#define SHOT_MAX     5
#define SHOT_W       GAD_SCREEN_W
#define SHOT_H       GAD_SCREEN_H
#define SHOT_BYTES   (SHOT_W * SHOT_H * 2)
#define SHOT_OLD_MS  20000u                     // an older snapshot is redone
#define DOTS_Y1      476                        // dots band: updated only with a full snapshot
#define DOTS_Y2      496

static uint16_t *s_shot[SHOT_MAX];
static bool      s_shot_ok[SHOT_MAX];
static uint32_t  s_shot_ms[SHOT_MAX];
static lv_obj_t *s_tv = NULL;                   // the tileview with the pages
static int       s_pages = 0;
static bool      s_swiping = false;
static bool      s_capturing = false;
static int       s_capture_page = -1;           // >= 0: LVGL draws into the snapshot, not on the screen
static int32_t   s_swipe_x = -100000;           // last position sent
static bool      s_shots_stale = false;

static uint32_t s_swipe_frames, s_swipe_us, s_swipe_max;   // measurement

static void shot_copy(int page, const lv_area_t *a, const uint16_t *px, bool whole)
{
    const int32_t w = lv_area_get_width(a);
    for (int32_t y = a->y1; y <= a->y2; y++, px += w) {
        if (y < 0 || y >= SHOT_H || (!whole && y >= DOTS_Y1 && y < DOTS_Y2)) continue;
        memcpy(s_shot[page] + y * SHOT_W + a->x1, px, (size_t)w * 2);
    }
}

// Page still on the screen (-1 if scrolling or there is a window on top)
static int swipe_still_page(void)
{
    if (!s_tv || s_swiping || lv_obj_get_child_count(lv_layer_top()) > 0) return -1;
    const int32_t x = lv_obj_get_scroll_x(s_tv);
    if (x < 0 || x % SHOT_W) return -1;
    const int p = (int)(x / SHOT_W);
    return p < s_pages ? p : -1;
}

// Called at the first movement. Only from a scroll event: no LVGL drawing here
static void swipe_start(void)
{
    const int32_t x = lv_obj_get_scroll_x(s_tv);
    const int a = (int)(x < 0 ? 0 : x / SHOT_W);
    for (int k = a; k <= a + 1; k++)
        if (k < s_pages && !s_shot_ok[k]) return;               // a snapshot is missing: draw as before
    flush_wait();
    s_swiping = true;
    s_swipe_x = -100000;
    s_swipe_frames = s_swipe_us = s_swipe_max = 0;
    lv_display_enable_invalidation(lv_display_get_default(), false);
}

static void swipe_stop(void)
{
    if (!s_swiping) return;
    flush_wait();
    s_swiping = false;
    lv_display_enable_invalidation(lv_display_get_default(), true);
    lv_obj_invalidate(lv_screen_active());
    if (s_swipe_frames)
        Serial.printf("Swipe: %u frames, average %u us, worst %u us\n", (unsigned)s_swipe_frames,
                      (unsigned)(s_swipe_us / s_swipe_frames), (unsigned)s_swipe_max);
}

static void swipe_scroll_cb(lv_event_t *e)
{
    if (lv_event_get_target(e) != (void *)s_tv || s_capturing || s_swiping) return;
    if (lv_obj_get_child_count(lv_layer_top()) > 0) return;
    swipe_start();
}

static void swipe_delete_cb(lv_event_t *e)
{
    if (lv_event_get_target(e) != (void *)s_tv) return;
    swipe_stop();
    s_tv = NULL;
}

// Finds the pages (after a rebuild they are new objects)
static void swipe_attach(void)
{
    if (s_tv) return;
    lv_obj_t *tv = lv_obj_get_child(lv_screen_active(), 0);
    if (!tv || !lv_obj_check_type(tv, &lv_tileview_class)) return;
    s_pages = (int)lv_obj_get_child_count(tv);
    if (s_pages > SHOT_MAX) return;
    for (int i = 0; i < s_pages; i++) {
        s_shot_ok[i] = false;
        if (!s_shot[i]) s_shot[i] = (uint16_t *)heap_caps_malloc(SHOT_BYTES, MALLOC_CAP_SPIRAM);
        if (!s_shot[i]) return;                                  // without memory we stay as before
    }
    s_tv = tv;
    lv_obj_add_event_cb(tv, swipe_scroll_cb, LV_EVENT_SCROLL, NULL);
    lv_obj_add_event_cb(tv, swipe_delete_cb, LV_EVENT_DELETE, NULL);
}

// Takes a snapshot of a page without showing it: moves the pages, draws into the snapshot, puts them back
static void swipe_capture(int page)
{
    lv_display_t *disp = lv_display_get_default();
    lv_obj_t *dots = lv_obj_get_child(lv_screen_active(), 1);
    const bool dots_on = dots && !lv_obj_has_flag(dots, LV_OBJ_FLAG_HIDDEN);
    lv_refr_now(NULL);
    flush_wait();
    const int32_t dx = lv_obj_get_scroll_x(s_tv) - page * SHOT_W;
    s_capturing = true;
    lv_display_enable_invalidation(disp, false);
    if (dots_on) lv_obj_add_flag(dots, LV_OBJ_FLAG_HIDDEN);
    lv_obj_scroll_by_raw(s_tv, dx, 0);
    lv_display_enable_invalidation(disp, true);
    lv_obj_invalidate(lv_screen_active());
    s_capture_page = page;
    lv_refr_now(NULL);
    s_capture_page = -1;
    lv_display_enable_invalidation(disp, false);
    lv_obj_scroll_by_raw(s_tv, -dx, 0);
    if (dots_on) lv_obj_remove_flag(dots, LV_OBJ_FLAG_HIDDEN);
    lv_obj_update_layout(lv_screen_active());
    lv_display_enable_invalidation(disp, true);
    s_capturing = false;
    s_shot_ok[page] = true;
    s_shot_ms[page] = millis();
}

static inline uint16_t screen_color(lv_color_t col)
{
    const uint16_t c = lv_color_to_u16(col);
    return (uint16_t)((c << 8) | (c >> 8));
}

// Sends the two snapshots to the screen, shifted by x
static void swipe_frame(int32_t x)
{
    const uint32_t t = micros();
    const uint16_t empty = screen_color(ui_pal()->bg);
    const int32_t page = x >= 0 ? x / SHOT_W : -1;
    const int32_t off = x - page * SHOT_W;
    const uint16_t *left  = page >= 0 && page < s_pages ? s_shot[page] : NULL;
    const uint16_t *right = page + 1 < s_pages ? s_shot[page + 1] : NULL;
    lv_obj_t *dots = lv_obj_get_child(lv_screen_active(), 1);
    const bool dots_on = dots && !lv_obj_has_flag(dots, LV_OBJ_FLAG_HIDDEN);
    int b = 0;
    for (int32_t y0 = 0; y0 < SHOT_H; y0 += DRAW_LINES, b ^= 1) {
        while (s_buf_busy[b]) taskYIELD();
        const int32_t y1 = LV_MIN(y0 + DRAW_LINES, SHOT_H);
        uint16_t *o = (uint16_t *)s_buf[b];
        for (int32_t y = y0; y < y1; y++, o += SHOT_W) {
            const int32_t n = SHOT_W - off;
            if (left) memcpy(o, left + y * SHOT_W + off, (size_t)n * 2);
            else for (int32_t i = 0; i < n; i++) o[i] = empty;
            if (!off) continue;
            if (right) memcpy(o + n, right + y * SHOT_W, (size_t)off * 2);
            else for (int32_t i = n; i < SHOT_W; i++) o[i] = empty;
        }
        if (dots_on && y1 > DOTS_Y1) {
            for (uint32_t i = 0; i < lv_obj_get_child_count(dots); i++) {
                lv_obj_t *d = lv_obj_get_child(dots, i);
                lv_area_t a;
                lv_obj_get_coords(d, &a);
                const uint16_t k = screen_color(lv_obj_get_style_bg_color(d, LV_PART_MAIN));
                for (int32_t y = LV_MAX(a.y1, y0); y <= a.y2 && y < y1; y++)
                    for (int32_t xx = LV_MAX(a.x1, 0); xx <= a.x2 && xx < SHOT_W; xx++)
                        ((uint16_t *)s_buf[b])[(y - y0) * SHOT_W + xx] = k;
            }
        }
        flush_job_t j = { NULL, { 0, y0, SHOT_W - 1, y1 - 1 }, s_buf[b], -1, (int8_t)b };
        flush_send(&j);
    }
    s_swipe_x = x;
    const uint32_t took = micros() - t;
    s_swipe_frames++;
    s_swipe_us += took;
    if (took > s_swipe_max) s_swipe_max = took;
}

// Call every loop, after lv_timer_handler
static void swipe_poll(bool screen_off)
{
    swipe_attach();
    if (!s_tv) return;
    if (screen_off) { s_shots_stale = true; return; }
    if (s_swiping) {
        if (!lv_obj_is_scrolling(s_tv)) { swipe_stop(); return; }
        const int32_t x = lv_obj_get_scroll_x(s_tv);
        if (x != s_swipe_x) swipe_frame(x);
        return;
    }
    const int p = swipe_still_page();
    if (p < 0 || lv_obj_is_scrolling(s_tv)) return;
    if (s_shots_stale) {                                        // screen just turned back on: old snapshots
        s_shots_stale = false;
        for (int i = 0; i < s_pages; i++) s_shot_ms[i] = millis() - SHOT_OLD_MS;
    }
    if (lv_display_get_inactive_time(NULL) < 250) return;       // never while touching
    const int order[3] = { p, p + 1, p - 1 };
    for (int i = 0; i < 3; i++) {
        const int k = order[i];
        if (k < 0 || k >= s_pages) continue;
        if (s_shot_ok[k] && (k == p || millis() - s_shot_ms[k] < SHOT_OLD_MS)) continue;
        swipe_capture(k);
        return;                                                 // one snapshot per loop
    }
}
