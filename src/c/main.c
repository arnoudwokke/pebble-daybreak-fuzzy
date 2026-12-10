#include <pebble.h>
#include "main.h"
#include "data.h"
#include "complication.h"
#include "theme.h"
#include "drawing.h"
#include "messaging.h"

// The window and the canvas everything draws on — owned here,
// with lifecycle. drawing.c/the drawers read the handles via drawing.h/main.h.
Window* s_main_window = NULL;
Layer* s_canvas_layer = NULL;

// The date changes at midnight and on settings pushes only; reformat then,
// not per tick. Consecutive days never share a tm_yday. File scope so tests
// can clear the cache (reset_all_state reaches every file-scope static).
static int s_fmt_yday = -1;
static int s_fmt_format = -1;
static int s_fmt_short = -1;
static int s_fmt_dow = -1;

// -----------------------------------------------------------------------------
// Data Updaters
// -----------------------------------------------------------------------------

// One row per summed health metric and what stands in for no data: the sole
// runtime definition of the sentinels: every update pass starts from these empty values, health
// hardware or not. A metric is read while any visible slot's spec
// attributes it (complication.c's .health_metric); the watchful source list
// is the registry's, not this table's. `events` is the set of health events
// that refresh the metric: PebbleOS posts each kind on its own cadence, and
// the Sleep and ActiveSeconds reads walk 30 days of history, so an event
// pays only for the metrics it can have changed. SignificantUpdate and the
// minute tick refresh them all (HEALTH_REFRESH_ALL).
#define HEALTH_EVENT_BIT(event) (1u << (event))
#define HEALTH_REFRESH_ALL (~0u)

typedef struct {
  HealthMetric metric;
  int* target;
  int empty_value;
  int divisor;  // seconds → display unit (active minutes)
  unsigned events;
} HealthRead;

static const HealthRead s_health_reads[] = {
    {.metric = HealthMetricStepCount,
     .target = &s_step_count,
     .empty_value = -1,
     .divisor = 1,
     .events = HEALTH_EVENT_BIT(HealthEventMovementUpdate)},
    {.metric = HealthMetricSleepSeconds,
     .target = &s_sleep_seconds,
     .empty_value = -1,
     .divisor = 1,
     .events = HEALTH_EVENT_BIT(HealthEventSleepUpdate)},
    {.metric = HealthMetricActiveSeconds,
     .target = &s_active_minutes,
     .empty_value = -1,
     .divisor = 60,
     .events = HEALTH_EVENT_BIT(HealthEventMovementUpdate)},
};

#if defined(PBL_HEALTH)
// PebbleOS keeps its own heart rate for 15 minutes only, which hourly sampling
// leaves blank most of the hour; the face keeps the last reading for longer.
#define HEART_RATE_MAX_AGE_S (2 * 60 * 60)
static time_t s_heart_rate_at;
static bool s_heart_rate_history_read;

static void forget_heart_rate(void) {
  s_heart_rate = 0;
  s_heart_rate_at = 0;
}

static void read_heart_rate_history(time_t now) {
  const uint32_t minutes = HEART_RATE_MAX_AGE_S / 60 + 1;
  HealthMinuteData* data = malloc(minutes * sizeof(HealthMinuteData));
  if (!data) return;
  time_t start = now - HEART_RATE_MAX_AGE_S;
  time_t end = now;
  uint32_t n = health_service_get_minute_history(data, minutes, &start, &end);
  for (uint32_t i = n; i-- > 0;) {
    if (!data[i].is_invalid && data[i].heart_rate_bpm > 0) {
      s_heart_rate = data[i].heart_rate_bpm;
      s_heart_rate_at = start + (time_t)i * 60;
      break;
    }
  }
  free(data);
}

