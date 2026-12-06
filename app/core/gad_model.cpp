// gad_model.cpp
// Implementation of the rules. Each rule has the PRD reference next to it.

#include "gad_model.h"
#include <string.h>

// ---------------------------------------------------------------------------
// Time
// ---------------------------------------------------------------------------

// Days since 1/1/1970 for a calendar date (H. Hinnant's algorithm).
int32_t gad_days_from_civil(int y, int m, int d)
{
    y -= (m <= 2);
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153u * (unsigned)(m + (m > 2 ? -3 : 9)) + 2u) / 5u + (unsigned)d - 1u;
    const unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
    return era * 146097 + (int32_t)doe - 719468;
}

gad_clock_t gad_clock_from(int year, int month, int day, int hour, int minute)
{
    // We move the clock back by 4 hours: 3:59 on the 19th becomes
    // 23:59 on the 18th, so it still belongs to day 18.
    int32_t total = gad_days_from_civil(year, month, day) * GAD_MINUTES_PER_DAY
                  + hour * 60 + minute - GAD_DAY_START_MINUTE;
    gad_clock_t c;
    c.day = total / GAD_MINUTES_PER_DAY;
    c.minute = total % GAD_MINUTES_PER_DAY;
    if (c.minute < 0) { c.minute += GAD_MINUTES_PER_DAY; c.day -= 1; }
    return c;
}

int gad_weekday_of_day(int32_t logical_day)
{
    // 1/1/1970 was a Thursday (4)
    int w = (int)((logical_day + 4) % 7);
    return w < 0 ? w + 7 : w;
}

int64_t gad_clock_filter(gad_clock_filter_t *f, bool ok, int64_t t, uint32_t ms)
{
    const int64_t too_late = (int64_t)gad_days_from_civil(2041, 1, 1) * 86400;
    if (t < GAD_CLOCK_UNSET || t >= too_late) ok = false;
    if (!f->has) {
        if (!ok) return GAD_CLOCK_UNSET;
    } else {
        // Where we should be, counting on our own since the last good reading
        const uint32_t s = (ms - f->good_ms) / 1000u;
        f->good += s;
        f->good_ms += s * 1000u;
        if (!ok) { f->odd_n = 0; return f->good; }
        if (t > f->good + 120 || t < f->good - 120) {
            // Jump: we believe it only if it stays the same for at least 3 readings and 5 seconds
            const int64_t expected = f->odd + (ms - f->odd_ms) / 1000u;
            if (f->odd_n == 0 || t > expected + 2 || t < expected - 2) {
                f->odd = t;
                f->odd_ms = ms;
                f->odd_n = 1;
                return f->good;
            }
            if (f->odd_n < 3) f->odd_n++;
            if (f->odd_n < 3 || ms - f->odd_ms < 5000u) return f->good;
        }
    }
    f->has = true;
    f->odd_n = 0;
    f->good = t;
    f->good_ms = ms;
    return t;
}

uint32_t gad_steps_filter(gad_steps_filter_t *f, uint32_t counter)
{
    if (counter >= f->last && counter - f->last < 1000u) {
        const uint32_t steps = counter - f->last;
        f->last = counter;
        f->odd = false;
        return steps;
    }
    if (counter == 0) return 0;                        // reading failed
    if (!f->odd) { f->odd = true; return 0; }          // jump or counter going backwards: wait for the next one
    f->odd = false;
    f->last = counter;                                 // it really restarted: count from here, without inventing steps
    return 0;
}

// ---------------------------------------------------------------------------
// Initial state
// ---------------------------------------------------------------------------
void gad_model_init_defaults(gad_state_t *s)
{
    memset(s, 0, sizeof(*s));
    s->start_happiness_x10 = GAD_START_HAPPINESS_X10;
    s->screen_timeout_s = 10;
    s->paired = 1;
}

