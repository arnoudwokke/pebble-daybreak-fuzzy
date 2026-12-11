#pragma once
#include <pebble.h>

// Owned by main.c, with lifecycle. Read by drawing.c as needed.
extern Window* s_main_window;

void refresh_state(void);
