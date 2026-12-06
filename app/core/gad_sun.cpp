// gad_sun.cpp
#include "gad_sun.h"
#include <math.h>

#define PI_F 3.14159265f
#define RAD(d) ((d) * PI_F / 180.0f)
#define DEG(r) ((r) * 180.0f / PI_F)

static bool leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

static int day_of_year(int y, int m, int d)
{
    static const int CUM[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
    return CUM[(m - 1) % 12] + d + (m > 2 && leap(y) ? 1 : 0);
}

// Day of the week (0 = Sunday), Sakamoto's formula
static int weekday(int y, int m, int d)
{
    static const int T[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (m < 3) y -= 1;
    return (y + y / 4 - y / 100 + y / 400 + T[m - 1] + d) % 7;
}

static int last_sunday(int y, int m)
{
    int last = (m == 3 || m == 10) ? 31 : 30;
    return last - weekday(y, m, last);
}

int gad_weather_from_wmo(int code, int cloud_cover)
{
    if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82) || code >= 95) return 2;   // drizzle, rain, showers, thunderstorms
    if ((code >= 71 && code <= 77) || code == 85 || code == 86) return 3;                // snow
    if (code == 3 || code == 45 || code == 48) return 1;                                   // overcast, fog
    if (code == 2) return cloud_cover >= 60 ? 1 : 0;                                       // partly cloudy
    return 0;                                                                              // clear
}

int gad_italy_utc_offset_min(int year, int month, int day, int hour)
{
    if (month < 3 || month > 10) return 60;
    if (month > 3 && month < 10) return 120;
    int sun = last_sunday(year, month);
    if (month == 3) return (day > sun || (day == sun && hour >= 2)) ? 120 : 60;
    return (day < sun || (day == sun && hour < 3)) ? 120 : 60;   // October
}

bool gad_sun_times(int year, int month, int day, float lat, float lon, int utc_offset_min,
                   int *rise_min, int *set_min)
{
    // Angle of the day in the year, at noon
    const float g = 2.0f * PI_F / (leap(year) ? 366.0f : 365.0f) * (day_of_year(year, month, day) - 1);
    // Equation of time (minutes) and solar declination (radians)
    const float eqtime = 229.18f * (0.000075f + 0.001868f * cosf(g) - 0.032077f * sinf(g)
                                    - 0.014615f * cosf(2 * g) - 0.040849f * sinf(2 * g));
    const float decl = 0.006918f - 0.399912f * cosf(g) + 0.070257f * sinf(g) - 0.006758f * cosf(2 * g)
                     + 0.000907f * sinf(2 * g) - 0.002697f * cosf(3 * g) + 0.00148f * sinf(3 * g);
    // Hour angle when the sun's center is 0.833° below the horizon (refraction + radius)
    const float la = RAD(lat);
    float c = cosf(RAD(90.833f)) / (cosf(la) * cosf(decl)) - tanf(la) * tanf(decl);
    if (c < -1.0f || c > 1.0f) return false;
    const float ha = DEG(acosf(c));
    // UTC minutes, then local time
    const float noon = 720.0f - 4.0f * lon - eqtime;
    *rise_min = (int)lroundf(noon - 4.0f * ha) + utc_offset_min;
    *set_min  = (int)lroundf(noon + 4.0f * ha) + utc_offset_min;
    return true;
}
