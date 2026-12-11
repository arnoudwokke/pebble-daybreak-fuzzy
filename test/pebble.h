#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>

// The platform test_<platform>.c is built for.
#if defined(TEST_EMERY)
#define PBL_PLATFORM_EMERY 1
#define PBL_COLOR 1
#define PBL_DISPLAY_WIDTH 200
#define PBL_DISPLAY_HEIGHT 228
#elif defined(TEST_FLINT)
#define PBL_PLATFORM_FLINT 1
#define PBL_BW 1
#define PBL_DISPLAY_WIDTH 144
#define PBL_DISPLAY_HEIGHT 168
#elif defined(TEST_GABBRO)
#define PBL_PLATFORM_GABBRO 1
#define PBL_COLOR 1
#define PBL_ROUND 1
#define PBL_DISPLAY_WIDTH 260
#define PBL_DISPLAY_HEIGHT 260
#else
#error "Build with TEST_EMERY, TEST_FLINT or TEST_GABBRO."
#endif
#define PBL_HEALTH 1

// --- Types ---
typedef struct Window Window;
typedef struct Layer Layer;
typedef struct GContext GContext;
typedef struct DictionaryIterator DictionaryIterator;

typedef struct {
  int16_t x;
  int16_t y;
} GPoint;
typedef struct {
  int16_t w;
  int16_t h;
} GSize;
typedef struct {
  GPoint origin;
  GSize size;
} GRect;

#define GRect(x, y, w, h) ((GRect){{(x), (y)}, {(w), (h)}})
#define GPoint(x, y) ((GPoint){(x), (y)})

typedef uint32_t GColor;
#define gcolor_equal(a, b) ((a) == (b))
// ARGB8 bytes as the SDK defines them (2 bits per channel under the alpha
// pair), so contrast can be computed from the constants.
#define GColorClear 0
#define GColorBlack 0xC0
#define GColorWhite 0xFF
#define GColorChromeYellow 0xF8
#define GColorSunsetOrange 0xF5
#define GColorDarkGray 0xD5
#define GColorLightGray 0xEA
#define GColorIslamicGreen 0xC8
#define GColorYellow 0xFC
#define GColorDukeBlue 0xC2
#define GColorVividCerulean 0xCB
#define GColorTiffanyBlue 0xCA
#define GColorElectricBlue 0xDF
#define GColorScreaminGreen 0xDD
#define GColorWindsorTan 0xE4
#define GColorIcterine 0xFD
#define GColorDarkCandyAppleRed 0xE0
#define GColorMelon 0xFA

// The SDK's macro: two bits per channel, opaque.
#define GColorFromHEX(v) \
  ((GColor)(0xC0 | (((v) >> 22) & 3) << 4 | (((v) >> 14) & 3) << 2 | (((v) >> 6) & 3)))

typedef enum { GCornerNone = 0 } GCornerMask;

typedef enum {
  GTextOverflowModeWordWrap,
  GTextOverflowModeTrailingEllipsis,
  GTextOverflowModeFill
} GTextOverflowMode;

typedef enum { GTextAlignmentLeft, GTextAlignmentCenter, GTextAlignmentRight } GTextAlignment;

typedef const void* GFont;
// Opaque; the SDK version exposes text-attribute fields the face never uses.
typedef struct GTextAttributes GTextAttributes;
typedef int32_t HealthValue;

#define FONT_KEY_GOTHIC_14 "FONT_KEY_GOTHIC_14"
#define FONT_KEY_GOTHIC_18_BOLD "FONT_KEY_GOTHIC_18_BOLD"
#define FONT_KEY_GOTHIC_24_BOLD "FONT_KEY_GOTHIC_24_BOLD"
#define FONT_KEY_GOTHIC_14_BOLD "FONT_KEY_GOTHIC_14_BOLD"
#define FONT_KEY_LECO_38_BOLD_NUMBERS "FONT_KEY_LECO_38_BOLD_NUMBERS"
#define FONT_KEY_LECO_60_NUMBERS_AM_PM "FONT_KEY_LECO_60_NUMBERS_AM_PM"

