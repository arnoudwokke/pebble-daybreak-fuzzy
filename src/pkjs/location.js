'use strict';

// The watch works out the sun's place itself and needs only its own: the phone
// sends it on launch and every LOCATION_PERIOD_MS, whatever the windows show.
var LOCATION_PERIOD_MS = 30 * 60 * 1000;

// Just over one period, so every other send reuses the previous fix instead of
// depending on timing jitter.
var GEOLOCATION_MAX_AGE_MS = 31 * 60 * 1000;

// A coordinate as the watch's solar position needs it, in hundredths of a
// degree.
function coordinateCenti(value) { return Math.round(value * 100); }

function locationMessage(coords) {
  return {LATITUDE: coordinateCenti(coords.latitude), LONGITUDE: coordinateCenti(coords.longitude)};
}

module.exports = {
  LOCATION_PERIOD_MS : LOCATION_PERIOD_MS,
  GEOLOCATION_MAX_AGE_MS : GEOLOCATION_MAX_AGE_MS,
  coordinateCenti : coordinateCenti,
  locationMessage : locationMessage,
};
