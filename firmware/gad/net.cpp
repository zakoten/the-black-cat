// net.cpp
// Device network: Wi-Fi, exact time (NTP) and MQTT with the web page.
// The contract with the page is docs/protocollo-mqtt.md: if it changes there, it must change here.
//
// BATTERY: Wi-Fi on uses a lot of power. That is why we do not stay always connected:
// we connect "in sessions" (one every SYNC_EVERY_MS, or right away if there is a gesture to send),
// exchange the messages and turn the radio off after ONLINE_STAY_MS of quiet.
// That is fine because on the broker everything is "retained": what arrives while we are off
// waits for us there and we receive it at the next session.
//
// Example session:
//   10:00:00  turns Wi-Fi on, tries the home network
//   10:00:04  connected. If it has not done so in the last 12 hours it asks for the exact time and writes it to the clock
//   10:00:06  connects to the broker: receives config, tasks, partner gestures; publishes progress
//   10:00:36  30 seconds with nothing new: turns everything off until 10:10
//
// THREADS: MQTT runs in its own FreeRTOS task, but LVGL and the game state are touched only from the
// main loop. Received messages go into a queue and we read them in net_poll()
// (an LVGL timer, so in the main loop).

#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <lvgl.h>
#include <time.h>
#include <sys/time.h>
#include "esp_sntp.h"
#include "mqtt_client.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_ota_ops.h"
#include "esp_now.h"
#include "esp_wifi.h"
#include "mbedtls/pk.h"
#include "mbedtls/sha256.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "SensorPCF85063.hpp"
#include "gad_app.h"
#include "net.h"
#include "gad_platform.h"
#include "core/gad_sun.h"
#include "core/gad_storage.h"
#include "ui/ui_sky.h"
#include "ui/gad_ui.h"
#include <math.h>

#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.example.h"
#endif

extern SensorPCF85063 g_rtc;                         // created in gad.ino
void platform_store_location(float lat, float lon);   // platform_esp32.cpp
void platform_clock_set(void);

// ---------------------------------------------------------------------------
// Timings
// ---------------------------------------------------------------------------
#define POLL_MS          250
#define SYNC_EVERY_MS    (3u * 60u * 1000u)    // one session every 3 minutes
#define SYNC_FAILED_MS   (10u * 60u * 1000u)   // if the last one failed: searching for a network costs power
#define SYNC_WAKE_MS     (60u * 1000u)         // screen on: checks whether a minute has passed
// Gesture to send and network not working: retry soon, then less and less often (searching for a network costs power)
static const uint32_t RETRY_MS[] = { 30u * 1000u, 60u * 1000u, 120u * 1000u, 300u * 1000u, 600u * 1000u };
#define SYNC_WAKE_FAIL_MS (5u * 60u * 1000u)   // screen on, but last time the network did not work
#define WIFI_TIMEOUT_MS  (15u * 1000u)         // for each network
#define WAKE_SEARCH_MS   (4u * 1000u)          // screen on: first search for the partner, then the network
#define SCAN_TIMEOUT_MS  (15u * 1000u)         // network search: 3 seconds are usually enough
#define SCAN_READ_MS     (3u * 1000u)          // time to read its results
#define NTP_TIMEOUT_MS   (10u * 1000u)
#define NTP_EVERY_MS     (12u * 3600u * 1000u)
#define MQTT_TIMEOUT_MS  (20u * 1000u)
// Stays connected 6 s after the last news: short sessions, so many more can be done
// with the same battery. 30 s only when waiting for the backup of a new pet.
#define ONLINE_STAY_MS   (6u * 1000u)
#define BACKUP_STAY_MS   (30u * 1000u)
#define LOC_EVERY_MS     (24u * 3600u * 1000u) // position for sunrise and sunset: once a day
#define WX_EVERY_MS      (60u * 60u * 1000u)   // weather: once an hour
#define RETRY_WX_MS      (10u * 60u * 1000u)   // weather not arrived: retry after 10 minutes
#define WX_STALE_MS      (6u * 3600u * 1000u)  // weather too old: back to clear

// Italian time with automatic daylight saving switch
#define TZ_ITALY "CET-1CEST,M3.5.0,M10.5.0/3"

#define ROOT        "gad/v1"
// Grows with every published update. From 6.1: version x 100 + fix (601 = 6.1, 700 = 7).
// Up to 6 it was just the version number: 601 is still bigger, so a device on 6 updates.
#define GAD_FW_VERSION 601

// Name, server and password live in the device memory (NVS "gadid"): they are written
// by the cable install. This way the program is the same for everyone and contains no passwords.
static char s_id[4] = "", s_host[80] = "", s_client[12] = "";
static int  s_port = 8883;

static const char *dev_topic(const char *name)
{
    static char buf[10][40];                   // the texts are needed briefly: 10 slots in rotation
    static int i = 0;
    i = (i + 1) % 10;
    snprintf(buf[i], sizeof(buf[i]), ROOT "/dev/%s/%s", s_id, name);
    return buf[i];
}
#define DEV_TOPIC(name) dev_topic(name)
#define MAX_GESTURES 10

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------
// Wi-Fi networks saved by the user (Settings > Wi-Fi), in NVS: namespace "gadwifi",
// keys "s0".."s3" (name) and "p0".."p3" (password), "n" = how many. The most recent is the last.
typedef struct { char ssid[GAD_WIFI_SSID_LEN]; char pass[GAD_WIFI_PASS_LEN]; } wifi_net_t;
static wifi_net_t  s_nets[GAD_WIFI_MAX_SAVED];
static int         s_net_count = 0;
static Preferences s_wifi_nv;

static char s_mqtt_pass[80];                 // device MQTT password (see secrets.example.h)
static bool s_enabled = false;

typedef enum { NET_OFF, NET_WIFI, NET_NTP, NET_MQTT, NET_ONLINE, NET_OTA } net_state_t;

static net_state_t s_state = NET_OFF;
static int         s_wifi_idx = 0;
static uint32_t    s_step_ms = 0;            // when the current step started
static uint32_t    s_last_session_ms = 0;
static bool        s_ever_tried = false;
static bool        s_ntp_done = false;
static uint32_t    s_last_ntp_ms = 0;
static time_t      s_time_before_ntp = 0;    // clock time before the sync
static bool        s_backup_seen = false;    // in this session the progress backup has arrived
static bool        s_session_long = false;   // this session stayed online long enough (see NET_ONLINE)
static uint32_t    s_activity_ms = 0;        // last news during the session
static uint32_t    s_published_rev = 0;

static bool        s_scanning = false;       // network search in progress: no sessions

static esp_mqtt_client_handle_t s_mqtt = NULL;
static volatile bool s_mqtt_up = false;      // written by the MQTT task
static volatile bool s_mqtt_lost = false;
static volatile bool s_mqtt_refused = false;  // the broker refused name or password
static volatile int  s_wifi_reason = 0;       // last useful disconnect reason (Wi-Fi event)
static gad_wifi_status_t s_status = {};       // for Settings > Wi-Fi
static volatile int  s_gest_msg_id = -1;
static volatile bool s_gest_acked = false;

static bool  s_last_ok = false;              // the last session reached the server
static uint8_t s_fails = 0;                  // sessions in a row failing to send
static uint32_t s_gseen = 0;                 // last partner gesture already put on screen
static int      s_letter_year = 0;           // saved December 17 letter, 0 = none
static uint32_t s_seen[GAD_SEEN_COUNT];
static int      s_partner_kind = -1;         // last partner character seen nearby
static char  s_partner[4] = "";              // "d2" etc., from the config
static char *s_last_tasks = NULL;            // last tasks message (to apply it again after a reset)

// Gestures we sent: the last 10, also saved in flash so they are not lost if the battery dies
typedef struct { uint32_t seq; uint8_t g; uint32_t at; } gesture_t;
static gesture_t s_out[MAX_GESTURES];
static int       s_out_count = 0;
static bool      s_out_pending = false;      // there is something to send

static Preferences s_nv;                     // namespace "gadnet": network data

// Received messages, from the MQTT task to the main loop
typedef struct { char *topic; char *data; } inbox_msg_t;
static QueueHandle_t s_inbox = NULL;

// ---------------------------------------------------------------------------
// Dates
// ---------------------------------------------------------------------------
// Opposite of gad_days_from_civil: from the day number to the date (H. Hinnant's algorithm)
static void civil_from_days(int32_t z, int *y, int *m, int *d)
{
    z += 719468;
    int32_t era = (z >= 0 ? z : z - 146096) / 146097;
    uint32_t doe = (uint32_t)(z - era * 146097);
    uint32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    uint32_t mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1);
    *m = (int)(mp < 10 ? mp + 3 : mp - 9);
    *y = (int)(yoe + era * 400 + (*m <= 2));
}

