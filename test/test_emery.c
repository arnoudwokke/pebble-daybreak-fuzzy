#include "unity/src/unity.h"
#include "pebble.h"

// The app built for emery's 200x228 colour screen, one translation unit:
// the shared tests, then emery's own.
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

static int fills_of(GColor color) {
  int n = 0;
  for (int i = 0; i < mock_fill_rect_count; i++) {
    if (gcolor_equal(mock_fill_rect_colors[i], color)) n++;
  }
  return n;
}

void test_canvas_should_draw_the_clock_centred_in_primary_ink(void) {
  main_window_load(NULL);
  test_apply_theme();
  refresh_state();
  render_canvas();

  // The clock's rects are the only fills in its band, between the 7px ticks.
  int left = SCREEN_W, right = 0, count = 0;
  for (int i = 0; i < mock_fill_rect_count; i++) {
    GRect r = mock_fill_rects[i];
    if (r.origin.y < CLOCK_INK_Y || r.origin.y >= CLOCK_INK_Y + DIGITS_H) continue;
    if (r.origin.x < 21 || r.origin.x >= 179) continue;
    count++;
    TEST_ASSERT_TRUE(gcolor_equal(mock_fill_rect_colors[i], s_active_theme->text_primary));
    if (r.origin.x < left) left = r.origin.x;
    if (r.origin.x + r.size.w > right) right = r.origin.x + r.size.w;
  }
  TEST_ASSERT_TRUE(count > 0);
  TEST_ASSERT_EQUAL_INT(digits_width(s_time_text), right - left);
  TEST_ASSERT_INT_WITHIN(1, FACE_CENTER_X, (left + right) / 2);
}

