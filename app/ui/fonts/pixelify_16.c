/*******************************************************************************
 * Size: 16 px
 * Bpp: 1
 * Opts: --font art/fonts/PixelifySans.ttf -r 0x20-0x7E --size 16 --bpp 1 --format lvgl --lv-include lvgl.h --lv-font-name pixelify_16 --no-compress -o app/ui/fonts/pixelify_16.c
 ******************************************************************************/

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl.h"
#endif

#ifndef PIXELIFY_16
#define PIXELIFY_16 1
#endif

#if PIXELIFY_16

/*-----------------
 *    BITMAPS
 *----------------*/

/*Store the image of the glyphs*/
static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {
    0x00, 0xff, 0xfc, 0x30, 0xd9, 0x30, 0x63, 0x31, 0x98, 0xdf, 0xf6, 0x33, 0x19, 0x8d, 0xff, 0x63,
    0x31, 0x80, 0x18, 0x18, 0x7c, 0xc3, 0xc0, 0xc0, 0x7c, 0x03, 0x03, 0xc3, 0x44, 0x7c, 0x18, 0x18,
    0x60, 0x66, 0x04, 0xf8, 0xc6, 0x30, 0x06, 0x00, 0x40, 0x0c, 0x63, 0x1f, 0x20, 0x66, 0x06, 0x7c,
    0x22, 0x30, 0xcd, 0x81, 0x81, 0x41, 0xb1, 0x86, 0x45, 0x3e, 0xc0, 0xcc, 0x18, 0xc6, 0xc6, 0x73,
    0x18, 0x63, 0x18, 0x31, 0x8c, 0xc6, 0x30, 0xc6, 0x3c, 0x63, 0x63, 0x19, 0x8c, 0x60, 0xdc, 0x18,
    0x30, 0x67, 0xf1, 0x83, 0x06, 0x00, 0xcc, 0xf8, 0xc0, 0x04, 0x30, 0x86, 0x10, 0xc2, 0x18, 0x43,
    0x00, 0x7c, 0x44, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0x7c, 0x63, 0x36, 0x31, 0x8c, 0x63,
    0x18, 0xc0, 0x7e, 0x01, 0x01, 0x01, 0x7e, 0x80, 0x80, 0x80, 0x80, 0xff, 0x7c, 0xc3, 0x03, 0x03,
    0x7c, 0x03, 0x03, 0xc3, 0x44, 0x7c, 0x07, 0x0b, 0x1b, 0x63, 0xc3, 0xc3, 0xff, 0x03, 0x03, 0x03,
    0xff, 0xff, 0xc0, 0xc0, 0xfc, 0xfc, 0x03, 0x03, 0xfc, 0xfc, 0x7c, 0x44, 0xc3, 0xc0, 0xfc, 0xc4,
    0xc3, 0xc3, 0xc3, 0x7c, 0x7c, 0x44, 0xc3, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x7c, 0xc3,
    0xc3, 0xc3, 0x7c, 0x44, 0xc3, 0xc3, 0xc3, 0x7c, 0x7c, 0xc3, 0xc3, 0xc3, 0x7f, 0x03, 0x03, 0xc3,
    0x44, 0x7c, 0xc3, 0xc3, 0x14, 0x03, 0x0c, 0x08, 0x18, 0x60, 0xc0, 0x40, 0x60, 0x18, 0x08, 0x0c,
    0x03, 0xfc, 0x00, 0x3f, 0xc0, 0x60, 0x20, 0x18, 0x0c, 0x03, 0x04, 0x0c, 0x18, 0x20, 0x60, 0xc0,
    0x7c, 0xc3, 0xc3, 0xc3, 0x1c, 0x18, 0x18, 0x00, 0x00, 0x18, 0x38, 0x44, 0x82, 0x91, 0xaa, 0xd4,
    0x30, 0x18, 0x28, 0x6c, 0xc3, 0xc3, 0xc3, 0xff, 0xc3, 0xc3, 0xc3, 0x7c, 0xc3, 0xc3, 0xc3, 0xdc,
    0xc4, 0xc3, 0xc3, 0xc3, 0x7c, 0x7c, 0xc3, 0xc3, 0xc3, 0xc0, 0xc0, 0xc3, 0xc3, 0xc3, 0x7c, 0xf0,
    0xd0, 0xcc, 0xc3, 0xc3, 0xc3, 0xc3, 0xcc, 0xd0, 0xf0, 0x7c, 0x44, 0xc3, 0xc0, 0xf8, 0xc0, 0xc0,
    0xc3, 0x44, 0x7c, 0xfc, 0xc4, 0xc3, 0xc0, 0xf8, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0x7c, 0x44, 0xc3,
    0xc3, 0xdb, 0xc8, 0xc7, 0xc3, 0xc3, 0x7c, 0xc3, 0xc3, 0xc3, 0xdb, 0xff, 0xc3, 0xc3, 0xc3, 0xc3,
    0xc3, 0xfb, 0x18, 0xc6, 0x31, 0x8c, 0x67, 0xc0, 0x7c, 0x03, 0x03, 0x03, 0x03, 0x03, 0xc3, 0xc3,
    0xc3, 0x7c, 0x63, 0x44, 0xcc, 0xd8, 0xe0, 0xe0, 0xd8, 0xcc, 0xc4, 0xc3, 0xc0, 0xc0, 0xc0, 0xc0,
    0xc0, 0xc0, 0xc0, 0xc3, 0x44, 0x7c, 0x61, 0x8c, 0x33, 0x6d, 0xed, 0xbd, 0xf7, 0x98, 0xf3, 0x1e,
    0x63, 0xc0, 0x78, 0x0c, 0xc3, 0xc3, 0xe3, 0xdb, 0xdb, 0xdb, 0xdb, 0xc7, 0xc3, 0xc3, 0x7c, 0x44,
    0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0x7c, 0x7c, 0x44, 0xc3, 0xc3, 0xc3, 0xc3, 0xfc, 0xc0,
    0xc0, 0xc0, 0x7c, 0x44, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0x7c, 0x18, 0x18, 0x0c, 0x7c,
    0x44, 0xc3, 0xc3, 0xc3, 0xc3, 0xfc, 0xd8, 0xd8, 0xc6, 0x7c, 0xc3, 0xc0, 0xc0, 0x7c, 0x03, 0x03,
    0xc3, 0x44, 0x7c, 0x7c, 0x5c, 0xdb, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0xc3, 0xc3, 0xc3,
    0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0x44, 0x7c, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0x6c, 0x6c, 0x6c,
    0x18, 0xc0, 0x78, 0x0f, 0x31, 0xe6, 0x3c, 0xc7, 0xbe, 0xf6, 0xde, 0xdb, 0x61, 0x8c, 0x30, 0xc3,
    0x6c, 0x6c, 0x6c, 0x18, 0x28, 0x6c, 0x6c, 0x6c, 0xc3, 0xc3, 0xc3, 0xc3, 0x6c, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0xfc, 0xc3, 0xc3, 0x03, 0x7c, 0x40, 0xc0, 0xc3, 0xc3, 0x7f, 0x3e, 0x31, 0x8c,
    0x63, 0x18, 0xc1, 0xce, 0xc1, 0x06, 0x08, 0x30, 0x41, 0x82, 0x0c, 0x10, 0xe0, 0xc6, 0x31, 0x8c,
    0x63, 0x1f, 0x38, 0x70, 0xf8, 0xd0, 0x7c, 0x61, 0xb0, 0xd8, 0x6c, 0x32, 0x29, 0xf6, 0xc0, 0xc0,
    0xc0, 0xfc, 0xc3, 0xc3, 0xc3, 0xc3, 0x44, 0x7c, 0x7c, 0xc3, 0xc0, 0xc0, 0xc3, 0x44, 0x7c, 0x03,
    0x03, 0x03, 0x7f, 0xc3, 0xc3, 0xc3, 0xc3, 0x44, 0x7c, 0x7c, 0xc3, 0xc0, 0xf8, 0xc3, 0x44, 0x7c,
    0x7c, 0x44, 0xc3, 0xc0, 0xf8, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0x7c, 0xc3, 0xc3, 0xc3, 0x7f, 0x03,
    0x03, 0xc3, 0x44, 0x7c, 0xc0, 0xc0, 0xc0, 0xdc, 0xe3, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xff,
    0xf0, 0x0c, 0x30, 0xc3, 0x0f, 0x33, 0x80, 0xc0, 0xc0, 0xc0, 0xc3, 0xdc, 0xe0, 0xe0, 0xdc, 0xc4,
    0xc3, 0xff, 0xff, 0xf0, 0xf3, 0x99, 0x8f, 0x31, 0xe6, 0x3c, 0xc7, 0x98, 0xf3, 0x18, 0xfc, 0xc3,
    0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0x7c, 0xc3, 0xc3, 0xc3, 0xc3, 0x44, 0x7c, 0x7c, 0x44, 0xc3, 0xc3,
    0xc3, 0xc3, 0xfc, 0xc0, 0xc0, 0xc0, 0x7c, 0x44, 0xc3, 0xc3, 0xc3, 0xc3, 0x7f, 0x03, 0x03, 0x03,
    0x7c, 0xc3, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0x7f, 0xc0, 0x40, 0x7c, 0x03, 0x04, 0xfc, 0x60, 0x30,
    0x18, 0x1f, 0xe6, 0x03, 0x01, 0x80, 0xc3, 0x21, 0x0f, 0x80, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3,
    0x7c, 0xc3, 0xc3, 0xc3, 0x6c, 0x6c, 0x6c, 0x18, 0xcc, 0x79, 0x8f, 0x31, 0xe6, 0x3c, 0xc7, 0x98,
    0xfc, 0xe0, 0xc3, 0x6c, 0x28, 0x18, 0x6c, 0x44, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0x7f, 0x03, 0x03,
    0xc3, 0x44, 0x7c, 0xfe, 0x18, 0x30, 0xc6, 0x0c, 0x3f, 0x80, 0x19, 0xb6, 0x18, 0x63, 0x04, 0x18,
    0x61, 0x86, 0xc6, 0xff, 0xff, 0xf0, 0x63, 0x61, 0x86, 0x18, 0x30, 0x86, 0x18, 0x6d, 0x98, 0xdb,
};


