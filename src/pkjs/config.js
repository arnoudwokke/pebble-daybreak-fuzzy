'use strict';

// The Clay settings page as code instead of duplicated JSON: one label map per
// complication, one values array per slot group. Values are
// ComplicationDataSource ids: stable, persisted, never renumbered (the enum
// rules in AGENTS.md).

var OPTION_LABELS = {
  20: 'Empty',
  0: 'Battery',
  22: 'Short date',
  21: '.beat time',
  1: 'Steps',
  2: 'Sleep',
  6: 'Heart rate',
  10: 'Active minutes',
  9: 'Bluetooth status',
  31: 'Quiet time',
  33: 'Week number',
  39: 'Pebble complication 1',
  40: 'Pebble complication 2',
  41: 'Pebble complication 3',
  42: 'Pebble complication 4',
  43: 'Pebble complication 5',
};

var PLUGIN_VALUES = ['39', '40', '41', '42', '43'];

// Every window offers the same single readings.
var SLOT_VALUES =
    ['20', '0', '9', '31', '22', '21', '1', '2', '6', '10', '33'].concat(PLUGIN_VALUES);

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

function labeledOptions(pairs) {
  return pairs.map(function(pair) { return {value: pair[0], label: pair[1]}; });
}

function slotSelect(messageKey, label, defaultValue, values) {
  return select(messageKey, label, defaultValue, optionsFor(values));
}

// The window's title on the face; empty keeps the entry's own. Shown by
// index.js's customFn only while the window holds a Pebble complication.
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
            select(
                'SETTINGS_THEME', 'Theme', '3',
                labeledOptions([['3', 'Ink (black)'], ['7', 'Paper (white)']])),
            select(
                'SETTINGS_NIGHT_THEME', 'Night theme', '0',
                labeledOptions([['0', 'Off'], ['3', 'Ink (black)'], ['7', 'Paper (white)']])),
            select('SETTINGS_DATE_FORMAT', 'Date format', '4', labeledOptions([
                     ['4', '31 DEC'], ['0', '1970-12-31'], ['1', '31-12-1970'],
                     ['2', 'DEC 31st, 1970'], ['3', 'Short date']
                   ])),
            select(
                'SETTINGS_SHORT_DATE_FORMAT', 'Short date format', '0',
                labeledOptions([['0', '12-31'], ['1', '31-12']])),
            select('SETTINGS_DOW_POSITION', 'Day of week', '0', labeledOptions([
                     ['0', 'Before the date'], ['1', 'After the date'], ['2', 'Hidden']
                   ])),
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
            slotSelect('SLOT_1', 'Top left', '9', SLOT_VALUES),
            slotTitle('SLOT_1_LABEL'),
            slotSelect('SLOT_6', 'Top middle', '0', SLOT_VALUES),
            slotTitle('SLOT_6_LABEL'),
            slotSelect('SLOT_2', 'Top right', '31', SLOT_VALUES),
            slotTitle('SLOT_2_LABEL'),
            slotSelect('SLOT_3', 'Bottom left', '1', SLOT_VALUES),
            slotTitle('SLOT_3_LABEL'),
            slotSelect('SLOT_4', 'Bottom middle', '6', SLOT_VALUES),
            slotTitle('SLOT_4_LABEL'),
            slotSelect('SLOT_5', 'Bottom right', '2', SLOT_VALUES),
            slotTitle('SLOT_5_LABEL'),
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
