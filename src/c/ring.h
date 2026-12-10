#pragma once
#include <pebble.h>

// The 24-hour ring round the screen's edge and the panel inside it. Noon is
// at the top and midnight at the bottom; the hours run clockwise along the
// ring's midline.
//
// On a rectangular screen, six to a side, from the middle of one corner
// square to the next through the side's five hour ticks. 03:00, 09:00, 15:00
// and 21:00 sit in the corners; the hour centred on a corner is the one that
// runs faster round it. On a round screen, evenly: the time of day is the
// angle.
#if defined(PBL_PLATFORM_FLINT)
#define RING_W 8
#define RING_MARKER_LEN 4
#else
#define RING_W 12
#define RING_MARKER_LEN (RING_W + 4)
#endif
#define RING_SCREEN_W PBL_DISPLAY_WIDTH
#define RING_SCREEN_H PBL_DISPLAY_HEIGHT
// The panel: everything inside the ring, its 2px frame included; on a round
// screen, the square round it.
#define PANEL_RECT GRect(RING_W, RING_W, RING_SCREEN_W - 2 * RING_W, RING_SCREEN_H - 2 * RING_W)
#define PANEL_FRAME_PX 2

// The time of day, in seconds, a ring pixel stands for: that of the place on
// the midline it faces. On a rectangular screen it is taken along the side
// whose screen edge it is nearest, so day and night meet in a straight cut
// and the corner squares split along their diagonals; on a round one, along
// the radius.
int ring_pixel_seconds(int x, int y);

// The sun's 10px box, centred on the midline: 1px clear of the panel and of
// the screen's edge.
GRect ring_sun_rect(int minute_of_day);

#if defined(PBL_ROUND)

#define RING_R_OUT (RING_SCREEN_W / 2)
#define RING_R_IN (RING_R_OUT - RING_W)
#define RING_R_MID (RING_R_OUT - RING_W / 2)

// The pixels of row y between radius r_in and r_out, as up to two [x0, x1)
// spans in spans[0..3]; returns how many.
int ring_row_spans(int y, int r_in, int r_out, int16_t spans[4]);

// A 2px spoke on the hour's radius, from r_in out to r_out: whether it covers
// pixel (x, y), and the box round it.
bool ring_spoke_covers(int minute_of_day, int r_in, int r_out, int x, int y);
GRect ring_spoke_box(int minute_of_day, int r_in, int r_out);

// A sunrise or sunset marker: the wedge of the ring RING_MARKER_LEN along
// its midline, with sides along radii; its outer 2px either way are its edge.
typedef enum { RING_MARKER_NONE = 0, RING_MARKER_EDGE, RING_MARKER_BODY } RingMarkerPart;
RingMarkerPart ring_marker_part(int seconds, int x, int y);
GRect ring_marker_box(int seconds);

#else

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

// A sunrise or sunset marker: across the whole ring and RING_MARKER_LEN
// along it, centred on the hour's place and kept on screen.
GRect ring_marker_rect(int minute_of_day);

#endif
