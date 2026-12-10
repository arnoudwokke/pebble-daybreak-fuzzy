#pragma once
#include <pebble.h>
#include "ring.h"

// The panel's layout inside the ring (ring.h), from the mockups (mockup.py):
// three windows across the top and three across the bottom, the clock and
// the date between them, with even gaps. Tuned to emery's 200x228.

// The framebuffer in pixels (one byte each, GColor8).
#define SCREEN_W PBL_DISPLAY_WIDTH
#define SCREEN_H PBL_DISPLAY_HEIGHT

// A window: its title, then its value 12px lower. The columns' middles are
// at 46, 100 and 154. Initializer form (nested braces): they feed
// s_complication_slots' static initializer in data.c, where the GRect() cast
// form is not constant.
#define WINDOW_W 54
#define WINDOW_H 34
#define WINDOW_VALUE_DY 12
#define TOP_ROW_Y 31
#define BOTTOM_ROW_Y 162
#define SLOT_RECT_TOP_LEFT \
  {                        \
    {19, TOP_ROW_Y}, {     \
      WINDOW_W, WINDOW_H   \
    }                      \
  }
#define SLOT_RECT_TOP_MIDDLE \
  {                          \
    {73, TOP_ROW_Y}, {       \
      WINDOW_W, WINDOW_H     \
    }                        \
  }
#define SLOT_RECT_TOP_RIGHT \
  {                         \
    {127, TOP_ROW_Y}, {     \
      WINDOW_W, WINDOW_H    \
    }                       \
  }
#define SLOT_RECT_BOTTOM_LEFT \
  {                           \
    {19, BOTTOM_ROW_Y}, {     \
      WINDOW_W, WINDOW_H      \
    }                         \
  }
#define SLOT_RECT_BOTTOM_MIDDLE \
  {                             \
    {73, BOTTOM_ROW_Y}, {       \
      WINDOW_W, WINDOW_H        \
    }                           \
  }
#define SLOT_RECT_BOTTOM_RIGHT \
  {                            \
    {127, BOTTOM_ROW_Y}, {     \
      WINDOW_W, WINDOW_H       \
    }                          \
  }

// The BT and QT squares: 12px, their top level with the values' ink.
#define STATUS_SQUARE 12
#define STATUS_SQUARE_DY 19

// The clock's ink top and the date's draw origin, both centred on x = 100.
#define FACE_CENTER_X 100
#define CLOCK_INK_Y 82
#define DATE_Y 121
