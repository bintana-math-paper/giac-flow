#!/usr/bin/env bash
# Vendor divergence check: vendor/giac is GeoGebra's Giac at a pinned commit
# plus the few patches listed in tests/upstream-allowlist.txt.  The fork's
# master mirrors GeoGebra's upstream master; an update that leaves an
# unlisted file differing fails here.  Runs on Linux and macOS.
#
#   tests/upstream.sh
#
# UPSTREAM_REF names a ref to compare with instead of fetching the fork's
# origin/master (which mirrors GeoGebra's upstream master).
#
# SPDX-License-Identifier: GPL-3.0-or-later
set -u

ROOT=$(cd "$(dirname "$0")/.." && pwd)
GIAC="$ROOT/vendor/giac"
ALLOW="$ROOT/tests/upstream-allowlist.txt"

passed=0
failed=0
ok() { echo "ok    $1"; passed=$((passed + 1)); }
fail() { echo "FAIL  $1"; failed=$((failed + 1)); }

REF=${UPSTREAM_REF:-}
if ! git -C "$GIAC" rev-parse --verify -q HEAD >/dev/null; then
    fail "vendor/giac is not a checked out git repository"
elif [ -n "$REF" ]; then
    git -C "$GIAC" rev-parse --verify -q "$REF" >/dev/null ||
        fail "cannot resolve upstream reference $REF"
elif git -C "$GIAC" fetch --quiet --depth=1 origin master 2>/dev/null; then
    REF=$(git -C "$GIAC" rev-parse FETCH_HEAD)
elif git -C "$GIAC" rev-parse --verify -q origin/master >/dev/null; then
    REF=origin/master
else
    fail "cannot resolve upstream master (fetch origin master failed)"
fi

if [ -n "$REF" ] && git -C "$GIAC" rev-parse --verify -q "$REF" >/dev/null; then
    changed=$(git -C "$GIAC" diff --name-only "$REF" HEAD)
    allowed=$(grep -vE '^[[:space:]]*(#|$)' "$ALLOW")
    unexpected=""
    while IFS= read -r file; do
        [ -z "$file" ] && continue
        if ! printf '%s\n' "$allowed" | grep -qxF -- "$file"; then
            unexpected="$unexpected $file"
        fi
    done <<< "$changed"
    if [ -z "$unexpected" ]; then
        if [ -z "$changed" ]; then
            ok "vendor/giac matches $REF"
        else
            ok "vendor/giac differs from $REF only in allowed files: $(printf '%s' "$changed" | tr '\n' ' ')"
        fi
    else
        fail "vendor/giac differs from $REF in unlisted files:$unexpected"
    fi
fi

echo "upstream: $passed passed, $failed failed"
exit "$failed"
