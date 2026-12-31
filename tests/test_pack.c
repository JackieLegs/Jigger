/*
 * Host unit tests for the Jigger pack parser (JIGGER1/JIGGER2).
 * Build & run:  see tools/run-c-tests.sh
 */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pack.h"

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

typedef struct {
  char events[48][224];
  int count;
} Recorder;

static void record(Recorder *r, const char *fmt, const char *value) {
  if (r->count < 48) {
    snprintf(r->events[r->count], sizeof(r->events[0]), fmt, value);
    r->count++;
  }
}

static void rec_recipe(const char *name, const char *category, bool favorite,
                       void *ctx) {
  Recorder *r = (Recorder *)ctx;
  if (r->count < 48) {
    snprintf(r->events[r->count], sizeof(r->events[0]), "R|%s|%s|%d", name,
             category, favorite ? 1 : 0);
    r->count++;
  }
}
static void rec_ingredient(const char *text, void *ctx) {
  record((Recorder *)ctx, "I|%s", text);
}
static void rec_step(const char *text, void *ctx) {
  record((Recorder *)ctx, "S|%s", text);
}

static const PackHandlers k_recorders = {
    .recipe = rec_recipe,
    .ingredient = rec_ingredient,
    .step = rec_step,
};

static char g_scratch[PACK_LINE_MAX];
static char g_cat_scratch[PACK_CATEGORY_MAX + 1];

static bool parse_ok(const char *text, Recorder *out) {
  return pack_parse(text, g_scratch, sizeof(g_scratch),
                    out ? &k_recorders : NULL, out, g_cat_scratch);
}

static void test_valid_pack(void) {
  const char *text =
      "JIGGER1\n"
      "# Old Fashioned\n"
      "@ 2 oz bourbon\n"
      "@ 1 sugar cube\n"
      "> Muddle the sugar with bitters.\n"
      "> Add ice, stir and strain.\n"
      "# Negroni\n"
      "@ 1 oz gin\n"
      "> Stir with ice, strain over ice.\n";
  Recorder r = {0};
  CHECK(parse_ok(text, &r));
  CHECK(r.count == 8);
  CHECK(strcmp(r.events[0], "R|Old Fashioned||0") == 0);
  CHECK(strcmp(r.events[1], "I|2 oz bourbon") == 0);
  CHECK(strcmp(r.events[2], "I|1 sugar cube") == 0);
  CHECK(strcmp(r.events[3], "S|Muddle the sugar with bitters.") == 0);
  CHECK(strcmp(r.events[4], "S|Add ice, stir and strain.") == 0);
  CHECK(strcmp(r.events[5], "R|Negroni||0") == 0);
  CHECK(strcmp(r.events[6], "I|1 oz gin") == 0);
  CHECK(strcmp(r.events[7], "S|Stir with ice, strain over ice.") == 0);
}

static void test_magic_only(void) {
  Recorder r = {0};
  CHECK(parse_ok("JIGGER1\n", &r));
  CHECK(r.count == 0);
  CHECK(parse_ok("JIGGER1", &r) == true);
  CHECK(parse_ok("JIGGER2", &r) == true);
}

static void test_bad_magic(void) {
  Recorder r = {0};
  CHECK(parse_ok("JIGGER3\n# X\n", &r) == false);
  CHECK(parse_ok("JIGGERX\n# X\n", &r) == false);
  CHECK(parse_ok("NOPE\n", &r) == false);
  CHECK(parse_ok("# X\n", &r) == false);
  CHECK(parse_ok("", &r) == false);
  CHECK(parse_ok("JIGGER1x\n", &r) == false);
}

static void test_structure_errors(void) {
  Recorder r = {0};
  /* Ingredient before any recipe */
  CHECK(parse_ok("JIGGER1\n@ 2 oz bourbon\n", &r) == false);
  /* Step before any recipe */
  CHECK(parse_ok("JIGGER1\n> stir\n", &r) == false);
  /* Unknown marker */
  CHECK(parse_ok("JIGGER1\n% 2 oz bourbon\n", &r) == false);
  /* Empty value */
  CHECK(parse_ok("JIGGER1\n#\n", &r) == false);
  CHECK(parse_ok("JIGGER1\n# X\n@\n", &r) == false);
}

/* Build "JIGGER1\n<prefix><fill>\n" and return it in `out` (sized `out_size`). */
static void make_pack(char *out, size_t out_size, const char *prefix,
                      char fill, size_t fill_len) {
  size_t used = (size_t)snprintf(out, out_size, "JIGGER1\n%s", prefix);
  for (size_t i = 0; i < fill_len && used + 1 < out_size; i++) {
    out[used++] = fill;
  }
  out[used] = '\0';
}

