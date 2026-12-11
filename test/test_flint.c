#include "unity/src/unity.h"
#include "pebble.h"

// The app built for the Pebble 2 Duo's black-and-white 144x168 screen as one
// translation unit, then its tests.
#include "../src/c/data.c"
#include "../src/c/ring.c"
#include "../src/c/fuzzy.c"
#include "../src/c/theme.c"
#include "../src/c/drawing.c"
#include "../src/c/messaging.c"
#include "../src/c/main.c"

void tearDown(void) {}

// Every global the single-TU build can see, back to its power-on value. New
// globals are reset here: added to data.c/main.c/drawing.c means added below.
static void reset_all_state(void) {
  mock_reset();

  s_settings_theme = THEME_SETTING_INK;
  s_settings_night_theme = 0;

  s_longitude = LONGITUDE_NONE;
  s_latitude = LATITUDE_NONE;
  s_solar_elevation = 0;
  s_sun_times = (SunTimes){.kind = SUN_UNKNOWN};
  memset(&s_sun_times_for, 0, sizeof(s_sun_times_for));
  s_quick_view_active = false;
  s_words_shown = 0;
  memset(s_words, 0, sizeof(s_words));

  s_time_text[0] = '\0';
  s_canvas_layer = NULL;
  s_main_window = NULL;
  reset_ui_snapshot();

  s_active_theme = &s_theme_ink;
}

void setUp(void) {
  reset_all_state();
}

static const WatchTheme* all_themes[] = {&s_theme_ink, &s_theme_paper};

void test_render_gate_should_go_silent_when_nothing_changes(void) {
  main_window_load(NULL);
  mock_mark_dirty_count = 0;

  request_ui_redraw();  // cold: cleared snapshot differs, applies once
  int marks = mock_mark_dirty_count;

  request_ui_redraw();
  request_ui_redraw();
  TEST_ASSERT_EQUAL_INT(marks, mock_mark_dirty_count);
}

void test_quick_view_did_change_should_gate_and_restore(void) {
  main_window_load(NULL);
  request_ui_redraw();  // baseline full apply
  int marks = mock_mark_dirty_count;

  mock_unobstructed_bounds = GRect(0, 0, 200, 184);  // Quick View over the bottom row
  quick_view_did_change(NULL);
  TEST_ASSERT_TRUE(s_quick_view_active);
  // The render is scheduled purely off the obstruction change — no text moved.
  TEST_ASSERT_EQUAL_INT(marks + 1, mock_mark_dirty_count);

  quick_view_did_change(NULL);  // same unobstructed area: no-op
  TEST_ASSERT_TRUE(s_quick_view_active);
  TEST_ASSERT_EQUAL_INT(marks + 1, mock_mark_dirty_count);

  mock_unobstructed_bounds = GRect(0, 0, 200, 228);  // Quick View drops
  quick_view_did_change(NULL);
  TEST_ASSERT_FALSE(s_quick_view_active);
  TEST_ASSERT_EQUAL_INT(marks + 2, mock_mark_dirty_count);
}

static void render_canvas(void) {
  mock_text_runs_reset();
  mock_fill_rect_reset();
  canvas_update_proc(NULL, NULL);
}

void test_tuple_get_int_should_parse_strings_and_ints(void) {
  // We mock a tuple since we know its memory layout
  uint8_t buffer1[sizeof(Tuple) + 8];
  Tuple* t1 = (Tuple*)buffer1;
  t1->type = TUPLE_CSTRING;
  strcpy(t1->value->cstring, "42");
  TEST_ASSERT_EQUAL_INT(42, tuple_get_int(t1));

  uint8_t buffer2[sizeof(Tuple) + 4];
  Tuple* t2 = (Tuple*)buffer2;
  t2->type = TUPLE_INT;
  t2->length = 4;
  t2->value->int32 = 1234;
  TEST_ASSERT_EQUAL_INT(1234, tuple_get_int(t2));

  TEST_ASSERT_EQUAL_INT(0, tuple_get_int(NULL));
}

void test_tuple_get_int_should_parse_every_wire_width(void) {
  // Clay/AppMessage deliver whichever integer width fits the value; the
  // parser must honor 1-, 2- and 4-byte arms of both signednesses.
  mock_dict_reset();
  mock_dict_add_int_width(MESSAGE_KEY_SLOT_1, 5, 1);
  TEST_ASSERT_EQUAL_INT(5, tuple_get_int(dict_find(NULL, MESSAGE_KEY_SLOT_1)));

  mock_dict_reset();
  mock_dict_add_int_width(MESSAGE_KEY_SLOT_1, 2000, 2);
  TEST_ASSERT_EQUAL_INT(2000, tuple_get_int(dict_find(NULL, MESSAGE_KEY_SLOT_1)));

  mock_dict_reset();
  mock_dict_add_int_width(MESSAGE_KEY_SLOT_1, 70000, 4);
  TEST_ASSERT_EQUAL_INT(70000, tuple_get_int(dict_find(NULL, MESSAGE_KEY_SLOT_1)));

  mock_dict_reset();
  mock_dict_add_uint_width(MESSAGE_KEY_SLOT_1, 200, 1);
  TEST_ASSERT_EQUAL_INT(200, tuple_get_int(dict_find(NULL, MESSAGE_KEY_SLOT_1)));

  mock_dict_reset();
  mock_dict_add_uint_width(MESSAGE_KEY_SLOT_1, 600, 2);
  TEST_ASSERT_EQUAL_INT(600, tuple_get_int(dict_find(NULL, MESSAGE_KEY_SLOT_1)));

  mock_dict_reset();
  mock_dict_add_cstring(MESSAGE_KEY_SLOT_1, "1234");
  TEST_ASSERT_EQUAL_INT(1234, tuple_get_int(dict_find(NULL, MESSAGE_KEY_SLOT_1)));

  // A width nobody sends reads as 0, not garbage.
  mock_dict_reset();
  mock_dict_add_int_width(MESSAGE_KEY_SLOT_1, 33, 8);
  TEST_ASSERT_EQUAL_INT(0, tuple_get_int(dict_find(NULL, MESSAGE_KEY_SLOT_1)));
}

