#include "unity/src/unity.h"
#include "pebble.h"

// The app built for gabbro's 260x260 round colour screen, one translation
// unit: the shared tests, then gabbro's own.
#include "../src/c/data.c"
#include "../src/c/ring.c"
#include "../src/c/ring_round.c"
#include "../src/c/digits.c"
#include "../src/c/complication.c"
#include "../src/c/theme.c"
#include "../src/c/status.c"
#include "../src/c/drawing.c"
#include "../src/c/messaging.c"
#include "../src/c/main.c"

#include "shared_tests.c"

// The pixel `r` out from the centre along the radius of `minute`.
static GPoint pixel_at(int minute, int r) {
  int32_t a = (int32_t)(minute * 60 - 12 * 3600) * 512 / 675;
  return GPoint((RING_R_OUT * TRIG_MAX_RATIO + r * sin_fine(a)) / TRIG_MAX_RATIO,
                (RING_R_OUT * TRIG_MAX_RATIO - r * cos_fine(a)) / TRIG_MAX_RATIO);
}

static int color_at(GPoint p) {
  return fill_color_at(p.x, p.y);
}

static int half_radius2(int x, int y) {
  int dx = 2 * x + 1 - RING_SCREEN_W;
  int dy = 2 * y + 1 - RING_SCREEN_H;
  return dx * dx + dy * dy;
}

static bool in_band(int x, int y, int r_in, int r_out) {
  int d2 = half_radius2(x, y);
  return d2 >= 4 * r_in * r_in && d2 < 4 * r_out * r_out;
}

static void render_at_noon_six_to_six(void) {
  test_apply_theme();
  mock_clock_to(local_time_at(1, 15, 12, 0));
  set_daylight_six_to_six();
  render_canvas();
}

void test_ring_spans_should_hold_exactly_the_band(void) {
  int total = 0;
  for (int y = 0; y < RING_SCREEN_H; y++) {
    int16_t spans[4];
    int n = ring_row_spans(y, RING_R_IN, RING_R_OUT, spans);
    for (int x = 0; x < RING_SCREEN_W; x++) {
      bool spanned = false;
      for (int i = 0; i < n; i++) spanned |= x >= spans[2 * i] && x < spans[2 * i + 1];
      TEST_ASSERT_EQUAL(in_band(x, y, RING_R_IN, RING_R_OUT), spanned);
      total += spanned;
    }
  }
  // π (130² - 118²) is 9349.
  TEST_ASSERT_INT_WITHIN(60, 9349, total);
}

void test_ring_pixels_should_run_clockwise_from_noon_at_the_top(void) {
  TEST_ASSERT_INT_WITHIN(300, 12 * 3600 + 150, ring_pixel_seconds(130, 3));
  TEST_ASSERT_INT_WITHIN(300, 12 * 3600 - 150, ring_pixel_seconds(129, 3));
  TEST_ASSERT_INT_WITHIN(300, 18 * 3600, ring_pixel_seconds(256, 130));
  TEST_ASSERT_INT_WITHIN(300, 6 * 3600, ring_pixel_seconds(3, 129));
  TEST_ASSERT_INT_WITHIN(300, 150, ring_pixel_seconds(129, 256));
  // Every minute's place on the midline reads back as that minute.
  for (int minute = 0; minute < 24 * 60; minute += 7) {
    GPoint p = pixel_at(minute, RING_R_MID);
    int off = (ring_pixel_seconds(p.x, p.y) - minute * 60 + 36 * 3600) % (24 * 3600) - 12 * 3600;
    TEST_ASSERT_INT_WITHIN(5 * 60, 0, off);
  }
}

void test_ring_should_split_day_and_night_at_sunrise_and_sunset(void) {
  render_at_noon_six_to_six();
  TEST_ASSERT_EQUAL_INT(GColorVividCerulean, color_at(pixel_at(9 * 60, RING_R_MID)));
  TEST_ASSERT_EQUAL_INT(GColorVividCerulean, color_at(pixel_at(17 * 60, RING_R_MID)));
  TEST_ASSERT_EQUAL_INT(GColorDukeBlue, color_at(pixel_at(5 * 60, RING_R_MID)));
  TEST_ASSERT_EQUAL_INT(GColorDukeBlue, color_at(pixel_at(0, RING_R_MID)));
  // The sun at noon: yellow, with a black edge.
  GRect sun = ring_sun_rect(12 * 60);
  TEST_ASSERT_EQUAL_INT(GColorYellow, color_at(pixel_at(12 * 60, RING_R_MID)));
  TEST_ASSERT_EQUAL_INT(GColorBlack, fill_color_at(sun.origin.x + 4, sun.origin.y));
}

