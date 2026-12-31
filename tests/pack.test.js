'use strict';

/*
 * Unit tests for the phone-side pack module. Run with:  node --test tests/
 *
 * These tests are the contract with src/c/pack.c: LIMITS are parsed
 * straight out of the C header, and chunking/serialization rules mirror
 * the parser's expectations.
 */

const test = require('node:test');
const assert = require('node:assert');
const fs = require('node:fs');
const path = require('node:path');

const pack = require('../src/pkjs/pack.js');
const starterRecipes = require('../src/pkjs/recipes.js');

const REPO = path.join(__dirname, '..');

test('LIMITS match src/c/pack.h', () => {
  const header = fs.readFileSync(path.join(REPO, 'src/c/pack.h'), 'utf8');
  const grab = (name) => {
    const m = header.match(new RegExp('#define\\s+' + name + '\\s+(\\d+)'));
    assert.ok(m, 'missing ' + name + ' in pack.h');
    return parseInt(m[1], 10);
  };
  assert.strictEqual(pack.LIMITS.name, grab('PACK_NAME_MAX'));
  assert.strictEqual(pack.LIMITS.category, grab('PACK_CATEGORY_MAX'));
  assert.strictEqual(pack.LIMITS.ingredient, grab('PACK_INGREDIENT_MAX'));
  assert.strictEqual(pack.LIMITS.step, grab('PACK_STEP_MAX'));
});

test('utf8Length counts bytes, not code units', () => {
  assert.strictEqual(pack.utf8Length('abc'), 3);
  assert.strictEqual(pack.utf8Length('é'), 2); // U+00E9 -> 2 bytes in UTF-8
  assert.strictEqual(pack.utf8Length('ñ'), 2);
  assert.strictEqual(pack.utf8Length('€'), 3);
  assert.strictEqual(pack.utf8Length('𐍅'), 4); // surrogate pair, 4 bytes
});

test('cleanText strips control characters and collapses whitespace', () => {
  assert.strictEqual(pack.cleanText('  a\u0000b\t\nc  '), 'a b c');
  assert.strictEqual(pack.cleanText(null), '');
  assert.strictEqual(pack.cleanText(42), '42');
});

test('truncateBytes never splits a code point', () => {
  assert.strictEqual(pack.truncateBytes('abcdef', 3), 'abc');
  assert.strictEqual(pack.truncateBytes('éé', 3), 'é'); // 2+2 bytes; only one fits
  assert.strictEqual(pack.truncateBytes('abc', 10), 'abc');
});

test('splitLong keeps short text intact', () => {
  assert.deepStrictEqual(pack.splitLong('2 oz bourbon', 64), ['2 oz bourbon']);
  assert.deepStrictEqual(pack.splitLong('', 64), []);
});

test('splitLong prefers word boundaries', () => {
  const text = 'alpha beta gamma delta epsilon zeta eta theta';
  const parts = pack.splitLong(text, 12);
  assert.ok(parts.length > 1);
  for (const part of parts) {
    assert.ok(pack.utf8Length(part) <= 12, 'part within limit: ' + part);
  }
  // No information lost: joining parts (minus dropped single spaces) keeps words.
  const rejoined = parts.join(' ');
  for (const word of text.split(' ')) {
    assert.ok(rejoined.includes(word), 'word kept: ' + word);
  }
});

test('splitLong hard-splits a single long word', () => {
  const text = 'a'.repeat(200);
  const parts = pack.splitLong(text, 64);
  assert.strictEqual(parts.length, 4); // 64+64+64+8
  assert.strictEqual(parts.join(''), text);
});

test('splitLong respects byte limits with multibyte text', () => {
  const text = 'é'.repeat(100); // 200 UTF-8 bytes
  const parts = pack.splitLong(text, 10);
  for (const part of parts) {
    assert.ok(pack.utf8Length(part) <= 10);
  }
  assert.strictEqual(parts.join(''), text);
});