static void test_limits(void) {
  char text[512];
  Recorder r = {0};

  /* Name exactly at the limit is fine; one over is rejected. */
  make_pack(text, sizeof(text), "# ", 'n', PACK_NAME_MAX);
  CHECK(parse_ok(text, &r) == true);
  make_pack(text, sizeof(text), "# ", 'n', PACK_NAME_MAX + 1);
  CHECK(parse_ok(text, &r) == false);

  /* Ingredient at the limit is fine; one over is rejected. */
  make_pack(text, sizeof(text), "# X\n@ ", 'i', PACK_INGREDIENT_MAX);
  CHECK(parse_ok(text, &r) == true);
  make_pack(text, sizeof(text), "# X\n@ ", 'i', PACK_INGREDIENT_MAX + 1);
  CHECK(parse_ok(text, &r) == false);

  /* Step at the limit is fine; one over is rejected. */
  make_pack(text, sizeof(text), "# X\n> ", 's', PACK_STEP_MAX);
  CHECK(parse_ok(text, &r) == true);
  make_pack(text, sizeof(text), "# X\n> ", 's', PACK_STEP_MAX + 1);
  CHECK(parse_ok(text, &r) == false);

  /* Category at the limit is fine; one over is rejected. */
  make_pack(text, sizeof(text), "! ", 'c', PACK_CATEGORY_MAX);
  strncat(text, "\n# X\n", sizeof(text) - strlen(text) - 1);
  CHECK(parse_ok(text, &r) == true);
  make_pack(text, sizeof(text), "! ", 'c', PACK_CATEGORY_MAX + 1);
  strncat(text, "\n# X\n", sizeof(text) - strlen(text) - 1);
  CHECK(parse_ok(text, &r) == false);
}

static void test_crlf_and_blanks(void) {
  const char *text =
      "JIGGER1\r\n"
      "\r\n"
      "# Mojito\r\n"
      "@ 2 oz white rum\r\n"
      "\r\n"
      "> Muddle mint.\r\n";
  Recorder r = {0};
  CHECK(parse_ok(text, &r));
  CHECK(r.count == 3);
  CHECK(strcmp(r.events[1], "I|2 oz white rum") == 0);
  CHECK(strcmp(r.events[2], "S|Muddle mint.") == 0);
}

static void test_no_trailing_newline(void) {
  const char *text = "JIGGER1\n# X\n@ a";
  Recorder r = {0};
  CHECK(parse_ok(text, &r));
  CHECK(r.count == 2);
}

static void test_text_not_modified(void) {
  char text[] =
      "JIGGER1\n"
      "# X\n"
      "@ a\n"
      "> b\n";
  char copy[sizeof(text)];
  memcpy(copy, text, sizeof(text));
  Recorder r = {0};
  CHECK(parse_ok(text, &r));
  CHECK(memcmp(text, copy, sizeof(text)) == 0);
}

static void test_value_with_marker_chars(void) {
  const char *text =
      "JIGGER1\n"
      "# X\n"
      "@ #1 oz rum (value may contain markers)\n"
      "> Stir, then > and # are fine inside values.\n";
  Recorder r = {0};
  CHECK(parse_ok(text, &r));
  CHECK(r.count == 3);
  CHECK(strcmp(r.events[1], "I|#1 oz rum (value may contain markers)") == 0);
}

static void test_null_handlers_ok(void) {
  const char *text = "JIGGER1\n# X\n@ a\n> b\n";
  CHECK(parse_ok(text, NULL) == true);
}

static void test_scratch_too_small(void) {
  char small[8];
  char cats[PACK_CATEGORY_MAX + 1];
  const char *text = "JIGGER1\n# X\n";
  CHECK(pack_parse(text, small, sizeof(small), NULL, NULL, cats) == false);
}

static void test_count_recipes(void) {
  const char *text = "JIGGER1\n# A\n@ x\n# B\n> y\n# C\n";
  CHECK(pack_count_recipes(text, g_scratch, sizeof(g_scratch)) == 3);
  CHECK(pack_count_recipes("JIGGER1\n", g_scratch, sizeof(g_scratch)) == 0);
  CHECK(pack_count_recipes("bad\n", g_scratch, sizeof(g_scratch)) == -1);
  CHECK(pack_count_recipes("JIGGER1\n@ orphan\n", g_scratch,
                           sizeof(g_scratch)) == -1);
}

/* ---- JIGGER2: categories and favorites ---- */

static void test_category_and_favorite(void) {
  const char *text =
      "JIGGER2\n"
      "! Classics\n"
      "*\n"
      "# Old Fashioned\n"
      "@ 2 oz bourbon\n"
      "# Negroni\n"
      "! Classics\n"
      "# Martini\n"
      "@ 2.5 oz gin\n";
  Recorder r = {0};
  CHECK(parse_ok(text, &r));
  CHECK(r.count == 5);
  CHECK(strcmp(r.events[0], "R|Old Fashioned|Classics|1") == 0);
  CHECK(strcmp(r.events[1], "I|2 oz bourbon") == 0);
  /* Modifiers reset after the recipe: plain Negroni, then categorized
   * (but not favorite) Martini. */
  CHECK(strcmp(r.events[2], "R|Negroni||0") == 0);
  CHECK(strcmp(r.events[3], "R|Martini|Classics|0") == 0);
}

