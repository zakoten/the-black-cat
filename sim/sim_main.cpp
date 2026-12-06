// sim_main.cpp
// Simulator entry point on Windows (replaces LvglWindowsSimulator.cpp).
// Implements the "gad_platform_*" functions with what the PC offers:
//   time          -> Windows clock (+ an offset for tests)
//   saves         -> two files in %LOCALAPPDATA%\GadSimulator
//   steps and time -> keyboard (see KEYS below)

#include <Windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <LvglWindowsIconResource.h>

#include "lvgl/lvgl.h"
#include "gad_app.h"
#include "ui/gad_ui.h"
#include "ui/ui_common.h"
#include "ui/ui_sky.h"

static HWND    g_window;
static const wchar_t *g_save_dir = L"GadSimulator";   // photo mode uses its own folder
static int64_t g_time_offset_min = 0;   // minutes added to the real time (H and N keys)

// ---------------------------------------------------------------------------
// Time
// ---------------------------------------------------------------------------
// Fake battery: 78 %, not charging
int gad_platform_battery(bool *charging) { *charging = false; return 78; }
// No internet in the simulator: a fixed position (Rome) to see sunrise and sunset
bool gad_platform_location(float *lat, float *lon) { *lat = 41.9f; *lon = 12.5f; return true; }

void gad_platform_now(gad_datetime_t *out)
{
    SYSTEMTIME t;
    GetLocalTime(&t);
    if (g_time_offset_min != 0) {
        // SYSTEMTIME -> number (100 ns units), add the offset, and return
        FILETIME ft;
        SystemTimeToFileTime(&t, &ft);
        ULARGE_INTEGER u;
        u.LowPart = ft.dwLowDateTime;
        u.HighPart = ft.dwHighDateTime;
        u.QuadPart += (ULONGLONG)(g_time_offset_min * 60LL * 10000000LL);
        ft.dwLowDateTime = u.LowPart;
        ft.dwHighDateTime = u.HighPart;
        FileTimeToSystemTime(&ft, &t);
    }
    out->year    = t.wYear;
    out->month   = t.wMonth;
    out->day     = t.wDay;
    out->weekday = t.wDayOfWeek;
    out->hour    = t.wHour;
    out->minute  = t.wMinute;
    out->second  = t.wSecond;
}

// ---------------------------------------------------------------------------
// Saving to file
// We first write a temporary file and then rename it over the real one:
// the rename is "all or nothing", so the file is never left half written.
// ---------------------------------------------------------------------------
static void slot_path(int slot, wchar_t *path, size_t size, bool temp)
{
    wchar_t base[MAX_PATH];
    if (!GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH)) lstrcpyW(base, L".");
    swprintf(path, size, L"%s\\%s", base, g_save_dir);
    CreateDirectoryW(path, NULL);
    swprintf(path, size, L"%s\\%s\\slot%d.bin%s", base, g_save_dir, slot, temp ? L".tmp" : L"");
}

bool gad_platform_storage_read(int slot, void *buf, size_t len)
{
    wchar_t path[MAX_PATH];
    slot_path(slot, path, MAX_PATH, false);
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD got = 0;
    BOOL ok = ReadFile(f, buf, (DWORD)len, &got, NULL);
    CloseHandle(f);
    return ok && got == len;
}

bool gad_platform_storage_exists(int slot)
{
    wchar_t path[MAX_PATH];
    slot_path(slot, path, MAX_PATH, false);
    return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
}

