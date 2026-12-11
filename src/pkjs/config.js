'use strict';

// The Clay settings page as code instead of duplicated JSON. The fuzzy face
// has no windows and no date: what is left is the theme and the ring.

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