typedef enum {
  APP_MSG_OK = 0,
  APP_MSG_SEND_TIMEOUT,
  APP_MSG_SEND_REJECTED,
  APP_MSG_NOT_CONNECTED,
  APP_MSG_APP_NOT_RUNNING,
  APP_MSG_INVALID_ARGS,
  APP_MSG_BUSY,
  APP_MSG_BUFFER_OVERFLOW,
  APP_MSG_ALREADY_RELEASED,
  APP_MSG_CALLBACK_ALREADY_REGISTERED,
  APP_MSG_CALLBACK_NOT_REGISTERED,
  APP_MSG_OUT_OF_MEMORY,
  APP_MSG_CLOSED,
  APP_MSG_INTERNAL_ERROR,
  APP_MSG_INVALID_STATE,
} AppMessageResult;

typedef enum {
  TUPLE_BYTE_ARRAY = 0,
  TUPLE_CSTRING = 1,
  TUPLE_UINT = 2,
  TUPLE_INT = 3,
} TupleType;

typedef struct {
  uint32_t key;
  TupleType type;
  uint16_t length;
  union {
    uint8_t data[1];
    char cstring[1];
    uint32_t uint32;
    int32_t int32;
    uint16_t uint16;
    int16_t int16;
    uint8_t uint8;
    int8_t int8;
  } value[];
} Tuple;

typedef struct {
  uint8_t charge_percent;
  bool is_charging;
  bool is_plugged;
} BatteryChargeState;

typedef struct {
  void (*pebble_app_connection_handler)(bool connected);
  void (*pebblekit_connection_handler)(bool connected);
} ConnectionHandlers;

typedef uint32_t AnimationProgress;
typedef struct {
  void (*will_change)(GRect final_unobstructed_pixel_area, void* context);
  void (*change)(AnimationProgress progress, void* context);
  void (*did_change)(void* context);
} UnobstructedAreaHandlers;

typedef enum {
  HealthEventSignificantUpdate,
  HealthEventMovementUpdate,
  HealthEventSleepUpdate,
  HealthEventMetricAlert,
  HealthEventHeartRateUpdate
} HealthEventType;

typedef enum {
  HealthMetricStepCount,
  HealthMetricActiveSeconds,
  HealthMetricWalkedDistanceMeters,
  HealthMetricSleepSeconds,
  HealthMetricSleepRestfulSeconds,
  HealthMetricHeartRateBPM,
  HealthMetricHeartRateRawBPM
} HealthMetric;

typedef enum {
  HealthServiceAccessibilityMaskAvailable = 1 << 0,
  HealthServiceAccessibilityMaskNoPermission = 1 << 1,
  HealthServiceAccessibilityMaskNotSupported = 1 << 2
} HealthServiceAccessibilityMask;

typedef struct {
  uint8_t steps;
  uint8_t orientation;
  uint16_t vmc;
  bool is_invalid : 1;
  uint8_t light : 3;
  uint8_t padding : 4;
  uint8_t heart_rate_bpm;
  uint8_t reserved[6];
} HealthMinuteData;

typedef enum {
  HealthServiceTimeScopeOnce,
  HealthServiceTimeScopeDaily,
  HealthServiceTimeScopeWeekly
} HealthServiceTimeScope;

typedef enum {
  SECONDS_UNIT = 1 << 0,
  MINUTE_UNIT = 1 << 1,
  HOUR_UNIT = 1 << 2,
  DAY_UNIT = 1 << 3,
  MONTH_UNIT = 1 << 4,
  YEAR_UNIT = 1 << 5
} TimeUnits;

typedef struct {
  void (*load)(Window* window);
  void (*appear)(Window* window);
  void (*disappear)(Window* window);
  void (*unload)(Window* window);
} WindowHandlers;

#define APP_LOG_LEVEL_ERROR 1
#define APP_LOG_LEVEL_WARNING 2
#define APP_LOG_LEVEL_INFO 3
#define APP_LOG_LEVEL_DEBUG 4
#define APP_LOG_LEVEL_DEBUG_VERBOSE 5

#define SECONDS_PER_DAY 86400

