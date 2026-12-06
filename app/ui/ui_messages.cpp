// ui_messages.cpp
// Messages: gestures from a fixed list (FR-13), only on paired devices.
// One row per gesture, with its pixel-art icon; below, the sending confirmation.
// December 17 lives here too (FR-15, FR-17): the partner's letter, or the party if there is none.

#include "ui_common.h"
#include "ui_sprite.h"
#include "gad_character.h"
#include "gad_ui.h"
#include "sprites/sprite_icons.h"

// At most 5 choices per screen (PRD UX principles)
static const char *GESTURES[] = {"Heart", "Miss you", "Love you", "Hug", "Good night"};
static const int   G_ICONS[]  = {UI_ICON_HEART, UI_ICON_TEAR, UI_ICON_LETTER, UI_ICON_HUG, UI_ICON_MOON};
#define GESTURE_COUNT 5
#define ROW_H         58
#define ROW_GAP       8

#define PAPER         lv_color_hex(0xF4E3C1)
#define PAPER_DARK    lv_color_hex(0xDFC79B)
#define INK           lv_color_hex(0x4A3420)

static lv_obj_t *s_status, *s_sub, *s_letter_row, *s_rows[GESTURE_COUNT];
static bool      s_letter_shown;                 // there is the "Read your letter" row (only on December 17)

static void on_gesture(lv_event_t *e)
{
    int g = (int)(intptr_t)lv_event_get_user_data(e);
    gad_app_send_gesture(g);
    // With the extra row below there is no room: the confirmation replaces the subtitle
    lv_obj_t *l = s_letter_shown ? s_sub : s_status;
    lv_obj_set_style_text_color(l, ui_pal()->accent, 0);
    lv_label_set_text_fmt(l, "Sent: %s", GESTURES[g]);
}

// ---------------------------------------------------------------------------
// December 17: sealed letter -> opened letter, or just the party
// ---------------------------------------------------------------------------
enum { DAY_CLOSED, DAY_SEALED, DAY_OPEN, DAY_PARTY };
static lv_obj_t *s_day_ov = NULL;
static int       s_day_view = DAY_CLOSED;
static uint32_t  s_day_ms;                       // when it appeared: earlier taps do not count

static void day_show(int view);

static uint32_t today(void)
{
    const gad_datetime_t t = gad_app_datetime();
    return (uint32_t)t.year * 10000u + (uint32_t)t.month * 100u + (uint32_t)t.day;
}

static void rect(lv_layer_t *layer, uint32_t color, int32_t x, int32_t y, int32_t w, int32_t h)
{
    const lv_area_t *clip = &layer->_clip_area;
    if (x > clip->x2 || y > clip->y2 || x + w <= clip->x1 || y + h <= clip->y1) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_hex(color);
    const lv_area_t a = { x, y, x + w - 1, y + h - 1 };
    lv_draw_rect(layer, &d, &a);
}

// Sunset sky in bands, with checkered edges
static void draw_sunset(lv_layer_t *layer, int32_t height)
{
    static const uint32_t C[8] = { 0x2A1F4E, 0x43286A, 0x63357E, 0x8A4587, 0xB25A86, 0xD87880, 0xF09B78, 0xFBC27E };
    for (int i = 0; i < 8; i++) {
        const int32_t y0 = height * i / 8, y1 = height * (i + 1) / 8;
        rect(layer, C[i], 0, y0, GAD_SCREEN_W, y1 - y0);
        for (int32_t x = 0; i && x < GAD_SCREEN_W; x += 12) rect(layer, C[i], x, y0 - 6, 6, 6);
    }
}

static void draw_stars(lv_layer_t *layer)
{
    static const uint32_t C[3] = { 0x26325F, 0x3B4C8C, 0x8FA0DC };
    uint32_t r = 4;
    for (int i = 0; i < 46; i++) {
        r = r * 1103515245u + 12345u;
        const int32_t x = (int32_t)((r >> 16) % (GAD_SCREEN_W / 3)) * 3;
        r = r * 1103515245u + 12345u;
        const int32_t y = (int32_t)((r >> 16) % (GAD_SCREEN_H / 3)) * 3;
        r = r * 1103515245u + 12345u;
        rect(layer, C[(r >> 16) % 3], x, y, 3, 3);
    }
}

