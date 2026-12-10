#include "unity/src/unity.h"
#include "pebble.h"

// The app built for flint's black-and-white 144x168, one translation unit
// like test_watchface.c. Only what differs from emery is tested here.
#include "../src/c/data.c"
#include "../src/c/ring.c"
#include "../src/c/digits.c"
#include "../src/c/complication.c"
#include "../src/c/theme.c"
#include "../src/c/status.c"
#include "../src/c/drawing.c"
#include "../src/c/messaging.c"
#include "../src/c/main.c"

void setUp(void) {
  mock_reset();
  s_settings_theme = THEME_SETTING_INK;
  apply_theme();
}

void tearDown(void) {}

static void render_canvas(void) {
  mock_text_runs_reset();
  mock_fill_rect_reset();
  canvas_update_proc(NULL, NULL);
}

// The colour the last fill covering (x, y) painted, or -1 for none.
static int fill_color_at(int x, int y) {
  for (int i = mock_fill_rect_count - 1; i >= 0; i--) {
    GRect r = mock_fill_rects[i];
    if (x >= r.origin.x && x < r.origin.x + r.size.w && y >= r.origin.y &&
        y < r.origin.y + r.size.h) {
      return (int)mock_fill_rect_colors[i];
    }
  }
  return -1;
}

static bool is_black_or_white(GColor c) {
  return gcolor_equal(c, GColorBlack) || gcolor_equal(c, GColorWhite);
}

void test_themes_should_be_black_and_white(void) {
  const WatchTheme* themes[] = {&s_theme_ink, &s_theme_paper};
  for (unsigned i = 0; i < sizeof(themes) / sizeof(themes[0]); i++) {
    const WatchTheme* t = themes[i];
    GColor inks[] = {t->frame,        t->text_primary,  t->text_secondary, t->mark,
                     t->status_green, t->status_yellow, t->status_red};
    TEST_ASSERT_TRUE(is_black_or_white(t->center_bg));
    for (unsigned k = 0; k < sizeof(inks) / sizeof(inks[0]); k++) {
      TEST_ASSERT_TRUE(is_black_or_white(inks[k]));
      TEST_ASSERT_FALSE(gcolor_equal(inks[k], t->center_bg));
    }
  }
}

void test_ring_should_keep_its_own_colours_whatever_the_settings(void) {
  s_settings_ring_day = 0xFF0000;
  s_settings_ring_night = 0x00FF00;
  s_settings_ring_sunrise = 0x000000;
  s_settings_ring_sunset = 0x000000;
  s_settings_ring_sun = 0x000000;
  mock_time_offset = time_start_of_today() + 12 * 3600 - (time(NULL) - mock_time_offset);
  s_sun_times = (SunTimes){.kind = SUN_RISES_AND_SETS,
                           .rise = time_start_of_today() + 6 * 3600,
                           .set = time_start_of_today() + 18 * 3600};
  render_canvas();
  // Day over the top, night along the bottom, the markers in the middle of
  // the sides, the sun at noon in the top's middle.
  TEST_ASSERT_EQUAL_INT(GColorLightGray, fill_color_at(30, 3));
  TEST_ASSERT_EQUAL_INT(GColorBlack, fill_color_at(30, 164));
  TEST_ASSERT_EQUAL_INT(GColorWhite, fill_color_at(3, 84));
  TEST_ASSERT_EQUAL_INT(GColorWhite, fill_color_at(140, 84));
  TEST_ASSERT_EQUAL_INT(GColorWhite, fill_color_at(72, 4));
}

