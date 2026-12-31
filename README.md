# Jigger 🍸

Cocktail recipes on your wrist — a [Pebble](https://www.pebble.com) watchapp
for **Pebble Time 2** (`emery`), built on Pebble SDK 4.44.

Jigger keeps a curated set of cocktail recipes **stored locally on the
watch**. Recipes are imported from your phone: a starter library of 12
classics ships with the app, and you can add your own through the hosted
config page ("Recipe Studio").

## Features

- 📋 Recipe list with instant scroll (touch navigation + buttons)
- 📖 Detail view: ingredients and numbered instructions
- 📥 Import from the phone: bundled starter library + JSON recipe packs
  via a mobile-friendly config page
- 💾 On-watch persistent storage (1 MB on Pebble Time 2) — works
  standalone after the first sync
- 🔄 Manual "Sync from phone" with gap detection, validation and retry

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

`config/index.html` is a self-contained mobile page hosted with the
repository (GitHub Pages from the repo root works out of the box: it
loads `../src/pkjs/pack.js` for validation and `recipes.json` for the
starter library). To activate it:

1. Enable GitHub Pages for the repository (root, `main` branch).
2. Set `CONFIG_PAGE_URL` in `src/pkjs/index.js` to the hosted page URL,
   e.g. `https://<owner>.github.io/<repo>/config/`.
3. Rebuild and publish. Users then get a gear icon next to Jigger in
   the Pebble app.

Until `CONFIG_PAGE_URL` is set, the app still works: it syncs the
bundled starter library and any pack saved previously.

## Publishing (repebble store)

Releases are built and attached to GitHub releases by
`.github/workflows/build.yml` on `v*` tags. Store publication targets
the Core Devices / repebble app store API (`appstore-api.repebble.com`)
via `pebble publish` with GitHub Actions OIDC (`.github/workflows/publish.yml`).

> Note: Rebble's `apps.rebble.io` listings are a **different backend**;
> this pipeline publishes to the repebble store only.

Before the first publish: bump `version` in `package.json`, create the
tag, and make sure the store account/OIDC trust is set up (see the
workflow comments). Every release needs a version the store has not
seen before.

## Project layout

```
src/c/            watch app (C) — jigger.c UI/sync/storage, pack.c parser
src/pkjs/         phone side (PebbleKit JS) — index.js, pack.js, recipes.js
config/           hosted Recipe Studio page + starter library JSON
tests/            host C tests + node tests
tools/            test runner, packdump debug tool
docs/             recipe format specification
.github/workflows CI build/test/release + store publish
```

## License

MIT — see [LICENSE](LICENSE).