// Time of the battery-backed clock (RTC) as time_t
static time_t rtc_time(void)
{
    gad_datetime_t t;
    gad_platform_now(&t);
    struct tm lt = {};
    lt.tm_year = t.year - 1900; lt.tm_mon = t.month - 1; lt.tm_mday = t.day;
    lt.tm_hour = t.hour; lt.tm_min = t.minute; lt.tm_sec = t.second; lt.tm_isdst = -1;
    return mktime(&lt);
}

// At power on the system time is missing: we take it from the clock (which has its own battery)
static void system_time_from_rtc(void)
{
    struct timeval tv = { rtc_time(), 0 };
    settimeofday(&tv, NULL);
}

static int64_t quartz_now(void);
static void meet_clock_moved(int64_t seconds);

static void rtc_from_system_time(void)
{
    const int64_t before = quartz_now();
    time_t now = time(NULL);
    struct tm lt;
    localtime_r(&now, &lt);
    g_rtc.setDateTime(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday, lt.tm_hour, lt.tm_min, lt.tm_sec);
    platform_clock_set();
    meet_clock_moved(quartz_now() - before);         // the meeting with the partner moves with the clock
}

// ---------------------------------------------------------------------------
// Flash (NVS)
// ---------------------------------------------------------------------------
static void save_gestures(void)
{
    s_nv.putBytes("gout", s_out, sizeof(gesture_t) * s_out_count);
    s_nv.putUChar("gpend", s_out_pending ? 1 : 0);
}

static void load_gestures(void)
{
    size_t len = s_nv.getBytesLength("gout");
    if (len % sizeof(gesture_t) == 0 && len <= sizeof(s_out)) {
        s_nv.getBytes("gout", s_out, len);
        s_out_count = (int)(len / sizeof(gesture_t));
    }
    s_out_pending = s_nv.getUChar("gpend", 0) != 0;
}

// ---------------------------------------------------------------------------
// MQTT: MQTT task (only flags and queue, no LVGL)
// ---------------------------------------------------------------------------
static char *dup_n(const char *src, int len)
{
    char *p = (char *)malloc((size_t)len + 1);
    if (!p) return NULL;
    memcpy(p, src, (size_t)len);
    p[len] = 0;
    return p;
}

static void mqtt_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg; (void)base;
    esp_mqtt_event_handle_t ev = (esp_mqtt_event_handle_t)data;
    switch ((esp_mqtt_event_id_t)id) {
    case MQTT_EVENT_CONNECTED:    s_mqtt_up = true; break;
    case MQTT_EVENT_ERROR:
        if (ev->error_handle && ev->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED) s_mqtt_refused = true;
        break;
    case MQTT_EVENT_DISCONNECTED: s_mqtt_up = false; s_mqtt_lost = true; break;
    case MQTT_EVENT_PUBLISHED:
        if (ev->msg_id == s_gest_msg_id) s_gest_acked = true;
        break;
    case MQTT_EVENT_DATA: {
        // Only messages that arrived whole (the buffer is 4 KB, ours are much smaller)
        if (ev->current_data_offset != 0 || ev->data_len != ev->total_data_len) break;
        inbox_msg_t m = { dup_n(ev->topic, ev->topic_len), dup_n(ev->data, ev->data_len) };
        if (!m.topic || !m.data || xQueueSend(s_inbox, &m, 0) != pdTRUE) { free(m.topic); free(m.data); }
        break;
    }
    default: break;
    }
}

// ---------------------------------------------------------------------------
// Publishing (main loop)
// ---------------------------------------------------------------------------
static int publish(const char *topic, const char *payload)
{
    return esp_mqtt_client_publish(s_mqtt, topic, payload, 0, 1 /* QoS */, 1 /* retained */);
}

static void publish_progress(void)
{
    const gad_state_t *st = gad_app_state();
    JsonDocument doc;
    doc["v"] = 1;
    doc["at"] = (uint32_t)time(NULL);
    int y, m, d;
    civil_from_days(st->day, &y, &m, &d);
    char day[12];
    snprintf(day, sizeof(day), "%04d-%02d-%02d", y, m, d);
    doc["day"] = day;
    doc["level"] = gad_model_level(st).level;
    doc["exp_x10"] = st->total_exp_x10;
    doc["streak"] = st->streak;
    doc["mult_x10"] = gad_model_multiplier_x10(st);
    doc["happiness_x10"] = gad_app_happiness_x10();
    doc["words_today"] = st->words_today;
    doc["focus_min_today"] = st->focus_min_today;
    doc["character"] = st->character;              // the web page shows the right portrait
    doc["fw"] = GAD_FW_VERSION;                    // and the firmware version
    JsonArray done = doc["done"].to<JsonArray>();
    JsonArray today = doc["today"].to<JsonArray>();
    for (int i = 0; i < st->today_count; i++) {
        today.add(st->today_ids[i]);
        if (gad_model_task_done(st, i)) done.add(st->today_ids[i]);
    }
    char buf[512];
    serializeJson(doc, buf, sizeof(buf));
    publish(DEV_TOPIC("progress"), buf);
    s_published_rev = gad_app_progress_rev();
}

static void publish_gestures(void)
{
    JsonDocument doc;
    doc["v"] = 1;
    JsonArray items = doc["items"].to<JsonArray>();
    for (int i = 0; i < s_out_count; i++) {
        JsonObject o = items.add<JsonObject>();
        o["seq"] = s_out[i].seq;
        o["g"] = s_out[i].g;
        o["at"] = s_out[i].at;
    }
    char buf[640];
    serializeJson(doc, buf, sizeof(buf));
    s_gest_acked = false;
    s_gest_msg_id = publish(DEV_TOPIC("gestures"), buf);
}

// Called by the interface (Messages screen) when a gesture is sent
static void queue_gesture(int g)
{
    uint32_t seq = s_out_count ? s_out[s_out_count - 1].seq + 1 : 1;
    if (s_out_count == MAX_GESTURES) {
        memmove(s_out, s_out + 1, sizeof(gesture_t) * (MAX_GESTURES - 1));
        s_out_count--;
    }
    s_out[s_out_count++] = { seq, (uint8_t)g, (uint32_t)time(NULL) };
    s_out_pending = true;
    s_fails = 0;                                      // new message: retry right away
    save_gestures();                                  // even if it turns off now, the gesture is not lost
    if (s_state == NET_ONLINE) { publish_gestures(); s_activity_ms = millis(); }
}

// ---------------------------------------------------------------------------
// Received messages (main loop)
// ---------------------------------------------------------------------------
static void subscribe_partner(void)
{
    if (!s_mqtt || !s_mqtt_up || !s_partner[0]) return;
    char topic[48];
    snprintf(topic, sizeof(topic), ROOT "/dev/%s/gestures", s_partner);
    esp_mqtt_client_subscribe(s_mqtt, topic, 1);
}

static void on_config(JsonDocument &doc)
{
    char partner[4] = "";
    for (JsonArray pair : doc["pairs"].as<JsonArray>()) {
        const char *a = pair[0] | "";
        const char *b = pair[1] | "";
        if (!strcmp(a, s_id)) strlcpy(partner, b, sizeof(partner));
        if (!strcmp(b, s_id)) strlcpy(partner, a, sizeof(partner));
    }
    gad_app_set_paired(partner[0] != 0);
    if (strcmp(partner, s_partner) != 0) {
        strlcpy(s_partner, partner, sizeof(s_partner));
        // The gesture numbers belong to that partner: if it changes we start over
        if (partner[0] && s_nv.getString("gpart", "") != partner) {
            s_nv.putString("gpart", partner);
            s_nv.remove("gseen");
            s_gseen = 0;
            s_nv.remove("pkind");
            s_partner_kind = -1;
        }
        subscribe_partner();
    }
}

