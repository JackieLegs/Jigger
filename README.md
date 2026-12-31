# Jigger 🍸

Cocktail recipes on your wrist — a [Pebble](https://www.pebble.com) watchapp
for **Pebble Time 2** (`emery`), built on Pebble SDK 4.44.

Jigger keeps a curated set of cocktail recipes **stored locally on the
watch**. Recipes are imported from your phone: a starter library of 96
cocktails ships with the app — the curated classics plus the full IBA
official list (The Unforgettables, Contemporary Classics, New Era Drinks)
— and you can add your own through the Recipe Studio config page.

## Features

- 📁 **Real category folders**: the top level is a short menu of folders
  (Favorites when non-empty, then one per category, then Other) with
  recipe-count subtitles — tapping a folder opens a drill-down view of
  its recipes, so large libraries never mean one long scroll
- ⭐ **Favorites**: long-press a recipe (in a folder or search results)
  or long-press SELECT (detail) to favorite it — favorites collect in
  their own folder at the top and sync back to the phone
- 🔎 **QWERTY search**: a pinned search bar with a full on-screen
  keyboard (slide-to-correct typing, delete repeat, preview bubble)
  filters by name or category; results appear only once you have
  searched. BACK acts as backspace and leaves search when empty
- 🌗 **Appearance settings**: Settings → Theme (dark/light) and Text
  size (small/large); both apply across the app and persist across
  restarts. Double-tap an open recipe to toggle its text size on the fly
- 📖 Detail view: ingredients and numbered instructions
- 📥 Import from the phone: bundled starter library + JSON recipe packs
  via a mobile-friendly config page
- 💾 On-watch persistent storage (1 MB on Pebble Time 2) — works
  standalone after the first sync
- 🔄 Manual "Sync from phone" with gap detection, validation and retry

## Using the app

| Action | How |
|---|---|
| Open a folder | Tap a folder row (Favorites / a category / Other); BACK returns to the top level |
| Open a recipe | Tap the row inside a folder (or a search result) |
| Favorite / unfavorite | **Long-press** a recipe row (folder view) or **long-press SELECT** in the detail view |
| Search | Tap **Search** (top row): type letters on the on-screen keyboard; results appear as you type; **Done** leaves search |
| Sync from phone | Tap **Sync from phone** |
| Add/edit recipes | Gear icon next to Jigger in the Pebble app → Recipe Studio |

Categories are assigned per recipe in the Recipe Studio (or in imported
JSON via the `category` field). Old v1.0/v1.1 packs upgrade
automatically: the first launch of v1.2 re-syncs from the phone to pick
up the new format.

## How it works

```
┌─────────────────┐   AppMessage chunks    ┌──────────────────────┐
│  Pebble Time 2  │ ◄──────────────────── │  Phone (PebbleKit JS) │
│  src/c/jigger.c │   RequestRecipes →     │  src/pkjs/index.js    │
│  src/c/pack.c   │ ◄── PackIndex/PackData │  src/pkjs/pack.js     │
│  persist_* API  │ ◄── PackEnd            │  src/pkjs/recipes.js  │
└─────────────────┘                        └──────────┬───────────┘
                                                      │ webviewclosed
                                             ┌────────▼───────────┐
                                             │  Config page       │
                                             │  config/index.html │
                                             │  (GitHub Pages)    │
                                             └────────────────────┘
```

- **Wire format**: recipes travel as a `JIGGER1` line-oriented pack
  (`#` recipe, `@` ingredient, `>` step) in index-tagged 80-byte
  AppMessage chunks — the guaranteed inbox is only 124 bytes, and the
  watch needs no JSON parser. See [docs/RECIPE_FORMAT.md](docs/RECIPE_FORMAT.md).
- **Watch storage**: the pack is written through the key/value Storage
  API in 240-byte chunks with a format version, so updates never leave
  stale data behind.
- **Phone storage**: imported packs live in PebbleKit JS `localStorage`;
  the bundled starter library is the fallback. The config page and the
  phone share one validation implementation (`src/pkjs/pack.js`,
  dual-exported as a CommonJS module and a browser global).

## Recipe import format

The config page accepts JSON in any of these shapes:

```json
{ "version": 1, "recipes": [
    { "name": "Negroni",
      "ingredients": ["1 oz gin", "1 oz Campari", "1 oz sweet vermouth"],
      "steps": ["Stir with ice for 20-30 seconds.",
                "Strain over a large cube. Garnish with orange peel."] }
] }
```

- a bare array of recipes, or
- a single recipe object

Limits (enforced with clear errors, long text is split at word
boundaries): name ≤ 40 bytes, each ingredient ≤ 64, each step ≤ 140,
≤ 64 recipes, ≤ 8 KB per pack.

## Development

### Prerequisites

- [pebble-tool](https://developer.repebble.com/sdk/) (`uv tool install pebble-tool`
  or `pip install pebble-tool`; needs Python 3.10–3.13)
- Pebble SDK 4.44 (`pebble sdk install latest`)
- Node.js (for the JS tests and the SDK's JS bundling)

### Build

The ARM cross compiler must be selected explicitly (otherwise the host
`gcc` is picked and the build fails on `-mthumb`):

```sh
export PATH="$HOME/.local/share/pebble-sdk/SDKs/current/toolchain/arm-none-eabi/bin:$PATH"
export CC=arm-none-eabi-gcc
pebble build          # → build/jigger.pbw
```

### Test

```sh
./tools/run-c-tests.sh   # C parser unit tests + JS↔C contract + node tests
```

- `tests/test_pack.c` — host unit tests for the C pack parser
- `tests/pack.test.js` — node tests for the phone-side module
  (including a check that the JS limits match `src/c/pack.h`)
- `tools/packdump.c` — parses a pack from stdin; used to verify the
  JS serializer and the C parser agree byte-for-byte

### Emulator

```sh
pebble install --emulator emery --vnc build/jigger.pbw
pebble emu-button click select --emulator emery --vnc
```

Headless screenshots go through the QEMU monitor (`screendump`); see
the pebble tool docs. On machines without SDL2, extract the distro
packages into a scratch prefix and point `LD_LIBRARY_PATH` at them.

## Config page (Recipe Studio)

The recipe import page ("Recipe Studio") runs **locally on the phone** —
no hosting, no network. `showConfiguration` opens a self-contained
`data:text/html` URI built from `config/index.html` with `pack.js` and
the starter library inlined (the same mechanism Clay for Pebble uses in
its `encodeDataUri()`). The page shares one validation implementation
with the phone side: the generator inlines the very same `pack.js`
module that PebbleKit JS uses.

```sh
node tools/build-config-page.js   # regenerate after touching config/, pack.js or recipes.js
```

`tools/run-c-tests.sh` fails if `src/pkjs/config-page.js` is stale.

The page's working set is kept in the webview's `localStorage` where the
platform allows it (data:-URI pages have an opaque origin, so on some
phones it won't persist between sessions — the imported pack itself is
always safe: it lives in PebbleKit JS `localStorage`, keyed by app UUID).

An optional web copy of the same page can still be published from the
`gh-pages` branch (Settings → Pages → Deploy from a branch), but the app
does not depend on it.

## Publishing (local workflow)

Releases are cut **locally** with the local Pebble SDK — no CI:

```sh
./tools/release.sh            # tests + build/jigger.pbw
./tools/release.sh publish    # + publish to the repebble store
```

`pebble publish` targets the Core Devices / repebble app store API
(`https://appstore-api.repebble.com`). Authenticate once with
`pebble login` (prints a browser URL — complete it with your Pebble
account). Every release needs a version the store has not seen before:
bump `version` in `package.json`, commit, then `./tools/release.sh publish`.

> This repository used to carry GitHub Actions workflows for CI
> building/publishing; they were removed in favour of the local flow
> above. Rebble listings (`apps.rebble.io` / `dev-portal.rebble.io`)
> are a separate backend and are not targeted by `pebble publish`.

## Project layout

```
src/c/            watch app (C) — jigger.c UI/sync/storage, pack.c parser
src/pkjs/         phone side (PebbleKit JS) — index.js, pack.js, recipes.js
config/           hosted Recipe Studio page + starter library JSON
tests/            host C tests + node tests
tools/            release.sh (local build/publish), run-c-tests.sh, packdump
docs/             recipe format specification
```

## License

MIT — see [LICENSE](LICENSE).