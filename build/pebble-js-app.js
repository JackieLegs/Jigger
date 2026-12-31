/******/ (function(modules) { // webpackBootstrap
/******/ 	// The module cache
/******/ 	var installedModules = {};
/******/
/******/ 	// The require function
/******/ 	function __webpack_require__(moduleId) {
/******/
/******/ 		// Check if module is in cache
/******/ 		if(installedModules[moduleId])
/******/ 			return installedModules[moduleId].exports;
/******/
/******/ 		// Create a new module (and put it into the cache)
/******/ 		var module = installedModules[moduleId] = {
/******/ 			exports: {},
/******/ 			id: moduleId,
/******/ 			loaded: false
/******/ 		};
/******/
/******/ 		// Execute the module function
/******/ 		modules[moduleId].call(module.exports, module, module.exports, __webpack_require__);
/******/
/******/ 		// Flag the module as loaded
/******/ 		module.loaded = true;
/******/
/******/ 		// Return the exports of the module
/******/ 		return module.exports;
/******/ 	}
/******/
/******/
/******/ 	// expose the modules object (__webpack_modules__)
/******/ 	__webpack_require__.m = modules;
/******/
/******/ 	// expose the module cache
/******/ 	__webpack_require__.c = installedModules;
/******/
/******/ 	// __webpack_public_path__
/******/ 	__webpack_require__.p = "";
/******/
/******/ 	// Load entry module and return exports
/******/ 	return __webpack_require__(0);
/******/ })
/************************************************************************/
/******/ ([
/* 0 */
/***/ (function(module, exports, __webpack_require__) {

	__webpack_require__(1);
	module.exports = __webpack_require__(2);


/***/ }),
/* 1 */
/***/ (function(module, exports) {

	/**
	 * Copyright 2024 Google LLC
	 *
	 * Licensed under the Apache License, Version 2.0 (the "License");
	 * you may not use this file except in compliance with the License.
	 * You may obtain a copy of the License at
	 *
	 *     http://www.apache.org/licenses/LICENSE-2.0
	 *
	 * Unless required by applicable law or agreed to in writing, software
	 * distributed under the License is distributed on an "AS IS" BASIS,
	 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
	 * See the License for the specific language governing permissions and
	 * limitations under the License.
	 */
	
	(function(p) {
	  if (!p === undefined) {
	    console.error('Pebble object not found!?');
	    return;
	  }
	
	  // Aliases:
	  p.on = p.addEventListener;
	  p.off = p.removeEventListener;
	
	  // For Android (WebView-based) pkjs, print stacktrace for uncaught errors:
	  if (typeof window !== 'undefined' && window.addEventListener) {
	    window.addEventListener('error', function(event) {
	      if (event.error && event.error.stack) {
	        console.error('' + event.error + '\n' + event.error.stack);
	      }
	    });
	  }
	
	})(Pebble);


/***/ }),
/* 2 */
/***/ (function(module, exports, __webpack_require__) {

	'use strict';
	
	/*
	 * Jigger — PebbleKit JS (phone side).
	 *
	 * Responsibilities:
	 *   - Answer the watch's RequestRecipes with the current recipe pack
	 *     (user-imported pack from localStorage, or the bundled starter
	 *     library) as index-tagged AppMessage chunks.
	 *   - Receive recipe packs submitted from the hosted config page
	 *     (config/index.html via the webviewclosed event), validate them
	 *     with the shared pack module, persist them to localStorage and
	 *     push them to the watch immediately.
	 *
	 * The watch stores everything it receives in its own persistent
	 * storage, so the app works standalone after the first sync.
	 */
	
	var pack = __webpack_require__(3);
	var starterRecipes = __webpack_require__(4);
	
	var LS_PACK_KEY = 'jigg…k.v1';
	
	/*
	 * URL of the hosted recipe import page (config/index.html from this
	 * repository, served with GitHub Pages — see .github/workflows/pages.yml).
	 * While it is empty the gear icon does nothing; the app keeps working
	 * with the bundled library and the last saved pack.
	 */
	var CONFIG_PAGE_URL = 'https://jackielegs.github.io/Jigger/config/';
	
	function log(message) {
	  console.log('Jigger: ' + message);
	}
	
	function getStoredRecipes() {
	  try {
	    var raw = localStorage.getItem(LS_PACK_KEY);
	    if (!raw) return null;
	    var parsed = pack.parseImportText(raw);
	    if (parsed.ok && parsed.recipes.length > 0) {
	      return parsed.recipes;
	    }
	    log('stored pack is invalid; ignoring it');
	  } catch (e) {
	    log('localStorage read failed: ' + e);
	  }
	  return null;
	}
	
	function currentRecipes() {
	  return getStoredRecipes() || starterRecipes;
	}
	
	var s_sending = false;
	
	/*
	 * Send the current pack to the watch: one AppMessage per chunk, paced
	 * so the outbox never backs up. The watch reassembles by chunk index,
	 * validates, and persists; a gap makes it request a fresh sync.
	 */
	function sendPack() {
	  if (s_sending) {
	    log('send already in progress; skipping');
	    return;
	  }
	  var recipes = currentRecipes();
	  var chunks = pack.chunkText(pack.serialize(recipes), pack.CHUNK_TEXT_SIZE);
	  s_sending = true;
	  var i = 0;
	
	  function sendNext() {
	    if (i >= chunks.length) {
	      s_sending = false;
	      Pebble.sendAppMessage({ PackEnd: 1 });
	      log('sent ' + recipes.length + ' recipes in ' + chunks.length + ' chunks');
	      return;
	    }
	    var chunk = chunks[i++];
	    Pebble.sendAppMessage(
	      { PackIndex: chunk.index, PackData: chunk.data },
	      null,
	      function (err) {
	        s_sending = false;
	        log('send failed at chunk ' + chunk.index + ': ' + JSON.stringify(err));
	      }
	    );
	    setTimeout(sendNext, 30);
	  }
	
	  sendNext();
	}
	
	Pebble.addEventListener('ready', function () {
	  log('ready; ' + currentRecipes().length + ' recipes available');
	});
	
	Pebble.addEventListener('appmessage', function (e) {
	  var payload = (e && e.payload) || {};
	  if (payload.RequestRecipes !== undefined && payload.RequestRecipes !== null) {
	    log('watch requested recipes');
	    sendPack();
	  }
	});
	
	Pebble.addEventListener('showConfiguration', function () {
	  if (CONFIG_PAGE_URL) {
	    Pebble.openURL(CONFIG_PAGE_URL);
	  } else {
	    log('CONFIG_PAGE_URL is not set; config page disabled');
	  }
	});
	
	Pebble.addEventListener('webviewclosed', function (e) {
	  if (!e || !e.response) return;
	  var result;
	  try {
	    result = pack.parseImportText(decodeURIComponent(e.response));
	  } catch (err) {
	    log('config response could not be decoded: ' + err);
	    return;
	  }
	  if (!result.ok) {
	    log('config import rejected: ' + result.errors.join('; '));
	    return;
	  }
	  try {
	    localStorage.setItem(
	      LS_PACK_KEY,
	      JSON.stringify({ version: 1, recipes: result.recipes })
	    );
	  } catch (err) {
	    log('localStorage write failed: ' + err);
	  }
	  log('saved ' + result.recipes.length + ' recipes from the config page');
	  sendPack(); // push to the watch right away if it is running
	});

/***/ }),
/* 3 */
/***/ (function(module, exports) {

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
	
	var MAGIC = 'JIGGER1';
	
	/* Keep in sync with src/c/pack.h */
	var LIMITS = {
	  name: 40,
	  ingredient: 64,
	  step: 140
	};
	
	var MAX_RECIPES = 64;
	var MAX_PACK_BYTES = 8192;
	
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
	    recipe: { name: name, ingredients: ingredients, steps: steps }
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
	  var lines = ['# ' + recipe.name];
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

/***/ }),
/* 4 */
/***/ (function(module, exports) {

	'use strict';
	
	/*
	 * Jigger starter recipe library — bundled with the app so the watch has
	 * drinks to show before the user imports anything.
	 *
	 * This file is the phone-side source of truth for the starter library.
	 * config/recipes.json mirrors it for the hosted config page; the test
	 * suite (tests/pack.test.js) fails if the two drift apart.
	 *
	 * Every recipe must satisfy src/pkjs/pack.js LIMITS (enforced by tests):
	 * name <= 40 bytes, each ingredient <= 64, each step <= 140.
	 */
	
	module.exports = [
	  {
	    name: 'Old Fashioned',
	    ingredients: [
	      '2 oz bourbon',
	      '1 sugar cube',
	      '2 dashes Angostura bitters',
	      '1 splash of water'
	    ],
	    steps: [
	      'Muddle the sugar with the bitters and water until mostly dissolved.',
	      'Add the bourbon and one large ice cube. Stir for 20 seconds.',
	      'Strain over a large cube, or serve straight up. Garnish with orange peel.'
	    ]
	  },
	  {
	    name: 'Daiquiri',
	    ingredients: [
	      '2 oz white rum',
	      '1 oz fresh lime juice',
	      '0.75 oz simple syrup'
	    ],
	    steps: [
	      'Shake everything hard with ice for 10 seconds.',
	      'Double strain into a chilled coupe glass.',
	      'Garnish with a lime wheel, if you like.'
	    ]
	  },
	  {
	    name: 'Margarita',
	    ingredients: [
	      '2 oz blanco tequila',
	      '1 oz fresh lime juice',
	      '0.5 oz orange liqueur',
	      '0.25 oz agave syrup (optional)'
	    ],
	    steps: [
	      'Rub a lime wedge over a chilled glass and dip the rim in salt.',
	      'Shake all ingredients with ice for 10 seconds.',
	      'Strain into the glass. Serve up, or on fresh ice.'
	    ]
	  },
	  {
	    name: 'Negroni',
	    ingredients: [
	      '1 oz gin',
	      '1 oz Campari',
	      '1 oz sweet vermouth'
	    ],
	    steps: [
	      'Add gin, Campari and sweet vermouth to a mixing glass with ice.',
	      'Stir for 20 to 30 seconds until well chilled.',
	      'Strain over a large cube. Garnish with an orange peel.'
	    ]
	  },
	  {
	    name: 'Manhattan',
	    ingredients: [
	      '2 oz rye whiskey',
	      '1 oz sweet vermouth',
	      '2 dashes Angostura bitters'
	    ],
	    steps: [
	      'Stir all ingredients with ice for 20 seconds.',
	      'Strain into a chilled coupe glass.',
	      'Garnish with a brandied cherry.'
	    ]
	  },
	  {
	    name: 'Moscow Mule',
	    ingredients: [
	      '2 oz vodka',
	      '0.5 oz fresh lime juice',
	      '4 oz ginger beer',
	      'Lime wedge, for garnish'
	    ],
	    steps: [
	      'Fill a copper mug or highball with ice.',
	      'Add the vodka and lime juice, then top with ginger beer.',
	      'Stir gently once. Garnish with a lime wedge.'
	    ]
	  },
	  {
	    name: 'Mojito',
	    ingredients: [
	      '2 oz white rum',
	      '0.75 oz fresh lime juice',
	      '0.5 oz simple syrup',
	      '8 to 10 fresh mint leaves',
	      'Soda water'
	    ],
	    steps: [
	      'Gently muddle the mint with the simple syrup and lime juice.',
	      'Fill a highball with crushed ice and add the rum.',
	      'Top with soda water and stir to combine. Garnish with a mint sprig.'
	    ]
	  },
	  {
	    name: 'Whiskey Sour',
	    ingredients: [
	      '2 oz bourbon',
	      '0.75 oz fresh lemon juice',
	      '0.5 oz simple syrup',
	      '1 dash Angostura bitters',
	      '1 egg white (optional)'
	    ],
	    steps: [
	      'If using egg white, dry shake (no ice) for 10 seconds.',
	      'Shake again with ice for 10 seconds.',
	      'Double strain into a chilled glass. Dot with bitters.'
	    ]
	  },
	  {
	    name: 'Cosmopolitan',
	    ingredients: [
	      '1.5 oz citron vodka',
	      '1 oz orange liqueur (triple sec)',
	      '0.5 oz fresh lime juice',
	      '0.5 oz cranberry juice'
	    ],
	    steps: [
	      'Shake all ingredients with ice until well chilled.',
	      'Double strain into a chilled martini glass.',
	      'Garnish with an orange twist.'
	    ]
	  },
	  {
	    name: 'Mai Tai',
	    ingredients: [
	      '1 oz aged Jamaican rum',
	      '1 oz white rum',
	      '0.5 oz orange curacao',
	      '0.5 oz orgeat syrup',
	      '0.75 oz fresh lime juice'
	    ],
	    steps: [
	      'Shake all ingredients with crushed ice until the tin frosts.',
	      'Pour unstrained into the glass (it will be full).',
	      'Garnish with a mint sprig and the spent lime shell.'
	    ]
	  },
	  {
	    name: "Dark 'n' Stormy",
	    ingredients: [
	      '2 oz dark rum',
	      '4 oz ginger beer',
	      'Lime wedge, for garnish'
	    ],
	    steps: [
	      'Fill a highball with ice and add the ginger beer.',
	      'Float the dark rum on top — do not stir.',
	      'Garnish with a lime wedge.'
	    ]
	  },
	  {
	    name: 'Martini',
	    ingredients: [
	      '2.5 oz gin',
	      '0.5 oz dry vermouth',
	      '1 dash orange bitters'
	    ],
	    steps: [
	      'Stir gin, vermouth and bitters with ice for 30 seconds.',
	      'Strain into a chilled martini glass.',
	      'Garnish with an olive, or a lemon twist.'
	    ]
	  }
	];

/***/ })
/******/ ]);
//# sourceMappingURL=pebble-js-app.js.map