// A reading comes with each heart rate event; the minute history is read only
// when the window starts showing heart rate with no reading in hand.
static void update_heart_rate(unsigned trigger, time_t now) {
  if (!any_slot_monitors_health(HealthMetricHeartRateBPM)) {
    forget_heart_rate();
    s_heart_rate_history_read = false;
    return;
  }
  HealthServiceAccessibilityMask mask =
      health_service_metric_accessible(HealthMetricHeartRateBPM, now, now);
  if (mask & HealthServiceAccessibilityMaskNoPermission) {
    forget_heart_rate();
    s_heart_rate_history_read = false;
    return;
  }
  if (trigger == HEALTH_EVENT_BIT(HealthEventHeartRateUpdate)) {
    HealthValue bpm = health_service_peek_current_value(HealthMetricHeartRateBPM);
    if (bpm > 0) {
      s_heart_rate = (int)bpm;
      s_heart_rate_at = now;
    }
  }
  if (!s_heart_rate_history_read) {
    s_heart_rate_history_read = true;
    if (!s_heart_rate_at) read_heart_rate_history(now);
  }
  if (s_heart_rate_at && now - s_heart_rate_at >= HEART_RATE_MAX_AGE_S) forget_heart_rate();
}
#endif

// Every update pass starts the metrics it refreshes from the table's empty
// values: a skipped or denied metric keeps its sentinel, a watched and
// accessible one gets overwritten. `trigger` is a HEALTH_EVENT_BIT or
// HEALTH_REFRESH_ALL.
static void reset_health_readings(unsigned trigger) {
  for (unsigned i = 0; i < sizeof(s_health_reads) / sizeof(s_health_reads[0]); i++) {
    if (s_health_reads[i].events & trigger) {
      *s_health_reads[i].target = s_health_reads[i].empty_value;
    }
  }
}

static void update_health_metrics(unsigned trigger) {
  reset_health_readings(trigger);
#if defined(PBL_HEALTH)
  time_t start = time_start_of_today();
  time_t now = time(NULL);

  // Each read is a real syscall; skip metrics nothing displays. Values fall
  // back to their sentinels so a later slot assignment never shows stale
  // data — the tick that follows the settings push refills them.
  for (unsigned i = 0; i < sizeof(s_health_reads) / sizeof(s_health_reads[0]); i++) {
    const HealthRead* read = &s_health_reads[i];
    if (!(read->events & trigger)) continue;
    if (!any_slot_monitors_health(read->metric)) continue;
    HealthServiceAccessibilityMask mask =
        health_service_metric_accessible(read->metric, start, now);
    if (!(mask & HealthServiceAccessibilityMaskAvailable)) continue;
    *read->target = (int)(health_service_sum_today(read->metric) / read->divisor);
  }
  if (trigger & HEALTH_EVENT_BIT(HealthEventHeartRateUpdate)) update_heart_rate(trigger, now);
#endif
}

static void update_health_info(void) {
  update_health_metrics(HEALTH_REFRESH_ALL);
}

// What s_sun_times was worked out for: the local noon and the position.
static struct {
  time_t noon;
  int latitude;
  int longitude;
} s_sun_times_for;

static void update_sun(time_t now) {
  if (!location_known()) {
    s_sun_times = (SunTimes){.kind = SUN_UNKNOWN};
    return;
  }
  s_solar_elevation = compute_solar_elevation(now, s_latitude, s_longitude);
  time_t noon = time_start_of_today() + 12 * 60 * 60;
  if (s_sun_times.kind != SUN_UNKNOWN && s_sun_times_for.noon == noon &&
      s_sun_times_for.latitude == s_latitude && s_sun_times_for.longitude == s_longitude) {
    return;
  }
  s_sun_times = compute_sun_times(noon, s_latitude, s_longitude);
  s_sun_times_for.noon = noon;
  s_sun_times_for.latitude = s_latitude;
  s_sun_times_for.longitude = s_longitude;
}