void test_tuple_get_int_should_read_a_four_byte_unsigned(void) {
  mock_dict_reset();
  mock_dict_add_uint_width(MESSAGE_KEY_SLOT_1, 70000, 4);
  TEST_ASSERT_EQUAL_INT(70000, tuple_get_int(dict_find(NULL, MESSAGE_KEY_SLOT_1)));
  mock_dict_reset();
  mock_dict_add_int_width(MESSAGE_KEY_SLOT_1, -70000, 4);
  TEST_ASSERT_EQUAL_INT(-70000, tuple_get_int(dict_find(NULL, MESSAGE_KEY_SLOT_1)));
}

void test_determine_theme_should_handle_all_configurations(void) {
  TEST_ASSERT_EQUAL_PTR(&s_theme_ink, determine_theme(THEME_SETTING_INK));
  TEST_ASSERT_EQUAL_PTR(&s_theme_ink, determine_theme(1));
  TEST_ASSERT_EQUAL_PTR(&s_theme_paper, determine_theme(THEME_SETTING_PAPER));
  TEST_ASSERT_EQUAL_PTR(&s_theme_paper, determine_theme(2));

  // Unrecognized values fall back to Ink, never NULL: a stale persisted
  // setting must still resolve to a palette.
  for (int v = -1; v <= 99; v++) {
    if (v == THEME_SETTING_PAPER) continue;
    TEST_ASSERT_EQUAL_PTR(&s_theme_ink, determine_theme(v));
  }
}

void test_pick_theme_setting_should_go_night_only_below_the_horizon(void) {
  TEST_ASSERT_EQUAL_INT(3, pick_theme_setting(1, 3, true, -84));
  TEST_ASSERT_EQUAL_INT(3, pick_theme_setting(1, 3, true, -5000));
  // -0.833 degrees exactly is still day; the sun has to be below it.
  TEST_ASSERT_EQUAL_INT(1, pick_theme_setting(1, 3, true, -83));
  TEST_ASSERT_EQUAL_INT(1, pick_theme_setting(1, 3, true, 0));
  TEST_ASSERT_EQUAL_INT(1, pick_theme_setting(1, 3, true, 4500));
}

void test_pick_theme_setting_should_stay_day_without_a_location_or_a_night_theme(void) {
  TEST_ASSERT_EQUAL_INT(1, pick_theme_setting(1, 3, false, -5000));
  TEST_ASSERT_EQUAL_INT(1, pick_theme_setting(1, 0, true, -5000));
  // A night theme equal to the day one changes nothing.
  TEST_ASSERT_EQUAL_INT(1, pick_theme_setting(1, 1, true, -5000));
}

void test_apply_theme_should_follow_the_elevation_and_the_known_location(void) {
  s_settings_theme = THEME_SETTING_PAPER;
  s_settings_night_theme = THEME_SETTING_INK;
  s_latitude = 6017;
  s_longitude = 2494;
  s_solar_elevation = -2000;
  apply_theme();
  TEST_ASSERT_EQUAL_PTR(&s_theme_ink, s_active_theme);
  s_solar_elevation = 2000;
  apply_theme();
  TEST_ASSERT_EQUAL_PTR(&s_theme_paper, s_active_theme);
  s_solar_elevation = -2000;
  s_latitude = LATITUDE_NONE;
  apply_theme();
  TEST_ASSERT_EQUAL_PTR(&s_theme_paper, s_active_theme);
  s_latitude = 6017;
  s_longitude = LONGITUDE_NONE;
  apply_theme();
  TEST_ASSERT_EQUAL_PTR(&s_theme_paper, s_active_theme);
}

void test_refresh_state_should_pick_the_theme_from_the_elevation_it_just_computed(void) {
  s_settings_theme = THEME_SETTING_PAPER;
  s_settings_night_theme = THEME_SETTING_INK;
  s_latitude = 6017;
  s_longitude = 2494;
  time_t now = time(NULL);
  // Stale in the opposite direction from the real one: the theme must not
  // trail the elevation by a refresh.
  s_solar_elevation = compute_solar_elevation(now, 6017, 2494) < SUNSET_ELEVATION ? 2000 : -2000;
  refresh_state();
  bool night = compute_solar_elevation(now, 6017, 2494) < SUNSET_ELEVATION;
  TEST_ASSERT_EQUAL_PTR(night ? &s_theme_ink : &s_theme_paper, s_active_theme);
}

void test_refresh_state_should_not_compute_the_elevation_without_a_location(void) {
  s_solar_elevation = 1234;
  refresh_state();
  TEST_ASSERT_EQUAL_INT(1234, s_solar_elevation);
  s_latitude = 6017;  // half a position is still none
  refresh_state();
  TEST_ASSERT_EQUAL_INT(1234, s_solar_elevation);
}