// The real SDK generates these as extern uint32_t variables (assigned from the
// messageKeys list at build time), not #define constants. The mock matches that
// linkage so address-taking compiles here exactly as it does in the target build.
extern uint32_t MESSAGE_KEY_SETTINGS_THEME;
extern uint32_t MESSAGE_KEY_SETTINGS_NIGHT_THEME;
extern uint32_t MESSAGE_KEY_SETTINGS_DATE_FORMAT;
extern uint32_t MESSAGE_KEY_SLOT_1;
extern uint32_t MESSAGE_KEY_SLOT_2;
extern uint32_t MESSAGE_KEY_SLOT_3;
extern uint32_t MESSAGE_KEY_SLOT_4;
extern uint32_t MESSAGE_KEY_SLOT_5;
extern uint32_t MESSAGE_KEY_SLOT_6;
extern uint32_t MESSAGE_KEY_SETTINGS_DOW_POSITION;
extern uint32_t MESSAGE_KEY_SETTINGS_SHORT_DATE_FORMAT;
extern uint32_t MESSAGE_KEY_PLUGIN_INDEX;
extern uint32_t MESSAGE_KEY_PLUGIN_PROPERTY;
extern uint32_t MESSAGE_KEY_PLUGIN_TEXT;
extern uint32_t MESSAGE_KEY_PLUGIN_STATE;
extern uint32_t MESSAGE_KEY_PLUGIN_VALUE;
extern uint32_t MESSAGE_KEY_PLUGIN_UNIT;
extern uint32_t MESSAGE_KEY_PLUGIN_TIME;
extern uint32_t MESSAGE_KEY_PLUGIN_REQUEST;
extern uint32_t MESSAGE_KEY_SLOT_1_LABEL;
extern uint32_t MESSAGE_KEY_SLOT_2_LABEL;
extern uint32_t MESSAGE_KEY_SLOT_3_LABEL;
extern uint32_t MESSAGE_KEY_SLOT_4_LABEL;
extern uint32_t MESSAGE_KEY_SLOT_5_LABEL;
extern uint32_t MESSAGE_KEY_SLOT_6_LABEL;
extern uint32_t MESSAGE_KEY_LONGITUDE;
extern uint32_t MESSAGE_KEY_LATITUDE;
extern uint32_t MESSAGE_KEY_SETTINGS_RING_DAY;
extern uint32_t MESSAGE_KEY_SETTINGS_RING_NIGHT;
extern uint32_t MESSAGE_KEY_SETTINGS_RING_SUNRISE;
extern uint32_t MESSAGE_KEY_SETTINGS_RING_SUNSET;
extern uint32_t MESSAGE_KEY_SETTINGS_RING_SUN;
extern uint32_t MESSAGE_KEY_SETTINGS_RING_MOON;

// Handler typedefs and result types, spelled as the SDK umbrella header has
// them so prototypes below can match the SDK verbatim.
typedef void (*AppMessageInboxReceived)(DictionaryIterator* iterator, void* context);
typedef void (*AppMessageInboxDropped)(AppMessageResult reason, void* context);

typedef void (*BatteryStateHandler)(BatteryChargeState charge);
typedef void (*HealthEventHandler)(HealthEventType event, void* context);
typedef void (*TickHandler)(struct tm* tick_time, TimeUnits units_changed);
typedef void (*LayerUpdateProc)(struct Layer* layer, GContext* ctx);

typedef enum { DICT_OK = 0, DICT_NOT_ENOUGH_STORAGE, DICT_INVALID_ARGS } DictionaryResult;

typedef enum { S_SUCCESS = 0, E_ERROR = -1, E_DOES_NOT_EXIST = -9 } StatusCode;
typedef int32_t status_t;

// --- Function Prototypes ---
void app_event_loop(void);
AppMessageResult app_message_open(const uint32_t size_inbound, const uint32_t size_outbound);
AppMessageResult app_message_outbox_begin(DictionaryIterator** iterator);
AppMessageResult app_message_outbox_send(void);
AppMessageInboxDropped app_message_register_inbox_dropped(AppMessageInboxDropped dropped_callback);
AppMessageInboxReceived app_message_register_inbox_received(
    AppMessageInboxReceived received_callback);
