#pragma once
#include <pebble.h>
#include "layout.h"

// Stored as the window settings and used as the settings page's option
// values: never renumber or reuse one.
typedef enum {
  DATA_SOURCE_EMPTY = 0,
  DATA_SOURCE_BATTERY = 1,
  DATA_SOURCE_BLUETOOTH = 2,
  DATA_SOURCE_QUIET_TIME = 3,
  DATA_SOURCE_SHORT_DATE = 4,
  DATA_SOURCE_BEATS = 5,
  DATA_SOURCE_STEPS = 6,
  DATA_SOURCE_SLEEP = 7,
  DATA_SOURCE_HEART_RATE = 8,
  DATA_SOURCE_ACTIVE_MINUTES = 9,
  DATA_SOURCE_WEEK_NUMBER = 10,
  // The user's Pebble complications (Pebble app: Settings, Plugins,
  // Complications), entry 1 to 5 of that list.
  DATA_SOURCE_PLUGIN_1 = 11,
  DATA_SOURCE_PLUGIN_2 = 12,
  DATA_SOURCE_PLUGIN_3 = 13,
  DATA_SOURCE_PLUGIN_4 = 14,
  DATA_SOURCE_PLUGIN_5 = 15,
} ComplicationDataSource;

// Charge bands, as percentages. Above LOW the battery is healthy; at or below
// CRIT it is critical.
#define BATTERY_LOW_PCT 24
#define BATTERY_CRIT_PCT 14

// --- System state ---
extern int s_battery_level;
extern bool s_battery_charging;
extern bool s_connected;
extern bool s_quiet_time_active;

// --- Health readings (sentinels: steps/sleep/active minutes -1, heart rate 0) ---
extern int s_step_count;
extern int s_sleep_seconds;
extern int s_heart_rate;
extern int s_active_minutes;

// Timeline Quick View: true while the system overlay covers the bottom slot
// row. Written only by the UnobstructedArea handler in main.c.
extern bool s_quick_view_active;

extern int s_beats;
extern int s_week_number;
// Where the watch is, in hundredths of a degree east of Greenwich, as the
// phone last reported it; LONGITUDE_NONE until it has. A position doesn't go
// stale, so it is persisted and never expires.
#define LONGITUDE_NONE (-99999)
extern int s_longitude;
// Degrees north, in hundredths; kept like s_longitude.
#define LATITUDE_NONE (-99999)
extern int s_latitude;
// Hundredths of a degree; meaningful only while both coordinates are known.
extern int s_solar_elevation;
bool location_known(void);

// Below this solar elevation (hundredths of a degree, -0.833: the geometric
// horizon plus refraction and the sun's radius) it is night.
#define SUNSET_ELEVATION (-83)

// The sun's day around one solar noon. Rise and set are UTC and set only
// when both happen; a day with one crossing or none counts as all day or all
// night, by the sun at noon.
typedef enum {
  SUN_UNKNOWN = 0,  // no location yet
  SUN_RISES_AND_SETS,
  SUN_ALWAYS_UP,
  SUN_ALWAYS_DOWN,
} SunDayKind;
typedef struct {
  SunDayKind kind;
  time_t rise;
  time_t set;
} SunTimes;
// Today's, for the local date; kept by refresh_state().
extern SunTimes s_sun_times;

// The date as last formatted by refresh_state(); drawn on the canvas so the
// weekday can carry its own color. The short form drops the year so it fits a
// top slot, and is the value behind DATA_SOURCE_SHORT_DATE.
extern char s_date_display[64];
extern char s_short_date_display[16];

// The clock as last formatted by refresh_state(); drawn on the canvas. The
// 12h style has no leading zero.
extern char s_time_text[8];

extern int s_settings_theme;
extern int s_settings_night_theme;  // 0 = off, else a theme setting value
extern int s_settings_date_format;
extern int s_settings_short_date_format;
extern int s_settings_dow_position;
// The ring's colours as 0xRRGGBB, the colour pickers' values: the sky by day
// and by night, the sunrise and sunset markers, and the sun's disc by day and
// by night.
extern int s_settings_ring_day;
extern int s_settings_ring_night;
extern int s_settings_ring_sunrise;
extern int s_settings_ring_sunset;
extern int s_settings_ring_sun;
extern int s_settings_ring_moon;

// Face geometry (the ring, the windows, the clock and the date) lives in
// ring.h and layout.h.

