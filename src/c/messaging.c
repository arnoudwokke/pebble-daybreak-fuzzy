#include <pebble.h>
#include "messaging.h"
#include "data.h"
#include "complication.h"
#include "chime.h"
#include "main.h"
#include "crt.h"

// Phone → watch: the settings page's values, the location and the Pebble
// complications' readings land in data.c globals, persist, and redraw.

static void persist_write_int_if_changed(uint32_t key, int32_t value) {
  if (!persist_exists(key) || persist_read_int(key) != value) {
    persist_write_int(key, value);
  }
}

static void take_string(Tuple* tuple, char* buf, size_t len, uint32_t persist_key) {
  if (!tuple || tuple->type != TUPLE_CSTRING) return;
  char value[SLOT_LABEL_LEN];
  snprintf(value, len < sizeof(value) ? len : sizeof(value), "%s", tuple->value->cstring);
  if (strcmp(value, buf) == 0) return;
  strcpy(buf, value);
  persist_write_string(persist_key, buf);
}

static void load_string(uint32_t persist_key, char* buf, size_t len) {
  if (persist_exists(persist_key)) persist_read_string(persist_key, buf, len);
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

// One message-received reading: its MESSAGE_KEY_* by address (taking the
// address of an extern is a compile-time constant, so these tables stay
// static const even though the SDK bakes keys as extern variables), the
// PERSIST_KEY_* it persists under, the data.c global it lands in, and that
// global's no-data sentinel — declared here so the wire table and the
// formatters' fallback value meet on one row (settings have no sentinel;
// they carry 0).
typedef struct {
  const uint32_t* message_key;
  uint32_t persist_key;
  int* target;
  int sentinel;
} MessageField;

// The settings Clay pushes. load_settings() restores from the same rows'
// persist keys, so the two halves of the settings format meet in one table.
static const MessageField s_settings_fields[] = {
    {&MESSAGE_KEY_SETTINGS_THEME, PERSIST_KEY_SETTINGS_THEME, &s_settings_theme, 0},
    {&MESSAGE_KEY_SETTINGS_NIGHT_THEME, PERSIST_KEY_SETTINGS_NIGHT_THEME, &s_settings_night_theme,
     0},
    {&MESSAGE_KEY_SETTINGS_DATE_FORMAT, PERSIST_KEY_SETTINGS_DATE_FORMAT, &s_settings_date_format,
     0},
    {&MESSAGE_KEY_SETTINGS_SHORT_DATE_FORMAT, PERSIST_KEY_SETTINGS_SHORT_DATE,
     &s_settings_short_date_format, 0},
    {&MESSAGE_KEY_SETTINGS_DOW_POSITION, PERSIST_KEY_SETTINGS_DOW, &s_settings_dow_position, 0},
    {&MESSAGE_KEY_SETTINGS_CRT_ABERRATION, PERSIST_KEY_SETTINGS_CRT_ABERRATION,
     &s_settings_crt_aberration, 0},
    {&MESSAGE_KEY_SETTINGS_CRT_CURVATURE, PERSIST_KEY_SETTINGS_CRT_CURVATURE,
     &s_settings_crt_curvature, 0},
    {&MESSAGE_KEY_SETTINGS_CRT_DEGAUSS, PERSIST_KEY_SETTINGS_CRT_DEGAUSS, &s_settings_crt_degauss,
     0},
    {&MESSAGE_KEY_SETTINGS_DEGAUSS_VOLUME, PERSIST_KEY_SETTINGS_DEGAUSS_VOLUME,
     &s_settings_degauss_volume, 0},
    {&MESSAGE_KEY_SETTINGS_CHIME_VOLUME, PERSIST_KEY_SETTINGS_CHIME_VOLUME,
     &s_settings_chime_volume, 0},
};

// The slot persist keys are deliberately not sequential (SLOT_6 landed after
// the settings block), so the pairing is tabulated, not computed. Row i pairs
// SLOT_{i+1}'s keys; index is the slot (SLOT_IDX_*), target unused.
static const MessageField s_slot_keys[NUM_SLOTS] = {
    {&MESSAGE_KEY_SLOT_1, PERSIST_KEY_SLOT_1, NULL, 0},
    {&MESSAGE_KEY_SLOT_2, PERSIST_KEY_SLOT_2, NULL, 0},
    {&MESSAGE_KEY_SLOT_3, PERSIST_KEY_SLOT_3, NULL, 0},
    {&MESSAGE_KEY_SLOT_4, PERSIST_KEY_SLOT_4, NULL, 0},
    {&MESSAGE_KEY_SLOT_5, PERSIST_KEY_SLOT_5, NULL, 0},
    {&MESSAGE_KEY_SLOT_6, PERSIST_KEY_SLOT_6, NULL, 0},
};

static const MessageField s_slot_label_keys[NUM_SLOTS] = {
    {&MESSAGE_KEY_SLOT_1_LABEL, PERSIST_KEY_SLOT_1_LABEL, NULL, 0},
    {&MESSAGE_KEY_SLOT_2_LABEL, PERSIST_KEY_SLOT_2_LABEL, NULL, 0},
    {&MESSAGE_KEY_SLOT_3_LABEL, PERSIST_KEY_SLOT_3_LABEL, NULL, 0},
    {&MESSAGE_KEY_SLOT_4_LABEL, PERSIST_KEY_SLOT_4_LABEL, NULL, 0},
    {&MESSAGE_KEY_SLOT_5_LABEL, PERSIST_KEY_SLOT_5_LABEL, NULL, 0},
    {&MESSAGE_KEY_SLOT_6_LABEL, PERSIST_KEY_SLOT_6_LABEL, NULL, 0},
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

// Empties a reading but keeps its label: the window still names what it
// waits for.
static void plugin_clear(PluginReading* reading) {
  char label[PLUGIN_LABEL_LEN];
  memcpy(label, reading->label, sizeof(label));
  memset(reading, 0, sizeof(*reading));
  memcpy(reading->label, label, sizeof(label));
  reading->state = PLUGIN_STATE_NONE;
}

void plugin_expire(time_t now) {
  for (int n = 0; n < PLUGIN_COUNT; n++) {
    int32_t stamp = s_plugin[n].stamp;
    if (stamp <= 0 || stamp > now + STAMP_FUTURE_SLACK_S || now - stamp > PLUGIN_STALE_AGE_S) {
      plugin_clear(&s_plugin[n]);
    }
  }
}

bool plugin_refresh_due(time_t stamp, time_t now, time_t last_request) {
  time_t age = now - stamp;
  return stamp > 0 && age >= PLUGIN_REFRESH_AGE_S && age <= PLUGIN_STALE_AGE_S &&
         (last_request == 0 || now - last_request >= PLUGIN_REFRESH_GAP_S);
}

static time_t s_plugin_last_request;

void request_plugins_if_due(time_t now) {
  if (!s_connected) return;
  for (int n = 0; n < PLUGIN_COUNT; n++) {
    if (!any_slot_backed_by((ComplicationDataSource)(DATA_SOURCE_PLUGIN_1 + n)) ||
        !plugin_refresh_due(s_plugin[n].stamp, now, s_plugin_last_request)) {
      continue;
    }
    // A busy outbox leaves it for the next tick.
    DictionaryIterator* iter = NULL;
    if (app_message_outbox_begin(&iter) != APP_MSG_OK || iter == NULL) return;
    dict_write_uint8(iter, MESSAGE_KEY_PLUGIN_REQUEST, 1);
    if (app_message_outbox_send() != APP_MSG_OK) return;
    s_plugin_last_request = now;
    return;
  }
}

void plugin_label_from(const char* property, char* label, size_t len) {
  size_t i = 0;
  for (; property[i] && property[i] != '_' && i < PLUGIN_LABEL_CELLS && i + 1 < len; i++) {
    char c = property[i];
    label[i] = c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c;
  }
  label[i] = '\0';
}

static void copy_cstring(Tuple* tuple, char* buf, size_t len) {
  buf[0] = '\0';
  if (tuple && tuple->type == TUPLE_CSTRING) snprintf(buf, len, "%s", tuple->value->cstring);
}

// A message holds the whole reading: a shape it leaves out is one the plugin
// doesn't have.
static void plugin_take(DictionaryIterator* iterator, PluginReading* reading) {
  memset(reading, 0, sizeof(*reading));
  reading->state = PLUGIN_STATE_NONE;
  copy_cstring(dict_find(iterator, MESSAGE_KEY_PLUGIN_TEXT), reading->text, PLUGIN_TEXT_LEN);
  copy_cstring(dict_find(iterator, MESSAGE_KEY_PLUGIN_UNIT), reading->unit, PLUGIN_UNIT_LEN);
  char property[PLUGIN_LABEL_LEN];
  copy_cstring(dict_find(iterator, MESSAGE_KEY_PLUGIN_PROPERTY), property, sizeof(property));
  plugin_label_from(property, reading->label, PLUGIN_LABEL_LEN);

  Tuple* state = dict_find(iterator, MESSAGE_KEY_PLUGIN_STATE);
  if (state) reading->state = tuple_get_int(state) ? 1 : 0;
  Tuple* value = dict_find(iterator, MESSAGE_KEY_PLUGIN_VALUE);
  if (value) {
    reading->has_value = true;
    reading->value = tuple_get_int(value);
    Tuple* min = dict_find(iterator, MESSAGE_KEY_PLUGIN_MIN);
    Tuple* max = dict_find(iterator, MESSAGE_KEY_PLUGIN_MAX);
    if (min && max) {
      reading->min = tuple_get_int(min);
      reading->max = tuple_get_int(max);
      reading->has_range = reading->max > reading->min;
    }
  }
  Tuple* at = dict_find(iterator, MESSAGE_KEY_PLUGIN_TIME);
  if (at && tuple_get_int(at) > 0) reading->time = tuple_get_int(at);
  reading->stamp = (int32_t)time(NULL);
}

// An id with no registry row — from a newer build's settings or a torn wire
// int — is an empty window, not an unnameable one.
static ComplicationDataSource known_source(int id) {
  return complication_spec((ComplicationDataSource)id) ? (ComplicationDataSource)id
                                                       : DATA_SOURCE_EMPTY;
}

// The one CRT switch became three effects, and the sound and chime switches
// folded into their volumes. Old keys carry over once, into the new keys, and
// are deleted; a new key already stored wins.
static void migrate_legacy_settings(void) {
  if (persist_exists(PERSIST_KEY_LEGACY_CRT)) {
    if (!persist_exists(PERSIST_KEY_SETTINGS_CRT_ABERRATION) &&
        !persist_exists(PERSIST_KEY_SETTINGS_CRT_CURVATURE) &&
        !persist_exists(PERSIST_KEY_SETTINGS_CRT_DEGAUSS)) {
      int on = persist_read_int(PERSIST_KEY_LEGACY_CRT) ? 1 : 0;
      persist_write_int(PERSIST_KEY_SETTINGS_CRT_ABERRATION, on);
      persist_write_int(PERSIST_KEY_SETTINGS_CRT_CURVATURE, on);
      persist_write_int(PERSIST_KEY_SETTINGS_CRT_DEGAUSS, on);
    }
    persist_delete(PERSIST_KEY_LEGACY_CRT);
  }
  if (persist_exists(PERSIST_KEY_LEGACY_CRT_SOUND)) {
    // The strike used to play at a fixed 90; sound-on lands on the new default.
    if (!persist_exists(PERSIST_KEY_SETTINGS_DEGAUSS_VOLUME)) {
      persist_write_int(PERSIST_KEY_SETTINGS_DEGAUSS_VOLUME,
                        persist_read_int(PERSIST_KEY_LEGACY_CRT_SOUND) ? 10 : 0);
    }
    persist_delete(PERSIST_KEY_LEGACY_CRT_SOUND);
  }
  if (persist_exists(PERSIST_KEY_LEGACY_HOURLY_CHIME)) {
    // Off silences the stored volume; on leaves it as chosen.
    if (!persist_read_int(PERSIST_KEY_LEGACY_HOURLY_CHIME)) {
      persist_write_int(PERSIST_KEY_SETTINGS_CHIME_VOLUME, 0);
    }
    persist_delete(PERSIST_KEY_LEGACY_HOURLY_CHIME);
  }
}

void load_settings(void) {
  migrate_legacy_settings();
  for (unsigned i = 0; i < sizeof(s_settings_fields) / sizeof(s_settings_fields[0]); i++) {
    if (persist_exists(s_settings_fields[i].persist_key)) {
      *s_settings_fields[i].target = persist_read_int(s_settings_fields[i].persist_key);
    }
  }
  for (unsigned i = 0; i < sizeof(s_slot_keys) / sizeof(s_slot_keys[0]); i++) {
    if (persist_exists(s_slot_keys[i].persist_key)) {
      s_complication_slots[i].source = known_source(persist_read_int(s_slot_keys[i].persist_key));
    }
    load_string(s_slot_label_keys[i].persist_key, s_slot_label[i], SLOT_LABEL_LEN);
  }
  // A record of another size is from another layout: no reading.
  for (int n = 0; n < PLUGIN_COUNT; n++) {
    PluginReading* reading = &s_plugin[n];
    if (persist_get_size(PERSIST_KEY_PLUGIN_1 + n) == (int)sizeof(*reading)) {
      persist_read_data(PERSIST_KEY_PLUGIN_1 + n, reading, sizeof(*reading));
      reading->text[PLUGIN_TEXT_LEN - 1] = '\0';
      reading->unit[PLUGIN_UNIT_LEN - 1] = '\0';
      reading->label[PLUGIN_LABEL_LEN - 1] = '\0';
    }
  }
  plugin_expire(time(NULL));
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
    int old = *s_settings_fields[i].target;
    *s_settings_fields[i].target = tuple_get_int(tuple);
    // The CRT effects are baked into the scene cache, so a toggle drops it and
    // repaints. The sound volume is read at the next strike.
    if ((s_settings_fields[i].target == &s_settings_crt_aberration ||
         s_settings_fields[i].target == &s_settings_crt_curvature ||
         s_settings_fields[i].target == &s_settings_crt_degauss) &&
        *s_settings_fields[i].target != old) {
      crt_apply_setting_change();
    }
    persist_write_int_if_changed(s_settings_fields[i].persist_key, *s_settings_fields[i].target);
  }

  for (int i = 0; i < NUM_SLOTS; i++) {
    take_string(dict_find(iterator, *s_slot_label_keys[i].message_key), s_slot_label[i],
                SLOT_LABEL_LEN, s_slot_label_keys[i].persist_key);
  }

  Tuple* plugin_tuple = dict_find(iterator, MESSAGE_KEY_PLUGIN_INDEX);
  int n = plugin_tuple ? tuple_get_int(plugin_tuple) : -1;
  if (n >= 0 && n < PLUGIN_COUNT) {
    plugin_take(iterator, &s_plugin[n]);
    persist_write_data(PERSIST_KEY_PLUGIN_1 + n, &s_plugin[n], sizeof(s_plugin[n]));
  }

  // Action key: the settings page's test button. An action, not a setting —
  // no persist key, no s_settings_* global. Deliberately bypasses
  // speaker_is_muted(): the user asked for the beep explicitly, a silent test
  // reads as broken. After the settings walk so the volume shipped in the same
  // dict (the button submits the whole form) is already applied.
  Tuple* test_tuple = dict_find(iterator, MESSAGE_KEY_CHIME_TEST);
  if (test_tuple && tuple_get_int(test_tuple)) {
    chime_play();
  }

  for (unsigned i = 0; i < sizeof(s_slot_keys) / sizeof(s_slot_keys[0]); i++) {
    Tuple* tuple = dict_find(iterator, *s_slot_keys[i].message_key);
    if (!tuple) continue;
    ComplicationDataSource source = known_source(tuple_get_int(tuple));
    s_complication_slots[i].source = source;
    persist_write_int_if_changed(s_slot_keys[i].persist_key, s_complication_slots[i].source);
  }

  refresh_subscriptions();

  refresh_state();
}

void inbox_dropped_callback(AppMessageResult reason, void* context) {
  (void)context;
  APP_LOG(APP_LOG_LEVEL_ERROR, "Message dropped (%d)", (int)reason);
}