// mockup.py's check_sun.py: at every whole hour the sun sits on its tick, or
// on the corner tick's diagonal, on screen and clear of the panel.
void test_ring_sun_should_sit_on_every_hour_tick(void) {
  const struct {
    RingSide side;
    int hours[5];
  } sides[] = {
      {RING_TOP, {10, 11, 12, 13, 14}},
      {RING_RIGHT, {16, 17, 18, 19, 20}},
      {RING_BOTTOM, {2, 1, 0, 23, 22}},
      {RING_LEFT, {8, 7, 6, 5, 4}},
  };
  // The frame's inner corners and the way their ticks point.
  const struct {
    int hour, x, y, dx, dy;
  } corners[] = {
      {9, 14, 14, 1, 1}, {15, 186, 14, -1, 1}, {21, 186, 214, -1, -1}, {3, 14, 214, 1, -1}};

  for (int hour = 0; hour < 24; hour++) {
    GRect sun = ring_sun_rect(hour * 60);
    int cx = sun.origin.x + 5;
    int cy = sun.origin.y + 5;
    char msg[48];
    snprintf(msg, sizeof(msg), "%02d:00 at (%d, %d)", hour, cx, cy);
    TEST_ASSERT_EQUAL_INT_MESSAGE(10, sun.size.w, msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(10, sun.size.h, msg);

    bool placed = false;
    for (unsigned c = 0; c < 4; c++) {
      if (corners[c].hour != hour) continue;
      int sx = (cx - corners[c].x) * corners[c].dx;
      int sy = (cy - corners[c].y) * corners[c].dy;
      TEST_ASSERT_EQUAL_INT_MESSAGE(sx, sy, msg);
      TEST_ASSERT_TRUE_MESSAGE(sx < 0, msg);
      placed = true;
    }
    for (unsigned i = 0; i < 4 && !placed; i++) {
      for (int k = 0; k < 5; k++) {
        if (sides[i].hours[k] != hour) continue;
        bool across = sides[i].side == RING_TOP || sides[i].side == RING_BOTTOM;
        int first = across ? RING_X_TICKS[k] : RING_Y_TICKS[k];
        TEST_ASSERT_EQUAL_INT_MESSAGE(first + 1, across ? cx : cy, msg);
        placed = true;
      }
    }
    TEST_ASSERT_TRUE_MESSAGE(placed, msg);

    int x1 = sun.origin.x + 9;
    int y1 = sun.origin.y + 9;
    TEST_ASSERT_TRUE_MESSAGE(sun.origin.x >= 0 && x1 < RING_SCREEN_W, msg);
    TEST_ASSERT_TRUE_MESSAGE(sun.origin.y >= 0 && y1 < RING_SCREEN_H, msg);
    bool touches_panel = RING_W - 1 <= x1 && sun.origin.x <= RING_SCREEN_W - RING_W &&
                         RING_W - 1 <= y1 && sun.origin.y <= RING_SCREEN_H - RING_W;
    TEST_ASSERT_FALSE_MESSAGE(touches_panel, msg);
  }
}

void test_ring_point_should_move_along_the_midline_between_hours(void) {
  // Half past ten: halfway between the 10:00 and 11:00 ticks' middles.
  RingPoint p = ring_point(10 * 60 + 30);
  TEST_ASSERT_EQUAL_INT(RING_TOP, p.side);
  TEST_ASSERT_EQUAL_INT((42 + 71) * 60, p.pos);
  // The bottom runs right to left, the left side bottom to top.
  TEST_ASSERT_EQUAL_INT(RING_BOTTOM, ring_point(1 * 60).side);
  TEST_ASSERT_EQUAL_INT(71 * 120, ring_point(1 * 60).pos);
  TEST_ASSERT_EQUAL_INT(RING_LEFT, ring_point(7 * 60).side);
  TEST_ASSERT_EQUAL_INT(80 * 120, ring_point(7 * 60).pos);
  // Up to half an hour from a corner, the tick spacing holds: 09:30 is half a
  // gap (14.5px) before 10:00, 08:30 half a gap (17px) above 08:00. The hour
  // between takes the corner: 09:00 is the corner square's middle.
  TEST_ASSERT_EQUAL_INT(RING_TOP, ring_point(9 * 60 + 30).side);
  TEST_ASSERT_EQUAL_INT((42 * 2 - 29) * 60, ring_point(9 * 60 + 30).pos);
  TEST_ASSERT_EQUAL_INT(RING_LEFT, ring_point(8 * 60 + 30).side);
  TEST_ASSERT_EQUAL_INT((46 - 17) * 120, ring_point(8 * 60 + 30).pos);
  TEST_ASSERT_EQUAL_INT(6 * 120, ring_point(9 * 60).pos);
  // 08:59 is still on the left, under a pixel from the corner's middle.
  TEST_ASSERT_EQUAL_INT(RING_LEFT, ring_point(9 * 60 - 1).side);
  TEST_ASSERT_INT_WITHIN(120, 6 * 120, ring_point(9 * 60 - 1).pos);
  // Minutes past midnight wrap like any other.
  TEST_ASSERT_EQUAL_INT(ring_point(0).pos, ring_point(24 * 60).pos);
  TEST_ASSERT_EQUAL_INT(ring_point(23 * 60).pos, ring_point(-60).pos);
}

void test_ring_markers_should_span_the_ring_and_stay_on_screen(void) {
  for (int minute = 0; minute < 24 * 60; minute += 7) {
    GRect m = ring_marker_rect(minute);
    RingPoint p = ring_point(minute);
    bool across = p.side == RING_TOP || p.side == RING_BOTTOM;
    TEST_ASSERT_EQUAL_INT(across ? RING_W + 4 : RING_W, m.size.w);
    TEST_ASSERT_EQUAL_INT(across ? RING_W : RING_W + 4, m.size.h);
    TEST_ASSERT_TRUE(m.origin.x >= 0 && m.origin.x + m.size.w <= RING_SCREEN_W);
    TEST_ASSERT_TRUE(m.origin.y >= 0 && m.origin.y + m.size.h <= RING_SCREEN_H);
    // Flush with the screen's edge on one side and the panel on the other.
    if (p.side == RING_TOP) TEST_ASSERT_EQUAL_INT(0, m.origin.y);
    if (p.side == RING_BOTTOM) TEST_ASSERT_EQUAL_INT(RING_SCREEN_H - RING_W, m.origin.y);
    if (p.side == RING_LEFT) TEST_ASSERT_EQUAL_INT(0, m.origin.x);
    if (p.side == RING_RIGHT) TEST_ASSERT_EQUAL_INT(RING_SCREEN_W - RING_W, m.origin.x);
  }
  // 08:37 in December: on the left side, its place 23.6px down, so from row 16.
  GRect m = ring_marker_rect(8 * 60 + 37);
  TEST_ASSERT_EQUAL_INT(0, m.origin.x);
  TEST_ASSERT_EQUAL_INT(16, m.origin.y);
}

void test_ring_should_be_night_with_no_markers_without_a_location(void) {
  test_apply_theme();
  mock_clock_to(local_time_at(1, 15, 12, 0));
  render_canvas();
  TEST_ASSERT_EQUAL_INT(0, fills_of(GColorVividCerulean));
  TEST_ASSERT_EQUAL_INT(0, fills_of(GColorMelon));
  TEST_ASSERT_EQUAL_INT(0, fills_of(GColorChromeYellow));
  TEST_ASSERT_EQUAL_INT(GColorDukeBlue, fill_color_at(30, 5));
  TEST_ASSERT_EQUAL_INT(GColorDukeBlue, fill_color_at(5, 200));
  // The sun still shows, white at night: noon is the top's middle.
  TEST_ASSERT_EQUAL_INT(GColorWhite, fill_color_at(100, 6));
}

void test_ring_should_split_day_and_night_at_sunrise_and_sunset(void) {
  test_apply_theme();
  mock_clock_to(local_time_at(1, 15, 12, 0));
  set_daylight_six_to_six();
  render_canvas();
  // 09:00 to 15:00 is the top, 21:00 to 03:00 the bottom.
  TEST_ASSERT_EQUAL_INT(GColorVividCerulean, fill_color_at(30, 5));
  TEST_ASSERT_EQUAL_INT(GColorVividCerulean, fill_color_at(194, 46));
  TEST_ASSERT_EQUAL_INT(GColorDukeBlue, fill_color_at(100, 222));
  TEST_ASSERT_EQUAL_INT(GColorDukeBlue, fill_color_at(6, 200));
  // Sunrise on the left's middle, sunset on the right's.
  TEST_ASSERT_EQUAL_INT(GColorMelon, fill_color_at(6, 114));
  TEST_ASSERT_EQUAL_INT(GColorChromeYellow, fill_color_at(194, 114));
  // The sun at noon: yellow, with a black edge.
  TEST_ASSERT_EQUAL_INT(GColorYellow, fill_color_at(100, 6));
  TEST_ASSERT_EQUAL_INT(GColorBlack, fill_color_at(100, 1));
}

void test_marker_in_a_corner_should_keep_its_inner_edge(void) {
  test_apply_theme();
  mock_clock_to(local_time_at(1, 15, 12, 0));
  set_daylight_six_to_six();
  s_sun_times.rise = time_start_of_today() + 8 * 3600 + 50 * 60;
  render_canvas();
  // 08:50 is on the left, rows 6 to 21: above the panel (row 12) its inner
  // edge carries on the frame's line, x = 12 and 13, over the top's sky.
  TEST_ASSERT_EQUAL_INT(GColorMelon, fill_color_at(6, 10));
  TEST_ASSERT_EQUAL_INT((int)s_active_theme->frame, fill_color_at(12, 8));
  TEST_ASSERT_EQUAL_INT((int)s_active_theme->frame, fill_color_at(13, 8));
  TEST_ASSERT_EQUAL_INT(GColorVividCerulean, fill_color_at(14, 8));
  TEST_ASSERT_EQUAL_INT(GColorVividCerulean, fill_color_at(12, 4));
}

void test_sun_should_be_white_at_night(void) {
  test_apply_theme();
  mock_clock_to(local_time_at(1, 15, 0, 0));
  set_daylight_six_to_six();
  render_canvas();
  TEST_ASSERT_EQUAL_INT(GColorWhite, fill_color_at(100, 222));
}

void test_ring_should_wear_the_colours_from_the_settings(void) {
  test_apply_theme();
  s_settings_ring_day = 0xFF0000;
  s_settings_ring_night = 0x00FF00;
  s_settings_ring_sunrise = 0xFF00FF;
  s_settings_ring_sunset = 0x00FFFF;
  s_settings_ring_sun = 0x5500AA;
  s_settings_ring_moon = 0xAA5500;
  mock_clock_to(local_time_at(1, 15, 12, 0));
  set_daylight_six_to_six();
  render_canvas();
  TEST_ASSERT_EQUAL_INT(GColorFromHEX(0xFF0000), fill_color_at(30, 5));
  TEST_ASSERT_EQUAL_INT(GColorFromHEX(0x00FF00), fill_color_at(100, 222));
  TEST_ASSERT_EQUAL_INT(GColorFromHEX(0xFF00FF), fill_color_at(6, 114));
  TEST_ASSERT_EQUAL_INT(GColorFromHEX(0x00FFFF), fill_color_at(194, 114));
  TEST_ASSERT_EQUAL_INT(GColorFromHEX(0x5500AA), fill_color_at(100, 6));
  TEST_ASSERT_EQUAL_INT(0, fills_of(GColorVividCerulean) + fills_of(GColorDukeBlue));

  mock_clock_to(local_time_at(1, 15, 0, 0));
  render_canvas();
  TEST_ASSERT_EQUAL_INT(GColorFromHEX(0xAA5500), fill_color_at(100, 222));
}

void test_ring_should_be_all_day_or_all_night_with_no_markers_in_polar_days(void) {
  test_apply_theme();
  mock_clock_to(local_time_at(1, 15, 12, 0));
  s_sun_times = (SunTimes){.kind = SUN_ALWAYS_UP};
  render_canvas();
  TEST_ASSERT_EQUAL_INT(0, fills_of(GColorDukeBlue));
  TEST_ASSERT_EQUAL_INT(0, fills_of(GColorMelon) + fills_of(GColorChromeYellow));

  s_sun_times = (SunTimes){.kind = SUN_ALWAYS_DOWN};
  render_canvas();
  TEST_ASSERT_EQUAL_INT(0, fills_of(GColorVividCerulean));
  TEST_ASSERT_EQUAL_INT(0, fills_of(GColorMelon) + fills_of(GColorChromeYellow));
}

void test_ring_pixels_should_straddle_each_tick(void) {
  // The two columns of a top tick fall either side of its hour.
  for (int k = 0; k < 5; k++) {
    int hour = 10 + k;
    TEST_ASSERT_TRUE(ring_pixel_seconds(RING_X_TICKS[k], 5) < hour * 3600);
    TEST_ASSERT_TRUE(ring_pixel_seconds(RING_X_TICKS[k] + 1, 5) > hour * 3600);
  }
  // And of a right-hand tick, down the side.
  TEST_ASSERT_TRUE(ring_pixel_seconds(194, RING_Y_TICKS[2]) < 18 * 3600);
  TEST_ASSERT_TRUE(ring_pixel_seconds(194, RING_Y_TICKS[2] + 1) > 18 * 3600);
  // Across the ring the hour does not change: the cut is straight.
  for (int y = 0; y < RING_W; y++) {
    TEST_ASSERT_EQUAL_INT(ring_pixel_seconds(100, 0), ring_pixel_seconds(100, y));
  }
}

void test_ring_corners_should_split_along_the_diagonal(void) {
  // Top left: above the diagonal is past 09:00, below it before.
  for (int a = 0; a < RING_W; a++) {
    for (int b = a + 1; b < RING_W; b++) {
      TEST_ASSERT_TRUE(ring_pixel_seconds(b, a) >= 9 * 3600);
      TEST_ASSERT_TRUE(ring_pixel_seconds(a, b) <= 9 * 3600);
    }
  }
  // Bottom right: 21:00 the same way, from 20:xx up the side to 21:xx along
  // the bottom.
  TEST_ASSERT_TRUE(ring_pixel_seconds(RING_SCREEN_W - 2, RING_SCREEN_H - 8) <= 21 * 3600);
  TEST_ASSERT_TRUE(ring_pixel_seconds(RING_SCREEN_W - 8, RING_SCREEN_H - 2) >= 21 * 3600);
  // The outermost corner pixel takes the corner's own hour.
  TEST_ASSERT_EQUAL_INT(9 * 3600, ring_pixel_seconds(0, 0));
}

int main(void) {
  UNITY_BEGIN();
  run_shared_tests();
  RUN_TEST(test_canvas_should_draw_the_clock_centred_in_primary_ink);
  RUN_TEST(test_ring_sun_should_sit_on_every_hour_tick);
  RUN_TEST(test_ring_point_should_move_along_the_midline_between_hours);
  RUN_TEST(test_ring_markers_should_span_the_ring_and_stay_on_screen);
  RUN_TEST(test_ring_should_be_night_with_no_markers_without_a_location);
  RUN_TEST(test_ring_should_split_day_and_night_at_sunrise_and_sunset);
  RUN_TEST(test_marker_in_a_corner_should_keep_its_inner_edge);
  RUN_TEST(test_sun_should_be_white_at_night);
  RUN_TEST(test_ring_should_wear_the_colours_from_the_settings);
  RUN_TEST(test_ring_should_be_all_day_or_all_night_with_no_markers_in_polar_days);
  RUN_TEST(test_ring_pixels_should_straddle_each_tick);
  RUN_TEST(test_ring_corners_should_split_along_the_diagonal);
  return UNITY_END();
}
