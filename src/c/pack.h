#ifndef JIGGER_PACK_H
#define JIGGER_PACK_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Jigger recipe "pack" wire format.
 *
 * A pack is a small line-oriented text format produced by the PebbleKit JS
 * side (src/pkjs/pack.js) and consumed by the watch. It is deliberately
 * dependency-free so the parser below can be unit-tested on the host.
 *
 *   JIGGER1                     <- magic, always the first line
 *   # Old Fashioned             <- '#' starts a recipe (name, <= PACK_NAME_MAX)
 *   @ 2 oz bourbon              <- '@' ingredient of the current recipe
 *   @ 1 sugar cube
 *   > Muddle the sugar...       <- '>' instruction step of the current recipe
 *   > Add bourbon and stir...
 *
 * Rules enforced by pack_parse():
 *   - The first line must be exactly "JIGGER1".
 *   - Every other non-empty line starts with '#', '@' or '>', optionally
 *     followed by a single space.
 *   - '#' lines carry a non-empty name of at most PACK_NAME_MAX bytes.
 *   - '@' and '>' lines carry a non-empty value of at most
 *     PACK_INGREDIENT_MAX / PACK_STEP_MAX bytes and require a current
 *     recipe (a preceding '#' line).
 *   - Blank lines are ignored. The serializer never emits values longer
 *     than the limits (it splits long text), so well-formed packs always
 *     parse; over-long values mean a corrupted or hand-edited pack.
 *
 * pack_parse() does not modify `text`. Each line's value is copied into the
 * caller-provided `scratch` buffer before its handler runs, so handlers may
 * use the pointer only until the next handler call (copy what you keep).
 */

#define PACK_NAME_MAX 40        /* bytes, excluding NUL */
#define PACK_INGREDIENT_MAX 64  /* bytes, excluding NUL */
#define PACK_STEP_MAX 140       /* bytes, excluding NUL */

/* Largest possible line: marker + space + longest value + NUL. */
#define PACK_LINE_MAX (2 + PACK_STEP_MAX + 1)

typedef struct {
  /* Called when a new recipe starts; `name` points into `scratch`. */
  void (*recipe)(const char *name, void *ctx);
  /* Called for each ingredient of the current recipe. */
  void (*ingredient)(const char *text, void *ctx);
  /* Called for each instruction step of the current recipe. */
  void (*step)(const char *text, void *ctx);
} PackHandlers;

/*
 * Parse a JIGGER1 pack. Any handler may be NULL (skipped).
 *
 * Returns true if the whole pack is well-formed. On false, parsing stopped
 * at the first malformed line; handlers already invoked were called.
 * `scratch` must hold at least PACK_LINE_MAX bytes.
 */
bool pack_parse(const char *text, char *scratch, size_t scratch_size,
                const PackHandlers *handlers, void *ctx);

/*
 * Count recipes in a pack. Returns -1 if the pack is malformed.
 */
int pack_count_recipes(const char *text, char *scratch, size_t scratch_size);

#endif /* JIGGER_PACK_H */