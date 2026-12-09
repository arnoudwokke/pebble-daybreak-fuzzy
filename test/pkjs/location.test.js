'use strict';

// Host tests for the phone-side location half (src/pkjs/location.js).

const {test} = require('node:test');
const assert = require('node:assert/strict');
const location = require('../../src/pkjs/location.js');

test('coordinates go to the watch in hundredths of a degree, west and south negative', () => {
  assert.equal(location.coordinateCenti(24.9384), 2494);
  assert.equal(location.coordinateCenti(-2.294351), -229);
  assert.equal(location.coordinateCenti(-73.9856), -7399);
  assert.equal(location.coordinateCenti(-179.999), -18000);
  assert.equal(location.coordinateCenti(180), 18000);
  assert.equal(location.coordinateCenti(60.1699), 6017);
  assert.equal(location.coordinateCenti(-33.8688), -3387);
  assert.equal(location.coordinateCenti(-90), -9000);
});

test('the location message carries both coordinates and nothing else', () => {
  assert.deepEqual(
      location.locationMessage({latitude: 52.3676, longitude: 4.9041, accuracy: 20}),
      {LATITUDE: 5237, LONGITUDE: 490});
});

test('a fix is reused for just over one sending period', () => {
  assert.equal(location.LOCATION_PERIOD_MS, 30 * 60 * 1000);
  assert.ok(location.GEOLOCATION_MAX_AGE_MS > location.LOCATION_PERIOD_MS);
  assert.ok(location.GEOLOCATION_MAX_AGE_MS < 2 * location.LOCATION_PERIOD_MS);
});
