// gad_app.cpp
// Connects the rules (core/), saving and the interface (ui/).

#include "gad_app.h"
#include "core/gad_storage.h"
#include "ui/gad_ui.h"
#include <string.h>

#define SAVE_EVERY_MS   (2u * 60u * 1000u)   // NFR-2: at least every few minutes

static gad_state_t    g_state;
static gad_datetime_t g_dt;
static gad_clock_t    g_clock;
static bool           g_dirty = false;       // there is something not yet saved
static uint32_t       g_last_save_ms = 0;
static uint32_t       g_progress_rev = 0;      // grows with every successful save
static void         (*g_gesture_sender)(int) = NULL;
static bool           g_fresh = false;         // new pet (no save at boot, or just reset)
static uint32_t       g_fail_since = 0;        // first failed save in a row (0 = none)

// Focus in progress. Not saved: if the device turns off halfway, that focus is lost
static gad_focus_state_t g_focus = GAD_FOCUS_IDLE;
static int               g_focus_planned_min = 0;
static int               g_focus_counted_min = 0;
static uint32_t          g_focus_start_ms = 0;

// ---------------------------------------------------------------------------
// Saving
// ---------------------------------------------------------------------------
static void save_now(void)
{
    if (gad_storage_save(&g_state)) {
        g_dirty = false;
        g_last_save_ms = lv_tick_get();
        g_progress_rev++;
        g_fail_since = 0;
    } else {
        LV_LOG_ERROR("Save failed, retrying next round");
        g_dirty = true;
        if (!g_fail_since) g_fail_since = lv_tick_get() | 1u;
    }
}

void gad_app_save(void) { save_now(); }

static void read_clock(void)
{
    gad_platform_now(&g_dt);
    g_clock = gad_clock_from(g_dt.year, g_dt.month, g_dt.day, g_dt.hour, g_dt.minute);
}

// ---------------------------------------------------------------------------
// Levels: compares before/after an action and celebrates if needed (FR-18)
// ---------------------------------------------------------------------------
static void celebrate_if_level_up(gad_level_t before)
{
    gad_level_t after = gad_model_level(&g_state);
    if (after.level > before.level)
        gad_ui_level_up(after.level, after.phase != before.phase);
}

// ---------------------------------------------------------------------------
// Heartbeat: every second
// ---------------------------------------------------------------------------
static void tick(void)
{
    if (g_focus == GAD_FOCUS_RUNNING &&
        lv_tick_elaps(g_focus_start_ms) >= (uint32_t)g_focus_planned_min * 60000u) {
        g_focus = GAD_FOCUS_ASKING;
        g_focus_counted_min = g_focus_planned_min;
        gad_ui_focus_finished();
    }
    read_clock();
    if (gad_model_tick(&g_state, g_clock)) save_now();         // new day
    if (g_dirty && lv_tick_elaps(g_last_save_ms) >= SAVE_EVERY_MS) save_now();
    // Save failing for more than 10 minutes (memory full or saves from a different firmware
    // not to erase): we say so, otherwise you would play for days without saving
    static uint32_t warned_ms = 0;
    if (g_fail_since && lv_tick_elaps(g_fail_since) >= 10u * 60u * 1000u && lv_tick_elaps(warned_ms) >= 10u * 60u * 1000u) {
        warned_ms = lv_tick_get();
        gad_ui_toast("Can't save! Update needed");
    }
    gad_ui_day_poll();
    gad_ui_refresh();
}

static void tick_cb(lv_timer_t *t) { (void)t; tick(); }

void gad_app_init(void)
{
    if (!gad_storage_load(&g_state)) {
        // No valid save: a new pet is born
        gad_model_init_defaults(&g_state);
        gad_model_add_sample_tasks(&g_state);
        g_fresh = true;
    } else if (gad_storage_seq() <= 1) {
        // Only the first save of a new pet: power dropped right after birth,
        // before the network could note to wait for the backup. It is still a new pet.
        g_fresh = true;
    }
    read_clock();
    gad_model_tick(&g_state, g_clock);
    save_now();

    gad_ui_build();
    gad_ui_refresh();
    lv_timer_create(tick_cb, 1000, NULL);
}

