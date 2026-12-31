#include "pack.h"

#include <string.h>

#define PACK_MAGIC "JIGGER1"
#define PACK_MAGIC_LEN (sizeof(PACK_MAGIC) - 1)

bool pack_parse(const char *text, char *scratch, size_t scratch_size,
                const PackHandlers *handlers, void *ctx) {
  if (!text || !scratch || scratch_size < PACK_LINE_MAX) {
    return false;
  }

  const char *p = text;

  /* Skip leading blank/whitespace lines before the magic. */
  for (;;) {
    while (*p == ' ' || *p == '\t' || *p == '\r') p++;
    if (*p == '\n') {
      p++;
      continue;
    }
    break;
  }
  if (strncmp(p, PACK_MAGIC, PACK_MAGIC_LEN) != 0) {
    return false;
  }
  p += PACK_MAGIC_LEN;
  if (*p == '\r') p++; /* tolerate CRLF after the magic */
  if (*p != '\0' && *p != '\n') {
    return false; /* magic must occupy its whole line */
  }

  bool in_recipe = false;

  for (;;) {
    while (*p == ' ' || *p == '\t' || *p == '\r') p++;
    if (*p == '\0') break;
    if (*p == '\n') {
      p++;
      continue; /* blank line */
    }

    const char marker = *p++;
    if (marker != '#' && marker != '@' && marker != '>') {
      return false; /* unknown line type */
    }
    if (*p == ' ') p++; /* one optional space after the marker */

    const char *value_start = p;
    while (*p != '\0' && *p != '\n') p++;
    size_t vlen = (size_t)(p - value_start);

    /* Defensively drop a single trailing CR so CRLF input still parses. */
    if (vlen > 0 && value_start[vlen - 1] == '\r') {
      vlen--;
    }

    size_t limit;
    if (marker == '#') {
      limit = PACK_NAME_MAX;
    } else if (marker == '@') {
      limit = PACK_INGREDIENT_MAX;
    } else {
      limit = PACK_STEP_MAX;
    }

    if (vlen == 0 || vlen > limit) {
      return false; /* empty or over-long value: corrupted pack */
    }
    if (marker != '#' && !in_recipe) {
      return false; /* ingredient/step before any recipe */
    }

    /* Copy the value so handlers get a NUL-terminated string. */
    memcpy(scratch, value_start, vlen);
    scratch[vlen] = '\0';

    if (marker == '#') {
      in_recipe = true;
      if (handlers && handlers->recipe) handlers->recipe(scratch, ctx);
    } else if (marker == '@') {
      if (handlers && handlers->ingredient) handlers->ingredient(scratch, ctx);
    } else {
      if (handlers && handlers->step) handlers->step(scratch, ctx);
    }

    if (*p == '\0') break;
    p++; /* step over the '\n' */
  }
  return true;
}

static void count_recipe_cb(const char *name, void *ctx) {
  (void)name;
  (*(int *)ctx)++;
}

int pack_count_recipes(const char *text, char *scratch, size_t scratch_size) {
  int count = 0;
  PackHandlers handlers = {
      .recipe = count_recipe_cb,
      .ingredient = NULL,
      .step = NULL,
  };
  if (!pack_parse(text, scratch, scratch_size, &handlers, &count)) {
    return -1;
  }
  return count;
}