static void apply_tasks(JsonDocument &doc)
{
    gad_task_def_t defs[GAD_MAX_TASK_DEFS];
    memset(defs, 0, sizeof(defs));
    int n = 0;
    for (JsonObject t : doc["tasks"].as<JsonArray>()) {
        if (n >= GAD_MAX_TASK_DEFS) break;
        uint32_t id = t["id"] | 0u;
        const char *type = t["type"] | "";
        if (id == 0 || id > 65535) continue;
        gad_task_def_t *d = &defs[n];
        memset(d, 0, sizeof(*d));
        d->id = (uint16_t)id;
        if (!strcmp(type, "daily")) {
            d->type = GAD_TASK_DAILY;
        } else if (!strcmp(type, "weekdays")) {
            d->type = GAD_TASK_WEEKDAYS;
            for (JsonVariant day : t["days"].as<JsonArray>()) {
                int v = day | -1;
                if (v >= 0 && v <= 6) d->weekday_mask |= (uint8_t)(1u << v);
            }
        } else if (!strcmp(type, "once")) {
            int yy, mm, dd;
            if (sscanf(t["date"] | "", "%d-%d-%d", &yy, &mm, &dd) != 3) continue;
            d->type = GAD_TASK_ONCE;
            d->once_day = gad_days_from_civil(yy, mm, dd);
        } else if (!strcmp(type, "dates")) {
            d->type = GAD_TASK_DATES;
            int k = 0;
            for (JsonVariant v : t["dates"].as<JsonArray>()) {
                int yy, mm, dd;
                if (k < GAD_TASK_MAX_DATES && sscanf(v | "", "%d-%d-%d", &yy, &mm, &dd) == 3)
                    d->dates[k++] = (uint16_t)gad_days_from_civil(yy, mm, dd);
            }
            if (k == 0) continue;
        } else {
            continue;                                   // unknown type (future version)
        }
        strlcpy(d->title, t["title"] | "", sizeof(d->title));
        n++;
    }
    gad_app_set_tasks(defs, n);
}

static void on_tasks(JsonDocument &doc, const char *raw)
{
    // The retained message arrives at every session: we save only if the list changed.
    // We compare the content (CRC), not the rev number: two changes almost together (page and bot)
    // can have the same rev with different lists.
    // Without a list the message is broken: it must not delete the tasks (to delete them the list is empty).
    if (!doc["tasks"].is<JsonArray>()) return;
    uint32_t rev = gad_crc32(raw, strlen(raw)) | 1u;     // never 0: 0 means "always apply"
    free(s_last_tasks);
    s_last_tasks = strdup(raw);
    if (rev != 0 && rev == s_nv.getUInt("trev", 0)) return;
    apply_tasks(doc);
    s_nv.putUInt("trev", rev);
}

static void on_my_progress(JsonDocument &doc)
{
    // Backup on the broker: needed only if the device lost its memory (new pet). A pet that
    // already has its data ignores it: this way a fake message cannot change its progress.
    s_backup_seen = true;
    if (!s_nv.getBool("bkwait", false)) return;
    uint32_t exp = doc["exp_x10"] | 0u;
    uint32_t streak = doc["streak"] | 0u;
    gad_app_restore_progress(exp, (uint16_t)(streak > 65535u ? 65535u : streak));   // the app applies the caps
    s_nv.putBool("bkwait", false);
}

static void on_my_gestures(JsonDocument &doc)
{
    // If the broker has a list newer than ours (e.g. firmware reflashed), we start from there
    JsonArray items = doc["items"].as<JsonArray>();
    uint32_t top = 0;
    for (JsonObject o : items) {
        uint32_t seq = o["seq"] | 0u;
        if (seq > top) top = seq;
    }
    uint32_t mine = s_out_count ? s_out[s_out_count - 1].seq : 0;
    if (top <= mine) return;
    s_out_count = 0;
    for (JsonObject o : items) {
        if (s_out_count == MAX_GESTURES) break;
        s_out[s_out_count++] = { o["seq"] | 0u, (uint8_t)(o["g"] | 0), o["at"] | 0u };
    }
    s_out_pending = false;
    save_gestures();
}

static void on_partner_gestures(JsonDocument &doc)
{
    // "gseen" (in flash) is the last gesture answered with OK; s_gseen the last put on screen.
    // This way a gesture not yet seen shows up again after a restart.
    const bool first_time = !s_nv.isKey("gseen");
    uint32_t base = s_nv.getUInt("gseen", 0);
    JsonArray items = doc["items"].as<JsonArray>();
    if (first_time) {
        // The first time with this partner: gestures older than a day are not shown
        const uint32_t now = (uint32_t)time(NULL);
        for (JsonObject o : items) {
            uint32_t seq = o["seq"] | 0u, at = o["at"] | 0u;
            if (seq > base && at + 86400u < now) base = seq;
        }
        s_nv.putUInt("gseen", base);
    }
    if (s_gseen < base) s_gseen = base;
    for (JsonObject o : items) {                      // they are in order, oldest first
        uint32_t seq = o["seq"] | 0u;
        if (seq <= s_gseen) continue;
        s_gseen = seq;
        gad_app_gesture_received(o["g"] | 0, seq);
    }
}

static void gesture_seen(uint32_t seq)
{
    if (seq > s_nv.getUInt("gseen", 0)) s_nv.putUInt("gseen", seq);
}

// Words added by the Discord bot (/words): like gestures, a list with a growing number.
// We remember the last number already counted, so each addition counts only once.
static void on_words(JsonDocument &doc)
{
    bool first_time = !s_nv.isKey("wseen");
    uint32_t seen = s_nv.getUInt("wseen", 0), top = seen;
    uint64_t total = 0;
    for (JsonObject o : doc["items"].as<JsonArray>()) {
        uint32_t seq = o["seq"] | 0u;
        uint32_t n = o["n"] | 0u;
        if (n > 99999u) n = 99999u;                     // like the bot: an addition is never more than this
        if (seq > seen) total += n;
        if (seq > top) top = seq;
    }
    if (total > GAD_WORDS_CAP_PER_ADD) total = GAD_WORDS_CAP_PER_ADD;
    if (top == seen && !first_time) return;
    s_nv.putUInt("wseen", top);
    // First boot (or firmware reflashed): the old additions are already in the save
    if (!first_time && total > 0) gad_app_add_words((uint32_t)total);
}

static void on_anniversary(JsonDocument &doc)
{
    // We keep it in flash for the December 17 screen (even if there is no network that day)
    char text[GAD_LETTER_LEN];
    strlcpy(text, doc["text"] | "", sizeof(text));
    const uint16_t year = text[0] ? (uint16_t)(doc["year"] | 0) : 0;
    s_nv.putString("anniv", text);
    s_nv.putUShort("anniv_y", year);
    s_letter_year = year;
}

int gad_platform_letter_year(void) { return s_letter_year; }

void gad_platform_letter_text(char *buf, size_t len)
{
    buf[0] = 0;
    s_nv.getString("anniv", buf, len);
}

static const char *const SEEN_KEY[GAD_SEEN_COUNT] = { "anniv_op", "party" };
uint32_t gad_platform_seen(int what) { return s_seen[what]; }

void gad_platform_set_seen(int what, uint32_t day)
{
    s_seen[what] = day;
    s_nv.putUInt(SEEN_KEY[what], day);
}

int gad_platform_partner_kind(void) { return s_partner_kind; }

static void letter_load(void)
{
    s_letter_year = s_nv.getUShort("anniv_y", 0);
    for (int i = 0; i < GAD_SEEN_COUNT; i++) s_seen[i] = s_nv.getUInt(SEEN_KEY[i], 0);
    s_partner_kind = s_nv.getUChar("pkind", 255);
    if (s_partner_kind >= GAD_CHARACTER_COUNT) s_partner_kind = -1;
}

static void reset_answer(bool yes)
{
    if (!yes) return;                   // "Keep": nothing happens
    s_nv.putUInt("trev", 0);
    // First we mark "new pet, wait for the backup", then we reset (the reset saves right away):
    // if power drops in between, on restart the device does not publish zeroed progress
    s_nv.putBool("bkwait", true);
    s_nv.putUChar("bkmiss", 0);
    gad_app_factory_reset();
    if (s_last_tasks) {                 // the tasks stay those of the page
        JsonDocument t;
        if (!deserializeJson(t, s_last_tasks)) apply_tasks(t);
    }
}

static void on_command(JsonDocument &doc)
{
    uint32_t n = doc["reset"] | 0u;
    if (!s_nv.isKey("reset_n")) {       // first boot: an old reset left on the broker does not count
        s_nv.putUInt("reset_n", n);
        return;
    }
    if (n <= s_nv.getUInt("reset_n", 0)) return;
    s_nv.putUInt("reset_n", n);
    // Erasing everything is irreversible: it is decided by whoever holds the device, not the network
    gad_ui_confirm("Reset", "The admin page asked to erase this Gad. All progress on this device will be lost.",
                   "Hold to erase all", "Keep my Gad", reset_answer);
}