// ---------------------------------------------------------------------------
// Reads
// ---------------------------------------------------------------------------
const gad_state_t *gad_app_state(void) { return &g_state; }
gad_datetime_t     gad_app_datetime(void) { return g_dt; }
int gad_app_happiness_x10(void)
{
    // Clock behind the saved day (e.g. RTC reset):
    // we do not apply a decay computed on an unrelated time.
    int minute = (g_clock.day == g_state.day) ? g_clock.minute : 0;
    return gad_model_happiness_x10(&g_state, minute);
}

// ---------------------------------------------------------------------------
// Actions
// ---------------------------------------------------------------------------
void gad_app_toggle_task(int index)
{
    gad_level_t before = gad_model_level(&g_state);
    gad_model_toggle_task(&g_state, index);
    save_now();                       // important change: save right away
    celebrate_if_level_up(before);
    gad_ui_refresh();
}

void gad_app_add_steps(uint32_t steps)
{
    gad_level_t before = gad_model_level(&g_state);
    gad_model_add_steps(&g_state, steps);
    g_dirty = true;                   // steps arrive often: periodic save
    celebrate_if_level_up(before);
    gad_ui_refresh();
}

// FR-6: a tap on the character. Counts the day's interactions (saved with the periodic save).
void gad_app_add_interaction(void)
{
    gad_model_add_interaction(&g_state);
    g_dirty = true;
    gad_ui_refresh();
}

void gad_app_add_words(uint32_t words)
{
    if (words == 0) return;
    if (words > GAD_WORDS_CAP_PER_ADD) words = GAD_WORDS_CAP_PER_ADD;
    gad_level_t before = gad_model_level(&g_state);
    gad_model_add_words(&g_state, words);
    save_now();                       // they arrive rarely and by hand: save right away
    celebrate_if_level_up(before);
    gad_ui_refresh();
}

// ---------------------------------------------------------------------------
// Focus
// ---------------------------------------------------------------------------
void gad_app_focus_start(int minutes)
{
    if (minutes < 1) minutes = 1;
    g_focus = GAD_FOCUS_RUNNING;
    g_focus_planned_min = minutes;
    g_focus_start_ms = lv_tick_get();
    gad_ui_refresh();
}

void gad_app_focus_stop(void)
{
    if (g_focus != GAD_FOCUS_RUNNING) return;
    g_focus_counted_min = (int)(lv_tick_elaps(g_focus_start_ms) / 60000u);   // whole minutes done
    g_focus = GAD_FOCUS_ASKING;
    gad_ui_focus_finished();
}

gad_focus_state_t gad_app_focus_state(int *seconds_left)
{
    if (seconds_left && g_focus == GAD_FOCUS_RUNNING) {
        int32_t left = (int32_t)g_focus_planned_min * 60 - (int32_t)(lv_tick_elaps(g_focus_start_ms) / 1000u);
        *seconds_left = left > 0 ? left : 0;
    }
    return g_focus;
}

int gad_app_focus_minutes(void) { return g_focus_counted_min; }

uint32_t gad_app_focus_answer(int percent)
{
    if (g_focus != GAD_FOCUS_ASKING) return 0;
    g_focus = GAD_FOCUS_IDLE;
    gad_level_t before = gad_model_level(&g_state);
    uint32_t gained = gad_model_add_focus(&g_state, g_focus_counted_min, percent);
    save_now();
    celebrate_if_level_up(before);
    gad_ui_refresh();
    return gained;
}

// Rebuilds the screens with the new colors. Must be done "later" (async):
// we are inside the tap on a row that the rebuild would delete.
static void rebuild_ui(void *unused)
{
    (void)unused;
    gad_ui_build();
    gad_ui_refresh();
}

