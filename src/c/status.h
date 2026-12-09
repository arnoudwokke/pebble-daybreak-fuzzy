#pragma once
#include <pebble.h>
#include "data.h"

// The color a reading draws in right now, per source: the face's severity
// policy (the battery ladder) is decided here, once. theme.c has the palettes;
// this file picks from them.
GColor get_source_color(ComplicationDataSource source);

// Whether the reading earns a status color at all. One that does is drawn all
// in it; a quiet or missing one draws plain, its unit in the accent. The
// drawers never compare colors themselves.
bool source_needs_attention(ComplicationDataSource source);
