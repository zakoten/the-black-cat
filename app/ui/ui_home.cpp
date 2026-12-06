// ui_home.cpp
// Clean Home: only the essentials on screen, the rest in a panel that slides up from the bottom.
//   top           time and date on the left; battery and streak on the right
//   middle        the character on an almost black blue lawn, with a telescope on the left,
//                 under a sky that changes with the time (see ui_sky.h). At sunset and at night
//                 the character and the telescope take the scene colors and the backlight on the right
//                 (see ui_sprite_build_tinted)
//   bottom        a pixel arrow: swipe up (or a tap) and the stats panel slides up
// Panel: one progress bar per row, all the same: [icon] [bar] [number]
//   level (exp toward the next), happiness, today's tasks, steps, words, focus.
// The words and focus rows can be tapped: they open the keypad and the timer.
// It closes with a swipe down, by tapping the arrow at the top or by tapping the character.
// The panel covers the character: that is fine, the character stays where it is.

#include "ui_common.h"
#include "ui_sprite.h"
#include "gad_character.h"
#include "gad_ui.h"
#include "ui_sky.h"
#include "sprites/sprite_telescope.h"
#include "sprites/sprite_icons.h"
#include <stdio.h>

static const char *WEEKDAYS[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static const char *MONTHS[]   = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                 "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

// Daily goals to fill the bars (graphics only: the exp rules do not change).
// Beyond the goal the bar stays full.
#define STEPS_GOAL   8000
#define WORDS_GOAL   1000

// Vertical positions (the screen is 502 tall; the page dots are at 481)
#define GAD_IMG_Y    132                   // where the character image starts (216 px: ends at 348)
#define FLOOR_Y      350                   // where the lawn starts (the grass blades rise 2 pixels)
#define TELE_SCALE   6
// Meeting: two smaller characters and a heart in the middle
#define PAIR_SCALE   7
#define PAIR_X       77                    // distance from the center of the screen
#define PAIR_HEART_Y 150
#define ICON_PX      (12 * UI_ICON_SCALE)  // 36

// Stats panel
#define ROW_H        40                    // one row every 40 px
#define ROWS_TOP     36                    // the first row starts here (the arrow is above)
#define SHEET_PAD    14
#define VALUE_W      76                    // number column, right aligned
#define SHEET_OPEN   (GAD_SCREEN_H - ROWS_TOP - ROW_COUNT * ROW_H - 12)
#define SHEET_CLOSED GAD_SCREEN_H          // closed: all below the screen
#define SHEET_H      (GAD_SCREEN_H - SHEET_OPEN + 20)   // taller than the screen: the bottom is not visible
#define HINT_Y       440                   // "up" arrow when the panel is closed

enum { ROW_LEVEL, ROW_HAPPY, ROW_TASKS, ROW_STEPS, ROW_WORDS, ROW_FOCUS, ROW_COUNT };
static const int ROW_ICON[ROW_COUNT] = {
    UI_ICON_LEVEL, UI_ICON_NEUTRAL, UI_ICON_TASKS, UI_ICON_STEPS, UI_ICON_WORDS, UI_ICON_FOCUS,
};
// Color of each bar, taken from its icon (level and happiness use the theme ones)
static const uint32_t ROW_COLOR[ROW_COUNT] = { 0, 0, 0xE83840, 0x5CD66E, 0xFFD640, 0x78C8FF };

static lv_obj_t *s_time, *s_date;
static lv_obj_t *s_batt_icon, *s_batt_text, *s_streak_text;
static lv_obj_t *s_sheet, *s_hint;
static lv_obj_t *s_row[ROW_COUNT], *s_icon[ROW_COUNT], *s_bar[ROW_COUNT], *s_value[ROW_COUNT];
static gad_character_t *s_gad;
static gad_character_t *s_partner;             // created at the first meeting, then hidden
static lv_obj_t *s_heart;
static int s_partner_kind = -1, s_partner_mood = GAD_FACE_HAPPY, s_tint;   // kind -1: not close
static lv_obj_t *s_tile;
static lv_obj_t *s_sky_obj, *s_grass_obj, *s_tele;
static lv_image_dsc_t s_tele_img[UI_TINT_COUNT];   // telescope for each light (day, sunset, ...)
static lv_obj_t *s_rain;                       // rain or snow in front of everything
static uint32_t s_rain_step;
static int s_weather_shown = -1;
static int  s_shown_phase = -1;
static bool s_open;
static uint32_t s_gesture_ms;              // last swipe: a tap on the character right after does not count

static int battery_icon(int pct, bool charging)
{
    if (charging) return UI_ICON_BATT_CHARGE;
    if (pct >= 60) return UI_ICON_BATT_FULL;
    if (pct >= 25) return UI_ICON_BATT_HALF;
    return UI_ICON_BATT_LOW;
}

// Happiness: 0-39% sad (blue), 40-74% neutral (yellow), 75-100% happy (green)
static int happy_icon(int happy_x10)
{
    if (happy_x10 < 400) return UI_ICON_SAD;
    if (happy_x10 < 750) return UI_ICON_NEUTRAL;
    return UI_ICON_HAPPY;
}

// Share of a goal, in thousandths (the bar goes from 0 to 1000), full beyond the goal
static int32_t permille(uint32_t value, uint32_t goal)
{
    if (goal == 0 || value >= goal) return 1000;
    return (int32_t)((uint64_t)value * 1000u / goal);
}

// ---------------------------------------------------------------------------
// Panel: opens / closes with an animation
// ---------------------------------------------------------------------------
static void sheet_y_cb(void *obj, int32_t v) { lv_obj_set_y((lv_obj_t *)obj, v); }

void ui_home_stats_open(bool open, bool anim)
{
    if (!s_sheet) return;
    s_open = open;
    if (open) lv_obj_add_flag(s_hint, LV_OBJ_FLAG_HIDDEN);
    else      lv_obj_remove_flag(s_hint, LV_OBJ_FLAG_HIDDEN);
    gad_ui_dots_visible(!open);                 // the dots would sit over the last row
    int32_t to = open ? SHEET_OPEN : SHEET_CLOSED;
    lv_anim_delete(s_sheet, sheet_y_cb);
    if (!anim) { sheet_y_cb(s_sheet, to); return; }
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_sheet);
    lv_anim_set_exec_cb(&a, sheet_y_cb);
    lv_anim_set_values(&a, lv_obj_get_y(s_sheet), to);
    lv_anim_set_duration(&a, 220);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);
}

