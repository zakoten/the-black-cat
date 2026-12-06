// ui_sky.cpp
// Home sky and lawn (see ui_sky.h).
#include "ui_sky.h"
#include "ui_common.h"
#include "gad_platform.h"
#include "core/gad_sun.h"
#include <math.h>

#define P        6                         // background pixel
#define HORIZON  350                       // where the lawn starts (like the Home's FLOOR_Y)

typedef struct { float t; uint32_t c; } stop_t;
typedef struct {
    stop_t   stops[4];
    uint8_t  nstops;
    uint8_t  bands;
} gradient_t;
typedef struct { int32_t base_y, amp; float freq, phase; uint32_t color; } hill_t;
// size: 0 large, 1 medium, 2 small (farther: lower in the sky)
typedef struct { int32_t left, top; uint8_t size; uint32_t light, shade; } cloud_t;

typedef struct {
    gradient_t sky;
    bool       sun;
    int32_t    sun_x, sun_y, sun_r;
    uint32_t   sun_core, sun_ring;
    cloud_t    clouds[3];
    uint8_t    nclouds;
    hill_t     hills[2];
    uint32_t   grass, grass_dark, grass_light;
    uint32_t   text, dim;
} look_t;

static const look_t LOOKS[3] = {
    {   // morning
        { { {0, 0x70AAE8}, {0.6f, 0xC4D6EE}, {1, 0xFFD2A8} }, 3, 9 },
        true, 72, 270, 3, 0xFFECA0, 0xFFC878,
        { {220, 120, 0, 0xFFF6F0, 0xECD2D6}, {40, 160, 1, 0xFFF6F0, 0xECD2D6} }, 2,
        { {318, 14, 0.018f, 1.0f, 0x96AAC8}, {336, 8, 0.03f, 2.5f, 0x6E9682} },
        0x569652, 0x407842, 0x78B464,
        0x182242, 0x465478,
    },
    {   // noon: no sun, a cloud in its place
        { { {0, 0x3C8CE6}, {1, 0xB0DCFA} }, 2, 9 },
        false, 0, 0, 0, 0, 0,
        { {300, 132, 1, 0xFFFFFF, 0xCEE2F6}, {30, 120, 0, 0xFFFFFF, 0xCEE2F6},
          {250, 210, 1, 0xFFFFFF, 0xCEE2F6} }, 3,
        { {322, 16, 0.02f, 0.3f, 0x78B096}, {338, 8, 0.035f, 1.9f, 0x5AA064} },
        0x4E984A, 0x3A7A3C, 0x6EB860,
        0x142046, 0x384C78,
    },
    {   // sunset
        { { {0, 0x343478}, {0.45f, 0xB45C84}, {0.8f, 0xF68C60}, {1, 0xFFC46E} }, 4, 10 },
        true, 300, 310, 4, 0xFFD678, 0xFF965A,
        { {40, 150, 0, 0xF09696, 0xAA5A78}, {250, 100, 1, 0xC87896, 0x82466E} }, 2,
        { {320, 16, 0.02f, 2.0f, 0x6E3C64}, {338, 9, 0.032f, 0.5f, 0x463250} },
        0x36463C, 0x28342E, 0x485C46,
        0xFFFFFF, 0xF0D2DC,
    },
};

static const char *const CLOUD[6] = {
    "....WWW.......", "..WWWWWWW.WW..", ".WWWWWWWWWWWW.",
    "WWWWWWWWWWWWWW", "SSWWWWWWWWWWSS", ".SSSSSSSSSSSS.",
};
static const char *const CLOUD_S[4] = { "...WWW...", ".WWWWWWW.", "WWWWWWWWW", ".SSSSSSS." };
static const char *const CLOUD_XS[3] = { ".WWW.", "WWWWW", ".SSS." };
static const char *const *const SHAPES[3] = { CLOUD, CLOUD_S, CLOUD_XS };
static const int SHAPE_H[3] = { 6, 4, 3 };

