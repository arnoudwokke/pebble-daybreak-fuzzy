#include <pebble.h>
#include "drawing.h"
#include "complication.h"
#include "data.h"
#include "digits.h"
#include "layout.h"
#include "ring.h"
#include "status.h"
#include "theme.h"

// -------------------------------------------------------------------------
// Text: system fonts, centred by measured width, a run at a time so a span
// (a unit, a weekday) can take its own color.
// -------------------------------------------------------------------------

// A font with the height of one line of it, so an ellipsis cut never wraps.
typedef struct {
  const char* key;
  int line_h;
} Font;

static const Font TITLE_FONT = {FONT_KEY_GOTHIC_14, 18};
#if defined(PBL_PLATFORM_FLINT)
static const Font VALUE_FONT = {FONT_KEY_GOTHIC_14_BOLD, 18};
static const Font DATE_FONT = {FONT_KEY_GOTHIC_18_BOLD, 22};
// flint has LECO in the clock's size, so its clock is the system font.
static const Font CLOCK_FONT = {FONT_KEY_LECO_38_BOLD_NUMBERS, 44};
#else
static const Font VALUE_FONT = {FONT_KEY_GOTHIC_18_BOLD, 22};
static const Font DATE_FONT = {FONT_KEY_GOTHIC_24_BOLD, 30};
#endif
#if defined(PBL_PLATFORM_GABBRO)
// gabbro has room for LECO 60, the size the drawn digits are cut from.
static const Font CLOCK_FONT = {FONT_KEY_LECO_60_NUMBERS_AM_PM, 70};
#endif

typedef struct {
  const char* text;
  int len;
  GColor color;
} TextRun;

static int run_width(const char* text, int len, const Font* font) {
  char buf[64];
  snprintf(buf, sizeof(buf), "%.*s", len, text);
  return graphics_text_layout_get_content_size(buf, fonts_get_system_font(font->key),
                                               GRect(0, 0, SCREEN_W, font->line_h),
                                               GTextOverflowModeFill, GTextAlignmentLeft)
      .w;
}

// Draws the runs side by side, centred on `cx`. Text wider than `max_w` is
// drawn whole in the first run's color, cut short with an ellipsis.
static void draw_runs(GContext* ctx, const Font* font, int cx, int y, int max_w,
                      const TextRun* runs, int count) {
  GFont face = fonts_get_system_font(font->key);
  int widths[3];
  int total = 0;
  for (int i = 0; i < count; i++) {
    widths[i] = run_width(runs[i].text, runs[i].len, font);
    total += widths[i];
  }
  if (total > max_w) {
    char buf[64];
    snprintf(buf, sizeof(buf), "%s", runs[0].text);
    graphics_context_set_text_color(ctx, runs[0].color);
    graphics_draw_text(ctx, buf, face, GRect(cx - max_w / 2, y, max_w, font->line_h),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
    return;
  }
  int x = cx - total / 2;
  for (int i = 0; i < count; i++) {
    if (runs[i].len <= 0) continue;
    char buf[64];
    snprintf(buf, sizeof(buf), "%.*s", runs[i].len, runs[i].text);
    graphics_context_set_text_color(ctx, runs[i].color);
    graphics_draw_text(ctx, buf, face, GRect(x, y, widths[i] + 2, font->line_h),
                       GTextOverflowModeFill, GTextAlignmentLeft, NULL);
    x += widths[i];
  }
}

// `text` with the `len` characters from `at` picked out in `accent`; `at < 0`
// picks out nothing.
static void draw_accented(GContext* ctx, const Font* font, int cx, int y, int max_w,
                          const char* text, int at, int len, GColor base, GColor accent) {
  int total = strlen(text);
  if (at < 0 || at >= total || len <= 0) {
    TextRun run = {text, total, base};
    draw_runs(ctx, font, cx, y, max_w, &run, 1);
    return;
  }
  if (at + len > total) len = total - at;
  TextRun runs[3] = {
      {text, at, base}, {text + at, len, accent}, {text + at + len, total - at - len, base}};
  draw_runs(ctx, font, cx, y, max_w, runs, 3);
}

static int box_cx(GRect box) {
  return box.origin.x + box.size.w / 2;
}

// A window's value, centred under its title.
static void draw_value(GContext* ctx, GRect box, const char* text, int at, int len, GColor base) {
  draw_accented(ctx, &VALUE_FONT, box_cx(box), box.origin.y + WINDOW_VALUE_DY, box.size.w, text, at,
                len, base, s_active_theme->mark);
}

// -------------------------------------------------------------------------
// Value painters, bound per source in complication.c's registry.
// -------------------------------------------------------------------------

// The trailing unit of a reading (k, m, the final m of "7h 30m") takes the
// accent. Ends in a digit or bracket → none, sentinels like "--" included.
static bool trailing_unit_span(const char* text, int* at, int* len) {
  int total = strlen(text);
  int i = total;
  while (i > 0) {
    char c = text[i - 1];
    if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))) break;
    i--;
  }
  if (i == total) return false;
  *at = i;
  *len = total - i;
  return true;
}

