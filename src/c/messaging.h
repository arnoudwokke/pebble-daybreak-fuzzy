#pragma once
#include <pebble.h>

// Persistent storage keys, hand-assigned and independent of the
// auto-generated MESSAGE_KEY_* ids, so reordering the `messageKeys` array in
// package.json can never scramble saved data. They are an on-disk format:
// never reuse or renumber one. Retired with Daybreak's windows, date and ring
// colours: 3 to 5, 20 to 25, 30 to 35, 40 to 44 and 50 to 55.
#define PERSIST_KEY_SETTINGS_THEME 1
#define PERSIST_KEY_SETTINGS_NIGHT_THEME 2
#define PERSIST_KEY_LATITUDE 10
#define PERSIST_KEY_LONGITUDE 11

// The settings page sends two settings, the phone the location: a few dozen
// bytes. The watch sends nothing.
#define APP_MESSAGE_INBOX_SIZE 256
#define APP_MESSAGE_OUTBOX_SIZE 64

void load_settings(void);
void load_longitude(void);
void load_latitude(void);

int tuple_get_int(Tuple* tuple);
void inbox_received_callback(DictionaryIterator* iterator, void* context);
void inbox_dropped_callback(AppMessageResult reason, void* context);