// Clouds when overcast: many, spread over the whole sky (one over the moon)
#define OVERCAST_N 15
static const cloud_t OVERCAST[OVERCAST_N] = {   // away from the labels at the top (time, battery, streak)
    // close (large), at the top
    {-24, 104, 0, 0, 0}, {256, 96, 0, 0, 0}, {140, 126, 0, 0, 0}, {184, 8, 1, 0, 0}, {84, 92, 1, 0, 0},
    // halfway (medium)
    {30, 172, 1, 0, 0}, {290, 176, 1, 0, 0}, {166, 194, 1, 0, 0}, {-12, 212, 1, 0, 0},
    // far (small), toward the horizon
    {100, 236, 2, 0, 0}, {236, 232, 2, 0, 0}, {24, 256, 2, 0, 0}, {330, 250, 2, 0, 0},
    {180, 266, 2, 0, 0}, {284, 280, 2, 0, 0},
};

static ui_weather_t s_weather = UI_WEATHER_CLEAR;
static bool covered(void) { return s_weather == UI_WEATHER_RAIN || s_weather == UI_WEATHER_SNOW; }
void         ui_sky_set_weather(ui_weather_t w) { s_weather = w; }
ui_weather_t ui_sky_weather(void) { return s_weather; }

// Color in bad weather: toward a grey of the same brightness (slightly bluish)
static uint32_t weathered(uint32_t c)
{
    if (s_weather == UI_WEATHER_CLEAR) return c;
    const bool rain = s_weather == UI_WEATHER_RAIN, snow = s_weather == UI_WEATHER_SNOW;
    const uint32_t r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
    uint32_t lum = (r * 30 + g * 59 + b * 11) / 100 * (rain ? 62 : snow ? 112 : 92) / 100;
    if (lum > 236) lum = 236;
    const uint32_t gr = lum, gg = lum + 4, gb = lum + (rain ? 16 : 12);
    const uint32_t t = rain ? 70 : snow ? 60 : 50;      // how much grey, in hundredths
    uint32_t nr = (r * (100 - t) + gr * t) / 100, ng = (g * (100 - t) + gg * t) / 100,
             nb = (b * (100 - t) + gb * t) / 100;
    if (ng > 255) ng = 255;
    if (nb > 255) nb = 255;
    return (nr << 16) | (ng << 8) | nb;
}

// Full moon (9x9, 6 px pixels), top right: the character's backlight comes from here at night
#define MOON_X   306
#define MOON_Y   112
static const char *const MOON[9] = {
    "..LLLLL..", ".LLLLLLL.", "LLLcLLLLL", "LLLLLLcLL", "LLcLLLLLs",
    "LLLLLLLLs", "LLLLcLLss", ".LLLLLss.", "..LLsss..",
};

ui_sky_t ui_sky_at(int hour)
{
    if (hour >= 6 && hour < 11)  return UI_SKY_MORNING;
    if (hour >= 11 && hour < 17) return UI_SKY_NOON;
    if (hour >= 17 && hour < 20) return UI_SKY_SUNSET;
    return UI_SKY_NIGHT;
}

ui_sky_t ui_sky_now(void)
{
    gad_datetime_t dt = gad_app_datetime();
    float lat, lon;
    if (!gad_platform_location(&lat, &lon)) return ui_sky_at(dt.hour);
    // Sunrise and sunset are computed once a day (and when the position changes)
    static int day_key = -1, rise = 0, set = 0;
    static float last_lat = 1000, last_lon = 1000;
    int key = dt.year * 400 + dt.month * 32 + dt.day;
    if (key != day_key || lat != last_lat || lon != last_lon) {
        int offset = gad_italy_utc_offset_min(dt.year, dt.month, dt.day, 12);
        if (!gad_sun_times(dt.year, dt.month, dt.day, lat, lon, offset, &rise, &set))
            return ui_sky_at(dt.hour);
        day_key = key;
        last_lat = lat;
        last_lon = lon;
    }
    const int m = dt.hour * 60 + dt.minute;
    if (m < rise - 30 || m >= set + 30) return UI_SKY_NIGHT;
    if (m >= set - 60)                   return UI_SKY_SUNSET;
    if (m < rise + 240)                  return UI_SKY_MORNING;
    return UI_SKY_NOON;
}