// A reading in its status color when it wants attention — then all of it —
// and otherwise plain with its unit picked out.
void draw_value_complication(GContext* ctx, GRect box_rect, ComplicationDataSource source) {
  char buf[32];
  get_source_data(source, buf, sizeof(buf));
  int at = 0, len = 0;
  bool accent = !source_needs_attention(source) && trailing_unit_span(buf, &at, &len);
  draw_value(ctx, box_rect, buf, accent ? at : -1, len, get_source_color(source));
}

void draw_plain_complication(GContext* ctx, GRect box_rect, ComplicationDataSource source) {
  char buf[32];
  get_source_data(source, buf, sizeof(buf));
  draw_value(ctx, box_rect, buf, -1, 0, get_source_color(source));
}

// BT and QT as squares: filled while the phone is connected (in the value
// color) or Quiet Time is on (in the accent), hollow otherwise.
void draw_status_square_complication(GContext* ctx, GRect box_rect, ComplicationDataSource source) {
  bool on = source == DATA_SOURCE_QUIET_TIME ? s_quiet_time_active : s_connected;
  GColor fill = !on                                ? s_active_theme->center_bg
                : source == DATA_SOURCE_QUIET_TIME ? s_active_theme->mark
                                                   : s_active_theme->text_primary;
  GRect square = GRect(box_cx(box_rect) - STATUS_SQUARE / 2, box_rect.origin.y + STATUS_SQUARE_DY,
                       STATUS_SQUARE, STATUS_SQUARE);
  graphics_context_set_fill_color(ctx, s_active_theme->frame);
  graphics_fill_rect(ctx, square, 0, GCornerNone);
  graphics_context_set_fill_color(ctx, fill);
  graphics_fill_rect(
      ctx, GRect(square.origin.x + 2, square.origin.y + 2, STATUS_SQUARE - 4, STATUS_SQUARE - 4), 0,
      GCornerNone);
}

void draw_beats_complication(GContext* ctx, GRect box_rect, ComplicationDataSource source) {
  char buf[8];
  get_source_data(source, buf, sizeof(buf));
  draw_value(ctx, box_rect, buf, 0, 1, s_active_theme->text_primary);
}

void draw_short_date_complication(GContext* ctx, GRect box_rect, ComplicationDataSource source) {
  (void)source;  // bound to one source; see the registry row
  const char* text = s_short_date_display;
  char bare[sizeof(s_short_date_display)];
  // A window too narrow for the weekday too keeps the date.
  if (run_width(text, strlen(text), &VALUE_FONT) > box_rect.size.w) {
    date_strip_dow(s_settings_dow_position, text, bare, sizeof(bare));
    draw_value(ctx, box_rect, bare, -1, 0, s_active_theme->text_primary);
    return;
  }
  draw_value(ctx, box_rect, text, date_dow_offset(s_settings_dow_position, text), DOW_LEN,
             s_active_theme->text_primary);
}

// The span of a reading's own unit that takes the accent: the whole unit,
// where the text ends with it ("18days", "5°C", "12km/h"). A unit without a
// letter ("%") stays plain, as on the built-in windows.
static bool plugin_unit_span(const char* text, const char* unit, int* at, int* len) {
  int text_len = strlen(text);
  int unit_len = strlen(unit);
  if (unit_len == 0 || unit_len > text_len || strcmp(text + text_len - unit_len, unit) != 0) {
    return false;
  }
  for (const char* c = unit; *c; c++) {
    if ((*c >= 'A' && *c <= 'Z') || (*c >= 'a' && *c <= 'z')) {
      *at = text_len - unit_len;
      *len = unit_len;
      return true;
    }
  }
  return false;
}