static void add_def(gad_state_t *s, uint16_t id, uint8_t type, uint8_t mask, const char *title)
{
    for (int i = 0; i < GAD_MAX_TASK_DEFS; i++) {
        if (s->defs[i].id == 0) {
            s->defs[i].id = id;
            s->defs[i].type = type;
            s->defs[i].weekday_mask = mask;
            size_t n = strlen(title);
            if (n > GAD_TASK_TITLE_LEN - 1) n = GAD_TASK_TITLE_LEN - 1;
            memcpy(s->defs[i].title, title, n);
            s->defs[i].title[n] = '\0';
            return;
        }
    }
}

// Sample tasks until the web page exists (PRD Phase 7: "sample starting tasks")
void gad_model_add_sample_tasks(gad_state_t *s)
{
    const uint8_t MON_FRI = 0x3E;   // bit 1-5
    add_def(s, 1, GAD_TASK_DAILY, 0, "Drink water");
    add_def(s, 2, GAD_TASK_DAILY, 0, "Go for a walk");
    add_def(s, 3, GAD_TASK_DAILY, 0, "Read 10 pages");
    add_def(s, 4, GAD_TASK_WEEKDAYS, MON_FRI, "Stretch");
    add_def(s, 5, GAD_TASK_DAILY, 0, "Tidy up");
}

// ---------------------------------------------------------------------------
// Today's tasks
// ---------------------------------------------------------------------------
static bool def_is_today(const gad_task_def_t *d, int32_t day)
{
    if (d->id == 0) return false;
    switch (d->type) {
    case GAD_TASK_DAILY:    return true;
    case GAD_TASK_WEEKDAYS: return (d->weekday_mask >> gad_weekday_of_day(day)) & 1;
    case GAD_TASK_ONCE:     return d->once_day == day;
    case GAD_TASK_DATES:
        for (int i = 0; i < GAD_TASK_MAX_DATES; i++)
            if (d->dates[i] != 0 && d->dates[i] == day) return true;
        return false;
    default:                return false;
    }
}

// ---------------------------------------------------------------------------
// Meeting with the partner
// ---------------------------------------------------------------------------
void gad_meet_heard(gad_meet_t *m, int64_t now, bool leader, uint32_t next)
{
    const int64_t base = gad_meet_open(m, now) ? m->due : now;   // at the meeting: the time stays fixed
    m->together = true;
    m->missed = 0;
    // A few seconds: the partner is still talking about the current meeting, not the next one
    const bool copy = !leader && next > 30 && next <= GAD_MEET_EVERY_S;
    m->due = copy ? now + (int64_t)next : base + GAD_MEET_EVERY_S;
}

uint32_t gad_meet_next(const gad_meet_t *m, int64_t now)
{
    if (!m->together || m->due <= now || m->due - now > GAD_MEET_EVERY_S) return 0;
    return (uint32_t)(m->due - now);
}

bool gad_meet_open(const gad_meet_t *m, int64_t now)
{
    return m->together && now >= m->due - GAD_MEET_WIDE_S && now <= m->due + GAD_MEET_WIDE_S;
}

bool gad_meet_tick(gad_meet_t *m, int64_t now, bool attended)
{
    if (!m->together) return false;
    if (m->due - now > 2 * GAD_MEET_EVERY_S) { m->due = now + GAD_MEET_EVERY_S; return false; }   // clock went back
    if (now <= m->due + GAD_MEET_WIDE_S) return false;
    if (attended && ++m->missed >= 2) { m->together = false; m->missed = 0; m->due = 0; return true; }
    while (m->due + GAD_MEET_WIDE_S < now) m->due += GAD_MEET_EVERY_S;
    return false;
}

// ---------------------------------------------------------------------------
// December 17
// ---------------------------------------------------------------------------
gad_day_t gad_day_today(uint32_t today, int letter_year, uint32_t opened, uint32_t party_seen)
{
    const uint32_t year = today / 10000u, md = today % 10000u;
    if (year < 2026u || md < 1217u) return GAD_DAY_NONE;
    if (letter_year == (int)year) return opened / 10000u == year ? GAD_DAY_NONE : GAD_DAY_LETTER;
    return md == 1217u && party_seen / 10000u != year ? GAD_DAY_PARTY : GAD_DAY_NONE;
}

