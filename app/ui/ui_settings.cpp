// ui_settings.cpp
// Settings (FR-33, FR-34, FR-35): theme, screen timeout, character (Gad, Noah, Violet, Lyre, Sylvia),
// accessories, Wi-Fi (ui_wifi.cpp). Every row can be tapped.

#include "ui_common.h"
#include "gad_ui.h"
#include "gad_character.h"
#include "ui_sprite.h"

static lv_obj_t *s_timeout, *s_character, *s_wifi;

// ---------------------------------------------------------------------------
// Character grid (above everything, on the "top layer"). Each cell shows the still
// character: the images are made when the grid opens and freed when it closes.
// ---------------------------------------------------------------------------
#define PICK_SCALE 3                                 // 24 px -> 72 px
static lv_image_dsc_t s_pick_img[GAD_CHARACTER_COUNT];

static void close_overlay(lv_event_t *e)
{
    lv_obj_delete_async((lv_obj_t *)lv_event_get_user_data(e));
}

// When the grid closes: each image frees its own (after the widget no longer uses it)
static void free_preview(lv_event_t *e)
{
    lv_image_dsc_t *d = (lv_image_dsc_t *)lv_event_get_user_data(e);
    lv_image_set_src((lv_obj_t *)lv_event_get_target(e), NULL);
    lv_image_cache_drop(d);
    ui_sprite_free(d);
}

static void pick_character(lv_event_t *e)
{
    lv_obj_t *cell = (lv_obj_t *)lv_event_get_current_target(e);
    gad_app_set_character((int)(intptr_t)lv_obj_get_user_data(cell));
    close_overlay(e);
}

static void open_characters(lv_event_t *e)
{
    (void)e;
    const ui_palette_t *p = ui_pal();
    lv_obj_t *ov = ui_plain(lv_layer_top());
    lv_obj_set_size(ov, GAD_SCREEN_W, GAD_SCREEN_H);
    lv_obj_set_style_bg_color(ov, p->bg, 0);
    lv_obj_set_style_bg_opa(ov, LV_OPA_COVER, 0);
    lv_obj_add_flag(ov, LV_OBJ_FLAG_CLICKABLE);   // blocks taps to the screen below

    ui_title(ov, "Characters");

    lv_obj_t *grid = ui_plain(ov);
    lv_obj_set_size(grid, UI_W, LV_SIZE_CONTENT);
    lv_obj_align(grid, LV_ALIGN_TOP_MID, 0, 84);
    lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(grid, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(grid, 10, 0);
    lv_obj_set_style_pad_column(grid, 10, 0);

    for (int i = 0; i < GAD_CHARACTER_COUNT; i++) {
        lv_obj_t *cell = ui_card(grid);
        lv_obj_set_size(cell, (UI_W - 20) / 3, 140);
        if (gad_app_state()->character == i) {
            lv_obj_set_style_border_width(cell, 3, 0);
            lv_obj_set_style_border_color(cell, p->accent, 0);
        }
        gad_character_preview(i, PICK_SCALE, &s_pick_img[i]);
        lv_obj_t *img = lv_image_create(cell);
        lv_image_set_src(img, &s_pick_img[i]);
        lv_obj_align(img, LV_ALIGN_TOP_MID, 0, 8);
        lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(img, free_preview, LV_EVENT_DELETE, &s_pick_img[i]);

        lv_obj_set_user_data(cell, (void *)(intptr_t)i);
        lv_obj_add_flag(cell, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(cell, pick_character, LV_EVENT_CLICKED, ov);

        lv_obj_t *name = ui_label(cell, &pixelify_24, p->text, gad_character_name(i));
        lv_obj_align(name, LV_ALIGN_BOTTOM_MID, 0, -14);
    }

    lv_obj_t *close = ui_card(ov);
    lv_obj_set_size(close, UI_W, 60);
    lv_obj_align(close, LV_ALIGN_BOTTOM_MID, 0, -30);
    lv_obj_add_flag(close, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(close, close_overlay, LV_EVENT_CLICKED, ov);
    lv_obj_t *l = ui_label(close, &pixelify_24, p->text, "Close");
    lv_obj_center(l);
}

// ---------------------------------------------------------------------------
// Rows
// ---------------------------------------------------------------------------
static void on_timeout(lv_event_t *e)  { (void)e; gad_app_cycle_screen_timeout(); }
static void on_wifi(lv_event_t *e)     { (void)e; ui_wifi_open(); }
static void on_accessory(lv_event_t *e){ (void)e; gad_ui_toast("No accessories yet"); }

static void clickable_row(lv_obj_t *parent, const char *name, lv_obj_t **value, lv_event_cb_t cb)
{
    lv_obj_t *row = ui_row(parent, name, value);
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(row, ui_pal()->track, LV_STATE_PRESSED);
    lv_obj_add_event_cb(row, cb, LV_EVENT_CLICKED, NULL);
}

void ui_settings_create(lv_obj_t *tile)
{
    ui_title(tile, "Settings");

    lv_obj_t *list = ui_plain(tile);
    lv_obj_set_size(list, UI_W, LV_SIZE_CONTENT);
    lv_obj_align(list, LV_ALIGN_TOP_MID, 0, 84);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list, 10, 0);

    lv_obj_t *acc_value;
    clickable_row(list, "Screen timeout", &s_timeout, on_timeout);
    clickable_row(list, "Character", &s_character, open_characters);
    clickable_row(list, "Accessories", &acc_value, on_accessory);
    clickable_row(list, "Wi-Fi", &s_wifi, on_wifi);
    lv_label_set_text(acc_value, "None");
}

void ui_settings_refresh(void)
{
    const gad_state_t *s = gad_app_state();
    lv_label_set_text_fmt(s_timeout, "%u s", s->screen_timeout_s);
    lv_label_set_text(s_character, gad_character_name(s->character));

    char saved[GAD_WIFI_MAX_SAVED][GAD_WIFI_SSID_LEN];
    int n = gad_platform_wifi_saved(saved, GAD_WIFI_MAX_SAVED);
    if (n == 0) lv_label_set_text(s_wifi, "Add");
    else {
        switch (gad_platform_wifi_status().state) {
        case GAD_WIFI_WAITING:    lv_label_set_text_fmt(s_wifi, "%d saved", n); break;
        case GAD_WIFI_CONNECTING: lv_label_set_text(s_wifi, "Connecting"); break;
        case GAD_WIFI_CONNECTED:  lv_label_set_text(s_wifi, "OK"); break;
        default:                  lv_label_set_text(s_wifi, "Failed"); break;
        }
    }
}