BatteryChargeState battery_state_service_peek(void);
void battery_state_service_subscribe(BatteryStateHandler handler);
void battery_state_service_unsubscribe(void);
bool clock_is_24h_style(void);
bool connection_service_peek_pebble_app_connection(void);
void connection_service_subscribe(ConnectionHandlers handlers);
void connection_service_unsubscribe(void);
bool quiet_time_is_active(void);
Tuple* dict_find(const DictionaryIterator* iter, const uint32_t key);
DictionaryResult dict_write_uint8(DictionaryIterator* iter, const uint32_t key,
                                  const uint8_t value);
GFont fonts_get_system_font(const char* font_key);
// MOCK_TEXT_CHAR_W pixels a character, whatever the font.
#define MOCK_TEXT_CHAR_W 7
GSize graphics_text_layout_get_content_size(const char* text, GFont const font, const GRect box,
                                            const GTextOverflowMode overflow_mode,
                                            const GTextAlignment alignment);
bool grect_equal(const GRect* const rect_a, const GRect* const rect_b);
void graphics_context_set_fill_color(GContext* ctx, GColor color);
void graphics_context_set_text_color(GContext* ctx, GColor color);
void graphics_draw_text(GContext* ctx, const char* text, GFont const font, const GRect box,
                        const GTextOverflowMode overflow_mode, const GTextAlignment alignment,
                        GTextAttributes* text_attributes);
void graphics_fill_rect(GContext* ctx, GRect rect, uint16_t corner_radius, GCornerMask corner_mask);
bool health_service_events_subscribe(HealthEventHandler handler, void* context);
bool health_service_events_unsubscribe(void);
HealthServiceAccessibilityMask health_service_metric_accessible(HealthMetric metric,
                                                                time_t time_start, time_t time_end);
HealthValue health_service_peek_current_value(HealthMetric metric);
HealthValue health_service_sum_today(HealthMetric metric);
uint32_t health_service_get_minute_history(HealthMinuteData* minute_data, uint32_t max_records,
                                           time_t* time_start, time_t* time_end);
void layer_add_child(Layer* parent, Layer* child);
Layer* layer_create(GRect frame);
void layer_destroy(Layer* layer);
GRect layer_get_bounds(const Layer* layer);
GRect layer_get_unobstructed_bounds(const Layer* layer);
void layer_mark_dirty(Layer* layer);
void layer_set_update_proc(Layer* layer, LayerUpdateProc update_proc);
bool persist_exists(const uint32_t key);
int32_t persist_read_int(const uint32_t key);
status_t persist_write_int(const uint32_t key, const int32_t value);
int persist_write_string(const uint32_t key, const char* cstring);
int persist_read_string(const uint32_t key, char* buffer, const size_t buffer_size);
int persist_write_data(const uint32_t key, const void* data, const size_t size);
int persist_read_data(const uint32_t key, void* buffer, const size_t buffer_size);
int persist_get_size(const uint32_t key);
// Test helpers/knobs below are not part of the real SDK
void mock_persist_reset(void);
void mock_reset(void);
extern int mock_persist_write_count;
extern int32_t mock_heart_rate;
extern int mock_health_accessible_count;
extern int mock_health_sum_today_count;
extern int mock_health_peek_count;
// The minute history holds one heart rate reading, in the minute of
// mock_heart_rate_history_at; 0 bpm means none.
extern int32_t mock_heart_rate_history_bpm;
extern time_t mock_heart_rate_history_at;
extern int mock_minute_history_count;
// Per-metric permission knob, indexed by HealthMetric; a value without the
// Available bit routes update_health_info() down its sentinel branch.
#define MOCK_HEALTH_METRIC_COUNT 7
extern HealthServiceAccessibilityMask mock_health_accessible[MOCK_HEALTH_METRIC_COUNT];
// Per-metric sum values, indexed by HealthMetric; distinct power-on defaults
// (pebble_mock.c) so wrong-metric wiring shows a tell-tale, not a plausible
// reading. mock_heart_rate plays the same role for instant reads.
extern int32_t mock_health_sum_today_value[MOCK_HEALTH_METRIC_COUNT];
extern time_t mock_time_offset;
extern bool mock_quiet_time_active;
extern uint8_t mock_battery_percent;
extern bool mock_battery_charging;
extern bool mock_bt_connected;
extern bool mock_clock_24h;
extern bool mock_outbox_begin_ok;
// app_message_open: the result it returns, and the sizes it was last given.
extern AppMessageResult mock_app_message_open_result;
extern uint32_t mock_app_message_open_inbound;
extern uint32_t mock_app_message_open_outbound;
// APP_LOG capture: the last formatted line and how many were logged.
extern int mock_log_count;
extern char mock_last_log[128];
extern int mock_outbox_sends;
extern int mock_mark_dirty_count;
// Subscription recording: init()'s wiring is asserted, not assumed.
extern int mock_tick_subscribe_count;
extern TimeUnits mock_tick_units;
extern int mock_battery_subscribe_count;
extern int mock_connection_subscribe_count;
extern int mock_health_subscribe_count;
extern int mock_unobstructed_subscribe_count;
// Unsubscribe recording: deinit() must release everything init() took.
extern int mock_tick_unsubscribe_count;
extern int mock_battery_unsubscribe_count;
extern int mock_connection_unsubscribe_count;
extern int mock_health_unsubscribe_count;
extern int mock_unobstructed_unsubscribe_count;
// layer_destroy records each non-NULL destroy, in order, so unload tests can
// tell a real destroy from layer_destroy(NULL).
extern int mock_layer_destroy_count;
extern Layer* mock_layer_destroyed[8];
extern int mock_window_set_bg_count;
extern GColor mock_window_first_bg;
extern int mock_inbox_received_count;
extern int mock_inbox_dropped_count;
extern int mock_wordwrap_calls;
#define MOCK_MAX_FILL_RECTS 4096
extern GRect mock_fill_rects[MOCK_MAX_FILL_RECTS];
extern GColor mock_fill_rect_colors[MOCK_MAX_FILL_RECTS];
extern int mock_fill_rect_count;
void mock_fill_rect_reset(void);

