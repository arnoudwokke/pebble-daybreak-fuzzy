#include <pebble.h>
#include "theme.h"

const WatchTheme* s_active_theme = NULL;

// Grey on black, as DOS-era Turbo Vision drew a panel in shadow. Three grey
// tiers (55 chrome, AA titles, FF values) keep the hierarchy intact.
const WatchTheme s_theme_console = {.center_bg = GColorBlack,
                                    .frame = GColorDarkGray,
                                    .text_primary = GColorWhite,
                                    .text_secondary = GColorLightGray,
                                    .mark = GColorIcterine,
                                    .status_ink = GColorBlack,
                                    .status_green = GColorScreaminGreen,
                                    .status_yellow = GColorIcterine,
                                    .status_red = GColorSunsetOrange};

// The Turbo Vision dialog box — text attribute 0x70, black on light grey, the
// palette NC used for its own menus. On a light ground everything drawn as text
// has to be a low-intensity color to stay legible, brown standing in as the
// palette's dark yellow (CGA has none), and status_ink flips to white to clear
// those fills.
// Turbo Vision highlighted hotkeys with 0x7E, yellow on grey — too faint to
// read on a watch, so the mark takes the dark red instead.
const WatchTheme s_theme_turbo = {.center_bg = GColorLightGray,
                                  .frame = GColorDarkGray,
                                  .text_primary = GColorBlack,
                                  .text_secondary = GColorDarkGray,
                                  .mark = GColorDarkCandyAppleRed,
                                  .status_ink = GColorWhite,
                                  .status_green = GColorIslamicGreen,
                                  .status_yellow = GColorWindsorTan,
                                  .status_red = GColorDarkCandyAppleRed};

const WatchTheme* determine_theme(int theme_setting) {
  switch (theme_setting) {
    case THEME_SETTING_TURBO:
      return &s_theme_turbo;
    default:  // anything unrecognized, a stale 0 included, falls back to Console
      return &s_theme_console;
  }
}

int pick_theme_setting(int day_setting, int night_setting, bool located, int elevation) {
  if (night_setting != 0 && located && elevation < SUNSET_ELEVATION) return night_setting;
  return day_setting;
}

// Palette selection only — main.c repaints the window background itself;
// a theme module has no business touching the window.
void apply_theme(void) {
  s_active_theme = determine_theme(pick_theme_setting(s_settings_theme, s_settings_night_theme,
                                                      location_known(), s_solar_elevation));
}
