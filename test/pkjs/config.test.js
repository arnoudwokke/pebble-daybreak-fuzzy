'use strict';

// Pins for the generated settings page (src/pkjs/config.js): its shape and
// the shipped defaults.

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

test('config has two sections, submit, defaults, and cancel in order', () => {
  assert.equal(config.length, 5);
  for (const i of [0, 1]) assert.equal(config[i].type, 'section');
  assert.equal(config[0].capabilities, undefined);
  assert.equal(config[2].type, 'submit');
  for (const i of [3, 4]) {
    assert.equal(config[i].type, 'button');
    assert.equal(config[i].messageKey, undefined);
  }
  assert.equal(config[0].items.length, 3);  // heading + theme and night theme
  assert.equal(config[1].items.length, 7);  // heading + six ring colours
  assert.deepEqual(config[1].capabilities, ['COLOR']);
});

test('every messageKey appears exactly once and every default is valid', () => {
  const seen = new Set();
  for (const section of config) {
    for (const item of section.items || []) {
      if (!item.messageKey) continue;
      assert.ok(!seen.has(item.messageKey), `duplicate ${item.messageKey}`);
      seen.add(item.messageKey);
      if (item.type === 'select') {
        assert.ok(
            item.options.some(o => o.value === item.defaultValue),
            `${item.messageKey} default ${item.defaultValue} not among its options`);
        for (const o of item.options) assert.ok(o.label && o.value);
      }
    }
  }
  assert.equal(seen.size, 8);
});

test('shipped defaults match the C-side boots', () => {
  // Compared against the scraped C boots (data.c's s_settings_* initializers
  // and slot sources) rather than a third hand-copied map here. The page
  // leaves the windows and the date out; the watch keeps their boots.
  for (const [key, def] of scrape.cBootDefaults()) {
    const item = findItem(key);
    if (!item) continue;
    const shipped = String(item.type === 'toggle' ? Number(item.defaultValue) : item.defaultValue);
    assert.equal(shipped, def, key);
  }
});

test('no window and no date setting is offered', () => {
  for (const key
           of ['SLOT_1', 'SLOT_6', 'SLOT_1_LABEL', 'SETTINGS_DATE_FORMAT',
               'SETTINGS_SHORT_DATE_FORMAT', 'SETTINGS_DOW_POSITION']) {
    assert.equal(findItem(key), null, key);
  }
});

test('the theme select offers Ink and Paper, Ink first and by default', () => {
  const theme = findItem('SETTINGS_THEME');
  assert.deepEqual(theme.options.map(o => String(o.value)), ['1', '2']);
  assert.equal(theme.options[0].label, 'Ink (black)');
  assert.equal(String(theme.defaultValue), '1');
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

test('General carries only the look', () => {
  const general = config[0].items.map(item => item.messageKey).filter(Boolean);
  assert.deepEqual(general, ['SETTINGS_THEME', 'SETTINGS_NIGHT_THEME']);
});
