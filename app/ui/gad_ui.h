// gad_ui.h
// Interface: 5 screens side by side, swipe from one to the next (FR-10).
//   Home  <->  Tasks  <->  Stats  <->  Messages  <->  Settings
// Messages is not on the unpaired device (FR-29).
#pragma once
#include <stdint.h>

void gad_ui_build(void);     // creates (or recreates, e.g. theme change) all screens
void gad_ui_refresh(void);   // updates the numbers by reading the state
void gad_ui_dots_visible(bool visible);   // hides the dots (e.g. Home panel open)
void gad_ui_show_page(int index);   // goes to screen index (0 = Home), without animation
void gad_ui_level_up(int level, bool new_phase);
void gad_ui_toast(const char *text);
// The partner is close: their character (kind, mood GAD_FACE_...) appears on the Home. kind -1: gone
void gad_ui_partner(int kind, int mood);
// Partner messages (gesture 0-4): one at a time, each stays until OK is tapped
void gad_ui_message(int gesture, uint32_t seq);
void gad_ui_message_on_ok(void (*done)(uint32_t seq));
uint32_t gad_ui_message_count(void);   // how many have arrived (to turn the screen on)
// Full-screen question with two buttons; done(true) if "yes" (top) is held, done(false)
// if "no" (bottom) is tapped. Stays until answered; only one question at a time.
void gad_ui_confirm(const char *title, const char *text, const char *yes, const char *no, void (*done)(bool yes));
// December 17 (ui_messages.cpp): polled every second, shows the letter or the party when it is time.
// showing: it is open, the screen stays on longer to read it
void gad_ui_day_poll(void);
bool gad_ui_day_showing(void);
void gad_ui_focus_finished(void);   // the focus timer is over: opens the question (ui_focus.cpp)
