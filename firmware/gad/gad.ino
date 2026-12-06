// gad.ino
// The Black Cat firmware for the Waveshare ESP32-S3-Touch-AMOLED-2.06.
// The actual game (rules, saves, screens) is the app/ code, the same as the simulator:
// here there is only what the hardware needs:
//   - CO5300 screen (Arduino_GFX) connected to LVGL
//   - FT3168 touch (read directly: the SensorLib FT6X36 driver does not accept this model)
//   - PCF85063 clock (used by platform_esp32.cpp)
//   - AXP2101 battery chip (for now only turned on with measurements active)
//   - QMI8658 sensor step counter (pedometer.cpp)
//   - Wi-Fi, exact time and MQTT with the web page (net.cpp)
//
// Built with tools\build_firmware.ps1 (copies app/ into src/app and runs arduino-cli).
// Board settings (as in the Waveshare examples): ESP32S3 Dev Module, Flash 16MB,
// partizioni "16M Flash (3MB APP/9.9MB FATFS)", PSRAM OPI, USB CDC On Boot attivo.

#include <Arduino.h>
#include <Wire.h>
#include <lvgl.h>
#include <Arduino_GFX_Library.h>
#include "SensorPCF85063.hpp"
#define XPOWERS_CHIP_AXP2101           // tells XPowersLib which battery chip to use
#include "XPowersLib.h"
#include "esp_heap_caps.h"
#include "esp_sleep.h"
#include "driver/gpio.h"
#include "hal/wdt_hal.h"
#include "hal/rwdt_ll.h"
#include "hal/usb_serial_jtag_ll.h"
#include "soc/rtc.h"

#include "board_pins.h"
#include "gad_app.h"
#include "ui/gad_ui.h"
#include "ui/ui_common.h"
#include <Preferences.h>   // needed by net.cpp: it stays fixed here, changing the included libraries rebuilds everything (22 minutes)
#include "pedometer.h"
#include "net.h"

// ---------------------------------------------------------------------------
// Hardware
// ---------------------------------------------------------------------------
static Arduino_DataBus *s_bus = new Arduino_ESP32QSPI(LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
static Arduino_CO5300  *s_gfx = new Arduino_CO5300(s_bus, LCD_RESET, 0 /* rotation */, LCD_WIDTH, LCD_HEIGHT,
                                                   LCD_COL_OFFSET, 0, 0, 0);
static XPowersPMU       s_pmu;
static bool             s_pmu_ok = false;
SensorPCF85063          g_rtc;                 // also used by platform_esp32.cpp

// LVGL draw buffers: two 20-row strips in internal RAM (fast): while
// core 0 sends one to the screen, LVGL draws the other.
// The scaled-up character images (large) go to PSRAM instead: LVGL allocates them with malloc,
// and on the ESP32-S3 with PSRAM enabled large requests go there by themselves.
#define DRAW_LINES 20
#define DRAW_BUF_BYTES (LCD_WIDTH * DRAW_LINES * 2)

// ---------------------------------------------------------------------------
// LVGL <-> hardware
// ---------------------------------------------------------------------------
static uint32_t tick_cb(void) { return millis(); }

static uint32_t s_flush_us, s_flush_px;             // measurement: time and points sent to the screen

#include "swipe.h"

static void flush_task(void *)
{
    flush_job_t j;
    for (;;) {
        xQueueReceive(s_flush_q, &j, portMAX_DELAY);
        const uint32_t t = micros();
        const uint32_t w = lv_area_get_width(&j.area), h = lv_area_get_height(&j.area);
        if (j.disp) lv_draw_sw_rgb565_swap(j.px, w * h);      // bytes in the screen's order
        if (j.page >= 0) shot_copy(j.page, &j.area, (const uint16_t *)j.px, false);
        s_gfx->draw16bitBeRGBBitmap(j.area.x1, j.area.y1, (uint16_t *)j.px, w, h);
        s_flush_us += micros() - t;
        s_flush_px += w * h;
        if (j.disp) lv_display_flush_ready(j.disp);
        else        s_buf_busy[j.buf] = false;
        __atomic_sub_fetch(&s_flush_pending, 1, __ATOMIC_SEQ_CST);
    }
}

static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    if (s_capture_page >= 0) {                                // photo: no screen
        lv_draw_sw_rgb565_swap(px_map, lv_area_get_size(area));
        shot_copy(s_capture_page, area, (const uint16_t *)px_map, true);
        lv_display_flush_ready(disp);
        return;
    }
    const int page = swipe_still_page();
    flush_job_t j = { disp, *area, px_map, (int8_t)(page >= 0 && s_shot_ok[page] ? page : -1), 0 };
    flush_send(&j);
}

