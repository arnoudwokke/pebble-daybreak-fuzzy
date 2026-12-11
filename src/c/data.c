#include <pebble.h>
#include "data.h"

// All state lives here; data.h extern's it and the tests reset it to these
// initials.

int s_longitude = LONGITUDE_NONE;
int s_latitude = LATITUDE_NONE;
int s_solar_elevation = 0;
SunTimes s_sun_times = {.kind = SUN_UNKNOWN};
char s_time_text[8] = "";

// Timeline Quick View is up.
bool s_quick_view_active = false;

// Settings, persisted under messaging.h's PERSIST_KEY_SETTINGS_*.
int s_settings_theme = 1;        // THEME_SETTING_INK
int s_settings_night_theme = 0;  // 0 = off: the day theme all day

// sin_lookup only interpolates below ~45°; above it, it returns raw table
// steps (~0.35°). Up there the sine is derived from the interpolated range.
int32_t sin_fine(int32_t angle) {
  angle = (angle % TRIG_MAX_ANGLE + TRIG_MAX_ANGLE) % TRIG_MAX_ANGLE;
  int32_t sign = 1;
  if (angle >= TRIG_MAX_ANGLE / 2) {
    sign = -1;
    angle -= TRIG_MAX_ANGLE / 2;
  }
  if (angle > TRIG_MAX_ANGLE / 4) angle = TRIG_MAX_ANGLE / 2 - angle;
  if (angle <= TRIG_MAX_ANGLE / 8 - 64) return sign * sin_lookup(angle);
  // sin x = 1 - 2 sin²((90° - x) / 2)
  uint32_t half_sin = sin_lookup((TRIG_MAX_ANGLE / 4 - angle) / 2);
  return sign * (TRIG_MAX_RATIO -
                 (int32_t)((2 * half_sin * half_sin + TRIG_MAX_RATIO / 2) / TRIG_MAX_RATIO));
}

int32_t cos_fine(int32_t angle) {
  return sin_fine(angle + TRIG_MAX_ANGLE / 4);
}

// Apparent solar time past noon, unwrapped. Mean solar time is UTC plus 4
// minutes per degree of longitude; the equation of time turns that into
// apparent solar time. Everything is in hundredths of a minute: a degree is
// 400 of them, a full turn 144000.
static int solar_time_since_noon(time_t utc, int equation_of_time, int longitude_centi) {
  int centiminute_of_day = (int)(utc % 86400) * 5 / 3;
  return centiminute_of_day + longitude_centi * 4 + equation_of_time - 12 * 60 * 100;
}

static int32_t ratio_mul(int32_t a, int32_t b) {
  return (int32_t)((int64_t)a * b / TRIG_MAX_RATIO);
}

static uint32_t isqrt_u32(uint32_t n) {
  uint32_t root = 0;
  for (uint32_t bit = 1u << 30; bit; bit >>= 2) {
    if (n >= root + bit) {
      n -= root + bit;
      root = (root >> 1) + bit;
    } else {
      root >>= 1;
    }
  }
  return root;
}

// The angle in [0, a quarter turn] whose sine is nearest `ratio`, bisected on
// sin_fine: the firmware's atan2_lookup is a coarse table (~0.2° steps).
static int32_t arcsin_fine(int32_t ratio) {
  int32_t lo = 0;
  int32_t hi = TRIG_MAX_ANGLE / 4;
  while (lo < hi) {
    int32_t mid = (lo + hi + 1) / 2;
    if (sin_fine(mid) <= ratio) {
      lo = mid;
    } else {
      hi = mid - 1;
    }
  }
  if (lo < TRIG_MAX_ANGLE / 4 && sin_fine(lo + 1) - ratio < ratio - sin_fine(lo)) lo++;
  return lo;
}

#define J2000_UNIX 946728000  // 2000-01-01 12:00 UTC

static int32_t micro_degrees_to_angle(int64_t micro_degrees) {
  micro_degrees %= 360000000;
  if (micro_degrees < 0) micro_degrees += 360000000;
  return (int32_t)(micro_degrees * TRIG_MAX_ANGLE / 360000000);
}

typedef struct {
  int32_t declination;   // TRIG_MAX_ANGLE units
  int equation_of_time;  // hundredths of a minute
} SunPosition;

// The Astronomical Almanac's low-precision sun: its mean longitude and anomaly
// from the seconds since J2000, the ecliptic longitude from those, and the
// declination and equation of time from that. Good to about 0.01° and a few
// seconds this century.
static SunPosition sun_position(time_t utc) {
  int64_t s = (int64_t)utc - J2000_UNIX;
  // 0.9856474 and 0.9856003 degrees a day, in microdegrees a second.
  int32_t mean_longitude = micro_degrees_to_angle(280460000 + s * 9856474 / 864000);
  int32_t anomaly = micro_degrees_to_angle(357528000 + s * 9856003 / 864000);
  // 1.915° and 0.020° in tenths of an angle unit.
  int32_t centre = (3486 * sin_fine(anomaly) + 36 * sin_fine(2 * anomaly)) / (10 * TRIG_MAX_RATIO);
  int32_t longitude = mean_longitude + centre;
  // 23.439°, less 0.0000004° a day.
  int32_t obliquity = 4267 - (int32_t)(s / (86400LL * 13736));

  int32_t sin_declination = ratio_mul(sin_fine(obliquity), sin_fine(longitude));
  int32_t declination = arcsin_fine(sin_declination < 0 ? -sin_declination : sin_declination);
  // Mean longitude less right ascension: -C + 2.466° sin 2λ - 0.053° sin 4λ.
  int equation_of_time = (-766 * sin_fine(anomaly) - 8 * sin_fine(2 * anomaly) +
                          986 * sin_fine(2 * longitude) - 21 * sin_fine(4 * longitude)) /
                         TRIG_MAX_RATIO;
  return (SunPosition){.declination = sin_declination < 0 ? -declination : declination,
                       .equation_of_time = equation_of_time};
}

