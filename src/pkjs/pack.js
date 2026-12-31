'use strict';

/*
 * Jigger recipe pack: normalization + JIGGER1 wire serialization.
 *
 * Pure CommonJS module: no PebbleKit references, so it is unit-testable
 * with `node --test` (tests/pack.test.js). The watch side parses the
 * JIGGER1 format with src/c/pack.c; the limits below MUST match the
 * PACK_*_MAX constants there (the test suite enforces this).
 *
 * All length checks are UTF-8 byte counts, because the C parser counts
 * bytes and AppMessage carries the text as bytes.
 */

var MAGIC = 'JIGGER2';

/* Keep in sync with src/c/pack.h */
var LIMITS = {
  name: 40,
  category: 24,
  ingredient: 64,
  step: 140
};

var MAX_RECIPES = 128;
var MAX_PACK_BYTES = 32768;

/*
 * AppMessage chunks. The guaranteed inbox is 124 bytes for the whole
 * dictionary, so keep the data payload small (key + overhead included).
 */
var CHUNK_TEXT_SIZE = 80;

/* UTF-8 byte length of the code unit(s) starting at index i. */
function charBytesAt(str, i) {
  var c = str.charCodeAt(i);
  if (c < 0x80) return 1;
  if (c < 0x800) return 2;
  if (c >= 0xd800 && c < 0xdc00) return 4; /* high surrogate: pair follows */
  if (c >= 0xdc00 && c < 0xe000) return 0; /* low surrogate: counted above */
  return 3;
}

function utf8Length(str) {
  var bytes = 0;
  for (var i = 0; i < str.length; i++) {
    bytes += charBytesAt(str, i);
  }
  return bytes;
}

/* Strip control characters (incl. NUL), collapse whitespace runs, trim. */
function cleanText(value) {
  if (value === null || value === undefined) return '';
  return String(value)
    .replace(/[\u0000-\u001f\u007f]+/g, ' ')
    .replace(/\s+/g, ' ')
    .trim();
}

/* Truncate to a UTF-8 byte budget, never splitting a code point. */
function truncateBytes(str, limit) {
  if (utf8Length(str) <= limit) return str;
  var bytes = 0;
  var i = 0;
  while (i < str.length) {
    var n = charBytesAt(str, i);
    if (n === 0) { i++; continue; } /* low surrogate of a pair */
    if (bytes + n > limit) break;
    bytes += n;
    i += (n === 4) ? 2 : 1;
  }
  return str.slice(0, i);
}

/*
 * Split text into pieces of at most `limit` UTF-8 bytes, preferring word
 * boundaries. Long single words are hard-split. Used to keep every wire
 * line inside the C parser's limits without losing information.
 */
function splitLong(text, limit) {
  text = cleanText(text);
  if (!text) return [];
  if (utf8Length(text) <= limit) return [text];

  var parts = [];
  var rest = text;
  while (utf8Length(rest) > limit) {
    /* How many code units fit in `limit` bytes? */
    var bytes = 0;
    var idx = 0;
    while (idx < rest.length) {
      var n = charBytesAt(rest, idx);
      if (n === 0) { idx++; continue; }
      if (bytes + n > limit) break;
      bytes += n;
      idx += (n === 4) ? 2 : 1;
    }
    /* Prefer the last space inside the fitted prefix. */
    var space = rest.lastIndexOf(' ', idx);
    var cut = space > 0 ? space : idx;
    if (cut <= 0) cut = idx > 0 ? idx : 1; /* never make no progress */
    parts.push(rest.slice(0, cut));
    rest = rest.slice(cut).replace(/^ +/, '');
  }
  if (rest) parts.push(rest);
  return parts;
}

function normalizeList(items, limit) {
  var list = Array.isArray(items) ? items : [items];
  var out = [];
  for (var i = 0; i < list.length; i++) {
    var parts = splitLong(list[i], limit);
    for (var j = 0; j < parts.length; j++) out.push(parts[j]);
  }
  return out;
}

/*
 * Validate + normalize one recipe. Accepts loose input: a single string
 * for ingredients/steps, missing steps, extra fields (ignored).
 * Returns {ok, errors, recipe}.
 */
function normalizeRecipe(input, index) {
  var where = 'recipe #' + (index + 1);
  if (!input || typeof input !== 'object' || Array.isArray(input)) {
    return { ok: false, errors: [where + ' is not an object'], recipe: null };
  }
  var name = truncateBytes(cleanText(input.name), LIMITS.name);
  if (!name) {
    return { ok: false, errors: [where + ' has no name'], recipe: null };
  }
  var errors = [];
  var ingredients = normalizeList(input.ingredients, LIMITS.ingredient);
  if (ingredients.length === 0) {
    errors.push('recipe "' + name + '" has no ingredients');
  }
  var steps = normalizeList(input.steps, LIMITS.step);
  return {
    ok: errors.length === 0,
    errors: errors,
    recipe: {
      name: name,
      category: truncateBytes(cleanText(input.category), LIMITS.category),
      favorite: input.favorite === true || input.favorite === 'true' ||
                input.favorite === 1 || input.favorite === '1',
      ingredients: ingredients,
      steps: steps
    }
  };
}

