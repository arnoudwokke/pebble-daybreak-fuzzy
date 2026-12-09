var Clay = require('@rebble/clay');
var clayConfig = require('./config.js');
var geo = require('./location.js');
var plugins = require('./plugins.js');
var skin = require('./skin.js');

// Injected into the config page via toString (self-contained bodies only;
// `this` is the in-page ClayConfig): apply the skin, keep the page palette on
// the selected theme, add the header, the bottom bar and each window's place,
// and wire the buttons.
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
    head.innerHTML = '<h1>Daybreak<small>Watchface settings</small></h1><div class="db-sky"></div>';
    document.body.insertBefore(head, form);
    // The strip under the header shows the ring's colours as picked, where
    // they can be (config.js leaves them out on a black-and-white watch).
    if (!clayConfig.getItemByMessageKey('SETTINGS_RING_DAY')) {
      head.removeChild(head.querySelector('.db-sky'));
    }
    [['--sky-day', 'SETTINGS_RING_DAY'], ['--sky-night', 'SETTINGS_RING_NIGHT'],
     ['--sky-dawn', 'SETTINGS_RING_SUNRISE'], ['--sky-dusk', 'SETTINGS_RING_SUNSET']]
        .forEach(function(pair) {
          var item = clayConfig.getItemByMessageKey(pair[1]);
          if (!item) return;
          function syncSky() {
            var hex = ('00000' + item.get().toString(16)).slice(-6);
            document.body.style.setProperty(pair[0], '#' + hex);
          }
          item.on('change', syncSky);
          syncSky();
        });
    // Each window's place among the face's seven cells: three on top, the
    // clock, three at the bottom.
    [1, 2, 3, 4, 5, 6].forEach(function(n) {
      var slot = clayConfig.getItemByMessageKey('SLOT_' + n);
      var pos = document.createElement('span');
      pos.className = 'db-pos';
      for (var cell = 0; cell < 7; cell++) {
        var mark = pos.appendChild(document.createElement('i'));
        if (cell === 3) mark.className = 'mid';
        if (cell === (n > 3 ? n : n - 1)) mark.className = 'on';
      }
      slot.$element[0].classList.add('db-slot');
      slot.$element[0].appendChild(pos);
      var title = clayConfig.getItemByMessageKey('SLOT_' + n + '_LABEL');
      title.$element[0].classList.add('db-title');
      // An empty window has no title to change.
      function syncTitle() {
        if (Number(slot.get()) === 0) {
          title.hide();
        } else {
          title.show();
        }
      }
      slot.on('change', syncTitle);
      syncTitle();
    });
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

Pebble.addEventListener('webviewclosed', function(e) {
  if (!e || !e.response) return;
  // The windows may show other list entries now.
  subscribePluginEntries();
});

function readClaySettings() {
  try {
    return JSON.parse(localStorage.getItem('clay-settings')) || {};
  } catch (e) {
    console.log('Error reading clay settings: ' + e);
    return {};
  }
}

// Pebble complications: one subscription to the user's list, and one per
// entry a window shows. Each update goes to the watch unless it is what the
// watch already has. A plugin may stay quiet while its reading holds, so the
// held readings are resent on a cadence that keeps them inside the watch's
// PLUGIN_STALE_AGE_S. A sleeping phone can hold that cadence back, so the
// watch also asks (PLUGIN_REQUEST); a fresh subscription asks every plugin at
// once, and everything it gets goes to the watch, unchanged or not.
var PLUGIN_SEND_MAX_RETRIES = 2;
var PLUGIN_SEND_RETRY_DELAY_MS = 2 * 1000;
var PLUGIN_RESEND_MS = 30 * 60 * 1000;
var pluginEntries = [];
var pluginSubscriptions = [];
var pluginSent = [];
var pluginHeld = [];

function sendPluginEntry(message, attempt) {
  var n = message.PLUGIN_INDEX;
  var sent = JSON.stringify(message);
  pluginHeld[n] = message;
  if (!attempt && pluginSent[n] === sent) return;
  pluginSent[n] = sent;
  Pebble.sendAppMessage(
      message, function() {},
      function(e) {
        if (pluginSent[n] !== sent) return;  // a newer reading is on its way
        if ((attempt || 0) < PLUGIN_SEND_MAX_RETRIES) {
          setTimeout(function() {
            if (pluginSent[n] === sent) sendPluginEntry(message, (attempt || 0) + 1);
          }, PLUGIN_SEND_RETRY_DELAY_MS);
          return;
        }
        pluginSent[n] = undefined;
        console.log('Error sending Pebble complication ' + (n + 1) + ': ' + JSON.stringify(e));
      });
}

function resendPluginEntries() {
  pluginHeld.forEach(function(message, n) {
    if (!message) return;
    pluginSent[n] = undefined;
    sendPluginEntry(message);
  });
}

function subscribePluginEntries() {
  pluginSubscriptions.forEach(function(subscription) { subscription.unsubscribe(); });
  pluginSubscriptions = [];
  pluginHeld = [];
  plugins.wantedEntries(readClaySettings()).forEach(function(n) {
    var entry = pluginEntries[n];
    if (!entry) {
      sendPluginEntry(plugins.entryMessage(n));
      return;
    }
    pluginSubscriptions.push(Pebble.subscribeToSource({
      category: entry.category,
      item: entry.item,
      properties: [entry.property],
      onData: function(envelope) {
        var instance = envelope.instances[entry.index];
        sendPluginEntry(plugins.entryMessage(
            n, entry.property, instance && instance.properties[entry.property]));
      },
      onError: function(err) {
        console.log('Pebble complication ' + (n + 1) + ': ' + err.code);
        // Other errors pass; the subscription carries on with the last reading.
        if (err.code === 'PERMISSION_DENIED' || err.code === 'PLUGIN_UNAVAILABLE') {
          sendPluginEntry(plugins.entryMessage(n, entry.property));
        }
      },
    }));
  });
}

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
  // Phone apps without plugins have no Pebble complications to offer.
  if (Pebble.subscribeToSource) {
    Pebble.subscribeToSource({
      category: 'preferences',
      item: 'complications',
      onData: function(envelope) {
        pluginEntries = plugins.entriesFrom(envelope);
        subscribePluginEntries();
      },
      onError: function(err) { console.log('Pebble complications list: ' + err.code); },
    });
    setInterval(resendPluginEntries, PLUGIN_RESEND_MS);
  }
});

Pebble.addEventListener('appmessage', function(e) {
  if (e && e.payload && e.payload.PLUGIN_REQUEST !== undefined && Pebble.subscribeToSource) {
    pluginSent = [];
    subscribePluginEntries();
  }
});
