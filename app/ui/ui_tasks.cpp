// ui_tasks.cpp
// Tasks: today's tasks (max 5). One tap checks, another tap unchecks (task done by mistake).

#include "ui_common.h"
#include "ui_sprite.h"

static lv_obj_t *s_subtitle, *s_empty;
static lv_obj_t *s_rows[GAD_MAX_TASKS_PER_DAY];
static lv_obj_t *s_checks[GAD_MAX_TASKS_PER_DAY];
static lv_obj_t *s_texts[GAD_MAX_TASKS_PER_DAY];
static lv_obj_t *s_happy_bar, *s_happy_text;

static void on_row_click(lv_event_t *e)
{
    int index = (int)(intptr_t)lv_event_get_user_data(e);
    gad_app_toggle_task(index);
}

void ui_tasks_create(lv_obj_t *tile)
{
    const ui_palette_t *p = ui_pal();
    ui_title(tile, "Tasks");
    s_subtitle = ui_label(tile, &pixelify_24, p->dim, "");   // used only when there are no tasks
    lv_obj_add_flag(s_subtitle, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *list = ui_plain(tile);
    lv_obj_set_size(list, UI_W, LV_SIZE_CONTENT);
    lv_obj_align(list, LV_ALIGN_TOP_MID, 0, 112);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list, 10, 0);

    for (int i = 0; i < GAD_MAX_TASKS_PER_DAY; i++) {
        lv_obj_t *row = ui_card(list);
        lv_obj_set_size(row, lv_pct(100), 56);
        lv_obj_set_style_pad_hor(row, 14, 0);
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(row, on_row_click, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        // Light feedback on tap
        lv_obj_set_style_bg_color(row, p->track, LV_STATE_PRESSED);

        lv_obj_t *check = ui_icon_create(row, UI_ICON_CHECK_OFF);   // pixel-art check mark
        lv_obj_align(check, LV_ALIGN_LEFT_MID, -6, 0);

        lv_obj_t *text = ui_label(row, &pixelify_24, p->text, "");
        lv_obj_align(text, LV_ALIGN_LEFT_MID, 46, 0);
        lv_obj_set_width(text, UI_W - 80);
        lv_label_set_long_mode(text, LV_LABEL_LONG_DOT);

        s_rows[i] = row; s_checks[i] = check; s_texts[i] = text;
    }

    s_empty = ui_label(tile, &pixelify_24, p->dim, "No tasks for today.\nAdd some on the website.");
    lv_obj_set_style_text_align(s_empty, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(s_empty, LV_ALIGN_CENTER, 0, -20);

    // Happiness at the top, below the title: the effect of the check is visible right away
    lv_obj_t *row = ui_plain(tile);
    lv_obj_set_size(row, UI_W, LV_SIZE_CONTENT);
    lv_obj_align(row, LV_ALIGN_TOP_MID, 0, 66);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 12, 0);
    ui_label(row, &pixelify_24, p->text, "Happy");
    s_happy_bar = ui_bar(row, p->happy);
    lv_obj_set_flex_grow(s_happy_bar, 1);
    s_happy_text = ui_label(row, &pixelify_24, p->dim, "");
}

void ui_tasks_refresh(void)
{
    const ui_palette_t *p = ui_pal();
    const gad_state_t *s = gad_app_state();

    for (int i = 0; i < GAD_MAX_TASKS_PER_DAY; i++) {
        const gad_task_def_t *t = gad_model_today_task(s, i);
        if (!t) { lv_obj_add_flag(s_rows[i], LV_OBJ_FLAG_HIDDEN); continue; }
        lv_obj_remove_flag(s_rows[i], LV_OBJ_FLAG_HIDDEN);

        bool done = gad_model_task_done(s, i);
        lv_label_set_text(s_texts[i], t->title);
        lv_obj_set_style_text_color(s_texts[i], done ? p->dim : p->text, 0);
        lv_obj_set_style_text_decor(s_texts[i], done ? LV_TEXT_DECOR_STRIKETHROUGH : LV_TEXT_DECOR_NONE, 0);
        lv_image_set_src(s_checks[i], ui_icon(done ? UI_ICON_CHECK_ON : UI_ICON_CHECK_OFF));
    }

    if (s->today_count == 0) {
        lv_label_set_text(s_subtitle, "");
        lv_obj_remove_flag(s_empty, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_label_set_text_fmt(s_subtitle, "%d of %d done", gad_model_tasks_done(s), s->today_count);
        lv_obj_add_flag(s_empty, LV_OBJ_FLAG_HIDDEN);
    }

    int happy = gad_app_happiness_x10();
    lv_bar_set_value(s_happy_bar, happy, LV_ANIM_ON);
    lv_label_set_text_fmt(s_happy_text, "%d%%", (happy + 5) / 10);
}
