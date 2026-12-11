#pragma once
#include <pebble.h>
#include "data.h"

// The Pebble 2 Duo's screen is black and white: a theme is its ground and its
// ink, the frame and the words in the ink.
typedef struct {
  GColor center_bg;
  GColor ink;
} WatchTheme;

extern const WatchTheme* s_active_theme;

extern const WatchTheme s_theme_ink;    // white on black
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
