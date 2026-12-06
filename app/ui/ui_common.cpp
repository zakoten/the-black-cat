// ui_common.cpp
#include "ui_common.h"
#include <stdio.h>

// "Night blue" dark theme: almost black background (on AMOLED black costs very little),
// night blue boxes and blue details. The character's black outline stays visible because
// the background is a very dark blue, not pure black.
static const ui_palette_t PAL_DARK = {
    lv_color_hex(0x060914), lv_color_hex(0x10162C), lv_color_hex(0xFFFFFF),
    lv_color_hex(0x9AA3BE), lv_color_hex(0x4F6BD8), lv_color_hex(0x1D2645),
    lv_color_hex(0xFFB547),
};
// A single theme: the Home changes sky with the time, the other pages stay night blue
const ui_palette_t *ui_pal(void)
{
    return &PAL_DARK;
}

lv_obj_t *ui_plain(lv_obj_t *parent)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    return o;
}

// Color of what is behind an object: the first "parent" with a solid background
// (e.g. a bar inside the Home panel has the panel color behind it)
static lv_color_t color_behind(lv_obj_t *o)
{
    for (lv_obj_t *p = lv_obj_get_parent(o); p; p = lv_obj_get_parent(p)) {
        if (lv_obj_get_style_bg_opa(p, LV_PART_MAIN) >= LV_OPA_COVER)
            return lv_obj_get_style_bg_color(p, LV_PART_MAIN);
    }
    return ui_pal()->bg;
}

// "Stepped" corners of pixel-art boxes and bars: after LVGL has drawn
// the object (background + black border of UI_PX), the corner is covered with the color behind
// and a small black square is added further in. Result: the corner is rounded in pixels.
static void pixel_corners_cb(lv_event_t *e)
{
    lv_obj_t *o = (lv_obj_t *)lv_event_get_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(o, &a);

    lv_draw_rect_dsc_t cut, dot;
    lv_draw_rect_dsc_init(&cut);
    lv_draw_rect_dsc_init(&dot);
    cut.bg_color = color_behind(o);
    dot.bg_color = lv_color_black();

    const int32_t px = UI_PX;
    const int32_t xs[2] = {a.x1, a.x2 - px + 1}, ys[2] = {a.y1, a.y2 - px + 1};
    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 2; j++) {
            lv_area_t c = {xs[i], ys[j], xs[i] + px - 1, ys[j] + px - 1};
            lv_draw_rect(layer, &cut, &c);
            int32_t dx = i == 0 ? px : -px, dy = j == 0 ? px : -px;
            lv_area_t d = {c.x1 + dx, c.y1 + dy, c.x2 + dx, c.y2 + dy};
            lv_draw_rect(layer, &dot, &d);
        }
    }
}

lv_obj_t *ui_card(lv_obj_t *parent)
{
    lv_obj_t *o = ui_plain(parent);
    lv_obj_set_style_bg_color(o, ui_pal()->card, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, 0, 0);
    lv_obj_set_style_border_width(o, UI_PX, 0);
    lv_obj_set_style_border_color(o, lv_color_black(), 0);
    lv_obj_add_event_cb(o, pixel_corners_cb, LV_EVENT_DRAW_POST, NULL);
    return o;
}

lv_obj_t *ui_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, const char *text)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, color, 0);
    lv_label_set_text(l, text);
    return l;
}

lv_obj_t *ui_title(lv_obj_t *tile, const char *text)
{
    lv_obj_t *l = ui_label(tile, &pixelify_32, ui_pal()->text, text);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, 28);
    return l;
}

lv_obj_t *ui_bar(lv_obj_t *parent, lv_color_t color)
{
    lv_obj_t *b = lv_bar_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_height(b, 6 * UI_PX);             // bars in whole "pixels", with a black outline
    lv_obj_set_style_border_width(b, UI_PX, 0);
    lv_obj_set_style_border_color(b, lv_color_black(), 0);
    lv_obj_set_style_border_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(b, UI_PX, 0);       // the indicator stays inside the outline
    lv_obj_set_style_radius(b, 0, 0);
    lv_obj_set_style_bg_color(b, ui_pal()->track, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(b, 0, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(b, color, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_bar_set_range(b, 0, 1000);
    lv_obj_remove_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(b, pixel_corners_cb, LV_EVENT_DRAW_POST, NULL);   // corners rounded in pixels
    return b;
}

void ui_fmt_thousands(char *buf, size_t size, uint32_t v)
{
    if (v >= 1000000u)
        snprintf(buf, size, "%u,%03u,%03u", v / 1000000u, (v / 1000u) % 1000u, v % 1000u);
    else if (v >= 1000u)
        snprintf(buf, size, "%u,%03u", v / 1000u, v % 1000u);
    else
        snprintf(buf, size, "%u", v);
}

lv_obj_t *ui_row(lv_obj_t *parent, const char *name, lv_obj_t **value_label)
{
    lv_obj_t *row = ui_card(parent);
    lv_obj_set_size(row, UI_W, 56);
    lv_obj_set_style_pad_hor(row, 20, 0);

    lv_obj_t *n = ui_label(row, &pixelify_24, ui_pal()->text, name);
    lv_obj_align(n, LV_ALIGN_LEFT_MID, 0, 0);

    lv_obj_t *v = ui_label(row, &pixelify_24, ui_pal()->dim, "");
    lv_obj_align(v, LV_ALIGN_RIGHT_MID, 0, 0);
    if (value_label) *value_label = v;
    return row;
}

lv_obj_t *ui_overlay(void)
{
    const ui_palette_t *p = ui_pal();
    lv_obj_t *ov = ui_plain(lv_layer_top());
    lv_obj_set_size(ov, GAD_SCREEN_W, GAD_SCREEN_H);
    lv_obj_set_style_bg_color(ov, p->bg, 0);
    lv_obj_set_style_bg_opa(ov, LV_OPA_COVER, 0);
    lv_obj_add_flag(ov, LV_OBJ_FLAG_CLICKABLE);    // blocks taps to the screen below
    return ov;
}

lv_obj_t *ui_button(lv_obj_t *parent, const char *text, int32_t w, int32_t h, lv_event_cb_t cb, void *user_data)
{
    lv_obj_t *b = ui_card(parent);
    lv_obj_set_size(b, w, h);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(b, ui_pal()->track, LV_STATE_PRESSED);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user_data);
    lv_obj_center(ui_label(b, &pixelify_24, ui_pal()->text, text));
    return b;
}