// 40x26 envelope with the heart seal, each pixel is a K x K square
static void draw_envelope(lv_layer_t *layer, int32_t ox, int32_t oy)
{
    enum { K = 8 };
    static const char *const HEART[6] = { " XX XX ", "XXXXXXX", "XXXXXXX", " XXXXX ", "  XXX  ", "   X   " };
    const uint32_t paper = 0xF4E3C1, shade = 0xDFC79B, red = 0xE2474B, red_dark = 0xA82C38, light = 0xFFD9D4;
    // corners (a, b) - (c, d) included, in envelope pixels
    auto p = [&](int a, int b, int c, int d, uint32_t col) {
        rect(layer, col, ox + a * K, oy + b * K, (c - a + 1) * K, (d - b + 1) * K);
    };
    p(1, 0, 38, 25, 0x000000);
    p(0, 1, 39, 24, 0x000000);
    p(1, 1, 38, 24, paper);
    for (int i = 0; i < 13; i++) {                                   // flap
        const int s = i + i / 2;
        p(1 + s, 1 + i, 2 + s, 1 + i, shade);
        p(37 - s, 1 + i, 38 - s, 1 + i, shade);
    }
    for (int i = 0; i < 8; i++) {                                    // folds below
        const int s = i + i / 2;
        p(2 + s, 23 - i, 2 + s, 23 - i, shade);
        p(37 - s, 23 - i, 37 - s, 23 - i, shade);
    }
    p(1, 24, 38, 24, shade);
    const int x = 15, y = 8;                                         // seal
    p(x + 2, y, x + 7, y + 9, 0x000000);
    p(x, y + 2, x + 9, y + 7, 0x000000);
    p(x + 1, y + 1, x + 8, y + 8, 0x000000);
    p(x + 2, y + 1, x + 7, y + 8, red);
    p(x + 1, y + 2, x + 8, y + 7, red);
    p(x + 2, y + 8, x + 7, y + 8, red_dark);
    p(x + 8, y + 3, x + 8, y + 7, red_dark);
    for (int j = 0; j < 6; j++)
        for (int i = 0; i < 7; i++)
            if (HEART[j][i] == 'X') p(x + 1 + i, y + 2 + j, x + 1 + i, y + 2 + j, light);
}

static void day_draw(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    const int view = (int)(intptr_t)lv_event_get_user_data(e);
    if (view == DAY_SEALED) {
        draw_stars(layer);
        draw_envelope(layer, 45, 152);
    } else {
        draw_sunset(layer, view == DAY_OPEN ? 176 : 410);
    }
}

static void day_close(void)
{
    if (s_day_ov) lv_obj_delete_async(s_day_ov);
    s_day_ov = NULL;
    s_day_view = DAY_CLOSED;
}

static void on_open(lv_event_t *e)
{
    (void)e;
    if (s_day_view != DAY_SEALED || lv_tick_elaps(s_day_ms) < 600) return;
    gad_platform_set_seen(GAD_SEEN_LETTER, today());
    day_show(DAY_OPEN);
}

static void on_close(lv_event_t *e)
{
    (void)e;
    if (lv_tick_elaps(s_day_ms) < 600) return;
    if (s_day_view == DAY_PARTY) gad_platform_set_seen(GAD_SEEN_PARTY, today());
    day_close();
    gad_ui_refresh();                            // "Read your letter" appears in Messages
}

static void on_read(lv_event_t *e)
{
    (void)e;
    if (s_day_view == DAY_CLOSED) day_show(DAY_OPEN);
}

static void heart(lv_obj_t *ov, int32_t x, int32_t y, int scale)
{
    static const ui_sprite_t ICONS = UI_SPRITE(ICONS);
    static lv_image_dsc_t img[6];                // 2, 4 and 5 times: small, they stay in memory
    if (!img[scale].data) ui_sprite_build(&ICONS, UI_ICON_HEART, scale, &img[scale]);
    lv_obj_t *o = lv_image_create(ov);
    lv_image_set_src(o, &img[scale]);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(o, x, y);
}

// x, y: top left corner of the drawing (the container is bigger: jump and umbrella)
static void character(lv_obj_t *ov, int kind, int scale, int32_t x, int32_t y)
{
    gad_character_t *c = gad_character_create_as(ov, kind, GAD_FACE_HAPPY, UI_TINT_DAY, false, scale);
    gad_character_no_umbrella(c);
    lv_obj_set_pos(gad_character_obj(c), x - 9 * scale, y - 17 * scale - 10);
}