bool location_known(void) {
  return s_latitude != LATITUDE_NONE && s_longitude != LONGITUDE_NONE;
}

// The sun's height above the geometric horizon, in hundredths of a degree
// (negative below), refraction ignored. sin e is turned back into an angle by
// arcsin, or by 90° minus the arcsin of cos e near the zenith where the sine is
// too flat to resolve it.
int compute_solar_elevation(time_t utc, int latitude_centi, int longitude_centi) {
  SunPosition sun = sun_position(utc);
  int32_t declination = sun.declination;
  int latitude = latitude_centi * TRIG_MAX_ANGLE / 36000;
  int hour_angle =
      solar_time_since_noon(utc, sun.equation_of_time, longitude_centi) % 144000 * 512 / 1125;

  int32_t sin_e =
      ratio_mul(sin_fine(latitude), sin_fine(declination)) +
      ratio_mul(ratio_mul(cos_fine(latitude), cos_fine(declination)), cos_fine(hour_angle));
  int32_t abs_sin_e = sin_e < 0 ? -sin_e : sin_e;
  if (abs_sin_e > TRIG_MAX_RATIO) abs_sin_e = TRIG_MAX_RATIO;
  int32_t angle;
  if (abs_sin_e < TRIG_MAX_RATIO * 7 / 10) {
    angle = arcsin_fine(abs_sin_e);
  } else {
    uint32_t cos_e = isqrt_u32((uint32_t)TRIG_MAX_RATIO * TRIG_MAX_RATIO -
                               (uint32_t)abs_sin_e * (uint32_t)abs_sin_e);
    angle = TRIG_MAX_ANGLE / 4 - arcsin_fine((int32_t)cos_e);
  }
  int centi = (angle * 36000 + TRIG_MAX_ANGLE / 2) / TRIG_MAX_ANGLE;
  return sin_e < 0 ? -centi : centi;
}

static bool sun_up(time_t utc, int latitude_centi, int longitude_centi) {
  return compute_solar_elevation(utc, latitude_centi, longitude_centi) >= SUNSET_ELEVATION;
}

// Where the sun crosses the horizon between `a` and `b`, which lie on either
// side of it: bisected to half a minute.
static time_t horizon_between(time_t a, time_t b, int latitude_centi, int longitude_centi) {
  bool up_at_a = sun_up(a, latitude_centi, longitude_centi);
  while (b - a > 30) {
    time_t mid = a + (b - a) / 2;
    if (sun_up(mid, latitude_centi, longitude_centi) == up_at_a) {
      a = mid;
    } else {
      b = mid;
    }
  }
  return a + (b - a) / 2;
}

SunTimes compute_sun_times(time_t near, int latitude_centi, int longitude_centi) {
  // Apparent solar time is in hundredths of a minute: 144000 a day.
  int since_noon =
      solar_time_since_noon(near, sun_position(near).equation_of_time, longitude_centi) % 144000;
  if (since_noon < -72000) since_noon += 144000;
  if (since_noon >= 72000) since_noon -= 144000;
  time_t noon = near - since_noon * 3 / 5;
  time_t midnight_before = noon - 12 * 60 * 60;
  time_t midnight_after = noon + 12 * 60 * 60;

  SunTimes times = {.kind = SUN_ALWAYS_DOWN};
  if (!sun_up(noon, latitude_centi, longitude_centi)) return times;
  times.kind = SUN_ALWAYS_UP;
  if (sun_up(midnight_before, latitude_centi, longitude_centi) ||
      sun_up(midnight_after, latitude_centi, longitude_centi)) {
    return times;
  }
  times.kind = SUN_RISES_AND_SETS;
  times.rise = horizon_between(midnight_before, noon, latitude_centi, longitude_centi);
  times.set = horizon_between(noon, midnight_after, latitude_centi, longitude_centi);
  return times;
}

// The moon's age, by the mean synodic month from the new moon of 6 January
// 2000, 18:14 UTC. Good to within about half a day, which a 10px moon can't
// show anyway.
#define NEW_MOON_2000 947182440
#define SYNODIC_MONTH_S 2551443

int moon_age_permille(time_t utc) {
  int64_t age = ((int64_t)utc - NEW_MOON_2000) % SYNODIC_MONTH_S;
  if (age < 0) age += SYNODIC_MONTH_S;
  return (int)(age * 1000 / SYNODIC_MONTH_S);
}
