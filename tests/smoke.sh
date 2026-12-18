#!/usr/bin/env bash
# The build's smoke test: Giac evaluates, and the step engine explains, a few
# problems whose answers are known.  Runs on Linux, macOS and Windows (MSYS2).
#
#   tests/smoke.sh [build-dir]
#
# Each check prints `ok` or `FAIL` with what came out; the exit status is the
# number of failures (0: all pass).
set -u

BUILD=${1:-build}
EXE=""
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) EXE=.exe ;; esac
EVAL="$BUILD/giac-flow-eval$EXE"
STEPS="$BUILD/giac-flow-steps$EXE"
failed=0
passed=0

# expect <label> <text that must appear> <command...>
expect() {
    local label=$1 want=$2
    shift 2
    local out
    out=$("$@" 2>&1 | tr -d '\r')
    if printf '%s' "$out" | grep -qF -- "$want"; then
        echo "ok    $label"
        passed=$((passed + 1))
    else
        echo "FAIL  $label: wanted '$want', got: $(printf '%s' "$out" | head -n 3 | tr '\n' ' ' | cut -c1-300)"
        failed=$((failed + 1))
    fi
}

# Giac
expect "exact rational"        "200/3 -> 200/3"             "$EVAL" "200/3"
expect "square root reduced"   "-> 2*√2"                    "$EVAL" "sqrt(8)"
expect "factor x^12-1"         "(x^4-x^2+1)"                "$EVAL" "factor(x^12-1)"
expect "30 digits"             "0.666666666666666666666666666667e2" "$EVAL" "evalf(200/3,30)"
expect "simplify a log ratio"  "-> 3 "                      "$EVAL" "simplify(ln(8)/ln(2))"
expect "decimal literal"       "2.5+2.5 -> 5.0"             "$EVAL" "2.5+2.5"
expect "integral"              "-x*cos(x)+sin(x)"           "$EVAL" "integrate(x*sin(x),x)"
expect "differential equation" "c_0*exp(x)"                 "$EVAL" "desolve(y'=y,y)"
expect "solve"                 "list[-√2,√2]"               "$EVAL" "solve(x^2=2,x)"
expect "proper fraction"       "66+2/3"                     "$EVAL" "propfrac(200/3)"

# the step engine
expect "steps: by parts"       "Integration by parts:"      "$STEPS" -S -e "integrate(x*sin(x),x)"
expect "steps: product rule"   "Product rule:"              "$STEPS" -S -e "diff(x^2*sin(x),x)"
expect "steps: two numbers"    "Two numbers: product c, sum b:" "$STEPS" -S -e "factor(x^2-5*x+6)"
expect "steps: over Q"         "[ok,"                       "$STEPS" -S -e "factor(x^10-1)"
expect "steps: a Taylor limit" "Use the Taylor series"      "$STEPS" -S -e "limit(sin(x)/x,x,0)"
expect "steps: an overflow is undef" "[ok,"                 "$STEPS" -S -e "limit((1+1/x)^x,x,+infinity)"
expect "steps: implicitdiff"   "[ok,"                       "$STEPS" -S -e "implicitdiff(x^2+y^2=1,x,y)"
expect "steps: gcd"            "Greatest common divisor"   "$STEPS" -S -e "gcd(12,18)"
expect "steps: gcd polynomial" "Factor both"               "$STEPS" -S -e "gcd(x^2-1,x-1)"
expect "steps: lcm"            "Least common multiple"     "$STEPS" -S -e "lcm(4,6)"
expect "steps: integer division" "Integer division"        "$STEPS" -S -e "irem(7,3)"
expect "steps: quotient"       "Quotient"                  "$STEPS" -S -e "iquo(7,3)"
expect "steps: normal"         "Common denominator"        "$STEPS" -S -e "normal(1/x+1/y)"
expect "steps: simplify"       "Simplify"                  "$STEPS" -S -e "simplify((x^2-1)/(x-1))"

echo "smoke: $passed passed, $failed failed"
exit "$failed"
