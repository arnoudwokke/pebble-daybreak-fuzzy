# Daybreak Fuzzy

Arnouds versie van Daybreak voor de Pebble 2 Duo: de 24-uursring met de zon
blijft, en binnen de ring staat de tijd in grote woorden per kwartier
("kwart over drie", "half vier"), elke regel uitgerekt van rand tot rand,
met eronder een balk die de minuten van het kwartier telt. Geen vakjes, geen
klok, geen datum en geen uurstreepjes.

De woorden en de minutenbalk komen uit
[Arnouds Fuzzy Time](https://github.com/arnoudwokke/fuzzy-kwartier-).
`python3 tools/gen.py` tekent de woorden opnieuw (Pillow en Montserrat). De
pbw komt uit GitHub Actions (CI, job firmware). Alleen voor de Pebble 2 Duo.

Hieronder het README van het origineel, Daybreak van timwienk.

---

# Daybreak

A watchface for the Pebble Time 2, the Pebble 2 Duo and the Pebble Round 2
that shows the whole day at a glance: a 24-hour ring round the screen's edge,
sky blue from sunrise to sunset and dark blue otherwise, with the sun moving
along it. Inside, a big clock, the date, and six small windows for the
readings you want.

![Daybreak](screenshots/ink.png)

Daybreak targets **emery** (Pebble Time 2), **flint** (Pebble 2 Duo) and
**gabbro** (Pebble Round 2). On the Pebble 2 Duo's black-and-white screen the
themes are black and white, and the ring keeps its own colours: a grey day,
a black night. On the Pebble Round 2 the ring follows the round screen and
the windows bow a little with it; that build has only run in the emulator.

It is a fork of [Nostalgic Commander](https://github.com/bemyak/nostalgic_commander)
by bemyak, itself a fork of [tuiface](https://github.com/lizwinn/tuiface) by
Elizardbeth. The complication system, the Pebble complications, the settings
plumbing, the test harness and much of the runtime are their work. See
[License](#license).

The look follows [Halcyon](https://github.com/freakified/halcyon) by
freakified: a 24-hour ring round the screen's edge with noon at the top and
the sun moving along it, in Halcyon's day and night colours, with a LECO
clock and Gothic text. Daybreak shares no code with it.

## Gallery

| Ink | Paper | Ink, at night | Pebble 2 Duo | Pebble Round 2 |
|---|---|---|---|---|
| ![Ink theme with the default windows](screenshots/ink.png) | ![Paper theme with week number, .beat time and battery, and sunrise, temperature and sunset](screenshots/paper.png) | ![Ink theme at night with week number, battery and quiet time, and steps, heart rate and UV](screenshots/night.png) | ![Ink on the Pebble 2 Duo](screenshots/flint.png) | ![Paper on the Pebble Round 2](screenshots/gabbro.png) |

Emulator captures (`pebble screenshot --no-correction`) at 35.90° N, 14.51° E
on 30 March (the Pebble 2 Duo and the Pebble Round 2 on the 31st). Ink, the
Pebble 2 Duo and the Pebble Round 2 show the default windows. The Paper shot
shows sunrise, temperature and sunset, and the night shot UV, from a weather
plugin through the Pebble complications.

## Features

- **The 24-hour ring.** Noon is at the top, midnight at the bottom, six hours
  to a side, each whole hour level with its tick on the panel's frame. The
  hour centred on each corner runs a little faster, to take the corner. On
  the Pebble Round 2 the ring is a circle and every hour the same length.
- **Sunrise and sunset worked out on the watch** from your phone's location,
  which the phone sends when the face starts and every 30 minutes. A marker
  shows each, and the ring is day between them. Until the first location
  arrives the ring is all night; in a polar day or night it is all one colour.
  Its colours are yours to pick: the day and night sky, both markers, and the
  sun by day and by night.
- **A big clock** in rectangle digits after LECO's, 24h or 12h as the watch is
  set, with the date below it.
- **Six windows**, three on top and three at the bottom, each showing one of:
  battery, steps, sleep, heart rate, active minutes, Bluetooth, Quiet Time,
  the short date, .beat time, the week number, or one of five **Pebble
  complications** (Pebble app → Settings → Plugins → Complications), or
  nothing. Any window can have a label of your own.
- **Colour only when something needs attention:** the battery goes yellow
  below 25%, red below 15%, and green on the charger. Otherwise a reading's
  unit is picked out in the accent colour. Bluetooth and Quiet Time are
  squares, filled while connected or quiet.
- **Two themes:** Ink (black) and Paper (white), and an optional night theme
  from sunset to sunrise.

## Configuration

Open the watchface's settings in the Pebble app:

| Setting | Options |
|---------|---------|
| Theme | Ink (default), Paper |
| Night theme | Off (default), Ink, Paper |
| Date format | 31 DEC (default), 1970-12-31, 31-12-1970, DEC 31st, 1970, short date |
| Short date format | 31-12 (default), 12-31 |
| Day of week | Before the date (default), after it, hidden |
| Ring | A colour each for day, night, sunrise, sunset, the sun and the moon (Pebble Time 2) |
| Windows 1–6 | A reading per window, or Empty, and an optional custom label |

The default windows are Bluetooth, battery and Quiet Time on top; steps,
active minutes and sleep below.

## Building from source

Requires the [Pebble SDK](https://developer.repebble.com) 4.44 or later (the
Pebble complications need it):

```sh
git clone --recurse-submodules <repo>    # test/unity is a submodule
pip install pebble-tool                  # CLI and emulators
pebble sdk install latest                # one-time SDK + toolchain
npm ci                                   # Clay, for the settings page
pebble build
pebble install --emulator emery          # run on the emery emulator
pebble install --phone <ip>              # install to a paired phone
```

Run the unit tests (host-only, no SDK needed; requires `clang-format` 21,
`gcc`, and node 24 for `node --test`):

```sh
make test
```

## Development

[AGENTS.md](AGENTS.md) holds the module map and the hard rules;
[CONTRIBUTING.md](CONTRIBUTING.md) the conventions. Full SDK docs, tutorials
and API reference: <https://developer.repebble.com>.

## AI disclosure

Daybreak is written with Anthropic's **Claude**, under human direction and
review, as were Nostalgic Commander and tuiface (which also used Google's
**Gemini**). This includes code, tests and documentation.

## License

Daybreak is licensed, like its upstreams, under the
[PolyForm Noncommercial License 1.0.0](LICENSE.md): you may fork it, modify
it and share your own versions for any **noncommercial** purpose. Selling it
or a derivative is not permitted. The required copyright notices of
Elizardbeth, bemyak and Tim Wienk are kept in [LICENSE.md](LICENSE.md).

See [docs/LICENSES.md](docs/LICENSES.md) for the dependency audit.
