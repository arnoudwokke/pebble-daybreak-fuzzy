#pragma once
#include <pebble.h>

// Persistent storage keys, hand-assigned and independent of the
// auto-generated MESSAGE_KEY_* ids, so reordering the `messageKeys` array in
// package.json can never scramble saved data. They are an on-disk format:
// never reuse or renumber one.
#define PERSIST_KEY_SETTINGS_THEME 1
#define PERSIST_KEY_SETTINGS_NIGHT_THEME 2
#define PERSIST_KEY_SETTINGS_DATE_FORMAT 3
#define PERSIST_KEY_SETTINGS_SHORT_DATE_FORMAT 4
#define PERSIST_KEY_SETTINGS_DOW_POSITION 5
#define PERSIST_KEY_LATITUDE 10
#define PERSIST_KEY_LONGITUDE 11
// Each window's source, SLOT_1 to SLOT_6.
#define PERSIST_KEY_SLOT_1 20
#define PERSIST_KEY_SLOT_2 21
#define PERSIST_KEY_SLOT_3 22
#define PERSIST_KEY_SLOT_4 23
#define PERSIST_KEY_SLOT_5 24
#define PERSIST_KEY_SLOT_6 25
// Each window's label.
#define PERSIST_KEY_SLOT_1_LABEL 30
#define PERSIST_KEY_SLOT_2_LABEL 31
#define PERSIST_KEY_SLOT_3_LABEL 32
#define PERSIST_KEY_SLOT_4_LABEL 33
#define PERSIST_KEY_SLOT_5_LABEL 34
#define PERSIST_KEY_SLOT_6_LABEL 35
// Each Pebble complication's last reading (a PluginReading), list entry 1 to 5.
#define PERSIST_KEY_PLUGIN_1 40
#define PERSIST_KEY_PLUGIN_2 41
#define PERSIST_KEY_PLUGIN_3 42
#define PERSIST_KEY_PLUGIN_4 43
#define PERSIST_KEY_PLUGIN_5 44
// The ring's colours.
#define PERSIST_KEY_SETTINGS_RING_DAY 50
#define PERSIST_KEY_SETTINGS_RING_NIGHT 51
#define PERSIST_KEY_SETTINGS_RING_SUNRISE 52
#define PERSIST_KEY_SETTINGS_RING_SUNSET 53
#define PERSIST_KEY_SETTINGS_RING_SUN 54
#define PERSIST_KEY_SETTINGS_RING_MOON 55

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

// The settings page sends every setting in one message: about 350 bytes,
// and up to 750 when every window label takes 21 four-byte characters.
#define APP_MESSAGE_INBOX_SIZE 1024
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
