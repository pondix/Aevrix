#!/bin/sh
# Native-only smoke test (no Python).
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
cd "$ROOT"
./aevc --version
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT HUP INT TERM
./aevc check examples/project/main.aev
./aevc build examples/hello.aev -o "$TMP/hello"
test "$("$TMP/hello")" = "$(printf 'Factorial: 3628800\n16')"
./aevc build examples/array_pipeline.aev --kernels examples/maps.aev -o "$TMP/pipeline" --threads 4
test "$("$TMP/pipeline")" = "$(printf '21\n12')"
./aevc build examples/prepared.aev -o "$TMP/prepared"
test "$("$TMP/prepared")" = "$(printf '999\nitem-999\n1.5\ntrue')"
echo "Native smoke checks passed."
