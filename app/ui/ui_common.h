// ui_common.h
// Pieces shared between screens: theme colors and small "building blocks".
#pragma once

#include "lvgl.h"
#include "gad_app.h"
#include "fonts/gad_fonts.h"

typedef struct {
    lv_color_t bg;       // background (in dark mode a very dark grey-blue, not black: see ui_common.cpp)
    lv_color_t card;     // boxes
    lv_color_t text;
    lv_color_t dim;      // secondary text
    lv_color_t accent;   // color of the character and the details
    lv_color_t track;    // bar background
    lv_color_t happy;    // happiness bar
} ui_palette_t;

const ui_palette_t *ui_pal(void);

#define UI_PAD      16   // side margin
#define UI_PX       3    // one interface "pixel" (borders, corners, bars)
#define UI_W        (GAD_SCREEN_W - 2 * UI_PAD)

lv_obj_t *ui_plain(lv_obj_t *parent);                       // empty object with no style
lv_obj_t *ui_card(lv_obj_t *parent);                        // rounded box
lv_obj_t *ui_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, const char *text);
lv_obj_t *ui_title(lv_obj_t *tile, const char *text);       // title at the top of the screen
lv_obj_t *ui_bar(lv_obj_t *parent, lv_color_t color);
void      ui_fmt_thousands(char *buf, size_t size, uint32_t value);   // 12345 -> "12,345"

// Full-screen screen above the others (on the top layer), with the theme background
lv_obj_t *ui_overlay(void);
// Pixel button: clickable box with a label in the middle
lv_obj_t *ui_button(lv_obj_t *parent, const char *text, int32_t w, int32_t h, lv_event_cb_t cb, void *user_data);

// A clickable row "name ........ value" (Settings, Stats)
lv_obj_t *ui_row(lv_obj_t *parent, const char *name, lv_obj_t **value_label);

// Each screen has a function to create itself and one to update itself
void ui_home_create(lv_obj_t *tile);      void ui_home_refresh(void);
void ui_tasks_create(lv_obj_t *tile);     void ui_tasks_refresh(void);
void ui_stats_create(lv_obj_t *tile);     void ui_stats_refresh(void);
void ui_messages_create(lv_obj_t *tile);  void ui_messages_refresh(void);
void ui_settings_create(lv_obj_t *tile);  void ui_settings_refresh(void);

void ui_home_level_up(bool new_phase);
void ui_home_stats_open(bool open, bool anim);   // Home stats panel (swipe up)
void ui_wifi_open(void);                  // Settings > Wi-Fi (ui_wifi.cpp)
void ui_focus_open(void);                 // focus timer (ui_focus.cpp)
void ui_words_open(void);                 // written words keypad (ui_words.cpp)
