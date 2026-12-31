/*
 * Host unit tests for the QWERTY keyboard geometry (src/c/kbgeom.c).
 * Build & run:  see tools/run-c-tests.sh
 *
 * The core guarantee: tapping anywhere inside a key's rectangle selects
 * exactly that key (nearest-key hit testing, no dead zones).
 */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "kbgeom.h"

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                        \
  do {                                                                     \
    g_checks++;                                                            \
    if (!(cond)) {                                                         \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);               \
      g_failures++;                                                        \
    }                                                                      \
  } while (0)

/* emery / Pebble Time 2 */
#define W 200
#define H 228

static void test_panel_geometry(void) {
  /* panel docks at the bottom: 4 rows * 22 + 2 * 3 = 94 px */
  CHECK(kbgeom_panel_top(H) == H - 94);
  CHECK(kbgeom_panel_top(H) == 134);
}

static void test_every_key_center_hits_itself(void) {
  for (int row = 0; row < KB_ROWS; row++) {
    int count = kbgeom_row_key_count(row);
    CHECK(count > 0);
    for (int i = 0; i < count; i++) {
      KbRect r = kbgeom_key_rect(W, H, row, i);
      KbKeyHit expected = kbgeom_key_at(row, i);
      /* center of the key */
      KbKeyHit hit = kbgeom_hit_test(W, H, r.x + r.w / 2, r.y + r.h / 2);
      CHECK(hit.kind == expected.kind);
      CHECK(hit.ch == expected.ch);
      CHECK(hit.row == row);
      CHECK(hit.index == i);
      /* all four quadrants of the key must hit the same key */
      KbKeyHit q1 = kbgeom_hit_test(W, H, r.x + 1, r.y + 1);
      KbKeyHit q2 = kbgeom_hit_test(W, H, r.x + r.w - 2, r.y + r.h - 2);
      CHECK(q1.kind == expected.kind && q1.ch == expected.ch);
      CHECK(q2.kind == expected.kind && q2.ch == expected.ch);
    }
  }
}

static void test_key_characters(void) {
  const char *rows[3] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
  for (int row = 0; row < 3; row++) {
    int count = kbgeom_row_key_count(row);
    int letters = (row == 2) ? 7 : count; /* row 2 ends with delete */
    for (int i = 0; i < letters; i++) {
      KbKeyHit k = kbgeom_key_at(row, i);
      CHECK(k.kind == KbKeyChar);
      CHECK(k.ch == rows[row][i]);
    }
  }
  /* row 2: 7 letters then delete */
  CHECK(kbgeom_key_at(2, 7).kind == KbKeyDelete);
  /* row 3: space then done */
  CHECK(kbgeom_key_at(3, 0).kind == KbKeySpace);
  CHECK(kbgeom_key_at(3, 1).kind == KbKeyDone);
}

static void test_outside_panel(void) {
  KbKeyHit none = {KbKeyNone, 0, -1, -1};
  /* well above the panel (results area) */
  KbKeyHit above = kbgeom_hit_test(W, H, 100, 50);
  CHECK(above.kind == none.kind);
  /* beyond the panel's bottom tolerance band */
  KbKeyHit below = kbgeom_hit_test(W, H, 100, H + 15);
  CHECK(below.kind == none.kind);
  /* small tolerance band above the panel still registers as a key */
  KbKeyHit tol = kbgeom_hit_test(W, H, 100, kbgeom_panel_top(H) - 2);
  CHECK(tol.kind != KbKeyNone);
}

static void test_edge_clamping(void) {
  /* x=0 clamps to the row's first key; x=W-1 to the last (qwertyuiop) */
  int top = kbgeom_panel_top(H) + KB_PAD;
  KbKeyHit left = kbgeom_hit_test(W, H, 0, top + 5);
  CHECK(left.kind == KbKeyChar && left.ch == 'q' && left.index == 0);
  KbKeyHit right = kbgeom_hit_test(W, H, W - 1, top + 5);
  CHECK(right.kind == KbKeyChar && right.ch == 'p' && right.index == 9);

  /* row 2 delete key: right edge hits del */
  int top2 = kbgeom_panel_top(H) + KB_PAD + 2 * KB_ROW_H;
  KbKeyHit del = kbgeom_hit_test(W, H, W - 1, top2 + 5);
  CHECK(del.kind == KbKeyDelete);

  /* row 3: left half space, right half done */
  int top3 = kbgeom_panel_top(H) + KB_PAD + 3 * KB_ROW_H;
  KbKeyHit space = kbgeom_hit_test(W, H, 20, top3 + 5);
  CHECK(space.kind == KbKeySpace);
  KbKeyHit done = kbgeom_hit_test(W, H, W - 20, top3 + 5);
  CHECK(done.kind == KbKeyDone);
}

static void test_key_rects_inside_panel(void) {
  int panel_top = kbgeom_panel_top(H);
  for (int row = 0; row < KB_ROWS; row++) {
    int count = kbgeom_row_key_count(row);
    for (int i = 0; i < count; i++) {
      KbRect r = kbgeom_key_rect(W, H, row, i);
      CHECK(r.x >= 0);
      CHECK(r.x + r.w <= W);
      CHECK(r.y >= panel_top);
      CHECK(r.y + r.h <= H);
      CHECK(r.w > 1);
      CHECK(r.h > 1);
    }
  }
}

static void test_row1_offset(void) {
  /* row 1 (asdfghjkl) is centred: starts at unit 1, not 0 */
  KbRect a = kbgeom_key_rect(W, H, 1, 0);
  KbRect q = kbgeom_key_rect(W, H, 0, 0);
  CHECK(a.x > q.x);
  /* ...and its right edge stops one unit short of the screen edge */
  KbRect l = kbgeom_key_rect(W, H, 1, 8);
  KbRect p = kbgeom_key_rect(W, H, 0, 9);
  CHECK(l.x + l.w < p.x + p.w);
}

int main(void) {
  test_panel_geometry();
  test_every_key_center_hits_itself();
  test_key_characters();
  test_outside_panel();
  test_edge_clamping();
  test_key_rects_inside_panel();
  test_row1_offset();

  if (g_failures == 0) {
    printf("kbgeom: all %d checks passed\n", g_checks);
    return 0;
  }
  printf("kbgeom: %d of %d checks FAILED\n", g_failures, g_checks);
  return 1;
}