static void handle(const char *topic, const char *data)
{
    if (!data[0]) return;                           // empty message = deleted on the broker
    JsonDocument doc;
    if (deserializeJson(doc, data)) return;         // broken JSON: we ignore it
    if ((doc["v"] | 0) != 1) return;                // format version we do not know

    char partner_topic[48] = "";
    if (s_partner[0]) snprintf(partner_topic, sizeof(partner_topic), ROOT "/dev/%s/gestures", s_partner);

    if      (!strcmp(topic, ROOT "/config"))            on_config(doc);
    else if (!strcmp(topic, DEV_TOPIC("tasks")))        on_tasks(doc, data);
    else if (!strcmp(topic, DEV_TOPIC("progress")))     on_my_progress(doc);
    else if (!strcmp(topic, DEV_TOPIC("gestures")))     on_my_gestures(doc);
    else if (!strcmp(topic, DEV_TOPIC("anniversary")))  on_anniversary(doc);
    else if (!strcmp(topic, DEV_TOPIC("command")))      on_command(doc);
    else if (!strcmp(topic, DEV_TOPIC("words")))        on_words(doc);
    else if (partner_topic[0] && !strcmp(topic, partner_topic)) on_partner_gestures(doc);
}

static void drain_inbox(void)
{
    inbox_msg_t m;
    while (xQueueReceive(s_inbox, &m, 0) == pdTRUE) {
        handle(m.topic, m.data);
        free(m.topic);
        free(m.data);
        s_activity_ms = millis();
    }
}

// ---------------------------------------------------------------------------
// Session: Wi-Fi -> time -> MQTT -> online -> off
// ---------------------------------------------------------------------------
static void go(net_state_t st)
{
    static const char *const NAMES[] = { "off", "Wi-Fi", "time", "server", "connected", "update" };
    if (st != s_state) Serial.printf("Network: %s\n", NAMES[st]);
    s_state = st;
    s_step_ms = millis();
}

static bool near_wanted(void);
static bool meet_soon(void);
static void near_stop(void);

static void stop_all(void)
{
    if (s_mqtt) {
        esp_mqtt_client_stop(s_mqtt);
        esp_mqtt_client_destroy(s_mqtt);
        s_mqtt = NULL;
    }
    s_mqtt_up = false;
    // If searching for the partner the radio stays on: turning it off and on stops the screen.
    // Also while searching for networks: turning it off would stop the search
    if (near_wanted() || s_scanning) WiFi.disconnect(false);
    else { WiFi.disconnect(true); WiFi.mode(WIFI_OFF); }
    if (s_last_ok && !s_out_pending) s_fails = 0;
    else if (s_fails < sizeof(RETRY_MS) / sizeof(RETRY_MS[0])) s_fails++;
    s_last_session_ms = millis();
    go(NET_OFF);
}

// Internet time (NTP) is not signed: a fake Wi-Fi network could send a wrong one and
// make the pet "live" days that did not pass. If the clock was already right (plausible year) and
// the new time is more than 2 days away, we accept it only if a second sync, in
// another session, gives the same jump. Otherwise we go back to the previous time.
#define NTP_MAX_JUMP_S  (2 * 24 * 3600)
static bool ntp_time_trusted(void)
{
    time_t now = time(NULL), before = s_time_before_ntp;
    struct tm tb;
    localtime_r(&before, &tb);
    if (tb.tm_year + 1900 < 2026) return true;               // clock never set: we trust it
    int64_t jump = (int64_t)now - (int64_t)before;
    if (jump < NTP_MAX_JUMP_S && jump > -NTP_MAX_JUMP_S) { s_nv.remove("ntpjump"); return true; }
    int32_t prev = s_nv.getInt("ntpjump", 0);
    int64_t diff = jump - prev;
    if (prev != 0 && diff < 3600 && diff > -3600) { s_nv.remove("ntpjump"); return true; }   // confirmed
    s_nv.putInt("ntpjump", (int32_t)(jump > INT32_MAX ? INT32_MAX : jump < INT32_MIN ? INT32_MIN : jump));
    struct timeval tv = { before, 0 };
    settimeofday(&tv, NULL);                                 // for now we keep the previous clock
    Serial.println("Internet time very different: waiting for confirmation");
    return false;
}

static void start_wifi(int idx)
{
    near_stop();
    s_wifi_idx = idx;
    s_wifi_reason = 0;
    s_status.state = GAD_WIFI_CONNECTING;
    s_status.server = GAD_SERVER_NONE;
    strlcpy(s_status.ssid, s_nets[idx].ssid, sizeof(s_status.ssid));
    WiFi.mode(WIFI_STA);
    WiFi.begin(s_nets[idx].ssid, s_nets[idx].pass);
    go(NET_WIFI);
}

static void start_mqtt(void)
{
    static char uri[96];
    snprintf(uri, sizeof(uri), "mqtts://%s:%d", s_host, s_port);
    esp_mqtt_client_config_t cfg = {};
    cfg.broker.address.uri = uri;
    cfg.broker.verification.crt_bundle_attach = esp_crt_bundle_attach;   // public certificates included
    cfg.credentials.username = s_id;
    snprintf(s_client, sizeof(s_client), "gad-%s", s_id);
    cfg.credentials.client_id = s_client;
    cfg.credentials.authentication.password = s_mqtt_pass;
    cfg.session.keepalive = 60;
    cfg.network.disable_auto_reconnect = true;      // we handle the sessions
    cfg.buffer.size = 4096;

    s_mqtt_up = false;
    s_mqtt_lost = false;
    s_mqtt_refused = false;
    s_status.server = GAD_SERVER_CONNECTING;
    s_mqtt = esp_mqtt_client_init(&cfg);
    if (!s_mqtt) { stop_all(); return; }
    esp_mqtt_client_register_event(s_mqtt, MQTT_EVENT_ANY, mqtt_event, NULL);
    esp_mqtt_client_start(s_mqtt);
    go(NET_MQTT);
}

// Why Wi-Fi did not connect (reason from the disconnect event)
static gad_wifi_state_t wifi_failure(void)
{
    switch (s_wifi_reason) {
    case WIFI_REASON_AUTH_EXPIRE:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_HANDSHAKE_TIMEOUT: return GAD_WIFI_BAD_PASSWORD;
    case WIFI_REASON_NO_AP_FOUND:       return GAD_WIFI_NOT_FOUND;
    default:                            return GAD_WIFI_FAILED;
    }
}

static void on_online(void)
{
    s_status.server = GAD_SERVER_OK;
    const char *mine[] = { ROOT "/config", DEV_TOPIC("tasks"), DEV_TOPIC("progress"),
                                  DEV_TOPIC("gestures"), DEV_TOPIC("anniversary"), DEV_TOPIC("command"),
                                  DEV_TOPIC("words") };
    for (const char *t : mine) esp_mqtt_client_subscribe(s_mqtt, t, 1);
    subscribe_partner();
    // We publish progress only after receiving the backup (see NET_ONLINE):
    // this way a device that lost its memory first restores, then publishes
    s_last_ok = true;
    s_published_rev = gad_app_progress_rev() - 1;
    s_backup_seen = false;
    s_session_long = false;
    if (s_out_pending) publish_gestures();
    s_activity_ms = millis();
    go(NET_ONLINE);
}

// ---------------------------------------------------------------------------
// Saved networks and search (gad_platform_wifi_* functions, used by Settings > Wi-Fi)
// ---------------------------------------------------------------------------
static void load_nets(void)
{
    char key[4];
    s_net_count = s_wifi_nv.getUChar("n", 0);
    if (s_net_count > GAD_WIFI_MAX_SAVED) s_net_count = 0;
    for (int i = 0; i < s_net_count; i++) {
        snprintf(key, sizeof(key), "s%d", i);
        s_wifi_nv.getString(key, s_nets[i].ssid, sizeof(s_nets[i].ssid));
        snprintf(key, sizeof(key), "p%d", i);
        s_wifi_nv.getString(key, s_nets[i].pass, sizeof(s_nets[i].pass));
    }
}

static void store_nets(void)
{
    char key[4];
    for (int i = 0; i < s_net_count; i++) {
        snprintf(key, sizeof(key), "s%d", i);
        s_wifi_nv.putString(key, s_nets[i].ssid);
        snprintf(key, sizeof(key), "p%d", i);
        s_wifi_nv.putString(key, s_nets[i].pass);
    }
    // The count last: if it turns off halfway, the networks already counted stay valid
    s_wifi_nv.putUChar("n", (uint8_t)s_net_count);
}

