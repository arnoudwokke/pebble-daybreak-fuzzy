# Contributing to Daybreak

Daybreak is a personal fork of Nostalgic Commander, shaped around one person's
watch. Issues and pull requests of any kind are welcome. Not every change will
be merged, though, even a good one: it may not fit what Daybreak is meant to
be, or it may add more to look after than one person can keep up with. So
forking is always fine, and you're welcome to take Daybreak your own way.
(This page is for humans; if you're driving an AI agent, point it at
[AGENTS.md](AGENTS.md) as well.)

No more built-in readings are planned. Anything new is best written as a
[plugin](https://developer.repebble.com/guides/plugins/): its readings can be
added to the user's
[complications](https://developer.repebble.com/guides/plugins/preview/)
(Pebble app → Settings → Plugins → Complications), which any watchface can
show, Daybreak included. In time, a built-in reading may give way to a plugin
that does the same job as well.

## Dev setup

You'll need the [Pebble SDK](https://developer.repebble.com) 4.44 or later:
`pip install pebble-tool` provides the `pebble` CLI, which installs the SDK.

```sh
git clone --recurse-submodules <your-fork>   # test/unity is a submodule
pip install pebble-tool && pebble sdk install latest
npm ci
pebble build
pebble install --emulator emery
```

Before opening a PR, make sure `make test` passes (CI runs it; it includes the
format check). One thing will silently corrupt saved data if you get it wrong:

- Don't renumber `ComplicationDataSource` values or reuse a `PERSIST_KEY_*`
  constant: both are on-disk identifiers.

Forking? Change these in one sweep:

- `package.json`: `name`, `author`, `pebble.displayName`, and a fresh
  `pebble.uuid` (`uuidgen`); a reused UUID collides with installed copies of
  Daybreak on the same watch.
- `CHANGELOG.md`: start your own.
- `LICENSE.md`: add your `Required Notice` line after the others, which stay.
- `resources/icon.png`: the menu icon.

## Conventions

- State globals are `s_`-prefixed; most live in `data.c` (declared in
  `data.h`), with `theme.c` owning `s_active_theme` and `main.c` owning the
  window and canvas. No accessor layer; that's idiomatic for Pebble C.
- "No data" sentinels sit beside their definitions (`LONGITUDE_NONE` and
  `LATITUDE_NONE` in `data.h`, the others in `data.c`). Formatters render
  them as `--`.
- Never hardcode colours in drawing code; read them from `s_active_theme`.
  The sky colours of the ring are the one exception: they are the same on
  every theme.
- State changes call `request_ui_redraw()`; the canvas redraws only when what
  it shows has changed. Anything new on screen needs a field in its
  `UiSnapshot`.
- Layout constants are for emery (200×228), flint (144×168) and gabbro
  (round, 260×260): `layout.h` has a set for each, `ring.h` and the fonts in
  `drawing.c` one for flint and one for the others. The round ring's geometry
  is in `ring_round.c`, the rectangular one's in `ring.c`.
- Tests `#include` the C sources directly (with `TEST_ENV` defined) so static
  functions are reachable. Each platform has a file, `test/test_emery.c`,
  `test/test_flint.c` and `test/test_gabbro.c`, that builds the app for it,
  runs the shared tests in `test/shared_tests.c` and then its own: what
  depends on the screen. Add a test to the shared file unless it does, and
  register it with `RUN_TEST(...)` in the same file. Every file-scope `s_*` global is reset in
  `reset_all_state()`; a lint in `test/Makefile` checks it.
- The JS side splits the same way: `test/pkjs/` pins the pure decisions in
  `config.js`, `location.js` and `plugins.js`; `index.js`'s listener wiring is
  deliberately untested, like `main()`'s lifecycle.

[AGENTS.md](AGENTS.md) holds the goals, the hard rules and the module map.