// The CO5300 controller wants areas that start on an even column/row and end on
// an odd one: we round every area to redraw
static void rounder_cb(lv_event_t *e)
{
    lv_area_t *a = (lv_area_t *)lv_event_get_param(e);
    a->x1 &= ~1;
    a->y1 &= ~1;
    a->x2 |= 1;
    a->y2 |= 1;
}

// FT3168 touch: reads "len" registers starting from "reg". false if the chip does not answer.
#define TOUCH_ADDR 0x38
static bool touch_read(uint8_t reg, uint8_t *buf, uint8_t len)
{
    Wire.beginTransmission(TOUCH_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((uint8_t)TOUCH_ADDR, len) != len) return false;
    for (uint8_t i = 0; i < len; i++) buf[i] = Wire.read();
    return true;
}

static void init_touch(void)
{
    // Reset pulse: without it, the chip can stay asleep
    pinMode(TP_RESET, OUTPUT);
    digitalWrite(TP_RESET, LOW);
    delay(30);
    digitalWrite(TP_RESET, HIGH);
    delay(200);
    uint8_t chip = 0, vendor = 0;
    if (touch_read(0xA3, &chip, 1) && touch_read(0xA8, &vendor, 1))
        Serial.printf("Touch ok: chip 0x%02X, produttore 0x%02X\n", chip, vendor);
    else
        Serial.println("Touch not found");
}

// ---------------------------------------------------------------------------
// Screen: turns off by itself after the time chosen in Settings, a button turns it back on.
// While off the game goes on (steps, network), but nothing is drawn and the processor slows down.
// ---------------------------------------------------------------------------
#define BRIGHTNESS 200
static bool s_screen_off = false;
static bool s_ignore_touch = false;               // the tap that turns it on presses nothing

static uint32_t s_d_wakes = 0;                   // wake-ups (battery log)
bool power_plugged(void);
static void screen_set(bool on)
{
    if (on != s_screen_off) return;
    s_screen_off = !on;
    if (on) s_d_wakes++;
    lv_display_t *disp = lv_display_get_default();
    swipe_stop();
    flush_wait();
    if (on) {
        setCpuFrequencyMhz(240);
        s_gfx->displayOn();
        lv_display_enable_invalidation(disp, true);
        lv_timer_resume(lv_display_get_refr_timer(disp));
        lv_obj_invalidate(lv_screen_active());
        lv_display_trigger_activity(disp);
        net_wake();
        lv_refr_now(disp); flush_wait();          // first the right image, then the light
        s_gfx->setBrightness(BRIGHTNESS);
    } else {
        s_gfx->setBrightness(0);
        s_gfx->displayOff();
        // Stopping the timer is not enough: LVGL restarts it as soon as something changes. While off, changes
        // do not request drawing; when it turns back on everything is redrawn.
        lv_display_enable_invalidation(disp, false);
        lv_timer_pause(lv_display_get_refr_timer(disp));
        setCpuFrequencyMhz(80);
    }
}

