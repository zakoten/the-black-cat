// gad_platform.h
// Everything the app asks of the "platform" (PC simulator or ESP32).
// The simulator implements these functions in sim\sim_main.cpp,
// the firmware implements them with RTC and flash.
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    int year;     // es. 2026
    int month;    // 1-12
    int day;      // 1-31
    int weekday;  // 0 = Sunday ... 6 = Saturday
    int hour;     // 0-23
    int minute;   // 0-59
    int second;   // 0-59
} gad_datetime_t;

// Current local time. Simulator: Windows clock. Device: PCF85063 RTC.
void gad_platform_now(gad_datetime_t *out);

// Battery: 0-100 %, or -1 if unknown (battery not connected).
// *charging = true when the cable is charging it.
int gad_platform_battery(bool *charging);

// Position in degrees, to compute sunrise and sunset (see core/gad_sun.h). The device
// asks the internet from the Wi-Fi network address and remembers it; false if it does not know yet.
bool gad_platform_location(float *lat, float *lon);

// Two save "slots" (see core/gad_storage.h)
bool gad_platform_storage_read(int slot, void *buf, size_t len);
bool gad_platform_storage_write(int slot, const void *buf, size_t len);

// ---- December 17 ----
// The partner writes the letter on the site; the device saves it as soon as it arrives (net.cpp).
#define GAD_LETTER_LEN 281                // 280 characters + string end
int  gad_platform_letter_year(void);      // year of the saved letter, 0 = none
void gad_platform_letter_text(char *buf, size_t len);
// YYYYMMDD days (0 = never) that survive a restart: letter opened, party closed
enum { GAD_SEEN_LETTER, GAD_SEEN_PARTY, GAD_SEEN_COUNT };
uint32_t gad_platform_seen(int what);
void     gad_platform_set_seen(int what, uint32_t day);
int      gad_platform_partner_kind(void); // last partner character seen nearby, -1 = never

// ---- Wi-Fi (Settings > Wi-Fi) ----
// Networks are chosen on the device and saved in its memory (at most 4).
// Simulator: fake networks, saved only while it stays open.
#define GAD_WIFI_MAX_SAVED 4
#define GAD_WIFI_SSID_LEN  33             // 32 characters + string end
#define GAD_WIFI_PASS_LEN  65

typedef struct {
    char ssid[GAD_WIFI_SSID_LEN];
    int  rssi;                            // signal in dBm: -50 excellent, -80 weak
    bool secure;                          // false = open network, no password
} gad_wifi_ap_t;

// Starts searching for nearby networks (takes a few seconds).
void gad_platform_wifi_scan_start(void);
// Search results, strongest signal first: -1 = still running, otherwise how many networks.
int  gad_platform_wifi_scan_get(gad_wifi_ap_t *out, int max);
// Saved networks: how many and their names.
int  gad_platform_wifi_saved(char ssids[][GAD_WIFI_SSID_LEN], int max);
// Saves a network (if already there updates the password; if there are already 4 removes the oldest).
bool gad_platform_wifi_save(const char *ssid, const char *pass);
void gad_platform_wifi_forget(const char *ssid);

// How the last connection went. After each session the radio turns off (battery):
// state stays CONNECTED with radio_on = false, meaning "it works, now resting".
typedef enum { GAD_WIFI_WAITING, GAD_WIFI_CONNECTING, GAD_WIFI_CONNECTED,
               GAD_WIFI_BAD_PASSWORD, GAD_WIFI_NOT_FOUND, GAD_WIFI_FAILED } gad_wifi_state_t;
typedef enum { GAD_SERVER_NONE, GAD_SERVER_CONNECTING, GAD_SERVER_OK,
               GAD_SERVER_REFUSED, GAD_SERVER_FAILED } gad_server_state_t;
typedef struct {
    gad_wifi_state_t   state;
    gad_server_state_t server;
    bool               radio_on;
    char               ssid[GAD_WIFI_SSID_LEN];
} gad_wifi_status_t;
gad_wifi_status_t gad_platform_wifi_status(void);