void draw_plugin_complication(GContext* ctx, GRect box_rect, ComplicationDataSource source) {
  char buf[PLUGIN_TEXT_LEN];
  get_source_data(source, buf, sizeof(buf));
  int at = 0, len = 0;
  bool accent = plugin_unit_span(buf, s_plugin[source - DATA_SOURCE_PLUGIN_1].unit, &at, &len);
  draw_value(ctx, box_rect, buf, accent ? at : -1, len, get_source_color(source));
}

// -------------------------------------------------------------------------
// The ring: day and night by the sun's times, sunrise and sunset markers,
// and the sun.
// -------------------------------------------------------------------------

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

// A ring colour as set, 0xRRGGBB. A black-and-white screen keeps its own:
// a grey (checkerboard) day, a black night, and the rest white.
static GColor ring_color(int hex, GColor bw) {
#if defined(PBL_COLOR)
  (void)bw;
  return GColorFromHEX(hex);
#else
  (void)hex;
  return bw;
#endif
}

static void fill(GContext* ctx, GRect rect, GColor color) {
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_rect(ctx, rect, 0, GCornerNone);
}

// One row of ring pixels from x0 to x1 (exclusive), a rect per run of sky.
static void draw_ring_row(GContext* ctx, const Daylight* d, int y, int x0, int x1, GColor sky_day,
                          GColor sky_night) {
  int start = x0;
  bool day = is_day(d, ring_pixel_seconds(x0, y));
  for (int x = x0 + 1; x <= x1; x++) {
    bool here = x < x1 && is_day(d, ring_pixel_seconds(x, y));
    if (x < x1 && here == day) continue;
    fill(ctx, GRect(start, y, x - start, 1), day ? sky_day : sky_night);
    start = x;
    day = here;
  }
}

#if defined(PBL_ROUND)

// The pixels of `box` that `color_at` paints, a rect per run along each row.
typedef bool (*PixelColor)(int x, int y, const void* arg, GColor* color);

static void fill_runs(GContext* ctx, GRect box, PixelColor color_at, const void* arg) {
  int x_end = box.origin.x + box.size.w;
  for (int y = box.origin.y; y < box.origin.y + box.size.h; y++) {
    int start = 0;
    bool open = false;
    GColor run = GColorClear;
    for (int x = box.origin.x; x <= x_end; x++) {
      GColor c = GColorClear;
      bool on = x < x_end && color_at(x, y, arg, &c);
      if (open && (!on || !gcolor_equal(c, run))) {
        fill(ctx, GRect(start, y, x - start, 1), run);
        open = false;
      }
      if (on && !open) {
        start = x;
        run = c;
        open = true;
      }
    }
  }
}

typedef struct {
  int seconds;
  GColor body;
} Marker;

static bool marker_color_at(int x, int y, const void* arg, GColor* color) {
  const Marker* m = arg;
  RingMarkerPart part = ring_marker_part(m->seconds, x, y);
  if (part == RING_MARKER_NONE) return false;
  *color = part == RING_MARKER_BODY ? m->body : s_active_theme->frame;
  return true;
}

// The marker's colour, with the frame's colour on its two sides along the
// ring.
static void draw_marker(GContext* ctx, int seconds, GColor color) {
  Marker m = {.seconds = seconds, .body = color};
  fill_runs(ctx, ring_marker_box(seconds), marker_color_at, &m);
}

#else

// The marker's colour, with the frame's color on its two sides along the
// ring. The screen's edge closes the outer side; the inner one is the panel's
// frame line, drawn on along the marker so a marker reaching into a corner
// stays closed where the frame stops. A black-and-white screen's white bar
// needs no edge.
static void draw_marker(GContext* ctx, int seconds, GColor color) {
  GRect m = ring_marker_rect(seconds / 60);
#if defined(PBL_COLOR)
  GColor edge = s_active_theme->frame;
  fill(ctx, m, edge);
  if (m.size.w < m.size.h) {
    fill(ctx, GRect(m.origin.x, m.origin.y + 2, m.size.w, m.size.h - 4), color);
    int x = m.origin.x == 0 ? RING_W : RING_SCREEN_W - RING_W - PANEL_FRAME_PX;
    fill(ctx, GRect(x, m.origin.y, PANEL_FRAME_PX, m.size.h), edge);
  } else {
    fill(ctx, GRect(m.origin.x + 2, m.origin.y, m.size.w - 4, m.size.h), color);
    int y = m.origin.y == 0 ? RING_W : RING_SCREEN_H - RING_W - PANEL_FRAME_PX;
    fill(ctx, GRect(m.origin.x, y, m.size.w, PANEL_FRAME_PX), edge);
  }
#else
  fill(ctx, m, color);
#endif
}

