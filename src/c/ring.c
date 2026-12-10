#include <pebble.h>
#include "ring.h"

#if !defined(PBL_ROUND)

#define MID (RING_W / 2)
#define PANEL_X1 (RING_SCREEN_W - RING_W)
#define PANEL_Y1 (RING_SCREEN_H - RING_W)

// Five 2px ticks along each inner edge of the frame, evenly spaced: about
// a sixth of the free length between ticks, the rest split between the two
// corners (mockup.py's tick_layout()). On emery 41, 70, 99, 128, 157 across
// and 45, 79, 113, 147, 181 down.
#define IN_LEN(screen) ((screen) - 2 * RING_W - 4)
#define TICK_GAP(screen) ((IN_LEN(screen) - 10 + 3) / 6)
#define TICK_FIRST(screen) (RING_W + 2 + (IN_LEN(screen) - 10 - 4 * TICK_GAP(screen)) / 2)
#define TICK(screen, k) (TICK_FIRST(screen) + (k) * (TICK_GAP(screen) + 2))
#define TICKS(screen) \
  {TICK(screen, 0), TICK(screen, 1), TICK(screen, 2), TICK(screen, 3), TICK(screen, 4)}
const int16_t RING_X_TICKS[5] = TICKS(RING_SCREEN_W);
const int16_t RING_Y_TICKS[5] = TICKS(RING_SCREEN_H);

// Each side's breakpoints along its midline, in half pixels, in drawing
// order: the middle of the corner square, half a tick gap before the first
// tick, the five tick middles, half a gap after the last, the next corner's
// middle. Hours run tick to tick at the side's own spacing; only the hour
// centred on a corner takes up the corner's extra length.
static const int16_t s_breakpoint_min[9] = {0, 30, 60, 120, 180, 240, 300, 330, 360};
#define TICK_MID2(screen, k) (2 * TICK(screen, k) + 2)
#define BREAKPOINTS(screen)                     \
  {2 * MID,                                     \
   TICK_MID2(screen, 0) - TICK_GAP(screen) - 2, \
   TICK_MID2(screen, 0),                        \
   TICK_MID2(screen, 1),                        \
   TICK_MID2(screen, 2),                        \
   TICK_MID2(screen, 3),                        \
   TICK_MID2(screen, 4),                        \
   TICK_MID2(screen, 4) + TICK_GAP(screen) + 2, \
   2 * (screen) - 2 * MID}
static const int16_t s_x_breakpoints[9] = BREAKPOINTS(RING_SCREEN_W);
static const int16_t s_y_breakpoints[9] = BREAKPOINTS(RING_SCREEN_H);

// Breakpoint i of a side, in half pixels; at s_breakpoint_min[i] minutes into
// the side either way, since the minutes are symmetric.
static int breakpoint(RingSide side, int i) {
  switch (side) {
    case RING_TOP:
      return s_x_breakpoints[i];
    case RING_RIGHT:
      return s_y_breakpoints[i];
    case RING_BOTTOM:
      return s_x_breakpoints[8 - i];
    default:
      return s_y_breakpoints[8 - i];
  }
}

RingPoint ring_point(int minute_of_day) {
  int t = ((minute_of_day - 9 * 60) % (24 * 60) + 24 * 60) % (24 * 60);
  RingSide side = (RingSide)(t / 360);
  int f = t - 360 * side;
  int i = 0;
  while (i < 7 && f >= s_breakpoint_min[i + 1]) i++;
  int32_t a = breakpoint(side, i);
  int32_t b = breakpoint(side, i + 1);
  int span = s_breakpoint_min[i + 1] - s_breakpoint_min[i];
  return (RingPoint){.side = side, .pos = a * 60 + (b - a) * 60 * (f - s_breakpoint_min[i]) / span};
}

int ring_pixel_seconds(int x, int y) {
  // In half pixels, so the pixel's centre is a whole number.
  int cx = 2 * x + 1;
  int cy = 2 * y + 1;
  const int distance[4] = {cy, 2 * RING_SCREEN_W - cx, 2 * RING_SCREEN_H - cy, cx};
  RingSide side = RING_TOP;
  for (int i = 1; i < 4; i++) {
    if (distance[i] < distance[side]) side = (RingSide)i;
  }
  int pos = side == RING_TOP || side == RING_BOTTOM ? cx : cy;
  int start = (9 + 6 * side) * 3600;
  int seconds = -1;
  for (int i = 0; i < 8 && seconds < 0; i++) {
    int a = breakpoint(side, i);
    int b = breakpoint(side, i + 1);
    if ((pos - a) * (pos - b) <= 0) {
      int span = s_breakpoint_min[i + 1] - s_breakpoint_min[i];
      seconds = start + s_breakpoint_min[i] * 60 + span * 60 * (pos - a) / (b - a);
    }
  }
  if (seconds < 0) {
    // Past the corner square's middle: the corner's own hour.
    int to_first = pos - breakpoint(side, 0);
    int to_last = pos - breakpoint(side, 8);
    bool first = to_first * to_first < to_last * to_last;
    seconds = start + (first ? 0 : 6 * 3600);
  }
  return seconds % (24 * 3600);
}

// A 1/120 px position less half a box, rounded to the pixel.
static int box_start(int32_t pos, int size) {
  return (int)((pos - size * 60 + 60) / 120);
}

static int clamp(int v, int lo, int hi) {
  return v < lo ? lo : v > hi ? hi : v;
}

GRect ring_sun_rect(int minute_of_day) {
  RingPoint p = ring_point(minute_of_day);
  int along = box_start(p.pos, 10);
  int across = MID - 5;
  switch (p.side) {
    case RING_TOP:
      return GRect(along, across, 10, 10);
    case RING_BOTTOM:
      return GRect(along, RING_SCREEN_H - MID - 5, 10, 10);
    case RING_RIGHT:
      return GRect(RING_SCREEN_W - MID - 5, along, 10, 10);
    default:
      return GRect(across, along, 10, 10);
  }
}

GRect ring_marker_rect(int minute_of_day) {
  RingPoint p = ring_point(minute_of_day);
  const int size = RING_MARKER_LEN;
  switch (p.side) {
    case RING_TOP:
    case RING_BOTTOM: {
      int x = clamp(box_start(p.pos, size), 0, RING_SCREEN_W - size);
      return GRect(x, p.side == RING_TOP ? 0 : PANEL_Y1, size, RING_W);
    }
    default: {
      int y = clamp(box_start(p.pos, size), 0, RING_SCREEN_H - size);
      return GRect(p.side == RING_LEFT ? 0 : PANEL_X1, y, RING_W, size);
    }
  }
}

#endif
