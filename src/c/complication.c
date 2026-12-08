#include <pebble.h>
#include "complication.h"
#include "drawing.h"  // drawer prototypes the table references

// Per-source value formatters, wired into the registry table below. Each
// receives buf/len pre-cleared and percent pre-zeroed by get_source_data.
// Shared helpers (dates) live back in data.c with the state they read.

static void fmt_battery(char* buf, int len, int* percent) {
  snprintf(buf, len, "%d%%", s_battery_level);
  if (percent) *percent = s_battery_level;
}

static void fmt_steps(char* buf, int len, int* percent) {
  if (s_step_count == -1) {
    snprintf(buf, len, "--");
  } else if (s_step_count >= 10000) {
    int whole = s_step_count / 1000;
    int tenth = (s_step_count % 1000) / 100;
    snprintf(buf, len, "%d.%dk", whole, tenth);
  } else {
    snprintf(buf, len, "%d", s_step_count);
  }
  if (percent) {
    // True progress, deliberately not clamped to 100: beating the goal is
    // worth seeing. Consumers clamp for their own needs — a progress bar
    // can only fill to its end, but the reading beside it keeps counting.
    *percent = s_step_count > 0 ? (s_step_count * 100) / STEP_GOAL : 0;
  }
}

static void fmt_sleep(char* buf, int len, int* percent) {
  if (s_sleep_seconds == -1) {
    snprintf(buf, len, "--");
  } else {
    int hrs = s_sleep_seconds / 3600;
    int mins = (s_sleep_seconds % 3600) / 60;
    snprintf(buf, len, "%dh %dm", hrs, mins);
  }
  if (percent) {
    *percent = s_sleep_seconds > 0 ? (s_sleep_seconds * 100) / SLEEP_GOAL_S : 0;
    if (*percent > 100) *percent = 100;
  }
}

static void fmt_heart_rate(char* buf, int len, int* percent) {
  (void)percent;
  if (s_heart_rate > 0) {
    snprintf(buf, len, "%d", s_heart_rate);
  } else {
    snprintf(buf, len, "--");
  }
}

static void fmt_date(char* buf, int len, int* percent) {
  (void)percent;
  snprintf(buf, len, "%d", s_date_day);
}

static void fmt_short_date(char* buf, int len, int* percent) {
  (void)percent;
  snprintf(buf, len, "%s", s_short_date_display);
}

static void fmt_full_date(char* buf, int len, int* percent) {
  (void)percent;
  snprintf(buf, len, "%s", s_date_display);
}

static void fmt_bluetooth(char* buf, int len, int* percent) {
  // A Turbo Vision checkbox: ticked while the phone is there.
  snprintf(buf, len, "%s", s_connected ? "[x]" : "[ ]");
  if (percent) *percent = s_connected ? 100 : 0;
}

static void fmt_bt_qt(char* buf, int len, int* percent) {
  // Turbo Vision checkboxes: ticked while the state holds — `x` for the
  // phone connection (which alone moves the band, per the BT precedent),
  // `z` for Quiet Time.
  snprintf(buf, len, "[%s][%s]", s_connected ? "x" : " ", s_quiet_time_active ? "z" : " ");
  if (percent) *percent = s_connected ? 100 : 0;
}

static void fmt_quiet_time(char* buf, int len, int* percent) {
  snprintf(buf, len, "%s", s_quiet_time_active ? "[z]" : "[ ]");
  if (percent) *percent = s_quiet_time_active ? 100 : 0;
}

static void fmt_active_minutes(char* buf, int len, int* percent) {
  // No data reads like steps and sleep: "--", never a fake "0m".
  if (s_active_minutes == -1) {
    snprintf(buf, len, "--");
    if (percent) *percent = 0;
    return;
  }
  snprintf(buf, len, "%dm", s_active_minutes);
  if (percent) {
    *percent = (s_active_minutes * 100) / ACTIVE_MINUTES_GOAL;
    if (*percent > 100) *percent = 100;
  }
}