#endif

// The sun's 10px disc, row by row: its outer and inner spans, as the mockups'
// ellipse draws them.
static const int8_t s_sun_outer[10] = {3, 2, 1, 0, 0, 0, 0, 1, 2, 3};
static const int8_t s_sun_inner[10] = {5, 3, 2, 1, 1, 1, 1, 2, 3, 5};

static void draw_sun(GContext* ctx, const Daylight* d, int seconds) {
  GRect box = ring_sun_rect(seconds / 60);
  GColor body = is_day(d, seconds) ? ring_color(s_settings_ring_sun, GColorWhite)
                                   : ring_color(s_settings_ring_moon, GColorWhite);
  for (int row = 0; row < 10; row++) {
    int outer = s_sun_outer[row];
    int inner = s_sun_inner[row];
    int y = box.origin.y + row;
    fill(ctx, GRect(box.origin.x + outer, y, 10 - 2 * outer, 1), GColorBlack);
    if (inner < 5) fill(ctx, GRect(box.origin.x + inner, y, 10 - 2 * inner, 1), body);
  }
}

static void draw_ring(GContext* ctx) {
  Daylight d = todays_daylight();
  GColor day = ring_color(s_settings_ring_day, GColorLightGray);
  GColor night = ring_color(s_settings_ring_night, GColorBlack);
  for (int y = 0; y < RING_SCREEN_H; y++) {
#if defined(PBL_ROUND)
    int16_t spans[4];
    int n = ring_row_spans(y, RING_R_IN, RING_R_OUT, spans);
    for (int i = 0; i < n; i++)
      draw_ring_row(ctx, &d, y, spans[2 * i], spans[2 * i + 1], day, night);
#else
    if (y < RING_W || y >= RING_SCREEN_H - RING_W) {
      draw_ring_row(ctx, &d, y, 0, RING_SCREEN_W, day, night);
    } else {
      draw_ring_row(ctx, &d, y, 0, RING_W, day, night);
      draw_ring_row(ctx, &d, y, RING_SCREEN_W - RING_W, RING_SCREEN_W, day, night);
    }
#endif
  }
  if (d.kind == SUN_RISES_AND_SETS) {
    draw_marker(ctx, d.rise, ring_color(s_settings_ring_sunrise, GColorWhite));
    draw_marker(ctx, d.set, ring_color(s_settings_ring_sunset, GColorWhite));
  }
  draw_sun(ctx, &d, local_seconds(time(NULL)));
}

// -------------------------------------------------------------------------
// The panel: frame, hour ticks, windows, clock and date.
// -------------------------------------------------------------------------

#define IN_X0 (RING_W + PANEL_FRAME_PX)
#define IN_Y0 (RING_W + PANEL_FRAME_PX)
#define IN_X1 (RING_SCREEN_W - RING_W - PANEL_FRAME_PX)
#define IN_Y1 (RING_SCREEN_H - RING_W - PANEL_FRAME_PX)

#if defined(PBL_ROUND)

static void draw_frame(GContext* ctx) {
  for (int y = 0; y < RING_SCREEN_H; y++) {
    int16_t spans[4];
    int n = ring_row_spans(y, RING_R_IN - PANEL_FRAME_PX, RING_R_IN, spans);
    for (int i = 0; i < n; i++) {
      fill(ctx, GRect(spans[2 * i], y, spans[2 * i + 1] - spans[2 * i], 1), s_active_theme->frame);
    }
  }
}

typedef struct {
  int minute, r_in, r_out;
  GColor color;
} Spoke;

static bool spoke_color_at(int x, int y, const void* arg, GColor* color) {
  const Spoke* s = arg;
  if (!ring_spoke_covers(s->minute, s->r_in, s->r_out, x, y)) return false;
  *color = s->color;
  return true;
}