lv_color_t ui_sky_text(ui_sky_t sky) { return sky == UI_SKY_NIGHT ? ui_pal()->text : lv_color_hex(LOOKS[sky].text); }
lv_color_t ui_sky_dim(ui_sky_t sky)  { return sky == UI_SKY_NIGHT ? ui_pal()->dim : lv_color_hex(LOOKS[sky].dim); }

// ---------------------------------------------------------------------------
// Shared pieces
// ---------------------------------------------------------------------------
// Fixed pseudo-random number for a position: stars and grass are always the same
static uint32_t hash2(int32_t x, int32_t y)
{
    uint32_t h = (uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u;
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    return h;
}

// Rectangle, skipped if outside the area to redraw
// If there is an image to prepare (s_bake) it writes into it, otherwise it draws on the screen
static uint16_t *s_bake = NULL;
static int32_t   s_bake_w, s_bake_h;
static void rect(lv_layer_t *layer, lv_draw_rect_dsc_t *d, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c)
{
    if (s_bake) {
        const uint16_t px = lv_color_to_u16(lv_color_hex(c));
        int32_t x2 = LV_MIN(x + w, s_bake_w), y2 = LV_MIN(y + h, s_bake_h);
        for (int32_t yy = LV_MAX(y, 0); yy < y2; yy++)
            for (int32_t xx = LV_MAX(x, 0); xx < x2; xx++) s_bake[yy * s_bake_w + xx] = px;
        return;
    }
    const lv_area_t *clip = &layer->_clip_area;
    if (x > clip->x2 || y > clip->y2 || x + w <= clip->x1 || y + h <= clip->y1) return;
    d->bg_color = lv_color_hex(c);
    lv_area_t a = { x, y, x + w - 1, y + h - 1 };
    lv_draw_rect(layer, d, &a);
}

static uint32_t lerp(uint32_t a, uint32_t b, float t)
{
    uint32_t out = 0;
    for (int s = 0; s <= 16; s += 8) {
        float ca = (float)((a >> s) & 0xFF), cb = (float)((b >> s) & 0xFF);
        out |= (uint32_t)(ca + (cb - ca) * t) << s;
    }
    return out;
}

static uint32_t grad(const gradient_t *g, float t)
{
    for (int i = 0; i + 1 < g->nstops; i++) {
        const stop_t *s0 = &g->stops[i], *s1 = &g->stops[i + 1];
        if (t <= s1->t) return lerp(s0->c, s1->c, s1->t > s0->t ? (t - s0->t) / (s1->t - s0->t) : 0);
    }
    return g->stops[g->nstops - 1].c;
}

// ---------------------------------------------------------------------------
// Sky
// ---------------------------------------------------------------------------
static void draw_gradient(lv_layer_t *layer, lv_draw_rect_dsc_t *d, const lv_area_t *a, const gradient_t *g)
{
    const int32_t rows = HORIZON / P, cols = lv_area_get_width(a) / P + 1;
    for (int32_t r = 0; r < rows; r++) {
        float t = (float)r / rows;
        int32_t k = (int32_t)(t * g->bands);
        if (k > g->bands - 1) k = g->bands - 1;
        float frac = t * g->bands - k;
        uint32_t c = weathered(grad(g, (float)k / (g->bands - 1)));
        int32_t y = a->y1 + r * P;
        rect(layer, d, a->x1, y, lv_area_get_width(a), P, c);
        if (frac > 0.75f) {                          // checkerboard row toward the next band
            float tn = (float)(k + 1) / (g->bands - 1);
            uint32_t c2 = weathered(grad(g, tn > 1 ? 1 : tn));
            for (int32_t col = r % 2; col < cols; col += 2)
                rect(layer, d, a->x1 + col * P, y, P, P, c2);
        }
    }
}

static void draw_sun(lv_layer_t *layer, lv_draw_rect_dsc_t *d, const lv_area_t *a, const look_t *l)
{
    const int32_t r = l->sun_r;
    for (int32_t j = -r - 1; j <= r + 1; j++) {
        for (int32_t i = -r - 1; i <= r + 1; i++) {
            float dd = sqrtf((i + 0.5f) * (i + 0.5f) + (j + 0.5f) * (j + 0.5f));
            uint32_t c;
            if (dd <= r) c = l->sun_core;
            else if (dd <= r + 1 && ((i + j) & 1) == 0) c = l->sun_ring;   // checkered halo
            else continue;
            rect(layer, d, a->x1 + l->sun_x + i * P, a->y1 + l->sun_y + j * P, P, P, c);
        }
    }
}

// Moonlight on the edges of nearby clouds (at night): the edge pixel takes this color
#define MOON_CX     (MOON_X + 27)                  // center of the moon
#define MOON_CY     (MOON_Y + 27)
#define MOON_REACH  80                             // how far the light reaches on the edges
#define MOON_RIM    0x4A5478

// Gap in the clouds when it rains at night: the moon is behind and only visible from here.
// The edge is a bit irregular and the clouds around have a lit edge.
// Centered on the moon and a bit smaller than it: the clouds cover its edges. If it were bigger
// or shifted you would see a piece of dark sky next to it, which looks like a second moon.
#define GAP_CX  MOON_CX
#define GAP_CY  MOON_CY
#define GAP_R   24
static int32_t gap_r(int32_t x, int32_t y) { return GAP_R + (int32_t)(hash2(x / P, y / P + 50) % 3) * 4 - 4; }
static bool in_gap(int32_t x, int32_t y)
{
    int32_t dx = x - GAP_CX, dy = y - GAP_CY, r = gap_r(x, y);
    return dx * dx + dy * dy < r * r;
}
static bool near_gap(int32_t x, int32_t y)
{
    int32_t dx = x - GAP_CX, dy = y - GAP_CY, r = gap_r(x, y) + P + 2;
    return dx * dx + dy * dy < r * r;
}

// mode: 0 normal, 1 top edges lit by the moon (if close), 2 with the gap
enum { CLOUD_PLAIN, CLOUD_MOONLIT, CLOUD_GAP };
static void draw_cloud(lv_layer_t *layer, lv_draw_rect_dsc_t *d, const lv_area_t *a, const cloud_t *c,
                       uint32_t light, uint32_t shade, int mode = CLOUD_PLAIN)
{
    const char *const *rows = SHAPES[c->size];
    const int n = SHAPE_H[c->size];
    for (int j = 0; j < n; j++)
        for (int i = 0; rows[j][i]; i++) {
            if (rows[j][i] == '.') continue;
            const int32_t px = c->left + i * P + P / 2, py = c->top + j * P + P / 2;   // pixel center
            uint32_t col = rows[j][i] == 'W' ? light : shade;
            if (mode == CLOUD_GAP) {
                if (in_gap(px, py)) continue;                  // the moon is visible from here
                if (near_gap(px, py)) col = MOON_RIM;          // edge of the gap
            } else if (mode == CLOUD_MOONLIT) {
                bool edge = j == 0 || rows[j - 1][i] == '.';   // top edge, toward the moon
                int32_t dx = px - MOON_CX, dy = py - MOON_CY;
                if (edge && dx * dx + dy * dy < MOON_REACH * MOON_REACH) col = MOON_RIM;
            }
            rect(layer, d, a->x1 + c->left + i * P, a->y1 + c->top + j * P, P, P, col);
        }
}

// Rain: the sky is all one cloud. A solid background and rows of staggered clouds on top
// (they give the lumpy "grain"); the last row makes the bottom edge, above the hills.
#define DECK_BOTTOM 276
static void draw_deck(lv_layer_t *layer, lv_draw_rect_dsc_t *d, const lv_area_t *a,
                      uint32_t light, uint32_t shade, bool gap)
{
    // solid background; with the gap, the rows that cross it are drawn pixel by pixel skipping the hole
    const int32_t w = lv_area_get_width(a), fill_h = DECK_BOTTOM - 30;
    const int32_t gy0 = GAP_CY - GAP_R - 2 * P, gy1 = GAP_CY + GAP_R + 2 * P;
    const int32_t gx0 = (GAP_CX - GAP_R - 2 * P) / P * P, gx1 = (GAP_CX + GAP_R + 2 * P) / P * P;
    for (int32_t y = 0; y < fill_h; y += P) {
        if (!gap || y + P <= gy0 || y >= gy1) { rect(layer, d, a->x1, a->y1 + y, w, P, shade); continue; }
        rect(layer, d, a->x1, a->y1 + y, gx0, P, shade);
        rect(layer, d, a->x1 + gx1, a->y1 + y, w - gx1, P, shade);
        for (int32_t x = gx0; x < gx1; x += P) {
            if (in_gap(x + P / 2, y + P / 2)) continue;
            rect(layer, d, a->x1 + x, a->y1 + y, P, P, near_gap(x + P / 2, y + P / 2) ? MOON_RIM : shade);
        }
    }
    // rows from the top (darker) to the bottom (lighter): each row covers the shadow of the one above
    // Perspective: at the top the clouds are close (large, wide rows), going down toward
    // the horizon they are far (smaller and denser). And to avoid monotony each lump
    // is shifted a bit and has its own tone, lighter or darker than the row.
    static const int32_t ROW_STEP[3] = { 30, 20, 13 }, X_STEP[3] = { 60, 40, 24 };
    int r = 0;
    for (int32_t y = -12; y < DECK_BOTTOM - 20; r++) {
        const uint8_t size = y < 84 ? 0 : y < 176 ? 1 : 2;
        float t = 0.25f + 0.75f * (float)(y + 12) / DECK_BOTTOM;
        int k = 0;
        for (int32_t x = -48 + (int32_t)(hash2(r, 3) % 40); x < w; k++) {
            uint32_t h = hash2(k, r + 17);
            float tone = t + ((int)(h >> 4) % 5 - 2) * 0.10f;
            if (tone < 0.05f) tone = 0.05f;
            if (tone > 1.0f) tone = 1.0f;
            uint32_t top = lerp(shade, light, tone), under = lerp(shade, light, tone * 0.45f);
            int32_t dy = size == 2 ? 0 : (int32_t)((h >> 8) % 3) * P - P;   // up and down by one pixel
            cloud_t c = { x, y + dy, size, 0, 0 };
            draw_cloud(layer, d, a, &c, top, under, gap ? CLOUD_GAP : CLOUD_PLAIN);
            x += X_STEP[size] + (int32_t)((h >> 12) % 3) * P;
        }
        y += ROW_STEP[size];
    }
}

static void draw_moon(lv_layer_t *layer, lv_draw_rect_dsc_t *d, const lv_area_t *a)
{
    // L light, c craters, s side in shadow
    for (int j = 0; j < 9; j++)
        for (int i = 0; i < 9; i++) {
            char ch = MOON[j][i];
            if (ch == '.') continue;
            rect(layer, d, a->x1 + MOON_X + i * P, a->y1 + MOON_Y + j * P, P, P,
                 ch == 'L' ? 0xE2E6F2 : ch == 'c' ? 0xBCC2D6 : 0xA8AFC6);
        }
}

static void draw_hills(lv_layer_t *layer, lv_draw_rect_dsc_t *d, const lv_area_t *a, const hill_t *h)
{
    for (int32_t x = 0; x <= lv_area_get_width(a); x += P) {
        float v = sinf(x * h->freq + h->phase) * 0.6f + sinf(x * h->freq * 2.3f + h->phase * 1.7f) * 0.4f;
        int32_t top = h->base_y - (int32_t)(v * h->amp);
        top = (top >= 0 ? top / P : (top - P + 1) / P) * P;     // always on the 6 px grid
        if (top < HORIZON) rect(layer, d, a->x1 + x, a->y1 + top, P, HORIZON - top, weathered(h->color));
    }
}

static void draw_night(lv_layer_t *layer, lv_draw_rect_dsc_t *d, const lv_area_t *a)
{
    const ui_palette_t *p = ui_pal();
    if (covered()) return;                            // with rain or snow no stars
    // stars: few, never behind the labels at the top nor on the moon
    const int32_t q = UI_PX, cell = 10 * UI_PX;
    const uint32_t faint = lv_color_to_u32(lv_color_mix(p->dim, p->bg, 110)) & 0xFFFFFF;
    const uint32_t clear = lv_color_to_u32(lv_color_mix(p->text, p->bg, 200)) & 0xFFFFFF;
    const uint32_t cross = lv_color_to_u32(lv_color_mix(p->dim, p->bg, 150)) & 0xFFFFFF;
    for (int32_t cy = 0; cy + cell <= HORIZON - 4 * q; cy += cell) {
        for (int32_t cx = 0; cx + cell <= lv_area_get_width(a); cx += cell) {
            uint32_t h = hash2(cx / cell, cy / cell);
            if (h % 100 >= (s_weather == UI_WEATHER_CLEAR ? 30u : 8u)) continue;   // overcast: few stars
            int32_t x = cx + (int32_t)((h >> 8) % 8) * q, y = cy + (int32_t)((h >> 12) % 8) * q;
            if (y < 100 && (x < 230 || x > 260)) continue;
            if (x > MOON_X - 12 && x < MOON_X + 9 * P + 12 && y > MOON_Y - 12 && y < MOON_Y + 9 * P + 12) continue;
            uint32_t kind = (h >> 16) % 10;
            if (kind < 6) {
                rect(layer, d, a->x1 + x, a->y1 + y, q, q, faint);
            } else if (kind < 9) {
                rect(layer, d, a->x1 + x, a->y1 + y, q, q, clear);
            } else {
                rect(layer, d, a->x1 + x - q, a->y1 + y, 3 * q, q, cross);
                rect(layer, d, a->x1 + x, a->y1 + y - q, q, 3 * q, cross);
                rect(layer, d, a->x1 + x, a->y1 + y, q, q, 0xFFFFFF);
            }
        }
    }
}

void ui_sky_draw(lv_layer_t *layer, const lv_area_t *a, ui_sky_t sky)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    const bool clear = s_weather == UI_WEATHER_CLEAR, rain = covered();   // rain: sky fully covered
    if (sky == UI_SKY_NIGHT) {                         // the night blue is already below
        // night clouds: just lighter than the sky, never "from another scene"
        const bool snow = s_weather == UI_WEATHER_SNOW;
        const uint32_t nl = snow ? 0x161C32 : rain ? 0x0D1122 : 0x121830,
                       ns = snow ? 0x0E1223 : rain ? 0x080B17 : 0x0B0F1E;
        // the moon is always BEHIND the clouds: it is drawn before them
        draw_night(layer, &d, a);
        draw_moon(layer, &d, a);
        if (rain) {
            draw_deck(layer, &d, a, nl, ns, true);       // visible only through the gap
        } else if (!clear) {
            for (int i = 0; i < OVERCAST_N; i++) draw_cloud(layer, &d, a, &OVERCAST[i], nl, ns, CLOUD_MOONLIT);
            // the moon peeks out: two clouds pass in front of it and cover its lower part
            static const cloud_t FRONT[2] = { {MOON_X - 30, MOON_Y + 28, 1, 0, 0}, {MOON_X + 18, MOON_Y + 34, 1, 0, 0} };
            for (int i = 0; i < 2; i++) draw_cloud(layer, &d, a, &FRONT[i], nl, ns, CLOUD_MOONLIT);
        }
        return;
    }
    const look_t *l = &LOOKS[sky];
    draw_gradient(layer, &d, a, &l->sky);
    if (clear) {
        if (l->sun) draw_sun(layer, &d, a, l);
        for (int i = 0; i < l->nclouds; i++)
            draw_cloud(layer, &d, a, &l->clouds[i], l->clouds[i].light, l->clouds[i].shade);
    } else {
        // overcast: clouds with the colors of the hour turned grey. With rain the sky is all one
        // cloud, otherwise many scattered clouds. At sunset the sun stays on the horizon
        // (the clouds do not reach there); by day it is hidden
        if (sky == UI_SKY_SUNSET && l->sun) draw_sun(layer, &d, a, l);
        const uint32_t light = weathered(l->clouds[0].light), shade = weathered(l->clouds[0].shade);
        if (rain) draw_deck(layer, &d, a, light, shade, false);
        else for (int i = 0; i < OVERCAST_N; i++) draw_cloud(layer, &d, a, &OVERCAST[i], light, shade);
    }
    for (int i = 0; i < 2; i++) draw_hills(layer, &d, a, &l->hills[i]);
}

