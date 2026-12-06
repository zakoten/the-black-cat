// secrets.example.h
// TEMPLATE for the device passwords. Do not put real passwords here: this file goes on GitHub.
//
// For the real device:
//   1. copy this file to secrets.h (same folder). secrets.h does NOT go on GitHub (.gitignore)
//   2. write the shared part of the MQTT password in secrets.h
//   3. before flashing a device change only GAD_DEVICE_ID
//
// Wi-Fi networks are NOT here: they are chosen on the device (Settings > Wi-Fi).
// Without secrets.h the firmware still builds, but stays offline.
#pragma once

#define GAD_DEVICE_ID   "d1"            // d1, d2 or d3 (see docs/protocollo-mqtt.md)
#define GAD_MQTT_HOST   "xc6f0931.ala.eu-central-1.emqxsl.com"
#define GAD_MQTT_PORT   8883            // encrypted MQTT (TLS)
#define GAD_MQTT_USER   GAD_DEVICE_ID   // on the broker the device user has the same name as the id

// RECOMMENDED: a different random password for each device (at least 16 characters, from
// a password manager). If a device is lost, just change its password on the broker.
// #define GAD_MQTT_PASS   ""

// Old scheme (not recommended): equal passwords except the first digit (1, 2 or 3). Only the
// part AFTER the digit goes here. Whoever reads a device's memory gets everyone's passwords.
// Used only if GAD_MQTT_PASS is missing.
#define GAD_MQTT_PASS_COMMON ""
