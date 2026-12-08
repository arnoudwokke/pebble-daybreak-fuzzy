#include <pebble.h>
#include "status.h"
#include "data.h"
#include "theme.h"

GColor get_source_color(ComplicationDataSource source) {
  switch (source) {
    case DATA_SOURCE_BATTERY:
    case DATA_SOURCE_BATTERY_BAR:
      // On the charger it says so in green, level notwithstanding; off it,
      // quiet while healthy — the battery only speaks once it wants a
      // charger. Chip and bar share this ladder, so one reading never wears
      // two colors.
      if (s_battery_charging) return s_active_theme->status_green;
      if (s_battery_level > BATTERY_LOW_PCT) return s_active_theme->text_primary;
      if (s_battery_level > BATTERY_CRIT_PCT) return s_active_theme->status_yellow;
      return s_active_theme->status_red;
    // Plain readouts, drawn in the primary text color. Heart rate belongs here,
    // not with the status colors: it has no thresholds to encode, so tinting it
    // only made it look like a warning. Bluetooth and Quiet Time say it with
    // checkbox glyphs, so they need no color either.
    case DATA_SOURCE_STEPS:
    case DATA_SOURCE_ACTIVE_MINUTES:
    case DATA_SOURCE_HEART_RATE:
    case DATA_SOURCE_BLUETOOTH:
    case DATA_SOURCE_BT_QT:
    case DATA_SOURCE_QUIET_TIME:
      return s_active_theme->text_primary;
    default:
      return s_active_theme->text_primary;
  }
}

bool source_needs_attention(ComplicationDataSource source) {
  return !gcolor_equal(get_source_color(source), s_active_theme->text_primary);
}
