#include "fuzzy.h"

void fuzzy_phrase(int hour, int minute, int* quarter, int* spoken) {
  int q = (minute + 7) / 15;
  if (q == 4) {
    q = 0;
    hour++;
  }
  *quarter = q;
  *spoken = (hour + (q >= 2)) % 12;  // from half on, the next hour
}

int fuzzy_leet(int hour, int minute) {
  if (hour != 13 || minute < 30 || minute > 37) return -1;
  return 37 - minute;
}

int fuzzy_parts(int minute) {
  return (minute + 7) % 15 + 1;
}

void fuzzy_unpack(const uint8_t* in, size_t size, uint8_t* out, int stride, int rows) {
  size_t i = 0;
  int x = 0, y = 0;
  while (i < size && y < rows) {
    const uint8_t head = in[i++];
    const bool run = head >= 128;
    const int count = run ? head - 128 + 3 : head + 1;
    for (int n = 0; n < count && y < rows; n++) {
      if (i >= size) return;
      const uint8_t value = run ? in[i] : in[i++];
      out[y * stride + x] = value ^ (y ? out[(y - 1) * stride + x] : 0);
      if (++x == stride) {
        x = 0;
        y++;
      }
    }
    if (run) i++;
  }
}