static void test_modifier_order_and_reset(void) {
  const char *text =
      "JIGGER2\n"
      "*\n"
      "! Tiki\n"
      "\n" /* blank lines do not consume modifiers */
      "# Mai Tai\n"
      "@ 1 oz aged rum\n";
  Recorder r = {0};
  CHECK(parse_ok(text, &r));
  CHECK(r.count == 2);
  CHECK(strcmp(r.events[0], "R|Mai Tai|Tiki|1") == 0);
}

static void test_modifier_errors(void) {
  Recorder r = {0};
  CHECK(parse_ok("JIGGER2\n! Classics\n#\n", &r) == false); /* empty name */
  CHECK(parse_ok("JIGGER2\n!\n# X\n", &r) == false);        /* empty category */
  CHECK(parse_ok("JIGGER2\n* yes\n# X\n", &r) == false);    /* '*' takes no value */
  CHECK(parse_ok("JIGGER2\n! Classics\n@ a\n", &r) == false); /* modifier, no recipe */
  CHECK(parse_ok("JIGGER2\n! Classics\n> stir\n", &r) == false);
  /* Modifier waiting inside a recipe, then an ingredient: the modifier
   * was meant for the NEXT recipe line, so this is corrupt. */
  CHECK(parse_ok("JIGGER2\n# X\n@ a\n! Classics\n@ b\n", &r) == false);
  /* A second '!' replaces the first pending category. */
  CHECK(parse_ok("JIGGER2\n! First\n! Second\n# X\n", &r) == true);
  r.count = 0;
  CHECK(parse_ok("JIGGER2\n! First\n! Second\n# X\n", &r) == true);
  CHECK(strcmp(r.events[0], "R|X|Second|0") == 0);
}

static void test_jigger1_with_modifier_marker(void) {
  /* '!' is a valid marker in both versions; a JIGGER1 pack carrying one
   * still parses (the pending category is simply never consumed). */
  const char *text = "JIGGER1\n# X\n! cat\n";
  Recorder r = {0};
  CHECK(parse_ok(text, &r));
  CHECK(r.count == 1);
  CHECK(strcmp(r.events[0], "R|X||0") == 0);
}

/* ---- pack_toggle_favorite ---- */

static void test_toggle_favorite(void) {
  char buf[256];
  const char *src =
      "JIGGER2\n"
      "! Classics\n"
      "# Old Fashioned\n"
      "@ 2 oz bourbon\n"
      "# Negroni\n"
      "@ 1 oz gin\n";
  int len = (int)strlen(src);
  memcpy(buf, src, (size_t)len + 1);

  /* Favorite the second recipe (ordinal 1). */
  int result = pack_toggle_favorite(buf, &len, 1);
  CHECK(result == 1);
  Recorder r = {0};
  CHECK(parse_ok(buf, &r));
  CHECK(r.count == 4);
  CHECK(strcmp(r.events[0], "R|Old Fashioned|Classics|0") == 0);
  CHECK(strcmp(r.events[2], "R|Negroni||1") == 0);
  int len_fav = len;

  /* The '*' went in directly before the '# Negroni' line. */
  char *negroni = strstr(buf, "# Negroni");
  CHECK(negroni != NULL);
  CHECK(negroni >= buf + 2);
  CHECK(negroni[-2] == '*' && negroni[-1] == '\n');

  /* Toggle again: back to the original pack, byte for byte. */
  result = pack_toggle_favorite(buf, &len, 1);
  CHECK(result == 0);
  CHECK(len == len_fav - 2);
  CHECK(memcmp(buf, src, (size_t)len) == 0);
  CHECK(parse_ok(buf, &r) == true);

  /* Favorite the first recipe too (previous line is the magic). */
  result = pack_toggle_favorite(buf, &len, 0);
  CHECK(result == 1);
  r.count = 0;
  CHECK(parse_ok(buf, &r));
  CHECK(strcmp(r.events[0], "R|Old Fashioned|Classics|1") == 0);

  /* Out-of-range ordinal is rejected and changes nothing. */
  int len_before = len;
  CHECK(pack_toggle_favorite(buf, &len, 64) == -1);
  CHECK(len == len_before);
  CHECK(pack_toggle_favorite(buf, &len, -1) == -1);
}

int main(void) {
  test_valid_pack();
  test_magic_only();
  test_bad_magic();
  test_structure_errors();
  test_limits();
  test_crlf_and_blanks();
  test_no_trailing_newline();
  test_text_not_modified();
  test_value_with_marker_chars();
  test_null_handlers_ok();
  test_scratch_too_small();
  test_count_recipes();
  test_category_and_favorite();
  test_modifier_order_and_reset();
  test_modifier_errors();
  test_jigger1_with_modifier_marker();
  test_toggle_favorite();

  if (g_failures == 0) {
    printf("pack: all %d checks passed\n", g_checks);
    return 0;
  }
  printf("pack: %d of %d checks FAILED\n", g_failures, g_checks);
  return 1;
}