bool gad_day_can_reread(uint32_t today, int letter_year, uint32_t opened)
{
    const uint32_t year = today / 10000u, md = today % 10000u;
    if (md < 1217u || letter_year != (int)year || opened / 10000u != year) return false;
    return md == 1217u || today == opened;
}

void gad_model_rebuild_today(gad_state_t *s)
{
    // Remember the tasks already checked, so they are not lost if the list changes
    uint16_t old_ids[GAD_MAX_TASKS_PER_DAY];
    uint16_t old_exp[GAD_MAX_TASKS_PER_DAY];
    uint8_t  old_mask = s->done_mask;
    int      old_count = s->today_count;
    memcpy(old_ids, s->today_ids, sizeof(old_ids));
    memcpy(old_exp, s->task_exp_x10, sizeof(old_exp));

    s->today_count = 0;
    s->done_mask = 0;
    memset(s->today_ids, 0, sizeof(s->today_ids));
    memset(s->task_exp_x10, 0, sizeof(s->task_exp_x10));

    for (int i = 0; i < GAD_MAX_TASK_DEFS && s->today_count < GAD_MAX_TASKS_PER_DAY; i++) {
        if (!def_is_today(&s->defs[i], s->day)) continue;
        int n = s->today_count++;
        s->today_ids[n] = s->defs[i].id;
        for (int j = 0; j < old_count; j++) {
            if (old_ids[j] == s->defs[i].id && ((old_mask >> j) & 1)) {
                s->done_mask |= (uint8_t)(1u << n);
                s->task_exp_x10[n] = old_exp[j];
            }
        }
    }
}

const gad_task_def_t *gad_model_today_task(const gad_state_t *s, int index)
{
    if (index < 0 || index >= s->today_count) return NULL;
    for (int i = 0; i < GAD_MAX_TASK_DEFS; i++)
        if (s->defs[i].id == s->today_ids[index]) return &s->defs[i];
    return NULL;
}

bool gad_model_task_done(const gad_state_t *s, int index)
{
    return index >= 0 && index < s->today_count && ((s->done_mask >> index) & 1);
}

int gad_model_tasks_done(const gad_state_t *s)
{
    int n = 0;
    for (int i = 0; i < s->today_count; i++) n += gad_model_task_done(s, i);
    return n;
}

// ---------------------------------------------------------------------------
// Happiness (FR-1, FR-2, happiness and task rules)
// We do not accumulate it: we COMPUTE it every time from
//   happiness at the start of the day + share of tasks done - gradual decay.
// Advantage: unchecking a task done by mistake removes exactly its share.
// ---------------------------------------------------------------------------
static int clamp_x10(int v) { return v < 0 ? 0 : (v > 1000 ? 1000 : v); }

static bool all_done(const gad_state_t *s)
{
    return s->today_count > 0 && gad_model_tasks_done(s) == s->today_count;
}

static int daily_decay(const gad_state_t *s)
{
    return (s->today_count > 0) ? GAD_DECAY_WITH_TASKS_X10 : GAD_DECAY_NO_TASKS_X10;
}

// Happiness "before decay": start of day + share of tasks, at most 100%.
static int before_decay(const gad_state_t *s)
{
    if (all_done(s)) return 1000;                         // all tasks = 100%
    int gained = (s->today_count > 0) ? gad_model_tasks_done(s) * 1000 / s->today_count : 0;
    int v = s->start_happiness_x10 + gained;
    return v > 1000 ? 1000 : v;
}

int gad_model_happiness_x10(const gad_state_t *s, int minute)
{
    if (all_done(s)) return 1000;    // reward: stays at 100% until 4:00
    int lost = daily_decay(s) * minute / GAD_MINUTES_PER_DAY;   // gradual decay
    return clamp_x10(before_decay(s) - lost);
}

// How the next day starts: the whole day's decay removed.
// All tasks done -> 100% - 50% = 50% (FR-22b).
static int next_day_start(const gad_state_t *s)
{
    return clamp_x10(before_decay(s) - daily_decay(s));
}