// ---------------------------------------------------------------------------
// Lawn: base, grass blades on top (0-2 pixels of 3 tall) and small spots
// ---------------------------------------------------------------------------
void ui_sky_draw_ground(lv_layer_t *layer, const lv_area_t *a, int32_t blade_px, ui_sky_t sky, bool body)
{
    uint32_t base = 0x030409, deep = 0x010204, light = 0;         // night: almost black
    if (s_weather == UI_WEATHER_SNOW) {
        // snow: white by day, pinkish at sunset, dark blue at night
        static const uint32_t SNOW[4][3] = {
            { 0xE4EAF4, 0xC6D2E4, 0xFFFFFF }, { 0xE4EAF4, 0xC6D2E4, 0xFFFFFF },
            { 0xC9AFC0, 0xA88EA4, 0xE4CCD8 }, { 0x222840, 0x181C30, 0x30385A },
        };
        base = SNOW[sky][0]; deep = SNOW[sky][1]; light = SNOW[sky][2];
    } else if (sky != UI_SKY_NIGHT) {
        base = weathered(LOOKS[sky].grass); deep = weathered(LOOKS[sky].grass_dark);
        light = weathered(LOOKS[sky].grass_light);
    }
    const int32_t q = UI_PX, top = a->y1 + blade_px;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    if (body) rect(layer, &d, a->x1, top, lv_area_get_width(a), a->y2 - top + 1, base);
    for (int32_t gx = 0; gx * q < lv_area_get_width(a); gx++) {
        uint32_t h = hash2(gx, 7);
        int32_t blade = (int32_t)(h % 4 == 3 ? 2 : h % 4 == 2 ? 1 : 0);
        if (blade) rect(layer, &d, a->x1 + gx * q, top - blade * q, q, blade * q, base);
        for (int32_t gy = 2; body && top + gy * q <= a->y2; gy++) {
            uint32_t k = hash2(gx, gy) % 12;
            if (k == 0) rect(layer, &d, a->x1 + gx * q, top + gy * q, q, q, deep);
            else if (k == 5 && light) rect(layer, &d, a->x1 + gx * q, top + gy * q, q, q, light);
        }
    }
}

