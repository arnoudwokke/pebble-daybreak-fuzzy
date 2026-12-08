'use strict';

// Pins for the generated settings page (src/pkjs/config.js): shapes, the
// curated per-slot value sets, and the shipped defaults.

const {test} = require('node:test');
const assert = require('node:assert/strict');
const config = require('../../src/pkjs/config.js');
const scrape = require('./contract-scrape.js');

function findItem(messageKey) {
  for (const section of config) {
    for (const item of section.items || []) {
      if (item.messageKey === messageKey) return item;
    }
  }
  return null;
}

test('config has two sections, inline save, submit, defaults, and quit in order', () => {
  assert.equal(config.length, 6);
  for (const i of [0, 1]) assert.equal(config[i].type, 'section');
  assert.equal(config[3].type, 'submit');
  for (const i of [2, 4, 5]) {
    assert.equal(config[i].type, 'button');
    assert.equal(config[i].messageKey, undefined);
  }
  assert.equal(config[0].items.length, 6);   // heading + five settings
  assert.equal(config[1].items.length, 13);  // heading + six slot selects, each with its title
});

test('every messageKey appears exactly once and every default is valid', () => {
  const seen = new Set();
  for (const section of config) {
    for (const item of section.items || []) {
      if (!item.messageKey) continue;
      assert.ok(!seen.has(item.messageKey), `duplicate ${item.messageKey}`);
      seen.add(item.messageKey);
      if (item.type === 'select' ||
          item.type === 'radiogroup') {  // toggles and the title inputs have no options
        assert.ok(
            item.options.some(o => o.value === item.defaultValue),
            `${item.messageKey} default ${item.defaultValue} not among its options`);
        for (const o of item.options) assert.ok(o.label && o.value);
      }
    }
  }
  assert.equal(seen.size, 17);
});

test('shipped defaults match the C-side boots', () => {
  // Compared against the scraped C boots (data.c's s_settings_* initializers
  // and slot sources) rather than a third hand-copied map here.
  for (const [key, def] of scrape.cBootDefaults()) {
    const item = findItem(key);
    const shipped =
        String(item?.type === 'toggle' ? Number(item.defaultValue) : item?.defaultValue);
    assert.equal(shipped, def, key);
  }
});

test('the slot curation sets are exactly the pinned ones', () => {
  const values = key => findItem(key).options.map(o => o.value);
  const plugins = ['39', '40', '41', '42', '43'];
  const single = ['20', '0', '9', '31', '22', '21', '1', '2', '6', '10', '33', ...plugins];
  for (const key of ['SLOT_1', 'SLOT_2', 'SLOT_3', 'SLOT_4', 'SLOT_5']) {
    assert.deepEqual(values(key), single);
  }
  assert.deepEqual(values('SLOT_6'), ['23', ...single]);
});

test('the theme radiogroup offers values 1-4 and 6, Norton first, Norton by default', () => {
  const theme = findItem('SETTINGS_THEME');
  assert.deepEqual(theme.options.map(o => String(o.value)).sort(), ['1', '2', '3', '4', '6']);
  assert.equal(String(theme.options[0].value), '2');
  assert.equal(theme.options[0].label, 'Norton (blue)');
  assert.equal(String(theme.defaultValue), '2');
});

test('the night theme select sits below Theme, off by default', () => {
  const night = findItem('SETTINGS_NIGHT_THEME');
  const theme = findItem('SETTINGS_THEME');
  assert.equal(night.type, 'select');
  assert.equal(night.description, undefined);
  assert.deepEqual(
      night.options.map(o => String(o.value)), ['0', ...theme.options.map(o => String(o.value))]);
  assert.equal(night.options[0].label, 'Off');
  assert.equal(String(night.defaultValue), '0');
  const general = config[0].items.map(item => item.messageKey);
  assert.equal(general.indexOf('SETTINGS_NIGHT_THEME'), general.indexOf('SETTINGS_THEME') + 1);
});

test('General carries the look and the date formats', () => {
  const general = config[0].items.map(item => item.messageKey).filter(Boolean);
  assert.deepEqual(general, [
    'SETTINGS_THEME', 'SETTINGS_NIGHT_THEME', 'SETTINGS_DATE_FORMAT', 'SETTINGS_SHORT_DATE_FORMAT',
    'SETTINGS_DOW_POSITION'
  ]);
});

test('every label in the master map is offered somewhere', () => {
  const offered = new Set();
  for (const key of ['SLOT_1', 'SLOT_2', 'SLOT_3', 'SLOT_4', 'SLOT_5', 'SLOT_6']) {
    for (const o of findItem(key).options) offered.add(o.value);
  }
  assert.equal(offered.size, 17);
});