void gad_app_cycle_screen_timeout(void)
{
    static const uint8_t options[] = {5, 10, 15, 30};
    int next = 0;
    for (int i = 0; i < 4; i++)
        if (options[i] == g_state.screen_timeout_s) next = (i + 1) % 4;
    g_state.screen_timeout_s = options[next];
    save_now();
    gad_ui_refresh();
}

void gad_app_set_character(int character)
{
    if (character < 0 || character >= GAD_CHARACTER_COUNT) return;
    if (character == g_state.character) return;
    g_state.character = (uint8_t)character;
    save_now();
    gad_ui_refresh();
}

void gad_app_send_gesture(int gesture)
{
    // The network queues it and sends it at the next connection
    if (g_gesture_sender) g_gesture_sender(gesture);
}

// ---------------------------------------------------------------------------
// From the network
// ---------------------------------------------------------------------------
void gad_app_set_gesture_sender(void (*send)(int gesture)) { g_gesture_sender = send; }
uint32_t gad_app_progress_rev(void) { return g_progress_rev; }

void gad_app_set_tasks(const gad_task_def_t *defs, int count)
{
    if (count < 0) count = 0;
    if (count > GAD_MAX_TASK_DEFS) count = GAD_MAX_TASK_DEFS;
    if (count == 0 && defs == NULL) return;
    memset(g_state.defs, 0, sizeof(g_state.defs));
    if (count > 0) memcpy(g_state.defs, defs, (size_t)count * sizeof(gad_task_def_t));
    gad_model_rebuild_today(&g_state);
    save_now();
    gad_ui_refresh();
}

void gad_app_set_paired(bool paired)
{
    uint8_t v = paired ? 1 : 0;
    if (g_state.paired == v) return;
    g_state.paired = v;
    save_now();
    lv_async_call(rebuild_ui, NULL);   // the Messages screen appears or disappears
}

void gad_app_restore_progress(uint32_t total_exp_x10, uint16_t streak)
{
    // Values from the network: never above the game caps (see gad_model.h)
    if (total_exp_x10 > GAD_EXP_CAP_X10) total_exp_x10 = GAD_EXP_CAP_X10;
    if (streak > GAD_STREAK_CAP) streak = GAD_STREAK_CAP;
    bool changed = false;
    gad_level_t before = gad_model_level(&g_state);
    if (total_exp_x10 > g_state.total_exp_x10) { g_state.total_exp_x10 = total_exp_x10; changed = true; }
    if (streak > g_state.streak)               { g_state.streak = streak;               changed = true; }
    if (!changed) return;
    save_now();
    celebrate_if_level_up(before);
    gad_ui_refresh();
}

void gad_app_set_gesture_ack(void (*ack)(uint32_t seq)) { gad_ui_message_on_ok(ack); }

void gad_app_gesture_received(int gesture, uint32_t seq)
{
    if (gesture < 0 || gesture > 4) return;
    gad_ui_message(gesture, seq);
}

bool gad_app_is_fresh(void) { return g_fresh; }

void gad_app_factory_reset(void)
{
    g_fresh = true;
    gad_model_init_defaults(&g_state);
    read_clock();
    gad_model_tick(&g_state, g_clock);
    save_now();
    lv_async_call(rebuild_ui, NULL);
}

void gad_app_time_changed(void) { tick(); }

void gad_app_time_confirmed(void)
{
    read_clock();
    if (gad_model_clock_back(&g_state, g_clock)) save_now();
    tick();
}

void gad_app_debug_reset(void)
{
    gad_model_init_defaults(&g_state);
    gad_model_add_sample_tasks(&g_state);
    read_clock();
    gad_model_tick(&g_state, g_clock);
    save_now();
    gad_ui_build();
    gad_ui_refresh();
}