// Every hour points into the panel: 4px, and 7px in the title color for 0,
// 6, 12 and 18.
static void draw_ticks(GContext* ctx) {
  for (int hour = 0; hour < 24; hour++) {
    bool major = hour % 6 == 0;
    int r_out = RING_R_IN - PANEL_FRAME_PX;
    Spoke s = {.minute = hour * 60,
               .r_in = r_out - (major ? 7 : 4),
               .r_out = r_out,
               .color = major ? s_active_theme->text_secondary : s_active_theme->frame};
    fill_runs(ctx, ring_spoke_box(s.minute, s.r_in, s.r_out), spoke_color_at, &s);
  }
}

#else

static void draw_frame(GContext* ctx) {
  GRect p = PANEL_RECT;
  GColor c = s_active_theme->frame;
  fill(ctx, GRect(p.origin.x, p.origin.y, p.size.w, PANEL_FRAME_PX), c);
  fill(ctx, GRect(p.origin.x, p.origin.y + p.size.h - PANEL_FRAME_PX, p.size.w, PANEL_FRAME_PX), c);
  fill(ctx, GRect(p.origin.x, p.origin.y, PANEL_FRAME_PX, p.size.h), c);
  fill(ctx, GRect(p.origin.x + p.size.w - PANEL_FRAME_PX, p.origin.y, PANEL_FRAME_PX, p.size.h), c);
}

// Hours point into the panel: 4px, and 7px in the title color for 0, 6, 12
// and 18. 3, 9, 15 and 21 are diagonals in the corners, three pixels a row.
static void draw_ticks(GContext* ctx) {
  for (int k = 0; k < 5; k++) {
    bool major = k == 2;
    int n = major ? 7 : 4;
    GColor c = major ? s_active_theme->text_secondary : s_active_theme->frame;
    int x = RING_X_TICKS[k];
    int y = RING_Y_TICKS[k];
    fill(ctx, GRect(x, IN_Y0, 2, n), c);
    fill(ctx, GRect(x, IN_Y1 - n, 2, n), c);
    fill(ctx, GRect(IN_X0, y, n, 2), c);
    fill(ctx, GRect(IN_X1 - n, y, n, 2), c);
  }
  const struct {
    int x, y, dx, dy;
  } corners[] = {{IN_X0, IN_Y0, 1, 1},
                 {IN_X1 - 1, IN_Y0, -1, 1},
                 {IN_X1 - 1, IN_Y1 - 1, -1, -1},
                 {IN_X0, IN_Y1 - 1, 1, -1}};
  for (unsigned c = 0; c < 4; c++) {
    for (int j = 0; j < 5; j++) {
      int from = j > 0 ? j - 1 : 0;
      int w = j + 2 - from;
      int x = corners[c].dx > 0 ? corners[c].x + from : corners[c].x - (j + 1);
      fill(ctx, GRect(x, corners[c].y + corners[c].dy * j, w, 1), s_active_theme->frame);
    }
  }
}

#endif

// Timeline Quick View covers the bottom row; while it is up those windows
// simply stop drawing.
static bool quick_view_covers_slot(int index) {
  return index >= SLOT_IDX_BOTTOM_LEFT;
}

static void draw_window(GContext* ctx, int index) {
  ComplicationSlot* slot = &s_complication_slots[index];
  if (slot->source == DATA_SOURCE_EMPTY) return;
  const ComplicationSpec* spec = complication_spec(slot->source);
  GRect box = slot->box_rect;
  const char* title = get_slot_label(index);
  draw_accented(ctx, &TITLE_FONT, box_cx(box), box.origin.y, box.size.w, title, -1, 0,
                s_active_theme->text_secondary, s_active_theme->text_secondary);
  if (spec && spec->draw) spec->draw(ctx, box, slot->source);
}

static void draw_clock_and_date(GContext* ctx) {
#if defined(PBL_PLATFORM_FLINT) || defined(PBL_PLATFORM_GABBRO)
  draw_accented(ctx, &CLOCK_FONT, FACE_CENTER_X, CLOCK_Y, IN_X1 - IN_X0, s_time_text, -1, 0,
                s_active_theme->text_primary, s_active_theme->text_primary);
#else
  graphics_context_set_fill_color(ctx, s_active_theme->text_primary);
  digits_draw(ctx, GPoint(FACE_CENTER_X - digits_width(s_time_text) / 2, CLOCK_INK_Y), s_time_text);
#endif
  draw_accented(ctx, &DATE_FONT, FACE_CENTER_X, DATE_Y, PANEL_RECT.size.w - 2 * PANEL_FRAME_PX,
                s_date_display, date_dow_offset(s_settings_dow_position, s_date_display), DOW_LEN,
                s_active_theme->text_primary, s_active_theme->mark);
}