static void fmt_beats(char* buf, int len, int* percent) {
  (void)percent;
  snprintf(buf, len, "@%03d", s_beats);
}

static void format_hour_angle(char* buf, int len) {
  if (s_solar_hour_angle == 0) {
    snprintf(buf, len, "0\xC2\xB0");
  } else {
    snprintf(buf, len, "%+d\xC2\xB0", s_solar_hour_angle);
  }
}

// The arrow follows the unrounded sign: just below the horizon reads ↓0°.
static void format_elevation(char* buf, int len) {
  snprintf(buf, len, "%s%d\xC2\xB0", s_solar_elevation < 0 ? "\xE2\x86\x93" : "\xE2\x86\x91",
           (abs(s_solar_elevation) + 50) / 100);
}

static void fmt_solar_hour_angle(char* buf, int len, int* percent) {
  (void)percent;
  if (s_longitude == LONGITUDE_NONE) {
    snprintf(buf, len, "--");
  } else {
    format_hour_angle(buf, len);
  }
}

static void fmt_solar_elevation(char* buf, int len, int* percent) {
  (void)percent;
  if (s_longitude == LONGITUDE_NONE || s_latitude == LATITUDE_NONE) {
    snprintf(buf, len, "--");
  } else {
    format_elevation(buf, len);
  }
}

static void fmt_solar_position(char* buf, int len, int* percent) {
  (void)percent;
  if (s_longitude == LONGITUDE_NONE || s_latitude == LATITUDE_NONE) {
    snprintf(buf, len, "--");
    return;
  }
  format_hour_angle(buf, len);
  int used = strlen(buf);
  if (used + 1 < len) {
    buf[used] = ' ';
    format_elevation(buf + used + 1, len - used - 1);
  }
}

static void fmt_week_number(char* buf, int len, int* percent) {
  (void)percent;
  snprintf(buf, len, "W%02d", s_week_number);
}

// Where the number sits in its range, 0-100, or -1 without one.
static int plugin_fill(const PluginReading* reading) {
  if (reading->state != PLUGIN_STATE_NONE || !reading->has_range) return -1;
  int64_t fill = ((int64_t)reading->value - reading->min) * 100 / (reading->max - reading->min);
  return fill < 0 ? 0 : fill > 100 ? 100 : (int)fill;
}

static void fmt_plugin(int n, char* buf, int len, int* percent) {
  const PluginReading* reading = &s_plugin[n];
  if (percent) *percent = plugin_fill(reading);
  if (reading->state != PLUGIN_STATE_NONE) {
    snprintf(buf, len, "%s", reading->state ? "[x]" : "[ ]");
  } else if (reading->text[0]) {
    snprintf(buf, len, "%s", reading->text);
  } else if (reading->has_value) {
    int32_t v = reading->value;
    snprintf(buf, len, "%ld%s", (long)((v < 0 ? v - 50 : v + 50) / 100), reading->unit);
  } else if (reading->time > 0) {
    time_t at = reading->time;
    strftime(buf, len, clock_is_24h_style() ? "%H:%M" : "%I:%M", localtime(&at));
    if (!clock_is_24h_style() && buf[0] == '0') memmove(buf, buf + 1, strlen(buf));
  } else {
    snprintf(buf, len, "--");
  }
}

#define FMT_PLUGIN(n)                                            \
  static void fmt_plugin_##n(char* buf, int len, int* percent) { \
    fmt_plugin(n - 1, buf, len, percent);                        \
  }
FMT_PLUGIN(1)
FMT_PLUGIN(2)
FMT_PLUGIN(3)
FMT_PLUGIN(4)
FMT_PLUGIN(5)

