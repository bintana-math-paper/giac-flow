#!/usr/bin/env bash
# Check that the headline corpus figures quoted by README.md, corpus/README.md
# and corpus/RESULTS.md match the floors in tests/corpus.sh.
#
#   tests/docs.sh
#
# SPDX-License-Identifier: GPL-3.0-or-later
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
FLOORS="$ROOT/tests/corpus.sh"
PROBLEMS=$(sed -n 's/^PROBLEMS=//p' "$FLOORS")
WITH_STEPS=$(sed -n 's/^WITH_STEPS=//p' "$FLOORS")
LINES_PROVED=$(sed -n 's/^LINES_PROVED=//p' "$FLOORS")
RULES_USED=$(sed -n 's/^RULES_USED=//p' "$FLOORS")
NO_STEPS=$((PROBLEMS - WITH_STEPS))
passed=0
failed=0

expect() {
    local label=$1 file=$2 text=$3
    if grep -qF -- "$text" "$file"; then
        echo "ok    $label"
        passed=$((passed + 1))
    else
        echo "FAIL  $label: '$text' is not in ${file#$ROOT/}"
        failed=$((failed + 1))
    fi
}

expect "README: problems with steps" "$ROOT/README.md" \
    "$WITH_STEPS of $PROBLEMS problems with steps"
expect "README: lines proved" "$ROOT/README.md" \
    "$LINES_PROVED identity lines proved"
expect "corpus/README: problems with steps" "$ROOT/corpus/README.md" \
    "$WITH_STEPS of $PROBLEMS problems"
expect "corpus/README: lines proved" "$ROOT/corpus/README.md" \
    "$LINES_PROVED identity clauses"
expect "corpus/RESULTS: headline" "$ROOT/corpus/RESULTS.md" \
    "$WITH_STEPS with steps, $LINES_PROVED proved"
expect "corpus/RESULTS: totals row" "$ROOT/corpus/RESULTS.md" \
    "| **all** | **$PROBLEMS** | **$WITH_STEPS** | **$NO_STEPS** |"
expect "corpus/RESULTS: rule coverage" "$ROOT/corpus/RESULTS.md" \
    "$RULES_USED of the engine's 481"
expect "RULE_COVERAGE: summary" "$ROOT/corpus/RULE_COVERAGE.md" \
    "rules: $RULES_USED of 481 used"

echo "docs: $passed passed, $failed failed"
exit "$failed"