static time_t utc_at(int year, int month, int day, int hour, int minute) {
  struct tm t = {.tm_year = year - 1900,
                 .tm_mon = month - 1,
                 .tm_mday = day,
                 .tm_hour = hour,
                 .tm_min = minute};
  return timegm(&t);
}

void test_inbox_should_persist_the_longitude_and_load_it_back(void) {
  mock_persist_reset();
  mock_dict_reset();
  mock_dict_add_int(MESSAGE_KEY_LONGITUDE, -7398);
  inbox_received_callback(NULL, NULL);
  TEST_ASSERT_EQUAL_INT(-7398, s_longitude);
  TEST_ASSERT_EQUAL_INT(-7398, persist_read_int(PERSIST_KEY_LONGITUDE));

  s_longitude = LONGITUDE_NONE;
  load_longitude();
  TEST_ASSERT_EQUAL_INT(-7398, s_longitude);
}

void test_inbox_should_drop_an_impossible_longitude(void) {
  mock_persist_reset();
  mock_dict_reset();
  mock_dict_add_int(MESSAGE_KEY_LONGITUDE, 18001);
  inbox_received_callback(NULL, NULL);
  TEST_ASSERT_EQUAL_INT(LONGITUDE_NONE, s_longitude);
}

void test_load_longitude_should_keep_the_sentinel_when_nothing_was_stored(void) {
  mock_persist_reset();
  load_longitude();
  TEST_ASSERT_EQUAL_INT(LONGITUDE_NONE, s_longitude);
}

void test_a_location_message_should_place_the_sun_at_once(void) {
  mock_dict_reset();
  mock_dict_add_int(MESSAGE_KEY_LATITUDE, 5237);
  mock_dict_add_int(MESSAGE_KEY_LONGITUDE, 490);
  inbox_received_callback(NULL, NULL);
  TEST_ASSERT_TRUE(location_known());
  TEST_ASSERT_EQUAL_INT(compute_solar_elevation(time(NULL), 5237, 490), s_solar_elevation);
}

// Elevations from NOAA's solar calculator equations.
typedef struct {
  time_t utc;
  int latitude;
  int longitude;
  int elevation;
} SolarReading;

static SolarReading solar_readings(int i) {
  const SolarReading readings[] = {
      {utc_at(2026, 10, 18, 9, 0), 6017, 2494, 1895},
      {utc_at(2026, 6, 21, 10, 20), 6017, 2494, 5327},
      {utc_at(2026, 12, 21, 10, 20), 6017, 2494, 639},
      {utc_at(2026, 12, 21, 22, 20), 6017, 2494, -5327},
      {utc_at(2026, 6, 21, 22, 20), 6017, 2494, -639},
      {utc_at(2026, 3, 20, 12, 7), 0, 0, 8988},
      {utc_at(2026, 10, 18, 15, 0), -3387, 15121, -4243},
      {utc_at(2026, 10, 18, 20, 0), 4071, -7401, 2180},
  };
  return readings[i];
}

void test_compute_solar_elevation_should_match_the_reference_readings(void) {
  for (int i = 0; i < 8; i++) {
    SolarReading r = solar_readings(i);
    int elevation = compute_solar_elevation(r.utc, r.latitude, r.longitude);
    TEST_ASSERT_INT_WITHIN_MESSAGE(15, r.elevation, elevation, "reading out of tolerance");
  }
}

void test_compute_solar_elevation_should_stay_within_bounds_all_year(void) {
  for (int day = 0; day < 366; day += 5) {
    for (int hour = 0; hour < 24; hour++) {
      time_t utc = utc_at(2026, 1, 1, hour, 0) + (time_t)day * 86400;
      const int latitudes[] = {-9000, -3387, 0, 6017, 9000};
      for (unsigned i = 0; i < sizeof(latitudes) / sizeof(latitudes[0]); i++) {
        int elevation = compute_solar_elevation(utc, latitudes[i], 2494);
        TEST_ASSERT_TRUE(elevation >= -9000 && elevation <= 9000);
      }
    }
  }
}

typedef struct {
  const char* place;
  time_t near;
  int latitude;
  int longitude;
  time_t rise;
  time_t set;
} SunTimesReading;

static SunTimesReading sun_times_readings(int i) {
  const SunTimesReading readings[] = {
      {"Amsterdam, December", utc_at(2026, 12, 8, 11, 0), 5237, 490, utc_at(2026, 12, 8, 7, 37),
       utc_at(2026, 12, 8, 15, 27) + 30},
      {"Amsterdam, June", utc_at(2026, 6, 21, 10, 0), 5237, 490, utc_at(2026, 6, 21, 3, 18) + 10,
       utc_at(2026, 6, 21, 20, 6) + 30},
      {"Helsinki, equinox", utc_at(2026, 3, 20, 10, 0), 6017, 2494, utc_at(2026, 3, 20, 4, 22) + 20,
       utc_at(2026, 3, 20, 16, 34) + 40},
      {"Sydney", utc_at(2026, 10, 18, 1, 0), -3387, 15121, utc_at(2026, 10, 17, 19, 10) + 40,
       utc_at(2026, 10, 18, 8, 10) + 50},
      {"New York", utc_at(2026, 10, 18, 16, 0), 4071, -7401, utc_at(2026, 10, 18, 11, 10) + 40,
       utc_at(2026, 10, 18, 22, 11) + 10},
  };
  return readings[i];
}