// The two of us; if the partner's character is not known yet, only your own
static void couple(lv_obj_t *ov, int scale, int32_t margin, int32_t y)
{
    const int32_t w = 24 * scale;
    const int partner = gad_platform_partner_kind();
    const bool alone = partner < 0;
    character(ov, gad_app_state()->character, scale, alone ? (GAD_SCREEN_W - w) / 2 : margin, y);
    if (!alone) character(ov, partner, scale, GAD_SCREEN_W - margin - w, y);
}

static void day_label(lv_obj_t *ov, const lv_font_t *font, lv_color_t color, int32_t y, const char *text)
{
    lv_obj_align(ui_label(ov, font, color, text), LV_ALIGN_TOP_MID, 0, y);
}

static void day_show(int view)
{
    const ui_palette_t *p = ui_pal();
    char years[24];
    lv_snprintf(years, sizeof(years), "%d years together", (int)(today() / 10000u) - GAD_TOGETHER_YEAR);
    day_close();
    s_day_view = view;
    s_day_ms = lv_tick_get();
    lv_obj_t *ov = s_day_ov = ui_overlay();
    lv_obj_add_event_cb(ov, day_draw, LV_EVENT_DRAW_MAIN, (void *)(intptr_t)view);

    if (view == DAY_SEALED) {
        day_label(ov, &pixelify_32, p->text, 42, "December 17");
        day_label(ov, &pixelify_24, p->dim, 88, "A letter for you");
        day_label(ov, &pixelify_24, p->happy, 414, "Tap to open");
        lv_obj_add_event_cb(ov, on_open, LV_EVENT_CLICKED, NULL);
        return;
    }

    const bool alone = gad_platform_partner_kind() < 0;
    if (view == DAY_OPEN) {
        couple(ov, 5, 60, 52);
        if (alone) heart(ov, GAD_SCREEN_W / 2 + 66, 88, 4);
        else       heart(ov, GAD_SCREEN_W / 2 - 24, 92, 4);
        day_label(ov, &pixelify_32, p->text, 14, years);

        lv_obj_t *paper = ui_card(ov);
        lv_obj_set_pos(paper, UI_PAD, 176);
        lv_obj_set_size(paper, UI_W, 236);
        lv_obj_set_style_bg_color(paper, PAPER, 0);
        // The text scrolls in an inner box: this way it does not cover the edge of the sheet
        lv_obj_t *page = ui_plain(paper);
        lv_obj_set_size(page, UI_W - 2 * UI_PX - 17 - 7, 236 - 2 * UI_PX - 2 * 9);
        lv_obj_set_pos(page, 17, 9);
        lv_obj_set_style_pad_right(page, 10, 0);
        lv_obj_add_flag(page, LV_OBJ_FLAG_CLICKABLE);                // needed to drag the text
        lv_obj_add_flag(page, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_remove_flag(page, LV_OBJ_FLAG_SCROLL_ELASTIC);
        lv_obj_set_scroll_dir(page, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(page, LV_SCROLLBAR_MODE_AUTO);
        lv_obj_set_style_width(page, 4, LV_PART_SCROLLBAR);
        lv_obj_set_style_bg_color(page, PAPER_DARK, LV_PART_SCROLLBAR);
        lv_obj_set_style_bg_opa(page, LV_OPA_COVER, LV_PART_SCROLLBAR);
        char text[GAD_LETTER_LEN];
        gad_platform_letter_text(text, sizeof(text));
        lv_obj_t *l = ui_label(page, &pixelify_24, INK, text);
        lv_obj_set_width(l, lv_pct(100));
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_line_space(l, 7, 0);
    } else {
        couple(ov, 7, 28, 190);
        static const int16_t H[4][3] = { { 56, 138, 2 }, { 330, 146, 2 }, { 118, 168, 2 }, { 270, 172, 2 } };
        heart(ov, GAD_SCREEN_W / 2 - 30, alone ? 120 : 150, 5);
        for (const int16_t *h : H) heart(ov, h[0], h[1], h[2]);
        day_label(ov, &pixelify_32, p->text, 42, years);
        day_label(ov, &pixelify_24, lv_color_hex(0xFFE3C2), 88, "December 17, 2020");
    }
    lv_obj_align(ui_button(ov, "Close", UI_W, 60, on_close, NULL), LV_ALIGN_BOTTOM_MID, 0, -16);
}

void gad_ui_day_poll(void)
{
    const gad_day_t day = !gad_app_state()->paired ? GAD_DAY_NONE
        : gad_day_today(today(), gad_platform_letter_year(), gad_platform_seen(GAD_SEEN_LETTER),
                        gad_platform_seen(GAD_SEEN_PARTY));
    // Closed by itself: day over, letter removed, or letter arrived during the party
    if ((s_day_view == DAY_SEALED && day != GAD_DAY_LETTER) || (s_day_view == DAY_PARTY && day != GAD_DAY_PARTY))
        day_close();
    if (s_day_view != DAY_CLOSED || day == GAD_DAY_NONE) return;
    day_show(day == GAD_DAY_LETTER ? DAY_SEALED : DAY_PARTY);
}

bool gad_ui_day_showing(void) { return s_day_view == DAY_OPEN || s_day_view == DAY_PARTY; }

// ---------------------------------------------------------------------------
// Messages screen
// ---------------------------------------------------------------------------
// With the letter row the gestures are a bit narrower
static void layout(bool letter)
{
    s_letter_shown = letter;
    for (int i = 0; i < GESTURE_COUNT; i++) {
        lv_obj_set_height(s_rows[i], letter ? 54 : ROW_H);
        lv_obj_align(s_rows[i], LV_ALIGN_TOP_MID, 0, letter ? 164 + i * 60 : 102 + i * (ROW_H + ROW_GAP));
    }
    lv_label_set_text(s_status, "");
    lv_label_set_text(s_sub, "Send to your partner");
    lv_obj_set_style_text_color(s_sub, ui_pal()->dim, 0);
    if (letter) lv_obj_remove_flag(s_letter_row, LV_OBJ_FLAG_HIDDEN);
    else        lv_obj_add_flag(s_letter_row, LV_OBJ_FLAG_HIDDEN);
}

static lv_obj_t *row(lv_obj_t *tile, int icon, const char *text, lv_color_t color)
{
    lv_obj_t *b = ui_card(tile);
    lv_obj_set_size(b, UI_W, ROW_H);
    lv_obj_set_style_pad_hor(b, 12, 0);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(b, ui_pal()->track, LV_STATE_PRESSED);
    lv_obj_t *ic = ui_icon_create(b, icon);
    lv_obj_align(ic, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *l = ui_label(b, &pixelify_24, color, text);
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 12 * UI_ICON_SCALE + 14, 0);
    return b;
}

void ui_messages_create(lv_obj_t *tile)
{
    const ui_palette_t *p = ui_pal();
    ui_title(tile, "Messages");
    s_sub = ui_label(tile, &pixelify_24, p->dim, "");
    lv_obj_align(s_sub, LV_ALIGN_TOP_MID, 0, 64);

    for (int i = 0; i < GESTURE_COUNT; i++) {
        s_rows[i] = row(tile, G_ICONS[i], GESTURES[i], p->text);
        lv_obj_add_event_cb(s_rows[i], on_gesture, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    }
    s_letter_row = row(tile, UI_ICON_LETTER, "Read your letter", INK);
    lv_obj_set_style_bg_color(s_letter_row, PAPER, 0);
    lv_obj_set_style_bg_color(s_letter_row, PAPER_DARK, LV_STATE_PRESSED);
    lv_obj_align(s_letter_row, LV_ALIGN_TOP_MID, 0, 98);
    lv_obj_add_event_cb(s_letter_row, on_read, LV_EVENT_CLICKED, NULL);

    s_status = ui_label(tile, &pixelify_24, p->accent, "");
    lv_obj_align(s_status, LV_ALIGN_TOP_MID, 0, 102 + GESTURE_COUNT * (ROW_H + ROW_GAP) + 4);
    layout(false);
}

void ui_messages_refresh(void)
{
    const bool letter = gad_day_can_reread(today(), gad_platform_letter_year(), gad_platform_seen(GAD_SEEN_LETTER));
    if (letter != s_letter_shown) layout(letter);
}
