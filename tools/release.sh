#!/bin/sh
#
# Jigger local release workflow — test, build, publish with the local
# Pebble SDK. No CI involved.
#
# Usage:
#   ./tools/release.sh                 tests + build/jigger.pbw
#   ./tools/release.sh publish         tests + build + publish to the
#                                      repebble store (needs `pebble login`)
#   ./tools/release.sh publish --notes "Release notes"
#
# Environment:
#   PEBBLE      pebble-tool binary (default: pebble on PATH)
#   PEBBLE_SDK  SDK directory (default: ~/.local/share/pebble-sdk/SDKs/current)
#
set -eu

cd "$(dirname "$0")/.."

PEBBLE="${PEBBLE:-pebble}"
if ! command -v "$PEBBLE" >/dev/null 2>&1; then
  echo "error: pebble-tool not found on PATH (set PEBBLE=/path/to/pebble)" >&2
  exit 1
fi

# The ARM cross compiler must be selected explicitly, otherwise the
# host gcc is picked and the build fails on -mthumb. The SDK ships it.
SDK_DIR="${PEBBLE_SDK:-$HOME/.local/share/pebble-sdk/SDKs/current}"
if [ -d "$SDK_DIR/toolchain/arm-none-eabi/bin" ]; then
  PATH="$SDK_DIR/toolchain/arm-none-eabi/bin:$PATH"
  export PATH
  export CC=arm-none-eabi-gcc
else
  echo "warning: SDK toolchain not found at $SDK_DIR (is the SDK installed?)" >&2
fi

MODE="${1:-build}"

echo "== host tests =="
./tools/run-c-tests.sh

if [ "$MODE" = "build" ]; then
  echo "== build =="
  "$PEBBLE" build
  echo
  echo "OK: build/jigger.pbw"
  exit 0
fi

if [ "$MODE" != "publish" ]; then
  echo "usage: $0 [build|publish] [--notes TEXT]" >&2
  exit 2
fi

NOTES="Release"
if [ "${2:-}" = "--notes" ]; then
  NOTES="${3:-Release}"
fi

VERSION="$(node -p "require('./package.json').version")"
echo "== publish v$VERSION to the repebble store =="

# Store listings need screenshots (required for new apps, refreshed for
# updates). Use store/screenshots/*.png when present; they must carry
# the platform prefix (e.g. emery_main.png).
SHOT_ARGS=""
if ls store/screenshots/*.png >/dev/null 2>&1; then
  SHOT_ARGS="--screenshots"
  for f in store/screenshots/*.png; do
    SHOT_ARGS="$SHOT_ARGS $f"
  done
fi

# shellcheck disable=SC2086
"$PEBBLE" publish \
  --pbw build/jigger.pbw \
  --version "$VERSION" \
  --name "Jigger" \
  --description "Cocktail recipes on your wrist. Import recipes from your phone; they are stored locally on the watch." \
  --release-notes "$NOTES" \
  $SHOT_ARGS \
  --is-published \
  --no-gif-all-platforms \
  --non-interactive

echo
echo "OK: published v$VERSION"