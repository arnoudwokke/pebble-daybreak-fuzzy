#pragma once
#include <pebble.h>
#include "data.h"

typedef void (*ComplicationFormatFn)(char* buf, int len, int* percent);
typedef void (*ComplicationDrawFn)(GContext*, GRect, ComplicationDataSource);

// What a complication source *is*, one row per source in complication.c's
// s_complication_specs[]: window title, value formatter, the source whose
// reading backs it (the render gate's snapshot follows this too), and the
// value drawer (in drawing.c). Adding a complication: one row here, a color
// case in status.c if it needs one, and a Clay entry in config.js.
// HealthMetric as a plain int (mock/SDK-proof); -1 = not health-backed.
// Explicit on every spec row: designated-init omission would read as 0, which
// *is* HealthMetricStepCount in the SDK — a forgotten field would silently
// attribute a new source to steps instead of reading as unset.
#define HEALTH_METRIC_NONE (-1)

typedef struct {
  ComplicationDataSource source;
  const char* label;
  ComplicationFormatFn format;  // NULL: format through `backs` (only EMPTY
                                // legitimately has neither)
  ComplicationDataSource backs;
  ComplicationDrawFn draw;  // NULL draws no value (EMPTY)
  int health_metric;
} ComplicationSpec;

const ComplicationSpec* complication_spec(ComplicationDataSource source);

void get_source_data(ComplicationDataSource source, char* val_buf, int val_len, int* percent);
const char* get_source_label(ComplicationDataSource source);
// The title over a window: its source's label, or for a Pebble complication
// the window's own title, else the entry's name.
const char* get_slot_label(int slot);
bool any_slot_backed_by(ComplicationDataSource source);
bool any_slot_monitors_health(int metric);
bool any_slot_shows_health(void);