// Canvas text runs, recorded per draw_run with their active text color so
// tests can see accents (e.g. a `mark` unit run) the way mock_fill_rects
// lets them see bands.
#define MOCK_MAX_TEXT_RUNS 256
extern char mock_text_runs[MOCK_MAX_TEXT_RUNS][128];
extern GColor mock_text_run_colors[MOCK_MAX_TEXT_RUNS];
extern GRect mock_text_run_boxes[MOCK_MAX_TEXT_RUNS];
extern const char* mock_text_run_fonts[MOCK_MAX_TEXT_RUNS];
extern int mock_text_run_count;
void mock_text_runs_reset(void);
extern GRect mock_unobstructed_bounds;
void mock_dict_reset(void);
void mock_dict_add_int(uint32_t key, int32_t value);
void mock_dict_add_int_width(uint32_t key, int32_t value, uint16_t width);
void mock_dict_add_uint_width(uint32_t key, uint32_t value, uint16_t width);
void mock_dict_add_cstring(uint32_t key, const char* str);

// Outbound capture (writes between outbox_begin and outbox_send).
bool mock_outbox_has(uint32_t key, uint8_t value);
void tick_timer_service_subscribe(TimeUnits tick_units, TickHandler handler);
void tick_timer_service_unsubscribe(void);
void unobstructed_area_service_subscribe(UnobstructedAreaHandlers handlers, void* context);
void unobstructed_area_service_unsubscribe(void);
time_t time_start_of_today(void);

// Resources: what resource_load hands out is the test's mock_resource_data.
typedef void* ResHandle;
ResHandle resource_get_handle(uint32_t resource_id);
size_t resource_size(ResHandle handle);
size_t resource_load(ResHandle handle, uint8_t* buffer, size_t max_length);
extern const uint8_t* mock_resource_data;
extern size_t mock_resource_size;
extern uint32_t mock_resource_last_id;
#define TRIG_MAX_ANGLE 0x10000
#define TRIG_MAX_RATIO 0xffff
int32_t sin_lookup(int32_t angle);
int32_t atan2_lookup(int16_t y, int16_t x);
Window* window_create(void);
void window_destroy(Window* window);
Layer* window_get_root_layer(const Window* window);
void window_set_background_color(Window* window, GColor background_color);
void window_set_window_handlers(Window* window, WindowHandlers handlers);
void window_stack_push(Window* window, bool animated);
void APP_LOG(uint8_t level, const char* fmt, ...);