/*---------------------
 *  GLYPH DESCRIPTION
 *--------------------*/

static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {
    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0} /* id = 0 reserved */,
    {.bitmap_index = 0, .adv_w = 51, .box_w = 1, .box_h = 1, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1, .adv_w = 57, .box_w = 2, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 4, .adv_w = 119, .box_w = 6, .box_h = 2, .ofs_x = 1, .ofs_y = 8},
    {.bitmap_index = 6, .adv_w = 173, .box_w = 9, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 18, .adv_w = 150, .box_w = 8, .box_h = 14, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 32, .adv_w = 222, .box_w = 12, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 47, .adv_w = 173, .box_w = 9, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 59, .adv_w = 68, .box_w = 3, .box_h = 2, .ofs_x = 1, .ofs_y = 8},
    {.bitmap_index = 60, .adv_w = 96, .box_w = 5, .box_h = 14, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 69, .adv_w = 96, .box_w = 5, .box_h = 14, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 78, .adv_w = 68, .box_w = 2, .box_h = 3, .ofs_x = 1, .ofs_y = 8},
    {.bitmap_index = 79, .adv_w = 154, .box_w = 7, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 86, .adv_w = 68, .box_w = 3, .box_h = 2, .ofs_x = 1, .ofs_y = -1},
    {.bitmap_index = 87, .adv_w = 85, .box_w = 5, .box_h = 1, .ofs_x = 1, .ofs_y = 3},
    {.bitmap_index = 88, .adv_w = 57, .box_w = 2, .box_h = 1, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 89, .adv_w = 135, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 97, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 107, .adv_w = 103, .box_w = 5, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 114, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 124, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 134, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 144, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 154, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 164, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 174, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 184, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 194, .adv_w = 57, .box_w = 2, .box_h = 4, .ofs_x = 1, .ofs_y = 2},
    {.bitmap_index = 195, .adv_w = 68, .box_w = 3, .box_h = 5, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 197, .adv_w = 154, .box_w = 8, .box_h = 12, .ofs_x = 1, .ofs_y = -1},
    {.bitmap_index = 209, .adv_w = 154, .box_w = 6, .box_h = 4, .ofs_x = 2, .ofs_y = 2},
    {.bitmap_index = 212, .adv_w = 154, .box_w = 8, .box_h = 12, .ofs_x = 1, .ofs_y = -1},
    {.bitmap_index = 224, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 234, .adv_w = 150, .box_w = 8, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 241, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 251, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 261, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 271, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 281, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 291, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 301, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 311, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 321, .adv_w = 103, .box_w = 5, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 328, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 338, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 348, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 358, .adv_w = 196, .box_w = 11, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 372, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 382, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 392, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 402, .adv_w = 150, .box_w = 8, .box_h = 13, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 415, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 425, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 435, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 445, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 455, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 465, .adv_w = 196, .box_w = 11, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 479, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 489, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 499, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 509, .adv_w = 96, .box_w = 5, .box_h = 11, .ofs_x = 1, .ofs_y = -1},
    {.bitmap_index = 516, .adv_w = 135, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 524, .adv_w = 96, .box_w = 5, .box_h = 11, .ofs_x = 1, .ofs_y = -1},
    {.bitmap_index = 531, .adv_w = 68, .box_w = 2, .box_h = 2, .ofs_x = 1, .ofs_y = 8},
    {.bitmap_index = 532, .adv_w = 113, .box_w = 5, .box_h = 1, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 533, .adv_w = 68, .box_w = 2, .box_h = 2, .ofs_x = 1, .ofs_y = 8},
    {.bitmap_index = 534, .adv_w = 173, .box_w = 9, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 542, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 552, .adv_w = 150, .box_w = 8, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 559, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 569, .adv_w = 150, .box_w = 8, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 576, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 586, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 596, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 606, .adv_w = 57, .box_w = 2, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 609, .adv_w = 127, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 615, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 625, .adv_w = 57, .box_w = 2, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 628, .adv_w = 196, .box_w = 11, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 638, .adv_w = 150, .box_w = 8, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 645, .adv_w = 150, .box_w = 8, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 652, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 662, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 672, .adv_w = 150, .box_w = 8, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 679, .adv_w = 150, .box_w = 8, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 686, .adv_w = 173, .box_w = 9, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 698, .adv_w = 150, .box_w = 8, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 705, .adv_w = 147, .box_w = 8, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 712, .adv_w = 196, .box_w = 11, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 722, .adv_w = 150, .box_w = 8, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 729, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 739, .adv_w = 150, .box_w = 7, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 746, .adv_w = 119, .box_w = 6, .box_h = 12, .ofs_x = 1, .ofs_y = -1},
    {.bitmap_index = 755, .adv_w = 57, .box_w = 2, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 758, .adv_w = 119, .box_w = 6, .box_h = 12, .ofs_x = 1, .ofs_y = -1},
    {.bitmap_index = 767, .adv_w = 154, .box_w = 4, .box_h = 2, .ofs_x = 3, .ofs_y = 3}
};

