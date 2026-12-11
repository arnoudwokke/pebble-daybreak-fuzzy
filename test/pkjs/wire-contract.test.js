'use strict';

// The wire contract across the language boundary: package.json's messageKeys list the keys
// both halves speak, and messaging.c's tables pair them with their persist keys. These tests
// parse the C side as text and demand equality, so a one-sided rename fails here instead of on
// the wrist. The same scrape idiom pins the Clay shipped defaults against the C boots.

const {test} = require('node:test');
const assert = require('node:assert/strict');

const config = require('../../src/pkjs/config.js');
const scrape = require('./contract-scrape.js');

const readRepoFile = scrape.readRepoFile;

// The rows of a MessageField table: {&MESSAGE_KEY_<NAME>, PERSIST_KEY_<NAME>,
// &target}.
// Scoped to one table so identically-shaped rows elsewhere don't pollute it.
function parseCMessageRows(messagingC, arrayName) {
  const tableRe = new RegExp(arrayName + '\\[[^\\]]*\\]\\s*=\\s*\\{');
  const tableMatch = tableRe.exec(messagingC);
  assert.ok(tableMatch, `${arrayName} table not found in messaging.c`);
  const start = tableMatch.index;
  const table = messagingC.slice(start, messagingC.indexOf('};', start));
  const rowRe = /\{&MESSAGE_KEY_([A-Z0-9_]+),\s*(PERSIST_KEY_[A-Z0-9_]+),\s*&[A-Za-z0-9_.]+\s*\}/g;
  const rows = new Map();
  let m;
  while ((m = rowRe.exec(table)) !== null) {
    assert.ok(!rows.has(m[1]), `duplicate C row for ${m[1]}`);
    rows.set(m[1], {persist: m[2]});
  }
  assert.ok(rows.size > 0, `${arrayName}: row regex matched nothing — pattern drift?`);
  return rows;
}

// The message → persist pairing IS the on-disk format: a swapped PERSIST_KEY
// passes both per-side suites and corrupts the settings across versions. Written
// out, not derived.
const EXPECTED_PERSIST = new Map([
  ['SETTINGS_THEME', 'PERSIST_KEY_SETTINGS_THEME'],
  ['SETTINGS_NIGHT_THEME', 'PERSIST_KEY_SETTINGS_NIGHT_THEME'],
]);

const messagingC = readRepoFile('src/c/messaging.c');

test('every settings row persists under exactly the pinned key', () => {
  const all = parseCMessageRows(messagingC, 's_settings_fields');
  const actual = new Map([...all].map(([key, row]) => [key, row.persist]));
  assert.deepEqual(actual, EXPECTED_PERSIST);
});

