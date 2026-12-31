#include "kbgeom.h"

static const char *const KB_ALPHA[3] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};

int kbgeom_row_key_count(int row) {
  return row == 0 ? 10 : row == 1 ? 9 : row == 2 ? 8 : 2;
}

void kbgeom_key_units(int row, int index, int *start, int *count) {
  if (row == 0) {
    *start = index * 2;
    *count = 2;
  } else if (row == 1) {
    *start = 1 + index * 2;
    *count = 2;
  } else if (row == 2) {
    if (index < 7) {
      *start = 1 + index * 2;
      *count = 2;
    } else {
      *start = 15;
      *count = 5;
    }
  } else {
    if (index == 0) {
      *start = 0;
      *count = 14;
    } else {
      *start = 14;
      *count = 6;
    }
  }
}

KbKeyHit kbgeom_key_at(int row, int index) {
  KbKeyHit hit = {KbKeyNone, 0, (int8_t)row, (int8_t)index};
  if (row == 0 || row == 1) {
    hit.kind = KbKeyChar;
    hit.ch = KB_ALPHA[row][index];
  } else if (row == 2) {
    if (index < 7) {
      hit.kind = KbKeyChar;
      hit.ch = KB_ALPHA[2][index];
    } else {
      hit.kind = KbKeyDelete;
    }
  } else {
    hit.kind = index == 0 ? KbKeySpace : KbKeyDone;
  }
  return hit;
}

int kbgeom_panel_top(int screen_h) {
  return screen_h - (KB_ROWS * KB_ROW_H + 2 * KB_PAD);
}

KbRect kbgeom_key_rect(int screen_w, int screen_h, int row, int index) {
  int top = kbgeom_panel_top(screen_h) + KB_PAD + row * KB_ROW_H;
  int start, count;
  kbgeom_key_units(row, index, &start, &count);
  int left = 2 + (screen_w - 4) * start / KB_UNITS;
  int right = 2 + (screen_w - 4) * (start + count) / KB_UNITS;
  int w = right - left - 2;
  KbRect r;
  r.x = (int16_t)(left + 1);
  r.y = (int16_t)(top + 1);
  r.w = (int16_t)(w > 1 ? w : 1);
  r.h = (int16_t)(KB_ROW_H - 2);
  return r;
}

KbKeyHit kbgeom_hit_test(int screen_w, int screen_h, int px, int py) {
  KbKeyHit none = {KbKeyNone, 0, -1, -1};
  int top0 = kbgeom_panel_top(screen_h) + KB_PAD;
  int bottom = top0 + KB_ROWS * KB_ROW_H;
  if (py < top0 - 6 || py > bottom + 10) return none;
  int row = (py - top0) / KB_ROW_H;
  if (row < 0) row = 0;
  if (row > KB_ROWS - 1) row = KB_ROWS - 1;
  int unit = ((px - 2) * KB_UNITS) / (screen_w - 4);
  if (unit < 0) unit = 0;
  if (unit > KB_UNITS - 1) unit = KB_UNITS - 1;
  int count = kbgeom_row_key_count(row);
  for (int i = 0; i < count; i++) {
    int start, units;
    kbgeom_key_units(row, i, &start, &units);
    if (unit < start + units || i == count - 1) return kbgeom_key_at(row, i);
  }
  return none;
}