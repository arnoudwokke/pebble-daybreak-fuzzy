#include <pebble.h>
#include "messaging.h"
#include "data.h"
#include "main.h"

// Phone → watch: the settings page's values and the location land in data.c
// globals, persist, and redraw.

static void persist_write_int_if_changed(uint32_t key, int32_t value) {
  if (!persist_exists(key) || persist_read_int(key) != value) {
    persist_write_int(key, value);
  }
}

// Accepts whatever width the wire used, and the strings Clay sends.
// TUPLE_INT reads the signed members: a negative value keeps its sign at
// any width.
int tuple_get_int(Tuple* tuple) {
  if (!tuple) return 0;
  switch (tuple->type) {
    case TUPLE_INT:
      if (tuple->length == 1)
        return tuple->value->int8;
      else if (tuple->length == 2)
        return tuple->value->int16;
      else if (tuple->length == 4)
        return tuple->value->int32;
      return 0;
    case TUPLE_UINT:
      if (tuple->length == 1)
        return tuple->value->uint8;
      else if (tuple->length == 2)
        return tuple->value->uint16;
      else if (tuple->length == 4)
        return tuple->value->uint32;
      return 0;
    case TUPLE_CSTRING:
      return atoi(tuple->value->cstring);
    default:
      return 0;
  }
}

// One setting: its MESSAGE_KEY_* by address (taking the address of an extern
// is a compile-time constant, so the table stays static const even though the
// SDK bakes keys as extern variables), the PERSIST_KEY_* it persists under and
// the data.c global it lands in.
typedef struct {
  const uint32_t* message_key;
  uint32_t persist_key;
  int* target;
} MessageField;

// The settings Clay pushes. load_settings() restores from the same rows'
// persist keys, so the two halves of the settings format meet in one table.
static const MessageField s_settings_fields[] = {
    {&MESSAGE_KEY_SETTINGS_THEME, PERSIST_KEY_SETTINGS_THEME, &s_settings_theme},
    {&MESSAGE_KEY_SETTINGS_NIGHT_THEME, PERSIST_KEY_SETTINGS_NIGHT_THEME, &s_settings_night_theme},
};

// A torn or garbage wire int must not pass for data: a reading outside its
// field's range is "no reading".
static void sanitize_int(int* v, int sentinel, int lo, int hi) {
  if (*v < lo || *v > hi) *v = sentinel;
}

// East positive, hundredths of a degree.
static void sanitize_longitude(void) {
  sanitize_int(&s_longitude, LONGITUDE_NONE, -18000, 18000);
}

void load_longitude(void) {
  if (persist_exists(PERSIST_KEY_LONGITUDE)) {
    s_longitude = persist_read_int(PERSIST_KEY_LONGITUDE);
    sanitize_longitude();
  }
}

// North positive, hundredths of a degree.
static void sanitize_latitude(void) {
  sanitize_int(&s_latitude, LATITUDE_NONE, -9000, 9000);
}

void load_latitude(void) {
  if (persist_exists(PERSIST_KEY_LATITUDE)) {
    s_latitude = persist_read_int(PERSIST_KEY_LATITUDE);
    sanitize_latitude();
  }
}

void load_settings(void) {
  for (unsigned i = 0; i < sizeof(s_settings_fields) / sizeof(s_settings_fields[0]); i++) {
    if (persist_exists(s_settings_fields[i].persist_key)) {
      *s_settings_fields[i].target = persist_read_int(s_settings_fields[i].persist_key);
    }
  }
}

void inbox_received_callback(DictionaryIterator* iterator, void* context) {
  (void)context;
  Tuple* longitude_tuple = dict_find(iterator, MESSAGE_KEY_LONGITUDE);
  if (longitude_tuple) {
    s_longitude = tuple_get_int(longitude_tuple);
    sanitize_longitude();
    persist_write_int_if_changed(PERSIST_KEY_LONGITUDE, s_longitude);
  }
  Tuple* latitude_tuple = dict_find(iterator, MESSAGE_KEY_LATITUDE);
  if (latitude_tuple) {
    s_latitude = tuple_get_int(latitude_tuple);
    sanitize_latitude();
    persist_write_int_if_changed(PERSIST_KEY_LATITUDE, s_latitude);
  }

  // Settings: Clay sends strings; tuple_get_int() accepts those and ints.
  for (unsigned i = 0; i < sizeof(s_settings_fields) / sizeof(s_settings_fields[0]); i++) {
    Tuple* tuple = dict_find(iterator, *s_settings_fields[i].message_key);
    if (!tuple) continue;
    *s_settings_fields[i].target = tuple_get_int(tuple);
    persist_write_int_if_changed(s_settings_fields[i].persist_key, *s_settings_fields[i].target);
  }

  refresh_state();
}

void inbox_dropped_callback(AppMessageResult reason, void* context) {
  (void)context;
  APP_LOG(APP_LOG_LEVEL_ERROR, "Message dropped (%d)", (int)reason);
}
