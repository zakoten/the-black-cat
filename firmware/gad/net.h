// net.h
// Device network: Wi-Fi, exact time (NTP) and MQTT with the web page (see net.cpp).
#pragma once

// Call after gad_app_init(). Without secrets.h (or without a password) the device stays offline.
void net_init(void);
// For the battery log: 0 radio off, 1 network, 2 partner search
int net_radio(void);
// Radio fully off and no network task running: the processor can sleep
bool net_can_sleep(void);
// Screen just turned on: if the last check is old, look for messages right away
void net_wake(void);
