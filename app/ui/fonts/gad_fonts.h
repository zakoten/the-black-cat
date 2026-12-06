// gad_fonts.h
// Pixelify Sans font (OFL license, in art/fonts) converted for LVGL with lv_font_conv:
// 1 bit per pixel, so no smoothing on the edges, like pixel art.
// Sizes are multiples of 8 because the font is drawn on that grid.
// To regenerate them: tools\make_fonts.cmd
#pragma once

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

LV_FONT_DECLARE(pixelify_16)   // small text
LV_FONT_DECLARE(pixelify_24)   // normal text, values
LV_FONT_DECLARE(pixelify_32)   // titles
LV_FONT_DECLARE(pixelify_48)   // clock

#ifdef __cplusplus
}
#endif
