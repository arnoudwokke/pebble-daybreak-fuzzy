#include <pebble.h>
#include "theme.h"

const WatchTheme* s_active_theme = NULL;

const WatchTheme s_theme_ink = {.center_bg = GColorBlack, .ink = GColorWhite};
const WatchTheme s_theme_paper = {.center_bg = GColorWhite, .ink = GColorBlack};

const WatchTheme* determine_theme(int theme_setting) {
  switch (theme_setting) {
    case THEME_SETTING_PAPER:
      return &s_theme_paper;
    default:  // anything unrecognized, a stale 0 included, falls back to Ink
      return &s_theme_ink;
  }
}

int pick_theme_setting(int day_setting, int night_setting, bool located, int elevation) {
  if (night_setting != 0 && located && elevation < SUNSET_ELEVATION) return night_setting;
  return day_setting;
}

// Palette selection only: main.c repaints the window background itself.
void apply_theme(void) {
  s_active_theme = determine_theme(pick_theme_setting(s_settings_theme, s_settings_night_theme,
                                                      location_known(), s_solar_elevation));
}
