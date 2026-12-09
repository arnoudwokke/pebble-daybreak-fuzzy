# Upstream dependency license audit

Audited 2026-06-10 for Nostalgic Commander; brought up to date for Daybreak on
2026-12-08. Every upstream dependency of this project, how it is used, and its
license.

## Code dependencies

| Dependency | How it's used | License | Notes |
|---|---|---|---|
| [@rebble/clay](https://github.com/pebble-dev/clay) ^1.0.3 | npm dependency, bundled into the PebbleKit JS config page | MIT | Zero transitive runtime dependencies — the entire npm tree is this one package. |
| [PebbleOS / Pebble SDK](https://github.com/coredevices/PebbleOS) | Build-time SDK (headers, system fonts, `wscript` build rules); the watchface links against firmware APIs on-device | Apache 2.0 | Open-sourced by Google in January 2025, now maintained by Core Devices / Rebble. |
| [Unity test framework](https://github.com/ThrowTheSwitch/Unity) | Test-only; git submodule at `test/unity/` (pinned at `bbf8f37`) | MIT | Verified from `test/unity/LICENSE.txt`. Submodule contents are distributed under their own license, not this project's. |

`test/pebble.h` and `test/pebble_mock.c` are hand-written mocks original to
this project, not copies of SDK code.

## Bundled assets

| Asset | How it's used | License | Notes |
|---|---|---|---|
| [Px437 IBM VGA 8x16](https://int10h.org/oldschool-pc-fonts/) by VileR | Bundled TTF (`resources/fonts/`); the settings page embeds it | [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/) | Modified: four diagonal arrows (U+2196–2199) added as new glyphs, drawn on the font's own 8x16 grid; every original glyph is untouched. Attribution per the license: this file's table plus the README License section. |

The face draws its text in the firmware's Gothic system fonts, which are
firmware assets (Apache 2.0), not bundled here. The clock's digits are drawn
as rectangles after the shapes of the firmware's LECO font; no font data is
copied.

## Data / service dependencies

None. The phone sends only its location and the Pebble complications'
readings; Daybreak fetches nothing from the Internet.

## Design

The look follows [Halcyon](https://github.com/freakified/halcyon) by
freakified (MIT): the 24-hour ring round the screen's edge with the sun on
it, Halcyon's day and night colours as the ring's defaults, and a LECO clock
with Gothic text. Only the design and the colour values are taken; no code or
assets are copied.

## Compatibility conclusion

All code dependencies are permissive (MIT / Apache 2.0), so this project is
free to choose any license it wants, including a noncommercial one — there is
no copyleft (GPL/AGPL) code anywhere in the tree that would force a particular
outbound license.

This project is licensed under the
[PolyForm Noncommercial License 1.0.0](../LICENSE.md), like its upstreams.
