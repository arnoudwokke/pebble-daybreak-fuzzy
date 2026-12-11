#include <pebble.h>
#include "drawing.h"
#include "data.h"
#include "fuzzy.h"
#include "phrases.h"
#include "ring.h"
#include "theme.h"

static void fill(GContext* ctx, GRect rect, GColor color) {
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_rect(ctx, rect, 0, GCornerNone);
}

// -------------------------------------------------------------------------
// The ring: a grey (checkerboard) day and a black night by the sun's times,
// white sunrise and sunset markers and the sun. The moon comes after the
// frame, which it overlaps.
// -------------------------------------------------------------------------

#define RING_DAY GColorLightGray
#define RING_NIGHT GColorBlack

// Seconds into the local day.
static int local_seconds(time_t utc) {
  return (int)(((utc - time_start_of_today()) % 86400 + 86400) % 86400);
}

typedef struct {
  SunDayKind kind;
  int rise;  // local seconds; for SUN_RISES_AND_SETS
  int set;
} Daylight;

static Daylight todays_daylight(void) {
  Daylight d = {.kind = s_sun_times.kind};
  if (d.kind == SUN_RISES_AND_SETS) {
    d.rise = local_seconds(s_sun_times.rise);
    d.set = local_seconds(s_sun_times.set);
  }
  return d;
}

// Without a location the sky is night.
static bool is_day(const Daylight* d, int seconds) {
  if (d->kind == SUN_ALWAYS_UP) return true;
  if (d->kind != SUN_RISES_AND_SETS) return false;
  if (d->rise < d->set) return seconds > d->rise && seconds < d->set;
  return seconds > d->rise || seconds < d->set;
}

// One row of ring pixels from x0 to x1 (exclusive), a rect per run of sky.
static void draw_ring_row(GContext* ctx, const Daylight* d, int y, int x0, int x1) {
  int start = x0;
  bool day = is_day(d, ring_pixel_seconds(x0, y));
  for (int x = x0 + 1; x <= x1; x++) {
    bool here = x < x1 && is_day(d, ring_pixel_seconds(x, y));
    if (x < x1 && here == day) continue;
    fill(ctx, GRect(start, y, x - start, 1), day ? RING_DAY : RING_NIGHT);
    start = x;
    day = here;
  }
}

// The 10px disc, row by row: its outer and inner spans, as the mockups'
// ellipse draws them. The outer ring is a black rim.
static const int8_t s_disc_outer[10] = {3, 2, 1, 0, 0, 0, 0, 1, 2, 3};
static const int8_t s_disc_inner[10] = {5, 3, 2, 1, 1, 1, 1, 2, 3, 5};

static void draw_disc(GContext* ctx, GRect box) {
  for (int row = 0; row < 10; row++) {
    int outer = s_disc_outer[row];
    int inner = s_disc_inner[row];
    int y = box.origin.y + row;
    fill(ctx, GRect(box.origin.x + outer, y, 10 - 2 * outer, 1), GColorBlack);
    if (inner < 5) fill(ctx, GRect(box.origin.x + inner, y, 10 - 2 * inner, 1), GColorWhite);
  }
}

static void draw_sun(GContext* ctx, int seconds) {
  draw_disc(ctx, ring_sun_rect(seconds / 60));
}

static void draw_ring(GContext* ctx) {
  Daylight d = todays_daylight();
  for (int y = 0; y < RING_SCREEN_H; y++) {
    if (y < RING_W || y >= RING_SCREEN_H - RING_W) {
      draw_ring_row(ctx, &d, y, 0, RING_SCREEN_W);
    } else {
      draw_ring_row(ctx, &d, y, 0, RING_W);
      draw_ring_row(ctx, &d, y, RING_SCREEN_W - RING_W, RING_SCREEN_W);
    }
  }
  if (d.kind == SUN_RISES_AND_SETS) {
    fill(ctx, ring_marker_rect(d.rise / 60), GColorWhite);
    fill(ctx, ring_marker_rect(d.set / 60), GColorWhite);
  }
  draw_sun(ctx, local_seconds(time(NULL)));
}

// -------------------------------------------------------------------------
// The panel: its frame, and inside it the fuzzy time and the minute bar.
// -------------------------------------------------------------------------

