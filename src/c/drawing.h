#pragma once
#include <pebble.h>
#include "data.h"  // ComplicationDataSource for the drawer prototypes

// The canvas main.c creates and everything draws on; request_ui_redraw()
// marks it dirty. s_main_window lives over in main.h.
extern Layer* s_canvas_layer;

// Value painters. These exist to populate ComplicationSpec.draw — not general
// API; the canvas reaches them through the registry (complication.c), never
// directly. Each draws its source's value in the window at `box_rect`, below
// the title the canvas draws.
void draw_value_complication(GContext* ctx, GRect box_rect, ComplicationDataSource source);
void draw_plain_complication(GContext* ctx, GRect box_rect, ComplicationDataSource source);
void draw_status_square_complication(GContext* ctx, GRect box_rect, ComplicationDataSource source);
void draw_beats_complication(GContext* ctx, GRect box_rect, ComplicationDataSource source);
void draw_short_date_complication(GContext* ctx, GRect box_rect, ComplicationDataSource source);
void draw_plugin_complication(GContext* ctx, GRect box_rect, ComplicationDataSource source);

void canvas_update_proc(Layer* layer, GContext* ctx);
// Build a snapshot of all displayed state and schedule the one full-tree
// render iff it differs from what the last render drew. Safe to call from
// any event handler; no-ops when nothing visible changed.
void request_ui_redraw(void);

// Clear the render-gate snapshot. main_window_load calls this: a fresh layer
// tree must repaint unconditionally, even if it reuses a previous tree's
// state globals.
void reset_ui_snapshot(void);

// Window-unload teardown, called before main.c destroys the canvas layer:
// clears s_canvas_layer, so a late event cannot dirty a freed layer.
// Idempotent.
void canvas_deinit(void);