void test_markers_should_be_wedges_with_an_edge_either_side(void) {
  render_at_noon_six_to_six();
  // 8px either way along the midline is about 15 minutes: the middle is the
  // marker's colour, its last 2px either way the frame's, past that sky.
  for (int r = RING_R_IN + 1; r < RING_R_OUT - 1; r += 3) {
    TEST_ASSERT_EQUAL_INT(GColorMelon, color_at(pixel_at(6 * 60, r)));
    TEST_ASSERT_EQUAL_INT(GColorChromeYellow, color_at(pixel_at(18 * 60, r)));
  }
  TEST_ASSERT_EQUAL_INT(s_active_theme->frame, color_at(pixel_at(6 * 60 - 13, RING_R_MID)));
  TEST_ASSERT_EQUAL_INT(s_active_theme->frame, color_at(pixel_at(6 * 60 + 13, RING_R_MID)));
  TEST_ASSERT_EQUAL_INT(GColorDukeBlue, color_at(pixel_at(6 * 60 - 18, RING_R_MID)));
  TEST_ASSERT_EQUAL_INT(GColorVividCerulean, color_at(pixel_at(6 * 60 + 18, RING_R_MID)));
}

void test_sun_should_sit_on_the_midline_at_every_hour(void) {
  for (int hour = 0; hour < 24; hour++) {
    GRect box = ring_sun_rect(hour * 60);
    int cx = box.origin.x + 5;
    int cy = box.origin.y + 5;
    // The box's centre, between its middle pixels, 124px out to within a pixel.
    int d2 = (2 * cx - RING_SCREEN_W) * (2 * cx - RING_SCREEN_W) +
             (2 * cy - RING_SCREEN_H) * (2 * cy - RING_SCREEN_H);
    TEST_ASSERT_INT_WITHIN(1000, 4 * RING_R_MID * RING_R_MID, d2);
    int off = (ring_pixel_seconds(cx, cy) - hour * 3600 + 36 * 3600) % (24 * 3600) - 12 * 3600;
    TEST_ASSERT_INT_WITHIN(5 * 60, 0, off);
  }
}

void test_ticks_should_point_in_from_the_frame_at_every_hour(void) {
  render_at_noon_six_to_six();
  int inside = RING_R_IN - PANEL_FRAME_PX;
  for (int hour = 0; hour < 24; hour++) {
    bool major = hour % 6 == 0;
    int tick = major ? (int)s_active_theme->text_secondary : (int)s_active_theme->frame;
    TEST_ASSERT_EQUAL_INT(tick, color_at(pixel_at(hour * 60, inside - 2)));
    TEST_ASSERT_EQUAL_INT(major ? tick : -1, color_at(pixel_at(hour * 60, inside - 6)));
    TEST_ASSERT_EQUAL_INT(-1, color_at(pixel_at(hour * 60, inside - 9)));
    TEST_ASSERT_EQUAL_INT(-1, color_at(pixel_at(hour * 60 + 30, inside - 2)));
  }
}

void test_frame_should_run_all_the_way_round_inside_the_ring(void) {
  render_at_noon_six_to_six();
  for (int minute = 0; minute < 24 * 60; minute += 10) {
    TEST_ASSERT_EQUAL_INT(s_active_theme->frame, color_at(pixel_at(minute, RING_R_IN - 1)));
  }
}

void test_nothing_should_be_drawn_off_the_round_screen(void) {
  for (int i = 0; i < NUM_SLOTS; i++) s_complication_slots[i].source = DATA_SOURCE_EMPTY;
  render_at_noon_six_to_six();
  TEST_ASSERT_TRUE(mock_fill_rect_count > 0);
  for (int i = 0; i < mock_fill_rect_count; i++) {
    GRect r = mock_fill_rects[i];
    for (int y = r.origin.y; y < r.origin.y + r.size.h; y++) {
      TEST_ASSERT_TRUE(in_band(r.origin.x, y, 0, RING_R_OUT));
      TEST_ASSERT_TRUE(in_band(r.origin.x + r.size.w - 1, y, 0, RING_R_OUT));
    }
  }
}

void test_windows_should_bow_with_the_circle(void) {
  for (int row = 0; row < 2; row++) {
    GRect left = s_complication_slots[3 * row].box_rect;
    GRect middle = s_complication_slots[3 * row + 1].box_rect;
    GRect right = s_complication_slots[3 * row + 2].box_rect;
    // Centred across, the middle one 14px further from the clock.
    TEST_ASSERT_EQUAL_INT(RING_SCREEN_W, left.origin.x + right.origin.x + right.size.w);
    TEST_ASSERT_EQUAL_INT(FACE_CENTER_X, middle.origin.x + middle.size.w / 2);
    TEST_ASSERT_EQUAL_INT(left.origin.y, right.origin.y);
    TEST_ASSERT_EQUAL_INT(row == 0 ? -14 : 14, middle.origin.y - left.origin.y);
  }
  // The two rows mirror each other about the middle, to the pixel.
  GRect top = s_complication_slots[SLOT_IDX_TOP_LEFT].box_rect;
  GRect bottom = s_complication_slots[SLOT_IDX_BOTTOM_LEFT].box_rect;
  TEST_ASSERT_INT_WITHIN(1, RING_SCREEN_H, top.origin.y + bottom.origin.y + bottom.size.h);
}