void test_compute_sun_times_should_match_the_reference_times(void) {
  for (int i = 0; i < 5; i++) {
    SunTimesReading r = sun_times_readings(i);
    SunTimes times = compute_sun_times(r.near, r.latitude, r.longitude);
    TEST_ASSERT_EQUAL_INT_MESSAGE(SUN_RISES_AND_SETS, times.kind, r.place);
    TEST_ASSERT_INT_WITHIN_MESSAGE(30, r.rise, times.rise, r.place);
    TEST_ASSERT_INT_WITHIN_MESSAGE(30, r.set, times.set, r.place);
  }
}

void test_compute_sun_times_should_find_the_same_day_from_any_hour_of_it(void) {
  SunTimesReading r = sun_times_readings(0);
  SunTimes at_noon = compute_sun_times(r.near, r.latitude, r.longitude);
  for (int hours = -11; hours <= 11; hours++) {
    SunTimes times = compute_sun_times(r.near + hours * 3600, r.latitude, r.longitude);
    TEST_ASSERT_INT_WITHIN(30, at_noon.rise, times.rise);
    TEST_ASSERT_INT_WITHIN(30, at_noon.set, times.set);
  }
}

void test_compute_sun_times_should_call_polar_days_all_day_or_all_night(void) {
  // Tromsø: the polar night in December, the midnight sun in June.
  TEST_ASSERT_EQUAL_INT(SUN_ALWAYS_DOWN,
                        compute_sun_times(utc_at(2026, 12, 8, 11, 0), 6965, 1896).kind);
  TEST_ASSERT_EQUAL_INT(SUN_ALWAYS_UP,
                        compute_sun_times(utc_at(2026, 6, 21, 10, 0), 6965, 1896).kind);
  // And at the other pole, the other way round.
  TEST_ASSERT_EQUAL_INT(SUN_ALWAYS_UP,
                        compute_sun_times(utc_at(2026, 12, 8, 12, 0), -7785, 16667).kind);
  TEST_ASSERT_EQUAL_INT(SUN_ALWAYS_DOWN,
                        compute_sun_times(utc_at(2026, 6, 21, 12, 0), -7785, 16667).kind);
}

void test_refresh_state_should_keep_todays_sun_times_for_the_location(void) {
  refresh_state();
  TEST_ASSERT_EQUAL_INT(SUN_UNKNOWN, s_sun_times.kind);

  s_latitude = 5237;
  s_longitude = 490;
  refresh_state();
  SunTimes want = compute_sun_times(time_start_of_today() + 12 * 60 * 60, 5237, 490);
  TEST_ASSERT_EQUAL_INT(want.kind, s_sun_times.kind);
  TEST_ASSERT_EQUAL_INT(want.rise, s_sun_times.rise);
  TEST_ASSERT_EQUAL_INT(want.set, s_sun_times.set);

  // A new position counts at once, not tomorrow.
  s_latitude = 6965;
  s_longitude = 1896;
  refresh_state();
  want = compute_sun_times(time_start_of_today() + 12 * 60 * 60, 6965, 1896);
  TEST_ASSERT_EQUAL_INT(want.kind, s_sun_times.kind);
  TEST_ASSERT_EQUAL_INT(want.rise, s_sun_times.rise);

  // So does a new day.
  mock_time_offset += 24 * 60 * 60;
  refresh_state();
  want = compute_sun_times(time_start_of_today() + 12 * 60 * 60, 6965, 1896);
  TEST_ASSERT_EQUAL_INT(want.kind, s_sun_times.kind);
  TEST_ASSERT_EQUAL_INT(want.rise, s_sun_times.rise);

  s_longitude = LONGITUDE_NONE;
  refresh_state();
  TEST_ASSERT_EQUAL_INT(SUN_UNKNOWN, s_sun_times.kind);
}

void test_refresh_state_should_compute_the_solar_elevation(void) {
  s_latitude = 6017;
  s_longitude = 2494;
  refresh_state();
  TEST_ASSERT_EQUAL_INT(compute_solar_elevation(time(NULL), 6017, 2494), s_solar_elevation);
}

void test_inbox_should_persist_the_latitude_and_load_it_back(void) {
  mock_persist_reset();
  mock_dict_reset();
  mock_dict_add_int(MESSAGE_KEY_LATITUDE, -3387);
  inbox_received_callback(NULL, NULL);
  TEST_ASSERT_EQUAL_INT(-3387, s_latitude);
  TEST_ASSERT_EQUAL_INT(-3387, persist_read_int(PERSIST_KEY_LATITUDE));

  s_latitude = LATITUDE_NONE;
  load_latitude();
  TEST_ASSERT_EQUAL_INT(-3387, s_latitude);
}

void test_inbox_should_drop_an_impossible_latitude(void) {
  mock_persist_reset();
  mock_dict_reset();
  mock_dict_add_int(MESSAGE_KEY_LATITUDE, 9001);
  inbox_received_callback(NULL, NULL);
  TEST_ASSERT_EQUAL_INT(LATITUDE_NONE, s_latitude);
}

void test_load_latitude_should_keep_the_sentinel_when_nothing_was_stored(void) {
  mock_persist_reset();
  load_latitude();
  TEST_ASSERT_EQUAL_INT(LATITUDE_NONE, s_latitude);
}

