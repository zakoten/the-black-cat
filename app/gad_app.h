// gad_app.h
// The "brain" of the app: holds the state, saves it and notifies the interface.
// The interface (ui/) never changes the state by itself: it calls these functions.
#pragma once

#include "lvgl.h"
#include "gad_platform.h"
#include "core/gad_model.h"

// Resolution of the Waveshare ESP32-S3-Touch-AMOLED-2.06 display
#define GAD_SCREEN_W 410
#define GAD_SCREEN_H 502

// Start: loads the save (or creates a new pet) and builds the screens.
void gad_app_init(void);

// Reads for the interface
const gad_state_t *gad_app_state(void);
gad_datetime_t     gad_app_datetime(void);
int                gad_app_happiness_x10(void);

// Actions
void gad_app_toggle_task(int index);
void gad_app_add_steps(uint32_t steps);       // from the step counter (or from the keyboard in the simulator)
void gad_app_add_interaction(void);          // a tap on the character
void gad_app_add_words(uint32_t words);       // written words (from the "+" on the Home or from the bot)

// Focus: a timer with a chosen duration. At the end it asks how focused you were.
typedef enum { GAD_FOCUS_IDLE, GAD_FOCUS_RUNNING, GAD_FOCUS_ASKING } gad_focus_state_t;
void              gad_app_focus_start(int minutes);
void              gad_app_focus_stop(void);              // ends early: it still asks
gad_focus_state_t gad_app_focus_state(int *seconds_left); // seconds_left: only if RUNNING
int               gad_app_focus_minutes(void);           // minutes to count (duration or time done)
uint32_t          gad_app_focus_answer(int percent);     // 0, 25, 50, 75, 100 -> exp x10 guadagnata
void gad_app_cycle_screen_timeout(void);
void gad_app_set_character(int character);
void gad_app_send_gesture(int gesture);

// ---- From the network (firmware/gad/net.cpp). Not called in the simulator. ----
// New task list from the web page: replaces the old one, keeps today's checked ones.
void gad_app_set_tasks(const gad_task_def_t *defs, int count);
// Paired device or not (decides whether the Messages screen exists).
void gad_app_set_paired(bool paired);
// Restore from the backup on the broker: raises exp and streak if the backup has more
// (never removes anything, so an old backup does not lose progress).
void gad_app_restore_progress(uint32_t total_exp_x10, uint16_t streak);
// A gesture arrived from the partner (0 Heart ... 4 Good night).
// Partner message: stays on screen until OK is tapped. Then the function given to
// gad_app_set_gesture_ack is called with the message number (so after a restart we know if it was seen).
void gad_app_gesture_received(int gesture, uint32_t seq);
void gad_app_set_gesture_ack(void (*ack)(uint32_t seq));
// Who actually sends the gestures (the network). Without it, gestures stay on the screen only.
void gad_app_set_gesture_sender(void (*send)(int gesture));
// Grows with every save: the network compares it to know when to republish progress.
uint32_t gad_app_progress_rev(void);
// Factory reset requested by the admin (the network does it only after confirmation on screen).
void gad_app_factory_reset(void);
// Save right away (before a restart for an update).
void gad_app_save(void);
// true if this pet is new: there was no save at boot, or it was just reset.
// Only a new pet takes its progress from the backup on the broker.
bool gad_app_is_fresh(void);

// To call if the time changes suddenly (sync or test in the simulator)
void gad_app_time_changed(void);
// As above, but the time was confirmed by the internet: also fixes a saved day in the future
void gad_app_time_confirmed(void);

// Only for simulator tests: erases everything and starts from zero
void gad_app_debug_reset(void);
