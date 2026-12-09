#include <pebble.h>
#include "theme.h"

const WatchTheme* s_active_theme = NULL;

#if defined(PBL_COLOR)
// Ink: grey on black, as DOS-era Turbo Vision drew a panel in shadow. Three grey
// tiers (55 chrome, AA titles, FF values) keep the hierarchy intact.
const WatchTheme s_theme_ink = {.center_bg = GColorBlack,
                                .frame = GColorDarkGray,
                                .text_primary = GColorWhite,
                                .text_secondary = GColorLightGray,
                                .mark = GColorIcterine,
                                .status_green = GColorScreaminGreen,
                                .status_yellow = GColorIcterine,
                                .status_red = GColorSunsetOrange};

// Paper: black on white, the frame a step lighter. On a light ground everything drawn
// as text has to be a low-intensity color to stay legible, brown standing in as
// the palette's dark yellow (CGA has none). The mark is the dark red. Titles in
// Gothic 14 are thin, so they are black too; their size sets them apart from
// the values.
const WatchTheme s_theme_paper = {.center_bg = GColorWhite,
                                  .frame = GColorLightGray,
                                  .text_primary = GColorBlack,
                                  .text_secondary = GColorBlack,
                                  .mark = GColorDarkCandyAppleRed,
                                  .status_green = GColorIslamicGreen,
                                  .status_yellow = GColorWindsorTan,
                                  .status_red = GColorDarkCandyAppleRed};
#else
// A black-and-white screen draws grey as a checkerboard, which text can't be
// read in, and every other colour as black or white. So each theme is its two
// colours, with the frame in the ink.
const WatchTheme s_theme_ink = {.center_bg = GColorBlack,
                                .frame = GColorWhite,
                                .text_primary = GColorWhite,
                                .text_secondary = GColorWhite,
                                .mark = GColorWhite,
                                .status_green = GColorWhite,
                                .status_yellow = GColorWhite,
                                .status_red = GColorWhite};

const WatchTheme s_theme_paper = {.center_bg = GColorWhite,
                                  .frame = GColorBlack,
                                  .text_primary = GColorBlack,
                                  .text_secondary = GColorBlack,
                                  .mark = GColorBlack,
                                  .status_green = GColorBlack,
                                  .status_yellow = GColorBlack,
                                  .status_red = GColorBlack};
#endif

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

// Palette selection only — main.c repaints the window background itself;
// a theme module has no business touching the window.
void apply_theme(void) {
  s_active_theme = determine_theme(pick_theme_setting(s_settings_theme, s_settings_night_theme,
                                                      location_known(), s_solar_elevation));
}