int gad_model_mood(int h)
{
    if (h < 250) return 0;   // sad
    if (h < 500) return 1;   // calm
    if (h < 800) return 2;   // glad
    return 3;                // overjoyed
}

// ---------------------------------------------------------------------------
// Day change at 4:00
// ---------------------------------------------------------------------------
static void start_next_day(gad_state_t *s)
{
    int end = next_day_start(s);
    s->day += 1;
    s->start_happiness_x10 = (int16_t)end;                       // nessun azzeramento
    s->steps_today = 0;
    s->step_units_converted = 0;
    s->interactions_today = 0;
    s->focus_min_today = 0;
    s->words_today = 0;
    s->word_units_converted = 0;
    s->today_count = 0;                                          // nothing to keep
    gad_model_rebuild_today(s);
    if (end >= GAD_STREAK_THRESHOLD_X10 && s->streak < GAD_STREAK_CAP) s->streak++;            // below 50% it neither goes up nor down
}

bool gad_model_tick(gad_state_t *s, gad_clock_t now)
{
    // Born with the clock not yet set (before 2026): when the real time arrives those days
    // did not really pass. Start over as on first boot (exp, steps and tasks done stay).
    const int32_t first_real_day = gad_days_from_civil(2026, 1, 1);
    const bool clock_fixed = s->day < first_real_day && now.day >= first_real_day;
    if (s->day == 0 || clock_fixed) {  // very first boot
        s->day = now.day;
        gad_model_rebuild_today(s);
        // The character is born at 50% now, at any time: the decay from 4:00 to now does not count
        int already_lost = daily_decay(s) * now.minute / GAD_MINUTES_PER_DAY;
        s->start_happiness_x10 = (int16_t)(GAD_START_HAPPINESS_X10 + already_lost);
        return true;
    }
    if (now.day <= s->day) return false;   // same day, or clock gone backwards

    // Device off for several days: we "live" them one by one, with no tasks done.
    // More than a year is surely a wrong clock: we just skip.
    int32_t gap = now.day - s->day;
    if (gap > 366) { s->day = now.day - 1; gap = 1; }
    while (s->day < now.day) start_next_day(s);
    return true;
}

bool gad_model_clock_back(gad_state_t *s, gad_clock_t now)
{
    // A single day can be a matter of seconds around 4:00: it fixes itself
    if (now.day < gad_days_from_civil(2026, 1, 1) || s->day - now.day < 2) return false;
    s->day = now.day;
    gad_model_rebuild_today(s);
    // The skipped days had zeroed happiness: start again from 50%, as at birth
    int already_lost = daily_decay(s) * now.minute / GAD_MINUTES_PER_DAY;
    s->start_happiness_x10 = (int16_t)(GAD_START_HAPPINESS_X10 + already_lost);
    return true;
}

// ---------------------------------------------------------------------------
// Exp and levels
// ---------------------------------------------------------------------------
int gad_model_multiplier_x10(const gad_state_t *s)
{
    return 10 + s->streak;             // +0.1x per streak day
}

static uint32_t with_multiplier(const gad_state_t *s, uint32_t base_x10)
{
    uint64_t v = (uint64_t)base_x10 * (uint64_t)gad_model_multiplier_x10(s) / 10u;   // 64 bit: no overflow
    return v > GAD_EXP_CAP_X10 ? GAD_EXP_CAP_X10 : (uint32_t)v;
}

// Capped sum (exp and counters): never above cap, never "wrapping" to zero
static uint32_t add_capped(uint32_t a, uint32_t b, uint32_t cap)
{
    uint64_t v = (uint64_t)a + b;
    return v > cap ? cap : (uint32_t)v;
}
#define ADD_EXP(s, x) ((s)->total_exp_x10 = add_capped((s)->total_exp_x10, (x), GAD_EXP_CAP_X10))

