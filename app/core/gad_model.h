// gad_model.h
// The game rules: level, exp, happiness, tasks, steps, streak.
// No LVGL and no hardware: just numbers. This way it can be tested on the PC
// (tests/test_model.cpp) and all the rules are in one place.
//
// Units: exp and happiness are saved in TENTHS (x10) to avoid floats.
//   total_exp_x10 = 2345  ->  234,5 exp
//   happiness 735          ->  73.5 %
#pragma once

#include <stdint.h>
#include <stdbool.h>

// ---- Game values (PRD, "first proposal", to be tuned in tests) ----------
#define GAD_MAX_LEVEL            100
#define GAD_MAX_TASKS_PER_DAY    5
#define GAD_MAX_TASK_DEFS        12      // tasks defined in total (today + other days)
#define GAD_TASK_TITLE_LEN       32
#define GAD_TASK_MAX_DATES       8       // dates of a "dates" task
#define GAD_DAY_START_MINUTE     (4 * 60) // the day changes at 4:00
#define GAD_MINUTES_PER_DAY      1440

#define GAD_TASK_EXP_X10         200     // 20 exp per task
#define GAD_STEPS_PER_EXP        10      // 1 exp every 10 steps
#define GAD_WORDS_PER_EXP        2       // 1 exp every 2 written words (1,000 words = 500 exp)
#define GAD_FOCUS_EXP_X10_PER_MIN 10     // 1 exp per minute of focus at 100%
#define GAD_FOCUS_MAX_MIN_PER_DAY 180    // beyond 180 minutes a day focus gives no more exp
#define GAD_DECAY_WITH_TASKS_X10 500     // -50% a day, gradual
#define GAD_DECAY_NO_TASKS_X10   100     // -10% if there are no tasks today
#define GAD_STREAK_THRESHOLD_X10 500     // day that starts with happiness >= 50%
#define GAD_START_HAPPINESS_X10  500     // happiness on the very first day
// Safety caps: no value (from here or from the network) can exceed them, so the sums never
// "wrap" (a huge uint32 number that restarts from zero would lose progress).
// Level 100 is reached with ~116,800 exp: the caps are much higher.
#define GAD_EXP_CAP_X10          20000000u  // 2 million exp
#define GAD_STREAK_CAP           3000       // ~8 years in a row; this way a task's exp fits in 16 bits
#define GAD_WORDS_CAP_PER_ADD    100000u    // words in a single addition
#define GAD_COUNTER_CAP          1000000000u // total steps and words

typedef enum {
    GAD_TASK_DAILY    = 0,  // every day
    GAD_TASK_WEEKDAYS = 1,  // only some days of the week
    GAD_TASK_ONCE     = 2,  // one-off, on a specific date
    GAD_TASK_DATES    = 3,  // on a few specific dates (e.g. December 3, 10 and 24)
} gad_task_type_t;

#define GAD_CHARACTER_COUNT 5     // characters to choose from (see ui/gad_character.cpp)

typedef struct {
    uint16_t id;              // 0 = free slot
    uint8_t  type;            // gad_task_type_t
    uint8_t  weekday_mask;    // GAD_TASK_WEEKDAYS: bit 0 = domenica ... bit 6 = sabato
    int32_t  once_day;        // GAD_TASK_ONCE: logical day (see gad_clock_t)
    char     title[GAD_TASK_TITLE_LEN];
    uint16_t dates[GAD_TASK_MAX_DATES]; // GAD_TASK_DATES: logical days (0 = empty slot).
                                        // uint16 is enough until the year 2149
} gad_task_def_t;

// Everything that must be saved in flash. If the structure changes, raise
// GAD_SAVE_VERSION in gad_storage.h.
typedef struct {
    // Progress (never goes back, except for a task unchecked by mistake)
    uint32_t total_exp_x10;
    uint32_t steps_total;
    uint16_t streak;               // moltiplicatore = 1 + 0,1 x streak

    // Current day
    int32_t  day;                  // logical day; 0 = never started
    int16_t  start_happiness_x10;  // happiness at the start of the day
    uint8_t  today_count;          // today's tasks (0-5)
    uint8_t  done_mask;            // bit i = today's task i completed
    uint16_t today_ids[GAD_MAX_TASKS_PER_DAY];
    uint16_t task_exp_x10[GAD_MAX_TASKS_PER_DAY]; // exp given by each task, so it can be removed
    uint32_t steps_today;
    uint32_t step_units_converted; // groups of 10 steps already turned into exp

    // Defined tasks (they will come from the web page)
    gad_task_def_t defs[GAD_MAX_TASK_DEFS];

    // Settings
    uint8_t  reserved3;            // was the dark/light theme: removed, the Home follows the time
    uint8_t  screen_timeout_s;
    uint8_t  character;            // 0 Gad, 1 Noah, 2 Violet, 3 Lyre, 4 Sylvia (GAD_CHARACTER_COUNT)
    uint8_t  accessory;            // 0 = none
    uint8_t  paired;               // 1 = paired device

    // Taken from the 3 bytes that used to be "reserved": the save size
    // does not change and old saves read 0
    uint8_t  reserved;
    uint16_t interactions_today;   // taps on the character today (reset at 4:00)

    // Focus: today's minutes already counted (cap GAD_FOCUS_MAX_MIN_PER_DAY) and all-time "focused"
    // minutes (duration x declared percentage), for the stats
    uint16_t focus_min_today;
    uint8_t  reserved1;            // free (was the Words option)
    uint8_t  reserved2;
    uint32_t focus_min_total;
    // Written words: like steps
    uint32_t words_today;
    uint32_t words_total;
    uint32_t word_units_converted; // groups of GAD_WORDS_PER_EXP words already turned into exp
} gad_state_t;

