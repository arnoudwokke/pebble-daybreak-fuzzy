# AGENTS.md

Working notes for AI agents (and new contributors) on **Daybreak**, a
watchface for the Pebble Time 2, the Pebble 2 Duo and the Pebble Round 2 with
a 24-hour sun ring. Read this first; deeper material is linked throughout.

## Goals

- **The day at a glance.** The ring, the clock and the date come first; the
  windows are small and few.
- **Legible on the watch.** Every theme keeps its text sharply readable: a
  test holds window titles to 4.5:1 against the ground. Design is judged on
  the watch or in emulator captures, not by eye in a mockup.
- **Few settings.** Every setting must earn its place; prefer choosing the
  right behaviour over making it configurable.
- **Single readings, and no new built-ins.** A window shows one reading. New
  readings, weather included, belong in a
  [plugin](https://developer.repebble.com/guides/plugins/) (SDK 4.44), which
  the windows show through the user's
  [complications](https://developer.repebble.com/guides/plugins/preview/), not
  in new built-ins. A built-in may be retired once a plugin covers it as well;
  its source id is then listed as retired.
- **Core logic is tested.** The sun's maths, the ring's geometry, messaging,
  persistence, settings, formatting, thresholds and the drawing come with
  unit tests. Pure logic lives in testable modules, not inline in UI code.
- **The phone sends; the watch works it out.** The phone sends only the
  location and the Pebble complications' readings; sunrise, sunset and the
  sun's place are computed on the watch.

## Build, run, test

```sh
pip install pebble-tool
pebble sdk install latest   # 4.44 or later
npm ci
pebble build
pebble install --emulator emery
pebble install --phone <ip>
make test                   # format check + host unit tests, no SDK needed
make format                 # apply clang-format to C and JS sources
```

Formatting is enforced: `.clang-format` at the repo root, applied to `src/c/`,
`src/pkjs/*.js`, and the hand-written test sources in `test/` (not the unity
submodule). CI (`.github/workflows/ci.yml`) runs the format check and the test
suite on every push and PR. The emulator has no real health data and only the
phone half that `pebble install --emulator` runs, so logic is verified in the
unit tests and the look in the emulator: `pebble screenshot --no-correction`
gives the framebuffer's exact colours. `emu-set-time` doesn't redraw by itself;
set a time two seconds before a minute to get a tick.

When extending:
- Adding an SDK call? Extend `test/pebble.h` and `test/pebble_mock.c` to match.
- After `messageKeys` edits, `pebble clean`: a stale `message_keys.auto.h`
  survives incremental builds.

## Architecture

| Path | Role |
|------|------|
| `src/c/main.c` | Lifecycle: window, canvas, service subscriptions, the minute tick, the sun's daily times |
| `src/c/layout.h` | The panel's geometry: windows, clock, date |
| `src/c/ring.c`/`.h` | The ring's geometry: an hour's place on the ring, a ring pixel's time, the sun's and markers' boxes |
| `src/c/digits.c`/`.h` | The clock's digits, as filled rectangles |
| `src/c/data.c`/`.h` | All state (globals), `ComplicationDataSource`, the sun's maths (`sun_position`, `compute_sun_times`), date formatting |
| `src/c/complication.c`/`.h` | The registry (`ComplicationSpec` table) and its per-source formatters |
| `src/c/theme.c`/`.h` | The Ink and Paper palettes, and the night theme |
| `src/c/status.c`/`.h` | The battery's warning colours, the one place that picks a status colour |
| `src/c/drawing.c`/`.h` | The canvas: ring, frame, ticks, windows, clock and date; the redraw gate |
| `src/c/messaging.c`/`.h` | AppMessage: inbox parsing, settings, persistence |
| `src/pkjs/index.js` | Phone side: the settings page's wiring, the location and Pebble complication messages |
| `src/pkjs/config.js` | The settings page, as code (pinned by `test/pkjs/config.test.js`) |
| `src/pkjs/skin.js` | The settings page's look, a palette per theme |
| `src/pkjs/location.js` | When the phone sends the location |
| `src/pkjs/plugins.js` | Which Pebble complication entries the windows show, and their wire shape |
| `test/` | A Unity host suite over a hand-written SDK mock; `test/pkjs/` pins the JS halves and the cross-language wire contract |

The phone sends the location at launch and every 30 minutes, and the Pebble
complications' readings as they change; `inbox_received_callback()` stores
them and the watch redraws. Settings from the settings page travel the same
path and are persisted on the watch. Sunrise and sunset are worked out again
when the date or the location changes.

## Conventions

Coding conventions (state globals, sentinels, theming, the redraw gate, test
layout) are in [CONTRIBUTING.md](CONTRIBUTING.md#conventions). They apply to
agent-written code too.

## Hard rules

- **`ComplicationDataSource` values are stable identifiers.** They are
  persisted and used as option values in `src/pkjs/config.js`.
  `DATA_SOURCE_EMPTY` is 0. New sources get new numbers; never renumber or
  reuse one, and list a dropped one in `data.h` as retired.
- **Persistence keys are a stable on-disk format.** Settings and state are
  stored under the hand-assigned `PERSIST_KEY_*` constants in
  `src/c/messaging.h`, decoupled from the auto-numbered `messageKeys`. Never
  reuse or renumber a `PERSIST_KEY_*` value; list a dropped one there as
  retired. (So `messageKeys` in `package.json` can be reordered safely.)
- **Theme setting values are stored too:** Ink 1, Paper 2; the
  night theme's 0 is off.

## Adding a reading

No new built-ins are planned (see Goals); this is for a fork, or for a reading
no plugin can give.

Enum value in `data.h` → spec row in `complication.c`'s
`s_complication_specs[]` (`format` one of the generic idioms, `draw` one of
`drawing.c`'s; health-backed readings set `.health_metric`, read only while a
window shows them) → a `get_source_color` case if it needs a warning colour →
the label and slot values in `config.js` → unit tests.