/*---------------------
 *  CHARACTER MAPPING
 *--------------------*/



/*Collect the unicode lists and glyph_id offsets*/
static const lv_font_fmt_txt_cmap_t cmaps[] =
{
    {
        .range_start = 32, .range_length = 95, .glyph_id_start = 1,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    }
};

/*-----------------
 *    KERNING
 *----------------*/


/*Map glyph_ids to kern left classes*/
static const uint8_t kern_left_class_mapping[] =
{
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 1, 2,
    0, 3, 4, 0, 5, 6, 0, 7,
    4, 5, 3, 0, 0, 0, 0, 0,
    0, 0, 8, 5, 9, 10, 0, 11,
    0, 6, 12, 3, 13, 14, 4, 6,
    3, 15, 3, 0, 7, 16, 17, 18,
    19, 20, 21, 22, 0, 0, 0, 0,
    2, 0, 23, 24, 25, 26, 0, 27,
    28, 29, 30, 31, 32, 33, 34, 28,
    0, 0, 28, 35, 36, 37, 38, 39,
    40, 41, 42, 43, 0, 6, 0, 0
};

/*Map glyph_ids to kern right classes*/
static const uint8_t kern_right_class_mapping[] =
{
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 1, 2, 1,
    0, 3, 4, 0, 0, 0, 0, 3,
    0, 0, 5, 0, 0, 0, 0, 0,
    0, 0, 6, 3, 7, 8, 3, 9,
    3, 10, 11, 12, 13, 14, 15, 8,
    3, 16, 3, 13, 5, 4, 17, 18,
    19, 20, 21, 22, 0, 0, 0, 0,
    1, 0, 23, 24, 25, 26, 23, 27,
    28, 29, 30, 31, 32, 33, 34, 34,
    23, 0, 23, 35, 36, 37, 38, 39,
    40, 41, 42, 43, 0, 8, 0, 0
};

