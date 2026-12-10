#include <pebble.h>
#include "data.h"
#include "theme.h"

// All state lives here, sectioned. Everything is extern'd via data.h; tests
// reset to these initials.

// System state — what the watch knows about itself.
int s_battery_level = 100;
// Charging speaks for itself in green; the level ladder is for draining.
bool s_battery_charging = false;
bool s_connected = true;
bool s_quiet_time_active = false;

// Health readings; sentinels mark "no data" (steps/sleep/active minutes -1,
// heart rate 0).
int s_step_count = -1;
int s_sleep_seconds = -1;
int s_heart_rate = 0;
int s_active_minutes = -1;

// Clock-derived state.
int s_beats = 0;
int s_longitude = LONGITUDE_NONE;
int s_latitude = LATITUDE_NONE;
int s_solar_elevation = 0;
SunTimes s_sun_times = {.kind = SUN_UNKNOWN};
int s_week_number = 1;
char s_date_display[64] = "";
char s_short_date_display[16] = "";
char s_time_text[8] = "";

// UI state.
bool s_quick_view_active = false;

// Settings — persisted under messaging.h's PERSIST_KEY_SETTINGS_*.
int s_settings_theme = 1;                // THEME_SETTING_INK
int s_settings_night_theme = 0;          // 0 = off: the day theme all day
int s_settings_date_format = 0;          // DATE_FORMAT_DAY_MON
int s_settings_short_date_format = 1;    // 0 = Month-Day, 1 = Day-Month
int s_settings_dow_position = 0;         // 0 = Before, 1 = After, 2 = Hidden
int s_settings_ring_day = 0x00AAFF;      // VividCerulean
int s_settings_ring_night = 0x0000AA;    // DukeBlue
int s_settings_ring_sunrise = 0xFFAAAA;  // Melon
int s_settings_ring_sunset = 0xFFAA00;   // ChromeYellow
int s_settings_ring_sun = 0xFFFF00;      // Yellow
int s_settings_ring_moon = 0xFFFFFF;     // White

ComplicationSlot s_complication_slots[NUM_SLOTS] = {
    [SLOT_IDX_TOP_LEFT] = {.box_rect = SLOT_RECT_TOP_LEFT, .source = DATA_SOURCE_BLUETOOTH},
    [SLOT_IDX_TOP_MIDDLE] = {.box_rect = SLOT_RECT_TOP_MIDDLE, .source = DATA_SOURCE_BATTERY},
    [SLOT_IDX_TOP_RIGHT] = {.box_rect = SLOT_RECT_TOP_RIGHT, .source = DATA_SOURCE_QUIET_TIME},
    [SLOT_IDX_BOTTOM_LEFT] = {.box_rect = SLOT_RECT_BOTTOM_LEFT, .source = DATA_SOURCE_STEPS},
    [SLOT_IDX_BOTTOM_MIDDLE] = {.box_rect = SLOT_RECT_BOTTOM_MIDDLE,
                                .source = DATA_SOURCE_ACTIVE_MINUTES},
    [SLOT_IDX_BOTTOM_RIGHT] = {.box_rect = SLOT_RECT_BOTTOM_RIGHT, .source = DATA_SOURCE_SLEEP}};

PluginReading s_plugin[PLUGIN_COUNT] = {{.state = PLUGIN_STATE_NONE},
                                        {.state = PLUGIN_STATE_NONE},
                                        {.state = PLUGIN_STATE_NONE},
                                        {.state = PLUGIN_STATE_NONE},
                                        {.state = PLUGIN_STATE_NONE}};
char s_slot_label[NUM_SLOTS][SLOT_LABEL_LEN];

int plugin_index(ComplicationDataSource source) {
  int n = (int)source - DATA_SOURCE_PLUGIN_1;
  return n >= 0 && n < PLUGIN_COUNT ? n : -1;
}

// Swatch Internet Time: the BMT (UTC+1, no DST) day split into 1000 beats of
// 86.4s. Ticks are per-minute, so the value is exact at each tick and lags by
// up to one beat before the next — a second-resolution tick isn't worth the
// battery.
int compute_beats(time_t utc) {
  int bmt_seconds = (int)((utc + 3600) % 86400);
  return (bmt_seconds * 1000) / 86400;
}

