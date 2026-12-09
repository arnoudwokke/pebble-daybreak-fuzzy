#include <pebble.h>
#include "complication.h"
#include "drawing.h"  // drawer prototypes the table references

// Per-source value formatters, wired into the registry table below. Each
// receives buf/len pre-cleared by get_source_data.
// Shared helpers (dates) live back in data.c with the state they read.

static void fmt_battery(char* buf, int len) {
  snprintf(buf, len, "%d%%", s_battery_level);
}

static void fmt_steps(char* buf, int len) {
  if (s_step_count == -1) {
    snprintf(buf, len, "--");
  } else if (s_step_count >= 10000) {
    int whole = s_step_count / 1000;
    int tenth = (s_step_count % 1000) / 100;
    snprintf(buf, len, "%d.%dk", whole, tenth);
  } else {
    snprintf(buf, len, "%d", s_step_count);
  }
}

static void fmt_sleep(char* buf, int len) {
  if (s_sleep_seconds == -1) {
    snprintf(buf, len, "--");
  } else {
    int hrs = s_sleep_seconds / 3600;
    int mins = (s_sleep_seconds % 3600) / 60;
    snprintf(buf, len, "%dh %dm", hrs, mins);
  }
}

static void fmt_heart_rate(char* buf, int len) {
  if (s_heart_rate > 0) {
    snprintf(buf, len, "%d", s_heart_rate);
  } else {
    snprintf(buf, len, "--");
  }
}

static void fmt_date(char* buf, int len) {
  snprintf(buf, len, "%d", s_date_day);
}

static void fmt_short_date(char* buf, int len) {
  snprintf(buf, len, "%s", s_short_date_display);
}

static void fmt_bluetooth(char* buf, int len) {
  // A Turbo Vision checkbox: ticked while the phone is there.
  snprintf(buf, len, "%s", s_connected ? "[x]" : "[ ]");
}

static void fmt_quiet_time(char* buf, int len) {
  snprintf(buf, len, "%s", s_quiet_time_active ? "[z]" : "[ ]");
}

static void fmt_active_minutes(char* buf, int len) {
  // No data reads like steps and sleep: "--", never a fake "0m".
  if (s_active_minutes == -1) {
    snprintf(buf, len, "--");
    return;
  }
  snprintf(buf, len, "%dm", s_active_minutes);
}

static void fmt_beats(char* buf, int len) {
  snprintf(buf, len, "@%03d", s_beats);
}

static void fmt_week_number(char* buf, int len) {
  snprintf(buf, len, "W%02d", s_week_number);
}

static void fmt_plugin(int n, char* buf, int len) {
  const PluginReading* reading = &s_plugin[n];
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

#define FMT_PLUGIN(n)                              \
  static void fmt_plugin_##n(char* buf, int len) { \
    fmt_plugin(n - 1, buf, len);                   \
  }
FMT_PLUGIN(1)
FMT_PLUGIN(2)
FMT_PLUGIN(3)
FMT_PLUGIN(4)
FMT_PLUGIN(5)

// The registry, rows ordered by enum value (retired ids are documented in
// data.h's enum). A NULL format means "read through the `backs` source".
static const ComplicationSpec s_complication_specs[] = {
    {.source = DATA_SOURCE_BATTERY,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "BATT",
     .format = fmt_battery,
     .backs = DATA_SOURCE_BATTERY,
     .draw = draw_value_complication},
    {.source = DATA_SOURCE_STEPS,
     .health_metric = HealthMetricStepCount,
     .label = "STEP",
     .format = fmt_steps,
     .backs = DATA_SOURCE_STEPS,
     .draw = draw_value_complication},
    {.source = DATA_SOURCE_SLEEP,
     .health_metric = HealthMetricSleepSeconds,
     .label = "SLEEP",
     .format = fmt_sleep,
     .backs = DATA_SOURCE_SLEEP,
     .draw = draw_value_complication},
    {.source = DATA_SOURCE_HEART_RATE,
     .health_metric = HealthMetricHeartRateBPM,
     .label = "BPM",
     .format = fmt_heart_rate,
     .backs = DATA_SOURCE_HEART_RATE,
     .draw = draw_value_complication},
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
     .draw = draw_status_square_complication},
    {.source = DATA_SOURCE_ACTIVE_MINUTES,
     .health_metric = HealthMetricActiveSeconds,
     .label = "ACTV",
     .format = fmt_active_minutes,
     .backs = DATA_SOURCE_ACTIVE_MINUTES,
     .draw = draw_value_complication},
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
    {.source = DATA_SOURCE_QUIET_TIME,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "QT",
     .format = fmt_quiet_time,
     .backs = DATA_SOURCE_QUIET_TIME,
     .draw = draw_status_square_complication},
    {.source = DATA_SOURCE_WEEK_NUMBER,
     .health_metric = HEALTH_METRIC_NONE,
     .label = "WEEK",
     .format = fmt_week_number,
     .backs = DATA_SOURCE_WEEK_NUMBER,
     .draw = draw_plain_complication},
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

void get_source_data(ComplicationDataSource source, char* val_buf, int val_len) {
  val_buf[0] = '\0';

  const ComplicationSpec* spec = complication_spec(source);
  if (!spec) return;
  ComplicationFormatFn format = spec->format;
  if (!format) {
    // An unresolvable `backs` reads as no data.
    const ComplicationSpec* backing = complication_spec(spec->backs);
    if (backing) format = backing->format;
  }
  if (format) format(val_buf, val_len);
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