void refresh_state(void) {
  time_t temp = time(NULL);
  struct tm* tick_time = localtime(&temp);

  update_sun(temp);
  apply_theme();

  // A settings push can change the theme while the face is open; the window
  // keeps its load-time color unless re-applied here. Everything else is
  // canvas-drawn and follows on redraw.
  if (s_main_window) window_set_background_color(s_main_window, s_active_theme->center_bg);

  s_beats = compute_beats(temp);
  s_week_number =
      iso_week_number(tick_time->tm_year + 1900, tick_time->tm_yday, tick_time->tm_wday);

  char time_buffer[sizeof(s_time_text)];
  strftime(time_buffer, sizeof(time_buffer), clock_is_24h_style() ? "%H:%M" : "%I:%M", tick_time);
  const char* time_str = time_buffer;
  if (!clock_is_24h_style() && time_buffer[0] == '0') {
    time_str++;  // strip leading zero
  }
  snprintf(s_time_text, sizeof(s_time_text), "%s", time_str);

  if (tick_time->tm_yday != s_fmt_yday || s_settings_date_format != s_fmt_format ||
      s_settings_short_date_format != s_fmt_short || s_settings_dow_position != s_fmt_dow) {
    format_date_string(s_settings_date_format, s_settings_short_date_format,
                       s_settings_dow_position, tick_time, s_date_display, sizeof(s_date_display));
    format_short_date_string(s_settings_short_date_format, s_settings_dow_position, tick_time,
                             s_short_date_display, sizeof(s_short_date_display));
    s_fmt_yday = tick_time->tm_yday;
    s_fmt_format = s_settings_date_format;
    s_fmt_short = s_settings_short_date_format;
    s_fmt_dow = s_settings_dow_position;
  }

  update_health_info();
  request_ui_redraw();
}

static void tick_handler(struct tm* tick_time, TimeUnits units_changed) {
  (void)units_changed;
  (void)tick_time;
  // Quiet Time has no OS event, so it is polled on the minute tick.
  s_quiet_time_active = quiet_time_is_active();
  plugin_expire(time(NULL));
  refresh_state();
  request_plugins_if_due(time(NULL));
}

static void battery_callback(BatteryChargeState state) {
  s_battery_level = state.charge_percent;
  s_battery_charging = state.is_charging;
  request_ui_redraw();
}

static void handle_bluetooth(bool connected) {
  s_connected = connected;
  request_ui_redraw();
}

#if defined(PBL_HEALTH)
// PebbleOS posts MovementUpdate per accel batch, with no rate limit, for as
// long as the wearer keeps moving; SleepUpdate rides the same accel-driven
// cadence. With a step- or sleep-bearing slot visible every one of them
// changed the snapshot, so the face rendered several times a second while
// walking. Timestamp-based leading-edge throttle per event type (no
// app_timer): the 60 s tick stays the freshness floor, and a dropped event's
// data lands at the next in-window event or tick.
#define HEALTH_EVENT_THROTTLE_S 5
static time_t s_last_movement_refresh;
static time_t s_last_sleep_refresh;

static void health_handler(HealthEventType event, void* context) {
  (void)context;
  if (!any_slot_shows_health()) return;
  // SignificantUpdate = the applib health cache was invalidated (day
  // rollover, subscribe); rare, load-bearing, never throttled. HeartRateUpdate
  // bypasses the throttle too: a posted reading is already fresh, and stale
  // BPM is worse than a redraw.
  if (event == HealthEventSignificantUpdate) {
    update_health_info();
    request_ui_redraw();
    return;
  }
  if (event == HealthEventHeartRateUpdate) {
    update_health_metrics(HEALTH_EVENT_BIT(event));
    request_ui_redraw();
    return;
  }
  if (event == HealthEventMovementUpdate || event == HealthEventSleepUpdate) {
    time_t now = time(NULL);
    time_t* last =
        event == HealthEventMovementUpdate ? &s_last_movement_refresh : &s_last_sleep_refresh;
    if (now >= *last && now - *last < HEALTH_EVENT_THROTTLE_S) return;
    *last = now;
    update_health_metrics(HEALTH_EVENT_BIT(event));
    request_ui_redraw();
  }
}
#endif

// The services whose events feed only some configurations; connection and
// the minute tick are always on. Each is held only while something consumes
// it: a subscription wakes the app for every event it delivers.
typedef struct {
  bool battery;  // a slot shows the battery
  bool health;   // a slot shows a health metric
} SubscriptionSet;

static SubscriptionSet s_subscribed;

static SubscriptionSet wanted_subscriptions(void) {
  return (SubscriptionSet){.battery = any_slot_shows(DATA_SOURCE_BATTERY),
                           .health = any_slot_shows_health()};
}

