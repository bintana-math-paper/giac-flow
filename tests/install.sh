#!/usr/bin/env bash
# Install the build into a temporary prefix and build a small C consumer with
# the installed CMake package and, when pkg-config is present, with its .pc
# file.  Also runs the installed server.
#
#   tests/install.sh [build-dir]
#
# Runs on Linux (and macOS); needs cmake, a C compiler and the build.
#
# SPDX-License-Identifier: GPL-3.0-or-later
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
BUILD=$(cd "${1:-$ROOT/build}" && pwd)
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
PREFIX="$TMP/prefix"
CONSUMER="$TMP/consumer"
passed=0
failed=0
ok() { echo "ok    $1"; passed=$((passed + 1)); }
fail() { echo "FAIL  $1"; failed=$((failed + 1)); }

if cmake --install "$BUILD" --prefix "$PREFIX" > "$TMP/install.log" 2>&1; then
    ok "cmake --install"
else
    fail "cmake --install: $(tail -n 3 "$TMP/install.log" | tr '\n' ' ')"
fi

SHARED=$(find "$PREFIX" -type f \( -name 'libgiacflow.so' -o -name 'libgiacflow.dylib' -o -name 'giacflow.dll' \) | head -n 1)
if [ -n "$SHARED" ]; then
    ok "installed shared library: ${SHARED#$PREFIX/}"
else
    fail "no installed shared library found"
fi
if [ -f "$PREFIX/include/giac-flow.h" ]; then
    ok "installed header include/giac-flow.h"
else
    fail "header include/giac-flow.h is missing"
fi
CONFIG=$(find "$PREFIX" -type f -name 'giac-flowConfig.cmake' | head -n 1)
if [ -n "$CONFIG" ]; then
    ok "installed CMake package: ${CONFIG#$PREFIX/}"
else
    fail "no giac-flowConfig.cmake installed"
fi
PCDIR=$(find "$PREFIX" -type f -name 'giac-flow.pc' | head -n 1)
if [ -n "$PCDIR" ]; then
    ok "installed pkg-config file: ${PCDIR#$PREFIX/}"
else
    fail "no giac-flow.pc installed"
fi

mkdir -p "$CONSUMER"
cat > "$CONSUMER/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.24)
project(giac_consumer C)
find_package(giac-flow CONFIG REQUIRED)
add_executable(consumer main.c)
target_link_libraries(consumer PRIVATE giac-flow::giac-flow)
EOF
cat > "$CONSUMER/main.c" <<'EOF'
#include <giac-flow.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    gf_session *s = gf_open(NULL);
    if (!s) {
        fputs("gf_open failed\n", stderr);
        return 1;
    }
    char *r = gf_call(s, "{\"op\":\"eval\",\"expr\":\"2+2\"}");
    int ok = r && strstr(r, "\"answer\":\"4\"") && strstr(r, "\"ok\":true");
    if (!ok && r)
        fprintf(stderr, "%s\n", r);
    gf_free(r);
    gf_close(s);
    return ok ? 0 : 1;
}
EOF
if cmake -S "$CONSUMER" -B "$CONSUMER/build" -DCMAKE_PREFIX_PATH="$PREFIX" \
        > "$TMP/consumer-config.log" 2>&1 &&
   cmake --build "$CONSUMER/build" > "$TMP/consumer-build.log" 2>&1; then
    if "$CONSUMER/build/consumer"; then
        ok "CMake consumer finds giac-flow::giac-flow and calls it"
    else
        fail "CMake consumer returned an error"
    fi
else
    fail "CMake consumer did not configure/build: $(tail -n 3 "$TMP/consumer-config.log" "$TMP/consumer-build.log" | tr '\n' ' ')"
fi

if command -v pkg-config >/dev/null 2>&1 && [ -n "$PCDIR" ] &&
   command -v cc >/dev/null 2>&1 && [ -n "$SHARED" ]; then
    LIBDIR=$(dirname "$SHARED")
    if PKG_CONFIG_PATH=$(dirname "$PCDIR") pkg-config --exists giac-flow &&
       cc "$CONSUMER/main.c" \
          $(PKG_CONFIG_PATH=$(dirname "$PCDIR") pkg-config --cflags --libs giac-flow) \
          -Wl,-rpath,"$LIBDIR" -o "$CONSUMER/pc-consumer" \
          > "$TMP/pc-build.log" 2>&1 &&
       "$CONSUMER/pc-consumer"; then
        ok "pkg-config consumer calls giac-flow"
    else
        fail "pkg-config consumer did not build/run: $(tail -n 3 "$TMP/pc-build.log" 2>/dev/null | tr '\n' ' ')"
    fi
else
    echo "skip  pkg-config consumer (pkg-config or cc not available)"
fi

SERVER="$PREFIX/bin/giac-flow-server"
[ -x "${SERVER}.exe" ] && SERVER="${SERVER}.exe"
if [ -x "$SERVER" ] &&
   printf '{"op":"version"}\n' | "$SERVER" | grep -q '"version":"giac-flow'; then
    ok "installed giac-flow-server answers version"
else
    fail "installed giac-flow-server did not answer version"
fi

echo "install: $passed passed, $failed failed"
exit "$failed"
