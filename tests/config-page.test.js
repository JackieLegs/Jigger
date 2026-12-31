'use strict';

/*
 * Tests for the locally-served config page (src/pkjs/config-page.js).
 *
 * The page is opened on the phone as a data: URI (the mechanism Clay for
 * Pebble uses), so these tests verify the generated artifact is complete
 * and self-contained: everything inlined, every script syntactically
 * valid, and the data-URI round trip lossless.
 */

const test = require('node:test');
const assert = require('node:assert');
const { execFileSync } = require('node:child_process');
const path = require('node:path');
const vm = require('node:vm');

const HTML = require('../src/pkjs/config-page.js');
const recipes = require('../src/pkjs/recipes.js');

const REPO = path.join(__dirname, '..');
const DATA_URI_PREFIX = 'data:text/html;charset=utf-8,';

test('generated page is a complete HTML document', () => {
  assert.strictEqual(typeof HTML, 'string');
  assert.ok(HTML.startsWith('<!DOCTYPE html>'), 'starts with doctype');
  assert.ok(HTML.includes('</html>'), 'closes the document');
  assert.ok(HTML.includes('Recipe Studio'), 'page title present');
  assert.ok(HTML.includes('id="btn-save"'), 'save button present');
});

test('pack.js and the starter library are inlined', () => {
  assert.ok(HTML.includes('window.JiggerPack'), 'pack module sets its global');
  assert.ok(HTML.includes('window.JiggerRecipes'), 'recipes are inlined');
  assert.ok(!HTML.includes('<script src="../src/pkjs/pack.js"></script>'),
    'the relative script tag was replaced');
  assert.ok(!HTML.includes('fetch(\'recipes.json\'') ||
    HTML.includes('window.JiggerRecipes'),
    'starter loader prefers the inlined data');
});

test('inlined starter recipes match src/pkjs/recipes.js', () => {
  const m = HTML.match(/window\.JiggerRecipes = (.*?);<\/script>/s);
  assert.ok(m, 'JiggerRecipes assignment found');
  const inlined = JSON.parse(m[1].replace(/\\u003c/g, '<'));
  assert.deepStrictEqual(inlined, recipes);
});

test('every inline script is syntactically valid', () => {
  const blocks = [...HTML.matchAll(/<script>([\s\S]*?)<\/script>/g)];
  assert.ok(blocks.length >= 3, 'expected recipes + pack + page scripts');
  for (const [, code] of blocks) {
    // Compile-only: no DOM/window needed, but syntax errors throw.
    new vm.Script(code);
  }
});

test('data: URI round trip is lossless (Clay encodeDataUri scheme)', () => {
  const url = DATA_URI_PREFIX + encodeURIComponent(HTML);
  assert.ok(url.startsWith(DATA_URI_PREFIX));
  assert.ok(!url.includes('#'), 'fragment cannot break the close protocol');
  const decoded = decodeURIComponent(url.slice(DATA_URI_PREFIX.length));
  assert.strictEqual(decoded, HTML);
});

test('generator output is not stale', () => {
  execFileSync(process.execPath,
    [path.join(REPO, 'tools/build-config-page.js'), '--check'],
    { cwd: REPO, stdio: 'pipe' });
});