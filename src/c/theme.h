#pragma once
#include <pebble.h>
#include "data.h"

typedef struct {
  GColor center_bg;
  GColor frame;  // ASCII window borders and corner crosses
  GColor text_primary;
  GColor text_secondary;
  GColor mark;        // shortkey hints in the NC menu idiom: trailing units, the
                      // cond word, the date weekday, the beats "@", the bpm heart
  GColor status_ink;  // text drawn on top of a status-colored fill
  GColor status_green;
  GColor status_yellow;
  GColor status_red;
} WatchTheme;

extern const WatchTheme* s_active_theme;

// The themes keep to the canonical CGA/EGA 16.
extern const WatchTheme s_theme_console;  // grey on black
extern const WatchTheme s_theme_turbo;    // the Turbo Vision dialog box

// The theme setting's values, equal to the option values of the theme select in
// src/pkjs/config.js. Anything else falls back to Console. 2 (Norton),
// 4 (Navigator) and 6 (Amber) are retired.
enum {
  THEME_SETTING_TURBO = 1,
  THEME_SETTING_CONSOLE = 3,
};
const WatchTheme* determine_theme(int theme_setting);

// Below this solar elevation (hundredths of a degree, -0.833: the geometric
// horizon plus refraction and the sun's radius) it is night.
#define SUNSET_ELEVATION (-83)

// The theme setting to show: the night one (0 = off) from sunset to sunrise at
// a known location, the day one otherwise.
int pick_theme_setting(int day_setting, int night_setting, bool located, int elevation);
void apply_theme(void);

// Which reading earns which status color lives over in status.c/h.