// ---------------------------------------------------------------------------
// Ready-made scene: sky and lawn are thousands of small squares, too many to redraw every
// frame. They are drawn once into an image (and again only if time or weather change).
// If memory is short it returns NULL and the Home draws as before.
// ---------------------------------------------------------------------------
const lv_image_dsc_t *ui_sky_bake(ui_sky_t sky, int32_t w, int32_t h)
{
    static lv_image_dsc_t img;
    if (!img.data) {
        lv_memzero(&img, sizeof(img));
        img.data = (const uint8_t *)lv_malloc((size_t)w * h * 2);
        if (!img.data) return NULL;
        img.header.magic  = LV_IMAGE_HEADER_MAGIC;
        img.header.cf     = LV_COLOR_FORMAT_RGB565;
        img.header.w      = w;
        img.header.h      = h;
        img.header.stride = w * 2;
        img.data_size     = (uint32_t)w * h * 2;
    }
    s_bake = (uint16_t *)img.data;
    s_bake_w = w;
    s_bake_h = h;
    rect(NULL, NULL, 0, 0, w, h, lv_color_to_u32(ui_pal()->bg) & 0xFFFFFF);
    lv_area_t top = { 0, 0, w - 1, HORIZON - 1 }, ground = { 0, HORIZON, w - 1, h - 1 };
    ui_sky_draw(NULL, &top, sky);
    // The grass blades that stick out are drawn by the Home: they are in front of the telescope
    ui_sky_draw_ground(NULL, &ground, 0, sky, true);
    s_bake = NULL;
    return &img;
}

