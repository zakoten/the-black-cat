// test_model.cpp
// Game rule tests, on the PC, without the simulator.
// Each test checks a PRD rule with concrete numbers.
// Run: tests\run_tests.cmd

#include "core/gad_model.h"
#include "core/gad_sun.h"
#include "core/gad_storage.h"
#include <stdio.h>
#include <string.h>

static int g_failed = 0, g_checks = 0;
#define CHECK(cond) do { g_checks++; if (!(cond)) { g_failed++; \
    printf("  FALLITO %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { g_checks++; long long _a = (long long)(a), _b = (long long)(b); \
    if (_a != _b) { g_failed++; printf("  FALLITO %s:%d  %s = %lld, atteso %lld\n", \
    __FILE__, __LINE__, #a, _a, _b); } } while (0)

static gad_clock_t at(int y, int m, int d, int h, int min) { return gad_clock_from(y, m, d, h, min); }

// State with 5 tasks every day, started on 18/11/2026 at 9:00
static gad_state_t fresh_state(void)
{
    gad_state_t s;
    gad_model_init_defaults(&s);
    for (int i = 0; i < 5; i++) {
        s.defs[i].id = (uint16_t)(i + 1);
        s.defs[i].type = GAD_TASK_DAILY;
        snprintf(s.defs[i].title, GAD_TASK_TITLE_LEN, "Task %d", i + 1);
    }
    gad_model_tick(&s, at(2026, 11, 18, 9, 0));
    return s;
}

static void test_clock(void)
{
    printf("Clock and the 4:00 day\n");
    CHECK_EQ(gad_days_from_civil(1970, 1, 1), 0);
    CHECK_EQ(gad_weekday_of_day(gad_days_from_civil(2026, 11, 18)), 3);   // Wednesday
    gad_clock_t a = at(2026, 11, 19, 3, 59);
    gad_clock_t b = at(2026, 11, 19, 4, 0);
    CHECK_EQ(a.day, gad_days_from_civil(2026, 11, 18));   // 1:30 / 3:59 counts for the day before
    CHECK_EQ(a.minute, 1439);
    CHECK_EQ(b.day, gad_days_from_civil(2026, 11, 19));
    CHECK_EQ(b.minute, 0);
}

static void test_levels(void)
{
    printf("Level curve\n");
    CHECK_EQ(gad_level_cost_x10(1), 2000);       // livello 1 -> 2: 200 exp
    CHECK_EQ(gad_level_cost_x10(2), 2200);       // 220 exp
    CHECK_EQ(gad_level_cost_x10(99), 21600);     // 2160 exp
    CHECK_EQ(gad_level_cost_x10(100), 0);
    CHECK_EQ(gad_phase_of_level(15), 0);
    CHECK_EQ(gad_phase_of_level(16), 1);
    CHECK_EQ(gad_phase_of_level(66), 2);
    CHECK_EQ(gad_phase_of_level(67), 3);
    CHECK_EQ(gad_phase_of_level(100), 4);

    gad_state_t s; gad_model_init_defaults(&s);
    s.total_exp_x10 = 0xFFFFFFF;                 // lots of exp: stops at 100
    CHECK_EQ(gad_model_level(&s).level, 100);
}

static void test_perfect_day(void)
{
    printf("Perfect day = 1 level\n");
    gad_state_t s = fresh_state();
    for (int i = 0; i < 5; i++) gad_model_toggle_task(&s, i);
    gad_model_add_steps(&s, 1000);
    CHECK_EQ(s.total_exp_x10, 2000);             // 5 x 20 + 100 = 200 exp
    CHECK_EQ(gad_model_level(&s).level, 2);
    CHECK_EQ(gad_model_level(&s).exp_in_level_x10, 0);
    CHECK_EQ(gad_model_happiness_x10(&s, 600), 1000);   // all tasks = 100%
}

static void test_happiness(void)
{
    printf("Happiness\n");
    gad_state_t s = fresh_state();               // born at 9:00 (minute 300 of the day)
    CHECK_EQ(gad_model_happiness_x10(&s, 300), 500);    // just born: 50%
    CHECK_EQ(gad_model_happiness_x10(&s, 300 + 720), 250);  // 12 hours later: -25 points
    gad_model_toggle_task(&s, 0);
    CHECK_EQ(gad_model_happiness_x10(&s, 300), 700);    // +20% per task with 5 tasks
    gad_model_toggle_task(&s, 0);                        // unchecked by mistake
    CHECK_EQ(gad_model_happiness_x10(&s, 300), 500);
    CHECK_EQ(s.total_exp_x10, 0);                        // and the exp goes back too

    gad_state_t e; gad_model_init_defaults(&e);          // no task set
    gad_model_tick(&e, at(2026, 11, 18, 9, 0));
    CHECK_EQ(e.today_count, 0);
    CHECK_EQ(gad_model_happiness_x10(&e, 300), 500);
    CHECK_EQ(gad_model_happiness_x10(&e, 1440), 420);   // -10% a day: from 9 to 4 it loses 8 points
    gad_state_t w; gad_model_init_defaults(&w);          // wrong clock, then the real time
    gad_model_tick(&w, at(2024, 1, 1, 9, 0));
    gad_model_tick(&w, at(2026, 12, 4, 18, 0));
    CHECK_EQ(gad_model_happiness_x10(&w, 840), 500);     // always 50%, streak intact
    CHECK_EQ(w.streak, 0);
    CHECK_EQ(gad_model_mood(100), 0);
    CHECK_EQ(gad_model_mood(1000), 3);
}

static void test_rollover_and_streak(void)
{
    printf("Day change and streak (FR-22b)\n");
    gad_state_t s = fresh_state();
    for (int i = 0; i < 5; i++) gad_model_toggle_task(&s, i);
    gad_model_add_steps(&s, 1234);

    CHECK(!gad_model_tick(&s, at(2026, 11, 19, 3, 59)));   // not 4:00 yet
    CHECK(gad_model_tick(&s, at(2026, 11, 19, 4, 0)));
    CHECK_EQ(s.start_happiness_x10, 500);        // 100% yesterday -> 50% this morning
    CHECK_EQ(s.streak, 1);                        // 50% is enough for the streak
    CHECK_EQ(gad_model_multiplier_x10(&s), 11);   // x1.1
    CHECK_EQ(s.done_mask, 0);
    CHECK_EQ(s.steps_today, 0);
    CHECK_EQ(s.steps_total, 1234);

    gad_model_toggle_task(&s, 0);
    CHECK_EQ(s.task_exp_x10[0], 220);             // 20 exp x 1.1 = 22

    // Skipped day: no tasks, happiness drops below 50%,
    // the streak does not go up but does not go down either.
    // 19/11 ends at 50 + 20 - 50 = 20%, 20/11 at 0%.
    gad_model_tick(&s, at(2026, 11, 21, 9, 0));   // two days later
    CHECK_EQ(s.start_happiness_x10, 0);
    CHECK_EQ(s.streak, 1);
    CHECK_EQ(s.total_exp_x10, 1000 + 1230 + 220); // task + 1,234 steps + yesterday's task: never lost
}

static void test_days_off(void)
{
    printf("Device off for days\n");
    gad_state_t s = fresh_state();                // 50% on the 18th
    gad_model_tick(&s, at(2026, 11, 22, 9, 0));   // turned back on on the 22nd
    CHECK_EQ(s.day, gad_days_from_civil(2026, 11, 22));
    CHECK_EQ(s.start_happiness_x10, 0);           // 50 -> 0 -> 0 ...
    CHECK_EQ(s.streak, 0);
    CHECK_EQ(s.total_exp_x10, 0);                 // exp never lost (FR-2)

    gad_state_t t = fresh_state();
    gad_clock_t past = at(2026, 11, 10, 9, 0);    // clock went back
    CHECK(!gad_model_tick(&t, past));
    CHECK_EQ(t.day, gad_days_from_civil(2026, 11, 18));
}

static void test_steps(void)
{
    printf("Steps\n");
    gad_state_t s = fresh_state();
    gad_model_add_steps(&s, 9);
    CHECK_EQ(s.total_exp_x10, 0);
    gad_model_add_steps(&s, 1);                   // 10 steps = 1 exp
    CHECK_EQ(s.total_exp_x10, 10);
    gad_model_add_steps(&s, 10000);
    CHECK_EQ(s.total_exp_x10, 10010);             // 10,010 steps = 1,001 exp
}

static void test_weekday_tasks(void)
{
    printf("Weekday and one-off tasks\n");
    gad_state_t s; gad_model_init_defaults(&s);
    s.defs[0].id = 1; s.defs[0].type = GAD_TASK_WEEKDAYS; s.defs[0].weekday_mask = 1u << 6; // Saturday
    s.defs[1].id = 2; s.defs[1].type = GAD_TASK_ONCE; s.defs[1].once_day = gad_days_from_civil(2026, 11, 20);
    gad_model_tick(&s, at(2026, 11, 18, 9, 0));   // Wednesday
    CHECK_EQ(s.today_count, 0);
    gad_model_tick(&s, at(2026, 11, 20, 9, 0));   // Friday: the one-off
    CHECK_EQ(s.today_count, 1);
    CHECK_EQ(s.today_ids[0], 2);
    gad_model_tick(&s, at(2026, 11, 21, 9, 0));   // Saturday
    CHECK_EQ(s.today_count, 1);
    CHECK_EQ(s.today_ids[0], 1);
}

static void test_focus_and_words(void)
{
    printf("Focus and written words\n");
    gad_state_t s = fresh_state();
    uint32_t before = s.total_exp_x10;
    CHECK_EQ(gad_model_add_focus(&s, 25, 100), 250);         // 25 min at 100% = 25 exp
    CHECK_EQ(gad_model_add_focus(&s, 40, 75), 300);          // 40 min at 75% = 30 exp
    CHECK_EQ(gad_model_add_focus(&s, 30, 0), 0);             // less than 10%: nothing
    CHECK_EQ(s.focus_min_today, 95);
    CHECK_EQ(s.focus_min_total, 25 + 30);
    CHECK_EQ(gad_model_add_focus(&s, 120, 100), 850);        // only 85 left within the 180 cap
    CHECK_EQ(gad_model_add_focus(&s, 60, 100), 0);           // cap reached
    CHECK_EQ(s.total_exp_x10, before + 250 + 300 + 850);

    before = s.total_exp_x10;
    gad_model_add_words(&s, 3);                              // 1 exp (the third word waits)
    gad_model_add_words(&s, 997);                            // 1,000 words = 500 exp in total
    CHECK_EQ(s.total_exp_x10, before + 5000);
    CHECK_EQ(s.words_today, 1000);

    gad_model_tick(&s, at(2026, 11, 19, 9, 0));              // next day: only "today" resets
    CHECK_EQ(s.words_today, 0);
    CHECK_EQ(s.words_total, 1000);
    CHECK_EQ(s.focus_min_today, 0);
    CHECK_EQ(gad_model_add_focus(&s, 25, 50) > 0, true);
}

static void test_dates_tasks(void)
{
    printf("Tasks on several specific dates\n");
    gad_state_t s; gad_model_init_defaults(&s);
    s.defs[0].id = 7; s.defs[0].type = GAD_TASK_DATES;
    s.defs[0].dates[0] = (uint16_t)gad_days_from_civil(2026, 12, 3);
    s.defs[0].dates[1] = (uint16_t)gad_days_from_civil(2026, 12, 10);
    gad_model_tick(&s, at(2026, 12, 2, 9, 0));
    CHECK_EQ(s.today_count, 0);
    gad_model_tick(&s, at(2026, 12, 3, 9, 0));    // first date
    CHECK_EQ(s.today_count, 1);
    CHECK_EQ(s.today_ids[0], 7);
    gad_model_tick(&s, at(2026, 12, 4, 9, 0));
    CHECK_EQ(s.today_count, 0);
    gad_model_tick(&s, at(2026, 12, 11, 2, 0));   // at 1-2 at night it is still the 10th (logical day)
    CHECK_EQ(s.today_count, 1);
    gad_model_tick(&s, at(2026, 12, 11, 9, 0));
    CHECK_EQ(s.today_count, 0);
}

static void test_max_tasks(void)
{
    printf("At most 5 tasks a day\n");
    gad_state_t s; gad_model_init_defaults(&s);
    for (int i = 0; i < 8; i++) { s.defs[i].id = (uint16_t)(i + 1); s.defs[i].type = GAD_TASK_DAILY; }
    gad_model_tick(&s, at(2026, 11, 18, 9, 0));
    CHECK_EQ(s.today_count, 5);
}

// ---- Saving: two checked copies (fake storage in RAM) ----------
static unsigned char g_slots[8][sizeof(gad_save_record_t)];
static bool g_slot_ok[8];
static bool g_fail_writes = false;

bool gad_platform_storage_read(int slot, void *buf, size_t len)
{
    if (!g_slot_ok[slot] || len != sizeof(gad_save_record_t)) return false;
    memcpy(buf, g_slots[slot], len);
    return true;
}
bool gad_platform_storage_exists(int slot) { return g_slot_ok[slot]; }
bool gad_platform_storage_write(int slot, const void *buf, size_t len)
{
    if (g_fail_writes) return false;
    memcpy(g_slots[slot], buf, len);
    g_slot_ok[slot] = true;
    return true;
}

static void test_storage(void)
{
    printf("A/B save with checksum\n");
    memset(g_slot_ok, 0, sizeof(g_slot_ok));
    gad_state_t s = fresh_state(), out;
    CHECK(!gad_storage_load(&out));               // nothing saved

    s.total_exp_x10 = 111; CHECK(gad_storage_save(&s));
    s.total_exp_x10 = 222; CHECK(gad_storage_save(&s));
    CHECK(gad_storage_load(&out));
    CHECK_EQ(out.total_exp_x10, 222);             // the most recent copy wins

    // I corrupt the most recent copy (e.g. battery unplugged during the write)
    int newest = -1;
    for (int i = 0; i < 2; i++) {
        gad_save_record_t r; memcpy(&r, g_slots[i], sizeof(r));
        if (r.state.total_exp_x10 == 222) newest = i;
    }
    CHECK(newest >= 0);
    g_slots[newest][20] ^= 0xFF;
    CHECK(gad_storage_load(&out));
    CHECK_EQ(out.total_exp_x10, 111);             // the previous copy is recovered

    // After the recovery, the next save must not touch the good copy
    s.total_exp_x10 = 333; CHECK(gad_storage_save(&s));
    CHECK(gad_storage_load(&out));
    CHECK_EQ(out.total_exp_x10, 333);
    g_fail_writes = true;
    s.total_exp_x10 = 444; CHECK(!gad_storage_save(&s));
    g_fail_writes = false;
    CHECK(gad_storage_load(&out));
    CHECK_EQ(out.total_exp_x10, 333);

    // Another firmware's save (different version): never erased, other slots are used
    printf("Save from another version: stays intact\n");
    memset(g_slot_ok, 0, sizeof(g_slot_ok));
    s.total_exp_x10 = 555; CHECK(gad_storage_save(&s));
    gad_save_record_t old; memcpy(&old, g_slots[0], sizeof(old));
    old.version = GAD_SAVE_VERSION + 1;
    old.crc = gad_crc32(&old, offsetof(gad_save_record_t, crc));
    memcpy(g_slots[0], &old, sizeof(old));
    CHECK(!gad_storage_load(&out));               // cannot be read: new pet...
    s.total_exp_x10 = 7; CHECK(gad_storage_save(&s));
    s.total_exp_x10 = 8; CHECK(gad_storage_save(&s));
    CHECK(memcmp(g_slots[0], &old, sizeof(old)) == 0);   // ...but the old save is still there
    CHECK(g_slot_ok[2] && g_slot_ok[3]);
    CHECK(gad_storage_load(&out));
    CHECK_EQ(out.total_exp_x10, 8);
}

static void test_caps(void)
{
    printf("Huge numbers (even from the network): no overflow\n");
    gad_state_t s = fresh_state();
    gad_model_tick(&s, at(2026, 11, 18, 9, 0));
    s.total_exp_x10 = GAD_EXP_CAP_X10 - 5;
    s.streak = 65535;
    gad_model_add_words(&s, 4294967295u);
    CHECK_EQ(s.total_exp_x10, GAD_EXP_CAP_X10);    // at the cap, does not restart from zero
    CHECK_EQ(s.words_today, GAD_WORDS_CAP_PER_ADD);
    gad_model_add_steps(&s, 4294967295u);
    gad_model_add_steps(&s, 4294967295u);
    CHECK_EQ(s.steps_today, GAD_COUNTER_CAP);
    CHECK_EQ(s.total_exp_x10, GAD_EXP_CAP_X10);
    CHECK(gad_model_toggle_task(&s, 0));
    CHECK_EQ(s.total_exp_x10, GAD_EXP_CAP_X10);
}

static void test_interactions(void)
{
    printf("Interactions of the day\n");
    // Save size: if it changes, GAD_SAVE_VERSION must be raised (gad_storage.h)
    CHECK_EQ(sizeof(gad_state_t), 748);
    gad_state_t s = fresh_state();
    CHECK_EQ(s.interactions_today, 0);
    for (int i = 0; i < 3; i++) gad_model_add_interaction(&s);
    CHECK_EQ(s.interactions_today, 3);
    gad_model_tick(&s, at(2026, 11, 19, 3, 59));          // same day (before 4:00)
    CHECK_EQ(s.interactions_today, 3);
    gad_model_tick(&s, at(2026, 11, 19, 4, 0));           // new day: starts again from zero
    CHECK_EQ(s.interactions_today, 0);
    s.interactions_today = 9999;
    gad_model_add_interaction(&s);
    CHECK_EQ(s.interactions_today, 9999);                  // does not go beyond
}

// Sunrise and sunset (Rome): values from astronomical tables, 4 minute tolerance
static void test_sun(void)
{
    printf("Sunrise and sunset\n");
    int rise = 0, set = 0;
    CHECK_EQ(gad_italy_utc_offset_min(2026, 1, 15, 12), 60);
    CHECK_EQ(gad_italy_utc_offset_min(2026, 3, 29, 1), 60);   // last Sunday of March, before 2
    CHECK_EQ(gad_italy_utc_offset_min(2026, 3, 29, 3), 120);
    CHECK_EQ(gad_italy_utc_offset_min(2026, 7, 1, 12), 120);
    CHECK_EQ(gad_italy_utc_offset_min(2026, 10, 25, 2), 120);  // last Sunday of October, before 3
    CHECK_EQ(gad_italy_utc_offset_min(2026, 10, 25, 4), 60);
    CHECK(gad_sun_times(2026, 6, 21, 41.9f, 12.5f, 120, &rise, &set));
    CHECK(rise >= 5 * 60 + 32 && rise <= 5 * 60 + 40);          // 5:36
    CHECK(set >= 20 * 60 + 45 && set <= 20 * 60 + 53);          // 20:49
    CHECK(gad_sun_times(2026, 12, 21, 41.9f, 12.5f, 60, &rise, &set));
    CHECK(rise >= 7 * 60 + 29 && rise <= 7 * 60 + 37);          // 7:33
    CHECK(set >= 16 * 60 + 38 && set <= 16 * 60 + 46);          // 16:42
    // Weather: 0 clear, 1 cloudy, 2 rain
    CHECK_EQ(gad_weather_from_wmo(0, 0), 0);
    CHECK_EQ(gad_weather_from_wmo(1, 20), 0);
    CHECK_EQ(gad_weather_from_wmo(2, 40), 0);
    CHECK_EQ(gad_weather_from_wmo(2, 80), 1);
    CHECK_EQ(gad_weather_from_wmo(3, 100), 1);
    CHECK_EQ(gad_weather_from_wmo(45, 100), 1);
    CHECK_EQ(gad_weather_from_wmo(61, 100), 2);
    CHECK_EQ(gad_weather_from_wmo(81, 90), 2);
    CHECK_EQ(gad_weather_from_wmo(95, 100), 2);
    CHECK_EQ(gad_weather_from_wmo(73, 100), 3);
    CHECK_EQ(gad_weather_from_wmo(85, 100), 3);
}

static void test_clock_filter(void)
{
    printf("Wrong clock readings\n");
    const int64_t T = (int64_t)gad_days_from_civil(2026, 12, 3) * 86400 + 12 * 3600;
    const int64_t Y2035 = (int64_t)gad_days_from_civil(2035, 1, 1) * 86400;
    const int64_t Y2055 = (int64_t)gad_days_from_civil(2055, 1, 1) * 86400;
    gad_clock_filter_t f = {};
    CHECK_EQ(gad_clock_filter(&f, false, 0, 0), GAD_CLOCK_UNSET);      // never read
    CHECK_EQ(gad_clock_filter(&f, true, Y2055, 0), GAD_CLOCK_UNSET);
    CHECK_EQ(gad_clock_filter(&f, true, T, 1000), T);
    CHECK_EQ(gad_clock_filter(&f, true, T + 1, 2000), T + 1);
    CHECK_EQ(gad_clock_filter(&f, true, Y2055, 3000), T + 2);          // impossible year
    CHECK_EQ(gad_clock_filter(&f, false, 0, 4000), T + 3);             // does not answer: counts by itself
    CHECK_EQ(gad_clock_filter(&f, true, Y2035, 5000), T + 4);          // one jump, only once
    CHECK_EQ(gad_clock_filter(&f, true, T + 5, 6000), T + 5);
    for (int i = 0; i < 20; i++)                                       // always different jumps: never believed
        CHECK_EQ(gad_clock_filter(&f, true, Y2035 + i * 1000, 7000 + i * 1000), T + 6 + i);
    CHECK_EQ(gad_clock_filter(&f, true, T + 26, 27000), T + 26);
    int64_t v = 0;
    for (int i = 0; i < 10; i++) v = gad_clock_filter(&f, true, Y2035 + i, 28000 + i * 1000);
    CHECK_EQ(v, Y2035 + 9);                                            // real and stable jump: accepted
    gad_clock_filter_t u = {};                                         // backup battery flat: 2000
    CHECK_EQ(gad_clock_filter(&u, true, GAD_CLOCK_UNSET + 60, 0), GAD_CLOCK_UNSET + 60);
    gad_clock_filter_t w = {};                                         // 49 days: the milliseconds restart from zero
    gad_clock_filter(&w, true, T, 4294967000u);
    CHECK_EQ(gad_clock_filter(&w, true, T + 1, 704u), T + 1);
}

static void test_clock_back(void)
{
    printf("Saved day in the future\n");
    gad_state_t s = fresh_state();
    gad_model_toggle_task(&s, 0);
    s.streak = 4;
    const uint32_t exp = s.total_exp_x10;
    gad_model_tick(&s, at(2035, 1, 1, 9, 0));                  // wrong clock
    CHECK(!gad_model_tick(&s, at(2026, 11, 19, 9, 0)));        // it does not go back by itself
    CHECK(gad_model_clock_back(&s, at(2026, 11, 19, 9, 0)));
    CHECK_EQ(s.day, gad_days_from_civil(2026, 11, 19));
    CHECK_EQ(s.total_exp_x10, exp);
    CHECK(s.streak >= 4);
    CHECK_EQ(s.today_count, 5);
    CHECK_EQ(gad_model_happiness_x10(&s, at(2026, 11, 19, 9, 0).minute), 500);
    CHECK(gad_model_tick(&s, at(2026, 11, 20, 4, 0)));         // and the next day it ticks again
    CHECK_EQ(s.day, gad_days_from_civil(2026, 11, 20));
    CHECK(!gad_model_clock_back(&s, at(2026, 11, 20, 3, 59))); // a single day: it fixes itself
    CHECK(!gad_model_clock_back(&s, at(2000, 1, 1, 9, 0)));    // time not set: nothing is touched
    CHECK_EQ(s.day, gad_days_from_civil(2026, 11, 20));
}

static void test_steps_filter(void)
{
    printf("Wrong step counter readings\n");
    gad_steps_filter_t f = {};
    CHECK_EQ(gad_steps_filter(&f, 0), 0);
    CHECK_EQ(gad_steps_filter(&f, 40), 40);
    CHECK_EQ(gad_steps_filter(&f, 600), 560);
    CHECK_EQ(gad_steps_filter(&f, 0), 0);          // does not answer, even several times
    CHECK_EQ(gad_steps_filter(&f, 0), 0);
    CHECK_EQ(gad_steps_filter(&f, 0), 0);
    CHECK_EQ(gad_steps_filter(&f, 604), 4);        // no step counted twice
    CHECK_EQ(gad_steps_filter(&f, 16000000), 0);   // absurd value, once
    CHECK_EQ(gad_steps_filter(&f, 608), 4);
    CHECK_EQ(gad_steps_filter(&f, 16000000), 0);   // absurd value, twice
    CHECK_EQ(gad_steps_filter(&f, 16000000), 0);
    CHECK_EQ(gad_steps_filter(&f, 612), 0);
    CHECK_EQ(gad_steps_filter(&f, 612), 0);
    CHECK_EQ(gad_steps_filter(&f, 620), 8);
    CHECK_EQ(gad_steps_filter(&f, 4), 0);          // sensor restarted
    CHECK_EQ(gad_steps_filter(&f, 4), 0);
    CHECK_EQ(gad_steps_filter(&f, 12), 8);
}

static void test_day(void)
{
    printf("December 17\n");
    CHECK_EQ(gad_day_today(20261216, 2026, 0, 0), GAD_DAY_NONE);
    CHECK_EQ(gad_day_today(20261217, 2026, 0, 0), GAD_DAY_LETTER);
    CHECK_EQ(gad_day_today(20261217, 2026, 20261217, 0), GAD_DAY_NONE);     // already opened
    CHECK_EQ(gad_day_today(20261217, 0, 0, 0), GAD_DAY_PARTY);
    CHECK_EQ(gad_day_today(20261217, 0, 0, 20261217), GAD_DAY_NONE);        // party already closed
    CHECK_EQ(gad_day_today(20261217, 2026, 0, 20261217), GAD_DAY_LETTER);   // letter arrived after the party
    CHECK_EQ(gad_day_today(20261217, 2025, 0, 0), GAD_DAY_PARTY);           // letter from another year
    CHECK_EQ(gad_day_today(20261217, 2027, 0, 0), GAD_DAY_PARTY);
    CHECK_EQ(gad_day_today(20261218, 2026, 0, 0), GAD_DAY_LETTER);          // not read on the 17th: it waits
    CHECK_EQ(gad_day_today(20261231, 2026, 0, 0), GAD_DAY_LETTER);
    CHECK_EQ(gad_day_today(20270101, 2026, 0, 0), GAD_DAY_NONE);
    CHECK_EQ(gad_day_today(20261218, 0, 0, 0), GAD_DAY_NONE);               // the party only on the 17th
    CHECK_EQ(gad_day_today(20271217, 2027, 20261217, 20261217), GAD_DAY_LETTER);   // the year after
    CHECK_EQ(gad_day_today(20271217, 0, 20261217, 20261217), GAD_DAY_PARTY);
    CHECK_EQ(gad_day_today(20001217, 2000, 0, 0), GAD_DAY_NONE);            // clock never set
    CHECK(!gad_day_can_reread(20261217, 2026, 0));
    CHECK(gad_day_can_reread(20261217, 2026, 20261217));
    CHECK(!gad_day_can_reread(20261218, 2026, 20261217));
    CHECK(gad_day_can_reread(20261219, 2026, 20261219));                    // opened late
    CHECK(!gad_day_can_reread(20261220, 2026, 20261219));
    CHECK(!gad_day_can_reread(20271217, 2026, 20261217));
    CHECK(!gad_day_can_reread(20261217, 2025, 20261217));
}

static void test_meet(void)
{
    printf("Meetings with the partner\n");
    const int64_t T = 1000000;
    gad_meet_t a = {}, b = {};
    CHECK(!gad_meet_open(&a, T));
    CHECK(!gad_meet_tick(&a, T, true));
    gad_meet_heard(&a, T, true, 0);                            // d1 decides, d2 copies
    CHECK_EQ(gad_meet_next(&a, T), 600);
    gad_meet_heard(&b, T + 5, false, gad_meet_next(&a, T + 5));
    CHECK_EQ(a.due, b.due);
    CHECK(!gad_meet_open(&a, T + 597));
    CHECK(gad_meet_open(&a, T + 598));
    CHECK(gad_meet_open(&a, T + 602));
    CHECK(!gad_meet_open(&a, T + 603));
    gad_meet_heard(&b, T + 600, false, 0);                     // old signal: 10 minutes from now
    CHECK_EQ(b.due, T + 1200);
    gad_meet_heard(&b, T + 600, false, 5);
    CHECK_EQ(b.due, T + 1200);
    CHECK(!gad_meet_tick(&a, T + 602, true));                  // still in time
    CHECK_EQ(a.missed, 0);
    CHECK(!gad_meet_tick(&a, T + 603, true));                  // first missed
    CHECK_EQ(a.missed, 1);
    CHECK_EQ(a.due, T + 1200);
    CHECK(!gad_meet_tick(&a, T + 1203, false));                // radio busy: does not count
    CHECK_EQ(a.missed, 1);
    CHECK_EQ(a.due, T + 1800);
    CHECK(gad_meet_tick(&a, T + 1803, true));                  // second missed
    CHECK(!a.together);
    gad_meet_heard(&a, T + 1900, true, 0);                     // they find each other again
    CHECK(!gad_meet_tick(&a, T + 1900 + 603, true));
    gad_meet_heard(&a, T + 2600, true, 0);                     // found: starts again from zero
    CHECK_EQ(a.missed, 0);
    CHECK(!gad_meet_tick(&a, T - 100000, true));               // clock went back
    CHECK_EQ(a.due, T - 100000 + 600);
    CHECK(!gad_meet_tick(&a, T + 900000, false));              // and far ahead
    CHECK(a.due + 2 >= T + 900000 && a.due <= T + 900000 + 600);
}

int main(void)
{
    test_meet();
    test_day();
    test_clock_filter();
    test_clock_back();
    test_steps_filter();
    test_clock();
    test_levels();
    test_perfect_day();
    test_happiness();
    test_rollover_and_streak();
    test_days_off();
    test_steps();
    test_weekday_tasks();
    test_dates_tasks();
    test_focus_and_words();
    test_max_tasks();
    test_storage();
    test_caps();
    test_interactions();
    test_sun();
    printf("\n%d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
