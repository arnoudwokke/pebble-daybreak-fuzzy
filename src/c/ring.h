#pragma once
#include <pebble.h>

// The 24-hour ring round the screen's edge and the panel inside it. Noon is
// at the top and midnight at the bottom; the hours run
// clockwise along the ring's midline, six to a side, from the middle of one
// corner square to the next through the side's five hour ticks. 03:00, 09:00,
// 15:00 and 21:00 sit in the corners; the hour centred on a corner is the one
// that runs faster round it.
#if defined(PBL_PLATFORM_FLINT)
#define RING_W 8
#define RING_MARKER_LEN 4
#else
#define RING_W 12
#define RING_MARKER_LEN (RING_W + 4)
#endif
#define RING_SCREEN_W PBL_DISPLAY_WIDTH
#define RING_SCREEN_H PBL_DISPLAY_HEIGHT
// The panel: everything inside the ring, its 2px frame included.
#define PANEL_RECT GRect(RING_W, RING_W, RING_SCREEN_W - 2 * RING_W, RING_SCREEN_H - 2 * RING_W)
#define PANEL_FRAME_PX 2

// The sides, clockwise from the top.
typedef enum { RING_TOP = 0, RING_RIGHT, RING_BOTTOM, RING_LEFT } RingSide;

// The first column (top, bottom) or row (left, right) of each side's five
// 2px hour ticks, left to right or top to bottom.
extern const int16_t RING_X_TICKS[5];
extern const int16_t RING_Y_TICKS[5];

// The side an hour falls on, and its place along that side's midline in
// 1/120 px.
typedef struct {
  RingSide side;
  int32_t pos;
} RingPoint;
RingPoint ring_point(int minute_of_day);

// The time of day, in seconds, a ring pixel stands for: that of the place on
// the midline it faces, taken along the side whose screen edge it is nearest,
// so day and night meet in a straight cut and the corner squares split along
// their diagonals.
int ring_pixel_seconds(int x, int y);

// The sun's 10px box, centred on the midline: 1px clear of the panel and of
// the screen's edge.
GRect ring_sun_rect(int minute_of_day);

// A sunrise or sunset marker: across the whole ring and RING_MARKER_LEN
// along it, centred on the hour's place and kept on screen.
GRect ring_marker_rect(int minute_of_day);