static void on_gesture(lv_event_t *e)
{
    (void)e;
    lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_active());
    if (dir == LV_DIR_TOP)         { ui_home_stats_open(true, true);  s_gesture_ms = lv_tick_get(); }
    else if (dir == LV_DIR_BOTTOM) { ui_home_stats_open(false, true); s_gesture_ms = lv_tick_get(); }
}

static void on_handle(lv_event_t *e) { (void)e; ui_home_stats_open(!s_open, true); }

static void on_gad_tap(void)
{
    if (lv_tick_elaps(s_gesture_ms) < 500) return;   // it was a swipe, not a pat
    if (s_open) { ui_home_stats_open(false, true); return; }
    gad_app_add_interaction();
}

static void on_words(lv_event_t *e) { (void)e; ui_words_open(); }
static void on_focus(lv_event_t *e) { (void)e; ui_focus_open(); }

// ---------------------------------------------------------------------------
// Graphic pieces
// ---------------------------------------------------------------------------
// Sky and lawn: drawn by ui_sky according to the time (morning, noon, sunset, night)
#define GRASS_TOP (2 * UI_PX)                             // the grass blades stick out above FLOOR_Y
static int s_sky = -1;                           // ui_sky_t shown (-1 = none yet)

static const lv_image_dsc_t *s_scene;                    // sky and lawn already ready (ui_sky_bake)
// Copies the ready scene into the object, which is obj_y from the top of the Home. From from_y down.
static bool draw_scene(lv_event_t *e, const lv_area_t *obj, int32_t obj_y, int32_t from_y)
{
    if (!s_scene) return false;
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_draw_image_dsc_t d;
    lv_draw_image_dsc_init(&d);
    d.src = s_scene;
    const int32_t y0 = obj->y1 - obj_y;
    lv_area_t a = { obj->x1, y0, obj->x1 + GAD_SCREEN_W - 1, y0 + GAD_SCREEN_H - 1 };
    const lv_area_t saved = layer->_clip_area;
    lv_area_t clip = { LV_MAX(obj->x1, saved.x1), LV_MAX(y0 + from_y, saved.y1),
                       LV_MIN(obj->x2, saved.x2), LV_MIN(obj->y2, saved.y2) };
    if (clip.x1 <= clip.x2 && clip.y1 <= clip.y2) {
        layer->_clip_area = clip;
        lv_draw_image(layer, &d, &a);
        layer->_clip_area = saved;
    }
    return true;
}