// ---------------------------------------------------------------------------
// Battery log
// ---------------------------------------------------------------------------
// One row every 10 minutes, for the last 24 hours, in NVS ("gadbatt"). Each block has 12 rows and
// only the one in use is rewritten: 2 KB in all. From the computer: send 'B' on the serial port to read it.
#define DIARY_MS    (10u * 60u * 1000u)
#define DIARY_ROWS  12
#define DIARY_BLOCKS 12
typedef struct __attribute__((packed)) {
    uint32_t at;                                  // seconds since 1970
    uint16_t mv;                                  // battery voltage
    uint16_t screen_s, net_s, near_s;             // seconds with screen on / network / partner search
    uint8_t  pct, wakes;                          // charge (255 unknown), screen wake-ups
    uint8_t  flags;                               // 1 cable, 2 just turned on
    uint8_t  reset;                               // boot: reason (esp_reset_reason); other rows: % of time asleep
} diary_row_t;
static diary_row_t s_diary[DIARY_ROWS];           // block in use
static uint32_t    s_diary_n = 0;                 // rows written in total
static uint32_t    s_d_screen_ms, s_d_net_ms, s_d_near_ms, s_d_sleep_ms, s_d_last_ms, s_d_row_ms;
static bool        s_d_started = false;

static void diary_key(char *key, uint32_t block) { snprintf(key, 8, "b%u", (unsigned)(block % DIARY_BLOCKS)); }

static void diary_write(bool boot)
{
    Preferences nv;
    char key[8];
    if (!nv.begin("gadbatt", false)) return;
    if (boot) {                                   // continue the previous block
        s_diary_n = nv.getUInt("n", 0);
        diary_key(key, s_diary_n / DIARY_ROWS);
        if (s_diary_n % DIARY_ROWS) nv.getBytes(key, s_diary, sizeof(s_diary));
    }
    diary_row_t r = {};
    r.at = (uint32_t)time(NULL);
    bool chg;
    const int pct = gad_platform_battery(&chg);
    r.pct = pct < 0 ? 255 : (uint8_t)pct;
    r.mv = s_pmu_ok ? (uint16_t)s_pmu.getBattVoltage() : 0;
    r.screen_s = (uint16_t)(s_d_screen_ms / 1000);
    r.net_s = (uint16_t)(s_d_net_ms / 1000);
    r.near_s = (uint16_t)(s_d_near_ms / 1000);
    r.wakes = (uint8_t)(s_d_wakes > 255 ? 255 : s_d_wakes);
    r.flags = (uint8_t)((power_plugged() ? 1 : 0) | (boot ? 2 : 0));
    r.reset = boot ? (uint8_t)esp_reset_reason() : (uint8_t)(s_d_sleep_ms * 100ull / DIARY_MS);
    if (s_diary_n % DIARY_ROWS == 0) memset(s_diary, 0, sizeof(s_diary));
    s_diary[s_diary_n % DIARY_ROWS] = r;
    diary_key(key, s_diary_n / DIARY_ROWS);
    s_diary_n++;
    if (nv.putBytes(key, s_diary, sizeof(s_diary)) == sizeof(s_diary)) nv.putUInt("n", s_diary_n);
    nv.end();
    s_d_screen_ms = s_d_net_ms = s_d_near_ms = s_d_sleep_ms = s_d_wakes = 0;
}

