// gad_ui.cpp
// The screen container: an LVGL "tileview", that is pages
// side by side horizontally that you scroll with your finger. Below, the dots
// show which page you are on.

#include "gad_ui.h"
#include "ui_common.h"
#include "ui_sprite.h"

#define MAX_TILES 5

static lv_obj_t *s_tileview;
static lv_obj_t *s_dots_box;
static lv_obj_t *s_dots[MAX_TILES];
static int       s_tile_count;
static int       s_current = 0;            // current page, kept if rebuilt
static void    (*s_refresh[MAX_TILES])(void);

static void update_dots(void)
{
    const ui_palette_t *p = ui_pal();
    for (int i = 0; i < s_tile_count; i++) {
        bool on = (i == s_current);
        lv_obj_set_width(s_dots[i], on ? 6 * UI_PX : 3 * UI_PX);   // square dots, in pixels
        lv_obj_set_style_bg_color(s_dots[i], on ? p->text : p->dim, 0);
    }
}

static void on_tile_changed(lv_event_t *e)
{
    (void)e;
    lv_obj_t *tile = lv_tileview_get_tile_active(s_tileview);
    s_current = (int)lv_obj_get_index(tile);
    if (s_current != 0) ui_home_stats_open(false, false);   // leaving the Home closes the panel
    update_dots();
}

