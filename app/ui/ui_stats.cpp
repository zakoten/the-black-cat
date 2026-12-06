// ui_stats.cpp
// Stats: one row per number, each with its pixel-art icon (the same as the Home).

#include "ui_common.h"
#include "ui_sprite.h"

// FR-17b: the "days together" counter starts from 17/12/2020
#define TOGETHER_SINCE_Y 2020
#define TOGETHER_SINCE_M 12
#define TOGETHER_SINCE_D 17

#define ROW_H 38

enum { ROW_LEVEL, ROW_EXP, ROW_HAPPY, ROW_TASKS, ROW_STREAK, ROW_STEPS, ROW_WORDS, ROW_FOCUS,
       ROW_TOGETHER, ROW_COUNT };
static const char *NAMES[ROW_COUNT] = {
    "Level", "Total exp", "Happiness", "Tasks today", "Streak", "Steps today", "Words today",
    "Focus today", "Days together",
};
static const int ICONS[ROW_COUNT] = {
    UI_ICON_LEVEL, UI_ICON_EXP, UI_ICON_NEUTRAL, UI_ICON_TASKS, UI_ICON_FLAME, UI_ICON_STEPS,
    UI_ICON_WORDS, UI_ICON_FOCUS, UI_ICON_HEART,
};
static lv_obj_t *s_icons[ROW_COUNT], *s_values[ROW_COUNT];

void ui_stats_create(lv_obj_t *tile)
{
    const ui_palette_t *p = ui_pal();
    ui_title(tile, "Stats");

    lv_obj_t *card = ui_card(tile);
    lv_obj_set_size(card, UI_W, LV_SIZE_CONTENT);
    lv_obj_align(card, LV_ALIGN_TOP_MID, 0, 78);
    lv_obj_set_style_pad_ver(card, 8, 0);
    lv_obj_set_style_pad_hor(card, 12, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);

    for (int i = 0; i < ROW_COUNT; i++) {
        lv_obj_t *row = ui_plain(card);
        lv_obj_set_size(row, lv_pct(100), ROW_H);
        s_icons[i] = ui_icon_create(row, ICONS[i]);
        lv_obj_align(s_icons[i], LV_ALIGN_LEFT_MID, 0, 0);
        lv_obj_t *n = ui_label(row, &pixelify_24, p->dim, NAMES[i]);
        lv_obj_align(n, LV_ALIGN_LEFT_MID, 12 * UI_ICON_SCALE + 10, 0);
        s_values[i] = ui_label(row, &pixelify_24, p->text, "");
        lv_obj_align(s_values[i], LV_ALIGN_RIGHT_MID, 0, 0);
    }
}

void ui_stats_refresh(void)
{
    const gad_state_t *s = gad_app_state();
    gad_level_t lv = gad_model_level(s);
    char buf[32];
    int m = gad_model_multiplier_x10(s);
    int happy = gad_app_happiness_x10();

    lv_label_set_text_fmt(s_values[ROW_LEVEL], "%d / %d", lv.level, GAD_MAX_LEVEL);
    ui_fmt_thousands(buf, sizeof(buf), s->total_exp_x10 / 10u);
    lv_label_set_text(s_values[ROW_EXP], buf);
    lv_image_set_src(s_icons[ROW_HAPPY], ui_icon(happy < 400 ? UI_ICON_SAD : happy < 750 ? UI_ICON_NEUTRAL : UI_ICON_HAPPY));
    lv_label_set_text_fmt(s_values[ROW_HAPPY], "%d%%", (happy + 5) / 10);
    lv_label_set_text_fmt(s_values[ROW_TASKS], "%d / %d", gad_model_tasks_done(s), s->today_count);
    lv_label_set_text_fmt(s_values[ROW_STREAK], "%u %s  x%d.%d", s->streak,
                          s->streak == 1 ? "day" : "days", m / 10, m % 10);
    ui_fmt_thousands(buf, sizeof(buf), s->steps_today);
    lv_label_set_text(s_values[ROW_STEPS], buf);
    ui_fmt_thousands(buf, sizeof(buf), s->words_today);
    lv_label_set_text(s_values[ROW_WORDS], buf);
    lv_label_set_text_fmt(s_values[ROW_FOCUS], "%u min", s->focus_min_today);

    gad_datetime_t dt = gad_app_datetime();
    int32_t days = gad_days_from_civil(dt.year, dt.month, dt.day)
                 - gad_days_from_civil(TOGETHER_SINCE_Y, TOGETHER_SINCE_M, TOGETHER_SINCE_D) + 1;
    lv_label_set_text_fmt(s_values[ROW_TOGETHER], "%d", days > 0 ? (int)days : 0);
}