static void remove_net(int i)
{
    memmove(&s_nets[i], &s_nets[i + 1], sizeof(wifi_net_t) * (s_net_count - i - 1));
    s_net_count--;
}

int gad_platform_wifi_saved(char ssids[][GAD_WIFI_SSID_LEN], int max)
{
    int n = 0;
    for (int i = s_net_count - 1; i >= 0 && n < max; i--)   // from the most recent
        strlcpy(ssids[n++], s_nets[i].ssid, GAD_WIFI_SSID_LEN);
    return n;
}

gad_wifi_status_t gad_platform_wifi_status(void)
{
    s_status.radio_on = s_state != NET_OFF;
    return s_status;
}

void gad_platform_wifi_forget(const char *ssid)
{
    if (strcmp(s_status.ssid, ssid) == 0 && s_state == NET_OFF) s_status = {};
    for (int i = 0; i < s_net_count; i++) {
        if (strcmp(s_nets[i].ssid, ssid) != 0) continue;
        remove_net(i);
        store_nets();
        return;
    }
}

bool gad_platform_wifi_save(const char *ssid, const char *pass)
{
    if (!ssid[0]) return false;
    char name[GAD_WIFI_SSID_LEN];
    strlcpy(name, ssid, sizeof(name));
    for (int i = 0; i < s_net_count; i++)              // if it was there, it goes back to the end (the most recent)
        if (strcmp(s_nets[i].ssid, name) == 0) { remove_net(i); break; }
    if (s_net_count == GAD_WIFI_MAX_SAVED) remove_net(0);   // full: the oldest goes
    strlcpy(s_nets[s_net_count].ssid, name, GAD_WIFI_SSID_LEN);
    strlcpy(s_nets[s_net_count].pass, pass, GAD_WIFI_PASS_LEN);
    s_net_count++;
    store_nets();
    if (s_state == NET_WIFI) stop_all();               // it was trying with the old data
    s_ever_tried = false;                              // we try the new network right away
    return true;
}

void gad_platform_wifi_scan_start(void)
{
    // Screen closed and reopened: the previous search is still running, we wait for that one
    if (s_scanning && WiFi.scanComplete() == WIFI_SCAN_RUNNING) return;
    // The search takes priority over a session that is still connecting
    if (s_state == NET_WIFI || s_state == NET_NTP || s_state == NET_MQTT) {
        stop_all();
        s_ever_tried = false;                          // after the search we retry right away
        s_status.state = GAD_WIFI_WAITING;
        s_status.server = GAD_SERVER_NONE;
    }
    near_stop();
    if (WiFi.getMode() == WIFI_OFF) WiFi.mode(WIFI_STA);
    WiFi.scanDelete();
    WiFi.setScanTimeout(SCAN_TIMEOUT_MS);
    WiFi.scanNetworks(true /* in background */, false /* no hidden networks */);
    s_scanning = true;
}

int gad_platform_wifi_scan_get(gad_wifi_ap_t *out, int max)
{
    int16_t found = WiFi.scanComplete();
    if (found == WIFI_SCAN_RUNNING) return -1;
    int n = 0;
    for (int i = 0; i < found; i++) {
        String name = WiFi.SSID(i);
        if (name.length() == 0) continue;
        int rssi = WiFi.RSSI(i);
        int k = 0;
        while (k < n && strcmp(out[k].ssid, name.c_str()) != 0) k++;   // same network, more access points
        if (k < n) { if (rssi > out[k].rssi) out[k].rssi = rssi; continue; }
        if (n == max) continue;
        strlcpy(out[n].ssid, name.c_str(), GAD_WIFI_SSID_LEN);
        out[n].rssi = rssi;
        out[n].secure = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
        n++;
    }
    for (int a = 1; a < n; a++)                         // from the strongest signal
        for (int b = a; b > 0 && out[b].rssi > out[b - 1].rssi; b--) {
            gad_wifi_ap_t t = out[b]; out[b] = out[b - 1]; out[b - 1] = t;
        }
    WiFi.scanDelete();
    s_scanning = false;
    if (s_state == NET_OFF) WiFi.mode(WIFI_OFF);        // search over, radio off
    return n;
}

// Search over but nobody reads the results (screen closed before): we close it ourselves, after a while.
// Not right away: the screen reads them every 0.3 seconds and would find "no networks".
static void scan_cleanup(void)
{
    static uint32_t done_ms = 0;
    if (!s_scanning || WiFi.scanComplete() == WIFI_SCAN_RUNNING) { done_ms = 0; return; }
    if (!done_ms) { done_ms = millis() | 1; return; }
    if (millis() - done_ms < SCAN_READ_MS) return;
    WiFi.scanDelete();
    s_scanning = false;
}

static uint32_t s_wake_ms = 0;                         // last time the screen turned on
bool screen_is_on(void);                               // gad.ino

static bool want_session(void)
{
    if (!s_enabled || s_net_count == 0 || s_scanning) return false;
    if (s_partner[0] && screen_is_on() && s_wake_ms && millis() - s_wake_ms < WAKE_SEARCH_MS) return false;
    if (meet_soon()) return false;                     // the meeting with the partner comes first
    if (!s_ever_tried) return true;
    uint32_t since = millis() - s_last_session_ms;
    if (s_out_pending && since >= RETRY_MS[s_fails ? s_fails - 1 : 0]) return true;
    return since >= (s_last_ok ? SYNC_EVERY_MS : SYNC_FAILED_MS);
}

// ---------------------------------------------------------------------------
// Position (sunrise and sunset) and weather
// ---------------------------------------------------------------------------
// With Wi-Fi on, in a separate task (the screen does not freeze while we wait):
// - once a day we ask a free service where the network is (the city,
//   from the internet address): enough to compute sunrise and sunset (core/gad_sun.h)
// - every hour we ask Open-Meteo for the current weather (free, no keys)
// The results are used by net_poll (NVS memory and graphics are touched from one place only).
static volatile bool  s_web_busy = false, s_loc_ready = false, s_wx_ready = false;
static volatile float s_loc_lat, s_loc_lon;
static volatile int   s_wx_code, s_wx_cloud;
static bool     s_loc_done = false, s_wx_done = false;
static uint32_t s_last_loc_ms = 0, s_last_wx_ms = 0, s_web_next_ms = 0;

// Downloads a short text (at most len-1 characters); true if the answer arrived
static bool http_get_text(const char *url, char *out, int len)
{
    esp_http_client_config_t cfg = {};
    cfg.url = url;
    cfg.timeout_ms = 8000;
    cfg.crt_bundle_attach = esp_crt_bundle_attach;
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return false;
    esp_http_client_set_header(c, "User-Agent", "gad-device");
    bool ok = false;
    if (esp_http_client_open(c, 0) == ESP_OK && esp_http_client_fetch_headers(c) >= 0 &&
        esp_http_client_get_status_code(c) == 200) {
        int total = 0, n;
        while (total < len - 1 && (n = esp_http_client_read(c, out + total, len - 1 - total)) > 0) total += n;
        out[total] = 0;
        ok = total > 0;
    }
    esp_http_client_cleanup(c);
    return ok;
}

static bool plausible(float lat, float lon) { return lat >= -90 && lat <= 90 && lon >= -180 && lon <= 180 && (lat != 0 || lon != 0); }

static bool fetch_location(float *lat, float *lon)
{
    char buf[96];
    // ipapi.co answers "41.9028,12.4964" (HTTPS only: a plain answer can be faked).
    // We keep one decimal place (~10 km): enough for sunrise, sunset and weather, and it does not point to the house.
    if (!http_get_text("https://ipapi.co/latlong/", buf, sizeof(buf)) || sscanf(buf, "%f,%f", lat, lon) != 2 ||
        !plausible(*lat, *lon))
        return false;
    *lat = roundf(*lat * 10.0f) / 10.0f;
    *lon = roundf(*lon * 10.0f) / 10.0f;
    return true;
}

// Current weather: WMO weather code and cloud cover in %
static bool fetch_weather(float lat, float lon, int *code, int *cloud)
{
    char url[200], buf[1024];
    snprintf(url, sizeof(url),
             "https://api.open-meteo.com/v1/forecast?latitude=%.1f&longitude=%.1f&current=weather_code,cloud_cover",
             lat, lon);
    if (!http_get_text(url, buf, sizeof(buf))) return false;
    JsonDocument doc;
    if (deserializeJson(doc, buf)) return false;
    JsonVariant cur = doc["current"];
    if (cur["weather_code"].isNull()) return false;
    *code = cur["weather_code"].as<int>();
    *cloud = cur["cloud_cover"] | 0;
    return true;
}

