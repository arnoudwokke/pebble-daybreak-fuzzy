#include <pebble.h>
#include "data.h"
#include "ring.h"

#if defined(PBL_ROUND)

#define CX (RING_SCREEN_W / 2)
#define CY (RING_SCREEN_H / 2)

// Seconds along the midline that `px` pixels of it take: a day's 86400 over
// 2π·RING_R_MID, with 2π as 710/113.
#define ARC_SECONDS(px) ((px) * 86400 * 113 / (710 * RING_R_MID))

// Clockwise from the top, noon there, in TRIG_MAX_ANGLE turns.
static int32_t angle_of(int seconds) {
  return (int32_t)(seconds - 12 * 3600) * 512 / 675;
}

// Where a pixel's centre lies from the screen's centre, in half pixels.
static int half_dx(int x) {
  return 2 * x + 1 - RING_SCREEN_W;
}

static int half_dy(int y) {
  return 2 * y + 1 - RING_SCREEN_H;
}

static int isqrt(int n) {
  int r = 0;
  for (int bit = 1 << 14; bit > 0; bit >>= 1) {
    if ((r + bit) * (r + bit) <= n) r += bit;
  }
  return r;
}

int ring_row_spans(int y, int r_in, int r_out, int16_t spans[4]) {
  // Pixel cx + k (and cx - 1 - k) is 2k + 1 half pixels across: inside when
  // that squared, plus the row's, lies from (2 r_in)² up to (2 r_out)².
  int dy = half_dy(y);
  int outer = 4 * r_out * r_out - dy * dy;
  if (outer <= 1) return 0;
  int k_out = (isqrt(outer - 1) - 1) / 2;
  int inner = 4 * r_in * r_in - dy * dy;
  int k_in = inner <= 0 ? 0 : (isqrt(inner - 1) + 1) / 2;
  if (k_in > k_out) return 0;
  if (k_in == 0) {
    spans[0] = CX - 1 - k_out;
    spans[1] = CX + k_out + 1;
    return 1;
  }
  spans[0] = CX - 1 - k_out;
  spans[1] = CX - k_in;
  spans[2] = CX + k_in;
  spans[3] = CX + k_out + 1;
  return 2;
}

int ring_pixel_seconds(int x, int y) {
  // atan2 with up as its x axis and right as its y: clockwise from the top.
  int32_t angle = atan2_lookup(half_dx(x), -half_dy(y));
  return (12 * 3600 + angle * 675 / 512) % (24 * 3600);
}

// The point `r` out along the radius at `seconds`, in 1/TRIG_MAX_RATIO px.
static void polar(int seconds, int r, int32_t* x, int32_t* y) {
  int32_t angle = angle_of(seconds);
  *x = CX * TRIG_MAX_RATIO + r * sin_fine(angle);
  *y = CY * TRIG_MAX_RATIO - r * cos_fine(angle);
}

// A box of `size` centred on (x, y) in 1/TRIG_MAX_RATIO px, rounded to the
// pixel.
static GRect box_round(int32_t x, int32_t y, int size) {
  int32_t half = size * TRIG_MAX_RATIO / 2;
  return GRect((x - half + TRIG_MAX_RATIO / 2) / TRIG_MAX_RATIO,
               (y - half + TRIG_MAX_RATIO / 2) / TRIG_MAX_RATIO, size, size);
}

GRect ring_sun_rect(int minute_of_day) {
  int32_t x, y;
  polar(minute_of_day * 60, RING_R_MID, &x, &y);
  return box_round(x, y, 10);
}

bool ring_spoke_covers(int minute_of_day, int r_in, int r_out, int x, int y) {
  int32_t angle = angle_of(minute_of_day * 60);
  int32_t s = sin_fine(angle);
  int32_t c = cos_fine(angle);
  int32_t along = half_dx(x) * s - half_dy(y) * c;
  int32_t across = half_dx(x) * c + half_dy(y) * s;
  return along >= 2 * r_in * TRIG_MAX_RATIO && along < 2 * r_out * TRIG_MAX_RATIO &&
         across > -2 * TRIG_MAX_RATIO && across < 2 * TRIG_MAX_RATIO;
}

GRect ring_spoke_box(int minute_of_day, int r_in, int r_out) {
  int32_t x0, y0, x1, y1;
  polar(minute_of_day * 60, r_in, &x0, &y0);
  polar(minute_of_day * 60, r_out, &x1, &y1);
  int left = (x0 < x1 ? x0 : x1) / TRIG_MAX_RATIO - 2;
  int top = (y0 < y1 ? y0 : y1) / TRIG_MAX_RATIO - 2;
  int right = (x0 > x1 ? x0 : x1) / TRIG_MAX_RATIO + 2;
  int bottom = (y0 > y1 ? y0 : y1) / TRIG_MAX_RATIO + 2;
  return GRect(left, top, right - left + 1, bottom - top + 1);
}

RingMarkerPart ring_marker_part(int seconds, int x, int y) {
  int d2 = half_dx(x) * half_dx(x) + half_dy(y) * half_dy(y);
  if (d2 < 4 * RING_R_IN * RING_R_IN || d2 >= 4 * RING_R_OUT * RING_R_OUT) {
    return RING_MARKER_NONE;
  }
  int day = 24 * 3600;
  int off = ((ring_pixel_seconds(x, y) - seconds) % day + day + day / 2) % day - day / 2;
  if (off < 0) off = -off;
  if (off > ARC_SECONDS(RING_MARKER_LEN / 2)) return RING_MARKER_NONE;
  return off > ARC_SECONDS(RING_MARKER_LEN / 2 - 2) ? RING_MARKER_EDGE : RING_MARKER_BODY;
}

GRect ring_marker_box(int seconds) {
  int32_t x, y;
  polar(seconds, RING_R_MID, &x, &y);
  return box_round(x, y, RING_MARKER_LEN + RING_W + 4);
}

#endif
