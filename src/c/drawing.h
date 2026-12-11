#pragma once
#include <pebble.h>
#include "phrases.h"
#include "ring.h"

// The canvas main.c creates and everything draws on; request_ui_redraw()
// marks it dirty. s_main_window lives over in main.h.
extern Layer* s_canvas_layer;

// Inside the panel's frame.
#define IN_X0 (RING_W + PANEL_FRAME_PX)
#define IN_Y0 (RING_W + PANEL_FRAME_PX)
#define IN_X1 (RING_SCREEN_W - RING_W - PANEL_FRAME_PX)
#define IN_Y1 (RING_SCREEN_H - RING_W - PANEL_FRAME_PX)

// The words and the minute bar, centred across the panel: the words 3px
// inside the frame, the bar's foot 4px above it.
#define WORDS_X (RING_SCREEN_W / 2 - WORDS_W / 2)
#define WORDS_Y (IN_Y0 + 3)
#define BAR_BOTTOM (IN_Y1 - 8)  // clear of the moon
#define BAR_PARTS 15
// The moon's box: 20px with its rim, centred on midnight at the screen's
// bottom edge, the last row off screen.
#define MOON_D 20
#define MOON_BOX GRect(RING_SCREEN_W / 2 - MOON_D / 2, RING_SCREEN_H - MOON_D + 1, MOON_D, MOON_D)

void canvas_update_proc(Layer* layer, GContext* ctx);
// Build a snapshot of all displayed state and schedule the one full-tree
// render iff it differs from what the last render drew. Safe to call from
// any event handler; no-ops when nothing visible changed.
void request_ui_redraw(void);

// Clear the render-gate snapshot and the words' cache. main_window_load calls
// this: a fresh layer tree must repaint unconditionally.
void reset_ui_snapshot(void);

// Window-unload teardown, called before main.c destroys the canvas layer:
// clears s_canvas_layer, so a late event cannot dirty a freed layer.
// Idempotent.
void canvas_deinit(void);