void gad_ui_build(void)
{
    const ui_palette_t *p = ui_pal();
    lv_obj_t *scr = lv_screen_active();

    if (s_tileview) lv_obj_delete(s_tileview);    // rebuild (e.g. theme change)
    if (s_dots_box) lv_obj_delete(s_dots_box);

    lv_obj_set_style_bg_color(scr, p->bg, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    s_tileview = lv_tileview_create(scr);
    lv_obj_set_size(s_tileview, GAD_SCREEN_W, GAD_SCREEN_H);
    lv_obj_set_style_bg_opa(s_tileview, LV_OPA_TRANSP, 0);
    lv_obj_set_scrollbar_mode(s_tileview, LV_SCROLLBAR_MODE_OFF);
    lv_obj_add_event_cb(s_tileview, on_tile_changed, LV_EVENT_VALUE_CHANGED, NULL);

    // List of screens. Messages only if the device is paired (FR-29).
    typedef void (*create_fn)(lv_obj_t *);
    create_fn creates[MAX_TILES];
    s_tile_count = 0;
    creates[s_tile_count] = ui_home_create;     s_refresh[s_tile_count++] = ui_home_refresh;
    creates[s_tile_count] = ui_tasks_create;    s_refresh[s_tile_count++] = ui_tasks_refresh;
    creates[s_tile_count] = ui_stats_create;    s_refresh[s_tile_count++] = ui_stats_refresh;
    if (gad_app_state()->paired) {
        creates[s_tile_count] = ui_messages_create; s_refresh[s_tile_count++] = ui_messages_refresh;
    }
    creates[s_tile_count] = ui_settings_create; s_refresh[s_tile_count++] = ui_settings_refresh;

    for (int i = 0; i < s_tile_count; i++) {
        lv_dir_t dir = LV_DIR_NONE;
        if (i > 0)                dir = (lv_dir_t)(dir | LV_DIR_LEFT);
        if (i < s_tile_count - 1) dir = (lv_dir_t)(dir | LV_DIR_RIGHT);
        lv_obj_t *tile = lv_tileview_add_tile(s_tileview, (uint8_t)i, 0, dir);
        lv_obj_set_scrollbar_mode(tile, LV_SCROLLBAR_MODE_OFF);
        creates[i](tile);
    }

    // Dots
    s_dots_box = ui_plain(scr);
    lv_obj_set_size(s_dots_box, LV_SIZE_CONTENT, 8);
    lv_obj_align(s_dots_box, LV_ALIGN_BOTTOM_MID, 0, -12);
    lv_obj_set_flex_flow(s_dots_box, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(s_dots_box, 2 * UI_PX, 0);
    for (int i = 0; i < s_tile_count; i++) {
        s_dots[i] = ui_plain(s_dots_box);
        lv_obj_set_size(s_dots[i], 3 * UI_PX, 3 * UI_PX);
        lv_obj_set_style_radius(s_dots[i], 0, 0);
        lv_obj_set_style_bg_opa(s_dots[i], LV_OPA_COVER, 0);
    }

    if (s_current >= s_tile_count) s_current = s_tile_count - 1;
    lv_tileview_set_tile_by_index(s_tileview, (uint32_t)s_current, 0, LV_ANIM_OFF);
    update_dots();
}

void gad_ui_dots_visible(bool visible)
{
    if (!s_dots_box) return;
    if (visible) lv_obj_remove_flag(s_dots_box, LV_OBJ_FLAG_HIDDEN);
    else         lv_obj_add_flag(s_dots_box, LV_OBJ_FLAG_HIDDEN);
}

void gad_ui_show_page(int index)
{
    if (index < 0 || index >= s_tile_count) return;
    s_current = index;
    lv_tileview_set_tile_by_index(s_tileview, (uint32_t)index, 0, LV_ANIM_OFF);
    update_dots();
}

void gad_ui_refresh(void)
{
    for (int i = 0; i < s_tile_count; i++) s_refresh[i]();
}

void gad_ui_toast(const char *text)
{
    const ui_palette_t *p = ui_pal();
    lv_obj_t *t = ui_card(lv_layer_top());
    lv_obj_set_size(t, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_hor(t, 22, 0);
    lv_obj_set_style_pad_ver(t, 14, 0);
    lv_obj_set_style_border_width(t, 2, 0);
    lv_obj_set_style_border_color(t, p->accent, 0);
    lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 120);
    ui_label(t, &pixelify_24, p->text, text);

    lv_obj_fade_out(t, 400, 1800);          // disappears by itself
    lv_obj_delete_delayed(t, 2300);
}

// ---------------------------------------------------------------------------
// Partner messages: queued, oldest first
// ---------------------------------------------------------------------------
#define MSG_MAX 10
typedef struct { int8_t gesture; uint32_t seq; } ui_msg_t;
static ui_msg_t  s_msgs[MSG_MAX];
static int       s_msg_n = 0;
static lv_obj_t *s_msg_ov = NULL;
static uint32_t  s_msg_total = 0, s_msg_shown;
static void    (*s_msg_done)(uint32_t) = NULL;

static void message_show(void);

static void message_ok(lv_event_t *e)
{
    (void)e;
    if (!s_msg_ov || lv_tick_elaps(s_msg_shown) < 600) return;   // the earlier tap does not count
    const uint32_t seq = s_msgs[0].seq;
    for (int i = 1; i < s_msg_n; i++) s_msgs[i - 1] = s_msgs[i];
    s_msg_n--;
    lv_obj_delete_async(s_msg_ov);
    s_msg_ov = NULL;
    if (s_msg_done) s_msg_done(seq);
    if (s_msg_n > 0) message_show();
}

static void message_show(void)
{
    static const char *const NAMES[] = {"Heart", "Miss you", "Love you", "Hug", "Good night"};
    static const int ICONS[] = {UI_ICON_HEART, UI_ICON_TEAR, UI_ICON_LETTER, UI_ICON_HUG, UI_ICON_MOON};
    const ui_palette_t *p = ui_pal();
    const int g = s_msgs[0].gesture;
    s_msg_shown = lv_tick_get();
    s_msg_ov = ui_overlay();
    lv_obj_align(ui_label(s_msg_ov, &pixelify_24, p->dim, "Your partner sent"), LV_ALIGN_TOP_MID, 0, 70);
    lv_obj_align(ui_icon_create_big(s_msg_ov, ICONS[g], 4), LV_ALIGN_TOP_MID, 0, 140);
    lv_obj_align(ui_label(s_msg_ov, &pixelify_32, p->text, NAMES[g]), LV_ALIGN_TOP_MID, 0, 310);
    lv_obj_align(ui_button(s_msg_ov, "OK", UI_W, 60, message_ok, NULL), LV_ALIGN_BOTTOM_MID, 0, -40);
}

void gad_ui_message(int gesture, uint32_t seq)
{
    if (gesture < 0 || gesture > 4) return;
    if (s_msg_n == MSG_MAX) return;
    s_msgs[s_msg_n].gesture = (int8_t)gesture;
    s_msgs[s_msg_n++].seq = seq;
    s_msg_total++;
    if (!s_msg_ov) message_show();
}

void gad_ui_message_on_ok(void (*done)(uint32_t seq)) { s_msg_done = done; }
uint32_t gad_ui_message_count(void) { return s_msg_total; }

// ---------------------------------------------------------------------------
// Question with two answers (e.g. reset requested remotely)
// ---------------------------------------------------------------------------
static void (*s_confirm_done)(bool) = NULL;
static uint32_t s_confirm_shown;

static void confirm_answer(lv_event_t *e)
{
    if (lv_tick_elaps(s_confirm_shown) < 1000) return;   // the tap that turned the screen on does not count
    bool yes = lv_obj_get_user_data((lv_obj_t *)lv_event_get_current_target(e)) != NULL;
    lv_obj_t *ov = lv_obj_get_parent((lv_obj_t *)lv_event_get_current_target(e));
    void (*done)(bool) = s_confirm_done;
    s_confirm_done = NULL;
    lv_obj_delete_async(ov);
    if (done) done(yes);
}

void gad_ui_confirm(const char *title, const char *text, const char *yes, const char *no, void (*done)(bool yes))
{
    const ui_palette_t *p = ui_pal();
    if (s_confirm_done) return;                     // there is already an open question
    s_confirm_done = done;
    s_confirm_shown = lv_tick_get();
    lv_obj_t *ov = ui_overlay();
    ui_title(ov, title);
    lv_obj_t *l = ui_label(ov, &pixelify_24, p->text, text);
    lv_obj_set_width(l, UI_W);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, 110);

    // "yes" (the action that cannot be undone) is on top and must be held; "no" is at the bottom
    lv_obj_t *b_yes = ui_button(ov, yes, UI_W, 60, NULL, NULL);
    lv_obj_set_user_data(b_yes, (void *)1);
    lv_obj_add_event_cb(b_yes, confirm_answer, LV_EVENT_LONG_PRESSED, NULL);
    lv_obj_align(b_yes, LV_ALIGN_BOTTOM_MID, 0, -110);
    lv_obj_t *b_no = ui_button(ov, no, UI_W, 60, confirm_answer, NULL);
    lv_obj_set_user_data(b_no, NULL);
    lv_obj_align(b_no, LV_ALIGN_BOTTOM_MID, 0, -30);
}

void gad_ui_level_up(int level, bool new_phase)
{
    char buf[40];
    lv_snprintf(buf, sizeof(buf), new_phase ? "Gad evolved! Level %d" : "Level up! Level %d", level);
    gad_ui_toast(buf);
    ui_home_level_up(new_phase);
}