// Subscribes and unsubscribes only the services whose want changed.
static void apply_subscriptions(SubscriptionSet want) {
  if (want.battery != s_subscribed.battery) {
    if (want.battery) {
      battery_state_service_subscribe(battery_callback);
      // The level goes stale while unsubscribed.
      battery_callback(battery_state_service_peek());
    } else {
      battery_state_service_unsubscribe();
    }
  }
#if defined(PBL_HEALTH)
  if (want.health != s_subscribed.health) {
    if (want.health) {
      health_service_events_subscribe(health_handler, NULL);
    } else {
      health_service_events_unsubscribe();
    }
  }
#endif
  s_subscribed = want;
}

void refresh_subscriptions(void) {
  apply_subscriptions(wanted_subscriptions());
}

// -----------------------------------------------------------------------------
// Window Management
// -----------------------------------------------------------------------------

// Timeline Quick View: honest occlusion. While the system overlay is up the
// face stops drawing what it covers (the bottom slot row; drawing.c) instead
// of reflowing the layout. will_change fires too early for show/hide
// decisions, so only did_change is wired.
static void quick_view_did_change(void* context) {
  (void)context;
  Layer* root_layer = window_get_root_layer(s_main_window);
  GRect full = layer_get_bounds(root_layer);
  GRect unobstructed = layer_get_unobstructed_bounds(root_layer);
  bool obstructed = !grect_equal(&full, &unobstructed);
  if (obstructed == s_quick_view_active) return;
  s_quick_view_active = obstructed;
  request_ui_redraw();
}

static void main_window_load(Window* window) {
  Layer* window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  s_canvas_layer = layer_create(bounds);
  layer_set_update_proc(s_canvas_layer, canvas_update_proc);
  layer_add_child(window_layer, s_canvas_layer);

  // Fresh layer tree: the next request_ui_redraw()/refresh_state() must apply
  // unconditionally, not match a previous layer tree's snapshot.
  reset_ui_snapshot();

  // Layers exist now: subscribe, and evaluate once so the face comes up
  // correct if Quick View is already up (e.g. a relaunch with the peek out).
  UnobstructedAreaHandlers handlers = {.did_change = quick_view_did_change};
  unobstructed_area_service_subscribe(handlers, NULL);
  quick_view_did_change(NULL);
}

static void main_window_unload(Window* window) {
  (void)window;
  unobstructed_area_service_unsubscribe();
  Layer* canvas_layer = s_canvas_layer;
  canvas_deinit();
  layer_destroy(canvas_layer);
}

static void init(void) {
  load_settings();
  load_longitude();
  load_latitude();

  s_main_window = window_create();
  update_sun(time(NULL));
  apply_theme();
  window_set_background_color(s_main_window, s_active_theme->center_bg);
  window_set_window_handlers(s_main_window, (WindowHandlers){
                                                .load = main_window_load,
                                                .unload = main_window_unload,
                                            });
  window_stack_push(s_main_window, true);

  tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);
  connection_service_subscribe(
      (ConnectionHandlers){.pebble_app_connection_handler = handle_bluetooth});
  // The battery level is seeded here through battery_callback when shown.
  apply_subscriptions(wanted_subscriptions());

  // Peek the initial states — handle_bluetooth on launch would buzz while
  // the phone is merely away.
  s_connected = connection_service_peek_pebble_app_connection();
  s_quiet_time_active = quiet_time_is_active();

  app_message_register_inbox_received(inbox_received_callback);
  app_message_register_inbox_dropped(inbox_dropped_callback);
  AppMessageResult opened = app_message_open(APP_MESSAGE_INBOX_SIZE, APP_MESSAGE_OUTBOX_SIZE);
  if (opened != APP_MSG_OK) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "app_message_open failed (%d)", (int)opened);
  }

  refresh_state();
}

static void deinit(void) {
  tick_timer_service_unsubscribe();
  apply_subscriptions((SubscriptionSet){0});
  connection_service_unsubscribe();
  window_destroy(s_main_window);
  canvas_deinit();
}

#ifndef TEST_ENV
int main(void) {
  init();
  app_event_loop();
  deinit();
}
#else
// Single-TU tests compile main() out; init() is driven directly instead.
void (*const test_env_unused_lifecycle[])(void) = {init, deinit};
#endif