// The registry, rows ordered by enum value (retired ids are documented in
// data.h's enum). A NULL format means "read through the `backs` source":
// the two progress bars mirror their plain counterpart's reading so the
// render gate's per-slot snapshot hears their changes. A "" label marks a
// frame-stub window — its captions come from the FRAME_* renderer in
// drawing.c, not the title slot.
static const ComplicationSpec s_complication_specs[] = {
    {.source = DATA_SOURCE_BATTERY,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "BATT",
     .format = fmt_battery,
     .backs = DATA_SOURCE_BATTERY,
     .draw = draw_battery_complication},
    {.source = DATA_SOURCE_STEPS,
     .health_metric = HealthMetricStepCount,
     .label = "STEP",
     .format = fmt_steps,
     .backs = DATA_SOURCE_STEPS,
     .draw = draw_shortkey_complication},
    {.source = DATA_SOURCE_SLEEP,
     .health_metric = HealthMetricSleepSeconds,
     .label = "SLEEP",
     .format = fmt_sleep,
     .backs = DATA_SOURCE_SLEEP,
     .draw = draw_shortkey_complication},
    {.source = DATA_SOURCE_HEART_RATE,
     .health_metric = HealthMetricHeartRateBPM,
     .label = "BPM",
     .format = fmt_heart_rate,
     .backs = DATA_SOURCE_HEART_RATE,
     .draw = draw_heart_rate_complication},
    {.source = DATA_SOURCE_DATE,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "DATE",
     .format = fmt_date,
     .backs = DATA_SOURCE_DATE,
     .draw = draw_plain_complication},
    {.source = DATA_SOURCE_BLUETOOTH,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "BT",
     .format = fmt_bluetooth,
     .backs = DATA_SOURCE_BLUETOOTH,
     .draw = draw_plain_complication},
    {.source = DATA_SOURCE_ACTIVE_MINUTES,
     .health_metric = HealthMetricActiveSeconds,
     .label = "ACTV",
     .format = fmt_active_minutes,
     .backs = DATA_SOURCE_ACTIVE_MINUTES,
     .draw = draw_shortkey_complication},
    {.source = DATA_SOURCE_EMPTY,
     .label = "",
     .backs = DATA_SOURCE_EMPTY,
     .health_metric = HEALTH_METRIC_NONE},
    {.source = DATA_SOURCE_BEATS,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "BEAT",
     .format = fmt_beats,
     .backs = DATA_SOURCE_BEATS,
     .draw = draw_beats_complication},
    {.source = DATA_SOURCE_SHORT_DATE,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "DATE",
     .format = fmt_short_date,
     .backs = DATA_SOURCE_SHORT_DATE,
     .draw = draw_short_date_complication},
    {.source = DATA_SOURCE_FULL_DATE,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "DATE",
     .format = fmt_full_date,
     .backs = DATA_SOURCE_FULL_DATE,
     .draw = draw_full_date_complication},
    {.source = DATA_SOURCE_STEPS_BAR,
     .health_metric = HealthMetricStepCount,
     .label = "STEP",
     .backs = DATA_SOURCE_STEPS,
     .draw = draw_steps_bar_complication},
    {.source = DATA_SOURCE_BATTERY_BAR,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "BATT",
     .backs = DATA_SOURCE_BATTERY,
     .draw = draw_battery_bar_complication},
    {.source = DATA_SOURCE_QUIET_TIME,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "QT",
     .format = fmt_quiet_time,
     .backs = DATA_SOURCE_QUIET_TIME,
     .draw = draw_plain_complication},
    // One window covers both phone states.
    {.source = DATA_SOURCE_BT_QT,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "BT/QT",
     .format = fmt_bt_qt,
     .backs = DATA_SOURCE_BT_QT,
     .draw = draw_bt_qt_complication,
     .frame = FRAME_BT_QT},
    {.source = DATA_SOURCE_WEEK_NUMBER,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "WEEK",
     .format = fmt_week_number,
     .backs = DATA_SOURCE_WEEK_NUMBER,
     .draw = draw_plain_complication},
    {.source = DATA_SOURCE_SOLAR_HOUR_ANGLE,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "SUN",
     .format = fmt_solar_hour_angle,
     .backs = DATA_SOURCE_SOLAR_HOUR_ANGLE,
     .draw = draw_solar_complication},
    {.source = DATA_SOURCE_SOLAR_ELEVATION,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "SUN",
     .format = fmt_solar_elevation,
     .backs = DATA_SOURCE_SOLAR_ELEVATION,
     .draw = draw_solar_complication},
    {.source = DATA_SOURCE_SOLAR_POSITION,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "SUN",
     .format = fmt_solar_position,
     .backs = DATA_SOURCE_SOLAR_POSITION,
     .draw = draw_solar_complication},
    // Titled per window by get_slot_label, not by the spec.
    {.source = DATA_SOURCE_PLUGIN_1,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "",
     .format = fmt_plugin_1,
     .backs = DATA_SOURCE_PLUGIN_1,
     .draw = draw_plugin_complication},
    {.source = DATA_SOURCE_PLUGIN_2,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "",
     .format = fmt_plugin_2,
     .backs = DATA_SOURCE_PLUGIN_2,
     .draw = draw_plugin_complication},
    {.source = DATA_SOURCE_PLUGIN_3,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "",
     .format = fmt_plugin_3,
     .backs = DATA_SOURCE_PLUGIN_3,
     .draw = draw_plugin_complication},
    {.source = DATA_SOURCE_PLUGIN_4,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "",
     .format = fmt_plugin_4,
     .backs = DATA_SOURCE_PLUGIN_4,
     .draw = draw_plugin_complication},
    {.source = DATA_SOURCE_PLUGIN_5,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "",
     .format = fmt_plugin_5,
     .backs = DATA_SOURCE_PLUGIN_5,
     .draw = draw_plugin_complication},
};

