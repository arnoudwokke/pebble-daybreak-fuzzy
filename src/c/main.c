#include <pebble.h>
#include "main.h"
#include "data.h"
#include "theme.h"
#include "drawing.h"
#include "messaging.h"

// The window and the canvas everything draws on, owned here with their
// lifecycle.
Window* s_main_window = NULL;
Layer* s_canvas_layer = NULL;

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
  time_t now = time(NULL);
  struct tm* tick_time = localtime(&now);

  update_sun(now);
  apply_theme();
  // A settings push or nightfall can change the theme while the face is open.
  if (s_main_window) window_set_background_color(s_main_window, s_active_theme->center_bg);

  strftime(s_time_text, sizeof(s_time_text), "%H:%M", tick_time);
  request_ui_redraw();
}

static void tick_handler(struct tm* tick_time, TimeUnits units_changed) {
  (void)units_changed;
  (void)tick_time;
  refresh_state();
}

// Timeline Quick View: while the system overlay is up the minute bar steps
// aside (drawing.c). will_change fires too early for show/hide decisions, so
// only did_change is wired.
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

  // Fresh layer tree: the next request_ui_redraw() must apply unconditionally.
  reset_ui_snapshot();

  // Evaluate once so the face comes up right if Quick View is already up.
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