static void diary_print(void)
{
    Preferences nv;
    char key[8];
    diary_row_t row[DIARY_ROWS];
    if (!nv.begin("gadbatt", true)) return;
    const uint32_t n = nv.getUInt("n", 0), cur = n ? (n - 1) / DIARY_ROWS : 0;
    Serial.println("BATTLOG time;charge;mV;screen_s;net_s;partner_s;wakes;cable;boot;reason");
    for (uint32_t b = cur >= DIARY_BLOCKS - 1 ? cur - (DIARY_BLOCKS - 1) : 0; n && b <= cur; b++) {
        diary_key(key, b);
        if (nv.getBytes(key, row, sizeof(row)) != sizeof(row)) continue;
        for (int i = 0; i < DIARY_ROWS; i++) {
            const diary_row_t *r = &row[i];
            if (!r->at) continue;
            time_t at = r->at;
            struct tm tm;
            localtime_r(&at, &tm);
            Serial.printf("DIARIO %02d/%02d %02d:%02d;%u;%u;%u;%u;%u;%u;%u;%u;%u\n", tm.tm_mday, tm.tm_mon + 1, tm.tm_hour,
                          tm.tm_min, r->pct, r->mv, r->screen_s, r->net_s, r->near_s, r->wakes, r->flags & 1,
                          r->flags >> 1, r->reset);
        }
    }
    Serial.printf("BATTLOG end, now: %u mV, screen %u s, wakes %u\n", s_pmu_ok ? s_pmu.getBattVoltage() : 0,
                  (unsigned)(s_d_screen_ms / 1000), (unsigned)s_d_wakes);
    nv.end();
}

static void diary_poll(void)
{
    const uint32_t now = millis(), dt = now - s_d_last_ms;
    s_d_last_ms = now;
    if (!s_d_started) {
        s_d_started = true;
        s_d_row_ms = now;
        diary_write(true);
        return;
    }
    if (!s_screen_off) s_d_screen_ms += dt;
    const int radio = net_radio();
    if (radio == 1) s_d_net_ms += dt;
    else if (radio == 2) s_d_near_ms += dt;
    if (now - s_d_row_ms >= DIARY_MS) { s_d_row_ms = now; diary_write(false); }
    if (Serial.available() && Serial.read() == 'B') diary_print();
}

// ---------------------------------------------------------------------------
// Sleep: with the screen off, no cable and the radio off, the processor stops (memory intact).
// It wakes up by itself every SLEEP_MS for the normal round, or right away with the BOOT button.
// The sensor counts the steps by itself. With the cable it does not sleep: the USB port would disappear.
// ---------------------------------------------------------------------------
#define SLEEP_MS 200
// Watchdog: if the program (or sleep) hangs for 30 seconds, the device restarts by itself
#define GUARD_S 30
static wdt_hal_context_t s_wdt = RWDT_HAL_CONTEXT_DEFAULT();

static void guard_init(void)
{
    wdt_hal_init(&s_wdt, WDT_RWDT, 0, false);
    wdt_hal_write_protect_disable(&s_wdt);
    wdt_hal_config_stage(&s_wdt, WDT_STAGE0, rtc_clk_slow_freq_get_hz() * GUARD_S, WDT_STAGE_ACTION_RESET_RTC);
    rwdt_ll_set_pause_in_sleep_en(&RTCCNTL, false);
    wdt_hal_feed(&s_wdt);
    wdt_hal_enable(&s_wdt);
    wdt_hal_write_protect_enable(&s_wdt);
}

static void guard_feed(void)
{
    wdt_hal_write_protect_disable(&s_wdt);
    wdt_hal_feed(&s_wdt);
    wdt_hal_write_protect_enable(&s_wdt);
}