// ---------------------------------------------------------------------------
// Rain: pixel drops at 45 degrees falling diagonally, at different speeds
// ---------------------------------------------------------------------------
#define RAIN_DROPS 80
#define SNOW_FLAKES 64
static void draw_snow(lv_layer_t *layer, const lv_area_t *a, uint32_t step, ui_sky_t sky)
{
    // 3x3 flakes (some 6x6, closer) falling slowly and swaying sideways
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    const uint32_t col = sky == UI_SKY_NIGHT ? 0xB4BED8 : 0xFFFFFF;
    const int32_t w = lv_area_get_width(a), rows = (lv_area_get_height(a) + 30) / UI_PX;
    for (uint32_t i = 0; i < SNOW_FLAKES; i++) {
        uint32_t hs = hash2((int32_t)i, 57);
        const bool big = hs % 7 == 0;
        int32_t speed = 1 + (int32_t)((hs >> 12) % 2) + (big ? 1 : 0);   // 3 px pixels per frame
        int32_t y = (int32_t)(((hs >> 4) % (uint32_t)rows + step * (uint32_t)speed) % (uint32_t)rows) * UI_PX - 15;
        int32_t sway = ((step / 3 + i) % 4) < 2 ? 0 : UI_PX;            // sways by one pixel
        int32_t x = (int32_t)(hs % (uint32_t)w) / UI_PX * UI_PX + sway;
        int32_t sz = big ? 2 * UI_PX : UI_PX;
        rect(layer, &d, a->x1 + x, a->y1 + y, sz, sz, col);
    }
}