static void web_task(void *arg)
{
    const bool want_loc = (bool)(intptr_t)arg;
    float lat = 0, lon = 0;
    if (want_loc && fetch_location(&lat, &lon)) { s_loc_lat = lat; s_loc_lon = lon; s_loc_ready = true; }
    if (s_loc_ready || gad_platform_location(&lat, &lon)) {
        if (s_loc_ready) { lat = s_loc_lat; lon = s_loc_lon; }
        int code, cloud;
        if (fetch_weather(lat, lon, &code, &cloud)) { s_wx_code = code; s_wx_cloud = cloud; s_wx_ready = true; }
    }
    s_web_busy = false;
    vTaskDelete(NULL);
}

static void web_jobs(void)
{
    if (s_loc_ready) {                                   // position arrived: we save it
        s_loc_ready = false;
        s_loc_done = true;
        s_last_loc_ms = millis();
        platform_store_location(s_loc_lat, s_loc_lon);
        gad_app_time_changed();                          // the Home recomputes the sky
    }
    if (s_wx_ready) {                                    // weather arrived: we show it
        s_wx_ready = false;
        s_wx_done = true;
        s_last_wx_ms = millis();
        ui_sky_set_weather((ui_weather_t)gad_weather_from_wmo(s_wx_code, s_wx_cloud));
        Serial.printf("Weather: code %d, clouds %d%%\n", s_wx_code, s_wx_cloud);
        gad_app_time_changed();
    }
    // Weather older than 6 hours (no Wi-Fi for a long time): back to clear
    if (s_wx_done && millis() - s_last_wx_ms >= WX_STALE_MS) {
        s_wx_done = false;
        ui_sky_set_weather(UI_WEATHER_CLEAR);
        gad_app_time_changed();
    }
    if (s_web_busy || WiFi.status() != WL_CONNECTED) return;
    if (s_state != NET_MQTT && s_state != NET_ONLINE) return;
    if ((int32_t)(millis() - s_web_next_ms) < 0) return;   // last attempt too recent
    bool loc_due = !s_loc_done || millis() - s_last_loc_ms >= LOC_EVERY_MS;
    bool wx_due  = !s_wx_done || millis() - s_last_wx_ms >= WX_EVERY_MS;
    if (!loc_due && !wx_due) return;
    s_web_next_ms = millis() + RETRY_WX_MS;              // if something does not arrive, retry in 10 minutes
    s_web_busy = true;
    if (xTaskCreatePinnedToCore(web_task, "gadweb", 10240, (void *)(intptr_t)loc_due, 1, NULL, 0) != pdPASS) s_web_busy = false;
}

// ---------------------------------------------------------------------------
// Wi-Fi updates
// ---------------------------------------------------------------------------
// With the cable connected, once an hour, at the end of a session (with MQTT already closed: two
// encrypted connections together do not fit in memory):
//  1. downloads manifest.json (version, size, SHA-256 hash, signature)
//  2. checks the signature with the public key: without our secret key it cannot be done.
//     The signature also covers the version: an older one cannot be put back
//  3. downloads the program into the other half of the memory and checks the hash
//  4. when the screen has been off for a minute it saves and restarts
// The new version must manage to finish a session with the server (ota_confirm): if it restarts
// before, the device goes back to the previous one by itself. After 2 attempts it does not retry.
#define OTA_BASE      "https://gad-web.pages.dev/fw/"
#define OTA_EVERY_MS  (60u * 60u * 1000u)
#define OTA_MAX_TRIES 2

static const char OTA_PUBLIC_KEY[] =
    "-----BEGIN PUBLIC KEY-----\n"
    "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEb34rdPU+vQ4E1uagwUynG8yj0d50\n"
    "iHosmKrKrJYLNZq1ZwMCY846mf/lT9VHS42q/DocvIXTaF15FVzddbZeog==\n"
    "-----END PUBLIC KEY-----\n";

extern "C" bool verifyRollbackLater(void) { return true; }   // we give the confirmation
bool power_plugged(void);                                     // gad.ino
static volatile bool s_ota_busy = false, s_ota_ready = false;
static bool          s_ota_checked = false;
static uint32_t      s_ota_last_ms = 0;

static bool hex_bytes(const char *hex, uint8_t *out, size_t max, size_t *len)
{
    size_t n = strlen(hex);
    if (n % 2 || n / 2 > max) return false;
    for (size_t i = 0; i < n / 2; i++) {
        unsigned v;
        if (!isxdigit((unsigned char)hex[i * 2]) || !isxdigit((unsigned char)hex[i * 2 + 1]) ||
            sscanf(hex + i * 2, "%2x", &v) != 1) return false;
        out[i] = (uint8_t)v;
    }
    *len = n / 2;
    return true;
}

static bool ota_signature_ok(const char *msg, const uint8_t *sig, size_t sig_len)
{
    uint8_t hash[32];
    mbedtls_sha256((const uint8_t *)msg, strlen(msg), hash, 0);
    mbedtls_pk_context pk;
    mbedtls_pk_init(&pk);
    bool ok = mbedtls_pk_parse_public_key(&pk, (const uint8_t *)OTA_PUBLIC_KEY, sizeof(OTA_PUBLIC_KEY)) == 0 &&
              mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, hash, sizeof(hash), sig, sig_len) == 0;
    mbedtls_pk_free(&pk);
    return ok;
}

// Downloads the program into the other partition; true if the hash is the signed one
static bool ota_download(int version, uint32_t size, const uint8_t want[32])
{
    const esp_partition_t *part = esp_ota_get_next_update_partition(NULL);
    if (!part || size == 0 || size > part->size) return false;
    char url[96];
    snprintf(url, sizeof(url), OTA_BASE "gad-%d.bin", version);
    esp_http_client_config_t cfg = {};
    cfg.url = url;
    cfg.timeout_ms = 15000;
    cfg.crt_bundle_attach = esp_crt_bundle_attach;
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    uint8_t *buf = (uint8_t *)malloc(4096);
    esp_ota_handle_t h = 0;
    bool ok = false, begun = false;
    uint32_t total = 0;
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts(&sha, 0);
    if (c && buf && esp_http_client_open(c, 0) == ESP_OK && esp_http_client_fetch_headers(c) >= 0 &&
        esp_http_client_get_status_code(c) == 200 && esp_ota_begin(part, OTA_WITH_SEQUENTIAL_WRITES, &h) == ESP_OK) {
        begun = true;
        int n;
        while ((n = esp_http_client_read(c, (char *)buf, 4096)) > 0) {
            total += (uint32_t)n;
            if (total > size) break;
            mbedtls_sha256_update(&sha, buf, (size_t)n);
            if (esp_ota_write(h, buf, (size_t)n) != ESP_OK) { total = 0; break; }
            vTaskDelay(1);
        }
        uint8_t got[32];
        mbedtls_sha256_finish(&sha, got);
        ok = total == size && memcmp(got, want, 32) == 0;
    }
    mbedtls_sha256_free(&sha);
    if (begun) {
        if (ok) ok = esp_ota_end(h) == ESP_OK && esp_ota_set_boot_partition(part) == ESP_OK;
        else    esp_ota_abort(h);
    }
    if (c) esp_http_client_cleanup(c);
    free(buf);
    Serial.printf("Update %d: %u bytes, %s\n", version, (unsigned)total, ok ? "ready" : "failed");
    return ok;
}

static void ota_run(void)
{
    static char text[768];
    if (!http_get_text(OTA_BASE "manifest.json", text, sizeof(text))) { Serial.println("Updates: no answer"); return; }
    JsonDocument doc;
    if (deserializeJson(doc, text)) { Serial.println("Updates: nothing published"); return; }
    const int v = doc["v"] | 0;
    const uint32_t size = doc["size"] | 0u;
    const char *sha = doc["sha256"] | "", *sig = doc["sig"] | "";
    if (v <= GAD_FW_VERSION) { Serial.println("Updates: already on the latest version"); return; }
    uint8_t want[32], s[80];
    size_t want_len = 0, sig_len = 0;
    char msg[128];
    snprintf(msg, sizeof(msg), "gad-fw:%d:%u:%s", v, (unsigned)size, sha);
    if (!hex_bytes(sha, want, sizeof(want), &want_len) || want_len != 32 || !hex_bytes(sig, s, sizeof(s), &sig_len) ||
        !ota_signature_ok(msg, s, sig_len)) {
        Serial.println("Updates: invalid signature, rejected");
        return;
    }
    Preferences nv;
    nv.begin("gadota", false);
    const int tries = nv.getInt("v", 0) == v ? nv.getInt("n", 0) : 0;
    if (tries < OTA_MAX_TRIES && ota_download(v, size, want)) {
        nv.putInt("v", v);
        nv.putInt("n", tries + 1);
        s_ota_ready = true;
    } else if (tries >= OTA_MAX_TRIES) Serial.println("Updates: version already tried, it does not work");
    nv.end();
}

