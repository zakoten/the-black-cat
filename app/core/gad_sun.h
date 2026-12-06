// gad_sun.h
// Sunrise and sunset computed on the device, without internet: date and position are enough.
// It is the classic "sunrise equation" (the one NOAA also uses),
// accurate to a couple of minutes: more than enough to choose the sky color.
#pragma once

#include <stdint.h>

// Minutes from midnight (local time) of sunrise and sunset. utc_offset_min = local time - UTC.
// Returns false if the sun does not rise or set that day (near the poles).
bool gad_sun_times(int year, int month, int day, float lat, float lon, int utc_offset_min,
                   int *rise_min, int *set_min);

// Difference between Italian time and UTC in minutes: 60 in winter, 120 with daylight saving
// (from the last Sunday of March at 2:00 to the last Sunday of October at 3:00)
int gad_italy_utc_offset_min(int year, int month, int day, int hour);

// Open-Meteo weather (WMO code + clouds in %) -> 0 clear, 1 cloudy, 2 rain, 3 snow
// (same numbers as ui_weather_t)
int gad_weather_from_wmo(int code, int cloud_cover);