bool gad_model_toggle_task(gad_state_t *s, int index)
{
    if (index < 0 || index >= s->today_count) return false;
    uint8_t bit = (uint8_t)(1u << index);

    if (s->done_mask & bit) {
        // Unchecked by mistake: the exp it gave is lost (happiness recomputes by itself)
        uint32_t give_back = s->task_exp_x10[index];
        s->total_exp_x10 = (s->total_exp_x10 >= give_back) ? s->total_exp_x10 - give_back : 0;
        s->task_exp_x10[index] = 0;
        s->done_mask &= (uint8_t)~bit;
        return false;
    }
    uint32_t gained = with_multiplier(s, GAD_TASK_EXP_X10);
    s->task_exp_x10[index] = (uint16_t)gained;
    ADD_EXP(s, gained);
    s->done_mask |= bit;
    return true;
}

void gad_model_add_words(gad_state_t *s, uint32_t words)
{
    if (words > GAD_WORDS_CAP_PER_ADD) words = GAD_WORDS_CAP_PER_ADD;
    s->words_today = add_capped(s->words_today, words, GAD_COUNTER_CAP);
    s->words_total = add_capped(s->words_total, words, GAD_COUNTER_CAP);
    uint32_t units = s->words_today / GAD_WORDS_PER_EXP;
    if (units > s->word_units_converted) {
        uint32_t fresh = units - s->word_units_converted;
        ADD_EXP(s, with_multiplier(s, fresh > GAD_EXP_CAP_X10 / 10u ? GAD_EXP_CAP_X10 : fresh * 10u));
        s->word_units_converted = units;
    }
}

uint32_t gad_model_add_focus(gad_state_t *s, int minutes, int percent)
{
    if (minutes <= 0) return 0;
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    // The cap counts duration, not percentage: at most 3 hours of focus a day
    int left = GAD_FOCUS_MAX_MIN_PER_DAY - s->focus_min_today;
    int counted = minutes < left ? minutes : (left > 0 ? left : 0);
    s->focus_min_today = (uint16_t)(s->focus_min_today + counted);
    s->focus_min_total += (uint32_t)(minutes * percent / 100);
    uint32_t gained = with_multiplier(s, (uint32_t)(counted * GAD_FOCUS_EXP_X10_PER_MIN * percent / 100));
    ADD_EXP(s, gained);
    return gained;
}

void gad_model_add_steps(gad_state_t *s, uint32_t steps)
{
    s->steps_today = add_capped(s->steps_today, steps, GAD_COUNTER_CAP);
    s->steps_total = add_capped(s->steps_total, steps, GAD_COUNTER_CAP);
    uint32_t units = s->steps_today / GAD_STEPS_PER_EXP;
    if (units > s->step_units_converted) {
        uint32_t fresh = units - s->step_units_converted;
        ADD_EXP(s, with_multiplier(s, fresh > GAD_EXP_CAP_X10 / 10u ? GAD_EXP_CAP_X10 : fresh * 10u));
        s->step_units_converted = units;
    }
}

// Cost to go from level L to level L+1: 200 x (1 + 0.1 x (L-1)) exp
uint32_t gad_level_cost_x10(int level)
{
    if (level >= GAD_MAX_LEVEL) return 0;
    return 2000u + 200u * (uint32_t)(level - 1);
}

int gad_phase_of_level(int level)
{
    if (level <= 15) return 0;
    if (level <= 35) return 1;
    if (level <= 66) return 2;
    if (level <= 99) return 3;
    return 4;
}

gad_level_t gad_model_level(const gad_state_t *s)
{
    gad_level_t r;
    uint32_t left = s->total_exp_x10;
    r.level = 1;
    while (r.level < GAD_MAX_LEVEL && left >= gad_level_cost_x10(r.level)) {
        left -= gad_level_cost_x10(r.level);
        r.level++;
    }
    r.exp_in_level_x10 = left;
    r.cost_x10 = gad_level_cost_x10(r.level);
    r.phase = gad_phase_of_level(r.level);
    return r;
}

void gad_model_add_interaction(gad_state_t *s)
{
    if (s->interactions_today < 9999) s->interactions_today++;   // no need to count beyond this
}