static void draw_frame(GContext* ctx) {
  GRect p = PANEL_RECT;
  GColor c = s_active_theme->ink;
  fill(ctx, GRect(p.origin.x, p.origin.y, p.size.w, PANEL_FRAME_PX), c);
  fill(ctx, GRect(p.origin.x, p.origin.y + p.size.h - PANEL_FRAME_PX, p.size.w, PANEL_FRAME_PX), c);
  fill(ctx, GRect(p.origin.x, p.origin.y, PANEL_FRAME_PX, p.size.h), c);
  fill(ctx, GRect(p.origin.x + p.size.w - PANEL_FRAME_PX, p.origin.y, PANEL_FRAME_PX, p.size.h), c);
}

// The moon at midnight, 18px across in a black rim, over the ring and the
// frame. A white disc whose dark part is black inside a dotted 1px edge, so
// a new moon still shows and a thin crescent stands out from it. The terminator is the disc's edge
// squeezed by the cosine of the moon's age, lit on the right while it waxes and on the left while
// it wanes, as seen from the north. Worked in half pixels from the box's centre; a run of fills per
// row.
#define MOON_RIM_R2 400   // (2 * 10)^2: the rim's outside
#define MOON_BODY_R2 302  // (2 * 8.7)^2: the white disc
#define MOON_EDGE_R2 237  // (2 * 7.7)^2: inside it, the 1px edge

static int isqrt(int n) {
  int r = 0;
  while ((r + 1) * (r + 1) <= n) r++;
  return r;
}

static void draw_moon(GContext* ctx, int age) {
  GRect box = MOON_BOX;
  int32_t turn = cos_fine(TRIG_MAX_ANGLE * age / 1000);
  for (int row = 0; row < MOON_D; row++) {
    int cy = 2 * row + 1 - MOON_D;
    int edge =
        isqrt(MOON_BODY_R2 - cy * cy > 0 ? MOON_BODY_R2 - cy * cy : 0) * turn / TRIG_MAX_RATIO;
    int start = 0;
    int run = 0;  // 0 nothing, 1 black, 2 white
    for (int col = 0; col <= MOON_D; col++) {
      int here = 0;
      if (col < MOON_D) {
        int cx = 2 * col + 1 - MOON_D;
        int d2 = cx * cx + cy * cy;
        bool lit = age < 500 ? cx >= edge : cx <= -edge;
        // The dark limb dotted, so a thin crescent stands out solid.
        bool limb = d2 > MOON_EDGE_R2 && (col + row) % 2 == 0;
        if (d2 <= MOON_BODY_R2)
          here = (lit || limb) ? 2 : 1;
        else if (d2 <= MOON_RIM_R2)
          here = 1;
      }
      if (here == run) continue;
      if (run) {
        fill(ctx, GRect(box.origin.x + start, box.origin.y + row, col - start, 1),
             run == 2 ? GColorWhite : GColorBlack);
      }
      start = col;
      run = here;
    }
  }
}

// The phrase's picture as it is on screen, and its resource: 0 for none yet.
static uint32_t s_words_shown = 0;
static uint8_t s_words[WORDS_STRIDE * WORDS_H];

static void load_words(uint32_t resource) {
  if (resource == s_words_shown) return;
  s_words_shown = resource;
  memset(s_words, 0, sizeof(s_words));
  ResHandle handle = resource_get_handle(resource);
  size_t size = resource_size(handle);
  uint8_t* packed = size ? malloc(size) : NULL;
  if (!packed) return;
  resource_load(handle, packed, size);
  fuzzy_unpack(packed, size, s_words, WORDS_STRIDE, WORDS_H);
  free(packed);
}

// The phrase in the ink, a rect per run of it along each row.
static void draw_words(GContext* ctx, uint32_t resource) {
  load_words(resource);
  graphics_context_set_fill_color(ctx, s_active_theme->ink);
  for (int y = 0; y < WORDS_H; y++) {
    const uint8_t* row = &s_words[y * WORDS_STRIDE];
    int start = -1;
    for (int x = 0; x <= WORDS_W; x++) {
      bool on = x < WORDS_W && (row[x / 8] >> (x % 8)) & 1;
      if (on && start < 0) start = x;
      if (!on && start >= 0) {
        graphics_fill_rect(ctx, GRect(WORDS_X + start, WORDS_Y + y, x - start, 1), 0, GCornerNone);
        start = -1;
      }
    }
  }
}