void test_every_text_and_square_should_stay_inside_the_frame(void) {
  snprintf(s_time_text, sizeof(s_time_text), "%s", "23:59");
  snprintf(s_date_display, sizeof(s_date_display), "%s", "WED 30 SEP");
  s_step_count = 12345;
  s_sleep_seconds = 8 * 3600 + 23 * 60;
  render_at_noon_six_to_six();
  int inside = RING_R_IN - PANEL_FRAME_PX;
  TEST_ASSERT_TRUE(mock_text_run_count > 0);
  for (int i = 0; i < mock_text_run_count; i++) {
    GRect b = mock_text_run_boxes[i];
    TEST_ASSERT_TRUE_MESSAGE(in_band(b.origin.x, b.origin.y, 0, inside), mock_text_runs[i]);
    TEST_ASSERT_TRUE_MESSAGE(
        in_band(b.origin.x + b.size.w - 1, b.origin.y + b.size.h - 1, 0, inside),
        mock_text_runs[i]);
    TEST_ASSERT_TRUE_MESSAGE(in_band(b.origin.x, b.origin.y + b.size.h - 1, 0, inside),
                             mock_text_runs[i]);
    TEST_ASSERT_TRUE_MESSAGE(in_band(b.origin.x + b.size.w - 1, b.origin.y, 0, inside),
                             mock_text_runs[i]);
  }
  for (int i = 0; i < NUM_SLOTS; i++) {
    GRect box = s_complication_slots[i].box_rect;
    int x = box.origin.x + box.size.w / 2 - STATUS_SQUARE / 2;
    int y = box.origin.y + STATUS_SQUARE_DY;
    TEST_ASSERT_TRUE(in_band(x, y, 0, inside));
    TEST_ASSERT_TRUE(in_band(x + STATUS_SQUARE - 1, y + STATUS_SQUARE - 1, 0, inside));
  }
}

void test_clock_should_be_the_system_leco_60(void) {
  snprintf(s_time_text, sizeof(s_time_text), "%s", "08:45");
  render_at_noon_six_to_six();
  int at = -1;
  for (int i = 0; i < mock_text_run_count; i++) {
    if (strcmp(mock_text_runs[i], "08:45") == 0) at = i;
  }
  TEST_ASSERT_TRUE(at >= 0);
  TEST_ASSERT_EQUAL_STRING(FONT_KEY_LECO_60_NUMBERS_AM_PM, mock_text_run_fonts[at]);
  TEST_ASSERT_EQUAL_INT(CLOCK_Y, mock_text_run_boxes[at].origin.y);
  // No digits drawn as rectangles: nothing is filled across the clock's ink.
  for (int i = 0; i < mock_fill_rect_count; i++) {
    GRect r = mock_fill_rects[i];
    bool in_ink = r.origin.y >= CLOCK_Y + 18 && r.origin.y < CLOCK_Y + 18 + 42;
    bool in_column = r.origin.x >= FACE_CENTER_X - 90 && r.origin.x < FACE_CENTER_X + 90;
    TEST_ASSERT_FALSE(in_ink && in_column);
  }
}

int main(void) {
  UNITY_BEGIN();
  run_shared_tests();
  RUN_TEST(test_ring_spans_should_hold_exactly_the_band);
  RUN_TEST(test_ring_pixels_should_run_clockwise_from_noon_at_the_top);
  RUN_TEST(test_ring_should_split_day_and_night_at_sunrise_and_sunset);
  RUN_TEST(test_markers_should_be_wedges_with_an_edge_either_side);
  RUN_TEST(test_sun_should_sit_on_the_midline_at_every_hour);
  RUN_TEST(test_ticks_should_point_in_from_the_frame_at_every_hour);
  RUN_TEST(test_frame_should_run_all_the_way_round_inside_the_ring);
  RUN_TEST(test_nothing_should_be_drawn_off_the_round_screen);
  RUN_TEST(test_windows_should_bow_with_the_circle);
  RUN_TEST(test_every_text_and_square_should_stay_inside_the_frame);
  RUN_TEST(test_clock_should_be_the_system_leco_60);
  return UNITY_END();
}
