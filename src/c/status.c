#include <pebble.h>
#include "status.h"
#include "data.h"
#include "theme.h"

// Only the battery has one: on the charger it says so in green, level
// notwithstanding; off it, quiet while healthy, speaking only once it wants a
// charger.
GColor get_source_color(ComplicationDataSource source) {
  if (source != DATA_SOURCE_BATTERY) return s_active_theme->text_primary;
  if (s_battery_charging) return s_active_theme->status_green;
  if (s_battery_level > BATTERY_LOW_PCT) return s_active_theme->text_primary;
  if (s_battery_level > BATTERY_CRIT_PCT) return s_active_theme->status_yellow;
  return s_active_theme->status_red;
}

bool source_needs_attention(ComplicationDataSource source) {
  return !gcolor_equal(get_source_color(source), s_active_theme->text_primary);
}
