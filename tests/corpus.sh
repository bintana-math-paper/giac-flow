#!/usr/bin/env bash
# The step corpus as a check: its parser and checker tests, the six
# corpora through build/giac-flow-steps, the line checker and the chain
# checker.  The counts are floors measured on giac-flow; a change that loses a
# chain or a proved line fails here, and one that gains raises the floor by
# hand.  corpus/known.txt holds the chains the engine once got wrong: each
# must now be right or refused, and the chain checker finds nothing anywhere.
#
#   tests/corpus.sh [build-dir]
#
# Needs python3; runs on Linux and macOS (the runner kills a stuck problem's
# process group, which Windows does not have).
#
# SPDX-License-Identifier: GPL-3.0-or-later
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
BUILD=$(cd "${1:-$ROOT/build}" && pwd)
export STEPS_BIN="$BUILD/giac-flow-steps"
CORPUS="$ROOT/corpus"
OUT=$(mktemp -d)
trap 'rm -rf "$OUT"' EXIT

# the floors (2026-12-18, giac-flow over GeoGebra's Giac 4a4fd40, and
# the algebra 2 and number-theory chains of FlowCE PR #7)
PROBLEMS=486
WITH_STEPS=464
LINES_PROVED=1655
RULES_USED=379

passed=0
failed=0
ok() { echo "ok    $1"; passed=$((passed + 1)); }
fail() { echo "FAIL  $1"; failed=$((failed + 1)); }

if (cd "$CORPUS" && python3 -m unittest test_parse test_check test_chains) > "$OUT/unit.log" 2>&1; then
    ok "parser and checker tests: $(grep -E '^Ran ' "$OUT/unit.log")"
else
    fail "parser and checker tests: $(tail -n 5 "$OUT/unit.log" | tr '\n' ' ')"
fi

for c in core guide guide2 known units algebra2 vectors algebra analysis synthetic; do
    method=""
    [ "$c" = synthetic ] && method="--method 1"
    python3 "$CORPUS/steps.py" run "$CORPUS/corpus/$c.txt" --out "$OUT/$c" --rules $method > "$OUT/run-$c.log" 2>&1 ||
        fail "run $c: $(tail -n 3 "$OUT/run-$c.log" | tr '\n' ' ')"
done
counts=$(python3 -I - "$OUT" <<'PY'
import json, sys
from pathlib import Path
rs = [json.loads(l) for p in sorted(Path(sys.argv[1]).glob("*/steps.jsonl"))
      for l in p.read_text(encoding="utf-8").splitlines() if l.strip()]
ok = [r for r in rs if r["status"] == "ok" and r["ok"] and r["steps"]]
late = [r["expr"] for r in rs if r["status"] != "ok"]
print(len(rs), len(ok), len(late))
PY
)
read -r problems with_steps timeouts <<< "$counts"
if [ "$problems" = "$PROBLEMS" ] && [ "$timeouts" = 0 ]; then
    ok "$problems problems run, none stopped"
else
    fail "$problems problems run (expected $PROBLEMS), $timeouts stopped"
fi
if [ "$with_steps" -ge "$WITH_STEPS" ]; then
    ok "$with_steps problems with steps (floor $WITH_STEPS)"
else
    fail "$with_steps problems with steps, below the floor $WITH_STEPS"
fi

if ! python3 "$CORPUS/check.py" "$OUT"/*/steps.jsonl > "$OUT/check.log" 2>&1; then
    fail "lines: check.py found a wrong line: $(grep -E '^pass [0-9]+|^  failed' "$OUT/check.log" | tr '\n' ' ' | cut -c1-400)"
fi
summary=$(grep -E '^pass [0-9]+' "$OUT/check.log" | tail -n 1)
proved=$(printf '%s' "$summary" | sed -E 's/^pass ([0-9]+).*/\1/')
failed=$(printf '%s' "$summary" | sed -nE 's/.*failed ([0-9]+).*/\1/p')
if [ -n "$proved" ] && [ "$proved" -ge "$LINES_PROVED" ] && [ "$failed" = 0 ]; then
    ok "lines: $summary (floor $LINES_PROVED proved, 0 failed)"
else
    fail "lines: ${summary:-no summary} (floor $LINES_PROVED proved, 0 failed)"
fi

if python3 "$CORPUS/chains.py" "$OUT"/*/steps.jsonl > "$OUT/chains.log" 2>&1; then
    ok "chains: $(tail -n 1 "$OUT/chains.log")"
else
    fail "chains: $(grep -vE '^$' "$OUT/chains.log" | head -n 8 | tr '\n' ' ' | cut -c1-600)"
fi

if python3 "$CORPUS/rules.py" "$OUT"/*/steps.jsonl > "$OUT/rules.log" 2>&1; then
    used=$(sed -n 's/^rules: \([0-9]*\) of .*/\1/p' "$OUT/rules.log" | head -n 1)
    if [ -n "$used" ] && [ "$used" -ge "$RULES_USED" ]; then
        ok "rules: $(head -n 1 "$OUT/rules.log") (floor $RULES_USED)"
    else
        fail "rules: $used used, below the floor $RULES_USED: $(head -n 1 "$OUT/rules.log")"
    fi
else
    fail "rules: $(tail -n 3 "$OUT/rules.log" | tr '\n' ' ' | cut -c1-400)"
fi

# the former wrong chains: a polynomial with a real root and no factor over Q
# gets no steps rather than "no real solution"
refused=$(python3 -I - "$OUT/known/steps.jsonl" <<'PY'
import json, sys
want = {"solve(x^5-x+1=0,x)", "solve(x^3-2=0,x)", "solve(x^3-3*x+1=0,x)"}
rs = [json.loads(l) for l in open(sys.argv[1], encoding="utf-8") if l.strip()]
print(sum(1 for r in rs if r["expr"] in want and not (r["ok"] and r["steps"])))
PY
)
if [ "$refused" = 3 ]; then
    ok "no \"no real solution\" for x^5-x+1, x^3-2, x^3-3x+1: refused"
else
    fail "only $refused of x^5-x+1, x^3-2, x^3-3x+1 refused"
fi

# the ODE exercises in known.txt: the step engine has no dsolve rules and
# refuses them instead of showing a wrong chain
ode_refused=$(python3 -I - "$OUT/known/steps.jsonl" <<'PY'
import json, sys
want = {
    "dsolve(diff(y,x)=y,y,x)",
    "dsolve(x*diff(y,x)-y=2*x^2*y,y,x)",
    "dsolve(diff(y,x)=y/x+y^2/x^2,y,x)",
    "dsolve(y^2*cos(x)+(4+5*y*sin(x))*diff(y,x)=0,y,x)",
    "dsolve(diff(y,x,2)-diff(y,x)-2*y=4*x^2,y,x)",
    "dsolve(diff(y,x,2)+2*diff(y,x)+2*y=sin(2*x)+cos(2*x),y,x)",
}
rs = [json.loads(l) for l in open(sys.argv[1], encoding="utf-8") if l.strip()]
print(sum(1 for r in rs if r["expr"] in want and not (r["ok"] and r["steps"])))
PY
)
if [ "$ode_refused" = 6 ]; then
    ok "no ODE chain: six dsolve items refused"
else
    fail "only $ode_refused of six dsolve ODE items refused"
fi

echo "corpus: $passed passed, $failed failed"
exit "$failed"