void test_night_theme_should_round_trip_through_persistence_and_default_off(void) {
  mock_persist_reset();
  load_settings();
  TEST_ASSERT_EQUAL_INT(0, s_settings_night_theme);

  persist_write_int(PERSIST_KEY_SETTINGS_NIGHT_THEME, 3);
  s_settings_night_theme = 0;
  load_settings();
  TEST_ASSERT_EQUAL_INT(3, s_settings_night_theme);

  // Decoy under the message-key id: load_settings must ignore it.
  persist_write_int(MESSAGE_KEY_SETTINGS_NIGHT_THEME, 99);
  load_settings();
  TEST_ASSERT_EQUAL_INT(3, s_settings_night_theme);
}

void test_settings_should_round_trip_through_persistence(void) {
  mock_persist_reset();
  persist_write_int(PERSIST_KEY_SETTINGS_THEME, THEME_SETTING_PAPER);
  persist_write_int(PERSIST_KEY_SETTINGS_NIGHT_THEME, THEME_SETTING_INK);
  s_settings_theme = 0;
  s_settings_night_theme = 0;
  load_settings();
  TEST_ASSERT_EQUAL_INT(THEME_SETTING_PAPER, s_settings_theme);
  TEST_ASSERT_EQUAL_INT(THEME_SETTING_INK, s_settings_night_theme);
}

void test_persist_keys_should_be_unique(void) {
  static const uint32_t kKeys[] = {
      PERSIST_KEY_SETTINGS_THEME,
      PERSIST_KEY_SETTINGS_NIGHT_THEME,
      PERSIST_KEY_LONGITUDE,
      PERSIST_KEY_LATITUDE,
  };
  const unsigned count = sizeof(kKeys) / sizeof(kKeys[0]);
  for (unsigned i = 0; i < count; i++) {
    for (unsigned j = i + 1; j < count; j++) {
      TEST_ASSERT_NOT_EQUAL_UINT32_MESSAGE(kKeys[i], kKeys[j], "two PERSIST_KEY_* share a value");
    }
  }
}

void test_settings_persistence_is_decoupled_from_message_key_ids(void) {
  // Settings load from their own PERSIST_KEY_* constants, never from the
  // auto-generated MESSAGE_KEY_* ids, so reordering package.json's
  // messageKeys can't scramble saved data.
  mock_persist_reset();
  persist_write_int(PERSIST_KEY_SETTINGS_THEME, 2);
  persist_write_int(MESSAGE_KEY_SETTINGS_THEME, 99);  // a decoy
  s_settings_theme = 0;
  load_settings();
  TEST_ASSERT_EQUAL_INT(2, s_settings_theme);
}

void test_settings_message_should_not_rewrite_unchanged_keys(void) {
  mock_persist_reset();
  mock_dict_reset();
  mock_dict_add_cstring(MESSAGE_KEY_SETTINGS_THEME, "2");
  inbox_received_callback(NULL, NULL);
  TEST_ASSERT_EQUAL_INT(2, persist_read_int(PERSIST_KEY_SETTINGS_THEME));

  int writes = mock_persist_write_count;
  inbox_received_callback(NULL, NULL);  // same setting again
  TEST_ASSERT_EQUAL_INT(writes, mock_persist_write_count);
}

// init() is safely callable under the mocks: every layer/window handle it
// touches is a nullable sentinel, and the persist mock starts empty.
void test_init_should_send_nothing_to_the_phone(void) {
  init();
  TEST_ASSERT_EQUAL_INT(0, mock_outbox_sends);
}

void test_init_should_register_appmessage_handlers(void) {
  init();
  TEST_ASSERT_EQUAL_INT(1, mock_inbox_received_count);
  TEST_ASSERT_EQUAL_INT(1, mock_inbox_dropped_count);
}

void test_window_load_should_subscribe_unobstructed_area(void) {
  main_window_load(NULL);
  TEST_ASSERT_EQUAL_INT(1, mock_unobstructed_subscribe_count);
}

