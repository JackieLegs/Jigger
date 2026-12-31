/*
 * Host debug tool: read a JIGGER1 pack from stdin, print parsed events.
 *
 *   R|name    recipe
 *   I|text    ingredient
 *   S|text    instruction step
 *
 * Used by tools/run-c-tests.sh to verify that the PebbleKit JS
 * serializer and the C parser agree on the wire format.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pack.h"

static void print_recipe(const char *name, void *ctx) {
  (void)ctx;
  printf("R|%s\n", name);
}
static void print_ingredient(const char *text, void *ctx) {
  (void)ctx;
  printf("I|%s\n", text);
}
static void print_step(const char *text, void *ctx) {
  (void)ctx;
  printf("S|%s\n", text);
}

int main(void) {
  /* Read all of stdin (host tool: malloc is fine here). */
  size_t cap = 65536;
  char *text = (char *)malloc(cap);
  if (!text) {
    fprintf(stderr, "out of memory\n");
    return 2;
  }
  size_t len = 0;
  for (;;) {
    if (len + 1 >= cap) {
      cap *= 2;
      char *bigger = (char *)realloc(text, cap);
      if (!bigger) {
        fprintf(stderr, "out of memory\n");
        return 2;
      }
      text = bigger;
    }
    int c = fgetc(stdin);
    if (c == EOF) break;
    text[len++] = (char)c;
  }
  text[len] = '\0';

  static char scratch[PACK_LINE_MAX];
  PackHandlers handlers = {
      .recipe = print_recipe,
      .ingredient = print_ingredient,
      .step = print_step,
  };
  if (!pack_parse(text, scratch, sizeof(scratch), &handlers, NULL)) {
    fprintf(stderr, "PARSE ERROR\n");
    return 1;
  }
  return 0;
}