static bool is_leap_year(int year) {
  return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

// sin_lookup only interpolates below ~45°; above it, it returns raw table
// steps (~0.35°). Up there the sine is derived from the interpolated range.
static int32_t sin_fine(int32_t angle) {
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

static int32_t cos_fine(int32_t angle) {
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

// 53 when Jan 1 is Thursday — or Wednesday in a leap year — (wday: Sunday = 0).
static int iso_week_count(int year, int jan1_wday) {
  if (jan1_wday == 4) return 53;
  if (is_leap_year(year) && jan1_wday == 3) return 53;
  return 52;
}

// ISO 8601 week number (Monday-start; W1 holds the year's first Thursday) —
// newlib's strftime has no %V, so it's computed. Arguments come straight from
// struct tm: yday 0-based, wday Sunday = 0, year the full year. The boundary
// cases are the definition working as specced: early January can read W52/W53
// (of the previous year), late December W01 (of the next).
int iso_week_number(int year, int yday, int wday) {
  int iso_wday = ((wday + 6) % 7) + 1;  // Monday = 1 .. Sunday = 7
  int week = (yday + 11 - iso_wday) / 7;
  int jan1_wday = (((wday - yday) % 7) + 7) % 7;
  if (week < 1) {
    // Step Jan 1 back over the previous year to learn its own Jan 1 weekday.
    int prev_jan1 = (((jan1_wday - (is_leap_year(year - 1) ? 2 : 1)) % 7) + 7) % 7;
    return iso_week_count(year - 1, prev_jan1);
  }
  if (week > iso_week_count(year, jan1_wday)) return 1;
  return week;
}

void to_upper_str(char* str) {
  for (int i = 0; str[i]; i++) {
    if (str[i] >= 'a' && str[i] <= 'z') {
      str[i] -= 32;
    }
  }
}

static void ordinal_suffix(int day, char* buf) {
  if (day >= 11 && day <= 13) {
    strcpy(buf, "th");
    return;
  }
  switch (day % 10) {
    case 1:
      strcpy(buf, "st");
      break;
    case 2:
      strcpy(buf, "nd");
      break;
    case 3:
      strcpy(buf, "rd");
      break;
    default:
      strcpy(buf, "th");
      break;
  }
}

// The date itself, without the weekday.
static void format_date_body(int format, int short_format, struct tm* tick_time, char* buffer,
                             int buf_size) {
  switch (format) {
    case DATE_FORMAT_ISO:
      strftime(buffer, buf_size, "%Y-%m-%d", tick_time);
      break;
    case DATE_FORMAT_DOS:
      strftime(buffer, buf_size, "%d-%m-%Y", tick_time);
      break;
    case DATE_FORMAT_TEXT: {
      char month_buf[16];
      char year_buf[8];
      char suffix[3];

      strftime(month_buf, sizeof(month_buf), "%b", tick_time);
      strftime(year_buf, sizeof(year_buf), "%Y", tick_time);
      to_upper_str(month_buf);
      ordinal_suffix(tick_time->tm_mday, suffix);

      snprintf(buffer, buf_size, "%s %d%s, %s", month_buf, tick_time->tm_mday, suffix, year_buf);
      break;
    }
    case DATE_FORMAT_SHORT:
      strftime(buffer, buf_size, short_format == SHORT_DATE_DAY_MONTH ? "%d-%m" : "%m-%d",
               tick_time);
      break;
    default:  // DATE_FORMAT_DAY_MON
      strftime(buffer, buf_size, "%d %b", tick_time);
      to_upper_str(buffer);
      break;
  }
}

// Attaches the weekday where the Day of week setting wants it. Every date the
// face draws goes through here, so the position never depends on the format.
static void format_with_weekday(int dow_position, struct tm* tick_time, const char* body,
                                char* buffer, int buf_size) {
  if (dow_position == DOW_HIDDEN) {
    snprintf(buffer, buf_size, "%s", body);
    return;
  }

  char weekday_buf[8];
  strftime(weekday_buf, sizeof(weekday_buf), "%a", tick_time);
  to_upper_str(weekday_buf);

  if (dow_position == DOW_AFTER) {
    snprintf(buffer, buf_size, "%s %s", body, weekday_buf);
  } else {
    snprintf(buffer, buf_size, "%s %s", weekday_buf, body);
  }
}

void format_date_string(int format, int short_format, int dow_position, struct tm* tick_time,
                        char* buffer, int buf_size) {
  char body[32];
  format_date_body(format, short_format, tick_time, body, sizeof(body));
  format_with_weekday(dow_position, tick_time, body, buffer, buf_size);
}

void format_short_date_string(int short_format, int dow_position, struct tm* tick_time,
                              char* buffer, int buf_size) {
  format_date_string(DATE_FORMAT_SHORT, short_format, dow_position, tick_time, buffer, buf_size);
}

// Kept beside the formatters so the two can't drift apart.
int date_dow_offset(int dow_position, const char* formatted) {
  if (dow_position == DOW_HIDDEN) return -1;
  if (dow_position == DOW_AFTER) {
    int len = strlen(formatted);
    return len >= DOW_LEN ? len - DOW_LEN : -1;
  }
  return 0;
}

void date_strip_dow(int dow_position, const char* formatted, char* out, int out_size) {
  if (out_size <= 0) return;
  int at = date_dow_offset(dow_position, formatted);
  if (at < 0) {
    snprintf(out, out_size, "%s", formatted);
    return;
  }
  // The weekday and its separating space sit together at one end.
  int body_len = (int)strlen(formatted) - (DOW_LEN + 1);
  if (body_len < 0) body_len = 0;
  snprintf(out, out_size, "%.*s", body_len, formatted + (at == 0 ? DOW_LEN + 1 : 0));
}
