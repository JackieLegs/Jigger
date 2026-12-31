#!/bin/sh
# Run all host-side tests: C parser unit tests + cross-language
# wire-format contract check (JS serializer -> C parser).
set -eu
cd "$(dirname "$0")/.."

mkdir -p build-host

echo "== C parser unit tests =="
cc -std=c99 -Wall -Wextra -Werror -Isrc/c \
  tests/test_pack.c src/c/pack.c -o build-host/test_pack
./build-host/test_pack

echo "== C keyboard geometry unit tests =="
cc -std=c99 -Wall -Wextra -Werror -Isrc/c \
  tests/test_kbgeom.c src/c/kbgeom.c -o build-host/test_kbgeom
./build-host/test_kbgeom

echo "== packdump tool =="
cc -std=c99 -Wall -Wextra -Werror -Isrc/c \
  tools/packdump.c src/c/pack.c -o build-host/packdump

echo "== cross-language contract: JS serialize -> C parse =="
node -e "
  var pack = require('./src/pkjs/pack.js');
  var recipes = require('./src/pkjs/recipes.js');
  process.stdout.write(pack.serialize(recipes));
" > build-host/starter.pack

./build-host/packdump < build-host/starter.pack > build-host/starter.dump

# Every starter recipe must appear exactly once, with its ingredients and
# steps in order, and nothing may fail to parse.
node -e "
  var fs = require('fs');
  var pack = require('./src/pkjs/pack.js');
  var recipes = require('./src/pkjs/recipes.js');
  var dump = fs.readFileSync('build-host/starter.dump', 'utf8').trim().split('\n');

  var expected = [];
  recipes.forEach(function (r) {
    expected.push('R|' + r.name + '|' + (r.category || '') + '|' +
                  (r.favorite ? '1' : '0'));
    r.ingredients.forEach(function (i) { expected.push('I|' + i); });
    r.steps.forEach(function (s) { expected.push('S|' + s); });
  });

  if (dump.length !== expected.length) {
    console.error('dump has ' + dump.length + ' events, expected ' + expected.length);
    process.exit(1);
  }
  for (var i = 0; i < expected.length; i++) {
    if (dump[i] !== expected[i]) {
      console.error('event ' + i + ' mismatch:\n  got:      ' + dump[i] + '\n  expected: ' + expected[i]);
      process.exit(1);
    }
  }
  console.log('contract OK: ' + recipes.length + ' recipes, ' + dump.length + ' events');
"

echo "== phone-side JS unit tests =="
node --test tests/

echo "All host tests passed."