#include "unity/src/unity.h"
#include "pebble.h"

// Include the implementation file directly so we can test its static functions
#include "../src/c/data.c"
#include "../src/c/ring.c"
#include "../src/c/digits.c"
#include "../src/c/complication.c"
#include "../src/c/theme.c"
#include "../src/c/status.c"
#include "../src/c/drawing.c"
#include "../src/c/messaging.c"
#include "../src/c/main.c"

void tearDown(void) {}

// Slot layouts tests stand up against the shipped one; reset_all_state()
// restores boot before every test, so a test sets its layout and owes
// nothing afterwards.
static const ComplicationDataSource kSlotsBoot[NUM_SLOTS] = {
    DATA_SOURCE_BLUETOOTH, DATA_SOURCE_BATTERY,        DATA_SOURCE_QUIET_TIME,
    DATA_SOURCE_STEPS,     DATA_SOURCE_ACTIVE_MINUTES, DATA_SOURCE_SLEEP};
static const ComplicationDataSource kSlotsNoHealth[NUM_SLOTS] = {
    DATA_SOURCE_QUIET_TIME, DATA_SOURCE_BLUETOOTH,   DATA_SOURCE_BEATS,
    DATA_SOURCE_SHORT_DATE, DATA_SOURCE_WEEK_NUMBER, DATA_SOURCE_EMPTY};
static const ComplicationDataSource kSlotsOnlySteps[NUM_SLOTS] = {
    DATA_SOURCE_STEPS,      DATA_SOURCE_BLUETOOTH,  DATA_SOURCE_BEATS,
    DATA_SOURCE_SHORT_DATE, DATA_SOURCE_QUIET_TIME, DATA_SOURCE_WEEK_NUMBER};

static const ComplicationDataSource kSlotsAllHealth[NUM_SLOTS] = {
    DATA_SOURCE_STEPS,          DATA_SOURCE_SLEEP,     DATA_SOURCE_HEART_RATE,
    DATA_SOURCE_ACTIVE_MINUTES, DATA_SOURCE_BLUETOOTH, DATA_SOURCE_QUIET_TIME};

static void set_slots(const ComplicationDataSource* sources) {
  for (int i = 0; i < NUM_SLOTS; i++) s_complication_slots[i].source = sources[i];
}

// Every global the single-TU build can see, back to its power-on value. New
// globals are reset here: added to data.c/main.c/drawing.c means added below.
static void reset_all_state(void) {
  mock_reset();

  s_settings_theme = THEME_SETTING_INK;  // apply_theme() stays palette-deterministic
  s_settings_night_theme = 0;
  s_settings_date_format = 0;
  s_settings_short_date_format = SHORT_DATE_DAY_MONTH;
  s_settings_dow_position = 0;
  s_settings_ring_day = 0x00AAFF;
  s_settings_ring_night = 0x0000AA;
  s_settings_ring_sunrise = 0xFFAAAA;
  s_settings_ring_sunset = 0xFFAA00;
  s_settings_ring_sun = 0xFFFF00;
  s_settings_ring_moon = 0xFFFFFF;

  s_battery_level = 100;
  s_battery_charging = false;
  s_connected = true;
  s_quiet_time_active = false;
  s_step_count = -1;
  s_sleep_seconds = -1;
  s_heart_rate = 0;
  s_active_minutes = -1;

  s_beats = 0;
  s_longitude = LONGITUDE_NONE;
  s_latitude = LATITUDE_NONE;
  s_solar_elevation = 0;
  s_sun_times = (SunTimes){.kind = SUN_UNKNOWN};
  memset(&s_sun_times_for, 0, sizeof(s_sun_times_for));
  s_week_number = 1;
  s_date_display[0] = '\0';
  s_short_date_display[0] = '\0';
  s_quick_view_active = false;
  set_slots(kSlotsBoot);
  memset(s_plugin, 0, sizeof(s_plugin));
  for (int n = 0; n < PLUGIN_COUNT; n++) s_plugin[n].state = PLUGIN_STATE_NONE;
  s_plugin_last_request = 0;
  memset(s_slot_label, 0, sizeof(s_slot_label));

  // File-scope caches and counters (main.c / drawing.c).
  s_last_movement_refresh = 0;
  s_last_sleep_refresh = 0;
  s_heart_rate_at = 0;
  s_heart_rate_history_read = false;
  s_subscribed = (SubscriptionSet){0};
  s_fmt_yday = -1;
  s_fmt_format = -1;
  s_fmt_dow = -1;
  s_fmt_short = -1;

  s_time_text[0] = '\0';
  s_canvas_layer = NULL;
  s_main_window = NULL;
  reset_ui_snapshot();

  s_active_theme = &s_theme_ink;
}

void setUp(void) {
  reset_all_state();
}

// -----------------------------------------------------------------------------
// Tests
// -----------------------------------------------------------------------------

// apply_theme() reads only s_settings_theme; keep the plumbing in one place.
static void test_apply_theme(void) {
  apply_theme();
}

void test_render_gate_should_go_silent_when_nothing_changes(void) {
  main_window_load(NULL);
  mock_mark_dirty_count = 0;

  request_ui_redraw();  // cold: cleared snapshot differs, applies once
  int marks = mock_mark_dirty_count;

  request_ui_redraw();
  request_ui_redraw();
  TEST_ASSERT_EQUAL_INT(marks, mock_mark_dirty_count);
}

void test_render_gate_should_ignore_changes_nobody_displays(void) {
  set_slots(kSlotsNoHealth);
  main_window_load(NULL);
  request_ui_redraw();
  int marks = mock_mark_dirty_count;

  s_battery_level = 5;  // this layout shows no battery slot
  request_ui_redraw();
  TEST_ASSERT_EQUAL_INT(marks, mock_mark_dirty_count);
}

void test_render_gate_should_pass_displayed_changes_through(void) {
  main_window_load(NULL);
  request_ui_redraw();
  int marks = mock_mark_dirty_count;

  s_step_count = 4321;  // bottom-left slot shows STEPS by default
  request_ui_redraw();
  // STEPS paints on the canvas now: the value change marks the canvas layer.
  TEST_ASSERT_TRUE(mock_mark_dirty_count > marks);
}

