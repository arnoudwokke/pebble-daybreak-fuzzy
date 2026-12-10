#pragma once
#include <pebble.h>
#include "ring.h"

// The panel's layout inside the ring (ring.h), from the mockups (mockup.py):
// three windows across the top and three across the bottom, the clock and
// the date between them, with even gaps. Tuned to emery's 200x228, flint's
// 144x168 and gabbro's round 260x260.

#define SCREEN_W PBL_DISPLAY_WIDTH
#define SCREEN_H PBL_DISPLAY_HEIGHT

#if defined(PBL_PLATFORM_FLINT)
// A window: its title, then its value 13px lower, in the columns 11, 52 and
// 93 (middles 31, 72 and 113).
#define WINDOW_W 40
#define WINDOW_H 30
#define WINDOW_VALUE_DY 13
#define TOP_ROW_Y 16
#define BOTTOM_ROW_Y 120
#define LEFT_X 11
#define MIDDLE_X 52
#define RIGHT_X 93
#define TOP_MIDDLE_Y TOP_ROW_Y
#define BOTTOM_MIDDLE_Y BOTTOM_ROW_Y

// The BT and QT squares: 10px, their top level with the values' ink.
#define STATUS_SQUARE 10
#define STATUS_SQUARE_DY 18

// The clock's and the date's draw origins, both centred on x = 72.
#define FACE_CENTER_X 72
#define CLOCK_Y 48
#define DATE_Y 92
#elif defined(PBL_PLATFORM_GABBRO)
// emery's panel, centred: 30px right and 16px down. Then its middle windows
// 10px further out and the side ones 4px further in, so the rows bow a little
// with the circle.
#define WINDOW_W 54
#define WINDOW_H 34
#define WINDOW_VALUE_DY 12
#define TOP_ROW_Y 51
#define TOP_MIDDLE_Y 37
#define BOTTOM_ROW_Y 174
#define BOTTOM_MIDDLE_Y 188
#define LEFT_X 49
#define MIDDLE_X 103
#define RIGHT_X 157

#define STATUS_SQUARE 12
#define STATUS_SQUARE_DY 19

// The clock's and the date's draw origins, both centred on x = 130. The
// clock is LECO 60, its ink 42px tall from y = 97.
#define FACE_CENTER_X 130
#define CLOCK_Y 79
#define DATE_Y 141
#else
// A window: its title, then its value 12px lower, in the columns 19, 73 and
// 127 (middles 46, 100 and 154).
#define WINDOW_W 54
#define WINDOW_H 34
#define WINDOW_VALUE_DY 12
#define TOP_ROW_Y 31
#define BOTTOM_ROW_Y 162
#define LEFT_X 19
#define MIDDLE_X 73
#define RIGHT_X 127
#define TOP_MIDDLE_Y TOP_ROW_Y
#define BOTTOM_MIDDLE_Y BOTTOM_ROW_Y

// The BT and QT squares: 12px, their top level with the values' ink.
#define STATUS_SQUARE 12
#define STATUS_SQUARE_DY 19

// The clock's ink top and the date's draw origin, both centred on x = 100.
#define FACE_CENTER_X 100
#define CLOCK_INK_Y 82
#define DATE_Y 121
#endif

// The windows, in initializer form (nested braces): they feed
// s_complication_slots' static initializer in data.c, where the GRect() cast
// form is not constant.
#define SLOT_RECT_TOP_LEFT \
  {                        \
    {LEFT_X, TOP_ROW_Y}, { \
      WINDOW_W, WINDOW_H   \
    }                      \
  }
#define SLOT_RECT_TOP_MIDDLE    \
  {                             \
    {MIDDLE_X, TOP_MIDDLE_Y}, { \
      WINDOW_W, WINDOW_H        \
    }                           \
  }
#define SLOT_RECT_TOP_RIGHT \
  {                         \
    {RIGHT_X, TOP_ROW_Y}, { \
      WINDOW_W, WINDOW_H    \
    }                       \
  }
#define SLOT_RECT_BOTTOM_LEFT \
  {                           \
    {LEFT_X, BOTTOM_ROW_Y}, { \
      WINDOW_W, WINDOW_H      \
    }                         \
  }
#define SLOT_RECT_BOTTOM_MIDDLE    \
  {                                \
    {MIDDLE_X, BOTTOM_MIDDLE_Y}, { \
      WINDOW_W, WINDOW_H           \
    }                              \
  }
#define SLOT_RECT_BOTTOM_RIGHT \
  {                            \
    {RIGHT_X, BOTTOM_ROW_Y}, { \
      WINDOW_W, WINDOW_H       \
    }                          \
  }