static void ota_task(void *)
{
    ota_run();
    s_ota_busy = false;
    vTaskDelete(NULL);
}

static bool ota_due(void)
{
    if (s_ota_ready || !power_plugged()) return false;
    return !s_ota_checked || millis() - s_ota_last_ms >= OTA_EVERY_MS;
}

static void ota_start(void)
{
    s_ota_checked = true;
    s_ota_last_ms = millis();
    if (s_mqtt) {
        esp_mqtt_client_stop(s_mqtt);
        esp_mqtt_client_destroy(s_mqtt);
        s_mqtt = NULL;
    }
    s_mqtt_up = false;
    s_ota_busy = true;
    if (xTaskCreatePinnedToCore(ota_task, "gadota", 10240, NULL, 1, NULL, 0) != pdPASS) { s_ota_busy = false; stop_all(); return; }
    go(NET_OTA);
}

// The version on trial finished a session with the server: it is kept
static void ota_confirm(void)
{
    static bool done = false;
    if (done) return;
    done = true;
    esp_ota_img_states_t st;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY) {
        esp_ota_mark_app_valid_cancel_rollback();
        Serial.println("Update confirmed");
        gad_ui_toast("Updated!");
    }
}

static void ota_boot(void)
{
    esp_ota_img_states_t st;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY)
        Serial.println("New version on trial");
}

// Restarts with the new version only when nobody is using it
static void ota_restart_poll(void)
{
    if (!s_ota_ready || s_state != NET_OFF || gad_app_focus_state(NULL) != GAD_FOCUS_IDLE) return;
    if (lv_display_get_inactive_time(NULL) < 60000) return;
    gad_app_save();
    Serial.println("Restarting with the new version");
    delay(100);
    ESP.restart();
}

// ---------------------------------------------------------------------------
// Is the partner close? (FR-12)
// ---------------------------------------------------------------------------
// With the screen on (or at meeting time, see gad_meet_t) and the network idle, every half second a short signal is sent to everyone
// (ESP-NOW, no internet) with your own name, character and mood, and we listen for the partner's.
// Everyone is on the same channel. Whoever copies the signal can only make a character appear.
#define NEAR_CHANNEL  1
#define NEAR_SEND_MS  500
#define NEAR_LINGER_MS 3000                    // after hearing it: time for the partner to hear us too
#define NEAR_RSSI_IN  (-72)                    // more or less the same room
#define NEAR_RSSI_OUT (-85)

typedef struct __attribute__((packed)) { char magic[4]; char id[4]; uint8_t kind, mood; uint16_t next; } near_msg_t;
static const char NEAR_MAGIC[4] = { 'T', 'B', 'C', '2' };
static bool              s_near_on = false, s_near_shown = false;
static uint32_t          s_near_sent_ms = 0;
static gad_meet_t        s_meet;
static bool              s_meet_attended = false;
static uint32_t          s_meet_until = 0;     // radio still on for a moment after the meeting
static portMUX_TYPE      s_near_mux = portMUX_INITIALIZER_UNLOCKED;
static near_msg_t        s_near_msg;           // last partner signal
static int               s_near_rssi;
static volatile bool     s_near_fresh = false;

// Quartz clock seconds (local time, no time zones): only used to measure the time that passes
static int64_t quartz_now(void)
{
    gad_datetime_t t;
    gad_platform_now(&t);
    return (int64_t)gad_days_from_civil(t.year, t.month, t.day) * 86400 + t.hour * 3600 + t.minute * 60 + t.second;
}

static void meet_clock_moved(int64_t seconds) { if (s_meet.together) s_meet.due += seconds; }

// A network session would end over the meeting
static bool meet_soon(void)
{
    if (!s_meet.together) return false;
    const int64_t left = s_meet.due - quartz_now();
    return left <= 20 && left >= -GAD_MEET_WIDE_S;
}

static bool meet_radio(void)
{
    if (s_meet_until && (int32_t)(s_meet_until - millis()) > 0) return true;
    s_meet_until = 0;
    return s_meet.together && gad_meet_open(&s_meet, quartz_now());
}

// Runs in the Wi-Fi task: checks and sets aside
static void near_received(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
    if (len != (int)sizeof(near_msg_t) || memcmp(data, NEAR_MAGIC, 4) != 0) return;
    portENTER_CRITICAL(&s_near_mux);
    if (strncmp((const char *)data + 4, s_partner, 4) == 0 && s_partner[0]) {
        memcpy(&s_near_msg, data, sizeof(s_near_msg));
        s_near_rssi = info->rx_ctrl->rssi;
        s_near_fresh = true;
    }
    portEXIT_CRITICAL(&s_near_mux);
}

static bool near_wanted(void) { return s_partner[0] && !s_scanning && (screen_is_on() || meet_radio()); }

static void near_stop(void)
{
    if (!s_near_on) return;
    s_near_on = false;
    esp_now_unregister_recv_cb();
    esp_now_deinit();
    Serial.println("Partner radio: off");
}

static void near_start(void)
{
    if (WiFi.getMode() == WIFI_OFF) WiFi.mode(WIFI_STA);
    esp_wifi_set_channel(NEAR_CHANNEL, WIFI_SECOND_CHAN_NONE);
    if (esp_now_init() != ESP_OK) { Serial.println("Partner radio: error"); return; }
    esp_now_peer_info_t all = {};
    memset(all.peer_addr, 0xFF, 6);
    all.ifidx = WIFI_IF_STA;                   // channel 0: the current one
    esp_now_add_peer(&all);
    esp_now_register_recv_cb(near_received);
    Serial.printf("Partner radio: on, channel %d\n", (int)WiFi.channel());
    s_near_on = true;
}

