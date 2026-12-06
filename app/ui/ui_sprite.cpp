// ui_sprite.cpp
#include "ui_sprite.h"
#include "sprites/sprite_icons.h"

// Scene colors: multiplier (hundredths) and addition for red, green, blue.
// Night: darker and bluer. Sunset: warmer, with shadows toward purple.
static const uint8_t TINT[UI_TINT_COUNT][6] = {
    { 100, 100, 100,  0, 0,  0 },          // day: unchanged
    {  90,  72,  74, 18, 6, 22 },          // sunset
    {  66,  68,  80,  4, 7, 18 },          // night
    {  86,  88,  94,  4, 6, 12 },          // overcast day
    {  72,  76,  86,  4, 8, 18 },          // rainy day
};
// Backlight color: orange sun at sunset, light blue moon at night
static const uint8_t RIM[UI_TINT_COUNT][3] = { {0, 0, 0}, {255, 176, 110}, {150, 180, 235}, {0, 0, 0}, {0, 0, 0} };

static uint32_t tint_color(uint32_t argb, int tint)
{
    const uint8_t *k = TINT[tint];
    uint32_t r = (argb >> 16) & 0xFF, g = (argb >> 8) & 0xFF, b = argb & 0xFF;
    r = r * k[0] / 100 + k[3];
    g = g * k[1] / 100 + k[4];
    b = b * k[2] / 100 + k[5];
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return (argb & 0xFF000000u) | (r << 16) | (g << 8) | b;
}

// Blends a color toward the backlight one; t in hundredths
static uint32_t rim_color(uint32_t argb, uint32_t t, int tint)
{
    const uint32_t mr = RIM[tint][0], mg = RIM[tint][1], mb = RIM[tint][2];
    uint32_t r = (argb >> 16) & 0xFF, g = (argb >> 8) & 0xFF, b = argb & 0xFF;
    r = (r * (100 - t) + mr * t) / 100;
    g = (g * (100 - t) + mg * t) / 100;
    b = (b * (100 - t) + mb * t) / 100;
    return (argb & 0xFF000000u) | (r << 16) | (g << 8) | b;
}

void ui_sprite_build(const ui_sprite_t *s, int frame, int scale, lv_image_dsc_t *out)
{
    ui_sprite_build_tinted(s, frame, scale, out, UI_TINT_DAY);
}

void ui_sprite_build_tinted(const ui_sprite_t *s, int frame, int scale, lv_image_dsc_t *out, ui_tint_t tint)
{
    ui_sprite_build_overlay(s, frame, scale, out, tint, NULL);
}

// Color of the extra drawing at pixel (x, y) of the sprite; 0 = nothing, OV_ERASE = pixel removed ('-')
#define OV_ERASE 1u
static uint32_t overlay_at(const ui_overlay_t *ov, int x, int y)
{
    for (; ov; ov = ov->next) {                  // the first drawing that covers the pixel
        int ox = x - ov->x, oy = y - ov->y;
        if (ox < 0 || oy < 0 || ox >= ov->w || oy >= ov->h) continue;
        char ch = ov->rows[oy][ox];
        if (ch == '.') continue;
        if (ch == '-') return OV_ERASE;
        for (int i = 0; ov->keys[i]; i++)
            if (ov->keys[i] == ch) return ov->argb[i];
    }
    return 0;
}

void ui_sprite_build_overlay(const ui_sprite_t *s, int frame, int scale, lv_image_dsc_t *out, ui_tint_t tint,
                             const ui_overlay_t *ov)
{
    const bool rim = tint == UI_TINT_SUNSET || tint == UI_TINT_NIGHT;
    const uint32_t w = s->w * scale, h = s->h * scale, stride = w * 4;
    uint8_t *buf = (uint8_t *)lv_malloc(stride * h);
    LV_ASSERT_MALLOC(buf);
    const uint8_t *src = s->data + (size_t)frame * s->w * s->h;

    for (int y = 0; y < s->h; y++) {
        for (int x = 0; x < s->w; x++) {
            uint8_t idx = src[y * s->w + x];
            uint32_t argb = s->palette[idx];
            uint32_t extra = overlay_at(ov, x, y);
            if (extra == OV_ERASE) { argb = s->palette[0]; idx = 0; }
            else if (extra) { argb = extra; idx = 1; }
            if (idx != 0 && tint != UI_TINT_DAY) {
                uint32_t orig = argb;
                argb = tint_color(argb, tint);
                // backlight: the pixel has empty space on its right (or above, in the right part)
                if (rim) {
                    auto empty = [&](int xx, int yy) {
                        return xx < 0 || yy < 0 || xx >= s->w || yy >= s->h ||
                               (src[yy * s->w + xx] == 0 && overlay_at(ov, xx, yy) == 0) ||
                               overlay_at(ov, xx, yy) == OV_ERASE;
                    };
                    // the moon is top right: the top edges get light only from the left
                    // half onward to the right, the right ones always
                    bool top = (empty(x, y - 1) || empty(x + 1, y - 1)) && x * 5 >= s->w * 2;
                    if (empty(x + 1, y) || top)
                        argb = rim_color(argb, (orig & 0xFFFFFF) == 0 ? 55 : 35, tint);
                }
            }
            // In memory LVGL wants the bytes in the order blue, green, red, alpha
            uint8_t px[4] = {(uint8_t)argb, (uint8_t)(argb >> 8), (uint8_t)(argb >> 16), (uint8_t)(argb >> 24)};
            for (int dy = 0; dy < scale; dy++) {
                uint8_t *row = buf + (y * scale + dy) * stride + x * scale * 4;
                for (int dx = 0; dx < scale; dx++) lv_memcpy(row + dx * 4, px, 4);
            }
        }
    }

    lv_memzero(out, sizeof(*out));
    out->header.magic  = LV_IMAGE_HEADER_MAGIC;
    out->header.cf     = LV_COLOR_FORMAT_ARGB8888;
    out->header.w      = w;
    out->header.h      = h;
    out->header.stride = stride;
    out->data_size     = stride * h;
    out->data          = buf;
}

void ui_sprite_free(lv_image_dsc_t *d)
{
    lv_free((void *)d->data);
    d->data = NULL;
}

// ---------------------------------------------------------------------------
// Icons: created the first time they are needed and kept in memory (they are small: 36x36)
// ---------------------------------------------------------------------------
static const ui_sprite_t ICONS = UI_SPRITE(ICONS);
static lv_image_dsc_t    s_icons[UI_ICON_COUNT];
static bool              s_ready[UI_ICON_COUNT];

const lv_image_dsc_t *ui_icon(int icon)
{
    if (icon < 0 || icon >= UI_ICON_COUNT) icon = 0;
    if (!s_ready[icon]) {
        ui_sprite_build(&ICONS, icon, UI_ICON_SCALE, &s_icons[icon]);
        s_ready[icon] = true;
    }
    return &s_icons[icon];
}

lv_obj_t *ui_icon_create_big(lv_obj_t *parent, int icon, int times)
{
    lv_obj_t *img = ui_icon_create(parent, icon);
    lv_image_set_antialias(img, false);             // scales up without blurring the pixels
    lv_image_set_scale(img, (uint32_t)(256 * times));
    lv_obj_set_size(img, 12 * UI_ICON_SCALE * times, 12 * UI_ICON_SCALE * times);
    lv_image_set_inner_align(img, LV_IMAGE_ALIGN_CENTER);
    return img;
}

lv_obj_t *ui_icon_create(lv_obj_t *parent, int icon)
{
    lv_obj_t *img = lv_image_create(parent);
    lv_image_set_src(img, ui_icon(icon));
    return img;
}