void canvas_deinit(void) {
  s_canvas_layer = NULL;
}

void canvas_update_proc(Layer* layer, GContext* ctx) {
  // No background fill: the window root layer fills the whole frame with
  // window->background_color on every render pass (PebbleOS
  // window_do_layer_update_proc), and apply_theme() keeps it at center_bg.
  (void)layer;
  draw_ring(ctx);
  draw_frame(ctx);
  draw_ticks(ctx);
  for (int i = 0; i < NUM_SLOTS; i++) {
    if (s_quick_view_active && quick_view_covers_slot(i)) continue;
    draw_window(ctx, i);
  }
  draw_clock_and_date(ctx);
}

// The output-purity contract: every drawn pixel derives from these fields;
// visual state this struct can't carry needs a field added here.
typedef struct {
  const WatchTheme* theme;
  ComplicationDataSource source[NUM_SLOTS];
  // A Pebble complication's title changes with its entry and the settings.
  char label[NUM_SLOTS][SLOT_LABEL_LEN];
  char text[NUM_SLOTS][40];
  // Charging turns the battery green without touching its text; per battery
  // slot so the gate hears charge-state changes on their own.
  bool battery_charging[NUM_SLOTS];
  // The BT and QT squares fill without any text changing.
  bool connected;
  bool quiet_time_active;
  // Obstruction is display state: the bottom row vanishing must pass the
  // memcmp gate even when no string or fill changed.
  bool quick_view_active;
  // The clock is drawn on the canvas: the minute turning is display state.
  // It also moves the sun.
  char time_text[sizeof(s_time_text)];
  char date_text[sizeof(s_date_display)];
  // The ring's day and its markers, and its colours.
  SunTimes sun_times;
  int ring_colors[6];
} UiSnapshot;

// What the last scheduled render will draw. Compared whole; build_snapshot
// memsets first so padding and string slack can't poison the memcmp.
static UiSnapshot s_shown_ui;

// Everything on screen is derived from slot contents, the clock, the sun and
// the theme: values come out of get_source_data's text, colors and accents
// out of theme colors and the thresholds it reads. A change nothing
// displays (e.g. battery with no battery slot) never shows up here — which
// is exactly the gate.
static void build_snapshot(UiSnapshot* s) {
  memset(s, 0, sizeof(*s));
  s->theme = s_active_theme;
  s->quick_view_active = s_quick_view_active;
  memcpy(s->time_text, s_time_text, sizeof(s->time_text));
  memcpy(s->date_text, s_date_display, sizeof(s->date_text));
  memcpy(&s->sun_times, &s_sun_times, sizeof(s->sun_times));
  const int ring_colors[] = {s_settings_ring_day,    s_settings_ring_night, s_settings_ring_sunrise,
                             s_settings_ring_sunset, s_settings_ring_sun,   s_settings_ring_moon};
  memcpy(s->ring_colors, ring_colors, sizeof(s->ring_colors));
  s->connected = s_connected;
  s->quiet_time_active = s_quiet_time_active;
  for (int i = 0; i < NUM_SLOTS; i++) {
    ComplicationSlot* slot = &s_complication_slots[i];
    s->source[i] = slot->source;
    strncpy(s->label[i], get_slot_label(i), sizeof(s->label[i]) - 1);
    get_source_data(slot->source, s->text[i], sizeof(s->text[i]));
    s->battery_charging[i] = slot->source == DATA_SOURCE_BATTERY && s_battery_charging;
  }
}

void reset_ui_snapshot(void) {
  memset(&s_shown_ui, 0, sizeof(s_shown_ui));
}

// Schedules a render only when what the screen shows has changed. The clock
// text is in the snapshot, so the minute tick renders once a minute; the rest
// of the gate is about events: health, battery, Bluetooth, inbox.
void request_ui_redraw(void) {
  UiSnapshot now;
  build_snapshot(&now);
  if (memcmp(&now, &s_shown_ui, sizeof(now)) == 0) return;

  s_shown_ui = now;
  if (s_canvas_layer) layer_mark_dirty(s_canvas_layer);
}
