#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// The fuzzy time per quarter, as in Arnouds Fuzzy Time (fuzzy-kwartier). No
// Pebble calls: the sums and the unpacker are tested on the host.

// Which phrase the time has: the quarter, 0 "drie uur", 1 "kwart over drie",
// 2 "half vier", 3 "kwart voor vier", and the hour that is spoken, 0..11 (0 is
// twaalf). Rounded to the nearest quarter: from 7.5 minutes before it to 7.5
// after.
void fuzzy_phrase(int hour, int minute, int* quarter, int* spoken);

// The countdown to 1337: from 13:30 the minutes left until 13:37, 7..1, and 0
// at 13:37 itself ("happy leet"); -1 at any other time.
int fuzzy_leet(int hour, int minute);

// The minute bar: how many of its 15 parts are full, 1..15. One minute of the
// phrase each; 8 is the quarter itself.
int fuzzy_parts(int minute);

// A picture from tools/gen.py: run lengths (0..127: 1..128 bytes follow;
// 128..255: the next byte 3..130 times), each row XORed with the one above.
void fuzzy_unpack(const uint8_t* in, size_t size, uint8_t* out, int stride, int rows);
