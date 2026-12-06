// pedometer.h
// QMI8658 sensor step counter (see pedometer.cpp)
#pragma once

// Starts the step counter. Call after lv_init() and gad_app_init().
// Returns false if the sensor does not answer (the game works anyway, without steps).
bool pedometer_init(void);
