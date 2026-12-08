#pragma once
#include <pebble.h>

// Persistent storage keys. These are hand-assigned and deliberately
// independent of the auto-generated MESSAGE_KEY_* ids, so reordering the
// `messageKeys` array in package.json can never scramble saved data. Treat
// these numbers as a stable on-disk format: never reuse or renumber them.
// 1000-1009 and 1021-1032 are retired (the built-in weather, which Daybreak
// dropped) — never reused.
#define PERSIST_KEY_SETTINGS_THEME 1010
// 1011 is retired (SETTINGS_UNITS) — never reused.
#define PERSIST_KEY_SETTINGS_DATE_FORMAT 1012
#define PERSIST_KEY_SLOT_1 1013
#define PERSIST_KEY_SLOT_2 1014
#define PERSIST_KEY_SLOT_3 1015
#define PERSIST_KEY_SLOT_4 1016
#define PERSIST_KEY_SLOT_5 1017
#define PERSIST_KEY_SETTINGS_SHORT_DATE 1018
#define PERSIST_KEY_SLOT_6 1019
// 1029 is retired (SETTINGS_DISCONNECT_VIBE) — the OS owns phone-disconnect
// vibration now; written to some watches already, never reused.
#define PERSIST_KEY_SETTINGS_DOW 1020
// 1033 is retired (SETTINGS_WEATHER_WINDOW) — never reused.
// 1034-1036 are retired (CRT, CRT_SOUND, HOURLY_CHIME) — written to some
// watches already, never reused. load_settings() reads them once to migrate
// into the keys below, then deletes them.
#define PERSIST_KEY_LEGACY_CRT 1034
#define PERSIST_KEY_LEGACY_CRT_SOUND 1035
#define PERSIST_KEY_LEGACY_HOURLY_CHIME 1036
#define PERSIST_KEY_SETTINGS_CHIME_VOLUME 1037
#define PERSIST_KEY_LONGITUDE 1038
#define PERSIST_KEY_LATITUDE 1039
#define PERSIST_KEY_SETTINGS_CRT_ABERRATION 1040
#define PERSIST_KEY_SETTINGS_CRT_CURVATURE 1041
#define PERSIST_KEY_SETTINGS_CRT_DEGAUSS 1042
#define PERSIST_KEY_SETTINGS_DEGAUSS_VOLUME 1043
#define PERSIST_KEY_SETTINGS_NIGHT_THEME 1044
// Pebble complications: each list entry's last reading (a PluginReading), and
// each window's title.
#define PERSIST_KEY_PLUGIN_1 1045
#define PERSIST_KEY_PLUGIN_2 1046
#define PERSIST_KEY_PLUGIN_3 1047
#define PERSIST_KEY_PLUGIN_4 1048
#define PERSIST_KEY_PLUGIN_5 1049
#define PERSIST_KEY_SLOT_1_LABEL 1050
#define PERSIST_KEY_SLOT_2_LABEL 1051
#define PERSIST_KEY_SLOT_3_LABEL 1052
#define PERSIST_KEY_SLOT_4_LABEL 1053
#define PERSIST_KEY_SLOT_5_LABEL 1054
#define PERSIST_KEY_SLOT_6_LABEL 1055

// A Pebble complication's reading unheard for this long reads as no data. The
// phone resends held readings well within it.
#define PLUGIN_STALE_AGE_S (2 * 60 * 60)
// The phone's resend runs on its own timers, which a sleeping phone can hold
// back. Past this age the watch asks for a fresh reading itself, every
// PLUGIN_REFRESH_GAP_S, so a reply can land before PLUGIN_STALE_AGE_S.
#define PLUGIN_REFRESH_AGE_S (105 * 60)
#define PLUGIN_REFRESH_GAP_S (10 * 60)
// How far ahead of the watch clock a reading's stamp may claim to be.
#define STAMP_FUTURE_SLACK_S 60

// The settings page sends every setting in one message, the six window
// titles included: about 380 bytes at most.
#define APP_MESSAGE_INBOX_SIZE 512
// The Pebble complication request: a dictionary count byte plus one uint8
// tuple of 7 header + 1 value bytes = 9 bytes.
#define APP_MESSAGE_OUTBOX_SIZE 64

void load_settings(void);
void load_longitude(void);
void load_latitude(void);

// Drops the Pebble complication readings older than PLUGIN_STALE_AGE_S.
void plugin_expire(time_t now);
// Whether a reading stamped `stamp` is due a refresh request (`last_request`
// 0 = none yet).
bool plugin_refresh_due(time_t stamp, time_t now, time_t last_request);
// Asks the phone for fresh readings when a shown one is due.
void request_plugins_if_due(time_t now);
// An entry's default title: its property's first word, PLUGIN_LABEL_CELLS
// letters, in capitals ("battery_level" gives BATT).
#define PLUGIN_LABEL_CELLS 4
void plugin_label_from(const char* property, char* label, size_t len);

int tuple_get_int(Tuple* tuple);
void inbox_received_callback(DictionaryIterator* iterator, void* context);
void inbox_dropped_callback(AppMessageResult reason, void* context);