/*Kern values between classes*/
static const int8_t kern_class_values[] =
{
    0, 0, 0, -8, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, -13, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -13, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, -5, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, -8, -5, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -3, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, -5, -8, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, -5, 0, 0,
    0, 0, 0, 0, 0, 0, 0, -10,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, -5, 0, -10,
    -10, 0, -5, 0, -5, 0, 0, -5,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, -8, 0, 0, 0, 0, 0,
    0, 0, -8, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, -5, 0, -5, 0, -5,
    0, 0, -8, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, -5, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, -5, 0, -10, -8, 0,
    -8, -5, -5, -5, 0, -5, 0, 0,
    0, 0, 0, 0, 0, 0, -10, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    -15, 0, 0, -3, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -5, 0,
    -10, -13, 0, -5, 0, -5, 0, 0,
    0, 0, 0, 0, -5, 0, 0, 0,
    0, -5, -5, -5, -5, -5, -5, -5,
    0, 0, 0, -8, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, -5, 0, -8, -8, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    -8, 0, 0, 0, 0, 0, -13, 0,
    0, 0, 0, 0, 0, -13, -5, 0,
    0, -5, 0, 0, -5, 0, -13, -15,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -3, -13,
    0, -8, 0, -8, -5, -5, -23, 0,
    -5, 0, -3, -15, -5, -5, -5, -5,
    -8, -23, -10, -5, -8, -8, -5, -5,
    -5, -10, -8, -5, -26, -8, -26, -26,
    -10, -28, -8, 0, -51, -8, -10, -13,
    -26, -26, 0, -15, -18, -20, -23, -23,
    -23, 0, 0, 0, 0, 0, 0, -5,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, -13,
    0, -13, 0, 0, 0, 0, 0, 0,
    0, 0, -8, -8, 0, 0, 0, 0,
    -8, 0, 0, 0, 0, 0, -8, -10,
    0, -5, -8, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, -5, 0, 0,
    -8, 0, -13, 0, -13, 0, 0, -10,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, -8, -10, 0, 0, -8, -8, 0,
    -20, 0, -31, 0, 0, -8, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, -13, -31, 0, -8, -5, -5,
    -5, -5, 0, -10, 0, 0, -5, -5,
    0, 0, -5, -26, 0, -26, 0, -10,
    0, 0, -13, 0, 0, -5, 0, -8,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, -5, -5, -10, -8, 0,
    -8, -5, -8, -5, -5, 0, -5, 0,
    0, -5, -5, -5, -8, -8, -5, -5,
    -8, -5, 0, -5, -5, -23, -8, -8,
    -15, -5, -10, -8, -8, -8, -8, 0,
    0, -10, 0, -10, -10, -8, -10, 0,
    -15, -10, 0, -26, -5, -26, -26, -8,
    -26, -8, -8, 0, -8, -8, -10, -26,
    -26, 0, -13, 0, -15, 0, -20, -13,
    0, 0, 0, -8, 0, -8, 0, 0,
    0, 0, 0, 0, 0, 0, -5, 0,
    0, 0, 0, 0, -8, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -5, -3,
    -8, 0, 0, 0, 0, 0, 0, 0,
    0, -5, 0, 0, 0, 0, 0, 0,
    0, -10, -5, -8, -8, 0, -8, 0,
    0, 0, -5, 0, -5, -5, -8, 0,
    -5, -3, -5, -5, -5, -5, 0, 0,
    0, -10, 0, -5, 0, 0, 0, 0,
    0, 0, 0, 0, -5, 0, 0, 0,
    0, 0, -5, 0, -8, 0, -5, 0,
    0, -5, 0, 0, 0, 0, 0, 0,
    0, 0, -8, -5, 0, 0, 0, 0,
    -5, 0, 0, -8, -10, -8, -10, -10,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, -5, 0, 0, 0, 0, -18,
    0, -15, 0, 0, -8, 0, 0, 0,
    0, 0, -5, -5, -8, 0, 0, 0,
    -5, -5, -5, -5, -13, -13, -5, 0,
    -5, -13, -8, 0, 0, -5, -5, 0,
    -8, -5, -5, -8, -5, -8, -5, -5,
    0, -5, -18, 0, -20, -20, 0, -23,
    0, 0, -41, -10, 0, -13, 0, -26,
    -13, -18, -18, -18, -18, -13, -15, 0,
    0, 0, -5, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    -8, 0, 0, 0, 0, -10, 0, -10,
    0, 0, 0, 0, 0, 0, 0, 0,
    -5, -5, -5, -10, -5, -8, -5, -5,
    -5, -5, 0, 0, -18, -33, -8, -10,
    -18, 0, -13, 0, 0, -15, 0, -15,
    -10, -10, -15, -26, -8, -13, -51, 0,
    -13, -13, -13, -13, -13, -13, -8, -8,
    -15, -10, -8, -8, 0, -8, -28, -10,
    -23, -8, -10, -18, -8, 0, 0, 0,
    -31, -5, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -8, 0,
    0, -26, 0, -5, 0, -5, 0, 0,
    -5, 0, 0, 0, 0, -5, -3, -5,
    -5, -13, 0, -10, -8, -8, -5, 0,
    0, 0, -8, -31, -5, 0, -8, 0,
    0, 0, 0, -8, 0, 0, 0, 0,
    0, -8, 0, -15, -26, 0, -8, -5,
    -8, -5, -5, -8, -5, 0, 0, -5,
    -5, 0, 0, -5, -13, -5, -8, 0,
    -8, -8, 0, 0, 0, 0, 0, -5,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, -5,
    0, -5, -5, -5, -5, -5, -5, -5,
    0, -5, -5, -5, -5, -5, -5, -10,
    -5, -8, -5, -5, -5, -5, 0, 0,
    -13, 0, -10, 0, -13, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, -10,
    0, 0, -18, 0, -26, -8, -26, -26,
    0, -26, -8, 0, -49, -15, -13, -18,
    -28, -26, -23, -13, -18, -13, -20, -20,
    -15, 0, 0, -5, -31, -5, 0, -5,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, -8, 0, 0, -26, 0, -8,
    -5, -5, -5, -5, -5, -5, 0, -5,
    -5, -5, 0, 0, -5, -10, -5, -10,
    0, 0, 0, 0, 0, 0, -8, -26,
    -5, 0, -8, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, -5, 0, 0,
    -26, 0, -5, 0, -8, -5, 0, -5,
    0, 0, 0, 0, 0, 0, 0, -5,
    -10, -5, -8, -5, -8, -5, 0, 0,
    0, -5, -8, 0, 0, -5, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    -5, 0, 0, -8, 0, -5, -3, -5,
    0, 0, -5, 0, 0, -5, 0, 0,
    -5, 0, 0, -8, 0, 0, -5, 0,
    -5, -3, 0, 0, -5, -31, 0, 0,
    -5, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -26, 0,
    0, 0, 0, -5, 0, -5, -8, 0,
    0, 0, 0, 0, -5, 0, -10, 0,
    0, 0, 0, 0, 0, 0, 0, -5,
    0, 0, 0, -5, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, -15, -3, -13, -13, -5,
    -3, -5, 0, 0, -5, -5, -5, -5,
    -5, -10, -5, -8, -5, 0, -5, -5,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -5, 0,
    -8, 0, 0, -5, 0, 0, 0, -8,
    0, -5, -3, -5, -8, -5, -8, -5,
    -5, -5, 0, 0, 0, -5, -31, -5,
    0, -5, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, -8, 0, 0, -26,
    0, -3, -5, -3, -5, -5, -5, -5,
    0, -5, -5, -5, 0, 0, -5, -10,
    -5, -10, 0, 0, 0, 0, -38, 0,
    -3, -31, -3, 0, -3, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, -8,
    0, 0, -26, 0, -8, -5, -5, -8,
    0, -5, 0, 0, 0, -5, -5, -8,
    -8, -5, 0, -5, -5, -5, -5, -5,
    -5, 0, 0, -5, -31, 0, 0, -5,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, -5, 0, 0, -23, 0, -5,
    -8, -5, 0, 0, -5, 0, 0, 0,
    0, 0, 0, -5, -5, 0, 0, -5,
    -3, -3, -5, -5, 0, 0, 0, -31,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -5, 0,
    -26, 0, -8, -5, -5, -5, -5, -8,
    -5, 0, -5, -5, -5, -5, 0, -5,
    -18, -5, -18, -8, -8, 0, -5, 0,
    0, -5, -31, 0, 0, -5, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    -5, 0, -15, -26, 0, -5, 0, -3,
    -5, 0, -3, -8, 0, 0, 0, 0,
    0, -3, -3, -10, -5, -5, 0, 0,
    0, 0, 0, 0, -5, -18, 0, 0,
    -5, 0, 0, 0, 0, -10, 0, 0,
    0, 0, 0, -5, 0, 0, -26, 0,
    -10, -8, -8, -10, 0, -5, -8, -5,
    -10, -3, -5, -5, 0, -5, -8, -5,
    -5, -5, -5, -5, -5, 0, 0, -5,
    -31, 0, 0, -5, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -5, 0,
    0, -26, 0, -8, -5, -5, -5, -3,
    -3, -5, 0, -5, -3, -3, 0, -5,
    -3, -8, -8, 0, 0, 0, 0, -3,
    0, 0, -5, -31, 0, 0, -5, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, -5, 0, 0, -26, 0, -13, -5,
    -13, -5, -5, 0, -8, 0, 0, -5,
    -5, 0, 0, 0, -8, -5, -5, -5,
    0, -5, -5, 0, 0, -5, -31, 0,
    0, -5, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, -26,
    0, 0, 0, 0, -5, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    -5, -31, 0, 0, -5, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, -26, 0, -5, 0, -8, -5,
    0, -8, 0, 0, 0, 0, 0, 0,
    0, -8, 0, -8, -5, -5, 0, 0,
    -3
};