static void sleep_init(void)
{
    // These pins stay as they were even during sleep (normally they disconnect: screen and touch could restart)
    static const uint8_t keep[] = { LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3, LCD_SCLK, LCD_CS, LCD_RESET,
                                    IIC_SDA, IIC_SCL, TP_INT, TP_RESET };
    pinMode(KEY_BOOT, INPUT_PULLUP);
    gpio_sleep_sel_dis((gpio_num_t)KEY_BOOT);
    for (uint8_t p : keep) gpio_sleep_sel_dis((gpio_num_t)p);
    gpio_wakeup_enable((gpio_num_t)KEY_BOOT, GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();
    esp_sleep_pd_config(ESP_PD_DOMAIN_CPU, ESP_PD_OPTION_ON);      // processor stopped but powered
}

static bool sleep_allowed(void)
{
    static uint32_t checked = 0;
    static bool plugged = true;
    if (!s_screen_off || !net_can_sleep()) return false;
    if (millis() - checked >= 1000) { checked = millis(); plugged = !s_pmu_ok || power_plugged(); }
    return !plugged;
}

static void sleep_now(void)
{
    const uint32_t t = millis();
    esp_sleep_enable_timer_wakeup(SLEEP_MS * 1000ull);
    esp_light_sleep_start();
    s_d_sleep_ms += millis() - t;
    delay(2);                                     // a moment for the other tasks
}

bool screen_is_on(void) { return !s_screen_off; }

static void screen_poll(void)
{
    static gad_focus_state_t last_focus = GAD_FOCUS_IDLE;
    gad_focus_state_t focus = gad_app_focus_state(NULL);
    if (focus == GAD_FOCUS_ASKING && last_focus != focus) {       // focus over: shows it
        screen_set(true);
        lv_display_trigger_activity(NULL);
    }
    last_focus = focus;
    static uint32_t messages = 0;
    if (gad_ui_message_count() != messages) {                     // partner message: shows it
        messages = gad_ui_message_count();
        screen_set(true);
        lv_display_trigger_activity(NULL);
    }
    uint32_t limit = (uint32_t)gad_app_state()->screen_timeout_s * 1000u;
    if (gad_ui_day_showing() && limit && limit < 60000u) limit = 60000u;    // time to read the letter
    if (!s_screen_off && limit && lv_display_get_inactive_time(NULL) >= limit) screen_set(false);
}

// Screen off: BOOT or a short PWR press turns it on
static void keys_poll(void)
{
    static uint32_t checked = 0;
    if (!s_screen_off) { checked = 0; return; }
    bool on = digitalRead(KEY_BOOT) == LOW;
    if (s_pmu_ok && (checked == 0 || millis() - checked >= 200)) {
        const bool first = checked == 0;
        checked = millis() | 1;
        s_pmu.getIrqStatus();
        if (s_pmu.isPekeyShortPressIrq()) {
            s_pmu.clearIrqStatus();
            if (!first) on = true;                // old presses, with the screen on: discarded
        }
    }
    if (on) screen_set(true);
}

static void touch_read_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
    uint8_t b[5];                                  // number of fingers, X (2 bytes), Y (2 bytes)
    data->state = LV_INDEV_STATE_RELEASED;
    if (s_screen_off) { s_ignore_touch = true; return; }          // the screen turns on only with the buttons
    if (!touch_read(0x02, b, sizeof(b))) return;
    uint8_t n = b[0] & 0x0F;
    int x = ((b[1] & 0x0F) << 8) | b[2];
    int y = ((b[3] & 0x0F) << 8) | b[4];
    if (n == 0 || n > 2) { s_ignore_touch = false; return; }
    if (s_ignore_touch || x >= LCD_WIDTH || y >= LCD_HEIGHT) return;
    data->point.x = x;
    data->point.y = y;
    data->state = LV_INDEV_STATE_PRESSED;
}

static void init_power(void)
{
    if (!s_pmu.begin(Wire, AXP2101_SLAVE_ADDRESS, IIC_SDA, IIC_SCL)) {
        Serial.println("AXP2101 not found");
        return;
    }
    // Battery and voltage measurements: needed for the indicator and for battery life tests
    s_pmu.enableBattDetection();
    s_pmu.enableBattVoltageMeasure();
    s_pmu.enableVbusVoltageMeasure();
    s_pmu.enableSystemVoltageMeasure();
    s_pmu.disableIRQ(XPOWERS_AXP2101_ALL_IRQ);
    s_pmu.clearIrqStatus();
    s_pmu.enableIRQ(XPOWERS_AXP2101_PKEY_SHORT_IRQ);     // PWR button
    s_pmu_ok = true;
}

// Cable connected (updates download only this way)
bool power_plugged(void) { return s_pmu_ok && s_pmu.isVbusIn(); }