test('chunkText reassembles and never exceeds the byte budget', () => {
  const text = pack.serialize(starterRecipes);
  const chunks = pack.chunkText(text, pack.CHUNK_TEXT_SIZE);
  assert.ok(chunks.length > 1);
  assert.strictEqual(chunks.map((c) => c.data).join(''), text);
  chunks.forEach((c, i) => {
    assert.strictEqual(c.index, i);
    assert.ok(pack.utf8Length(c.data) <= pack.CHUNK_TEXT_SIZE,
      'chunk ' + i + ' within budget');
    // Each chunk must be independently valid UTF-8 (no split code points).
    const round = Buffer.from(c.data, 'utf8').toString('utf8');
    assert.strictEqual(round, c.data, 'chunk ' + i + ' is valid UTF-8');
  });
});

test('chunkText handles an empty text', () => {
  assert.deepStrictEqual(pack.chunkText('', 80), []);
});

test('serialize produces the JIGGER2 wire format', () => {
  const text = pack.serialize([
    { name: 'Test', ingredients: ['a', 'b'], steps: ['s1', 's2'] }
  ]);
  assert.strictEqual(text, 'JIGGER2\n# Test\n@ a\n@ b\n> s1\n> s2\n');
});

test('serialize emits category and favorite modifiers', () => {
  const text = pack.serialize([
    {
      name: 'Mai Tai',
      category: 'Tiki',
      favorite: true,
      ingredients: ['1 oz aged rum'],
      steps: ['Shake with crushed ice.']
    }
  ]);
  assert.strictEqual(
    text,
    'JIGGER2\n! Tiki\n*\n# Mai Tai\n@ 1 oz aged rum\n' +
    '> Shake with crushed ice.\n'
  );
});

test('normalizeRecipe handles category and favorite', () => {
  const r = pack.normalizeRecipe({
    name: 'Whiskey Sour',
    category: '  Classics  ',
    favorite: 'true',
    ingredients: ['2 oz bourbon'],
    steps: ['Shake.']
  }, 0);
  assert.strictEqual(r.ok, true);
  assert.strictEqual(r.recipe.category, 'Classics');
  assert.strictEqual(r.recipe.favorite, true);

  /* Missing category/favorite normalize to empty/false. */
  const plain = pack.normalizeRecipe({
    name: 'X', ingredients: ['a']
  }, 0);
  assert.strictEqual(plain.recipe.category, '');
  assert.strictEqual(plain.recipe.favorite, false);

  /* Over-long categories truncate at the byte limit. */
  const long = pack.normalizeRecipe({
    name: 'X', category: 'é'.repeat(30), ingredients: ['a']
  }, 0);
  assert.ok(pack.utf8Length(long.recipe.category) <= pack.LIMITS.category);
});

test('normalizePack accepts the documented import shapes', () => {
  const r1 = pack.normalizePack({ version: 1, recipes: [{ name: 'A', ingredients: ['x'] }] });
  assert.strictEqual(r1.ok, true);
  assert.strictEqual(r1.recipes.length, 1);

  const r2 = pack.normalizePack([{ name: 'B', ingredients: ['y'], steps: ['z'] }]);
  assert.strictEqual(r2.ok, true);

  const r3 = pack.normalizePack({ name: 'C', ingredients: 'just one string' });
  assert.strictEqual(r3.ok, true);
  assert.deepStrictEqual(r3.recipes[0].ingredients, ['just one string']);
});

test('normalizePack reports errors instead of throwing', () => {
  const r = pack.normalizePack({ recipes: [{ ingredients: ['x'] }, 'nope', null] });
  assert.strictEqual(r.ok, false);
  assert.ok(r.errors.some((e) => e.includes('no name')));
  assert.ok(r.errors.some((e) => e.includes('not an object')));

  const bad = pack.normalizePack('totally wrong');
  assert.strictEqual(bad.ok, false);
});

