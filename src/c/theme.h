#pragma once
#include <pebble.h>
#include "data.h"

typedef struct {
  GColor center_bg;
  GColor frame;  // the panel's frame, minor ticks, the BT and QT squares
  GColor text_primary;
  GColor text_secondary;
  GColor mark;  // the accent: trailing units, the date's weekday, the beats "@", Quiet Time
  GColor status_green;
  GColor status_yellow;
  GColor status_red;
} WatchTheme;

extern const WatchTheme* s_active_theme;

// The themes keep to the canonical CGA/EGA 16.
extern const WatchTheme s_theme_ink;    // grey on black
extern const WatchTheme s_theme_paper;  // black on white

// The theme setting's values, equal to the option values of the theme select in
// src/pkjs/config.js; the night theme's 0 is off. Anything else falls back to
// Ink.
enum {
  THEME_SETTING_INK = 1,
  THEME_SETTING_PAPER = 2,
};
const WatchTheme* determine_theme(int theme_setting);

// The theme setting to show: the night one (0 = off) from sunset to sunrise at
// a known location, the day one otherwise.
int pick_theme_setting(int day_setting, int night_setting, bool located, int elevation);
void apply_theme(void);

// Which reading earns which status color lives over in status.c/h.