// Percentage from the AXP2101 "fuel gauge". The Home asks often: we read the chip
// at most every 20 seconds (the battery does not change that fast).
int gad_platform_battery(bool *charging)
{
    static uint32_t last_ms = 0;
    static int pct = -1;
    static bool chg = false;
    if (s_pmu_ok && (last_ms == 0 || millis() - last_ms >= 20000)) {
        last_ms = millis();
        if (s_pmu.isBatteryConnect()) {
            int p = s_pmu.getBatteryPercent();
            pct = (p >= 0 && p <= 100) ? p : -1;
        } else {
            pct = -1;
        }
        chg = s_pmu.isCharging();
    }
    *charging = chg;
    return pct;
}

// ---------------------------------------------------------------------------
void setup()
{
    Serial.begin(115200);
    // Bytes sent by the computer during the restart: Serial.begin() clears their notice, nobody reads them
    // anymore and the cable receives nothing else until power off. We throw them away (it happened while reading the log).
    {
        uint8_t junk[64];
        noInterrupts();
        while (usb_serial_jtag_ll_read_rxfifo(junk, sizeof junk)) {}
        interrupts();
    }
    Wire.begin(IIC_SDA, IIC_SCL);
    Wire.setClock(400000);

    init_power();
    if (!g_rtc.begin(Wire, IIC_SDA, IIC_SCL)) Serial.println("PCF85063 not found");
    init_touch();

    if (!s_gfx->begin()) Serial.println("Screen not started");
    s_gfx->fillScreen(RGB565_BLACK);
    s_gfx->setBrightness(BRIGHTNESS);

    lv_init();
    lv_tick_set_cb(tick_cb);

    lv_display_t *disp = lv_display_create(LCD_WIDTH, LCD_HEIGHT);
    uint8_t *buf1 = s_buf[0] = (uint8_t *)heap_caps_malloc(DRAW_BUF_BYTES, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    uint8_t *buf2 = s_buf[1] = (uint8_t *)heap_caps_malloc(DRAW_BUF_BYTES, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    s_flush_q = xQueueCreate(2, sizeof(flush_job_t));
    xTaskCreatePinnedToCore(flush_task, "screen", 4096, NULL, 4, NULL, 0);
    lv_display_set_buffers(disp, buf1, buf2, DRAW_BUF_BYTES, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(disp, flush_cb);
    lv_display_add_event_cb(disp, rounder_cb, LV_EVENT_INVALIDATE_AREA, NULL);

    lv_indev_t *touch = lv_indev_create();
    lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(touch, touch_read_cb);

    sleep_init();
    gad_app_init();
    pedometer_init();
    net_init();

    Serial.printf("The Black Cat started. Free RAM: %u, free PSRAM: %u\n",
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    guard_init();
}

void loop()
{
    guard_feed();
    uint32_t t0 = millis();
    s_flush_us = s_flush_px = 0;
    uint32_t wait = lv_timer_handler();
    // Smoothness measurement: the slowest loop of the last 5 seconds
    static uint32_t worst = 0, since = 0, w_us = 0, w_px = 0, turns = 0, busy = 0;
    uint32_t took = millis() - t0;
    turns++;
    busy += took;
    if (took > worst) { worst = took; w_us = s_flush_us; w_px = s_flush_px; }
    if (millis() - since >= 5000) {
        Serial.printf("Slowest loop: %u ms (screen %u ms, %u points), loops %u, work %u ms, free RAM %u\n",
                      (unsigned)worst, (unsigned)(w_us / 1000), (unsigned)w_px, (unsigned)turns, (unsigned)busy,
                      (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
        worst = turns = busy = 0;
        since = millis();
    }
    swipe_poll(s_screen_off);
    screen_poll();
    keys_poll();
    diary_poll();
    if (sleep_allowed()) sleep_now();
    else if (s_screen_off) delay(40);
    else if (s_swiping) delay(1);
    else delay(wait < 5 ? 5 : (wait > 30 ? 30 : wait));
}
