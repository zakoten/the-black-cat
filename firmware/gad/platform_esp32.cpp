// platform_esp32.cpp
// The "gad_platform_*" functions (see app/gad_platform.h) on the real device:
// - the time comes from the PCF85063 clock, which has its own backup battery
// - the two A/B saves live in NVS (the "key-value" memory in the ESP32 flash):
//   each key write is atomic, so if power drops halfway the old version
//   remains. Together with the two checksummed copies: no data lost.

#include <Arduino.h>
#include <Preferences.h>
#include <Wire.h>
#include <time.h>
#include "gad_platform.h"
#include "core/gad_model.h"

#define RTC_ADDR 0x51                 // PCF85063
static Preferences    s_prefs;
static bool           s_prefs_open = false;

static const char *slot_key(int slot)
{
    static char key[4];
    snprintf(key, sizeof(key), "s%d", slot & 7);
    return key;
}

static bool prefs(void)
{
    if (!s_prefs_open) s_prefs_open = s_prefs.begin("gad", false);
    return s_prefs_open;
}

// Reads the clock. false if it does not answer or the date does not exist: a wrong reading
// would change the game day. (The SensorLib function ignores errors.)
static bool rtc_read(int64_t *out)
{
    static const uint8_t MONTH_DAYS[12] = { 31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    uint8_t r[7];
    Wire.beginTransmission(RTC_ADDR);
    Wire.write(0x04);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(RTC_ADDR, sizeof(r)) != sizeof(r)) return false;
    Wire.readBytes(r, sizeof(r));
    r[0] &= 0x7F; r[1] &= 0x7F; r[2] &= 0x3F; r[3] &= 0x3F; r[4] = 0; r[5] &= 0x1F;
    int v[7];
    for (int i = 0; i < 7; i++) {
        if ((r[i] & 0x0F) > 9 || (r[i] >> 4) > 9) return false;
        v[i] = (r[i] >> 4) * 10 + (r[i] & 0x0F);
    }
    if (v[0] > 59 || v[1] > 59 || v[2] > 23 || v[5] < 1 || v[5] > 12) return false;
    if (v[3] < 1 || v[3] > MONTH_DAYS[v[5] - 1]) return false;
    *out = (int64_t)gad_days_from_civil(2000 + v[6], v[5], v[3]) * 86400 + v[2] * 3600 + v[1] * 60 + v[0];
    return true;
}

static gad_clock_filter_t s_clock;

// The clock was just set: the next reading is valid right away
void platform_clock_set(void) { s_clock = gad_clock_filter_t(); }

void gad_platform_now(gad_datetime_t *out)
{
    int64_t t = 0, again = 0;
    bool ok = rtc_read(&t);
    // First reading: nothing to compare it with yet, so two equal readings are needed
    for (int i = 0; !s_clock.has && i < 5; i++) {
        ok = rtc_read(&t) && rtc_read(&again) && again - t >= 0 && again - t <= 1;
        if (ok) break;
        delay(5);
    }
    const time_t now = (time_t)gad_clock_filter(&s_clock, ok, t, millis());
    struct tm tm;
    gmtime_r(&now, &tm);                  // already local hours: no time zone to apply
    out->year    = (uint16_t)(tm.tm_year + 1900);
    out->month   = (uint8_t)(tm.tm_mon + 1);
    out->day     = (uint8_t)tm.tm_mday;
    out->hour    = (uint8_t)tm.tm_hour;
    out->minute  = (uint8_t)tm.tm_min;
    out->second  = (uint8_t)tm.tm_sec;
    // We compute the day of the week from the date: the clock's one
    // is right only if someone set it correctly
    out->weekday = gad_weekday_of_day(gad_days_from_civil(out->year, out->month, out->day));
}

// Position for sunrise and sunset: written by net.cpp when it gets it from the internet ("lat", "lon")
static bool  s_loc_loaded = false, s_loc_ok = false;
static float s_lat, s_lon;

bool gad_platform_location(float *lat, float *lon)
{
    if (!s_loc_loaded) {
        s_loc_loaded = true;
        if (prefs() && s_prefs.isKey("lat") && s_prefs.isKey("lon")) {
            s_lat = s_prefs.getFloat("lat");
            s_lon = s_prefs.getFloat("lon");
            s_loc_ok = true;
        }
    }
    if (!s_loc_ok) return false;
    *lat = s_lat;
    *lon = s_lon;
    return true;
}

void platform_store_location(float lat, float lon)
{
    if (prefs()) {
        s_prefs.putFloat("lat", lat);
        s_prefs.putFloat("lon", lon);
    }
    s_lat = lat;
    s_lon = lon;
    s_loc_ok = s_loc_loaded = true;
}

bool gad_platform_storage_read(int slot, void *buf, size_t len)
{
    if (!prefs()) return false;
    if (s_prefs.getBytesLength(slot_key(slot)) != len) return false;
    return s_prefs.getBytes(slot_key(slot), buf, len) == len;
}

bool gad_platform_storage_exists(int slot)
{
    return prefs() && s_prefs.isKey(slot_key(slot));
}

bool gad_platform_storage_write(int slot, const void *buf, size_t len)
{
    if (!prefs()) return false;
    return s_prefs.putBytes(slot_key(slot), buf, len) == len;
}
