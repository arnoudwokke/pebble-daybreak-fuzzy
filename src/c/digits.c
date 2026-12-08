#include <pebble.h>
#include "digits.h"

typedef struct {
  uint8_t x, y, w, h;
} DigitRect;

typedef struct {
  uint8_t width;
  uint8_t count;
  DigitRect rects[6];
} DigitGlyph;

// Cut from an emulator render of LECO 60 and scaled to 54 run by run, as the
// mockups did (devenv/state/nc_mockup/leco_app/).
static const DigitGlyph s_glyphs[11] = {
    {26, 4, {{0, 0, 26, 7}, {0, 7, 7, 30}, {19, 7, 7, 30}, {7, 30, 12, 7}}},
    {22, 4, {{0, 0, 15, 7}, {8, 7, 7, 30}, {0, 30, 8, 7}, {15, 30, 7, 7}}},
    {26,
     6,
     {{0, 0, 26, 7}, {0, 7, 7, 4}, {19, 7, 7, 15}, {0, 15, 19, 7}, {0, 22, 7, 15}, {7, 30, 19, 7}}},
    {26, 4, {{0, 0, 26, 7}, {19, 7, 7, 30}, {4, 15, 15, 7}, {0, 30, 19, 7}}},
    {26, 3, {{0, 0, 7, 22}, {19, 0, 7, 37}, {7, 15, 12, 7}}},
    {26, 5, {{0, 0, 26, 7}, {0, 7, 7, 15}, {7, 15, 19, 7}, {19, 22, 7, 15}, {0, 30, 19, 7}}},
    {26, 5, {{0, 0, 26, 7}, {0, 7, 7, 30}, {7, 15, 19, 7}, {19, 22, 7, 15}, {7, 30, 12, 7}}},
    {26, 3, {{0, 0, 26, 7}, {0, 7, 7, 4}, {19, 7, 7, 30}}},
    {26, 5, {{0, 0, 26, 7}, {0, 7, 7, 30}, {19, 7, 7, 30}, {7, 15, 12, 7}, {7, 30, 12, 7}}},
    {26, 5, {{0, 0, 26, 7}, {0, 7, 7, 15}, {19, 7, 7, 30}, {7, 15, 12, 7}, {0, 30, 19, 7}}},
    {7, 2, {{0, 8, 7, 7}, {0, 30, 7, 7}}},
};

static const DigitGlyph* glyph(char c) {
  if (c >= '0' && c <= '9') return &s_glyphs[c - '0'];
  if (c == ':') return &s_glyphs[10];
  return NULL;
}

// LECO keeps 8px between glyphs at 60, but 6 after a 1 and before a 7.
static int gap(char before, char after) {
  int at_60 = 8 - (before == '1' ? 2 : 0) - (after == '7' ? 2 : 0);
  return at_60 == 8 ? 7 : at_60 == 6 ? 5 : 4;
}

// Lays the glyphs out from `origin`, drawing them if asked, and returns the
// width.
static int layout(const char* text, bool draw, GContext* ctx, GPoint origin) {
  int x = 0;
  char previous = 0;
  for (const char* p = text; *p; p++) {
    const DigitGlyph* g = glyph(*p);
    if (!g) continue;
    if (previous) x += gap(previous, *p);
    if (draw) {
      for (int i = 0; i < g->count; i++) {
        const DigitRect* r = &g->rects[i];
        graphics_fill_rect(ctx, GRect(origin.x + x + r->x, origin.y + r->y, r->w, r->h), 0,
                           GCornerNone);
      }
    }
    x += g->width;
    previous = *p;
  }
  return x;
}

int digits_width(const char* text) {
  return layout(text, false, NULL, GPoint(0, 0));
}

void digits_draw(GContext* ctx, GPoint origin, const char* text) {
  layout(text, true, ctx, origin);
}
