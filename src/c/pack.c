#include "pack.h"

#include <string.h>

#define PACK_MAGIC_PREFIX "JIGGER"
#define PACK_MAGIC_PREFIX_LEN 6

bool pack_parse(const char *text, char *scratch, size_t scratch_size,
                const PackHandlers *handlers, void *ctx,
                char *category_scratch) {
  if (!text || !scratch || scratch_size < PACK_LINE_MAX ||
      !category_scratch) {
    return false;
  }
  category_scratch[0] = '\0'; /* no pending category */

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
  if (strncmp(p, PACK_MAGIC_PREFIX, PACK_MAGIC_PREFIX_LEN) != 0) {
    return false;
  }
  p += PACK_MAGIC_PREFIX_LEN;
  if (*p != '1' && *p != '2') {
    return false; /* unknown pack version */
  }
  p++;
  if (*p == '\r') p++; /* tolerate CRLF after the magic */
  if (*p != '\0' && *p != '\n') {
    return false; /* magic must occupy its whole line */
  }

  bool in_recipe = false;
  bool pending_favorite = false;

  for (;;) {
    while (*p == ' ' || *p == '\t' || *p == '\r') p++;
    if (*p == '\0') break;
    if (*p == '\n') {
      p++;
      continue; /* blank line */
    }

    const char marker = *p++;
    if (marker != '#' && marker != '@' && marker != '>' &&
        marker != '!' && marker != '*') {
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

    if (marker == '#') {
      if (vlen == 0 || vlen > PACK_NAME_MAX) {
        return false; /* empty or over-long name */
      }
      memcpy(scratch, value_start, vlen);
      scratch[vlen] = '\0';
      in_recipe = true;
      if (handlers && handlers->recipe) {
        handlers->recipe(scratch, category_scratch, pending_favorite, ctx);
      }
      /* Modifiers are consumed by this recipe. */
      category_scratch[0] = '\0';
      pending_favorite = false;
    } else if (marker == '@' || marker == '>') {
      const size_t limit =
          (marker == '@') ? PACK_INGREDIENT_MAX : PACK_STEP_MAX;
      if (vlen == 0 || vlen > limit) {
        return false; /* empty or over-long value */
      }
      if (!in_recipe) {
        return false; /* ingredient/step before any recipe */
      }
      if (pending_favorite || category_scratch[0] != '\0') {
        return false; /* a modifier was waiting for a recipe line */
      }
      memcpy(scratch, value_start, vlen);
      scratch[vlen] = '\0';
      if (marker == '@') {
        if (handlers && handlers->ingredient) {
          handlers->ingredient(scratch, ctx);
        }
      } else {
        if (handlers && handlers->step) handlers->step(scratch, ctx);
      }
    } else if (marker == '!') {
      if (vlen == 0 || vlen > PACK_CATEGORY_MAX) {
        return false; /* empty or over-long category */
      }
      memcpy(category_scratch, value_start, vlen);
      category_scratch[vlen] = '\0';
    } else { /* '*' */
      if (vlen != 0) {
        return false; /* '*' takes no value */
      }
      pending_favorite = true;
    }

    if (*p == '\0') break;
    p++; /* step over the '\n' */
  }
  return true;
}

static void count_recipe_cb(const char *name, const char *category,
                            bool favorite, void *ctx) {
  (void)name;
  (void)category;
  (void)favorite;
  (*(int *)ctx)++;
}

int pack_count_recipes(const char *text, char *scratch, size_t scratch_size) {
  char category_scratch[PACK_CATEGORY_MAX + 1];
  int count = 0;
  PackHandlers handlers = {
      .recipe = count_recipe_cb,
      .ingredient = NULL,
      .step = NULL,
  };
  if (!pack_parse(text, scratch, scratch_size, &handlers, &count,
                  category_scratch)) {
    return -1;
  }
  return count;
}

int pack_toggle_favorite(char *buf, int *len, int ordinal) {
  if (!buf || !len || ordinal < 0 || *len < 0) {
    return -1;
  }
  const int n = *len;

  /* Walk the lines; locate the ordinal-th line starting with '#', and
   * remember the previous line's bounds. */
  int pos = 0;
  int seen = 0;
  int prev_start = -1, prev_end = -1;
  int found_start = -1;
  while (pos < n) {
    int e = pos;
    while (e < n && buf[e] != '\n') e++;
    if (e > pos && buf[pos] == '#') {
      if (seen == ordinal) {
        found_start = pos;
        break;
      }
      seen++;
    }
    prev_start = pos;
    prev_end = e;
    if (e >= n) break; /* last line without trailing newline */
    pos = e + 1;
  }
  if (found_start < 0) {
    return -1; /* ordinal out of range */
  }

  /* Un-favorite: the previous line is exactly "*". */
  if (prev_start >= 0 && prev_end - prev_start == 1 &&
      buf[prev_start] == '*') {
    const int remove = found_start - prev_start; /* the "*" line + newline */
    memmove(buf + prev_start, buf + found_start, (size_t)(n - found_start));
    *len = n - remove;
    buf[*len] = '\0'; /* the pack stays a valid C string */
    return 0;
  }

  /* Favorite: insert "*\n" directly before the recipe line. */
  const int tail = n - found_start;
  memmove(buf + found_start + 2, buf + found_start, (size_t)tail);
  buf[found_start] = '*';
  buf[found_start + 1] = '\n';
  *len = n + 2;
  buf[*len] = '\0';
  return 1;
}