test('the longitude rides its own message key and persists', () => {
  assert.ok(messagingC.includes('MESSAGE_KEY_LONGITUDE'), 'messaging.c never reads LONGITUDE');
  assert.ok(messagingC.includes('PERSIST_KEY_LONGITUDE'), 'messaging.c never persists it');
  assert.ok(JSON.parse(readRepoFile('package.json')).pebble.messageKeys.includes('LONGITUDE'));
  assert.match(readRepoFile('src/c/messaging.h'), /^#define PERSIST_KEY_LONGITUDE 11$/m);
});

test('the latitude rides its own message key and persists', () => {
  assert.ok(messagingC.includes('MESSAGE_KEY_LATITUDE'), 'messaging.c never reads LATITUDE');
  assert.ok(messagingC.includes('PERSIST_KEY_LATITUDE'), 'messaging.c never persists it');
  assert.ok(JSON.parse(readRepoFile('package.json')).pebble.messageKeys.includes('LATITUDE'));
  assert.match(readRepoFile('src/c/messaging.h'), /^#define PERSIST_KEY_LATITUDE 10$/m);
});

test('persist values are unique and every pinned key is defined', () => {
  const header = readRepoFile('src/c/messaging.h');
  const defs = new Map();
  for (const m of header.matchAll(/^#define (PERSIST_KEY_[A-Z0-9_]+) (\d+)$/gm)) {
    assert.ok(!defs.has(m[1]), `duplicate define of ${m[1]}`);
    defs.set(m[1], Number(m[2]));
  }
  const values = [...defs.values()];
  assert.equal(new Set(values).size, values.length, 'PERSIST_KEY values must never collide');
  for (const name of EXPECTED_PERSIST.values()) {
    assert.ok(defs.has(name), `${name} is pinned but never defined`);
  }
});

test('package.json messageKeys are exactly the keys messaging.c speaks', () => {
  const pkg = JSON.parse(readRepoFile('package.json'));
  const declared = pkg.pebble.messageKeys;
  assert.equal(new Set(declared).size, declared.length, 'duplicate messageKeys entries');
  const referenced = new Set([...messagingC.matchAll(/MESSAGE_KEY_([A-Z0-9_]+)/g)].map(m => m[1]));

  const undeclared = [...referenced].filter(k => !declared.includes(k));
  const unreferenced = declared.filter(k => !referenced.has(k));
  assert.deepEqual(undeclared, [], 'keys used in messaging.c but absent from messageKeys');
  assert.deepEqual(unreferenced, [], 'messageKeys entries messaging.c never references');
});

// The settings option groups' value↔label pairs are a hand-written
// semantic join: a swapped pair passes every other test while users get the
// wrong theme, so the pairs are pinned here verbatim. The theme select's values are checked against
// theme.h's THEME_SETTING_* enum below; which palette each id names stays hand-maintained.
const EXPECTED_SETTINGS_OPTIONS = {
  SETTINGS_THEME: [
    ['1', 'Ink (black)'],
    ['2', 'Paper (white)'],
  ],
  SETTINGS_NIGHT_THEME: [
    ['0', 'Off'],
    ['1', 'Ink (black)'],
    ['2', 'Paper (white)'],
  ],
};

test('every settings select offers exactly the pinned value ↔ label pairs', () => {
  const actual = {};
  for (const section of config) {
    for (const item of section.items || []) {
      if (item.type === 'select' && /^SETTINGS_/.test(item.messageKey)) {
        assert.ok(!actual[item.messageKey], `duplicate option group for ${item.messageKey}`);
        actual[item.messageKey] = item.options.map(o => [String(o.value), o.label]);
      }
    }
  }
  assert.deepEqual(
      Object.keys(actual).sort(), Object.keys(EXPECTED_SETTINGS_OPTIONS).sort(),
      'the settings option groups drifted');
  for (const [key, expected] of Object.entries(EXPECTED_SETTINGS_OPTIONS)) {
    assert.deepEqual(actual[key], expected, `option pair drift in ${key}`);
  }
});

function findThemeValues() {
  for (const section of config) {
    for (const item of section.items || []) {
      if (item.messageKey === 'SETTINGS_THEME') return item.options.map(o => String(o.value));
    }
  }
  assert.fail('SETTINGS_THEME option group missing');
}

test('the theme select\'s values are exactly the THEME_SETTING_* enum values', () => {
  const offered = findThemeValues();
  assert.deepEqual([...offered].sort(), [...scrape.themeSettingValues().values()].sort());
});

test('the night theme select offers Off plus exactly the theme values', () => {
  const night = EXPECTED_SETTINGS_OPTIONS.SETTINGS_NIGHT_THEME.map(([v]) => v);
  assert.equal(night[0], '0');
  assert.deepEqual(night.slice(1).sort(), [...scrape.themeSettingValues().values()].sort());
});

test('the C boot defaults equal the Clay shipped defaults', () => {
  const boots = scrape.cBootDefaults();  // the scraper asserts its own coverage
  const shipped = new Map();
  for (const section of config) {
    for (const item of section.items || []) {
      if (item.messageKey)
        shipped.set(
            item.messageKey,
            String(item.type === 'toggle' ? +item.defaultValue : item.defaultValue));
    }
  }
  for (const key of shipped.keys()) assert.ok(boots.has(key), key);
  for (const [key, value] of shipped) assert.equal(value, boots.get(key), key);
});
