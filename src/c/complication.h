#pragma once
#include <pebble.h>
#include "data.h"

typedef void (*ComplicationFormatFn)(char* buf, int len);
typedef void (*ComplicationDrawFn)(GContext*, GRect, ComplicationDataSource);

// What a complication source *is*, one row per source in complication.c's
// s_complication_specs[]: window title, value formatter and value drawer (in
// drawing.c). Adding a complication: one row here, a color
// case in status.c if it needs one, and a Clay entry in config.js.
// HealthMetric as a plain int (mock/SDK-proof); -1 = not health-backed.
// Explicit on every spec row: designated-init omission would read as 0, which
// *is* HealthMetricStepCount in the SDK — a forgotten field would silently
// attribute a new source to steps instead of reading as unset.
#define HEALTH_METRIC_NONE (-1)

typedef struct {
  ComplicationDataSource source;
  const char* label;
  ComplicationFormatFn format;  // NULL: no text (EMPTY, BT and QT)
  ComplicationDrawFn draw;      // NULL draws no value (EMPTY)
  int health_metric;
} ComplicationSpec;

const ComplicationSpec* complication_spec(ComplicationDataSource source);

void get_source_data(ComplicationDataSource source, char* val_buf, int val_len);
const char* get_source_label(ComplicationDataSource source);
// The title over a window: the window's own title if it has one, else its
// source's label (for a Pebble complication, the entry's name).
const char* get_slot_label(int slot);
bool any_slot_shows(ComplicationDataSource source);
bool any_slot_monitors_health(int metric);
bool any_slot_shows_health(void);
