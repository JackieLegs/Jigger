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

var pack = require('./pack');
var starterRecipes = require('./recipes');

var LS_PACK_KEY = 'jigg…k.v1';

/*
 * URL of the hosted recipe import page (config/index.html from this
 * repository, served with GitHub Pages). Set this once the repository
 * is published, e.g. 'https://<owner>.github.io/<repo>/config/'.
 * While it is empty the gear icon does nothing; the app keeps working
 * with the bundled library and the last saved pack.
 */
var CONFIG_PAGE_URL = '';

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