void ui_sky_draw_precip(lv_layer_t *layer, const lv_area_t *a, uint32_t step, ui_sky_t sky)
{
    if (s_weather == UI_WEATHER_SNOW) { draw_snow(layer, a, step, sky); return; }
    if (s_weather != UI_WEATHER_RAIN) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    const uint32_t col = sky == UI_SKY_NIGHT ? 0x6C7CA8 : 0xC4D2EC;
    const int32_t w = lv_area_get_width(a), h = lv_area_get_height(a) + 30;
    for (uint32_t i = 0; i < RAIN_DROPS; i++) {
        uint32_t hs = hash2((int32_t)i, 91);
        int32_t speed = 6 + (int32_t)((hs >> 12) % 3);                 // 3 px pixels per frame
        // the drop falls at 45 degrees to the left: as far as it falls, it moves left.
        // Position on a "stretched" grid (h + w) so it comes back from the right when it leaves
        int32_t travel = (int32_t)(((hs >> 4) % (uint32_t)(h / UI_PX) + step * (uint32_t)speed) % (uint32_t)(h / UI_PX));
        int32_t y = travel * UI_PX - 15;
        int32_t x = (((int32_t)(hs % (uint32_t)(w / UI_PX)) - travel) % (w / UI_PX) + w / UI_PX) % (w / UI_PX) * UI_PX;
        // drop at 45 degrees: three pixels diagonally, like the direction it falls
        for (int k = 0; k < 3; k++)
            rect(layer, &d, a->x1 + x - k * UI_PX, a->y1 + y + k * UI_PX, UI_PX, UI_PX, col);
    }
}