// One part per minute of the phrase, full up to now and a 2px line after; a
// mark over the minutes 5 before, on and 5 after the quarter, the middle one
// taller.
static void draw_minute_bar(GContext* ctx, int minute) {
  int parts = fuzzy_parts(minute);
  graphics_context_set_fill_color(ctx, s_active_theme->ink);
  for (int i = 0; i < BAR_PARTS; i++) {
    int a = WORDS_X + i * WORDS_W / BAR_PARTS + 1;
    int b = WORDS_X + (i + 1) * WORDS_W / BAR_PARTS - 1;
    int top = BAR_BOTTOM - (i < parts ? 7 : 2);
    graphics_fill_rect(ctx, GRect(a, top, b - a, BAR_BOTTOM - top), 0, GCornerNone);
  }
  static const int8_t marks[][2] = {{2, 5}, {7, 9}, {12, 5}};  // part, height
  for (unsigned i = 0; i < sizeof(marks) / sizeof(marks[0]); i++) {
    int part = marks[i][0];
    int x = WORDS_X + (part * WORDS_W / BAR_PARTS + (part + 1) * WORDS_W / BAR_PARTS) / 2;
    int foot = BAR_BOTTOM - 10;
    graphics_fill_rect(ctx, GRect(x - 1, foot - marks[i][1], 2, marks[i][1] + 1), 0, GCornerNone);
  }
}

static void draw_fuzzy_time(GContext* ctx) {
  time_t now = time(NULL);
  struct tm* t = localtime(&now);
  int quarter, spoken;
  fuzzy_phrase(t->tm_hour, t->tm_min, &quarter, &spoken);
  int left = fuzzy_leet(t->tm_hour, t->tm_min);
  draw_words(ctx, left >= 0 ? LEET_RESOURCE(left) : WORDS_RESOURCE(quarter, spoken));
  // Timeline Quick View covers the bottom: the bar steps aside.
  if (!s_quick_view_active) draw_minute_bar(ctx, t->tm_min);
}

void canvas_deinit(void) {
  s_canvas_layer = NULL;
}

void canvas_update_proc(Layer* layer, GContext* ctx) {
  // No background fill: the window root layer fills the whole frame with
  // window->background_color on every render pass, and refresh_state() keeps
  // it at center_bg.
  (void)layer;
  draw_ring(ctx);
  draw_frame(ctx);
  draw_moon(ctx, moon_age_permille(time(NULL)));
  draw_fuzzy_time(ctx);
}

// The output-purity contract: every drawn pixel derives from these fields.
// The minute (s_time_text) moves the words, the bar and the sun; the moon's
// phase moves far slower than that.
typedef struct {
  const WatchTheme* theme;
  bool quick_view_active;
  char time_text[sizeof(s_time_text)];
  SunTimes sun_times;
} UiSnapshot;

// What the last scheduled render will draw. Compared whole; build_snapshot
// memsets first so padding and string slack can't poison the memcmp.
static UiSnapshot s_shown_ui;

static void build_snapshot(UiSnapshot* s) {
  memset(s, 0, sizeof(*s));
  s->theme = s_active_theme;
  s->quick_view_active = s_quick_view_active;
  memcpy(s->time_text, s_time_text, sizeof(s->time_text));
  memcpy(&s->sun_times, &s_sun_times, sizeof(s->sun_times));
}

void reset_ui_snapshot(void) {
  memset(&s_shown_ui, 0, sizeof(s_shown_ui));
  s_words_shown = 0;
  memset(s_words, 0, sizeof(s_words));
}

// Schedules a render only when what the screen shows has changed.
void request_ui_redraw(void) {
  UiSnapshot now;
  build_snapshot(&now);
  if (memcmp(&now, &s_shown_ui, sizeof(now)) == 0) return;

  s_shown_ui = now;
  if (s_canvas_layer) layer_mark_dirty(s_canvas_layer);
}
