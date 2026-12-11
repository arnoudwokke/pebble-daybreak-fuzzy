#pragma once
#include <pebble.h>

// Timeline Quick View: true while the system overlay covers the bottom of the
// screen. Written only by the UnobstructedArea handler in main.c.
extern bool s_quick_view_active;

// Where the watch is, in hundredths of a degree east of Greenwich, as the
// phone last reported it; LONGITUDE_NONE until it has. A position doesn't go
// stale, so it is persisted and never expires.
#define LONGITUDE_NONE (-99999)
extern int s_longitude;
// Degrees north, in hundredths; kept like s_longitude.
#define LATITUDE_NONE (-99999)
extern int s_latitude;
// Hundredths of a degree; meaningful only while both coordinates are known.
extern int s_solar_elevation;
bool location_known(void);

// Below this solar elevation (hundredths of a degree, -0.833: the geometric
// horizon plus refraction and the sun's radius) it is night.
#define SUNSET_ELEVATION (-83)

// The sun's day around one solar noon. Rise and set are UTC and set only
// when both happen; a day with one crossing or none counts as all day or all
// night, by the sun at noon.
typedef enum {
  SUN_UNKNOWN = 0,  // no location yet
  SUN_RISES_AND_SETS,
  SUN_ALWAYS_UP,
  SUN_ALWAYS_DOWN,
} SunDayKind;
typedef struct {
  SunDayKind kind;
  time_t rise;
  time_t set;
} SunTimes;
// Today's, for the local date; kept by refresh_state().
extern SunTimes s_sun_times;

// The clock as last formatted by refresh_state(). Not drawn: it turns every
// minute, so the render gate redraws the words, the bar and the sun.
extern char s_time_text[8];

extern int s_settings_theme;
extern int s_settings_night_theme;  // 0 = off, else a theme setting value

// sin_lookup and cos_lookup, as fine above 45° as below.
int32_t sin_fine(int32_t angle);
int32_t cos_fine(int32_t angle);
int compute_solar_elevation(time_t utc, int latitude_centi, int longitude_centi);
// The sunrise and sunset around the solar noon nearest `near`.
SunTimes compute_sun_times(time_t near, int latitude_centi, int longitude_centi);

// The moon's age in thousandths of its cycle: 0 new, 250 first quarter, 500
// full, 750 last quarter.
int moon_age_permille(time_t utc);