/*
 * Normalize an imported pack. Accepts:
 *   {version?, recipes: [...]}, [...recipes], or a single recipe object.
 * Returns {ok, errors, recipes}.
 */
function normalizePack(input) {
  var list;
  if (Array.isArray(input)) {
    list = input;
  } else if (input && typeof input === 'object' && Array.isArray(input.recipes)) {
    list = input.recipes;
  } else if (input && typeof input === 'object' &&
             (input.name || input.ingredients || input.steps)) {
    list = [input];
  } else {
    return {
      ok: false,
      errors: ['expected {"recipes": [...]}, a recipe array, or one recipe object'],
      recipes: []
    };
  }

  var recipes = [];
  var errors = [];
  for (var i = 0; i < list.length; i++) {
    var result = normalizeRecipe(list[i], i);
    if (!result.ok) {
      errors = errors.concat(result.errors);
      continue;
    }
    recipes.push(result.recipe);
  }

  if (recipes.length > MAX_RECIPES) {
    errors.push('too many recipes (' + recipes.length + ', max ' + MAX_RECIPES + ')');
    recipes = recipes.slice(0, MAX_RECIPES);
  }
  var text = serialize(recipes);
  if (utf8Length(text) > MAX_PACK_BYTES) {
    errors.push('pack too large (' + utf8Length(text) + ' bytes, max ' +
                MAX_PACK_BYTES + '); remove some recipes');
  }
  return { ok: errors.length === 0, errors: errors, recipes: recipes };
}

function serializeRecipe(recipe) {
  var lines = [];
  /* Modifiers apply to the recipe line that follows (JIGGER2). */
  if (recipe.category) {
    lines.push('! ' + recipe.category);
  }
  if (recipe.favorite) {
    lines.push('*');
  }
  lines.push('# ' + recipe.name);
  var i;
  for (i = 0; i < recipe.ingredients.length; i++) {
    lines.push('@ ' + recipe.ingredients[i]);
  }
  for (i = 0; i < recipe.steps.length; i++) {
    lines.push('> ' + recipe.steps[i]);
  }
  return lines.join('\n');
}

/* Serialize normalized recipes to JIGGER1 wire text. */
function serialize(recipes) {
  var out = [];
  for (var i = 0; i < recipes.length; i++) {
    out.push(serializeRecipe(recipes[i]));
  }
  return MAGIC + '\n' + out.join('\n') + '\n';
}

/* Parse user-pasted import text (JSON) and normalize it. */
function parseImportText(text) {
  var parsed;
  try {
    parsed = JSON.parse(text);
  } catch (e) {
    return { ok: false, errors: ['not valid JSON: ' + (e && e.message ? e.message : e)], recipes: [] };
  }
  return normalizePack(parsed);
}

/*
 * Split wire text into AppMessage-safe chunks of at most CHUNK_TEXT_SIZE
 * UTF-8 bytes each, never splitting a code point. Concatenating the
 * `data` fields in index order reassembles the original text.
 */
function chunkText(text, size) {
  var limit = size || CHUNK_TEXT_SIZE;
  var chunks = [];
  var cur = '';
  var curBytes = 0;
  for (var i = 0; i < text.length; i++) {
    var n = charBytesAt(text, i);
    if (n === 0) { cur += text[i]; continue; } /* low surrogate */
    if (curBytes + n > limit && cur) {
      chunks.push({ index: chunks.length, data: cur });
      cur = '';
      curBytes = 0;
    }
    cur += text[i];
    if (n === 4) {
      i++; /* include the low surrogate */
      if (i < text.length) cur += text[i];
    }
    curBytes += n;
  }
  if (cur) chunks.push({ index: chunks.length, data: cur });
  return chunks;
}

var api = {
  MAGIC: MAGIC,
  LIMITS: LIMITS,
  MAX_RECIPES: MAX_RECIPES,
  MAX_PACK_BYTES: MAX_PACK_BYTES,
  CHUNK_TEXT_SIZE: CHUNK_TEXT_SIZE,
  charBytesAt: charBytesAt,
  utf8Length: utf8Length,
  cleanText: cleanText,
  truncateBytes: truncateBytes,
  splitLong: splitLong,
  normalizeRecipe: normalizeRecipe,
  normalizePack: normalizePack,
  serializeRecipe: serializeRecipe,
  serialize: serialize,
  parseImportText: parseImportText,
  chunkText: chunkText
};

/*
 * Dual export: CommonJS for the PebbleKit JS bundle and the node tests,
 * browser global for config/index.html (which loads this same file, so
 * the hosted page and the phone share one validation implementation).
 */
if (typeof module !== 'undefined' && module.exports) {
  module.exports = api;
}
if (typeof window !== 'undefined') {
  window.JiggerPack = api;
}