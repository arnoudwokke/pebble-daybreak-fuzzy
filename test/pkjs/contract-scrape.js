'use strict';

// C-side (and config.js source-side) text scrapes shared by
// wire-contract.test.js and config.test.js. Kept out of a *.test.js file on
// purpose: `node --test` runs each of those, and requiring one test file from
// another would register its suite a second time. The idiom follows
// wire-contract.test.js: parse the sources as text so the tests pin the
// values the watch actually boots with, never a hand-copied map.

const assert = require('node:assert/strict');
const fs = require('fs');
const path = require('path');

function readRepoFile(rel) {
  return fs.readFileSync(path.join(__dirname, '..', '..', rel), 'utf8');
}

// theme.h's THEME_SETTING_* enum, name → value: the theme select's option
// values, which the watch maps to palettes in determine_theme.
function themeSettingValues() {
  const header = readRepoFile('src/c/theme.h');
  const values = new Map();
  for (const m of header.matchAll(/(THEME_SETTING_[A-Z]+)\s*=\s*(\d+)/g)) {
    assert.ok(!values.has(m[1]), `duplicate enum member ${m[1]}`);
    values.set(m[1], String(m[2]));
  }
  assert.ok(values.size > 0, 'THEME_SETTING_* enum not parsed — pattern drift?');
  return values;
}

// The s_settings_* initializers in data.c, keyed like Clay messageKeys
// (s_settings_theme → SETTINGS_THEME), as decimal strings.
function cBootSettings() {
  const src = readRepoFile('src/c/data.c');
  const boots = new Map();
  for (const m of src.matchAll(/int (s_settings_[a-z_]+)\s*=\s*(0x[0-9A-Fa-f]+|\d+)\s*;/g)) {
    boots.set(m[1].slice('s_'.length).toUpperCase(), String(Number(m[2])));
  }
  assert.equal(boots.size, 2, 's_settings_* initializers not parsed — pattern drift?');
  return boots;
}

// The messageKey → boot-default map the Clay shipped defaults must equal.
function cBootDefaults() { return cBootSettings(); }

module.exports = {
  readRepoFile,
  themeSettingValues,
  cBootDefaults,
};
