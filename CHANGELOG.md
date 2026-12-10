# Changelog

All notable changes to Daybreak. Format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

Daybreak starts from [Nostalgic Commander](https://github.com/bemyak/nostalgic_commander)
1.14.2; for the history before it, see that project's changelog.

## [1.0.0]

### Added

- A 24-hour ring round the screen, after
  [Halcyon](https://github.com/freakified/halcyon)'s: day between sunrise and
  sunset, a marker at each and the sun at the current time, worked out on the
  watch from the phone's location.
- A big clock in rectangle digits, with the date below it.
- The "31 DEC" date format, now the default.
- The Paper theme (white).
- A custom label for any window, not only a Pebble complication's.
- The ring's colours can be picked: day, night, sunrise, sunset, sun and moon.
- The Pebble 2 Duo (flint): the same face on 144×168 in black and white,
  with an 8px ring, smaller fonts and a LECO 38 clock.
- The Pebble Round 2 (gabbro): the ring, its markers, the frame and the
  hour ticks round on the 260×260 screen, the windows at the Pebble Time
  2's sizes, bowing a little with the circle, and a LECO 60 clock.

### Changed

- A new name, author and UUID: Daybreak installs beside Nostalgic Commander.
- The short date is day first by default: 31-12.
- The bottom middle window shows active minutes by default, not heart rate,
  which not every watch measures.
- Heart rate shows the last reading for two hours, where PebbleOS keeps it
  for 15 minutes.
- Six small windows, three on top and three at the bottom, each with one
  reading; warning colours go on the value's text.
- The phone sends the location on its own, at launch and every 30 minutes.
- The sun's place uses the Astronomical Almanac's formulas, within a minute
  of NOAA's sunrise and sunset.
- The themes are Ink (black) and Paper (white).
- The settings page is a plain list in the phone's font, coloured like the
  chosen theme, instead of a DOS screen.

### Removed

- The built-in weather and its Internet permission: weather belongs in the
  Pebble complications.
- The combined windows, the progress bars, the solar readings and the full
  date window.
- The CRT effects and the hourly chime.
- The Turbo Vision, Norton, Navigator, Phosphor and Amber themes.