static void sky_draw_cb(lv_event_t *e)
{
    lv_area_t a;
    lv_obj_get_coords((lv_obj_t *)lv_event_get_target(e), &a);
    if (!draw_scene(e, &a, 0, 0)) ui_sky_draw(lv_event_get_layer(e), &a, (ui_sky_t)s_sky);
}

static void grass_draw_cb(lv_event_t *e)
{
    lv_area_t a;
    lv_obj_get_coords((lv_obj_t *)lv_event_get_target(e), &a);
    const bool ready = draw_scene(e, &a, FLOOR_Y - GRASS_TOP, FLOOR_Y);
    ui_sky_draw_ground(lv_event_get_layer(e), &a, GRASS_TOP, (ui_sky_t)s_sky, !ready);
}

// Pixel arrow (5 squares): up or down, inside a tappable area
static lv_obj_t *chevron(lv_obj_t *parent, bool up, lv_event_cb_t cb)
{
    static const int8_t PTS[5][2] = { {2, 0}, {1, 1}, {3, 1}, {0, 2}, {4, 2} };
    const int32_t q = 2 * UI_PX;
    lv_obj_t *area = ui_plain(parent);
    lv_obj_set_size(area, 90, 40);
    lv_obj_add_flag(area, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(area, cb, LV_EVENT_CLICKED, NULL);
    for (int i = 0; i < 5; i++) {
        lv_obj_t *d = ui_plain(area);
        lv_obj_set_size(d, q, q);
        lv_obj_set_style_bg_color(d, ui_pal()->dim, 0);
        lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
        int32_t row = up ? PTS[i][1] : 2 - PTS[i][1];
        lv_obj_set_pos(d, 45 - 5 * q / 2 + PTS[i][0] * q, 20 - 3 * q / 2 + row * q);
    }
    return area;
}

// [icon] [text] at the top right (battery and streak). The text has a fixed width and is
// right aligned: this way the two icons sit in the same column.
#define CORNER_TEXT_W 60
static lv_obj_t *corner_item(lv_obj_t *tile, int icon, int32_t y, lv_obj_t **icon_out)
{
    lv_obj_t *ic = ui_icon_create(tile, icon);
    lv_obj_align(ic, LV_ALIGN_TOP_RIGHT, -UI_PAD - 10 - CORNER_TEXT_W - 8, y);
    if (icon_out) *icon_out = ic;
    lv_obj_t *l = ui_label(tile, &pixelify_24, ui_pal()->text, "");
    lv_obj_set_width(l, CORNER_TEXT_W);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(l, LV_ALIGN_TOP_RIGHT, -UI_PAD - 10, y + 4);
    return l;
}

// Panel row: [icon] [bar ........] [number on the right]
static void stat_row(int i)
{
    const ui_palette_t *p = ui_pal();
    const int32_t w = UI_W - 2 * SHEET_PAD;
    lv_obj_t *row = ui_plain(s_sheet);
    s_row[i] = row;
    lv_obj_set_size(row, w, ROW_H - 2);
    lv_obj_set_pos(row, SHEET_PAD - UI_PX, ROWS_TOP + i * ROW_H);

    s_icon[i] = ui_icon_create(row, ROW_ICON[i]);
    lv_obj_align(s_icon[i], LV_ALIGN_LEFT_MID, 0, 0);

    lv_color_t color = i == ROW_LEVEL ? p->accent : i == ROW_HAPPY ? p->happy : lv_color_hex(ROW_COLOR[i]);
    s_bar[i] = ui_bar(row, color);
    lv_obj_set_width(s_bar[i], w - ICON_PX - 10 - VALUE_W - 8);
    lv_obj_align(s_bar[i], LV_ALIGN_LEFT_MID, ICON_PX + 10, 0);

    s_value[i] = ui_label(row, &pixelify_24, p->text, "");
    lv_obj_set_width(s_value[i], VALUE_W);
    lv_obj_set_style_text_align(s_value[i], LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(s_value[i], LV_ALIGN_RIGHT_MID, 0, 0);
}

// Tappable row (words and focus): darkens when pressed
static void make_button(int i, lv_event_cb_t cb)
{
    lv_obj_t *r = s_row[i];
    lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(r, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(r, ui_pal()->track, LV_STATE_PRESSED);
    lv_obj_add_event_cb(r, cb, LV_EVENT_CLICKED, NULL);
}

static void build_sheet(lv_obj_t *tile)
{
    s_sheet = ui_card(tile);
    lv_obj_set_size(s_sheet, UI_W, SHEET_H);
    lv_obj_set_pos(s_sheet, UI_PAD, SHEET_CLOSED);
    lv_obj_set_style_pad_all(s_sheet, 0, 0);

    // At the top of the panel: down arrow to close it
    lv_obj_t *down = chevron(s_sheet, false, on_handle);
    lv_obj_align(down, LV_ALIGN_TOP_MID, 0, 0);    // 11 px of space from the edge

    for (int i = 0; i < ROW_COUNT; i++) stat_row(i);
    make_button(ROW_WORDS, on_words);
    make_button(ROW_FOCUS, on_focus);
}

// Rain: a frame every 110 ms, only when it rains
static void rain_draw_cb(lv_event_t *e)
{
    lv_area_t a;
    lv_obj_get_coords((lv_obj_t *)lv_event_get_target(e), &a);
    ui_sky_draw_precip(lv_event_get_layer(e), &a, s_rain_step, (ui_sky_t)s_sky);
}
static void rain_timer_cb(lv_timer_t *t)
{
    lv_obj_t *rain = (lv_obj_t *)lv_timer_get_user_data(t);
    if (lv_obj_has_flag(rain, LV_OBJ_FLAG_HIDDEN)) return;
    s_rain_step++;
    lv_obj_invalidate(rain);
}
static void rain_deleted(lv_event_t *e) { lv_timer_delete((lv_timer_t *)lv_event_get_user_data(e)); s_rain = NULL; }

// Changes the scene for the time and weather: sky and lawn, text colors, character and telescope
static void apply_sky(ui_sky_t sky)
{
    const ui_weather_t weather = ui_sky_weather();
    if ((int)sky == s_sky && (int)weather == s_weather_shown) return;
    s_sky = sky;
    s_weather_shown = weather;
    s_scene = ui_sky_bake(sky, GAD_SCREEN_W, GAD_SCREEN_H);
    ui_tint_t tint = UI_TINT_DAY;
    if (sky == UI_SKY_NIGHT)                tint = UI_TINT_NIGHT;
    else if (sky == UI_SKY_SUNSET)          tint = UI_TINT_SUNSET;
    else if (weather == UI_WEATHER_CLOUDY)  tint = UI_TINT_OVERCAST;
    else if (weather == UI_WEATHER_RAIN)    tint = UI_TINT_RAIN;
    else if (weather == UI_WEATHER_SNOW)    tint = UI_TINT_OVERCAST;
    const bool falling = weather == UI_WEATHER_RAIN || weather == UI_WEATHER_SNOW;
    if (s_rain) {
        if (falling) lv_obj_remove_flag(s_rain, LV_OBJ_FLAG_HIDDEN);
        else         lv_obj_add_flag(s_rain, LV_OBJ_FLAG_HIDDEN);
    }
    gad_character_set_hat(s_gad, weather == UI_WEATHER_SNOW);
    gad_character_set_umbrella(s_gad, weather == UI_WEATHER_RAIN);

    // Telescope: at night it has its own dark frame, otherwise the day frame with the light
    // of the scene. The images are made only once, when needed, and stay.
    static const ui_sprite_t TELESCOPE = UI_SPRITE(TELESCOPE);
    if (!s_tele_img[tint].data) {
        if (tint == UI_TINT_NIGHT) ui_sprite_build(&TELESCOPE, 1, TELE_SCALE, &s_tele_img[tint]);
        else ui_sprite_build_tinted(&TELESCOPE, 0, TELE_SCALE, &s_tele_img[tint], tint);
    }
    lv_image_set_src(s_tele, &s_tele_img[tint]);

    gad_character_set_tint(s_gad, tint);
    s_tint = tint;
    if (s_partner) {
        gad_character_set_hat(s_partner, weather == UI_WEATHER_SNOW);   // there is only one umbrella, the main character's
        gad_character_set_tint(s_partner, tint);
    }
    lv_obj_set_style_text_color(s_time, ui_sky_text(sky), 0);
    lv_obj_set_style_text_color(s_date, ui_sky_dim(sky), 0);
    lv_obj_set_style_text_color(s_batt_text, ui_sky_text(sky), 0);
    lv_obj_set_style_text_color(s_streak_text, ui_sky_text(sky), 0);
    lv_obj_invalidate(s_sky_obj);
    lv_obj_invalidate(s_grass_obj);
}

// Puts the characters in place: alone in the center, or two
static void place_characters(void)
{
    const bool pair = s_partner_kind >= 0;
    if (pair && !s_partner) {
        s_partner = gad_character_create_as(s_tile, s_partner_kind, s_partner_mood, s_tint,
                                            s_weather_shown == UI_WEATHER_SNOW, PAIR_SCALE);
        // behind the main character: its umbrella covers both
        lv_obj_t *o = gad_character_obj(s_partner);
        lv_obj_move_to_index(o, lv_obj_get_index(gad_character_obj(s_gad)));
        lv_obj_align(o, LV_ALIGN_TOP_MID, PAIR_X, 0);
        static const ui_sprite_t ICONS = UI_SPRITE(ICONS);
        static lv_image_dsc_t heart_img;              // stays, even if the Home is recreated
        if (!heart_img.data) ui_sprite_build(&ICONS, UI_ICON_HEART, 4, &heart_img);
        s_heart = lv_image_create(s_tile);
        lv_image_set_src(s_heart, &heart_img);
        lv_obj_remove_flag(s_heart, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_align(s_heart, LV_ALIGN_TOP_MID, 0, PAIR_HEART_Y);
        lv_obj_move_to_index(s_heart, lv_obj_get_index(gad_character_obj(s_gad)) + 1);
    }
    const int scale = pair ? PAIR_SCALE : GAD_CHARACTER_SCALE;
    gad_character_set_scale(s_gad, scale);
    // The feet are always in the grass (there is free space above: jump and umbrella)
    const int32_t base = GAD_IMG_Y - GAD_CHARACTER_IMG_TOP + (4 + 13 + 24) * GAD_CHARACTER_SCALE;
    const int32_t y = base - GAD_CHARACTER_SCALE + scale - (4 + 13 + 24) * scale;
    lv_obj_align(gad_character_obj(s_gad), LV_ALIGN_TOP_MID, pair ? -PAIR_X : 0, y);
    if (!s_partner) return;
    lv_obj_t *o = gad_character_obj(s_partner);
    if (pair) {
        gad_character_set_kind(s_partner, s_partner_kind);
        gad_character_set_mood(s_partner, s_partner_mood);
        lv_obj_align(o, LV_ALIGN_TOP_MID, PAIR_X, y);
        lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(s_heart, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_heart, LV_OBJ_FLAG_HIDDEN);
    }
}

void gad_ui_partner(int kind, int mood)
{
    if (kind == s_partner_kind && (kind < 0 || mood == s_partner_mood)) return;
    s_partner_kind = kind;
    s_partner_mood = mood;
    if (s_gad) place_characters();
}

void ui_home_create(lv_obj_t *tile)
{
    s_tile = tile;
    s_partner = NULL;                                 // the previous ones were deleted with the page
    s_heart = NULL;
    const ui_palette_t *p = ui_pal();
    s_shown_phase = -1;
    s_open = false;
    // The closed panel sticks out below the screen: the page must not scroll because of it
    lv_obj_remove_flag(tile, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(tile, on_gesture, LV_EVENT_GESTURE, NULL);

    // Sky and lawn: created first, so they sit behind everything
    lv_obj_t *sky = s_sky_obj = ui_plain(tile);
    lv_obj_set_size(sky, GAD_SCREEN_W, FLOOR_Y);
    lv_obj_set_pos(sky, 0, 0);
    lv_obj_remove_flag(sky, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(sky, sky_draw_cb, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_move_to_index(sky, 0);
    // Telescope on the lawn to the left of the character. 6 px pixels (the character has 9): it is farther away.
    // The scaled-up image is made only once and stays (even if the Home is recreated).
    const int32_t tele_y = FLOOR_Y + TELE_SCALE - SPRITE_TELESCOPE_H * TELE_SCALE;
    s_tele = lv_image_create(tile);
    lv_obj_set_pos(s_tele, 8, tele_y);                // feet in the grass
    lv_obj_t *grass = s_grass_obj = ui_plain(tile);
    lv_obj_set_size(grass, GAD_SCREEN_W, GAD_SCREEN_H - FLOOR_Y + GRASS_TOP);
    lv_obj_set_pos(grass, 0, FLOOR_Y - GRASS_TOP);
    lv_obj_remove_flag(grass, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(grass, grass_draw_cb, LV_EVENT_DRAW_MAIN, NULL);

    s_gad = gad_character_create(tile);
    gad_character_set_on_tap(s_gad, on_gad_tap);

    // Rain in front of the character (hidden when it is not raining)
    s_rain = ui_plain(tile);
    lv_obj_set_size(s_rain, GAD_SCREEN_W, GAD_SCREEN_H);
    lv_obj_set_pos(s_rain, 0, 0);
    lv_obj_add_flag(s_rain, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(s_rain, rain_draw_cb, LV_EVENT_DRAW_MAIN, NULL);
    lv_timer_t *rt = lv_timer_create(rain_timer_cb, 110, s_rain);
    lv_obj_add_event_cb(s_rain, rain_deleted, LV_EVENT_DELETE, rt);

    // Labels at the top: after the character and the rain, so the umbrella does not cover them.
    // Time and date on the left (a bit inside: the screen has rounded corners)
    s_time = ui_label(tile, &pixelify_48, p->text, "");
    lv_obj_align(s_time, LV_ALIGN_TOP_LEFT, UI_PAD + 10, 16);
    s_date = ui_label(tile, &pixelify_24, p->dim, "");
    lv_obj_align(s_date, LV_ALIGN_TOP_LEFT, UI_PAD + 12, 68);

    // Top right: battery and streak
    s_batt_text = corner_item(tile, UI_ICON_BATT_FULL, 24, &s_batt_icon);
    s_streak_text = corner_item(tile, UI_ICON_FLAME, 62, NULL);

    s_sky = -1;                                       // the first apply_sky does everything
    s_weather_shown = -1;
    apply_sky(ui_sky_now());
    place_characters();

    // "Up" arrow: says there is something below (it can also be tapped)
    s_hint = chevron(tile, true, on_handle);
    lv_obj_align(s_hint, LV_ALIGN_TOP_MID, 0, HINT_Y);

    build_sheet(tile);
}

void ui_home_refresh(void)
{
    const gad_state_t *s = gad_app_state();
    gad_datetime_t dt = gad_app_datetime();
    gad_level_t lv = gad_model_level(s);
    int happy = gad_app_happiness_x10();
    int m = gad_model_multiplier_x10(s);
    char buf[24];

    gad_character_set_kind(s_gad, s->character);     // before the sky: the frames are made once
    apply_sky(ui_sky_now());                          // with the real sun the sky changes
    lv_label_set_text_fmt(s_time, "%02d:%02d", dt.hour, dt.minute);
    lv_label_set_text_fmt(s_date, "%s %d %s", WEEKDAYS[dt.weekday % 7], dt.day, MONTHS[(dt.month + 11) % 12]);

    bool charging = false;
    int batt = gad_platform_battery(&charging);
    lv_image_set_src(s_batt_icon, ui_icon(battery_icon(batt, charging)));
    if (batt < 0) lv_label_set_text(s_batt_text, "--");
    else          lv_label_set_text_fmt(s_batt_text, "%d%%", batt);
    lv_label_set_text_fmt(s_streak_text, "x%d.%d", m / 10, m % 10);

    // Level: the bar is the exp made toward the next level (full at the max level)
    lv_label_set_text_fmt(s_value[ROW_LEVEL], "Lv %d", lv.level);
    lv_bar_set_value(s_bar[ROW_LEVEL], permille(lv.exp_in_level_x10, lv.cost_x10), LV_ANIM_OFF);

    lv_image_set_src(s_icon[ROW_HAPPY], ui_icon(happy_icon(happy)));
    lv_label_set_text_fmt(s_value[ROW_HAPPY], "%d%%", (happy + 5) / 10);
    lv_bar_set_value(s_bar[ROW_HAPPY], happy, LV_ANIM_OFF);

    int done = gad_model_tasks_done(s);
    lv_label_set_text_fmt(s_value[ROW_TASKS], "%d/%d", done, s->today_count);
    lv_bar_set_value(s_bar[ROW_TASKS], permille((uint32_t)done, (uint32_t)s->today_count), LV_ANIM_OFF);

    ui_fmt_thousands(buf, sizeof(buf), s->steps_today);
    lv_label_set_text(s_value[ROW_STEPS], buf);
    lv_bar_set_value(s_bar[ROW_STEPS], permille(s->steps_today, STEPS_GOAL), LV_ANIM_OFF);

    ui_fmt_thousands(buf, sizeof(buf), s->words_today);
    lv_label_set_text(s_value[ROW_WORDS], buf);
    lv_bar_set_value(s_bar[ROW_WORDS], permille(s->words_today, WORDS_GOAL), LV_ANIM_OFF);

    int left = 0;
    if (gad_app_focus_state(&left) == GAD_FOCUS_RUNNING)
        lv_label_set_text_fmt(s_value[ROW_FOCUS], "%d:%02d", left / 60, left % 60);
    else
        lv_label_set_text_fmt(s_value[ROW_FOCUS], "%um", s->focus_min_today);
    lv_bar_set_value(s_bar[ROW_FOCUS], permille(s->focus_min_today, GAD_FOCUS_MAX_MIN_PER_DAY), LV_ANIM_OFF);

    // Same thresholds as the face: below 40% sad, from 75% happy
    gad_character_set_mood(s_gad, happy < 400 ? GAD_FACE_SAD : happy < 750 ? GAD_FACE_NEUTRAL : GAD_FACE_HAPPY);
    if (lv.phase != s_shown_phase) {
        gad_character_set_phase(s_gad, lv.phase, false);
        s_shown_phase = lv.phase;
    }
}

void ui_home_level_up(bool new_phase)
{
    if (!new_phase) return;
    gad_level_t lv = gad_model_level(gad_app_state());
    gad_character_set_phase(s_gad, lv.phase, true);
    s_shown_phase = lv.phase;
}
