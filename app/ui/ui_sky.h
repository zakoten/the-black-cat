// ui_sky.h
// The Home sky and lawn follow the real sun. The device knows where it is (it asks
// the internet, see gad_platform_location) and computes the day's sunrise and sunset (core/gad_sun.h):
//   night        until half an hour before sunrise     almost black blue, stars and full moon
//   morning      from half an hour before sunrise to 4 hours after   light blue and peach, low sun
//   noon         until one hour before sunset     full blue with white clouds
//   sunset       from one hour before to half an hour after sunset   from purple to orange
//   night        after
// If the position is not known yet: morning 6-11, noon 11-17, sunset 17-20.
// All in pixel art: the sky is in 6 px bands with a checkerboard row between one band
// and the next, clouds, sun and hills in 6 px pixels (like telescope and moon).
#pragma once

#include "lvgl.h"

typedef enum { UI_SKY_MORNING, UI_SKY_NOON, UI_SKY_SUNSET, UI_SKY_NIGHT } ui_sky_t;

// Weather: clear (as above), cloudy (greyer colors, many clouds, no sun, few
// stars), rain (sky fully covered, drops at 45 degrees) or snow (light covered sky,
// white lawn, slowly falling flakes; the character puts on the wool hat)
typedef enum { UI_WEATHER_CLEAR, UI_WEATHER_CLOUDY, UI_WEATHER_RAIN, UI_WEATHER_SNOW, UI_WEATHER_COUNT } ui_weather_t;
void         ui_sky_set_weather(ui_weather_t w);
ui_weather_t ui_sky_weather(void);

ui_sky_t ui_sky_at(int hour);           // time only (when the position is unknown)
ui_sky_t ui_sky_now(void);              // with today's real sunrise and sunset

// Sky inside area a (as tall as the horizon). Draws only what is needed in the clip.
void ui_sky_draw(lv_layer_t *layer, const lv_area_t *a, ui_sky_t sky);
// Lawn inside area a; the grass blades stick out blade_px above a->y1 + blade_px
// (body = false: only the grass blades that stick out)
void ui_sky_draw_ground(lv_layer_t *layer, const lv_area_t *a, int32_t blade_px, ui_sky_t sky, bool body);
// Sky and lawn in a ready image, to redraw quickly; NULL if memory is short
const lv_image_dsc_t *ui_sky_bake(ui_sky_t sky, int32_t w, int32_t h);

// Colors of the labels over the sky (time, date, battery, streak)
// Rain or snow over the whole area a (by weather); step grows by 1 every frame
void ui_sky_draw_precip(lv_layer_t *layer, const lv_area_t *a, uint32_t step, ui_sky_t sky);

lv_color_t ui_sky_text(ui_sky_t sky);
lv_color_t ui_sky_dim(ui_sky_t sky);