void test_minute_change_should_trip_the_render_gate(void) {
  main_window_load(NULL);
  mock_clock_24h = true;
  refresh_state();
  int marks = mock_mark_dirty_count;

  refresh_state();  // same minute
  TEST_ASSERT_EQUAL_INT(marks, mock_mark_dirty_count);

  mock_time_offset += 60;
  refresh_state();
  TEST_ASSERT_EQUAL_INT(marks + 1, mock_mark_dirty_count);

  refresh_state();  // still the same minute
  TEST_ASSERT_EQUAL_INT(marks + 1, mock_mark_dirty_count);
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

// Sunrise at 06:00 and sunset at 18:00, today.
static void set_daylight_six_to_six(void) {
  s_sun_times = (SunTimes){.kind = SUN_RISES_AND_SETS,
                           .rise = time_start_of_today() + 6 * 3600,
                           .set = time_start_of_today() + 18 * 3600};
}

void test_init_should_open_app_message_with_the_named_sizes(void) {
  init();
  TEST_ASSERT_EQUAL_UINT32(APP_MESSAGE_INBOX_SIZE, mock_app_message_open_inbound);
  TEST_ASSERT_EQUAL_UINT32(APP_MESSAGE_OUTBOX_SIZE, mock_app_message_open_outbound);
  TEST_ASSERT_EQUAL_INT(0, mock_log_count);
}

void test_init_should_log_when_app_message_open_fails(void) {
  mock_app_message_open_result = APP_MSG_OUT_OF_MEMORY;
  init();
  TEST_ASSERT_EQUAL_INT(1, mock_log_count);
  char want[16];
  snprintf(want, sizeof(want), "(%d)", (int)APP_MSG_OUT_OF_MEMORY);
  TEST_ASSERT_NOT_NULL(strstr(mock_last_log, want));
}

void test_init_should_open_on_the_theme_the_sun_calls_for(void) {
  mock_persist_reset();
  persist_write_int(PERSIST_KEY_SETTINGS_THEME, THEME_SETTING_PAPER);
  persist_write_int(PERSIST_KEY_SETTINGS_NIGHT_THEME, THEME_SETTING_INK);
  persist_write_int(PERSIST_KEY_LATITUDE, 6017);
  persist_write_int(PERSIST_KEY_LONGITUDE, 2494);
  bool night = compute_solar_elevation(time(NULL), 6017, 2494) < SUNSET_ELEVATION;
  init();
  // The very first background paint already wears the right palette.
  const WatchTheme* want = night ? &s_theme_ink : &s_theme_paper;
  TEST_ASSERT_EQUAL_UINT8(want->center_bg, mock_window_first_bg);
}

void test_inbox_dropped_should_log_the_reason(void) {
  inbox_dropped_callback(APP_MSG_BUFFER_OVERFLOW, NULL);
  TEST_ASSERT_EQUAL_INT(1, mock_log_count);
  char want[16];
  snprintf(want, sizeof(want), "(%d)", (int)APP_MSG_BUFFER_OVERFLOW);
  TEST_ASSERT_NOT_NULL(strstr(mock_last_log, want));
}

void test_window_unload_should_drop_the_layer_handles_and_the_unobstructed_subscription(void) {
  main_window_load(NULL);
  TEST_ASSERT_NOT_NULL(s_canvas_layer);
  Layer* canvas_layer = s_canvas_layer;
  main_window_unload(NULL);
  TEST_ASSERT_EQUAL_INT(1, mock_layer_destroy_count);
  TEST_ASSERT_EQUAL_PTR(canvas_layer, mock_layer_destroyed[0]);
  TEST_ASSERT_NULL(s_canvas_layer);
  TEST_ASSERT_EQUAL_INT(1, mock_unobstructed_unsubscribe_count);
}

void test_deinit_should_release_every_service_init_subscribed(void) {
  init();
  deinit();
  TEST_ASSERT_EQUAL_INT(1, mock_tick_subscribe_count);
  TEST_ASSERT_EQUAL_INT(mock_tick_subscribe_count, mock_tick_unsubscribe_count);
  TEST_ASSERT_EQUAL_INT(0, mock_battery_subscribe_count);
  TEST_ASSERT_EQUAL_INT(0, mock_connection_subscribe_count);
  TEST_ASSERT_EQUAL_INT(0, mock_health_subscribe_count);
}

void test_render_gate_should_hear_the_sun_and_quick_view(void) {
  main_window_load(NULL);
  request_ui_redraw();
  int marks = mock_mark_dirty_count;

  set_daylight_six_to_six();
  request_ui_redraw();
  TEST_ASSERT_EQUAL_INT(marks + 1, mock_mark_dirty_count);

  s_quick_view_active = true;
  request_ui_redraw();
  TEST_ASSERT_EQUAL_INT(marks + 2, mock_mark_dirty_count);
}

void test_render_gate_should_redraw_on_theme_change(void) {
  main_window_load(NULL);
  s_settings_theme = THEME_SETTING_PAPER;  // so the Ink swap below is unconditional
  apply_theme();
  request_ui_redraw();
  int marks = mock_mark_dirty_count;

  request_ui_redraw();  // nothing changed
  TEST_ASSERT_EQUAL_INT(marks, mock_mark_dirty_count);

  s_active_theme = &s_theme_ink;  // e.g. a settings push swapped the palette
  request_ui_redraw();
  TEST_ASSERT_TRUE(mock_mark_dirty_count > marks);
}

void test_themes_should_be_ink_on_ground_in_black_and_white(void) {
  for (unsigned i = 0; i < sizeof(all_themes) / sizeof(all_themes[0]); i++) {
    const WatchTheme* t = all_themes[i];
    TEST_ASSERT_TRUE(gcolor_equal(t->center_bg, GColorBlack) ||
                     gcolor_equal(t->center_bg, GColorWhite));
    TEST_ASSERT_TRUE(gcolor_equal(t->ink, GColorBlack) || gcolor_equal(t->ink, GColorWhite));
    TEST_ASSERT_FALSE(gcolor_equal(t->ink, t->center_bg));
  }
}

void test_ring_should_be_grey_by_day_and_black_by_night(void) {
  mock_time_offset = time_start_of_today() + 12 * 3600 - (time(NULL) - mock_time_offset);
  set_daylight_six_to_six();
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
  set_daylight_six_to_six();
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

void test_moon_age_should_follow_the_synodic_month(void) {
  TEST_ASSERT_EQUAL_INT(0, moon_age_permille(947182440));                      // 6 Jan 2000
  TEST_ASSERT_INT_WITHIN(1, 500, moon_age_permille(947182440 + 2551443 / 2));  // full
  TEST_ASSERT_EQUAL_INT(999, moon_age_permille(947182440 - 1));
  // Full moon on 24 December 2026, 01:28 UTC; new on 9 December, 00:52.
  TEST_ASSERT_INT_WITHIN(20, 500, moon_age_permille(utc_at(2026, 12, 24, 1, 28)));
  int new_moon = moon_age_permille(utc_at(2026, 12, 9, 0, 52));
  TEST_ASSERT_TRUE(new_moon < 20 || new_moon > 980);
}

// The moon's 10px box at midnight, white where it is lit or its edge.
static int moon_white(void) {
  GRect box = MOON_BOX;
  int white = 0;
  for (int y = box.origin.y; y < box.origin.y + box.size.h; y++) {
    for (int x = box.origin.x; x < box.origin.x + box.size.w; x++) {
      if (fill_color_at(x, y) == GColorWhite) white++;
    }
  }
  return white;
}

// Puts the clock at noon on a day with the moon at `age` (permille), so the
// sun is far from midnight.
static void moon_at(int age) {
  time_t noon_utc = 947182440 + (time_t)2551443 * age / 1000;
  mock_time_offset = 0;
  mock_time_offset = noon_utc - time(NULL);
  mock_time_offset += time_start_of_today() + 12 * 3600 - time(NULL);
}

void test_moon_should_sit_at_midnight_in_the_middle_of_the_bottom(void) {
  GRect box = MOON_BOX;
  TEST_ASSERT_EQUAL_INT(RING_SCREEN_W / 2, box.origin.x + box.size.w / 2);
  // Its centre on the frame's bottom edge, over ring and frame alike, clear
  // of the minute bar.
  TEST_ASSERT_EQUAL_INT(RING_SCREEN_H - RING_W - 1, box.origin.y + box.size.h / 2);
  TEST_ASSERT_TRUE(box.origin.y < IN_Y1);
  TEST_ASSERT_TRUE(box.origin.y >= BAR_BOTTOM - 1);
}

void test_moon_should_wax_from_its_edge_to_a_full_disc(void) {
  int seen[5];
  const int ages[] = {20, 125, 250, 375, 500};
  for (int i = 0; i < 5; i++) {
    reset_all_state();
    moon_at(ages[i]);
    TEST_ASSERT_INT_WITHIN(20, ages[i], moon_age_permille(time(NULL)));
    render_canvas();
    seen[i] = moon_white();
  }
  for (int i = 1; i < 5; i++) TEST_ASSERT_TRUE(seen[i] >= seen[i - 1]);
  TEST_ASSERT_TRUE(seen[2] > seen[0]);
  TEST_ASSERT_TRUE(seen[4] > seen[2]);
  TEST_ASSERT_TRUE(seen[0] > 0);  // a young moon keeps its edge
}

void test_moon_should_light_its_right_side_waxing_and_its_left_waning(void) {
  GRect box = MOON_BOX;
  int mid_y = box.origin.y + MOON_D / 2;
  moon_at(250);
  render_canvas();
  TEST_ASSERT_EQUAL_INT(GColorWhite, fill_color_at(box.origin.x + 13, mid_y));
  TEST_ASSERT_EQUAL_INT(GColorBlack, fill_color_at(box.origin.x + 6, mid_y));
  reset_all_state();
  moon_at(750);
  render_canvas();
  TEST_ASSERT_EQUAL_INT(GColorBlack, fill_color_at(box.origin.x + 13, mid_y));
  TEST_ASSERT_EQUAL_INT(GColorWhite, fill_color_at(box.origin.x + 6, mid_y));
}

// Inside the moon's box, which overlaps the frame on purpose.
static bool in_moon(GRect r) {
  GRect m = MOON_BOX;
  return r.origin.x >= m.origin.x && r.origin.y >= m.origin.y &&
         r.origin.x + r.size.w <= m.origin.x + m.size.w &&
         r.origin.y + r.size.h <= m.origin.y + m.size.h;
}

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

void test_fuzzy_leet_should_count_down_from_half_past_one_to_1337(void) {
  TEST_ASSERT_EQUAL_INT(-1, fuzzy_leet(13, 29));
  TEST_ASSERT_EQUAL_INT(7, fuzzy_leet(13, 30));
  TEST_ASSERT_EQUAL_INT(1, fuzzy_leet(13, 36));
  TEST_ASSERT_EQUAL_INT(0, fuzzy_leet(13, 37));
  TEST_ASSERT_EQUAL_INT(-1, fuzzy_leet(13, 38));
  TEST_ASSERT_EQUAL_INT(-1, fuzzy_leet(1, 37));  // 1337 is in the afternoon
}

void test_canvas_should_show_the_countdown_and_then_happy_leet(void) {
  mock_resource_data = kFirstRowInk;
  mock_resource_size = sizeof(kFirstRowInk);
  set_clock(13, 30);
  render_canvas();
  TEST_ASSERT_EQUAL_UINT32(LEET_RESOURCE(7), mock_resource_last_id);
  set_clock(13, 37);
  render_canvas();
  TEST_ASSERT_EQUAL_UINT32(LEET_RESOURCE(0), mock_resource_last_id);
  set_clock(13, 38);
  render_canvas();
  TEST_ASSERT_EQUAL_UINT32(WORDS_RESOURCE(3, 2), mock_resource_last_id);  // kwart voor twee
}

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
      TEST_ASSERT_TRUE(gcolor_equal(mock_fill_rect_colors[i], s_active_theme->ink));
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
    if (!in_frame || in_moon(r)) continue;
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
    if (in_moon(r)) continue;
    TEST_ASSERT_FALSE(r.origin.y + r.size.h == BAR_BOTTOM && r.origin.x >= IN_X0 &&
                      r.origin.x < IN_X1);
  }
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_render_gate_should_go_silent_when_nothing_changes);
  RUN_TEST(test_quick_view_did_change_should_gate_and_restore);
  RUN_TEST(test_tuple_get_int_should_parse_strings_and_ints);
  RUN_TEST(test_tuple_get_int_should_parse_every_wire_width);
  RUN_TEST(test_tuple_get_int_should_read_a_four_byte_unsigned);
  RUN_TEST(test_determine_theme_should_handle_all_configurations);
  RUN_TEST(test_pick_theme_setting_should_go_night_only_below_the_horizon);
  RUN_TEST(test_pick_theme_setting_should_stay_day_without_a_location_or_a_night_theme);
  RUN_TEST(test_apply_theme_should_follow_the_elevation_and_the_known_location);
  RUN_TEST(test_refresh_state_should_pick_the_theme_from_the_elevation_it_just_computed);
  RUN_TEST(test_refresh_state_should_not_compute_the_elevation_without_a_location);
  RUN_TEST(test_inbox_should_persist_the_longitude_and_load_it_back);
  RUN_TEST(test_inbox_should_drop_an_impossible_longitude);
  RUN_TEST(test_load_longitude_should_keep_the_sentinel_when_nothing_was_stored);
  RUN_TEST(test_a_location_message_should_place_the_sun_at_once);
  RUN_TEST(test_compute_solar_elevation_should_match_the_reference_readings);
  RUN_TEST(test_compute_solar_elevation_should_stay_within_bounds_all_year);
  RUN_TEST(test_compute_sun_times_should_match_the_reference_times);
  RUN_TEST(test_compute_sun_times_should_find_the_same_day_from_any_hour_of_it);
  RUN_TEST(test_compute_sun_times_should_call_polar_days_all_day_or_all_night);
  RUN_TEST(test_refresh_state_should_keep_todays_sun_times_for_the_location);
  RUN_TEST(test_refresh_state_should_compute_the_solar_elevation);
  RUN_TEST(test_inbox_should_persist_the_latitude_and_load_it_back);
  RUN_TEST(test_inbox_should_drop_an_impossible_latitude);
  RUN_TEST(test_load_latitude_should_keep_the_sentinel_when_nothing_was_stored);
  RUN_TEST(test_night_theme_should_round_trip_through_persistence_and_default_off);
  RUN_TEST(test_settings_should_round_trip_through_persistence);
  RUN_TEST(test_persist_keys_should_be_unique);
  RUN_TEST(test_settings_persistence_is_decoupled_from_message_key_ids);
  RUN_TEST(test_settings_message_should_not_rewrite_unchanged_keys);
  RUN_TEST(test_init_should_send_nothing_to_the_phone);
  RUN_TEST(test_init_should_register_appmessage_handlers);
  RUN_TEST(test_window_load_should_subscribe_unobstructed_area);
  RUN_TEST(test_minute_change_should_trip_the_render_gate);
  RUN_TEST(test_init_should_open_app_message_with_the_named_sizes);
  RUN_TEST(test_init_should_log_when_app_message_open_fails);
  RUN_TEST(test_init_should_open_on_the_theme_the_sun_calls_for);
  RUN_TEST(test_inbox_dropped_should_log_the_reason);
  RUN_TEST(test_window_unload_should_drop_the_layer_handles_and_the_unobstructed_subscription);
  RUN_TEST(test_deinit_should_release_every_service_init_subscribed);
  RUN_TEST(test_render_gate_should_hear_the_sun_and_quick_view);
  RUN_TEST(test_render_gate_should_redraw_on_theme_change);
  RUN_TEST(test_themes_should_be_ink_on_ground_in_black_and_white);
  RUN_TEST(test_ring_should_be_grey_by_day_and_black_by_night);
  RUN_TEST(test_markers_should_be_thin_white_bars);
  RUN_TEST(test_moon_age_should_follow_the_synodic_month);
  RUN_TEST(test_moon_should_sit_at_midnight_in_the_middle_of_the_bottom);
  RUN_TEST(test_moon_should_wax_from_its_edge_to_a_full_disc);
  RUN_TEST(test_moon_should_light_its_right_side_waxing_and_its_left_waning);
  RUN_TEST(test_fuzzy_phrase_should_round_to_the_nearest_quarter);
  RUN_TEST(test_minute_bar_should_fill_a_part_per_minute_of_the_phrase);
  RUN_TEST(test_unpack_should_undo_the_row_xor_and_the_runs);
  RUN_TEST(test_fuzzy_leet_should_count_down_from_half_past_one_to_1337);
  RUN_TEST(test_canvas_should_show_the_countdown_and_then_happy_leet);
  RUN_TEST(test_canvas_should_draw_the_phrase_for_the_time_in_primary_ink);
  RUN_TEST(test_words_and_bar_should_stay_inside_the_panel_without_ticks);
  RUN_TEST(test_minute_bar_should_show_full_parts_up_to_now);
  RUN_TEST(test_minute_bar_should_step_aside_for_quick_view);
  return UNITY_END();
}