/*Collect the kern class' data in one place*/
static const lv_font_fmt_txt_kern_classes_t kern_classes =
{
    .class_pair_values   = kern_class_values,
    .left_class_mapping  = kern_left_class_mapping,
    .right_class_mapping = kern_right_class_mapping,
    .left_class_cnt      = 43,
    .right_class_cnt     = 43,
};

/*--------------------
 *  ALL CUSTOM DATA
 *--------------------*/

#if LVGL_VERSION_MAJOR == 8
/*Store all the custom data of the font*/
static  lv_font_fmt_txt_glyph_cache_t cache;
#endif

#if LVGL_VERSION_MAJOR >= 8
static const lv_font_fmt_txt_dsc_t font_dsc = {
#else
static lv_font_fmt_txt_dsc_t font_dsc = {
#endif
    .glyph_bitmap = glyph_bitmap,
    .glyph_dsc = glyph_dsc,
    .cmaps = cmaps,
    .kern_dsc = &kern_classes,
    .kern_scale = 16,
    .cmap_num = 1,
    .bpp = 1,
    .kern_classes = 1,
    .bitmap_format = 0,
#if LVGL_VERSION_MAJOR == 8
    .cache = &cache
#endif
};



/*-----------------
 *  PUBLIC FONT
 *----------------*/

/*Initialize a public general font descriptor*/
#if LVGL_VERSION_MAJOR >= 8
const lv_font_t pixelify_16 = {
#else
lv_font_t pixelify_16 = {
#endif
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,    /*Function pointer to get glyph's data*/
    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,    /*Function pointer to get glyph's bitmap*/
    .line_height = 15,          /*The maximum line height required by the font*/
    .base_line = 3,             /*Baseline measured from the bottom of the line*/
#if !(LVGL_VERSION_MAJOR == 6 && LVGL_VERSION_MINOR == 0)
    .subpx = LV_FONT_SUBPX_NONE,
#endif
#if LV_VERSION_CHECK(7, 4, 0) || LVGL_VERSION_MAJOR >= 8
    .underline_position = -1,
    .underline_thickness = 1,
#endif
    .dsc = &font_dsc,          /*The custom font data. Will be accessed by `get_glyph_bitmap/dsc` */
#if LV_VERSION_CHECK(8, 2, 0) || LVGL_VERSION_MAJOR >= 9
    .fallback = NULL,
#endif
    .user_data = NULL,
};



#endif /*#if PIXELIFY_16*/

