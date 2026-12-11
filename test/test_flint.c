#include "unity/src/unity.h"
#include "pebble.h"

// The app built for flint's black-and-white 144x168 screen, one translation
// unit: the shared tests, then flint's own.
#include "../src/c/data.c"
#include "../src/c/ring.c"
#include "../src/c/ring_round.c"
#include "../src/c/digits.c"
#include "../src/c/fuzzy.c"
#include "../src/c/complication.c"
#include "../src/c/theme.c"
#include "../src/c/status.c"
#include "../src/c/drawing.c"
#include "../src/c/messaging.c"
#include "../src/c/main.c"

#include "shared_tests.c"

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

static void set_clock(int hour, int minute) {
  mock_time_offset = 0;
  mock_time_offset = time_start_of_today() + hour * 3600 + minute * 60 - time(NULL);
}

void test_fuzzy_phrase_should_round_to_the_nearest_quarter(void) {
  const struct {
    int hour, minute, quarter, spoken;
  } cases[] = {{14, 53, 0, 3}, {15, 7, 0, 3},  {15, 8, 1, 3},  {15, 22, 1, 3},
               {15, 23, 2, 4}, {15, 37, 2, 4}, {15, 38, 3, 4}, {15, 52, 3, 4},
               {23, 53, 0, 0}, {0, 0, 0, 0},   {11, 30, 2, 0}, {12, 15, 1, 0}};
  for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    int quarter = -1, spoken = -1;
    fuzzy_phrase(cases[i].hour, cases[i].minute, &quarter, &spoken);
    TEST_ASSERT_EQUAL_INT(cases[i].quarter, quarter);
    TEST_ASSERT_EQUAL_INT(cases[i].spoken, spoken);
  }
}

void test_minute_bar_should_fill_a_part_per_minute_of_the_phrase(void) {
  const int minutes[] = {53, 55, 0, 5, 7, 8, 22, 23};
  const int parts[] = {1, 3, 8, 13, 15, 1, 15, 1};
  for (int i = 0; i < 8; i++) TEST_ASSERT_EQUAL_INT(parts[i], fuzzy_parts(minutes[i]));
}

void test_unpack_should_undo_the_row_xor_and_the_runs(void) {
  // Four bytes as they are, then a run of three zeros.
  const uint8_t packed[] = {3, 0x01, 0x80, 0x01, 0x00, 128, 0x00};
  uint8_t out[6];
  memset(out, 0xAA, sizeof(out));
  fuzzy_unpack(packed, sizeof(packed), out, 2, 3);
  const uint8_t want[] = {0x01, 0x80, 0x00, 0x80, 0x00, 0x80};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(want, out, sizeof(want));
}

// A picture whose first row is all ink.
static const uint8_t kFirstRowInk[] = {128 + WORDS_STRIDE - 3, 0xFF};

void test_canvas_should_draw_the_phrase_for_the_time_in_primary_ink(void) {
  mock_resource_data = kFirstRowInk;
  mock_resource_size = sizeof(kFirstRowInk);
  set_clock(15, 23);  // half vier
  render_canvas();
  TEST_ASSERT_EQUAL_UINT32(WORDS_RESOURCE(2, 4), mock_resource_last_id);
  bool found = false;
  for (int i = 0; i < mock_fill_rect_count; i++) {
    GRect r = mock_fill_rects[i];
    if (r.origin.x == WORDS_X && r.origin.y == WORDS_Y && r.size.w == WORDS_W && r.size.h == 1) {
      TEST_ASSERT_TRUE(gcolor_equal(mock_fill_rect_colors[i], s_active_theme->text_primary));
      found = true;
    }
  }
  TEST_ASSERT_TRUE(found);
}

void test_words_and_bar_should_stay_inside_the_panel_without_ticks(void) {
  mock_resource_data = kFirstRowInk;
  mock_resource_size = sizeof(kFirstRowInk);
  set_clock(9, 59);
  render_canvas();
  GRect p = PANEL_RECT;
  int inside = 0;
  for (int i = 0; i < mock_fill_rect_count; i++) {
    GRect r = mock_fill_rects[i];
    bool in_frame = r.origin.x >= p.origin.x + PANEL_FRAME_PX &&
                    r.origin.y >= p.origin.y + PANEL_FRAME_PX &&
                    r.origin.x + r.size.w <= p.origin.x + p.size.w - PANEL_FRAME_PX &&
                    r.origin.y + r.size.h <= p.origin.y + p.size.h - PANEL_FRAME_PX;
    if (!in_frame) continue;
    inside++;
    // Nothing touches the frame: no hour ticks, and the words and the bar
    // keep their distance.
    TEST_ASSERT_TRUE(r.origin.x >= IN_X0 + 3 && r.origin.x + r.size.w <= IN_X1 - 3);
    TEST_ASSERT_TRUE(r.origin.y >= IN_Y0 + 3 && r.origin.y + r.size.h <= IN_Y1 - 3);
    TEST_ASSERT_TRUE(inside_panel(r));
  }
  TEST_ASSERT_TRUE(inside > 15);
  TEST_ASSERT_EQUAL_INT(0, mock_text_run_count);
}

void test_minute_bar_should_show_full_parts_up_to_now(void) {
  set_clock(15, 10);  // the third minute of kwart over drie
  render_canvas();
  int full = 0, empty = 0;
  for (int i = 0; i < mock_fill_rect_count; i++) {
    GRect r = mock_fill_rects[i];
    if (r.origin.y + r.size.h != BAR_BOTTOM) continue;
    if (r.size.h == 7) full++;
    if (r.size.h == 2) empty++;
  }
  TEST_ASSERT_EQUAL_INT(3, full);
  TEST_ASSERT_EQUAL_INT(12, empty);
}

void test_minute_bar_should_step_aside_for_quick_view(void) {
  s_quick_view_active = true;
  set_clock(15, 9);
  render_canvas();
  for (int i = 0; i < mock_fill_rect_count; i++) {
    GRect r = mock_fill_rects[i];
    TEST_ASSERT_FALSE(r.origin.y + r.size.h == BAR_BOTTOM && r.origin.x >= IN_X0 &&
                      r.origin.x < IN_X1);
  }
}

int main(void) {
  UNITY_BEGIN();
  run_shared_tests();
  RUN_TEST(test_themes_should_be_black_and_white);
  RUN_TEST(test_ring_should_keep_its_own_colours_whatever_the_settings);
  RUN_TEST(test_markers_should_be_thin_white_bars);
  RUN_TEST(test_fuzzy_phrase_should_round_to_the_nearest_quarter);
  RUN_TEST(test_minute_bar_should_fill_a_part_per_minute_of_the_phrase);
  RUN_TEST(test_unpack_should_undo_the_row_xor_and_the_runs);
  RUN_TEST(test_canvas_should_draw_the_phrase_for_the_time_in_primary_ink);
  RUN_TEST(test_words_and_bar_should_stay_inside_the_panel_without_ticks);
  RUN_TEST(test_minute_bar_should_show_full_parts_up_to_now);
  RUN_TEST(test_minute_bar_should_step_aside_for_quick_view);
  return UNITY_END();
}
