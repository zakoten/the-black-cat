// ui_wifi.cpp
// Settings > Wi-Fi: the device searches for nearby networks, you tap yours and type the password
// with the on-screen keyboard. Networks are saved on the device (at most 4).
//
//   +----------------------------+        +----------------------------+
//   |  Wi-Fi                     |        |  Password                  |
//   |  SAVED                     |        |  Home WiFi                 |
//   |  [Home WiFi       Forget]  |  tap   |  [mypassword_          ]   |
//   |  NEARBY                    |  --->  |  +----------------------+  |
//   |  [Home WiFi        ||||]   |        |  |  q w e r t y u i o p |  |
//   |  [Cafe Free  Open   ||  ]  |        |  |  ...  keyboard  ...  |  |
//   |  [Search again] [Close]    |        |  +----------------------+  |
//   +----------------------------+        +----------------------------+
//
// The password is visible while typing: on such a small keyboard a mistake is easy,
// and a wrong password is the most common reason Wi-Fi does not connect.

#include "ui_common.h"
#include "gad_ui.h"
#include <string.h>

#define MAX_APS 12

static lv_obj_t     *s_ov;                  // Wi-Fi screen (NULL if closed)
static lv_obj_t     *s_list;                // scrolling list
static lv_timer_t   *s_poll;                // checks whether the search is over
static gad_wifi_ap_t s_aps[MAX_APS];
static lv_obj_t     *s_status;              // row with the connection status
static int           s_ap_count = -1;       // -1 = search in progress

static lv_obj_t     *s_pw_ov;               // password screen
static lv_obj_t     *s_pw_ta;
static char          s_pw_ssid[GAD_WIFI_SSID_LEN];

static void rebuild_list(void);

// ---------------------------------------------------------------------------
// Pieces
// ---------------------------------------------------------------------------
static lv_obj_t *overlay(void) { return ui_overlay(); }

static lv_obj_t *button(lv_obj_t *parent, const char *text, int w, lv_event_cb_t cb)
{
    return ui_button(parent, text, w, 60, cb, NULL);
}

static void section(const char *text)
{
    lv_obj_t *l = ui_label(s_list, &pixelify_24, ui_pal()->dim, text);
    lv_obj_set_style_pad_top(l, 6, 0);
}

// Row with the network name on the left (cut with "..." if too long)
static lv_obj_t *net_row(const char *ssid, lv_obj_t **name_out)
{
    lv_obj_t *row = ui_card(s_list);
    lv_obj_set_size(row, UI_W, 56);
    lv_obj_set_style_pad_hor(row, 14, 0);
    lv_obj_t *name = ui_label(row, &pixelify_24, ui_pal()->text, ssid);
    lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(name, UI_W - 150);
    lv_obj_align(name, LV_ALIGN_LEFT_MID, 0, 0);
    if (name_out) *name_out = name;
    return row;
}

// Signal: 4 pixel bars, lit according to the dBm
static void signal_bars(lv_obj_t *row, int rssi)
{
    int lit = rssi >= -55 ? 4 : rssi >= -67 ? 3 : rssi >= -78 ? 2 : 1;
    for (int i = 0; i < 4; i++) {
        lv_obj_t *bar = ui_plain(row);
        lv_obj_set_size(bar, 2 * UI_PX, (2 + 2 * i) * UI_PX);
        lv_obj_align(bar, LV_ALIGN_RIGHT_MID, -(3 - i) * 3 * UI_PX, (3 - i) * UI_PX);
        lv_obj_set_style_bg_color(bar, i < lit ? ui_pal()->accent : ui_pal()->track, 0);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    }
}

// ---------------------------------------------------------------------------
// Password
// ---------------------------------------------------------------------------
static void close_password(void)
{
    if (s_pw_ov) lv_obj_delete_async(s_pw_ov);
    s_pw_ov = NULL;
    s_pw_ta = NULL;
}

static void saved_ok(const char *ssid)
{
    char msg[64];
    lv_snprintf(msg, sizeof(msg), "Saved %s", ssid);
    gad_ui_toast(msg);
    rebuild_list();
    gad_ui_refresh();                       // the Wi-Fi row in Settings shows how many there are
}

static void on_keyboard(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_READY) {           // key with the check mark
        const char *pass = lv_textarea_get_text(s_pw_ta);
        if (strlen(pass) < 8) {             // WPA wants at least 8 characters
            gad_ui_toast("At least 8 characters");
            return;
        }
        gad_platform_wifi_save(s_pw_ssid, pass);
        close_password();
        saved_ok(s_pw_ssid);
    } else if (code == LV_EVENT_CANCEL) {   // key with the X
        close_password();
    }
}