void test_markers_should_be_thin_white_bars(void) {
  s_sun_times = (SunTimes){.kind = SUN_RISES_AND_SETS,
                           .rise = time_start_of_today() + 6 * 3600,
                           .set = time_start_of_today() + 18 * 3600};
  render_canvas();
  GRect m = ring_marker_rect(6 * 60);
  TEST_ASSERT_EQUAL_INT(RING_W, m.size.w);
  TEST_ASSERT_EQUAL_INT(4, m.size.h);
  for (int y = m.origin.y; y < m.origin.y + m.size.h; y++) {
    TEST_ASSERT_EQUAL_INT(GColorWhite, fill_color_at(0, y));
    TEST_ASSERT_EQUAL_INT(GColorWhite, fill_color_at(RING_W - 1, y));
  }
  TEST_ASSERT_EQUAL_INT(GColorLightGray, fill_color_at(3, m.origin.y - 1));
  TEST_ASSERT_EQUAL_INT(GColorBlack, fill_color_at(3, m.origin.y + m.size.h));
}

// Inside the panel's frame.
static bool inside_panel(GRect r) {
  return r.origin.x >= IN_X0 && r.origin.y >= IN_Y0 && r.origin.x + r.size.w <= IN_X1 &&
         r.origin.y + r.size.h <= IN_Y1;
}

void test_windows_should_fit_the_panel_side_by_side(void) {
  for (int i = 0; i < NUM_SLOTS; i++) {
    TEST_ASSERT_TRUE(inside_panel(s_complication_slots[i].box_rect));
  }
  for (int row = 0; row < 2; row++) {
    for (int i = 0; i < 2; i++) {
      GRect a = s_complication_slots[3 * row + i].box_rect;
      GRect b = s_complication_slots[3 * row + i + 1].box_rect;
      TEST_ASSERT_TRUE(a.origin.x + a.size.w <= b.origin.x);
    }
  }
  GRect top = s_complication_slots[SLOT_IDX_TOP_LEFT].box_rect;
  TEST_ASSERT_TRUE(top.origin.y + top.size.h <= CLOCK_Y);
  TEST_ASSERT_TRUE(DATE_Y + 22 <= BOTTOM_ROW_Y);
}

void test_clock_should_be_the_system_leco(void) {
  snprintf(s_time_text, sizeof(s_time_text), "%s", "08:45");
  render_canvas();
  int at = -1;
  for (int i = 0; i < mock_text_run_count; i++) {
    if (strcmp(mock_text_runs[i], "08:45") == 0) at = i;
  }
  TEST_ASSERT_TRUE(at >= 0);
  TEST_ASSERT_EQUAL_STRING(FONT_KEY_LECO_38_BOLD_NUMBERS, mock_text_run_fonts[at]);
  // No digits drawn as rectangles: nothing is filled in the clock's band
  // between the frame's ticks.
  for (int i = 0; i < mock_fill_rect_count; i++) {
    GRect r = mock_fill_rects[i];
    bool in_band = r.origin.y >= CLOCK_Y && r.origin.y < CLOCK_Y + CLOCK_FONT.line_h;
    bool off_ticks = r.origin.x >= IN_X0 + 8 && r.origin.x < IN_X1 - 8;
    TEST_ASSERT_FALSE(in_band && off_ticks);
  }
}

void test_every_text_should_stay_inside_the_panel(void) {
  snprintf(s_time_text, sizeof(s_time_text), "%s", "23:59");
  s_step_count = 12345;
  s_sleep_seconds = 8 * 3600 + 23 * 60;
  render_canvas();
  TEST_ASSERT_TRUE(mock_text_run_count > 0);
  for (int i = 0; i < mock_text_run_count; i++) {
    TEST_ASSERT_TRUE_MESSAGE(inside_panel(mock_text_run_boxes[i]), mock_text_runs[i]);
  }
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_themes_should_be_black_and_white);
  RUN_TEST(test_ring_should_keep_its_own_colours_whatever_the_settings);
  RUN_TEST(test_markers_should_be_thin_white_bars);
  RUN_TEST(test_windows_should_fit_the_panel_side_by_side);
  RUN_TEST(test_clock_should_be_the_system_leco);
  RUN_TEST(test_every_text_should_stay_inside_the_panel);
  return UNITY_END();
}