test('normalizePack enforces recipe name limit and splits long steps', () => {
  const longName = 'N'.repeat(100);
  const longStep = 'word '.repeat(60); // 300 chars
  const r = pack.normalizePack({
    name: longName,
    ingredients: ['x'],
    steps: [longStep]
  });
  assert.strictEqual(r.ok, true);
  assert.strictEqual(pack.utf8Length(r.recipes[0].name), pack.LIMITS.name);
  assert.ok(r.recipes[0].steps.length > 1);
  for (const s of r.recipes[0].steps) {
    assert.ok(pack.utf8Length(s) <= pack.LIMITS.step);
  }
});

test('normalizePack caps recipe count and pack size', () => {
  const many = [];
  for (let i = 0; i < pack.MAX_RECIPES + 5; i++) {
    many.push({ name: 'R' + i, ingredients: ['x'] });
  }
  const capped = pack.normalizePack(many);
  assert.strictEqual(capped.ok, false); // too many -> error
  assert.strictEqual(capped.recipes.length, pack.MAX_RECIPES);

  const huge = [];
  for (let i = 0; i < 200; i++) {
    // Deliberately oversized: several max-length ingredients and steps per
    // recipe, so that even after normalizePack caps the list at MAX_RECIPES
    // the serialized pack still exceeds MAX_PACK_BYTES.
    huge.push({
      name: 'R' + i,
      ingredients: ['y'.repeat(64), 'y'.repeat(64), 'y'.repeat(64), 'y'.repeat(64)],
      steps: ['z'.repeat(140), 'z'.repeat(140), 'z'.repeat(140), 'z'.repeat(140)],
    });
  }
  const tooBig = pack.normalizePack(huge);
  assert.strictEqual(tooBig.ok, false);
  assert.ok(tooBig.errors.some((e) => e.includes('too large')));
});

test('parseImportText rejects invalid JSON with a message', () => {
  const r = pack.parseImportText('{not json');
  assert.strictEqual(r.ok, false);
  assert.ok(r.errors[0].startsWith('not valid JSON'));
});

test('round trip: serialize -> parseImportText-compatible JSON -> normalize', () => {
  const json = JSON.stringify({ version: 1, recipes: starterRecipes });
  const r = pack.parseImportText(json);
  assert.strictEqual(r.ok, true);
  assert.deepStrictEqual(r.recipes, starterRecipes.map((x) => pack.normalizeRecipe(x, 0).recipe));
  // And re-serializing is stable.
  assert.strictEqual(pack.serialize(r.recipes), pack.serialize(starterRecipes));
});

test('starter library is valid and within all limits', () => {
  assert.ok(starterRecipes.length > 0);
  assert.ok(starterRecipes.length <= pack.MAX_RECIPES);
  for (const recipe of starterRecipes) {
    const r = pack.normalizeRecipe(recipe, 0);
    assert.strictEqual(r.ok, true, recipe.name + ': ' + r.errors.join('; '));
    assert.ok(pack.utf8Length(r.recipe.name) <= pack.LIMITS.name);
    for (const ing of r.recipe.ingredients) {
      assert.ok(pack.utf8Length(ing) <= pack.LIMITS.ingredient,
        recipe.name + ' ingredient too long: ' + ing);
    }
    for (const step of r.recipe.steps) {
      assert.ok(pack.utf8Length(step) <= pack.LIMITS.step,
        recipe.name + ' step too long: ' + step);
    }
  }
  const text = pack.serialize(starterRecipes);
  assert.ok(pack.utf8Length(text) <= pack.MAX_PACK_BYTES);
});

test('config/recipes.json stays in sync with src/pkjs/recipes.js', () => {
  const configPath = path.join(REPO, 'config/recipes.json');
  if (!fs.existsSync(configPath)) {
    assert.fail('config/recipes.json is missing — keep it in sync with src/pkjs/recipes.js');
  }
  const fromConfig = JSON.parse(fs.readFileSync(configPath, 'utf8'));
  const recipes = Array.isArray(fromConfig) ? fromConfig : fromConfig.recipes;
  assert.deepStrictEqual(recipes, starterRecipes);
});