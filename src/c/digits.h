#pragma once
#include <pebble.h>

// The clock's digits: LECO's, at 54 rather than 60, drawn as filled
// rectangles so they stay crisp at a size the system font doesn't come in.
// 7px strokes, 37px tall; the colon too. Anything else in the text is skipped.
#define DIGITS_H 37

// The text's width in pixels, from the first glyph's ink to the last's.
int digits_width(const char* text);

// Draws the text in the current fill color, its ink's top-left at `origin`.
void digits_draw(GContext* ctx, GPoint origin, const char* text);