bool gad_platform_storage_write(int slot, const void *buf, size_t len)
{
    wchar_t path[MAX_PATH], tmp[MAX_PATH];
    slot_path(slot, path, MAX_PATH, false);
    slot_path(slot, tmp, MAX_PATH, true);
    HANDLE f = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = WriteFile(f, buf, (DWORD)len, &written, NULL) && written == len;
    ok = ok && FlushFileBuffers(f);
    CloseHandle(f);
    if (!ok) return false;
    return MoveFileExW(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

static void delete_saves(void)
{
    for (int i = 0; i < 2; i++) {
        wchar_t path[MAX_PATH];
        slot_path(i, path, MAX_PATH, false);
        DeleteFileW(path);
    }
}

// ---------------------------------------------------------------------------
// December 17: no letter, except in screenshots (view "day...", see screenshot)
// ---------------------------------------------------------------------------
static const char *g_letter = NULL;
static uint32_t    g_seen[GAD_SEEN_COUNT];
static int         g_partner_kind = -1;

int gad_platform_letter_year(void)
{
    gad_datetime_t t;
    gad_platform_now(&t);
    return g_letter ? t.year : 0;
}
void gad_platform_letter_text(char *buf, size_t len) { snprintf(buf, len, "%s", g_letter ? g_letter : ""); }
uint32_t gad_platform_seen(int what) { return g_seen[what]; }
void gad_platform_set_seen(int what, uint32_t day) { g_seen[what] = day; }
int gad_platform_partner_kind(void) { return g_partner_kind; }

// ---------------------------------------------------------------------------
// Fake Wi-Fi: three made-up networks, the search "takes" 1.5 seconds.
// Saved networks last only while the simulator is open.
// ---------------------------------------------------------------------------
static const gad_wifi_ap_t FAKE_APS[] = {
    {"Home WiFi", -48, true},
    {"Neighbor_5G", -71, true},
    {"Cafe Free", -82, false},
};
static uint32_t g_scan_started = 0;
static char     g_saved[GAD_WIFI_MAX_SAVED][GAD_WIFI_SSID_LEN];
static int      g_saved_n = 0;

void gad_platform_wifi_scan_start(void) { g_scan_started = lv_tick_get(); }

int gad_platform_wifi_scan_get(gad_wifi_ap_t *out, int max)
{
    if (lv_tick_elaps(g_scan_started) < 1500) return -1;
    int n = 0;
    for (const gad_wifi_ap_t &ap : FAKE_APS)
        if (n < max) out[n++] = ap;
    return n;
}

int gad_platform_wifi_saved(char ssids[][GAD_WIFI_SSID_LEN], int max)
{
    int n = g_saved_n < max ? g_saved_n : max;
    for (int i = 0; i < n; i++) lstrcpynA(ssids[i], g_saved[i], GAD_WIFI_SSID_LEN);
    return n;
}

void gad_platform_wifi_forget(const char *ssid)
{
    for (int i = 0; i < g_saved_n; i++) {
        if (lstrcmpA(g_saved[i], ssid) != 0) continue;
        for (int j = i; j + 1 < g_saved_n; j++) lstrcpyA(g_saved[j], g_saved[j + 1]);
        g_saved_n--;
        return;
    }
}

gad_wifi_status_t gad_platform_wifi_status(void)
{
    gad_wifi_status_t st = {};
    if (g_saved_n == 0) return st;
    st.state = GAD_WIFI_CONNECTED;
    st.server = GAD_SERVER_OK;
    st.radio_on = true;
    lstrcpynA(st.ssid, g_saved[g_saved_n - 1], GAD_WIFI_SSID_LEN);
    return st;
}

bool gad_platform_wifi_save(const char *ssid, const char *pass)
{
    (void)pass;
    gad_platform_wifi_forget(ssid);                    // if it was there, it goes back to the end (the most recent)
    if (g_saved_n == GAD_WIFI_MAX_SAVED) gad_platform_wifi_forget(g_saved[0]);
    lstrcpynA(g_saved[g_saved_n++], ssid, GAD_WIFI_SSID_LEN);
    return true;
}

// ---------------------------------------------------------------------------
// Keyboard (simulator only): window in front + key pressed
// ---------------------------------------------------------------------------
static void print_keys(void)
{
    printf("\nSimulator keys (with the simulator window focused):\n"
           "  S  +100 steps        W  +1,000 steps\n"
           "  H  1 hour forward    N  jump to 4:00 the next day\n"
           "  R  delete the save and start over\n"
           "  1  sad   2  neutral   3  happy (changes today's happiness)\n"
           "  M  weather: clear -> cloudy -> rain -> snow\n\n");
}

static int minutes_to_next_4am(void)
{
    gad_datetime_t now;
    gad_platform_now(&now);
    int m = now.hour * 60 + now.minute;
    int target = 4 * 60;
    return (m < target) ? target - m : 24 * 60 - m + target;
}

static void keys_cb(lv_timer_t *t)
{
    (void)t;
    static bool was_down[256];
    const int keys[] = {'S', 'W', 'H', 'N', 'R', '1', '2', '3', 'M'};
    bool focused = (GetForegroundWindow() == g_window);

    for (int k : keys) {
        // bit 15 = held down now, bit 0 = pressed since the last check
        // (needed for very quick taps that fall between one check and the next)
        SHORT st = GetAsyncKeyState(k);
        bool down = focused && (st & 0x8000);
        bool pressed = focused && ((st & 1) || (down && !was_down[k]));
        was_down[k] = down;
        if (!pressed) continue;

        switch (k) {
        case 'S': gad_app_add_steps(100); break;
        case 'W': gad_app_add_steps(1000); break;
        case 'H': g_time_offset_min += 60; gad_app_time_changed(); break;
        case 'N': g_time_offset_min += minutes_to_next_4am(); gad_app_time_changed(); break;
        case 'R': g_time_offset_min = 0; delete_saves(); gad_app_debug_reset(); break;
        case 'M':
            ui_sky_set_weather((ui_weather_t)((ui_sky_weather() + 1) % UI_WEATHER_COUNT));
            gad_ui_refresh();
            break;
        case '1': case '2': case '3': {
            // Simulator only: forced starting happiness (sad 10%, neutral 55%, happy 100%)
            static const int16_t START[3] = { 100, 550, 1000 };
            ((gad_state_t *)gad_app_state())->start_happiness_x10 = START[k - '1'];
            gad_ui_refresh();
            break;
        }
        }
    }
}

// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// Photo mode: draws the Home in memory and saves it as a BMP, WITHOUT opening windows.
//   LvglWindowsSimulator.exe --screenshot home.bmp [words]
// Uses a separate save (GadSimulatorShot), so it does not touch the simulator's.
// ---------------------------------------------------------------------------
static uint32_t shot_tick(void) { return GetTickCount(); }
static void     shot_flush(lv_display_t *d, const lv_area_t *a, uint8_t *px) { (void)a; (void)px; lv_display_flush_ready(d); }

static bool write_bmp(const char *path, const uint16_t *px, int w, int h)
{
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    int row = (w * 3 + 3) & ~3;
    uint32_t data = (uint32_t)(row * h), file = 54 + data;
    uint8_t hdr[54] = {'B', 'M'};
    memcpy(hdr + 2, &file, 4);
    hdr[10] = 54; hdr[14] = 40;
    memcpy(hdr + 18, &w, 4); memcpy(hdr + 22, &h, 4);
    hdr[26] = 1; hdr[28] = 24;
    memcpy(hdr + 34, &data, 4);
    fwrite(hdr, 1, 54, f);
    uint8_t *line = (uint8_t *)calloc(1, row);
    for (int y = h - 1; y >= 0; y--) {                 // the BMP goes from bottom to top
        for (int x = 0; x < w; x++) {
            uint16_t c = px[y * w + x];
            line[x * 3 + 0] = (uint8_t)((c & 31) * 255 / 31);
            line[x * 3 + 1] = (uint8_t)(((c >> 5) & 63) * 255 / 63);
            line[x * 3 + 2] = (uint8_t)(((c >> 11) & 31) * 255 / 31);
        }
        fwrite(line, 1, row, f);
    }
    free(line);
    fclose(f);
    return true;
}

// view: "0".."4" = screen, or "focus", "words", "wifi" = window open over the Home,
//       "h06" etc. = the Home at that hour (sky of the moment)
//       "day1".."day5" = December 17: sealed letter, opened, opened and long, party, Messages;
//       after the number your own character and the partner's ("day203"), none = unknown
static int screenshot(const char *path, bool words, const char *view)
{
    lv_tick_set_cb(shot_tick);
    lv_display_t *d = lv_display_create(GAD_SCREEN_W, GAD_SCREEN_H);
    size_t bytes = (size_t)GAD_SCREEN_W * GAD_SCREEN_H * 2;
    uint16_t *fb = (uint16_t *)malloc(bytes);
    lv_display_set_buffers(d, fb, NULL, (uint32_t)bytes, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(d, shot_flush);

    g_save_dir = L"GadSimulatorShot";
    delete_saves();
    if (view && view[0] == 'h' && view[1] >= '0' && view[1] <= '9') {                     // "h06", "h12", "h18", "h22": Home at that hour
        // final letter: c = cloudy, r = rain ("h12r")
        if (view[3] == 'c') ui_sky_set_weather(UI_WEATHER_CLOUDY);
        if (view[3] == 'r') ui_sky_set_weather(UI_WEATHER_RAIN);
        if (view[3] == 's') ui_sky_set_weather(UI_WEATHER_SNOW);
        gad_datetime_t now;
        gad_platform_now(&now);
        int target = atoi(view + 1) * 60 + 30;
        int m = now.hour * 60 + now.minute;
        g_time_offset_min = (target - m + 24 * 60) % (24 * 60);
    }
    const int day = view && !strncmp(view, "day", 3) ? view[3] - '0' : 0;
    if (day) {
        gad_datetime_t now;
        gad_platform_now(&now);
        const int32_t d = gad_days_from_civil(now.year, 12, 17) - gad_days_from_civil(now.year, now.month, now.day);
        g_time_offset_min = (int64_t)d * 24 * 60;
        if (day != 4) g_letter = day != 3 ? "Happy anniversary!\nI love you more every day." :
            "This is a very long letter, as long as the site allows it to be. It goes on and on, because it "
            "has to reach two hundred and eighty letters, and then it has to be scrolled with a finger to "
            "read the last lines. If you can read this it really works. Happy anniversary to you!";
        if (view[4] && view[5]) g_partner_kind = view[5] - '0';
    }
    gad_app_init();
    if (day && view[4]) gad_app_set_character(view[4] - '0');
    gad_app_add_steps(3456);
    for (int i = 0; i < 4; i++) gad_app_add_interaction();
    if (words) gad_app_add_words(1250);
    if (view) {
        // A few test tasks, two already done
        gad_task_def_t defs[4];
        memset(defs, 0, sizeof(defs));
        const char *titles[4] = { "Drink water", "Walk 20 min", "Read 10 pages", "Stretch" };
        for (int i = 0; i < 4; i++) {
            defs[i].id = (uint16_t)(i + 1);
            defs[i].type = GAD_TASK_DAILY;
            snprintf(defs[i].title, sizeof(defs[i].title), "%s", titles[i]);
        }
        gad_app_set_tasks(defs, 4);
        gad_app_set_paired(true);
        for (int i = 0; i < 20; i++) { lv_timer_handler(); Sleep(10); }
        gad_app_toggle_task(0);
        gad_app_toggle_task(2);
        for (int i = 0; i < 20; i++) { lv_timer_handler(); Sleep(10); }
        if (!strcmp(view, "focus"))      ui_focus_open();
        else if (!strcmp(view, "words")) ui_words_open();
        else if (!strcmp(view, "wifi"))  ui_wifi_open();
        else if (!strcmp(view, "panel")) ui_home_stats_open(true, false);
        else if (!strcmp(view, "sad") || !strcmp(view, "happy")) {
            // Screenshot only: sad = starting happiness forced to 20%,
            // happy = all tasks done (happiness at 100%)
            if (!strcmp(view, "sad")) ((gad_state_t *)gad_app_state())->start_happiness_x10 = 200;
            else { gad_app_toggle_task(1); gad_app_toggle_task(3); }
            gad_ui_refresh();
        }
        else if (!strncmp(view, "near", 4) && view[4] && view[5]) {
            // "near03" = I am character 0, the nearby partner is 3 (happy)
            gad_app_set_character(view[4] - '0');
            gad_ui_partner(view[5] - '0', 2);
        }
        else if (!strcmp(view, "msg"))   gad_app_gesture_received(0, 1);     // a heart from the partner
        else if (!day)                   gad_ui_show_page(atoi(view));
        if (day) {
            gad_ui_day_poll();
            for (int i = 0; i < 40; i++) { lv_timer_handler(); Sleep(25); }
            lv_obj_t *ov = lv_obj_get_child(lv_layer_top(), -1);
            if (day == 2 || day == 3 || day == 5) lv_obj_send_event(ov, LV_EVENT_CLICKED, NULL);     // opens
            for (int i = 0; i < 40; i++) { lv_timer_handler(); Sleep(25); }
            if (day == 5) {                                                                          // closes
                ov = lv_obj_get_child(lv_layer_top(), -1);
                lv_obj_send_event(lv_obj_get_child(ov, -1), LV_EVENT_CLICKED, NULL);
                gad_ui_show_page(3);
            }
        }
    }
#if LV_USE_PERF_MONITOR
    lv_sysmon_hide_performance(d);                     // no FPS counter in the screenshot
#endif
    // 3 seconds: time for messages (e.g. "Level up") to disappear and animations to stop
    for (int i = 0; i < 120; i++) { lv_timer_handler(); Sleep(25); }
    lv_refr_now(d);
    bool ok = write_bmp(path, fb, GAD_SCREEN_W, GAD_SCREEN_H);
    printf(ok ? "ok: %s\n" : "error: %s\n", path);
    return ok ? 0 : 1;
}

int main(int argc, char **argv)
{
    lv_init();
    if (argc >= 3 && strcmp(argv[1], "--screenshot") == 0)
        return screenshot(argv[2], argc >= 4 && strcmp(argv[3], "words") == 0, argc >= 5 ? argv[4] : NULL);

#if LV_TXT_ENC == LV_TXT_ENC_UTF8
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
#endif

    lv_display_t *display = lv_windows_create_display(
        L"Gad simulator", GAD_SCREEN_W, GAD_SCREEN_H,
        100,      // zoom 100%: one display pixel = one screen pixel
        false,    // no DPI correction
        true);    // simulator mode
    if (!display) return -1;

    g_window = lv_windows_get_display_window_handle(display);
    if (!g_window) return -1;

    HICON icon = LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCE(IDI_LVGL_WINDOWS));
    if (icon) {
        SendMessageW(g_window, WM_SETICON, TRUE, (LPARAM)icon);
        SendMessageW(g_window, WM_SETICON, FALSE, (LPARAM)icon);
    }

    // The mouse simulates touch: click = tap, drag = swipe
    if (!lv_windows_acquire_pointer_indev(display)) return -1;

    gad_app_init();
    lv_timer_create(keys_cb, 30, NULL);
    print_keys();

    // Main loop: LVGL draws and handles animations/timers,
    // then says how many ms we can sleep before the next job.
    while (1) {
        uint32_t time_till_next = lv_timer_handler();
        lv_delay_ms(time_till_next);
    }
    return 0;
}