static void open_password(const char *ssid)
{
    const ui_palette_t *p = ui_pal();
    lv_strlcpy(s_pw_ssid, ssid, sizeof(s_pw_ssid));
    s_pw_ov = overlay();
    ui_title(s_pw_ov, "Password");

    lv_obj_t *name = ui_label(s_pw_ov, &pixelify_24, p->dim, ssid);
    lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(name, UI_W);
    lv_obj_align(name, LV_ALIGN_TOP_LEFT, UI_PAD, 74);

    s_pw_ta = lv_textarea_create(s_pw_ov);
    lv_textarea_set_one_line(s_pw_ta, true);
    lv_textarea_set_max_length(s_pw_ta, GAD_WIFI_PASS_LEN - 1);
    lv_textarea_set_placeholder_text(s_pw_ta, "Type the password");
    lv_obj_set_size(s_pw_ta, UI_W, 58);
    lv_obj_align(s_pw_ta, LV_ALIGN_TOP_MID, 0, 104);
    lv_obj_set_style_text_font(s_pw_ta, &pixelify_24, 0);
    lv_obj_set_style_text_color(s_pw_ta, p->text, 0);
    lv_obj_set_style_bg_color(s_pw_ta, p->card, 0);
    lv_obj_set_style_radius(s_pw_ta, 0, 0);
    lv_obj_set_style_border_width(s_pw_ta, UI_PX, 0);
    lv_obj_set_style_border_color(s_pw_ta, lv_color_black(), 0);
    lv_obj_add_state(s_pw_ta, LV_STATE_FOCUSED);   // visible cursor

    // Keys in the pixel font; the symbols (delete, check, X) are not in Pixelify
    // and come from the fallback font
    static lv_font_t key_font;
    key_font = pixelify_24;
    key_font.fallback = &lv_font_montserrat_14;

    lv_obj_t *kb = lv_keyboard_create(s_pw_ov);
    lv_obj_set_size(kb, GAD_SCREEN_W, 300);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(kb, p->bg, 0);
    lv_obj_set_style_text_font(kb, &key_font, LV_PART_ITEMS);
    lv_obj_set_style_text_color(kb, p->text, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, p->card, LV_PART_ITEMS);
    lv_obj_set_style_radius(kb, 0, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, p->track, LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_keyboard_set_textarea(kb, s_pw_ta);
    lv_obj_add_event_cb(kb, on_keyboard, LV_EVENT_READY, NULL);
    lv_obj_add_event_cb(kb, on_keyboard, LV_EVENT_CANCEL, NULL);
}

// ---------------------------------------------------------------------------
// List
// ---------------------------------------------------------------------------
static void on_forget(lv_event_t *e)
{
    lv_obj_t *row = (lv_obj_t *)lv_event_get_current_target(e);
    const char *ssid = lv_label_get_text((lv_obj_t *)lv_obj_get_user_data(row));
    char name[GAD_WIFI_SSID_LEN];
    lv_strlcpy(name, ssid, sizeof(name));   // the row is about to be rebuilt
    gad_platform_wifi_forget(name);
    gad_ui_toast("Network forgotten");
    rebuild_list();
    gad_ui_refresh();
}

static void on_nearby(lv_event_t *e)
{
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    if (i < 0 || i >= s_ap_count) return;
    if (s_aps[i].secure) {
        open_password(s_aps[i].ssid);
    } else {
        gad_platform_wifi_save(s_aps[i].ssid, "");
        saved_ok(s_aps[i].ssid);
    }
}

// Connection status, in plain words
static void update_status(void)
{
    if (!s_status) return;
    gad_wifi_status_t st = gad_platform_wifi_status();
    const char *w = "", *srv = "";
    switch (st.state) {
    case GAD_WIFI_WAITING:      w = "Not connected yet"; break;
    case GAD_WIFI_CONNECTING:   w = "Connecting..."; break;
    case GAD_WIFI_CONNECTED:    w = st.radio_on ? "Connected" : "Works! Now resting"; break;
    case GAD_WIFI_BAD_PASSWORD: w = "Wrong password?"; break;
    case GAD_WIFI_NOT_FOUND:    w = "Not found (2.4 GHz only)"; break;
    case GAD_WIFI_FAILED:       w = "Could not connect"; break;
    }
    switch (st.server) {
    case GAD_SERVER_NONE:       srv = ""; break;
    case GAD_SERVER_CONNECTING: srv = "\nServer: connecting..."; break;
    case GAD_SERVER_OK:         srv = "\nServer: OK"; break;
    case GAD_SERVER_REFUSED:    srv = "\nServer: login refused"; break;
    case GAD_SERVER_FAILED:     srv = "\nServer: no answer"; break;
    }
    char buf[128];
    lv_snprintf(buf, sizeof(buf), "%s%s%s%s", st.ssid, st.ssid[0] ? "\n" : "", w, srv);
    if (strcmp(lv_label_get_text(s_status), buf) != 0) lv_label_set_text(s_status, buf);
}

static void rebuild_list(void)
{
    if (!s_list) return;
    const ui_palette_t *p = ui_pal();
    lv_obj_clean(s_list);

    char saved[GAD_WIFI_MAX_SAVED][GAD_WIFI_SSID_LEN];
    int n = gad_platform_wifi_saved(saved, GAD_WIFI_MAX_SAVED);
    s_status = NULL;
    if (n > 0) {
        section("STATUS");
        s_status = ui_label(s_list, &pixelify_24, p->text, "");
        lv_obj_set_width(s_status, UI_W);
        lv_label_set_long_mode(s_status, LV_LABEL_LONG_WRAP);
        update_status();
    }
    section("SAVED");
    if (n == 0) ui_label(s_list, &pixelify_24, p->dim, "None yet");
    for (int i = 0; i < n; i++) {
        lv_obj_t *name;
        lv_obj_t *row = net_row(saved[i], &name);
        lv_obj_set_user_data(row, name);
        lv_obj_t *forget = ui_label(row, &pixelify_24, p->accent, "Forget");
        lv_obj_align(forget, LV_ALIGN_RIGHT_MID, 0, 0);
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(row, p->track, LV_STATE_PRESSED);
        lv_obj_add_event_cb(row, on_forget, LV_EVENT_CLICKED, NULL);
    }

    section("NEARBY");
    if (s_ap_count < 0) { ui_label(s_list, &pixelify_24, p->dim, "Searching..."); return; }
    if (s_ap_count == 0) { ui_label(s_list, &pixelify_24, p->dim, "No networks found"); return; }
    for (int i = 0; i < s_ap_count; i++) {
        lv_obj_t *row = net_row(s_aps[i].ssid, NULL);
        signal_bars(row, s_aps[i].rssi);
        if (!s_aps[i].secure) {
            lv_obj_t *open = ui_label(row, &pixelify_24, p->dim, "Open");
            lv_obj_align(open, LV_ALIGN_RIGHT_MID, -14 * UI_PX, 0);
        }
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(row, p->track, LV_STATE_PRESSED);
        lv_obj_add_event_cb(row, on_nearby, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    }
}

static void poll_cb(lv_timer_t *t)
{
    (void)t;
    update_status();
    if (s_ap_count >= 0) return;
    int n = gad_platform_wifi_scan_get(s_aps, MAX_APS);
    if (n < 0) return;
    s_ap_count = n;
    rebuild_list();
}

static void start_search(void)
{
    s_ap_count = -1;
    gad_platform_wifi_scan_start();
    rebuild_list();
}

static void on_search(lv_event_t *e) { (void)e; if (s_ap_count >= 0) start_search(); }

static void on_close(lv_event_t *e)
{
    (void)e;
    if (s_ov) lv_obj_delete_async(s_ov);
}

static void on_deleted(lv_event_t *e)
{
    (void)e;
    if (s_poll) lv_timer_delete(s_poll);
    s_poll = NULL;
    s_ov = NULL;
    s_list = NULL;
    s_status = NULL;
}

void ui_wifi_open(void)
{
    if (s_ov) return;
    s_ov = overlay();
    lv_obj_add_event_cb(s_ov, on_deleted, LV_EVENT_DELETE, NULL);
    ui_title(s_ov, "Wi-Fi");

    s_list = ui_plain(s_ov);
    lv_obj_set_size(s_list, UI_W, GAD_SCREEN_H - 84 - 104);
    lv_obj_align(s_list, LV_ALIGN_TOP_MID, 0, 84);
    lv_obj_set_flex_flow(s_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_list, 8, 0);
    lv_obj_add_flag(s_list, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(s_list, LV_DIR_VER);

    lv_obj_t *bar = ui_plain(s_ov);
    lv_obj_set_size(bar, UI_W, 60);
    lv_obj_align(bar, LV_ALIGN_BOTTOM_MID, 0, -30);
    lv_obj_t *search = button(bar, "Search again", (UI_W - 10) * 3 / 5, on_search);
    lv_obj_align(search, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *close = button(bar, "Close", (UI_W - 10) * 2 / 5, on_close);
    lv_obj_align(close, LV_ALIGN_RIGHT_MID, 0, 0);

    s_poll = lv_timer_create(poll_cb, 300, NULL);
    start_search();
}
