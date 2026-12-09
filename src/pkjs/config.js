'use strict';

// The Clay settings page as code instead of duplicated JSON: one label map for
// the readings, offered by every window. Values are ComplicationDataSource ids:
// stable, persisted, never renumbered (the enum rules in AGENTS.md).

var OPTION_LABELS = {
  0: 'Empty',
  1: 'Battery',
  2: 'Bluetooth status',
  3: 'Quiet time',
  4: 'Short date',
  5: '.beat time',
  6: 'Steps',
  7: 'Sleep',
  8: 'Heart rate',
  9: 'Active minutes',
  10: 'Week number',
  11: 'Pebble complication 1',
  12: 'Pebble complication 2',
  13: 'Pebble complication 3',
  14: 'Pebble complication 4',
  15: 'Pebble complication 5',
};

// Every window offers every reading, in id order.
var SLOT_VALUES = Object.keys(OPTION_LABELS);

function optionsFor(values) {
  return values.map(function(value) { return {value: value, label: OPTION_LABELS[value]}; });
}

function select(messageKey, label, defaultValue, options) {
  return {
    type: 'select',
    messageKey: messageKey,
    label: label,
    defaultValue: defaultValue,
    options: options,
  };
}

// The theme setting's values (theme.h's THEME_SETTING_*).
var THEMES = [['1', 'Ink (black)'], ['2', 'Paper (white)']];

function labeledOptions(pairs) {
  return pairs.map(function(pair) { return {value: pair[0], label: pair[1]}; });
}

function slotSelect(messageKey, label, defaultValue, values) {
  return select(messageKey, label, defaultValue, optionsFor(values));
}

// A ring colour, 0xRRGGBB, shown as picked rather than through Clay's
// sunlight simulation, like the rest of the page.
function ringColor(messageKey, label, defaultValue) {
  return {
    type: 'color',
    messageKey: messageKey,
    label: label,
    defaultValue: defaultValue,
    sunlight: false,
  };
}

// The window's title on the face; empty keeps the reading's own. Hidden by
// index.js's customFn while the window is empty.
function slotTitle(messageKey) {
  return {
    type: 'input',
    messageKey: messageKey,
    label: 'Custom label',
    defaultValue: '',
    attributes: {maxlength: 21, placeholder: 'Default'},
  };
}

module.exports = [
  {
    type : 'section',
    items :
          [
            {
              type : 'heading',
              defaultValue : 'General',
            },
            select('SETTINGS_THEME', 'Theme', '1', labeledOptions(THEMES)),
            select(
                'SETTINGS_NIGHT_THEME', 'Night theme', '0',
                labeledOptions([['0', 'Off']].concat(THEMES))),
            select('SETTINGS_DATE_FORMAT', 'Date format', '0', labeledOptions([
                     ['0', '31 DEC'], ['1', '1970-12-31'], ['2', '31-12-1970'],
                     ['3', 'DEC 31st, 1970'], ['4', 'Short date']
                   ])),
            select(
                'SETTINGS_SHORT_DATE_FORMAT', 'Short date format', '1',
                labeledOptions([['1', '31-12'], ['0', '12-31']])),
            select('SETTINGS_DOW_POSITION', 'Day of week', '0', labeledOptions([
                     ['0', 'Before the date'], ['1', 'After the date'], ['2', 'Hidden']
                   ])),
          ],
  },
  // A black-and-white watch draws the ring in its own colours.
  {
    type : 'section',
    capabilities : ['COLOR'],
    items :
          [
            {
              type : 'heading',
              defaultValue : 'Ring',
            },
            ringColor('SETTINGS_RING_DAY', 'Day', 0x00AAFF),
            ringColor('SETTINGS_RING_NIGHT', 'Night', 0x0000AA),
            ringColor('SETTINGS_RING_SUNRISE', 'Sunrise', 0xFFAAAA),
            ringColor('SETTINGS_RING_SUNSET', 'Sunset', 0xFFAA00),
            ringColor('SETTINGS_RING_SUN', 'Sun', 0xFFFF00),
            ringColor('SETTINGS_RING_MOON', 'Moon', 0xFFFFFF),
          ],
  },
  {
    type : 'section',
    items :
          [
            {
              type : 'heading',
              defaultValue : 'Layout',
            },
            slotSelect('SLOT_1', 'Top left', '2', SLOT_VALUES),
            slotTitle('SLOT_1_LABEL'),
            slotSelect('SLOT_2', 'Top middle', '1', SLOT_VALUES),
            slotTitle('SLOT_2_LABEL'),
            slotSelect('SLOT_3', 'Top right', '3', SLOT_VALUES),
            slotTitle('SLOT_3_LABEL'),
            slotSelect('SLOT_4', 'Bottom left', '6', SLOT_VALUES),
            slotTitle('SLOT_4_LABEL'),
            slotSelect('SLOT_5', 'Bottom middle', '9', SLOT_VALUES),
            slotTitle('SLOT_5_LABEL'),
            slotSelect('SLOT_6', 'Bottom right', '7', SLOT_VALUES),
            slotTitle('SLOT_6_LABEL'),
          ],
  },
  {
    type : 'submit',
    defaultValue : 'Save',
  },
  // No messageKey here, on purpose: the button manipulator's value is the
  // button's innerHTML — a key would send the caption text to the watch.
  // index.js's customFn resets the form.
  {
    type : 'button',
    id : 'defaults',
    defaultValue : 'Defaults',
  },
  // No messageKey, like defaults; index.js's customFn wires the click to
  // close the page without a payload.
  {
    type : 'button',
    id : 'cancel',
    defaultValue : 'Cancel',
  },
];
