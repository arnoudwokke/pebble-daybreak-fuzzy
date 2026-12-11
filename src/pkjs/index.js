var Clay = require('@rebble/clay');
var clayConfig = require('./config.js');
var geo = require('./location.js');
var skin = require('./skin.js');

// Injected into the config page via toString (self-contained bodies only;
// `this` is the in-page ClayConfig): apply the skin, keep the page palette on
// the selected theme, add the header and the bottom bar, and wire the buttons.
function customFn() {
  var clayConfig = this;
  var style = document.createElement('style');
  style.textContent = clayConfig.meta.userData.css;
  // Last in the document, after Clay's own styles: on Android the Pebble app
  // can add a <head> of its own before the page's, and document.head is then
  // that one, so a sheet appended there loses to Clay's.
  document.body.appendChild(style);
  clayConfig.on(clayConfig.EVENTS.AFTER_BUILD, function() {
    var theme = clayConfig.getItemByMessageKey('SETTINGS_THEME');
    function syncTheme() { document.body.dataset.theme = theme.get(); }
    theme.on('change', syncTheme);
    syncTheme();
    var form = document.getElementById('main-form');
    var head = document.createElement('header');
    head.className = 'db-head';
    head.innerHTML = '<h1>Daybreak Fuzzy<small>Watchface settings</small></h1>';
    document.body.insertBefore(head, form);
    var bar = document.createElement('div');
    bar.className = 'db-bar';
    ['cancel', 'defaults'].forEach(function(
        id) { bar.appendChild(clayConfig.getItemById(id).$element[0]); });
    bar.appendChild(form.querySelector('.component-submit'));
    form.appendChild(bar);
    clayConfig.getItemById('defaults').on('click', function() {
      clayConfig.getAllItems().forEach(function(item) {
        if (!item.messageKey) return;
        if (item.config.defaultValue !== undefined) item.set(item.config.defaultValue);
      });
    });
    clayConfig.getItemById('cancel').on('click', function() { location.href = window.returnTo; });
  });
}

new Clay(clayConfig, customFn, {
  userData: {css: skin},
});

var LOCATION_SEND_MAX_RETRIES = 2;
var LOCATION_SEND_RETRY_DELAY_MS = 5 * 1000;

function sendLocationMessage(message, attempt) {
  Pebble.sendAppMessage(
      message, function() {},
      function(e) {
        if (attempt < LOCATION_SEND_MAX_RETRIES) {
          setTimeout(
              function() { sendLocationMessage(message, attempt + 1); },
              LOCATION_SEND_RETRY_DELAY_MS);
          return;
        }
        console.log('Error sending the location: ' + JSON.stringify(e));
      });
}

function sendLocation() {
  navigator.geolocation.getCurrentPosition(
      function(position) { sendLocationMessage(geo.locationMessage(position.coords), 0); },
      function(err) { console.log('Geolocation failed: ' + (err && err.message)); },
      {timeout: 15000, maximumAge: geo.GEOLOCATION_MAX_AGE_MS});
}

Pebble.addEventListener('ready', function() {
  console.log('PebbleKit JS ready!');
  sendLocation();
  setInterval(sendLocation, geo.LOCATION_PERIOD_MS);
});