static void near_poll(void)
{
    if (s_state == NET_OFF) {
        if (!near_wanted()) {
            if (s_near_on) { near_stop(); if (!s_scanning) WiFi.mode(WIFI_OFF); }
            else if (!s_scanning && WiFi.getMode() != WIFI_OFF) WiFi.mode(WIFI_OFF);
        } else if (!s_near_on && millis() - s_step_ms > 500) near_start();
    }
    if (s_near_on && millis() - s_near_sent_ms >= NEAR_SEND_MS) {
        s_near_sent_ms = millis();
        near_msg_t m = {};
        memcpy(m.magic, NEAR_MAGIC, 4);
        strlcpy(m.id, s_id, sizeof(m.id));
        const int happy = gad_app_happiness_x10();
        m.kind = gad_app_state()->character;
        m.mood = happy < 400 ? 0 : happy < 750 ? 1 : 2;       // GAD_FACE_...
        m.next = (uint16_t)gad_meet_next(&s_meet, quartz_now());
        static const uint8_t ALL[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
        const esp_err_t err = esp_now_send(ALL, (const uint8_t *)&m, sizeof(m));
        static esp_err_t last_err = -1;
        if (err != last_err) { last_err = err; Serial.printf("Partner radio: send %s\n", esp_err_to_name(err)); }
    }
    if (s_near_fresh) {
        near_msg_t m;
        int rssi;
        portENTER_CRITICAL(&s_near_mux);
        m = s_near_msg;
        rssi = s_near_rssi;
        s_near_fresh = false;
        portEXIT_CRITICAL(&s_near_mux);
        static uint32_t log_ms = 0;
        if (millis() - log_ms >= 5000) { log_ms = millis(); Serial.printf("Partner: segnale %d\n", rssi); }
        if (rssi >= (s_near_shown ? NEAR_RSSI_OUT : NEAR_RSSI_IN) && m.kind < GAD_CHARACTER_COUNT && m.mood <= 2) {
            const int64_t now = quartz_now();
            if (gad_meet_open(&s_meet, now)) {
                s_meet_until = (millis() + NEAR_LINGER_MS) | 1;
                Serial.println("Meeting: found");
            }
            gad_meet_heard(&s_meet, now, strcmp(s_id, s_partner) < 0, m.next);
            if (!s_near_shown) Serial.println("Partner vicino");
            s_near_shown = true;
            gad_ui_partner(m.kind, m.mood);
            if (s_partner_kind != m.kind) { s_partner_kind = m.kind; s_nv.putUChar("pkind", m.kind); }
        }
    }
    bool lost = false;
    if (s_meet.together) {
        const int64_t now = quartz_now();
        if (s_near_on && gad_meet_open(&s_meet, now)) s_meet_attended = true;
        else if (!gad_meet_open(&s_meet, now)) {
            const int64_t due = s_meet.due;
            lost = gad_meet_tick(&s_meet, now, s_meet_attended);
            if (due != s_meet.due) Serial.printf("Meeting: missed, %d in a row\n", lost ? 2 : s_meet.missed);
            s_meet_attended = false;
        }
    }
    // Two missed meetings, or it is no longer its partner
    if (s_near_shown && (!s_partner[0] || lost)) {
        s_meet = gad_meet_t();
        Serial.println("Partner lontano");
        s_near_shown = false;
        gad_ui_partner(-1, 0);
    }
}

// ---------------------------------------------------------------------------
static void net_poll(lv_timer_t *t)
{
    (void)t;
    ota_restart_poll();
    scan_cleanup();
    near_poll();
    drain_inbox();
    web_jobs();
    uint32_t elapsed = millis() - s_step_ms;

    switch (s_state) {
    case NET_OFF:
        if (want_session()) { s_ever_tried = true; s_last_ok = false; start_wifi(s_net_count - 1); }
        break;

    case NET_WIFI:
        if (WiFi.status() == WL_CONNECTED) {
            s_status.state = GAD_WIFI_CONNECTED;
            bool ntp_due = !s_ntp_done || millis() - s_last_ntp_ms >= NTP_EVERY_MS;
            if (ntp_due) {
                s_time_before_ntp = rtc_time();           // the RTC: SNTP does not touch it by itself
                sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
                configTzTime(TZ_ITALY, "pool.ntp.org", "time.google.com");
                go(NET_NTP);
            } else {
                start_mqtt();
            }
        } else if (elapsed >= WIFI_TIMEOUT_MS) {
            s_status.state = wifi_failure();
            Serial.printf("Wi-Fi not connected, reason %d\n", s_wifi_reason);
            WiFi.disconnect(true);
            // We try from the most recent to the oldest
            if (s_wifi_idx > 0) start_wifi(s_wifi_idx - 1);
            else stop_all();                            // no network: retry at the next session
        }
        break;

    case NET_NTP:
        if (sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {
            s_ntp_done = true;
            s_last_ntp_ms = millis();
            esp_sntp_stop();                            // no uncontrolled background resyncs
            if (ntp_time_trusted()) {
                rtc_from_system_time();
                gad_app_time_confirmed();
            }
            start_mqtt();
        } else if (elapsed >= NTP_TIMEOUT_MS) {
            esp_sntp_stop();                            // it must not arrive later, unchecked
            start_mqtt();                               // without a new time we keep the clock's
        }
        break;

    case NET_MQTT:
        if (s_mqtt_up) on_online();
        else if (s_mqtt_lost || elapsed >= MQTT_TIMEOUT_MS) {
            s_status.server = s_mqtt_refused ? GAD_SERVER_REFUSED : GAD_SERVER_FAILED;
            stop_all();
        }
        break;

    case NET_ONLINE: {
        if (s_mqtt_lost) { stop_all(); break; }
        // After 2 s the retained messages (backup included) have arrived: now we can publish.
        // A new pet instead does not publish until it has seen the backup: otherwise with a slow network
        // would write its zeroed progress over the real one. If the backup does not arrive in two
        // long sessions in a row, it means there is none (truly new device).
        if (elapsed >= 10000 && !s_session_long) {
            s_session_long = true;
            if (s_nv.getBool("bkwait", false) && !s_backup_seen) {
                uint8_t miss = (uint8_t)(s_nv.getUChar("bkmiss", 0) + 1);
                s_nv.putUChar("bkmiss", miss);
                if (miss >= 2) s_nv.putBool("bkwait", false);
            }
        }
        bool may_publish = !s_nv.getBool("bkwait", false);
        if (elapsed >= 2000 && may_publish && s_published_rev != gad_app_progress_rev()) {
            publish_progress();
            s_activity_ms = millis();
        }
        if (s_out_pending && s_gest_acked) {
            s_out_pending = false;
            save_gestures();
        }
        const uint32_t quiet = millis() - s_activity_ms;
        if (quiet >= (may_publish ? ONLINE_STAY_MS : BACKUP_STAY_MS) && !s_out_pending && !s_web_busy && !s_scanning) {
            ota_confirm();                                 // this version works all the way through
            if (ota_due()) ota_start(); else stop_all();
        }
        else if (quiet >= 3 * BACKUP_STAY_MS) stop_all();   // gesture that does not go out: retry later
        break;
    }

    case NET_OTA:
        if (!s_ota_busy) stop_all();
        break;
    }
}

int net_radio(void)
{
    if (s_near_on) return 2;
    return s_state != NET_OFF || s_scanning ? 1 : 0;
}

bool net_can_sleep(void)
{
    return s_state == NET_OFF && !s_scanning && !s_near_on && !s_web_busy && !s_ota_busy && WiFi.getMode() == WIFI_OFF;
}

void net_wake(void)
{
    s_wake_ms = millis() | 1;
    if (s_state == NET_OFF && s_ever_tried && millis() - s_last_session_ms >= (s_last_ok ? SYNC_WAKE_MS : SYNC_WAKE_FAIL_MS)) s_ever_tried = false;
}

// ---------------------------------------------------------------------------
void net_init(void)
{
    setenv("TZ", TZ_ITALY, 1);
    tzset();
    system_time_from_rtc();

    s_nv.begin("gadnet", false);
    load_gestures();
    letter_load();
    gad_app_set_gesture_ack(gesture_seen);
    gad_app_set_gesture_sender(queue_gesture);       // gestures are queued even if we are offline

    s_wifi_nv.begin("gadwifi", false);
    load_nets();

#ifndef GAD_RELEASE
#ifdef GAD_MQTT_PASS
    // Device-only password (recommended): stealing it from one device does not open the others
    strlcpy(s_mqtt_pass, GAD_MQTT_PASS, sizeof(s_mqtt_pass));
#else
    // Old scheme: d1 -> "1" + shared part, d2 -> "2" + ..., d3 -> "3" + ...
    snprintf(s_mqtt_pass, sizeof(s_mqtt_pass), "%c%s", GAD_DEVICE_ID[1], GAD_MQTT_PASS_COMMON);
#endif
#endif
    Preferences idnv;
    idnv.begin("gadid", false);
#ifndef GAD_RELEASE
    if (s_mqtt_pass[0] && s_mqtt_pass[1]) {            // cable install
        if (idnv.getString("id", "") != GAD_DEVICE_ID)  idnv.putString("id", GAD_DEVICE_ID);
        if (idnv.getString("pass", "") != s_mqtt_pass)  idnv.putString("pass", s_mqtt_pass);
        if (idnv.getString("host", "") != GAD_MQTT_HOST) idnv.putString("host", GAD_MQTT_HOST);
        if (idnv.getInt("port", 0) != GAD_MQTT_PORT)    idnv.putInt("port", GAD_MQTT_PORT);
    }
#endif
    strlcpy(s_id, idnv.getString("id", "").c_str(), sizeof(s_id));
    strlcpy(s_host, idnv.getString("host", "").c_str(), sizeof(s_host));
    strlcpy(s_mqtt_pass, idnv.getString("pass", "").c_str(), sizeof(s_mqtt_pass));
    s_port = idnv.getInt("port", 8883);
    idnv.end();
    s_enabled = s_id[0] && s_host[0] && s_mqtt_pass[0];
    Serial.printf("Firmware version %d.%d, device %s\n", GAD_FW_VERSION / 100, GAD_FW_VERSION % 100,
                  s_id[0] ? s_id : "unnamed");
    ota_boot();
    // New pet (no save): before publishing progress we wait for the backup,
    // even if the device restarts in the meantime
    if (gad_app_is_fresh()) { s_nv.putBool("bkwait", true); s_nv.putUChar("bkmiss", 0); }
    if (!s_enabled) Serial.println("MQTT off: name and password not written yet (install with the cable)");

    s_inbox = xQueueCreate(16, sizeof(inbox_msg_t));
    WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) {
        int r = info.wifi_sta_disconnected.reason;
        if (r != WIFI_REASON_ASSOC_LEAVE) s_wifi_reason = r;     // ASSOC_LEAVE: we asked for it
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
    WiFi.mode(WIFI_OFF);
    // The timer always runs: it is also needed for the network search in Settings > Wi-Fi
    lv_timer_create(net_poll, POLL_MS, NULL);
}
