// ui_words.cpp
// The Home "+": keypad to add written words (like steps:
// 1 exp every GAD_WORDS_PER_EXP words). They can also be added from the Discord bot (/words).
//
//   Words written
//        1250
//   [1] [2] [3]
//   [4] [5] [6]
//   [7] [8] [9]
//   [C] [0] [<]
//   [Add]  [Cancel]

#include "ui_common.h"
#include "gad_ui.h"
#include <string.h>

#define MAX_DIGITS 5                    // up to 99,999 words at once

static lv_obj_t *s_ov;
static lv_obj_t *s_value;
static char      s_digits[MAX_DIGITS + 1];

static void show(void)
{
    lv_label_set_text(s_value, s_digits[0] ? s_digits : "0");
}

static void on_key(lv_event_t *e)
{
    const char *k = (const char *)lv_event_get_user_data(e);
    size_t n = strlen(s_digits);
    if (k[0] == 'C') s_digits[0] = 0;
    else if (k[0] == '<') { if (n) s_digits[n - 1] = 0; }
    else if (n < MAX_DIGITS && !(n == 0 && k[0] == '0')) { s_digits[n] = k[0]; s_digits[n + 1] = 0; }
    show();
}

static void on_close(lv_event_t *e) { (void)e; if (s_ov) lv_obj_delete_async(s_ov); s_ov = NULL; }

static void on_add(lv_event_t *e)
{
    uint32_t words = (uint32_t)strtoul(s_digits, NULL, 10);
    if (words == 0) { gad_ui_toast("Type how many words"); return; }
    gad_app_add_words(words);
    char msg[32];
    lv_snprintf(msg, sizeof(msg), "+%u words", (unsigned)words);
    gad_ui_toast(msg);
    on_close(e);
}

void ui_words_open(void)
{
    if (s_ov) return;
    const ui_palette_t *p = ui_pal();
    s_digits[0] = 0;
    s_ov = ui_overlay();
    ui_title(s_ov, "Words written");

    s_value = ui_label(s_ov, &pixelify_48, p->text, "0");
    lv_obj_align(s_value, LV_ALIGN_TOP_MID, 0, 70);

    static const char *KEYS[12] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "Clear", "0", "<"};
    const int32_t kw = (UI_W - 2 * 8) / 3, kh = 52;
    for (int i = 0; i < 12; i++) {
        lv_obj_t *b = ui_button(s_ov, KEYS[i], kw, kh, on_key, (void *)KEYS[i]);
        lv_obj_set_pos(b, UI_PAD + (i % 3) * (kw + 8), 132 + (i / 3) * (kh + 8));
    }

    lv_obj_t *add = ui_button(s_ov, "Add", (UI_W - 10) / 2, 56, on_add, NULL);
    lv_obj_align(add, LV_ALIGN_BOTTOM_LEFT, UI_PAD, -30);
    lv_obj_t *cancel = ui_button(s_ov, "Cancel", (UI_W - 10) / 2, 56, on_close, NULL);
    lv_obj_align(cancel, LV_ALIGN_BOTTOM_RIGHT, -UI_PAD, -30);
}
