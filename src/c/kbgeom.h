#ifndef JIGGER_KBGEOM_H
#define JIGGER_KBGEOM_H

#include <stdint.h>

/*
 * QWERTY keyboard geometry for the Jigger search screen — a 20-unit key
 * grid adapted from TomBolger's PebbleMaps keyboard (itself adapted from
 * Pebblegram's pgkb). Pure geometry with no platform dependencies so the
 * hit-testing math can be unit-tested on the host (tests/test_kbgeom.c).
 *
 * Layout (20 units wide):
 *   row 0: 10 keys x 2 units              (qwertyuiop)
 *   row 1:  9 keys x 2 units, offset 1    (asdfghjkl)
 *   row 2:  7 keys x 2 units, offset 1    (zxcvbnm) + delete at 15..20
 *   row 3:  space 0..14 + done 14..20
 *
 * The panel docks at the bottom of the screen: panel_top =
 * screen_h - (KB_ROWS * KB_ROW_H + 2 * KB_PAD).
 */

#define KB_UNITS 20
#define KB_ROWS 4
#define KB_ROW_H 22
#define KB_PAD 3

typedef enum {
  KbKeyNone = 0,
  KbKeyChar,
  KbKeySpace,
  KbKeyDelete,
  KbKeyDone,
} KbKeyKind;

typedef struct {
  KbKeyKind kind;
  char ch;
  int8_t row;
  int8_t index;
} KbKeyHit;

/* A rectangle in screen pixels. */
typedef struct {
  int16_t x, y, w, h;
} KbRect;

/* Number of keys in a row. */
int kbgeom_row_key_count(int row);

/* The unit span [start, start+count) of the key at (row, index). */
void kbgeom_key_units(int row, int index, int *start, int *count);

/* The key at (row, index): kind + character (letters are lowercase). */
KbKeyHit kbgeom_key_at(int row, int index);

/* Top y of the key panel for a screen of the given height. */
int kbgeom_panel_top(int screen_h);

/* The screen rectangle of the key (1px inset inside its cell). */
KbRect kbgeom_key_rect(int screen_w, int screen_h, int row, int index);

/*
 * The nearest key to a screen point (no dead zones): the touched row is
 * chosen from y, the key from x. Returns kind KbKeyNone outside the
 * panel (with a small tolerance band around it, matching the reference
 * keyboard).
 */
KbKeyHit kbgeom_hit_test(int screen_w, int screen_h, int px, int py);

#endif /* JIGGER_KBGEOM_H */