const ComplicationSpec* complication_spec(ComplicationDataSource source) {
  for (size_t i = 0; i < sizeof(s_complication_specs) / sizeof(s_complication_specs[0]); i++) {
    if (s_complication_specs[i].source == source) return &s_complication_specs[i];
  }
  return NULL;
}

const char* get_source_label(ComplicationDataSource source) {
  const ComplicationSpec* spec = complication_spec(source);
  return spec ? spec->label : "";
}

const char* get_slot_label(int slot) {
  ComplicationDataSource source = s_complication_slots[slot].source;
  int n = plugin_index(source);
  if (n < 0) return get_source_label(source);
  return s_slot_label[slot][0] ? s_slot_label[slot] : s_plugin[n].label;
}

void get_source_data(ComplicationDataSource source, char* val_buf, int val_len, int* percent) {
  if (percent) *percent = 0;
  val_buf[0] = '\0';

  const ComplicationSpec* spec = complication_spec(source);
  if (!spec) return;
  ComplicationFormatFn format = spec->format;
  if (!format) {
    // An unresolvable `backs` reads as no data.
    const ComplicationSpec* backing = complication_spec(spec->backs);
    if (backing) format = backing->format;
  }
  if (format) format(val_buf, val_len, percent);
}

bool any_slot_backed_by(ComplicationDataSource source) {
  for (int i = 0; i < NUM_SLOTS; i++) {
    const ComplicationSpec* spec = complication_spec(s_complication_slots[i].source);
    if (spec && spec->backs == source) return true;
  }
  return false;
}

bool any_slot_monitors_health(int metric) {
  for (int i = 0; i < NUM_SLOTS; i++) {
    const ComplicationSpec* spec = complication_spec(s_complication_slots[i].source);
    if (spec && spec->health_metric == metric) return true;
  }
  return false;
}

bool any_slot_shows_health(void) {
  for (int i = 0; i < NUM_SLOTS; i++) {
    const ComplicationSpec* spec = complication_spec(s_complication_slots[i].source);
    if (spec && spec->health_metric != HEALTH_METRIC_NONE) return true;
  }
  return false;
}