void test_render_gate_should_redraw_on_theme_change(void) {
  main_window_load(NULL);
  s_settings_theme = THEME_SETTING_PAPER;  // so the Ink swap below is unconditional
  test_apply_theme();
  request_ui_redraw();
  int marks = mock_mark_dirty_count;

  request_ui_redraw();  // nothing changed
  TEST_ASSERT_EQUAL_INT(marks, mock_mark_dirty_count);

  s_active_theme = &s_theme_ink;  // e.g. a settings push swapped the palette
  request_ui_redraw();
  TEST_ASSERT_TRUE(mock_mark_dirty_count > marks);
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

static bool has_text_run(const char* text) {
  for (int i = 0; i < mock_text_run_count; i++) {
    if (strcmp(mock_text_runs[i], text) == 0) return true;
  }
  return false;
}

static void render_canvas(void) {
  mock_text_runs_reset();
  mock_fill_rect_reset();
  canvas_update_proc(NULL, NULL);
}

// The recorded text run spelled `text`, or -1.
static int text_run_index(const char* text) {
  for (int i = 0; i < mock_text_run_count; i++) {
    if (strcmp(mock_text_runs[i], text) == 0) return i;
  }
  return -1;
}

void test_canvas_should_skip_the_bottom_row_while_quick_view_is_up(void) {
  test_apply_theme();
  s_quick_view_active = false;
  render_canvas();
  int full = mock_text_run_count;

  s_quick_view_active = true;
  render_canvas();
  // Three bottom-row windows skipped: each a title and a value.
  TEST_ASSERT_EQUAL_INT(full - 6, mock_text_run_count);
  for (int i = 0; i < mock_text_run_count; i++) {
    TEST_ASSERT_LESS_THAN_INT(BOTTOM_ROW_Y, mock_text_run_boxes[i].origin.y);
  }
}

void test_canvas_procs_should_never_word_wrap(void) {
  test_apply_theme();
  s_complication_slots[3].source = DATA_SOURCE_BATTERY;
  mock_wordwrap_calls = 0;
  canvas_update_proc(NULL, NULL);
  TEST_ASSERT_EQUAL_INT(0, mock_wordwrap_calls);
}

void test_battery_complications_should_wear_green_while_charging(void) {
  // Charging speaks green, level notwithstanding — the quiet ladder is for
  // when it is draining. A value wanting attention is all one color.
  test_apply_theme();
  s_complication_slots[3].source = DATA_SOURCE_BATTERY;
  s_battery_level = 100;
  s_battery_charging = true;

  render_canvas();
  int run = text_run_index("100%");
  TEST_ASSERT_TRUE(run >= 0);
  TEST_ASSERT_TRUE(gcolor_equal(mock_text_run_colors[run], s_active_theme->status_green));
}

void test_battery_callback_should_coalesce_unchanged_levels(void) {
  main_window_load(NULL);
  battery_callback((BatteryChargeState){.charge_percent = 100});
  int marks = mock_mark_dirty_count;
  battery_callback((BatteryChargeState){.charge_percent = 100});
  TEST_ASSERT_EQUAL_INT(marks, mock_mark_dirty_count);

  // Charging flips the band while the level text stands still, so the flag
  // must reach the render gate too — else the chip redraws up to a minute late.
  s_complication_slots[3].source = DATA_SOURCE_BATTERY;
  battery_callback((BatteryChargeState){.charge_percent = 100, .is_charging = false});
  marks = mock_mark_dirty_count;
  battery_callback((BatteryChargeState){.charge_percent = 100, .is_charging = true});
  TEST_ASSERT_TRUE(mock_mark_dirty_count > marks);
}

void test_to_upper_str_should_convert_lowercase_to_uppercase(void) {
  char str1[] = "hello 123";
  to_upper_str(str1);
  TEST_ASSERT_EQUAL_STRING("HELLO 123", str1);

  char str2[] = "Mon";
  to_upper_str(str2);
  TEST_ASSERT_EQUAL_STRING("MON", str2);

  char str3[] = "ALREADY_UPPER";
  to_upper_str(str3);
  TEST_ASSERT_EQUAL_STRING("ALREADY_UPPER", str3);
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

void test_get_source_label_should_return_correct_labels(void) {
  TEST_ASSERT_EQUAL_STRING("BATT", get_source_label(DATA_SOURCE_BATTERY));
  TEST_ASSERT_EQUAL_STRING("STEP", get_source_label(DATA_SOURCE_STEPS));
  TEST_ASSERT_EQUAL_STRING("BEAT", get_source_label(DATA_SOURCE_BEATS));
  TEST_ASSERT_EQUAL_STRING("WEEK", get_source_label(DATA_SOURCE_WEEK_NUMBER));
  TEST_ASSERT_EQUAL_STRING("DATE", get_source_label(DATA_SOURCE_SHORT_DATE));
  TEST_ASSERT_EQUAL_STRING("BT", get_source_label(DATA_SOURCE_BLUETOOTH));
  TEST_ASSERT_EQUAL_STRING("QT", get_source_label(DATA_SOURCE_QUIET_TIME));
  TEST_ASSERT_EQUAL_STRING("", get_source_label(DATA_SOURCE_EMPTY));
}

void test_registry_rows_should_be_unique_and_resolve(void) {
  // One row per source, no shadowing duplicates, and a formatter on every row
  // that draws text: all but EMPTY and the BT and QT squares.
  const int count = (int)(sizeof(s_complication_specs) / sizeof(s_complication_specs[0]));
  TEST_ASSERT_EQUAL_INT(16, count);  // one row per live enum value
  for (int i = 0; i < count; i++) {
    const ComplicationSpec* row = &s_complication_specs[i];
    TEST_ASSERT_NOT_NULL(row->label);
    TEST_ASSERT_EQUAL_INT(row->source, complication_spec(row->source)->source);
    for (int j = i + 1; j < count; j++) {
      TEST_ASSERT_NOT_EQUAL(row->source, s_complication_specs[j].source);
    }
    if (row->source != DATA_SOURCE_EMPTY && row->draw != draw_status_square_complication) {
      TEST_ASSERT_NOT_NULL(row->format);
    }
    // EMPTY is the one source allowed to draw nothing at all. Everything
    // else resolves a drawer directly off the row.
    if (row->source == DATA_SOURCE_EMPTY) {
      TEST_ASSERT_NULL(row->draw);
    } else {
      TEST_ASSERT_NOT_NULL(row->draw);
    }
  }
}

void test_registry_health_metrics_match_the_reads_table(void) {
  // A metric is read only while a visible slot's spec attributes it. The
  // exact attribution set is pinned (a lost field on STEPS itself must not
  // hide behind STEPS_BAR), and no row may attribute a metric the reads
  // table never reads — the reverse form of the silent seam.
  const struct {
    ComplicationDataSource source;
    int metric;
  } expected[] = {{DATA_SOURCE_STEPS, HealthMetricStepCount},
                  {DATA_SOURCE_SLEEP, HealthMetricSleepSeconds},
                  {DATA_SOURCE_ACTIVE_MINUTES, HealthMetricActiveSeconds},
                  {DATA_SOURCE_HEART_RATE, HealthMetricHeartRateBPM}};
  const int read_count = (int)(sizeof(s_health_reads) / sizeof(s_health_reads[0]));
  const int count = (int)(sizeof(s_complication_specs) / sizeof(s_complication_specs[0]));
  int found = 0;
  for (int i = 0; i < count; i++) {
    const ComplicationSpec* row = &s_complication_specs[i];
    int want = HEALTH_METRIC_NONE;
    for (unsigned j = 0; j < sizeof(expected) / sizeof(expected[0]); j++) {
      if (expected[j].source == row->source) want = expected[j].metric;
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(want, row->health_metric,
                                  "health attribution differs from the expected set");
    if (row->health_metric == HEALTH_METRIC_NONE) continue;
    found++;
    bool in_reads = row->health_metric == HealthMetricHeartRateBPM;  // read on its own
    for (int r = 0; r < read_count; r++) {
      if ((int)s_health_reads[r].metric == row->health_metric) in_reads = true;
    }
    TEST_ASSERT_TRUE_MESSAGE(in_reads, "spec attributes a metric the table never reads");
  }
  TEST_ASSERT_EQUAL_INT((int)(sizeof(expected) / sizeof(expected[0])), found);
  for (int r = 0; r < read_count; r++) {
    int attributers = 0;
    for (int i = 0; i < count; i++) {
      if (s_complication_specs[i].health_metric == (int)s_health_reads[r].metric) {
        attributers++;
      }
    }
    TEST_ASSERT_GREATER_THAN_MESSAGE(0, attributers, "reads-table metric has no spec row");
  }
}

void test_get_source_data_should_format_battery(void) {
  char buf[16];

  s_battery_level = 85;
  get_source_data(DATA_SOURCE_BATTERY, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("85%", buf);

  // Edge values — format stays unpadded
  s_battery_level = 0;
  get_source_data(DATA_SOURCE_BATTERY, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("0%", buf);

  s_battery_level = 100;
  get_source_data(DATA_SOURCE_BATTERY, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("100%", buf);
}

void test_get_source_data_should_format_steps(void) {
  char buf[16];

  // No data
  s_step_count = -1;
  get_source_data(DATA_SOURCE_STEPS, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("--", buf);

  // Normal steps
  s_step_count = 5000;
  get_source_data(DATA_SOURCE_STEPS, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("5000", buf);

  // > 10k steps format.
  s_step_count = 12500;
  get_source_data(DATA_SOURCE_STEPS, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("12.5k", buf);
}

void test_get_source_data_should_format_sleep(void) {
  char buf[16];

  // No data
  s_sleep_seconds = -1;
  get_source_data(DATA_SOURCE_SLEEP, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("--", buf);

  // Normal sleep (7h 30m)
  s_sleep_seconds = (7 * 3600) + (30 * 60);
  get_source_data(DATA_SOURCE_SLEEP, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("7h 30m", buf);
}

void test_get_source_data_should_format_heart_rate(void) {
  char buf[16];

  s_heart_rate = 0;
  get_source_data(DATA_SOURCE_HEART_RATE, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("--", buf);

  s_heart_rate = 120;
  get_source_data(DATA_SOURCE_HEART_RATE, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("120", buf);
}

void test_battery_band_and_color_should_agree_at_every_level(void) {
  // The chip draws its band and the bar paints its fill from the same
  // BATTERY_LOW_PCT / BATTERY_CRIT_PCT pair — one reading can never wear two
  // colors.
  s_active_theme = &s_theme_ink;

  for (int level = 0; level <= 100; level++) {
    s_battery_level = level;
    GColor color = get_source_color(DATA_SOURCE_BATTERY);
    bool banded = level <= BATTERY_LOW_PCT;

    // A band appears exactly when a healthy charge stops being quiet — that
    // equivalence is the whole invariant.
    TEST_ASSERT_EQUAL_INT(banded, color != s_theme_ink.text_primary);

    if (level <= BATTERY_CRIT_PCT) {
      TEST_ASSERT_EQUAL_HEX(s_theme_ink.status_red, color);
    } else if (level <= BATTERY_LOW_PCT) {
      TEST_ASSERT_EQUAL_HEX(s_theme_ink.status_yellow, color);
    }
  }

  // The boundaries themselves: 25 still quiet, 24 yellow, 15 yellow, 14 red.
  s_battery_level = 25;
  TEST_ASSERT_EQUAL_HEX(s_theme_ink.text_primary, get_source_color(DATA_SOURCE_BATTERY));
  s_battery_level = 24;
  TEST_ASSERT_EQUAL_HEX(s_theme_ink.status_yellow, get_source_color(DATA_SOURCE_BATTERY));
  s_battery_level = 15;
  TEST_ASSERT_EQUAL_HEX(s_theme_ink.status_yellow, get_source_color(DATA_SOURCE_BATTERY));
  s_battery_level = 14;
  TEST_ASSERT_EQUAL_HEX(s_theme_ink.status_red, get_source_color(DATA_SOURCE_BATTERY));

  // On the charger the ladder steps aside: chip band and bar fill read green
  // at every level — 5% on the wire is green, full stop.
  s_battery_charging = true;
  for (int level = 0; level <= 100; level++) {
    s_battery_level = level;
    TEST_ASSERT_EQUAL_HEX(s_theme_ink.status_green, get_source_color(DATA_SOURCE_BATTERY));
  }
}

void test_top_middle_slot_should_be_the_second_and_default_to_the_battery(void) {
  TEST_ASSERT_EQUAL_INT(6, NUM_SLOTS);
  TEST_ASSERT_EQUAL_INT(1, SLOT_IDX_TOP_MIDDLE);
  TEST_ASSERT_EQUAL_INT(DATA_SOURCE_BATTERY, s_complication_slots[SLOT_IDX_TOP_MIDDLE].source);
  GRect top_middle = SLOT_RECT_TOP_MIDDLE;
  TEST_ASSERT_EQUAL_INT(TOP_ROW_Y, top_middle.origin.y);
  TEST_ASSERT_EQUAL_INT(FACE_CENTER_X, top_middle.origin.x + top_middle.size.w / 2);
}

void test_bluetooth_and_quiet_time_should_draw_no_text(void) {
  char buf[16];
  get_source_data(DATA_SOURCE_BLUETOOTH, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("", buf);
  get_source_data(DATA_SOURCE_QUIET_TIME, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("", buf);

  s_connected = false;
  s_active_theme = &s_theme_ink;
  TEST_ASSERT_EQUAL_HEX(s_theme_ink.text_primary, get_source_color(DATA_SOURCE_BLUETOOTH));
  s_connected = true;
  TEST_ASSERT_EQUAL_HEX(s_theme_ink.text_primary, get_source_color(DATA_SOURCE_BLUETOOTH));
}

void test_quiet_time_should_draw_in_the_primary_color(void) {
  s_quiet_time_active = false;
  s_active_theme = &s_theme_ink;
  TEST_ASSERT_EQUAL_HEX(s_theme_ink.text_primary, get_source_color(DATA_SOURCE_QUIET_TIME));
  s_quiet_time_active = true;
  TEST_ASSERT_EQUAL_HEX(s_theme_ink.text_primary, get_source_color(DATA_SOURCE_QUIET_TIME));
}

void test_get_source_data_should_format_active_minutes(void) {
  char buf[16];

  // No data reads like steps and sleep: "--", never a fake "0m"
  s_active_minutes = -1;
  get_source_data(DATA_SOURCE_ACTIVE_MINUTES, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("--", buf);

  s_active_minutes = 15;
  get_source_data(DATA_SOURCE_ACTIVE_MINUTES, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("15m", buf);

  s_active_minutes = 45;
  get_source_data(DATA_SOURCE_ACTIVE_MINUTES, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("45m", buf);
}

// Every theme, so a new one cannot be added without inheriting the guarantees
// asserted below.
static const WatchTheme* all_themes[] = {&s_theme_ink, &s_theme_paper};
#define NUM_THEMES (sizeof(all_themes) / sizeof(all_themes[0]))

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

void test_themes_should_keep_text_readable_on_their_ground(void) {
  for (unsigned i = 0; i < NUM_THEMES; i++) {
    const WatchTheme* t = all_themes[i];

    // AGENTS.md requires high contrast; the ground and its primary text must
    // never collapse into each other.
    TEST_ASSERT_NOT_EQUAL(t->center_bg, t->text_primary);

    // The dedicated `frame` field only earns its place if it clears the ground.
    TEST_ASSERT_NOT_EQUAL(t->center_bg, t->frame);

    // Accent marks are drawn as text on the ground.
    TEST_ASSERT_NOT_EQUAL(t->center_bg, t->mark);

    // Titles are drawn on the ground itself.
    TEST_ASSERT_NOT_EQUAL(t->center_bg, t->text_secondary);

    // Status values are drawn as text on the ground too — this is what forces
    // the light theme to use the low-intensity variants.
    TEST_ASSERT_NOT_EQUAL(t->center_bg, t->status_green);
    TEST_ASSERT_NOT_EQUAL(t->center_bg, t->status_yellow);
    TEST_ASSERT_NOT_EQUAL(t->center_bg, t->status_red);

    // A mark or status color that matches the primary text stops standing out.
    TEST_ASSERT_NOT_EQUAL(t->text_primary, t->mark);
    TEST_ASSERT_NOT_EQUAL(t->text_primary, t->status_green);
    TEST_ASSERT_NOT_EQUAL(t->text_primary, t->status_yellow);
    TEST_ASSERT_NOT_EQUAL(t->text_primary, t->status_red);
  }
}

// WCAG relative luminance of a GColor8, its 2-bit channels (0, 85, 170, 255)
// linearised from sRGB.
static double luminance(GColor c) {
  static const double linear[4] = {0.0, 0.0908, 0.4020, 1.0};
  return 0.2126 * linear[(c >> 4) & 3] + 0.7152 * linear[(c >> 2) & 3] + 0.0722 * linear[c & 3];
}

static double contrast_ratio(GColor a, GColor b) {
  double la = luminance(a);
  double lb = luminance(b);
  return la > lb ? (la + 0.05) / (lb + 0.05) : (lb + 0.05) / (la + 0.05);
}

void test_window_titles_should_read_clearly_on_every_theme(void) {
  // Gothic 14 is thin: dark grey titles on a light grey ground (3.1:1) read
  // faintly on the watch. Black or light grey on black clear 4.5:1.
  for (unsigned i = 0; i < NUM_THEMES; i++) {
    double ratio = contrast_ratio(all_themes[i]->text_secondary, all_themes[i]->center_bg);
    char msg[48];
    snprintf(msg, sizeof(msg), "theme %u: %.2f", i, ratio);
    TEST_ASSERT_TRUE_MESSAGE(ratio >= 4.5, msg);
  }
}

void test_themes_should_keep_a_contrast_floor(void) {
  // The current minimum over every theme and every ink/ground pair drawing.c
  // renders as text, rounded down, so the palettes cannot get worse; it is not
  // a target. Paper's frame (LightGray on white, 2.32) sets it.
  const double floor = 2.3;
  for (unsigned i = 0; i < NUM_THEMES; i++) {
    const WatchTheme* t = all_themes[i];
    const struct {
      const char* name;
      GColor ink;
      GColor ground;
    } pairs[] = {
        {"text_primary on center_bg", t->text_primary, t->center_bg},
        {"text_secondary on center_bg", t->text_secondary, t->center_bg},
        {"mark on center_bg", t->mark, t->center_bg},
        {"frame on center_bg", t->frame, t->center_bg},
        {"status_green on center_bg", t->status_green, t->center_bg},
        {"status_yellow on center_bg", t->status_yellow, t->center_bg},
        {"status_red on center_bg", t->status_red, t->center_bg},
    };
    for (unsigned p = 0; p < sizeof(pairs) / sizeof(pairs[0]); p++) {
      double ratio = contrast_ratio(pairs[p].ink, pairs[p].ground);
      char msg[96];
      snprintf(msg, sizeof(msg), "theme %u: %s", i, pairs[p].name);
      TEST_ASSERT_TRUE_MESSAGE(ratio >= floor, msg);
    }
  }
}

static bool is_dos_palette_color(GColor c) {
  // The canonical CGA/EGA 16, minus the three the SDK mock has no name for
  // (#AA00AA, #5555FF, #FF55FF) — no theme uses them. The mock's GColor values
  // are opaque integers, so membership is asserted by symbol, not by hex.
  const GColor dos16[] = {
      GColorBlack,         GColorDukeBlue,     GColorIslamicGreen,      GColorTiffanyBlue,
      GColorWindsorTan,    GColorLightGray,    GColorDarkCandyAppleRed, GColorDarkGray,
      GColorScreaminGreen, GColorElectricBlue, GColorSunsetOrange,      GColorIcterine,
      GColorWhite};
  for (unsigned i = 0; i < sizeof(dos16) / sizeof(dos16[0]); i++) {
    if (c == dos16[i]) return true;
  }
  return false;
}

void test_every_theme_should_only_use_dos_palette_colors(void) {
  // The whole premise is that Pebble's channel steps match DOS's, so every
  // color must be one of the 16. Off-palette values (#FFAA00, #FFAA55) have
  // crept in before — this is the guard.
  for (unsigned i = 0; i < NUM_THEMES; i++) {
    const WatchTheme* t = all_themes[i];
    TEST_ASSERT_TRUE(is_dos_palette_color(t->center_bg));
    TEST_ASSERT_TRUE(is_dos_palette_color(t->frame));
    TEST_ASSERT_TRUE(is_dos_palette_color(t->text_primary));
    TEST_ASSERT_TRUE(is_dos_palette_color(t->text_secondary));
    TEST_ASSERT_TRUE(is_dos_palette_color(t->mark));
    TEST_ASSERT_TRUE(is_dos_palette_color(t->status_green));
    TEST_ASSERT_TRUE(is_dos_palette_color(t->status_yellow));
    TEST_ASSERT_TRUE(is_dos_palette_color(t->status_red));
  }
}

void test_compute_beats_should_map_the_bmt_day_to_0_999(void) {
  // BMT is UTC+1, so the beat day rolls over at 23:00 UTC.
  TEST_ASSERT_EQUAL_INT(0, compute_beats(82800));         // 23:00:00 UTC = @000
  TEST_ASSERT_EQUAL_INT(999, compute_beats(82799));       // 22:59:59 UTC = @999
  TEST_ASSERT_EQUAL_INT(41, compute_beats(0));            // epoch = 01:00 BMT
  TEST_ASSERT_EQUAL_INT(500, compute_beats(39600));       // 11:00:00 UTC = noon BMT
  TEST_ASSERT_EQUAL_INT(1, compute_beats(82887));         // one beat is 86.4s
  TEST_ASSERT_EQUAL_INT(763, compute_beats(1785000000));  // no overflow at modern timestamps
}

void test_iso_week_number_should_be_exact_iso_8601(void) {
  // Vectors verified against a reference calendar: year, 0-based yday, wday
  // (Sunday = 0) → week. The boundary rows are the ragged edge of ISO: early
  // January can be W52/W53 'of last year', late December W01 'of next year'.
  TEST_ASSERT_EQUAL_INT(53, iso_week_number(2021, 0, 5));    // 2021-01-01 Fri
  TEST_ASSERT_EQUAL_INT(53, iso_week_number(2020, 365, 4));  // 2020-12-31 Thu (leap, W53 year)
  TEST_ASSERT_EQUAL_INT(52, iso_week_number(2019, 362, 0));  // 2019-12-29 Sun
  TEST_ASSERT_EQUAL_INT(1, iso_week_number(2019, 363, 1));   // 2019-12-30 Mon → W01/2020
  TEST_ASSERT_EQUAL_INT(1, iso_week_number(2020, 0, 3));     // 2020-01-01 Wed
  TEST_ASSERT_EQUAL_INT(53, iso_week_number(2015, 364, 4));  // 2015-12-31 Thu
  TEST_ASSERT_EQUAL_INT(53, iso_week_number(2016, 0, 5));    // 2016-01-01 Fri → W53/2015
  TEST_ASSERT_EQUAL_INT(52, iso_week_number(2017, 0, 0));    // 2017-01-01 Sun → W52/2016
  TEST_ASSERT_EQUAL_INT(1, iso_week_number(2018, 364, 1));   // 2018-12-31 Mon → W01/2019
  TEST_ASSERT_EQUAL_INT(52, iso_week_number(2018, 363, 0));  // 2018-12-30 Sun
  TEST_ASSERT_EQUAL_INT(34, iso_week_number(2026, 228, 1));  // mid-year sanity
  TEST_ASSERT_EQUAL_INT(1, iso_week_number(2004, 0, 4));     // 2004-01-01 Thu: Jan 1 in W01
  TEST_ASSERT_EQUAL_INT(53, iso_week_number(2009, 361, 1));  // Thu-year, W53 though not Dec-31
}

void test_get_source_data_should_format_the_iso_week(void) {
  s_week_number = 7;
  char buf[8];
  get_source_data(DATA_SOURCE_WEEK_NUMBER, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("W07", buf);
}

void test_get_source_data_should_format_beats(void) {
  char buf[16];

  s_beats = 347;
  get_source_data(DATA_SOURCE_BEATS, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("@347", buf);

  s_beats = 0;
  get_source_data(DATA_SOURCE_BEATS, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("@000", buf);

  s_beats = 7;
  get_source_data(DATA_SOURCE_BEATS, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("@007", buf);

  s_beats = 999;
  get_source_data(DATA_SOURCE_BEATS, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("@999", buf);
}

static time_t local_time_at(int month, int day, int hour, int min) {
  struct tm tm = {.tm_year = 126,
                  .tm_mon = month - 1,
                  .tm_mday = day,
                  .tm_hour = hour,
                  .tm_min = min,
                  .tm_isdst = -1};
  return mktime(&tm);
}

// Moves the mock clock to `target`.
static void mock_clock_to(time_t target) {
  mock_time_offset = target - (time(NULL) - mock_time_offset);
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

typedef struct {
  time_t utc;
  int latitude;
  int longitude;
  int elevation;
} SolarReading;

// Elevations from NOAA's solar calculator equations.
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

// Reference crossings of -0.833° from NOAA's solar calculator equations, to
// the 10 s; `near` is local noon in UTC.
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

void test_get_source_color_should_return_appropriate_colors(void) {
  s_active_theme = &s_theme_ink;

  // Battery: quiet while healthy — the chip bands and the bar paints only
  // once the charge wants a charger (>=25 plain, 15-24 yellow, <=14 red)
  s_battery_level = 100;
  TEST_ASSERT_EQUAL_HEX(s_theme_ink.text_primary, get_source_color(DATA_SOURCE_BATTERY));

  s_battery_level = 25;  // boundary: still quiet
  TEST_ASSERT_EQUAL_HEX(s_theme_ink.text_primary, get_source_color(DATA_SOURCE_BATTERY));

  s_battery_level = 24;  // boundary: yellow
  TEST_ASSERT_EQUAL_HEX(s_theme_ink.status_yellow, get_source_color(DATA_SOURCE_BATTERY));

  s_battery_level = 15;
  TEST_ASSERT_EQUAL_HEX(s_theme_ink.status_yellow, get_source_color(DATA_SOURCE_BATTERY));

  s_battery_level = 14;  // boundary: red
  TEST_ASSERT_EQUAL_HEX(s_theme_ink.status_red, get_source_color(DATA_SOURCE_BATTERY));

  s_battery_level = 0;
  TEST_ASSERT_EQUAL_HEX(s_theme_ink.status_red, get_source_color(DATA_SOURCE_BATTERY));
}

// Thursday 31 December 1970 — the same date the settings page uses as its
// example, so the UI, the docs and the tests all say the same thing.
static struct tm epoch_new_years_eve(void) {
  struct tm t;
  memset(&t, 0, sizeof(t));
  t.tm_mday = 31;
  t.tm_mon = 11;   // December
  t.tm_year = 70;  // 1970
  t.tm_wday = 4;   // Thursday
  t.tm_yday = 364;
  return t;
}

void test_format_date_string_should_render_every_body(void) {
  char buf[64];
  struct tm t = epoch_new_years_eve();

  // Bodies, with the weekday hidden so each is seen on its own.
  format_date_string(DATE_FORMAT_ISO, SHORT_DATE_MONTH_DAY, DOW_HIDDEN, &t, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("1970-12-31", buf);

  format_date_string(DATE_FORMAT_DOS, SHORT_DATE_MONTH_DAY, DOW_HIDDEN, &t, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("31-12-1970", buf);

  format_date_string(DATE_FORMAT_TEXT, SHORT_DATE_MONTH_DAY, DOW_HIDDEN, &t, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("DEC 31st, 1970", buf);

  // Short defers to the short-date setting for its order.
  format_date_string(DATE_FORMAT_SHORT, SHORT_DATE_MONTH_DAY, DOW_HIDDEN, &t, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("12-31", buf);
  format_date_string(DATE_FORMAT_SHORT, SHORT_DATE_DAY_MONTH, DOW_HIDDEN, &t, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("31-12", buf);

  format_date_string(DATE_FORMAT_DAY_MON, SHORT_DATE_MONTH_DAY, DOW_HIDDEN, &t, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("31 DEC", buf);
  // Daybreak's face: weekday first, the day zero-padded.
  t.tm_mon = 11;
  t.tm_mday = 8;
  t.tm_wday = 2;
  format_date_string(DATE_FORMAT_DAY_MON, SHORT_DATE_MONTH_DAY, DOW_BEFORE, &t, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("TUE 08 DEC", buf);
  t = epoch_new_years_eve();

  // An unrecognized format falls back to the default rather than emptying the
  // date.
  format_date_string(99, SHORT_DATE_MONTH_DAY, DOW_HIDDEN, &t, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("31 DEC", buf);
}

// Reference spellings for the sweep below, spelled out independently of the
// implementation under test so a typo on either side is caught, not shared.
static const char* kMonthAbbr[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                   "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
static const char* ref_ordinal_suffix(int day) {
  if (day >= 11 && day <= 13) return "th";
  switch (day % 10) {
    case 1:
      return "st";
    case 2:
      return "nd";
    case 3:
      return "rd";
    default:
      return "th";
  }
}

void test_every_date_combination_should_stay_short(void) {
  // The date sits under the clock, inside the panel; the text format
  // abbreviates so the longest stays within 18 characters.
  const int cap = 18;
  const int month_days[] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  char buf[64];
  struct tm t = epoch_new_years_eve();

  for (int month = 0; month < 12; month++) {
    t.tm_mon = month;
    for (int day = 1; day <= month_days[month]; day++) {
      t.tm_mday = day;
      for (int fmt = 0; fmt <= DATE_FORMAT_DAY_MON; fmt++) {
        for (int dow = 0; dow <= 2; dow++) {
          format_date_string(fmt, SHORT_DATE_MONTH_DAY, dow, &t, buf, sizeof(buf));
          if ((int)strlen(buf) > cap) {
            char msg[96];
            snprintf(msg, sizeof(msg), "%s = %d cells, over %d", buf, (int)strlen(buf), cap);
            TEST_FAIL_MESSAGE(msg);
          }
          // The TEXT body in full, suffix included, against the reference
          // spelling above — every day of the year, not just samples.
          if (fmt == DATE_FORMAT_DAY_MON && dow == DOW_HIDDEN) {
            char want[16];
            snprintf(want, sizeof(want), "%02d %s", day, kMonthAbbr[t.tm_mon]);
            TEST_ASSERT_EQUAL_STRING(want, buf);
          }
          if (fmt == DATE_FORMAT_TEXT && dow == DOW_HIDDEN) {
            char want[64];
            snprintf(want, sizeof(want), "%s %d%s, %d", kMonthAbbr[t.tm_mon], day,
                     ref_ordinal_suffix(day), t.tm_year + 1900);
            TEST_ASSERT_EQUAL_STRING(want, buf);
          }
        }
      }
    }
  }
}

void test_weekday_position_should_be_independent_of_the_body(void) {
  char buf[64];
  struct tm t = epoch_new_years_eve();

  // The weekday setting applies to every body, which is the whole point of
  // splitting it out of the format.
  int bodies[] = {DATE_FORMAT_ISO, DATE_FORMAT_DOS, DATE_FORMAT_TEXT, DATE_FORMAT_SHORT,
                  DATE_FORMAT_DAY_MON};
  for (unsigned i = 0; i < sizeof(bodies) / sizeof(bodies[0]); i++) {
    format_date_string(bodies[i], SHORT_DATE_MONTH_DAY, DOW_BEFORE, &t, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING_LEN("THU ", buf, 4);
    TEST_ASSERT_EQUAL_INT(0, date_dow_offset(DOW_BEFORE, buf));

    format_date_string(bodies[i], SHORT_DATE_MONTH_DAY, DOW_AFTER, &t, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("THU", buf + strlen(buf) - DOW_LEN);
    TEST_ASSERT_EQUAL_INT((int)strlen(buf) - DOW_LEN, date_dow_offset(DOW_AFTER, buf));

    format_date_string(bodies[i], SHORT_DATE_MONTH_DAY, DOW_HIDDEN, &t, buf, sizeof(buf));
    TEST_ASSERT_NULL(strstr(buf, "THU"));
    // Hidden means there is nothing to accent.
    TEST_ASSERT_EQUAL_INT(-1, date_dow_offset(DOW_HIDDEN, buf));
  }

  format_date_string(DATE_FORMAT_ISO, SHORT_DATE_MONTH_DAY, DOW_BEFORE, &t, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("THU 1970-12-31", buf);
  format_date_string(DATE_FORMAT_ISO, SHORT_DATE_MONTH_DAY, DOW_AFTER, &t, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("1970-12-31 THU", buf);

  // Degenerate input must stay in bounds rather than index before the string.
  TEST_ASSERT_EQUAL_INT(-1, date_dow_offset(DOW_AFTER, ""));
  TEST_ASSERT_EQUAL_INT(0, date_dow_offset(DOW_BEFORE, ""));
}

void test_short_date_should_stay_short_whatever_the_date_format(void) {
  char buf[16];
  struct tm t = epoch_new_years_eve();

  // The complication always renders the year-less form, and must fit the
  // 11-character top slot in every combination.
  for (int shortfmt = 0; shortfmt <= 1; shortfmt++) {
    for (int dow = 0; dow <= 2; dow++) {
      format_short_date_string(shortfmt, dow, &t, buf, sizeof(buf));
      TEST_ASSERT_TRUE(strlen(buf) <= 11);
      TEST_ASSERT_NULL(strstr(buf, "1970"));
    }
  }

  format_short_date_string(SHORT_DATE_MONTH_DAY, DOW_BEFORE, &t, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("THU 12-31", buf);
  format_short_date_string(SHORT_DATE_DAY_MONTH, DOW_AFTER, &t, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("31-12 THU", buf);
  format_short_date_string(SHORT_DATE_DAY_MONTH, DOW_HIDDEN, &t, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("31-12", buf);
}

void test_date_strip_dow_should_drop_the_weekday_and_its_space(void) {
  char out[16];

  date_strip_dow(DOW_BEFORE, "THU 12-31", out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("12-31", out);
  date_strip_dow(DOW_AFTER, "12-31 THU", out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("12-31", out);
  date_strip_dow(DOW_HIDDEN, "12-31", out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("12-31", out);

  // Degenerate input and tiny buffers stay in bounds.
  date_strip_dow(DOW_BEFORE, "", out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("", out);
  date_strip_dow(DOW_AFTER, "TH", out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("TH", out);
  char small[4] = "xxx";
  date_strip_dow(DOW_BEFORE, "THU 12-31", small, sizeof(small));
  TEST_ASSERT_EQUAL_STRING("12-", small);
  date_strip_dow(DOW_BEFORE, "THU 12-31", small, 0);
  TEST_ASSERT_EQUAL_STRING("12-", small);
}

void test_short_date_should_drop_the_weekday_only_in_a_narrow_slot(void) {
  test_apply_theme();
  s_settings_dow_position = DOW_BEFORE;
  snprintf(s_short_date_display, sizeof(s_short_date_display), "THU 12-31");

  mock_text_runs_reset();
  draw_short_date_complication(NULL, (GRect)SLOT_RECT_BOTTOM_LEFT, DATA_SOURCE_SHORT_DATE);
  TEST_ASSERT_EQUAL_INT(1, mock_text_run_count);
  TEST_ASSERT_EQUAL_STRING("12-31", mock_text_runs[0]);

  mock_text_runs_reset();
  draw_short_date_complication(NULL, GRect(0, 0, 9 * MOCK_TEXT_CHAR_W, WINDOW_H),
                               DATA_SOURCE_SHORT_DATE);
  TEST_ASSERT_EQUAL_INT(2, mock_text_run_count);
  TEST_ASSERT_EQUAL_STRING("THU", mock_text_runs[0]);
  TEST_ASSERT_EQUAL_STRING(" 12-31", mock_text_runs[1]);
}

void test_settings_should_round_trip_through_persistence(void) {
  mock_persist_reset();

  s_settings_theme = THEME_SETTING_PAPER;
  s_settings_date_format = DATE_FORMAT_TEXT;
  s_complication_slots[0].source = DATA_SOURCE_BEATS;
  s_complication_slots[4].source = DATA_SOURCE_WEEK_NUMBER;

  // Persist exactly as inbox_received_callback does, via the dedicated keys.
  persist_write_int(PERSIST_KEY_SETTINGS_THEME, s_settings_theme);
  persist_write_int(PERSIST_KEY_SETTINGS_DATE_FORMAT, s_settings_date_format);
  persist_write_int(PERSIST_KEY_SLOT_1, s_complication_slots[0].source);
  persist_write_int(PERSIST_KEY_SLOT_5, s_complication_slots[4].source);

  // Simulate a relaunch: globals reset to defaults
  s_settings_theme = 0;
  s_settings_date_format = 0;
  s_complication_slots[0].source = DATA_SOURCE_EMPTY;
  s_complication_slots[4].source = DATA_SOURCE_EMPTY;

  load_settings();
  TEST_ASSERT_EQUAL_INT(THEME_SETTING_PAPER, s_settings_theme);
  TEST_ASSERT_EQUAL_INT(DATE_FORMAT_TEXT, s_settings_date_format);
  TEST_ASSERT_EQUAL_INT(DATA_SOURCE_BEATS, s_complication_slots[0].source);
  TEST_ASSERT_EQUAL_INT(DATA_SOURCE_WEEK_NUMBER, s_complication_slots[4].source);
}

void test_every_settings_and_slot_row_should_round_trip_through_persistence(void) {
  static const ComplicationDataSource kSlotsChosen[NUM_SLOTS] = {
      DATA_SOURCE_STEPS,       DATA_SOURCE_SLEEP,      DATA_SOURCE_BATTERY,
      DATA_SOURCE_WEEK_NUMBER, DATA_SOURCE_SHORT_DATE, DATA_SOURCE_BEATS};
  const unsigned settings_count = sizeof(s_settings_fields) / sizeof(s_settings_fields[0]);
  mock_persist_reset();
  mock_dict_reset();
  // Each setting gets its own value, off every default.
  for (unsigned i = 0; i < settings_count; i++) {
    mock_dict_add_int(*s_settings_fields[i].message_key, 30 + (int)i);
  }
  for (int i = 0; i < NUM_SLOTS; i++) {
    mock_dict_add_int(*s_slot_keys[i].message_key, kSlotsChosen[i]);
  }
  inbox_received_callback(NULL, NULL);

  for (unsigned i = 0; i < settings_count; i++) {
    TEST_ASSERT_EQUAL_INT(30 + (int)i, *s_settings_fields[i].target);
    TEST_ASSERT_EQUAL_INT(30 + (int)i, persist_read_int(s_settings_fields[i].persist_key));
  }
  for (int i = 0; i < NUM_SLOTS; i++) {
    TEST_ASSERT_EQUAL_INT(kSlotsChosen[i], s_complication_slots[i].source);
    TEST_ASSERT_EQUAL_INT(kSlotsChosen[i], persist_read_int(s_slot_keys[i].persist_key));
  }

  for (unsigned i = 0; i < settings_count; i++) *s_settings_fields[i].target = 0;
  for (int i = 0; i < NUM_SLOTS; i++) s_complication_slots[i].source = DATA_SOURCE_EMPTY;
  load_settings();

  for (unsigned i = 0; i < settings_count; i++) {
    TEST_ASSERT_EQUAL_INT(30 + (int)i, *s_settings_fields[i].target);
  }
  for (int i = 0; i < NUM_SLOTS; i++) {
    TEST_ASSERT_EQUAL_INT(kSlotsChosen[i], s_complication_slots[i].source);
  }
}

void test_persist_keys_should_be_unique(void) {
  static const uint32_t kKeys[] = {
      PERSIST_KEY_SETTINGS_THEME,
      PERSIST_KEY_SETTINGS_DATE_FORMAT,
      PERSIST_KEY_SLOT_1,
      PERSIST_KEY_SLOT_2,
      PERSIST_KEY_SLOT_3,
      PERSIST_KEY_SLOT_4,
      PERSIST_KEY_SLOT_5,
      PERSIST_KEY_SETTINGS_SHORT_DATE_FORMAT,
      PERSIST_KEY_SLOT_6,
      PERSIST_KEY_SETTINGS_DOW_POSITION,
      PERSIST_KEY_LONGITUDE,
      PERSIST_KEY_LATITUDE,
      PERSIST_KEY_SETTINGS_NIGHT_THEME,
  };
  const unsigned count = sizeof(kKeys) / sizeof(kKeys[0]);
  for (unsigned i = 0; i < count; i++) {
    for (unsigned j = i + 1; j < count; j++) {
      TEST_ASSERT_NOT_EQUAL_UINT32_MESSAGE(kKeys[i], kKeys[j], "two PERSIST_KEY_* share a value");
    }
  }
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

void test_settings_persistence_is_decoupled_from_message_key_ids(void) {
  // Settings must load from their own PERSIST_KEY_* constants, never from the
  // auto-generated MESSAGE_KEY_* ids. This guards against the old shortcut
  // where reordering package.json's messageKeys would scramble saved data.
  mock_persist_reset();

  // Real saved values, under the dedicated persist keys.
  persist_write_int(PERSIST_KEY_SETTINGS_THEME, 2);
  persist_write_int(PERSIST_KEY_SLOT_1, DATA_SOURCE_BEATS);

  // Decoys under the message-key ids — load_settings must ignore these.
  persist_write_int(MESSAGE_KEY_SETTINGS_THEME, 99);
  persist_write_int(MESSAGE_KEY_SLOT_1, DATA_SOURCE_BATTERY);

  s_settings_theme = 0;
  s_complication_slots[0].source = DATA_SOURCE_EMPTY;

  load_settings();
  TEST_ASSERT_EQUAL_INT(2, s_settings_theme);
  TEST_ASSERT_EQUAL_INT(DATA_SOURCE_BEATS, s_complication_slots[0].source);
}

void test_health_read_table_should_pin_each_summed_metric(void) {
  const struct {
    int* global;
    HealthMetric metric;
  } want[] = {
      {&s_step_count, HealthMetricStepCount},
      {&s_sleep_seconds, HealthMetricSleepSeconds},
      {&s_active_minutes, HealthMetricActiveSeconds},
  };
  const unsigned rows = sizeof(s_health_reads) / sizeof(s_health_reads[0]);
  TEST_ASSERT_EQUAL_UINT(sizeof(want) / sizeof(want[0]), rows);
  for (unsigned w = 0; w < sizeof(want) / sizeof(want[0]); w++) {
    bool found = false;
    for (unsigned j = 0; j < rows; j++) {
      if (s_health_reads[j].target == want[w].global) {
        TEST_ASSERT_FALSE(found);  // one row per global, no shadows
        found = true;
        TEST_ASSERT_EQUAL_INT(want[w].metric, s_health_reads[j].metric);
      }
    }
    TEST_ASSERT_TRUE(found);
  }
}

void test_update_health_info_should_read_heart_rate_from_the_minute_history(void) {
  // The mock reports HR inaccessible for range queries (like real firmware),
  // so this passing proves the permission check is an instant query.
  s_complication_slots[4].source = DATA_SOURCE_HEART_RATE;
  mock_heart_rate_history_bpm = 72;
  mock_heart_rate_history_at = time(NULL) - 50 * 60;
  update_health_info();
  TEST_ASSERT_EQUAL_INT(72, s_heart_rate);

  char buf[16];
  get_source_data(DATA_SOURCE_HEART_RATE, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("72", buf);

  update_health_info();
  TEST_ASSERT_EQUAL_INT(1, mock_minute_history_count);
  TEST_ASSERT_EQUAL_INT(0, mock_health_peek_count);

  // Two hours after the reading: the no-data state, without reading the history again.
  mock_time_offset += 70 * 60;
  update_health_info();
  TEST_ASSERT_EQUAL_INT(0, s_heart_rate);
  get_source_data(DATA_SOURCE_HEART_RATE, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("--", buf);
  TEST_ASSERT_EQUAL_INT(1, mock_minute_history_count);
}

void test_update_health_info_should_show_no_heart_rate_without_a_recent_reading(void) {
  s_complication_slots[4].source = DATA_SOURCE_HEART_RATE;
  mock_heart_rate_history_bpm = 72;
  mock_heart_rate_history_at = time(NULL) - 3 * 60 * 60;
  update_health_info();
  TEST_ASSERT_EQUAL_INT(0, s_heart_rate);
}

void test_heart_rate_event_reading_should_last_two_hours(void) {
  s_complication_slots[4].source = DATA_SOURCE_HEART_RATE;
  mock_heart_rate = 72;
  health_handler(HealthEventHeartRateUpdate, NULL);
  TEST_ASSERT_EQUAL_INT(72, s_heart_rate);

  // PebbleOS drops its own value after 15 minutes; the face keeps it.
  mock_heart_rate = 0;
  mock_time_offset += HEART_RATE_MAX_AGE_S - 60;
  update_health_info();
  TEST_ASSERT_EQUAL_INT(72, s_heart_rate);

  mock_time_offset += 60;
  update_health_info();
  TEST_ASSERT_EQUAL_INT(0, s_heart_rate);
  TEST_ASSERT_EQUAL_INT(0, mock_minute_history_count);
}

void test_heart_rate_event_without_a_value_should_keep_the_last_reading(void) {
  s_complication_slots[4].source = DATA_SOURCE_HEART_RATE;
  mock_heart_rate = 72;
  health_handler(HealthEventHeartRateUpdate, NULL);
  mock_heart_rate = 0;
  health_handler(HealthEventHeartRateUpdate, NULL);
  TEST_ASSERT_EQUAL_INT(72, s_heart_rate);
}

void test_heart_rate_history_should_be_read_when_a_window_takes_heart_rate(void) {
  set_slots(kSlotsNoHealth);
  mock_heart_rate_history_bpm = 58;
  mock_heart_rate_history_at = time(NULL) - 10 * 60;
  update_health_info();
  TEST_ASSERT_EQUAL_INT(0, mock_minute_history_count);
  TEST_ASSERT_EQUAL_INT(0, s_heart_rate);

  s_complication_slots[0].source = DATA_SOURCE_HEART_RATE;
  update_health_info();
  TEST_ASSERT_EQUAL_INT(1, mock_minute_history_count);
  TEST_ASSERT_EQUAL_INT(58, s_heart_rate);
}

void test_update_health_info_should_do_nothing_with_no_health_slots(void) {
  set_slots(kSlotsNoHealth);

  update_health_info();
  TEST_ASSERT_EQUAL_INT(0, mock_health_accessible_count);
  TEST_ASSERT_EQUAL_INT(0, mock_health_sum_today_count);
  TEST_ASSERT_EQUAL_INT(0, mock_health_peek_count);
}

void test_update_health_info_should_read_only_displayed_metrics(void) {
  set_slots(kSlotsOnlySteps);

  update_health_info();
  // Steps alone: one accessibility check, one sum; no sleep/active/HR reads.
  TEST_ASSERT_EQUAL_INT(1, mock_health_accessible_count);
  TEST_ASSERT_EQUAL_INT(1, mock_health_sum_today_count);
  TEST_ASSERT_EQUAL_INT(0, mock_health_peek_count);
}

// PebbleOS posts MovementUpdate per accel batch at motion rate; a step- or
// sleep-bearing slot turns every one into a render. HEALTH_EVENT_THROTTLE_S
// bounds that to one refresh per window.
void test_health_handler_should_throttle_movement_updates(void) {
  set_slots(kSlotsOnlySteps);

  health_handler(HealthEventMovementUpdate, NULL);
  TEST_ASSERT_EQUAL_INT(1, mock_health_accessible_count);
  int dirty_after_first = mock_mark_dirty_count;

  mock_time_offset += 3;  // inside the window: dropped, no work, no redraw
  health_handler(HealthEventMovementUpdate, NULL);
  TEST_ASSERT_EQUAL_INT(1, mock_health_accessible_count);
  TEST_ASSERT_EQUAL_INT(dirty_after_first, mock_mark_dirty_count);
}

void test_health_handler_should_throttle_each_event_type_separately(void) {
  set_slots(kSlotsAllHealth);

  health_handler(HealthEventMovementUpdate, NULL);
  TEST_ASSERT_EQUAL_INT(2, mock_health_accessible_count);
  mock_time_offset += 1;
  health_handler(HealthEventSleepUpdate, NULL);
  TEST_ASSERT_EQUAL_INT(3, mock_health_accessible_count);
}

void test_health_handler_should_refresh_again_after_the_throttle_window(void) {
  set_slots(kSlotsOnlySteps);

  health_handler(HealthEventMovementUpdate, NULL);
  TEST_ASSERT_EQUAL_INT(1, mock_health_accessible_count);

  mock_time_offset += HEALTH_EVENT_THROTTLE_S + 1;
  health_handler(HealthEventMovementUpdate, NULL);
  TEST_ASSERT_EQUAL_INT(2, mock_health_accessible_count);
}

// A posted HR reading is already fresh — stale BPM is worse than a redraw —
// so heart-rate events bypass the throttle.
void test_health_handler_should_not_throttle_heart_rate_updates(void) {
  s_complication_slots[4].source = DATA_SOURCE_HEART_RATE;

  health_handler(HealthEventMovementUpdate, NULL);  // opens a throttle window
  TEST_ASSERT_EQUAL_INT(1, mock_health_accessible_count);
  health_handler(HealthEventHeartRateUpdate, NULL);
  health_handler(HealthEventHeartRateUpdate, NULL);
  TEST_ASSERT_EQUAL_INT(3, mock_health_accessible_count);
}

// SignificantUpdate is the applib cache-invalidated signal — rare and
// load-bearing, so it never waits out the throttle window.
void test_health_handler_should_not_throttle_significant_updates(void) {
  set_slots(kSlotsOnlySteps);

  health_handler(HealthEventMovementUpdate, NULL);  // opens a throttle window
  TEST_ASSERT_EQUAL_INT(1, mock_health_accessible_count);
  health_handler(HealthEventSignificantUpdate, NULL);
  TEST_ASSERT_EQUAL_INT(2, mock_health_accessible_count);
}

static void reset_health_read_counts(void) {
  mock_health_accessible_count = 0;
  mock_health_sum_today_count = 0;
  mock_health_peek_count = 0;
}

void test_health_events_should_read_only_their_own_metrics(void) {
  set_slots(kSlotsAllHealth);

  // Movement: steps and active minutes.
  s_sleep_seconds = 111;
  s_heart_rate = 77;
  health_handler(HealthEventMovementUpdate, NULL);
  TEST_ASSERT_EQUAL_INT(2, mock_health_accessible_count);
  TEST_ASSERT_EQUAL_INT(2, mock_health_sum_today_count);
  TEST_ASSERT_EQUAL_INT(0, mock_health_peek_count);
  TEST_ASSERT_EQUAL_INT((int)mock_health_sum_today_value[HealthMetricStepCount], s_step_count);
  TEST_ASSERT_EQUAL_INT(111, s_sleep_seconds);
  TEST_ASSERT_EQUAL_INT(77, s_heart_rate);

  // Sleep: sleep alone.
  reset_health_read_counts();
  mock_time_offset += HEALTH_EVENT_THROTTLE_S + 1;
  health_handler(HealthEventSleepUpdate, NULL);
  TEST_ASSERT_EQUAL_INT(1, mock_health_accessible_count);
  TEST_ASSERT_EQUAL_INT(1, mock_health_sum_today_count);
  TEST_ASSERT_EQUAL_INT(0, mock_health_peek_count);
  TEST_ASSERT_EQUAL_INT((int)mock_health_sum_today_value[HealthMetricSleepSeconds],
                        s_sleep_seconds);
  TEST_ASSERT_EQUAL_INT(77, s_heart_rate);

  // Heart rate: HR alone, through the peek.
  reset_health_read_counts();
  mock_heart_rate = 64;
  health_handler(HealthEventHeartRateUpdate, NULL);
  TEST_ASSERT_EQUAL_INT(1, mock_health_accessible_count);
  TEST_ASSERT_EQUAL_INT(0, mock_health_sum_today_count);
  TEST_ASSERT_EQUAL_INT(1, mock_health_peek_count);
  TEST_ASSERT_EQUAL_INT(64, s_heart_rate);
  TEST_ASSERT_EQUAL_INT((int)mock_health_sum_today_value[HealthMetricSleepSeconds],
                        s_sleep_seconds);

  // Significant: everything, heart rate from the reading in hand.
  reset_health_read_counts();
  health_handler(HealthEventSignificantUpdate, NULL);
  TEST_ASSERT_EQUAL_INT(4, mock_health_accessible_count);
  TEST_ASSERT_EQUAL_INT(3, mock_health_sum_today_count);
  TEST_ASSERT_EQUAL_INT(0, mock_health_peek_count);
}

void test_health_events_the_face_does_not_use_should_read_nothing(void) {
  set_slots(kSlotsAllHealth);

  health_handler(HealthEventMetricAlert, NULL);
  TEST_ASSERT_EQUAL_INT(0, mock_health_accessible_count);
}

void test_minute_tick_should_read_every_health_metric(void) {
  set_slots(kSlotsAllHealth);

  struct tm t = {0};
  t.tm_min = 14;
  tick_handler(&t, MINUTE_UNIT);
  TEST_ASSERT_EQUAL_INT(4, mock_health_accessible_count);
  TEST_ASSERT_EQUAL_INT(3, mock_health_sum_today_count);
  TEST_ASSERT_EQUAL_INT(1, mock_minute_history_count);
}

void test_undisplayed_health_metrics_should_read_as_no_data(void) {
  set_slots(kSlotsNoHealth);

  s_step_count = 4321;
  update_health_info();
  TEST_ASSERT_EQUAL_INT(-1, s_step_count);
}

void test_inbox_should_parse_slot_assignments(void) {
  mock_persist_reset();
  mock_dict_reset();
  mock_dict_add_cstring(MESSAGE_KEY_SLOT_1, "5");  // Clay sends strings
  mock_dict_add_int(MESSAGE_KEY_SLOT_5, 10);

  inbox_received_callback(NULL, NULL);

  TEST_ASSERT_EQUAL_INT(DATA_SOURCE_BEATS, s_complication_slots[0].source);
  TEST_ASSERT_EQUAL_INT(DATA_SOURCE_WEEK_NUMBER, s_complication_slots[4].source);
  TEST_ASSERT_EQUAL_INT(DATA_SOURCE_BEATS, persist_read_int(PERSIST_KEY_SLOT_1));
  TEST_ASSERT_EQUAL_INT(DATA_SOURCE_WEEK_NUMBER, persist_read_int(PERSIST_KEY_SLOT_5));
}

void test_inbox_should_parse_the_newer_settings_and_the_sixth_window(void) {
  // Every other setting has a round-trip test; these three were added without
  // one, and a wiring gap in exactly this plumbing has broken a real build
  // before — a message key referenced in C but missing from package.json.
  mock_persist_reset();
  mock_dict_reset();
  mock_dict_add_cstring(MESSAGE_KEY_SETTINGS_SHORT_DATE_FORMAT, "0");  // Clay sends strings
  mock_dict_add_int(MESSAGE_KEY_SETTINGS_DOW_POSITION, DOW_HIDDEN);
  mock_dict_add_cstring(MESSAGE_KEY_SLOT_6, "10");

  inbox_received_callback(NULL, NULL);

  TEST_ASSERT_EQUAL_INT(SHORT_DATE_MONTH_DAY, s_settings_short_date_format);
  TEST_ASSERT_EQUAL_INT(DOW_HIDDEN, s_settings_dow_position);
  TEST_ASSERT_EQUAL_INT(DATA_SOURCE_WEEK_NUMBER, s_complication_slots[5].source);

  TEST_ASSERT_EQUAL_INT(0, persist_read_int(PERSIST_KEY_SETTINGS_SHORT_DATE_FORMAT));
  TEST_ASSERT_EQUAL_INT(DOW_HIDDEN, persist_read_int(PERSIST_KEY_SETTINGS_DOW_POSITION));
  TEST_ASSERT_EQUAL_INT(DATA_SOURCE_WEEK_NUMBER, persist_read_int(PERSIST_KEY_SLOT_6));

  // ...and load_settings() must restore what the inbox persisted, or the choice
  // silently reverts on the next launch.
  s_settings_short_date_format = SHORT_DATE_DAY_MONTH;
  s_settings_dow_position = 0;
  s_complication_slots[5].source = DATA_SOURCE_BATTERY;

  load_settings();

  TEST_ASSERT_EQUAL_INT(SHORT_DATE_MONTH_DAY, s_settings_short_date_format);
  TEST_ASSERT_EQUAL_INT(DOW_HIDDEN, s_settings_dow_position);
  TEST_ASSERT_EQUAL_INT(DATA_SOURCE_WEEK_NUMBER, s_complication_slots[5].source);
}

void test_refresh_state_should_reformat_the_date_when_settings_change(void) {
  s_settings_dow_position = DOW_BEFORE;
  refresh_state();  // primes the format cache for (today, these settings)
  char with_dow[64];
  strcpy(with_dow, s_date_display);

  s_settings_dow_position = DOW_HIDDEN;
  refresh_state();
  TEST_ASSERT_TRUE(strcmp(with_dow, s_date_display) != 0);

  s_settings_dow_position = DOW_BEFORE;
  refresh_state();
  TEST_ASSERT_EQUAL_STRING(with_dow, s_date_display);
}

void test_refresh_state_should_keep_date_output_when_nothing_changes(void) {
  refresh_state();
  char once[64];
  char once_short[16];
  strcpy(once, s_date_display);
  strcpy(once_short, s_short_date_display);
  refresh_state();
  TEST_ASSERT_EQUAL_STRING(once, s_date_display);
  TEST_ASSERT_EQUAL_STRING(once_short, s_short_date_display);
}

void test_tick_handler_should_refresh_quiet_time_state(void) {
  struct tm t = {0};

  mock_quiet_time_active = true;
  tick_handler(&t, MINUTE_UNIT);
  TEST_ASSERT_TRUE(s_quiet_time_active);

  mock_quiet_time_active = false;
  tick_handler(&t, MINUTE_UNIT);
  TEST_ASSERT_FALSE(s_quiet_time_active);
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

void test_init_should_subscribe_only_what_the_default_layout_uses(void) {
  init();
  TEST_ASSERT_EQUAL_INT(1, mock_tick_subscribe_count);
  TEST_ASSERT_EQUAL_INT(MINUTE_UNIT, mock_tick_units);
  TEST_ASSERT_EQUAL_INT(1, mock_connection_subscribe_count);
  TEST_ASSERT_EQUAL_INT(1, mock_health_subscribe_count);
  TEST_ASSERT_EQUAL_INT(1, mock_battery_subscribe_count);
}

void test_init_should_subscribe_the_battery_when_a_slot_shows_it(void) {
  mock_battery_percent = 37;
  s_complication_slots[1].source = DATA_SOURCE_BATTERY;
  init();
  TEST_ASSERT_EQUAL_INT(1, mock_battery_subscribe_count);
  TEST_ASSERT_EQUAL_INT(37, s_battery_level);
}

void test_removing_every_health_slot_should_unsubscribe_health(void) {
  init();
  TEST_ASSERT_EQUAL_INT(1, mock_health_subscribe_count);

  mock_dict_reset();
  mock_dict_add_int(MESSAGE_KEY_SLOT_4, DATA_SOURCE_WEEK_NUMBER);
  mock_dict_add_int(MESSAGE_KEY_SLOT_6, DATA_SOURCE_WEEK_NUMBER);
  inbox_received_callback(NULL, NULL);
  TEST_ASSERT_EQUAL_INT(0, mock_health_unsubscribe_count);  // HR still shown

  mock_dict_reset();
  mock_dict_add_int(MESSAGE_KEY_SLOT_5, DATA_SOURCE_WEEK_NUMBER);
  inbox_received_callback(NULL, NULL);
  TEST_ASSERT_EQUAL_INT(1, mock_health_unsubscribe_count);

  mock_dict_reset();
  mock_dict_add_int(MESSAGE_KEY_SLOT_5, DATA_SOURCE_STEPS);
  inbox_received_callback(NULL, NULL);
  TEST_ASSERT_EQUAL_INT(2, mock_health_subscribe_count);
}

void test_adding_a_battery_slot_should_subscribe_and_show_the_current_level(void) {
  init();
  mock_dict_reset();
  mock_dict_add_int(MESSAGE_KEY_SLOT_2, DATA_SOURCE_WEEK_NUMBER);
  inbox_received_callback(NULL, NULL);
  TEST_ASSERT_EQUAL_INT(1, mock_battery_unsubscribe_count);
  mock_battery_percent = 42;
  mock_battery_charging = true;

  mock_dict_reset();
  mock_dict_add_int(MESSAGE_KEY_SLOT_3, DATA_SOURCE_BATTERY);
  inbox_received_callback(NULL, NULL);
  TEST_ASSERT_EQUAL_INT(2, mock_battery_subscribe_count);
  TEST_ASSERT_EQUAL_INT(42, s_battery_level);
  TEST_ASSERT_TRUE(s_battery_charging);

  mock_dict_reset();
  mock_dict_add_int(MESSAGE_KEY_SLOT_3, DATA_SOURCE_SLEEP);
  inbox_received_callback(NULL, NULL);
  TEST_ASSERT_EQUAL_INT(2, mock_battery_unsubscribe_count);
}

void test_wanted_subscriptions_should_follow_the_slots(void) {
  set_slots(kSlotsNoHealth);
  SubscriptionSet want = wanted_subscriptions();
  TEST_ASSERT_FALSE(want.battery);
  TEST_ASSERT_FALSE(want.health);

  set_slots(kSlotsAllHealth);
  s_complication_slots[4].source = DATA_SOURCE_BATTERY;
  want = wanted_subscriptions();
  TEST_ASSERT_TRUE(want.battery);
  TEST_ASSERT_TRUE(want.health);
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

void test_update_health_info_should_fall_back_to_sentinels_without_permission(void) {
  // Boot layout keeps STEPS and ACTV in the bottom row throughout.
  mock_health_accessible[HealthMetricStepCount] = HealthServiceAccessibilityMaskNoPermission;
  s_step_count = 4321;  // stale value: a denied metric must clear it
  update_health_info();
  TEST_ASSERT_EQUAL_INT(-1, s_step_count);

  mock_health_accessible[HealthMetricSleepSeconds] = HealthServiceAccessibilityMaskNoPermission;
  s_complication_slots[1].source = DATA_SOURCE_SLEEP;
  s_sleep_seconds = 7 * 3600;
  update_health_info();
  TEST_ASSERT_EQUAL_INT(-1, s_sleep_seconds);

  // HR is the instant-read divergence: denied, the code must not even peek.
  mock_health_accessible[HealthMetricHeartRateBPM] = HealthServiceAccessibilityMaskNoPermission;
  s_complication_slots[0].source = DATA_SOURCE_HEART_RATE;
  s_heart_rate = 55;
  int peeks = mock_health_peek_count;
  update_health_info();
  TEST_ASSERT_EQUAL_INT(0, s_heart_rate);
  TEST_ASSERT_EQUAL_INT(peeks, mock_health_peek_count);

  mock_health_accessible[HealthMetricActiveSeconds] = HealthServiceAccessibilityMaskNoPermission;
  s_active_minutes = 42;  // stale value: a denied metric must clear it
  update_health_info();
  TEST_ASSERT_EQUAL_INT(-1, s_active_minutes);
}

void test_clock_should_follow_the_12h_24h_settings(void) {
  main_window_load(NULL);
  mock_clock_24h = true;
  refresh_state();
  TEST_ASSERT_EQUAL_INT(5, (int)strlen(s_time_text));
  TEST_ASSERT_EQUAL_INT(':', s_time_text[2]);

  // 12-hour form drops the leading zero. Pin the wall clock at 09:05 local
  // so the strip branch cannot hide: "%I:%M" would give "09:05".
  mock_clock_24h = false;
  mock_clock_to(local_time_at(1, 15, 9, 5));
  refresh_state();
  TEST_ASSERT_EQUAL_INT(4, (int)strlen(s_time_text));
  TEST_ASSERT_EQUAL_INT('9', s_time_text[0]);
  TEST_ASSERT_EQUAL_INT(':', s_time_text[1]);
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

void test_empty_and_unknown_sources_should_draw_nothing(void) {
  char buf[16];
  get_source_data(DATA_SOURCE_EMPTY, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("", buf);
  get_source_data((ComplicationDataSource)99, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("", buf);

  TEST_ASSERT_NULL(complication_spec(DATA_SOURCE_EMPTY)->draw);
  TEST_ASSERT_NULL(complication_spec((ComplicationDataSource)99));

  // Canvas level: a vacated bottom-left draws neither title nor value — no
  // text run may start inside its rect.
  test_apply_theme();
  s_complication_slots[2].source = DATA_SOURCE_EMPTY;
  mock_text_runs_reset();
  canvas_update_proc(NULL, NULL);
  GRect vacated = s_complication_slots[2].box_rect;
  for (int i = 0; i < mock_text_run_count; i++) {
    GRect b = mock_text_run_boxes[i];
    bool inside = b.origin.x >= vacated.origin.x &&
                  b.origin.x < vacated.origin.x + vacated.size.w &&
                  b.origin.y >= vacated.origin.y && b.origin.y < vacated.origin.y + vacated.size.h;
    TEST_ASSERT_FALSE(inside);
  }
}

void test_update_health_info_should_land_each_metric_on_its_own_target(void) {
  // All four health-backed sources visible (boot slots hold SLEEP, STEPS,
  // ACTV; slot 0 takes HR). The mock's distinct per-metric defaults make
  // wrong-metric wiring land a tell-tale value, and the divisor in
  // update_health_info's table shows up as the seconds → minutes step.
  s_complication_slots[0].source = DATA_SOURCE_HEART_RATE;
  mock_heart_rate_history_bpm = 72;
  mock_heart_rate_history_at = time(NULL) - 60;
  update_health_info();
  TEST_ASSERT_EQUAL_INT((int)mock_health_sum_today_value[HealthMetricStepCount], s_step_count);
  TEST_ASSERT_EQUAL_INT((int)mock_health_sum_today_value[HealthMetricSleepSeconds],
                        s_sleep_seconds);
  TEST_ASSERT_EQUAL_INT((int)mock_health_sum_today_value[HealthMetricActiveSeconds] / 60,
                        s_active_minutes);
  TEST_ASSERT_EQUAL_INT(72, s_heart_rate);
}

// --- Clock digits (digits.c) -------------------------------------------------

void test_digits_should_space_like_the_mockups_clock(void) {
  // Widths the mockups' scaled LECO gives (devenv/state/nc_mockup/leco_app).
  TEST_ASSERT_EQUAL_INT(133, digits_width("14:20"));
  TEST_ASSERT_EQUAL_INT(137, digits_width("22:47"));
  // 6px at 60 after a 1 and before a 7, so both together close to 4.
  TEST_ASSERT_EQUAL_INT(22 + 4 + 26, digits_width("17"));
  TEST_ASSERT_EQUAL_INT(26 + 7 + 26, digits_width("00"));
  TEST_ASSERT_EQUAL_INT(0, digits_width(""));
  // Anything but digits and the colon takes no room.
  TEST_ASSERT_EQUAL_INT(digits_width("1:00"), digits_width(" 1:00 "));
}

void test_digit_glyphs_should_stay_in_their_cell_without_overlap(void) {
  for (unsigned g = 0; g < sizeof(s_glyphs) / sizeof(s_glyphs[0]); g++) {
    const DigitGlyph* glyph = &s_glyphs[g];
    for (int i = 0; i < glyph->count; i++) {
      const DigitRect* a = &glyph->rects[i];
      TEST_ASSERT_TRUE(a->w > 0 && a->h > 0);
      TEST_ASSERT_TRUE(a->x + a->w <= glyph->width);
      TEST_ASSERT_TRUE(a->y + a->h <= DIGITS_H);
      for (int j = i + 1; j < glyph->count; j++) {
        const DigitRect* b = &glyph->rects[j];
        bool overlap =
            a->x < b->x + b->w && b->x < a->x + a->w && a->y < b->y + b->h && b->y < a->y + a->h;
        TEST_ASSERT_FALSE(overlap);
      }
    }
  }
}

void test_digits_draw_should_fill_each_glyph_from_the_origin(void) {
  mock_fill_rect_reset();
  digits_draw(NULL, GPoint(10, 20), "1:7");
  // 1 (4 rects), the colon (2), then 7 (3) after 22 + 5 and 7 + 5.
  TEST_ASSERT_EQUAL_INT(9, mock_fill_rect_count);
  TEST_ASSERT_EQUAL_INT(10, mock_fill_rects[0].origin.x);
  TEST_ASSERT_EQUAL_INT(20, mock_fill_rects[0].origin.y);
  TEST_ASSERT_EQUAL_INT(10 + 22 + 5, mock_fill_rects[4].origin.x);
  TEST_ASSERT_EQUAL_INT(20 + 8, mock_fill_rects[4].origin.y);
  TEST_ASSERT_EQUAL_INT(10 + 22 + 5 + 7 + 5, mock_fill_rects[6].origin.x);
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

static int fills_of(GColor color) {
  int n = 0;
  for (int i = 0; i < mock_fill_rect_count; i++) {
    if (gcolor_equal(mock_fill_rect_colors[i], color)) n++;
  }
  return n;
}

// Sunrise at 06:00 and sunset at 18:00, today.
static void set_daylight_six_to_six(void) {
  s_sun_times = (SunTimes){.kind = SUN_RISES_AND_SETS,
                           .rise = time_start_of_today() + 6 * 3600,
                           .set = time_start_of_today() + 18 * 3600};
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

void test_a_ring_colour_change_should_pass_the_redraw_gate(void) {
  main_window_load(NULL);
  request_ui_redraw();
  int marks = mock_mark_dirty_count;
  int* colours[] = {&s_settings_ring_day,    &s_settings_ring_night, &s_settings_ring_sunrise,
                    &s_settings_ring_sunset, &s_settings_ring_sun,   &s_settings_ring_moon};
  for (unsigned i = 0; i < sizeof(colours) / sizeof(colours[0]); i++) {
    *colours[i] ^= 0x550000;
    request_ui_redraw();
    TEST_ASSERT_EQUAL_INT(marks + 1 + (int)i, mock_mark_dirty_count);
  }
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

void test_status_squares_should_fill_while_connected_or_quiet(void) {
  test_apply_theme();
  // Boot layout: BT top left, QT top right.
  GRect bt = s_complication_slots[SLOT_IDX_TOP_LEFT].box_rect;
  GRect qt = s_complication_slots[SLOT_IDX_TOP_RIGHT].box_rect;
  int bt_x = bt.origin.x + bt.size.w / 2, qt_x = qt.origin.x + qt.size.w / 2;
  int y = TOP_ROW_Y + STATUS_SQUARE_DY + STATUS_SQUARE / 2;

  s_connected = true;
  s_quiet_time_active = false;
  render_canvas();
  TEST_ASSERT_EQUAL_INT((int)s_active_theme->text_primary, fill_color_at(bt_x, y));
  TEST_ASSERT_EQUAL_INT((int)s_active_theme->center_bg, fill_color_at(qt_x, y));
  TEST_ASSERT_EQUAL_INT((int)s_active_theme->frame, fill_color_at(qt_x - STATUS_SQUARE / 2, y));

  s_connected = false;
  s_quiet_time_active = true;
  render_canvas();
  TEST_ASSERT_EQUAL_INT((int)s_active_theme->center_bg, fill_color_at(bt_x, y));
  TEST_ASSERT_EQUAL_INT((int)s_active_theme->mark, fill_color_at(qt_x, y));
}

void test_value_should_pick_out_its_unit_unless_it_wants_attention(void) {
  test_apply_theme();
  s_step_count = 8500;
  s_sleep_seconds = 7 * 3600 + 30 * 60;
  render_canvas();
  int number = text_run_index("7h 30");
  int unit = text_run_index("m");
  TEST_ASSERT_TRUE(number >= 0 && unit >= 0);
  TEST_ASSERT_TRUE(gcolor_equal(mock_text_run_colors[number], s_active_theme->text_primary));
  TEST_ASSERT_TRUE(gcolor_equal(mock_text_run_colors[unit], s_active_theme->mark));

  // A low battery is all in its warning colour.
  s_battery_level = 5;
  render_canvas();
  int run = text_run_index("5%");
  TEST_ASSERT_TRUE(run >= 0);
  TEST_ASSERT_TRUE(source_needs_attention(DATA_SOURCE_BATTERY));
  TEST_ASSERT_TRUE(gcolor_equal(mock_text_run_colors[run], get_source_color(DATA_SOURCE_BATTERY)));
}

void test_date_should_sit_under_the_clock_with_its_weekday_picked_out(void) {
  test_apply_theme();
  s_settings_dow_position = DOW_BEFORE;
  snprintf(s_date_display, sizeof(s_date_display), "THU 31 DEC");
  render_canvas();
  int dow = text_run_index("THU");
  int rest = text_run_index(" 31 DEC");
  TEST_ASSERT_TRUE(dow >= 0 && rest >= 0);
  TEST_ASSERT_EQUAL_INT(DATE_Y, mock_text_run_boxes[dow].origin.y);
  TEST_ASSERT_TRUE(gcolor_equal(mock_text_run_colors[dow], s_active_theme->mark));
  TEST_ASSERT_TRUE(gcolor_equal(mock_text_run_colors[rest], s_active_theme->text_primary));
  // Centred on the face.
  TEST_ASSERT_EQUAL_INT(FACE_CENTER_X - 10 * MOCK_TEXT_CHAR_W / 2,
                        mock_text_run_boxes[dow].origin.x);
}

void test_render_gate_should_hear_the_sun_and_the_squares(void) {
  main_window_load(NULL);
  request_ui_redraw();
  int marks = mock_mark_dirty_count;

  set_daylight_six_to_six();
  request_ui_redraw();
  TEST_ASSERT_EQUAL_INT(marks + 1, mock_mark_dirty_count);

  s_connected = false;
  request_ui_redraw();
  TEST_ASSERT_EQUAL_INT(marks + 2, mock_mark_dirty_count);

  s_quiet_time_active = true;
  request_ui_redraw();
  TEST_ASSERT_EQUAL_INT(marks + 3, mock_mark_dirty_count);
}

// --- Ring geometry (ring.c) ---------------------------------------------------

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

// -----------------------------------------------------------------------------
// Slots, health events, app message, wire widths, bluetooth
// -----------------------------------------------------------------------------

void test_inbox_should_empty_a_slot_assigned_a_source_without_a_spec(void) {
  mock_persist_reset();
  mock_dict_reset();
  mock_dict_add_int(MESSAGE_KEY_SLOT_1, 99);
  mock_dict_add_int(MESSAGE_KEY_SLOT_2, DATA_SOURCE_PLUGIN_5 + 1);
  mock_dict_add_int(MESSAGE_KEY_SLOT_3, -4);
  mock_dict_add_int(MESSAGE_KEY_SLOT_4, DATA_SOURCE_BATTERY);
  inbox_received_callback(NULL, NULL);
  TEST_ASSERT_EQUAL_INT(DATA_SOURCE_EMPTY, s_complication_slots[0].source);
  TEST_ASSERT_EQUAL_INT(DATA_SOURCE_EMPTY, s_complication_slots[1].source);
  TEST_ASSERT_EQUAL_INT(DATA_SOURCE_EMPTY, s_complication_slots[2].source);
  TEST_ASSERT_EQUAL_INT(DATA_SOURCE_BATTERY, s_complication_slots[3].source);
  TEST_ASSERT_EQUAL_INT(DATA_SOURCE_EMPTY, persist_read_int(PERSIST_KEY_SLOT_1));
  TEST_ASSERT_EQUAL_INT(DATA_SOURCE_EMPTY, persist_read_int(PERSIST_KEY_SLOT_2));
}

void test_load_settings_should_empty_a_persisted_source_without_a_spec(void) {
  mock_persist_reset();
  persist_write_int(PERSIST_KEY_SLOT_1, 77);
  persist_write_int(PERSIST_KEY_SLOT_2, DATA_SOURCE_STEPS);
  load_settings();
  TEST_ASSERT_EQUAL_INT(DATA_SOURCE_EMPTY, s_complication_slots[0].source);
  TEST_ASSERT_EQUAL_INT(DATA_SOURCE_STEPS, s_complication_slots[1].source);
}

void test_health_handler_should_do_nothing_when_no_visible_slot_shows_health(void) {
  main_window_load(NULL);
  set_slots(kSlotsNoHealth);
  request_ui_redraw();
  int marks = mock_mark_dirty_count;

  health_handler(HealthEventSignificantUpdate, NULL);
  health_handler(HealthEventHeartRateUpdate, NULL);
  health_handler(HealthEventMovementUpdate, NULL);
  health_handler(HealthEventSleepUpdate, NULL);

  TEST_ASSERT_EQUAL_INT(0, mock_health_accessible_count);
  TEST_ASSERT_EQUAL_INT(0, mock_health_sum_today_count);
  TEST_ASSERT_EQUAL_INT(marks, mock_mark_dirty_count);
}

void test_health_handler_should_still_work_when_a_health_slot_is_visible(void) {
  set_slots(kSlotsOnlySteps);
  health_handler(HealthEventSignificantUpdate, NULL);
  TEST_ASSERT_TRUE(mock_health_accessible_count > 0);
}

void test_the_settings_dict_should_fit_the_inbox(void) {
  // Dictionary header 1 byte; every tuple a 7-byte header plus its value.
  // Clay's settings and slots arrive as short strings, bounded by 4 bytes.
  size_t tuple = 7 + 4;
  size_t settings = 1 + (sizeof(s_settings_fields) / sizeof(s_settings_fields[0]) +
                         sizeof(s_slot_keys) / sizeof(s_slot_keys[0]) + 1) *
                            tuple;
  TEST_ASSERT_TRUE(settings <= APP_MESSAGE_INBOX_SIZE);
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

void test_tuple_get_int_should_read_a_four_byte_unsigned(void) {
  mock_dict_reset();
  mock_dict_add_uint_width(MESSAGE_KEY_SLOT_1, 70000, 4);
  TEST_ASSERT_EQUAL_INT(70000, tuple_get_int(dict_find(NULL, MESSAGE_KEY_SLOT_1)));
  mock_dict_reset();
  mock_dict_add_int_width(MESSAGE_KEY_SLOT_1, -70000, 4);
  TEST_ASSERT_EQUAL_INT(-70000, tuple_get_int(dict_find(NULL, MESSAGE_KEY_SLOT_1)));
}

void test_handle_bluetooth_should_record_the_link_and_redraw(void) {
  main_window_load(NULL);
  request_ui_redraw();
  int marks = mock_mark_dirty_count;

  handle_bluetooth(false);
  TEST_ASSERT_FALSE(s_connected);
  TEST_ASSERT_TRUE(mock_mark_dirty_count > marks);

  marks = mock_mark_dirty_count;
  handle_bluetooth(true);
  TEST_ASSERT_TRUE(s_connected);
  TEST_ASSERT_TRUE(mock_mark_dirty_count > marks);
}

// -----------------------------------------------------------------------------
// Lifecycle
// -----------------------------------------------------------------------------

void test_refresh_state_should_format_the_clock_after_window_unload(void) {
  main_window_load(NULL);
  main_window_unload(NULL);
  s_time_text[0] = '\0';
  refresh_state();
  TEST_ASSERT_TRUE(strlen(s_time_text) >= 4);
  TEST_ASSERT_EQUAL_INT(':', s_time_text[strlen(s_time_text) - 3]);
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
  s_complication_slots[1].source = DATA_SOURCE_BATTERY;
  init();
  TEST_ASSERT_EQUAL_INT(1, mock_battery_subscribe_count);
  deinit();
  TEST_ASSERT_EQUAL_INT(mock_tick_subscribe_count, mock_tick_unsubscribe_count);
  TEST_ASSERT_EQUAL_INT(mock_battery_subscribe_count, mock_battery_unsubscribe_count);
  TEST_ASSERT_EQUAL_INT(mock_connection_subscribe_count, mock_connection_unsubscribe_count);
  TEST_ASSERT_EQUAL_INT(mock_health_subscribe_count, mock_health_unsubscribe_count);
}

void test_steps_should_switch_to_the_k_form_at_ten_thousand(void) {
  char buf[16];
  s_step_count = 9999;
  get_source_data(DATA_SOURCE_STEPS, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("9999", buf);
  s_step_count = 10000;
  get_source_data(DATA_SOURCE_STEPS, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("10.0k", buf);
}

void test_health_handler_should_drop_events_until_the_window_is_fully_spent(void) {
  set_slots(kSlotsOnlySteps);

  health_handler(HealthEventMovementUpdate, NULL);
  TEST_ASSERT_EQUAL_INT(1, mock_health_accessible_count);

  mock_time_offset += HEALTH_EVENT_THROTTLE_S - 1;
  health_handler(HealthEventMovementUpdate, NULL);
  TEST_ASSERT_EQUAL_INT(1, mock_health_accessible_count);

  mock_time_offset += 1;
  health_handler(HealthEventMovementUpdate, NULL);
  TEST_ASSERT_EQUAL_INT(2, mock_health_accessible_count);
}

void test_health_handler_should_not_stay_throttled_after_the_clock_moves_back(void) {
  set_slots(kSlotsOnlySteps);

  health_handler(HealthEventMovementUpdate, NULL);
  TEST_ASSERT_EQUAL_INT(1, mock_health_accessible_count);

  mock_time_offset -= 3600;
  health_handler(HealthEventMovementUpdate, NULL);
  TEST_ASSERT_EQUAL_INT(2, mock_health_accessible_count);
}

void test_refresh_state_should_reformat_the_date_when_only_the_day_of_year_changes(void) {
  mock_clock_to(local_time_at(1, 15, 12, 0));
  refresh_state();
  char before[64];
  strcpy(before, s_date_display);

  mock_clock_to(local_time_at(1, 16, 12, 0));
  refresh_state();
  TEST_ASSERT_TRUE(strcmp(before, s_date_display) != 0);
}

static void seed_every_reading(bool alarming) {
  s_battery_level = alarming ? 9 : 80;
  s_battery_charging = true;
  s_connected = !alarming;
  s_quiet_time_active = alarming;
  s_step_count = alarming ? 12500 : 8500;
  s_sleep_seconds = 7 * 3600;
  s_heart_rate = alarming ? 148 : 72;
  s_active_minutes = 25;
  s_longitude = 2494;
  s_latitude = 6017;
}

void test_every_drawer_should_render_in_every_slot_within_the_recorders(void) {
  const int slots[] = {SLOT_IDX_TOP_LEFT, SLOT_IDX_BOTTOM_LEFT, SLOT_IDX_TOP_MIDDLE};
  const unsigned specs = sizeof(s_complication_specs) / sizeof(s_complication_specs[0]);
  main_window_load(NULL);
  test_apply_theme();
  for (int alarming = 0; alarming < 2; alarming++) {
    for (unsigned i = 0; i < specs; i++) {
      ComplicationDataSource source = s_complication_specs[i].source;
      if (source == DATA_SOURCE_EMPTY) continue;
      for (unsigned p = 0; p < sizeof(slots) / sizeof(slots[0]); p++) {
        for (int k = 0; k < NUM_SLOTS; k++) s_complication_slots[k].source = DATA_SOURCE_EMPTY;
        s_complication_slots[slots[p]].source = source;
        seed_every_reading(alarming);
        refresh_state();
        render_canvas();
        TEST_ASSERT_TRUE_MESSAGE(mock_fill_rect_count < MOCK_MAX_FILL_RECTS, "fill recorder full");
        TEST_ASSERT_TRUE_MESSAGE(mock_text_run_count < MOCK_MAX_TEXT_RUNS, "text recorder full");
        TEST_ASSERT_TRUE(mock_text_run_count > 0);
      }
    }
  }
}

// --- Pebble complications ---

// A reading as the watch holds it, for the drawing and formatting tests.
static PluginReading plugin_reading(const char* text) {
  PluginReading reading = {.state = PLUGIN_STATE_NONE, .stamp = 1};
  snprintf(reading.text, sizeof(reading.text), "%s", text);
  return reading;
}

static const char* plugin_shown(void) {
  static char buf[PLUGIN_TEXT_LEN];
  get_source_data(DATA_SOURCE_PLUGIN_1, buf, sizeof(buf));
  return buf;
}

void test_inbox_should_take_and_persist_a_plugin_entry(void) {
  mock_persist_reset();
  mock_dict_reset();
  mock_dict_add_int(MESSAGE_KEY_PLUGIN_INDEX, 1);
  mock_dict_add_cstring(MESSAGE_KEY_PLUGIN_PROPERTY, "battery_level");
  mock_dict_add_cstring(MESSAGE_KEY_PLUGIN_TEXT, "87%");
  mock_dict_add_int(MESSAGE_KEY_PLUGIN_VALUE, 8700);
  mock_dict_add_cstring(MESSAGE_KEY_PLUGIN_UNIT, "%");
  inbox_received_callback(NULL, NULL);
  TEST_ASSERT_EQUAL_STRING("87%", s_plugin[1].text);
  TEST_ASSERT_EQUAL_STRING("%", s_plugin[1].unit);
  TEST_ASSERT_EQUAL_STRING("BATT", s_plugin[1].label);
  TEST_ASSERT_TRUE(s_plugin[1].has_value);
  TEST_ASSERT_EQUAL_INT(8700, s_plugin[1].value);
  TEST_ASSERT_EQUAL_INT(PLUGIN_STATE_NONE, s_plugin[1].state);
  TEST_ASSERT_EQUAL_STRING("", s_plugin[0].label);

  // An index outside the list is dropped.
  mock_dict_reset();
  mock_dict_add_int(MESSAGE_KEY_PLUGIN_INDEX, PLUGIN_COUNT);
  mock_dict_add_cstring(MESSAGE_KEY_PLUGIN_TEXT, "nope");
  inbox_received_callback(NULL, NULL);
  for (int n = 0; n < PLUGIN_COUNT; n++) TEST_ASSERT_NOT_EQUAL(0, strcmp("nope", s_plugin[n].text));

  // A restart brings the last reading back.
  memset(s_plugin, 0, sizeof(s_plugin));
  load_settings();
  TEST_ASSERT_EQUAL_STRING("87%", s_plugin[1].text);
  TEST_ASSERT_EQUAL_STRING("BATT", s_plugin[1].label);
  TEST_ASSERT_EQUAL_INT(8700, s_plugin[1].value);

  // A record of another size is from another layout.
  persist_write_data(PERSIST_KEY_PLUGIN_1, "87%", 4);
  s_plugin[0] = plugin_reading("");
  load_settings();
  TEST_ASSERT_EQUAL_STRING("", s_plugin[0].text);
}

void test_inbox_plugin_entry_should_replace_the_whole_reading(void) {
  mock_dict_reset();
  mock_dict_add_int(MESSAGE_KEY_PLUGIN_INDEX, 0);
  mock_dict_add_cstring(MESSAGE_KEY_PLUGIN_TEXT, "Wi-Fi");
  mock_dict_add_int(MESSAGE_KEY_PLUGIN_STATE, 1);
  inbox_received_callback(NULL, NULL);
  TEST_ASSERT_EQUAL_INT(1, s_plugin[0].state);

  // A shape left out is one the plugin no longer has.
  mock_dict_reset();
  mock_dict_add_int(MESSAGE_KEY_PLUGIN_INDEX, 0);
  mock_dict_add_int(MESSAGE_KEY_PLUGIN_VALUE, 500);
  inbox_received_callback(NULL, NULL);
  TEST_ASSERT_EQUAL_INT(PLUGIN_STATE_NONE, s_plugin[0].state);
  TEST_ASSERT_EQUAL_STRING("", s_plugin[0].text);
  TEST_ASSERT_TRUE(s_plugin[0].has_value);
}

void test_plugin_label_should_be_the_property_s_first_word_in_four_capitals(void) {
  char label[PLUGIN_LABEL_LEN];
  plugin_label_from("temperature", label, sizeof(label));
  TEST_ASSERT_EQUAL_STRING("TEMP", label);
  plugin_label_from("battery_level", label, sizeof(label));
  TEST_ASSERT_EQUAL_STRING("BATT", label);
  plugin_label_from("uv_index", label, sizeof(label));
  TEST_ASSERT_EQUAL_STRING("UV", label);
  plugin_label_from("starts_at", label, sizeof(label));
  TEST_ASSERT_EQUAL_STRING("STAR", label);
  plugin_label_from("", label, sizeof(label));
  TEST_ASSERT_EQUAL_STRING("", label);
}

void test_plugin_reading_should_show_a_checkbox_then_text_number_and_time(void) {
  s_plugin[0] = plugin_reading("Wi-Fi");
  s_plugin[0].state = 1;
  TEST_ASSERT_EQUAL_STRING("[x]", plugin_shown());
  s_plugin[0].state = 0;
  TEST_ASSERT_EQUAL_STRING("[ ]", plugin_shown());

  // The plugin's own text beats the number it rides with.
  s_plugin[0] = plugin_reading("18°C");
  s_plugin[0].has_value = true;
  s_plugin[0].value = 1800;
  TEST_ASSERT_EQUAL_STRING("18°C", plugin_shown());

  s_plugin[0] = plugin_reading("");
  s_plugin[0].has_value = true;
  s_plugin[0].value = 6460;
  strcpy(s_plugin[0].unit, "%");
  TEST_ASSERT_EQUAL_STRING("65%", plugin_shown());
  s_plugin[0].value = -250;
  s_plugin[0].unit[0] = '\0';
  TEST_ASSERT_EQUAL_STRING("-3", plugin_shown());

  // A time follows the watch's clock style.
  struct tm at = {
      .tm_year = 126, .tm_mon = 11, .tm_mday = 4, .tm_hour = 9, .tm_min = 5, .tm_isdst = -1};
  s_plugin[0] = plugin_reading("");
  s_plugin[0].time = (int32_t)mktime(&at);
  mock_clock_24h = true;
  TEST_ASSERT_EQUAL_STRING("09:05", plugin_shown());
  mock_clock_24h = false;
  TEST_ASSERT_EQUAL_STRING("9:05", plugin_shown());

  s_plugin[0] = plugin_reading("");
  TEST_ASSERT_EQUAL_STRING("--", plugin_shown());
}

void test_plugin_reading_should_go_blank_two_hours_after_the_phone_last_sent_it(void) {
  mock_persist_reset();
  mock_dict_reset();
  mock_dict_add_int(MESSAGE_KEY_PLUGIN_INDEX, 0);
  mock_dict_add_cstring(MESSAGE_KEY_PLUGIN_PROPERTY, "temperature");
  mock_dict_add_cstring(MESSAGE_KEY_PLUGIN_TEXT, "18°C");
  inbox_received_callback(NULL, NULL);
  time_t heard = s_plugin[0].stamp;
  TEST_ASSERT_TRUE(heard > 0);

  plugin_expire(heard + PLUGIN_STALE_AGE_S);
  TEST_ASSERT_EQUAL_STRING("18°C", s_plugin[0].text);
  plugin_expire(heard + PLUGIN_STALE_AGE_S + 1);
  TEST_ASSERT_EQUAL_STRING("", s_plugin[0].text);
  TEST_ASSERT_EQUAL_STRING("TEMP", s_plugin[0].label);  // still names what it waits for

  // The same reading again is news that it still holds.
  inbox_received_callback(NULL, NULL);
  TEST_ASSERT_EQUAL_STRING("18°C", s_plugin[0].text);

  // A restart keeps a fresh reading but not a stale one.
  memset(s_plugin, 0, sizeof(s_plugin));
  load_settings();
  TEST_ASSERT_EQUAL_STRING("18°C", s_plugin[0].text);
  s_plugin[0].stamp = (int32_t)(time(NULL) - PLUGIN_STALE_AGE_S - 60);
  persist_write_data(PERSIST_KEY_PLUGIN_1, &s_plugin[0], sizeof(s_plugin[0]));
  load_settings();
  TEST_ASSERT_EQUAL_STRING("", s_plugin[0].text);
}

void test_inbox_should_take_and_persist_window_titles(void) {
  mock_persist_reset();
  mock_dict_reset();
  mock_dict_add_cstring(MESSAGE_KEY_SLOT_4_LABEL, "OUT");
  mock_dict_add_cstring(MESSAGE_KEY_SLOT_2_LABEL, "PHONE BATTERY LEVEL");
  inbox_received_callback(NULL, NULL);
  TEST_ASSERT_EQUAL_STRING("OUT", s_slot_label[SLOT_IDX_BOTTOM_LEFT]);
  TEST_ASSERT_EQUAL_STRING("PHONE BATTERY LEVEL", s_slot_label[SLOT_IDX_TOP_MIDDLE]);
  memset(s_slot_label, 0, sizeof(s_slot_label));
  load_settings();
  TEST_ASSERT_EQUAL_STRING("OUT", s_slot_label[SLOT_IDX_BOTTOM_LEFT]);
  TEST_ASSERT_EQUAL_STRING("PHONE BATTERY LEVEL", s_slot_label[SLOT_IDX_TOP_MIDDLE]);
}

void test_plugin_refresh_should_be_due_from_its_age_until_the_reading_goes_blank(void) {
  time_t now = 1000000;
  TEST_ASSERT_FALSE(plugin_refresh_due(now - PLUGIN_REFRESH_AGE_S + 1, now, 0));
  TEST_ASSERT_TRUE(plugin_refresh_due(now - PLUGIN_REFRESH_AGE_S, now, 0));
  TEST_ASSERT_TRUE(plugin_refresh_due(now - PLUGIN_STALE_AGE_S, now, 0));
  TEST_ASSERT_FALSE(plugin_refresh_due(now - PLUGIN_STALE_AGE_S - 1, now, 0));
  TEST_ASSERT_FALSE(plugin_refresh_due(0, now, 0));  // nothing heard to refresh
  TEST_ASSERT_FALSE(plugin_refresh_due(now + 60, now, 0));
  // Asked again only after the gap.
  time_t old = now - PLUGIN_REFRESH_AGE_S;
  TEST_ASSERT_FALSE(plugin_refresh_due(old, now, now - PLUGIN_REFRESH_GAP_S + 1));
  TEST_ASSERT_TRUE(plugin_refresh_due(old, now, now - PLUGIN_REFRESH_GAP_S));
}

static void tick_at_minute(int minute) {
  struct tm t = {0};
  t.tm_min = minute;
  tick_handler(&t, MINUTE_UNIT);
}

void test_a_shown_reading_near_its_end_should_ask_the_phone_twice_then_go_blank(void) {
  s_complication_slots[0].source = DATA_SOURCE_PLUGIN_2;
  snprintf(s_plugin[1].text, PLUGIN_TEXT_LEN, "%s", "18°C");
  s_plugin[1].stamp = (int32_t)time(NULL);

  mock_time_offset += PLUGIN_REFRESH_AGE_S - 60;
  tick_at_minute(1);
  TEST_ASSERT_EQUAL_INT(0, mock_outbox_sends);

  mock_time_offset += 60;
  tick_at_minute(2);
  TEST_ASSERT_EQUAL_INT(1, mock_outbox_sends);
  TEST_ASSERT_TRUE(mock_outbox_has(MESSAGE_KEY_PLUGIN_REQUEST, 1));
  TEST_ASSERT_EQUAL_STRING("18°C", s_plugin[1].text);

  mock_time_offset += PLUGIN_REFRESH_GAP_S - 60;
  tick_at_minute(11);
  TEST_ASSERT_EQUAL_INT(1, mock_outbox_sends);
  mock_time_offset += 60;
  tick_at_minute(12);
  TEST_ASSERT_EQUAL_INT(2, mock_outbox_sends);

  mock_time_offset += PLUGIN_STALE_AGE_S - PLUGIN_REFRESH_AGE_S - PLUGIN_REFRESH_GAP_S + 1;
  tick_at_minute(17);
  TEST_ASSERT_EQUAL_STRING("", s_plugin[1].text);
  TEST_ASSERT_EQUAL_INT(2, mock_outbox_sends);
}

void test_a_reply_should_stop_the_refresh_requests(void) {
  s_complication_slots[0].source = DATA_SOURCE_PLUGIN_1;
  s_plugin[0].stamp = (int32_t)time(NULL);
  mock_time_offset += PLUGIN_REFRESH_AGE_S;
  tick_at_minute(1);
  TEST_ASSERT_EQUAL_INT(1, mock_outbox_sends);

  mock_dict_reset();
  mock_dict_add_int(MESSAGE_KEY_PLUGIN_INDEX, 0);
  mock_dict_add_cstring(MESSAGE_KEY_PLUGIN_TEXT, "18°C");
  inbox_received_callback(NULL, NULL);
  mock_time_offset += PLUGIN_REFRESH_GAP_S;
  tick_at_minute(11);
  TEST_ASSERT_EQUAL_INT(1, mock_outbox_sends);
}

void test_refresh_requests_should_skip_unshown_entries_and_a_missing_phone(void) {
  s_plugin[0].stamp = (int32_t)time(NULL);
  mock_time_offset += PLUGIN_REFRESH_AGE_S;
  tick_at_minute(1);  // no window shows entry 1
  TEST_ASSERT_EQUAL_INT(0, mock_outbox_sends);

  s_complication_slots[0].source = DATA_SOURCE_PLUGIN_1;
  s_connected = false;
  tick_at_minute(2);
  TEST_ASSERT_EQUAL_INT(0, mock_outbox_sends);
}

void test_window_should_take_its_title_from_the_slot_then_the_reading(void) {
  s_complication_slots[SLOT_IDX_BOTTOM_LEFT].source = DATA_SOURCE_PLUGIN_1;
  strcpy(s_plugin[0].label, "TEMP");
  TEST_ASSERT_EQUAL_STRING("TEMP", get_slot_label(SLOT_IDX_BOTTOM_LEFT));
  strcpy(s_slot_label[SLOT_IDX_BOTTOM_LEFT], "OUT");
  TEST_ASSERT_EQUAL_STRING("OUT", get_slot_label(SLOT_IDX_BOTTOM_LEFT));
  // Built-in readings take the window's title too, and their own without one.
  s_complication_slots[SLOT_IDX_BOTTOM_LEFT].source = DATA_SOURCE_STEPS;
  TEST_ASSERT_EQUAL_STRING("OUT", get_slot_label(SLOT_IDX_BOTTOM_LEFT));
  s_slot_label[SLOT_IDX_BOTTOM_LEFT][0] = '\0';
  TEST_ASSERT_EQUAL_STRING("STEP", get_slot_label(SLOT_IDX_BOTTOM_LEFT));
}

void test_window_title_should_be_drawn_whole_for_the_system_to_cut_short(void) {
  test_apply_theme();
  s_complication_slots[SLOT_IDX_BOTTOM_LEFT].source = DATA_SOURCE_PLUGIN_1;
  s_complication_slots[SLOT_IDX_TOP_LEFT].source = DATA_SOURCE_PLUGIN_1;
  s_complication_slots[SLOT_IDX_TOP_MIDDLE].source = DATA_SOURCE_PLUGIN_1;
  strcpy(s_slot_label[SLOT_IDX_BOTTOM_LEFT], "PHONE BATTERY LEVEL");
  strcpy(s_slot_label[SLOT_IDX_TOP_LEFT], "PHONE BATTERY LEVEL");
  strcpy(s_slot_label[SLOT_IDX_TOP_MIDDLE], "PHONE BATTERY LEVEL");
  render_canvas();
  int runs = 0;
  for (int i = 0; i < mock_text_run_count; i++) {
    if (strcmp(mock_text_runs[i], "PHONE BATTERY LEVEL") != 0) continue;
    runs++;
    TEST_ASSERT_EQUAL_INT(WINDOW_W, mock_text_run_boxes[i].size.w);
  }
  TEST_ASSERT_EQUAL_INT(3, runs);
}

void test_plugin_window_should_draw_its_reading_or_no_data(void) {
  test_apply_theme();
  s_complication_slots[SLOT_IDX_BOTTOM_LEFT].source = DATA_SOURCE_PLUGIN_1;
  s_complication_slots[SLOT_IDX_TOP_LEFT].source = DATA_SOURCE_PLUGIN_1;
  s_plugin[0] = plugin_reading("Partly cloudy");
  strcpy(s_plugin[0].label, "COND");
  render_canvas();
  TEST_ASSERT_TRUE(has_text_run("Partly cloudy"));
  TEST_ASSERT_TRUE(has_text_run("COND"));

  s_plugin[0].text[0] = '\0';
  render_canvas();
  TEST_ASSERT_TRUE(has_text_run("--"));
}

void test_plugin_window_should_accent_its_unit_like_the_built_in_windows(void) {
  test_apply_theme();
  s_complication_slots[SLOT_IDX_TOP_LEFT].source = DATA_SOURCE_PLUGIN_1;
  s_plugin[0] = plugin_reading("");
  s_plugin[0].has_value = true;
  s_plugin[0].value = 1800;
  strcpy(s_plugin[0].unit, "days");
  render_canvas();
  int number = text_run_index("18");
  int unit = text_run_index("days");
  TEST_ASSERT_TRUE(number >= 0 && unit >= 0);
  TEST_ASSERT_TRUE(
      gcolor_equal(mock_text_run_colors[number], get_source_color(DATA_SOURCE_PLUGIN_1)));
  TEST_ASSERT_TRUE(gcolor_equal(mock_text_run_colors[unit], s_active_theme->mark));

  // The whole unit, symbols included, right after the number.
  s_plugin[0] = plugin_reading("5°C");
  strcpy(s_plugin[0].unit, "°C");
  render_canvas();
  number = text_run_index("5");
  unit = text_run_index("°C");
  TEST_ASSERT_TRUE(number >= 0 && unit >= 0);
  TEST_ASSERT_EQUAL_INT(mock_text_run_boxes[number].origin.x + MOCK_TEXT_CHAR_W,
                        mock_text_run_boxes[unit].origin.x);
  TEST_ASSERT_TRUE(gcolor_equal(mock_text_run_colors[unit], s_active_theme->mark));
  s_plugin[0] = plugin_reading("12km/h");
  strcpy(s_plugin[0].unit, "km/h");
  render_canvas();
  unit = text_run_index("km/h");
  TEST_ASSERT_TRUE(unit >= 0);
  TEST_ASSERT_TRUE(gcolor_equal(mock_text_run_colors[unit], s_active_theme->mark));

  // A symbol unit, and text that doesn't end with the unit, stay plain; text
  // too wide for the window is drawn whole, for the system to cut short.
  s_plugin[0] = plugin_reading("");
  s_plugin[0].has_value = true;
  s_plugin[0].value = 8700;
  strcpy(s_plugin[0].unit, "%");
  render_canvas();
  TEST_ASSERT_TRUE(has_text_run("87%"));
  s_plugin[0] = plugin_reading("Partly cloudy");
  strcpy(s_plugin[0].unit, "C");
  render_canvas();
  TEST_ASSERT_TRUE(has_text_run("Partly cloudy"));
}

void test_plugin_entry_change_should_pass_the_redraw_gate(void) {
  main_window_load(NULL);
  s_complication_slots[SLOT_IDX_BOTTOM_LEFT].source = DATA_SOURCE_PLUGIN_1;
  request_ui_redraw();
  int marks = mock_mark_dirty_count;
  strcpy(s_plugin[0].label, "TEMP");
  request_ui_redraw();
  TEST_ASSERT_EQUAL_INT(marks + 1, mock_mark_dirty_count);
  strcpy(s_plugin[0].text, "18°C");
  request_ui_redraw();
  TEST_ASSERT_EQUAL_INT(marks + 2, mock_mark_dirty_count);
  s_plugin[0].text[0] = '\0';
  s_plugin[0].has_value = true;
  s_plugin[0].value = 5000;
  request_ui_redraw();
  TEST_ASSERT_EQUAL_INT(marks + 3, mock_mark_dirty_count);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_render_gate_should_go_silent_when_nothing_changes);
  RUN_TEST(test_render_gate_should_ignore_changes_nobody_displays);
  RUN_TEST(test_render_gate_should_pass_displayed_changes_through);
  RUN_TEST(test_render_gate_should_redraw_on_theme_change);
  RUN_TEST(test_quick_view_did_change_should_gate_and_restore);
  RUN_TEST(test_canvas_should_skip_the_bottom_row_while_quick_view_is_up);
  RUN_TEST(test_canvas_procs_should_never_word_wrap);
  RUN_TEST(test_battery_complications_should_wear_green_while_charging);
  RUN_TEST(test_battery_callback_should_coalesce_unchanged_levels);
  RUN_TEST(test_to_upper_str_should_convert_lowercase_to_uppercase);
  RUN_TEST(test_tuple_get_int_should_parse_strings_and_ints);
  RUN_TEST(test_get_source_label_should_return_correct_labels);
  RUN_TEST(test_registry_rows_should_be_unique_and_resolve);
  RUN_TEST(test_registry_health_metrics_match_the_reads_table);
  RUN_TEST(test_get_source_data_should_format_battery);
  RUN_TEST(test_get_source_data_should_format_steps);

  RUN_TEST(test_get_source_data_should_format_sleep);
  RUN_TEST(test_get_source_data_should_format_heart_rate);
  RUN_TEST(test_battery_band_and_color_should_agree_at_every_level);
  RUN_TEST(test_top_middle_slot_should_be_the_second_and_default_to_the_battery);
  RUN_TEST(test_bluetooth_and_quiet_time_should_draw_no_text);
  RUN_TEST(test_quiet_time_should_draw_in_the_primary_color);
  RUN_TEST(test_get_source_data_should_format_active_minutes);
  RUN_TEST(test_compute_beats_should_map_the_bmt_day_to_0_999);
  RUN_TEST(test_iso_week_number_should_be_exact_iso_8601);
  RUN_TEST(test_get_source_data_should_format_the_iso_week);
  RUN_TEST(test_get_source_data_should_format_beats);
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
  RUN_TEST(test_get_source_color_should_return_appropriate_colors);
  RUN_TEST(test_determine_theme_should_handle_all_configurations);
  RUN_TEST(test_pick_theme_setting_should_go_night_only_below_the_horizon);
  RUN_TEST(test_pick_theme_setting_should_stay_day_without_a_location_or_a_night_theme);
  RUN_TEST(test_apply_theme_should_follow_the_elevation_and_the_known_location);
  RUN_TEST(test_refresh_state_should_pick_the_theme_from_the_elevation_it_just_computed);
  RUN_TEST(test_refresh_state_should_not_compute_the_elevation_without_a_location);
  RUN_TEST(test_themes_should_keep_text_readable_on_their_ground);
  RUN_TEST(test_window_titles_should_read_clearly_on_every_theme);
  RUN_TEST(test_themes_should_keep_a_contrast_floor);
  RUN_TEST(test_every_theme_should_only_use_dos_palette_colors);
  RUN_TEST(test_format_date_string_should_render_every_body);
  RUN_TEST(test_every_date_combination_should_stay_short);
  RUN_TEST(test_date_strip_dow_should_drop_the_weekday_and_its_space);
  RUN_TEST(test_short_date_should_drop_the_weekday_only_in_a_narrow_slot);
  RUN_TEST(test_weekday_position_should_be_independent_of_the_body);
  RUN_TEST(test_short_date_should_stay_short_whatever_the_date_format);
  RUN_TEST(test_settings_should_round_trip_through_persistence);
  RUN_TEST(test_every_settings_and_slot_row_should_round_trip_through_persistence);
  RUN_TEST(test_persist_keys_should_be_unique);
  RUN_TEST(test_night_theme_should_round_trip_through_persistence_and_default_off);
  RUN_TEST(test_settings_persistence_is_decoupled_from_message_key_ids);
  RUN_TEST(test_health_read_table_should_pin_each_summed_metric);
  RUN_TEST(test_update_health_info_should_read_heart_rate_from_the_minute_history);
  RUN_TEST(test_update_health_info_should_show_no_heart_rate_without_a_recent_reading);
  RUN_TEST(test_heart_rate_event_reading_should_last_two_hours);
  RUN_TEST(test_heart_rate_event_without_a_value_should_keep_the_last_reading);
  RUN_TEST(test_heart_rate_history_should_be_read_when_a_window_takes_heart_rate);
  RUN_TEST(test_update_health_info_should_do_nothing_with_no_health_slots);
  RUN_TEST(test_update_health_info_should_read_only_displayed_metrics);
  RUN_TEST(test_update_health_info_should_land_each_metric_on_its_own_target);
  RUN_TEST(test_health_handler_should_throttle_movement_updates);
  RUN_TEST(test_health_handler_should_throttle_each_event_type_separately);
  RUN_TEST(test_health_handler_should_refresh_again_after_the_throttle_window);
  RUN_TEST(test_health_handler_should_not_throttle_heart_rate_updates);
  RUN_TEST(test_health_handler_should_not_throttle_significant_updates);
  RUN_TEST(test_health_events_should_read_only_their_own_metrics);
  RUN_TEST(test_health_events_the_face_does_not_use_should_read_nothing);
  RUN_TEST(test_minute_tick_should_read_every_health_metric);
  RUN_TEST(test_undisplayed_health_metrics_should_read_as_no_data);
  RUN_TEST(test_inbox_should_parse_slot_assignments);
  RUN_TEST(test_inbox_should_parse_the_newer_settings_and_the_sixth_window);
  RUN_TEST(test_refresh_state_should_reformat_the_date_when_settings_change);
  RUN_TEST(test_refresh_state_should_keep_date_output_when_nothing_changes);
  RUN_TEST(test_tick_handler_should_refresh_quiet_time_state);
  RUN_TEST(test_settings_message_should_not_rewrite_unchanged_keys);
  RUN_TEST(test_init_should_send_nothing_to_the_phone);
  RUN_TEST(test_init_should_subscribe_only_what_the_default_layout_uses);
  RUN_TEST(test_init_should_subscribe_the_battery_when_a_slot_shows_it);
  RUN_TEST(test_removing_every_health_slot_should_unsubscribe_health);
  RUN_TEST(test_adding_a_battery_slot_should_subscribe_and_show_the_current_level);
  RUN_TEST(test_wanted_subscriptions_should_follow_the_slots);
  RUN_TEST(test_init_should_register_appmessage_handlers);
  RUN_TEST(test_window_load_should_subscribe_unobstructed_area);
  RUN_TEST(test_tuple_get_int_should_parse_every_wire_width);
  RUN_TEST(test_update_health_info_should_fall_back_to_sentinels_without_permission);
  RUN_TEST(test_clock_should_follow_the_12h_24h_settings);
  RUN_TEST(test_empty_and_unknown_sources_should_draw_nothing);
  RUN_TEST(test_inbox_should_take_and_persist_a_plugin_entry);
  RUN_TEST(test_inbox_plugin_entry_should_replace_the_whole_reading);
  RUN_TEST(test_plugin_label_should_be_the_property_s_first_word_in_four_capitals);
  RUN_TEST(test_plugin_reading_should_show_a_checkbox_then_text_number_and_time);
  RUN_TEST(test_plugin_reading_should_go_blank_two_hours_after_the_phone_last_sent_it);
  RUN_TEST(test_inbox_should_take_and_persist_window_titles);
  RUN_TEST(test_plugin_refresh_should_be_due_from_its_age_until_the_reading_goes_blank);
  RUN_TEST(test_a_shown_reading_near_its_end_should_ask_the_phone_twice_then_go_blank);
  RUN_TEST(test_a_reply_should_stop_the_refresh_requests);
  RUN_TEST(test_refresh_requests_should_skip_unshown_entries_and_a_missing_phone);
  RUN_TEST(test_window_should_take_its_title_from_the_slot_then_the_reading);
  RUN_TEST(test_window_title_should_be_drawn_whole_for_the_system_to_cut_short);
  RUN_TEST(test_plugin_window_should_draw_its_reading_or_no_data);
  RUN_TEST(test_plugin_window_should_accent_its_unit_like_the_built_in_windows);
  RUN_TEST(test_plugin_entry_change_should_pass_the_redraw_gate);
  RUN_TEST(test_inbox_should_empty_a_slot_assigned_a_source_without_a_spec);
  RUN_TEST(test_load_settings_should_empty_a_persisted_source_without_a_spec);
  RUN_TEST(test_health_handler_should_do_nothing_when_no_visible_slot_shows_health);
  RUN_TEST(test_health_handler_should_still_work_when_a_health_slot_is_visible);
  RUN_TEST(test_the_settings_dict_should_fit_the_inbox);
  RUN_TEST(test_init_should_open_app_message_with_the_named_sizes);
  RUN_TEST(test_init_should_log_when_app_message_open_fails);
  RUN_TEST(test_init_should_open_on_the_theme_the_sun_calls_for);
  RUN_TEST(test_inbox_dropped_should_log_the_reason);
  RUN_TEST(test_tuple_get_int_should_read_a_four_byte_unsigned);
  RUN_TEST(test_handle_bluetooth_should_record_the_link_and_redraw);
  RUN_TEST(test_refresh_state_should_format_the_clock_after_window_unload);
  RUN_TEST(test_canvas_should_draw_the_clock_centred_in_primary_ink);
  RUN_TEST(test_minute_change_should_trip_the_render_gate);
  RUN_TEST(test_window_unload_should_drop_the_layer_handles_and_the_unobstructed_subscription);
  RUN_TEST(test_deinit_should_release_every_service_init_subscribed);
  RUN_TEST(test_steps_should_switch_to_the_k_form_at_ten_thousand);
  RUN_TEST(test_health_handler_should_drop_events_until_the_window_is_fully_spent);
  RUN_TEST(test_health_handler_should_not_stay_throttled_after_the_clock_moves_back);
  RUN_TEST(test_refresh_state_should_reformat_the_date_when_only_the_day_of_year_changes);
  RUN_TEST(test_every_drawer_should_render_in_every_slot_within_the_recorders);
  RUN_TEST(test_ring_sun_should_sit_on_every_hour_tick);
  RUN_TEST(test_ring_point_should_move_along_the_midline_between_hours);
  RUN_TEST(test_ring_pixels_should_straddle_each_tick);
  RUN_TEST(test_ring_corners_should_split_along_the_diagonal);
  RUN_TEST(test_ring_markers_should_span_the_ring_and_stay_on_screen);
  RUN_TEST(test_digits_should_space_like_the_mockups_clock);
  RUN_TEST(test_digit_glyphs_should_stay_in_their_cell_without_overlap);
  RUN_TEST(test_digits_draw_should_fill_each_glyph_from_the_origin);
  RUN_TEST(test_ring_should_be_night_with_no_markers_without_a_location);
  RUN_TEST(test_ring_should_split_day_and_night_at_sunrise_and_sunset);
  RUN_TEST(test_marker_in_a_corner_should_keep_its_inner_edge);
  RUN_TEST(test_sun_should_be_white_at_night);
  RUN_TEST(test_ring_should_wear_the_colours_from_the_settings);
  RUN_TEST(test_a_ring_colour_change_should_pass_the_redraw_gate);
  RUN_TEST(test_ring_should_be_all_day_or_all_night_with_no_markers_in_polar_days);
  RUN_TEST(test_status_squares_should_fill_while_connected_or_quiet);
  RUN_TEST(test_value_should_pick_out_its_unit_unless_it_wants_attention);
  RUN_TEST(test_date_should_sit_under_the_clock_with_its_weekday_picked_out);
  RUN_TEST(test_render_gate_should_hear_the_sun_and_the_squares);
  return UNITY_END();
}