#define NUM_SLOTS 6
// The windows in reading order; SLOT_n is index n - 1.
#define SLOT_IDX_TOP_LEFT 0
#define SLOT_IDX_TOP_MIDDLE 1
#define SLOT_IDX_TOP_RIGHT 2
#define SLOT_IDX_BOTTOM_LEFT 3
#define SLOT_IDX_BOTTOM_MIDDLE 4
#define SLOT_IDX_BOTTOM_RIGHT 5
typedef struct {
  GRect box_rect;
  ComplicationDataSource source;
} ComplicationSlot;

extern ComplicationSlot s_complication_slots[NUM_SLOTS];

// --- Pebble complications ---
// One entry of the user's list as the phone last sent it: the plugin's shapes
// the face can show, in the font's glyphs and whole hundredths. The watch
// picks one to show (complication.c's fmt_plugin). A window's title
// (s_slot_label) overrides the entry's label.
#define PLUGIN_COUNT 5
// Room for a long text and multi-byte glyphs; the window cuts it short.
#define PLUGIN_TEXT_LEN 48
#define PLUGIN_UNIT_LEN 8
#define PLUGIN_LABEL_LEN 8
// A title as the settings page takes it, and a NUL.
#define SLOT_LABEL_LEN 24
#define PLUGIN_STATE_NONE -1
typedef struct {
  char text[PLUGIN_TEXT_LEN];
  char unit[PLUGIN_UNIT_LEN];
  char label[PLUGIN_LABEL_LEN];  // from the property's name
  int32_t value;                 // hundredths, valid with has_value
  int32_t time;                  // epoch seconds, 0 for none
  int32_t stamp;                 // when the watch last heard it, 0 for never
  int8_t state;                  // PLUGIN_STATE_NONE, 0 or 1
  bool has_value;
} PluginReading;
extern PluginReading s_plugin[PLUGIN_COUNT];
extern char s_slot_label[NUM_SLOTS][SLOT_LABEL_LEN];

// Which list entry (0-based) a source shows; -1 for every other source.
int plugin_index(ComplicationDataSource source);

// One of the four DateFormat bodies with the weekday attached per
// `dow_position`. `short_format` only matters for DATE_FORMAT_SHORT.
void format_date_string(int format, int short_format, int dow_position, struct tm* tick_time,
                        char* buffer, int buf_size);

// Always the year-less form, whatever DATE_FORMAT is set to — this is what the
// short date complication renders.
void format_short_date_string(int short_format, int dow_position, struct tm* tick_time,
                              char* buffer, int buf_size);

// Weekdays are always the 3-letter abbreviation strftime's %a produces.
#define DOW_LEN 3

// SETTINGS_DATE_FORMAT — the date body, examples for Thursday 31 Dec 1970.
typedef enum {
  DATE_FORMAT_DAY_MON = 0,  // 31 DEC
  DATE_FORMAT_ISO = 1,      // 1970-12-31
  DATE_FORMAT_DOS = 2,      // 31-12-1970
  DATE_FORMAT_TEXT = 3,     // DEC 31st, 1970
  DATE_FORMAT_SHORT = 4,    // the year-less short form
} DateFormat;

// SETTINGS_SHORT_DATE_FORMAT — the order of the year-less form.
typedef enum {
  SHORT_DATE_MONTH_DAY = 0,  // 12-31
  SHORT_DATE_DAY_MONTH = 1,  // 31-12
} ShortDateFormat;

// SETTINGS_DOW_POSITION — where the weekday goes, on every date the face draws.
typedef enum {
  DOW_BEFORE = 0,  // THU 1970-12-31
  DOW_AFTER = 1,   // 1970-12-31 THU
  DOW_HIDDEN = 2,  // 1970-12-31
} DowPosition;

// Where the weekday sits in a formatted date, or -1 when it is hidden — which
// is also the signal not to accent it.
int date_dow_offset(int dow_position, const char* formatted);
// `formatted` without its weekday and the space beside it, for slots too
// narrow to carry both.
void date_strip_dow(int dow_position, const char* formatted, char* out, int out_size);
int compute_beats(time_t utc);
// sin_lookup and cos_lookup, as fine above 45° as below.
int32_t sin_fine(int32_t angle);
int32_t cos_fine(int32_t angle);
int compute_solar_elevation(time_t utc, int latitude_centi, int longitude_centi);
// The sunrise and sunset around the solar noon nearest `near`.
SunTimes compute_sun_times(time_t near, int latitude_centi, int longitude_centi);
int iso_week_number(int year, int yday, int wday);
void to_upper_str(char* str);
