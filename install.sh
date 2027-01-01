#!/bin/sh
# One-time native compiler bootstrap. No Python or network download.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
case "$(uname -m)" in
  x86_64|amd64|arm64|aarch64) ;;
  *) echo "Unsupported architecture: $(uname -m). Use x86_64 or ARM64." >&2; exit 1;;
esac
CXX=${CXX:-c++}
CC=${CC:-cc}
command -v "$CXX" >/dev/null 2>&1 || { echo "Install a C++17 compiler (macOS: xcode-select --install)." >&2; exit 1; }
command -v "$CC" >/dev/null 2>&1 || { echo "Install a C11 compiler." >&2; exit 1; }
mkdir -p "$ROOT/bin"
TMP=$(mktemp -d "$ROOT/bin/.bootstrap-XXXXXX")
trap 'rm -rf "$TMP"' EXIT HUP INT TERM
for unit in av_runtime av_std av_json av_http; do
    "$CC" -std=c11 -O2 -I "$ROOT/runtime" -c "$ROOT/runtime/$unit.c" -o "$TMP/$unit.o"
done
set -- -lm
case "$(uname -s)" in Linux|SunOS) set -- "$@" -ldl;; esac
"$CXX" -std=c++17 -O2 -pthread "$ROOT/native/main.cpp" "$TMP/av_runtime.o" "$TMP/av_std.o" "$TMP/av_json.o" "$TMP/av_http.o" "$@" -o "$TMP/aevc"
HOST=$("$TMP/aevc" --host)
case "$(uname -s):$(uname -m)" in
  Linux:x86_64|Linux:amd64) EXPECT=linux-x86_64;;
  Linux:aarch64|Linux:arm64) EXPECT=linux-arm64;;
  Darwin:x86_64) EXPECT=macos-x86_64;;
  Darwin:arm64|Darwin:aarch64) EXPECT=macos-arm64;;
  *) EXPECT="$HOST";;
esac
[ "$HOST" = "$EXPECT" ] || { echo "Compiler target $HOST does not match $EXPECT" >&2; exit 1; }
mv -f "$TMP/aevc" "$ROOT/bin/aevc"
"$ROOT/bin/aevc" --version
printf 'Native compiler installed: %s/bin/aevc\n' "$ROOT"
printf 'To use in this shell: export PATH="%s/bin:$PATH"\n' "$ROOT"
