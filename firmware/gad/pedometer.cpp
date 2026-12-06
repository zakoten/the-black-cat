// pedometer.cpp
// Step counter: uses the one built into the QMI8658 motion sensor, which counts steps by itself
// (even while the ESP32 does other things). Every 2 seconds we read its counter and pass
// only the new steps to the game with gad_app_add_steps().
//
// Why "only the new ones": the sensor counter knows nothing about the game's days or saves.
// We keep the last value read and send the difference. If the counter goes
// back for two readings in a row (the sensor restarted) we start from there without inventing steps.

#include <Arduino.h>
#include <Wire.h>
#include <lvgl.h>
#include "SensorQMI8658.hpp"
#include "board_pins.h"
#include "pedometer.h"
#include "gad_app.h"
#include "core/gad_model.h"

#define POLL_MS 2000

static SensorQMI8658 s_imu;
static gad_steps_filter_t s_steps;

static void poll_cb(lv_timer_t *t)
{
    (void)t;
    const uint32_t steps = gad_steps_filter(&s_steps, s_imu.getPedometerCounter());
    if (steps > 0) gad_app_add_steps(steps);
}

bool pedometer_init(void)
{
    if (!s_imu.begin(Wire, QMI8658_L_SLAVE_ADDRESS, IIC_SDA, IIC_SCL)) {
        Serial.println("QMI8658 not found: step counter off");
        return false;
    }
    // Accelerometer only, at a low rate: enough for the step counter and uses little power
    s_imu.configAccelerometer(SensorQMI8658::ACC_RANGE_4G, SensorQMI8658::ACC_ODR_62_5Hz);
    s_imu.enableAccelerometer();

    // Parameters from the SensorLib examples (at 62.5 Hz)
    s_imu.configPedometer(50,    // samples per window
                          200,   // minimum peak-to-peak (mg)
                          100,   // minimum peak (mg)
                          200,   // max time between two steps (samples, ~3 s)
                          20,    // min time between two steps (samples)
                          10,    // steps in a row before starting to count (avoids false steps)
                          0,
                          4);    // updates the counter every 4 steps
    if (!s_imu.enablePedometer()) {
        Serial.println("Step counter not started");
        return false;
    }
    s_imu.clearPedometerCounter();
    s_steps = gad_steps_filter_t();
    lv_timer_create(poll_cb, POLL_MS, NULL);
    return true;
}
