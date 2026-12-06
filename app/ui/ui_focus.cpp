// ui_focus.cpp
// Focus: choose the duration (5-120 minutes), the timer starts and at the end you answer
// "how focused were you?". The exp is 1 per minute at 100%, multiplied by the answer
// (see gad_model_add_focus). The screen can be closed: the timer keeps going and the Home
// shows the time left. When it ends, the question opens by itself.
//
//   BEFORE                DURING                 END
//   Focus                 Focus                  Focus done
//      25 min                18:42               25 min. How focused were you?
//   [ -5 ]  [ +5 ]                               [ <10%  no exp ]
//                                                [ ~25%         ]  ... [ ~100% ]
//   [Start] [Close]       [Stop]  [Close]

#include "ui_common.h"
#include "ui_sprite.h"
#include "gad_ui.h"

#define MIN_MINUTES   5
#define MAX_MINUTES   120
#define STEP_MINUTES  5

static lv_obj_t   *s_ov;
static lv_obj_t   *s_body;            // content, rebuilt when the state changes
static lv_obj_t   *s_big;             // "25 min" or "18:42"
static lv_timer_t *s_timer;
static int         s_minutes = 25;
static int         s_shown = -1;      // state shown now

static void render(void);

static void on_close(lv_event_t *e) { (void)e; if (s_ov) lv_obj_delete_async(s_ov); }

static void on_deleted(lv_event_t *e)
{
    (void)e;
    if (s_timer) lv_timer_delete(s_timer);
    s_timer = NULL;
    s_ov = NULL;
    s_body = NULL;
    s_big = NULL;
}

static void on_minus(lv_event_t *e) { (void)e; if (s_minutes > MIN_MINUTES) s_minutes -= STEP_MINUTES; render(); }
static void on_plus(lv_event_t *e)  { (void)e; if (s_minutes < MAX_MINUTES) s_minutes += STEP_MINUTES; render(); }
static void on_start(lv_event_t *e) { (void)e; gad_app_focus_start(s_minutes); render(); }
static void on_stop(lv_event_t *e)  { (void)e; gad_app_focus_stop(); }

static void on_answer(lv_event_t *e)
{
    int percent = (int)(intptr_t)lv_event_get_user_data(e);
    uint32_t gained = gad_app_focus_answer(percent);
    char msg[32];
    if (gained == 0) lv_snprintf(msg, sizeof(msg), percent == 0 ? "No exp this time" : "Daily focus limit reached");
    else             lv_snprintf(msg, sizeof(msg), "+%u exp", (unsigned)((gained + 5) / 10));
    gad_ui_toast(msg);
    if (s_ov) lv_obj_delete_async(s_ov);
}

static lv_obj_t *text(const lv_font_t *font, lv_color_t color, const char *t, int32_t y)
{
    lv_obj_t *l = ui_label(s_body, font, color, t);
    lv_obj_set_width(l, UI_W);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    return l;
}

static void bottom_buttons(const char *left, lv_event_cb_t left_cb)
{
    lv_obj_t *a = ui_button(s_body, left, (UI_W - 10) / 2, 60, left_cb, NULL);
    lv_obj_align(a, LV_ALIGN_BOTTOM_LEFT, UI_PAD, -30);
    lv_obj_t *b = ui_button(s_body, "Close", (UI_W - 10) / 2, 60, on_close, NULL);
    lv_obj_align(b, LV_ALIGN_BOTTOM_RIGHT, -UI_PAD, -30);
}

static void update_countdown(void)
{
    int left = 0;
    if (s_big && gad_app_focus_state(&left) == GAD_FOCUS_RUNNING)
        lv_label_set_text_fmt(s_big, "%02d:%02d", left / 60, left % 60);
}

static void render(void)
{
    if (!s_ov) return;
    const ui_palette_t *p = ui_pal();
    gad_focus_state_t st = gad_app_focus_state(NULL);
    s_shown = st;
    lv_obj_clean(s_body);
    s_big = NULL;

    if (st == GAD_FOCUS_IDLE) {
        ui_title(s_body, "Focus");
        lv_obj_t *icon = ui_icon_create_big(s_body, UI_ICON_FOCUS, 2);
        lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 92);
        s_big = text(&pixelify_48, p->text, "", 182);
        lv_label_set_text_fmt(s_big, "%d min", s_minutes);
        lv_obj_t *minus = ui_button(s_body, "-5", 110, 56, on_minus, NULL);
        lv_obj_align(minus, LV_ALIGN_TOP_MID, -64, 256);
        lv_obj_t *plus = ui_button(s_body, "+5", 110, 56, on_plus, NULL);
        lv_obj_align(plus, LV_ALIGN_TOP_MID, 64, 256);
        lv_obj_t *info = text(&pixelify_24, p->dim, "", 336);
        lv_label_set_text_fmt(info, "Today: %u/%d min",
                              gad_app_state()->focus_min_today, GAD_FOCUS_MAX_MIN_PER_DAY);
        bottom_buttons("Start", on_start);
    } else if (st == GAD_FOCUS_RUNNING) {
        ui_title(s_body, "Focus");
        lv_obj_t *icon = ui_icon_create_big(s_body, UI_ICON_FOCUS, 2);
        lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 92);
        s_big = text(&pixelify_48, p->text, "", 182);
        text(&pixelify_24, p->dim, "Stay focused!\nThe timer keeps going\neven if you close this.", 262);
        update_countdown();
        bottom_buttons("Stop", on_stop);
    } else {
        int minutes = gad_app_focus_minutes();
        if (minutes == 0) {                       // stopped in the first minute: no question
            gad_app_focus_answer(0);
            gad_ui_toast("Too short to count");
            lv_obj_delete_async(s_ov);
            return;
        }
        lv_obj_t *t = ui_title(s_body, "");
        lv_label_set_text_fmt(t, "%d min done", minutes);
        text(&pixelify_24, p->dim, "How focused were you?", 72);

        static const char *LABELS[] = {"<10%  no exp", "~25%", "~50%", "~75%", "~100%"};
        static const int PERCENT[] = {0, 25, 50, 75, 100};
        for (int i = 0; i < 5; i++) {
            lv_obj_t *b = ui_button(s_body, LABELS[i], UI_W, 52, on_answer, (void *)(intptr_t)PERCENT[i]);
            lv_obj_align(b, LV_ALIGN_TOP_MID, 0, 110 + i * 60);
        }
    }
}

static void timer_cb(lv_timer_t *t)
{
    (void)t;
    if ((int)gad_app_focus_state(NULL) != s_shown) render();
    else update_countdown();
}

void ui_focus_open(void)
{
    if (s_ov) { render(); return; }
    s_ov = ui_overlay();
    lv_obj_add_event_cb(s_ov, on_deleted, LV_EVENT_DELETE, NULL);
    s_body = ui_plain(s_ov);
    lv_obj_set_size(s_body, GAD_SCREEN_W, GAD_SCREEN_H);
    s_timer = lv_timer_create(timer_cb, 500, NULL);
    render();
}

// Called by gad_app when the timer ends (or Stop is pressed): opens the question
void gad_ui_focus_finished(void) { ui_focus_open(); }