// "Logical day": days since 1/1/1970, but changing at 4:00 instead of
// at midnight. This way a task done at 1:30 counts for the day before.
typedef struct {
    int32_t day;      // logical day
    int32_t minute;   // minutes since 4:00 (0-1439)
} gad_clock_t;

typedef struct {
    int      level;           // 1-100
    uint32_t exp_in_level_x10;
    uint32_t cost_x10;        // exp to reach the next level (0 at level 100)
    int      phase;           // 0-4: the 5 looks of the character
} gad_level_t;

// Time
int32_t     gad_days_from_civil(int year, int month, int day);
gad_clock_t gad_clock_from(int year, int month, int day, int hour, int minute);
int         gad_weekday_of_day(int32_t logical_day);   // 0 = Sunday

// Clock reading check: a wrong reading must not change the day.
// "t" and the result are seconds since 1/1/1970 (local time), "ms" the milliseconds since power on.
typedef struct {
    bool     has;             // there has already been a good reading
    uint8_t  odd_n;           // odd readings in a row, equal to each other
    int64_t  good, odd;
    uint32_t good_ms, odd_ms;
} gad_clock_filter_t;
#define GAD_CLOCK_UNSET 946684800   // 1/1/2000: the clock has never been set
int64_t gad_clock_filter(gad_clock_filter_t *f, bool ok, int64_t t, uint32_t ms);

// Step counter reading check: returns the new steps. A single odd reading is ignored.
typedef struct {
    uint32_t last;
    bool     odd;
} gad_steps_filter_t;
uint32_t gad_steps_filter(gad_steps_filter_t *f, uint32_t counter);

// Meeting with the partner: once they find each other they meet every 10 minutes (they search for
// 5 seconds even with the screen off). If they miss two in a row they part.
// "now" is quartz clock seconds: only how much time passes matters, not what time it is.
#define GAD_MEET_EVERY_S  600
#define GAD_MEET_WIDE_S   2          // they search from 2 seconds before to 2 after
typedef struct {
    bool    together;
    uint8_t missed;                  // meetings missed in a row
    int64_t due;                     // next meeting
} gad_meet_t;
// Partner signal. The next meeting is decided by only one of the two (leader), the other copies it
// from "next", the seconds left according to the partner (0 = does not know yet).
void gad_meet_heard(gad_meet_t *m, int64_t now, bool leader, uint32_t next);
uint32_t gad_meet_next(const gad_meet_t *m, int64_t now);     // to put in your own signal
bool gad_meet_open(const gad_meet_t *m, int64_t now);         // it is time to search
// Meeting over. attended: the radio was on (otherwise it does not count as missed).
// Returns true if they just parted.
bool gad_meet_tick(gad_meet_t *m, int64_t now, bool attended);

// December 17. Dates are YYYYMMDD numbers (20261217), 0 = never.
#define GAD_TOGETHER_YEAR 2020
typedef enum { GAD_DAY_NONE, GAD_DAY_LETTER, GAD_DAY_PARTY } gad_day_t;
// What to show today: the letter still sealed (from Dec 17 to 31, until it is opened), the party
// without a letter (only on the 17th) or nothing. letter_year: year of the saved letter, 0 = none.
gad_day_t gad_day_today(uint32_t today, int letter_year, uint32_t opened, uint32_t party_seen);
// An opened letter can be read again: on the 17th, or on the day it was opened if later
bool gad_day_can_reread(uint32_t today, int letter_year, uint32_t opened);

// State
void gad_model_init_defaults(gad_state_t *s);
void gad_model_add_sample_tasks(gad_state_t *s);

// To call often (e.g. every second). Handles the day change,
// even if several days have passed. Returns true if the day changed.
bool gad_model_tick(gad_state_t *s, gad_clock_t now);
// Only with a time confirmed by the internet: if the saved day is in the future (wrong clock in
// the past) go back to today. Exp, streak and tasks done stay. Returns true if it corrected.
bool gad_model_clock_back(gad_state_t *s, gad_clock_t now);

// Recomputes today's tasks from the definitions, keeping those already checked.
void gad_model_rebuild_today(gad_state_t *s);

// Actions
bool gad_model_toggle_task(gad_state_t *s, int index);   // returns: is it completed now?
void gad_model_add_steps(gad_state_t *s, uint32_t steps);
void gad_model_add_interaction(gad_state_t *s);   // a tap on the character (FR-6)
void gad_model_add_words(gad_state_t *s, uint32_t words);
// End of a focus session. percent = how focused you really were, chosen
// at the end: 0 (less than 10%), 25, 50, 75 or 100. Returns the exp earned (x10).
uint32_t gad_model_add_focus(gad_state_t *s, int minutes, int percent);

// Reads
int  gad_model_happiness_x10(const gad_state_t *s, int minute);
int  gad_model_mood(int happiness_x10);                  // 0 sad, 1 calm, 2 glad, 3 overjoyed
int  gad_model_tasks_done(const gad_state_t *s);
bool gad_model_task_done(const gad_state_t *s, int index);
const gad_task_def_t *gad_model_today_task(const gad_state_t *s, int index);
int  gad_model_multiplier_x10(const gad_state_t *s);     // 10 = x1.0
uint32_t    gad_level_cost_x10(int level);
gad_level_t gad_model_level(const gad_state_t *s);
int         gad_phase_of_level(int level);
