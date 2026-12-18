#!/usr/bin/env python3
"""Check the identity lines the step engine displays.

Every `A=B` clause in a step is evaluated through the library
(`giac-flow-steps -p`): `normal(A-B)`, then `simplify(A-B)`, is 0 when the line is
an identity.  Lines that
are definitions (`u=...`), solutions (`x=...`), conditions (`x<1`), roots with
`±`, series with `...` or units (`_m`) are skipped, not failed.  A line the
evaluator cannot reduce is *unproved*, not wrong.  Steps of a `solve`/`csolve`
chain are equations, not identities: the numeric probe would test them at
arbitrary values of the unknown, so it is not applied there and those lines
stay unproved when `normal`/`simplify` cannot reduce them.

    python3 corpus/check.py corpus/results/core/steps.jsonl

The engine is `build/giac-flow-steps` beside this directory, or $STEPS_BIN.
"""

import argparse
import json
import math
import os
import random
import re
import subprocess
import sys
import zlib
from fractions import Fraction
from pathlib import Path

HERE = Path(__file__).resolve().parent


def default_engine():
    """$STEPS_BIN, or the build's giac-flow-steps beside this directory"""
    if os.environ.get("STEPS_BIN"):
        return os.environ["STEPS_BIN"]
    for name in ("giac-flow-steps", "giac-flow-steps.exe"):
        candidate = HERE.parent / "build" / name
        if candidate.exists():
            return str(candidate)
    return None


BARE = re.compile(r"^[A-Za-z_][A-Za-z_0-9]*$")
SKIP = ("±", "...", "<", ">", "≤", "≥", "≠", "_", "order_size", "%", '"')
NUMBER = re.compile(r"^[-+]?(\d+(\.\d*)?|\.\d+)([eE][-+]?\d+)?$")
NAME = re.compile(r"(?<![A-Za-z0-9_])([A-Za-z_][A-Za-z0-9_]*)")
TOP_CALL = re.compile(r"^\s*([A-Za-z_]\w*)\s*\(")
BINDER = re.compile(
    r"\b(?:limit|sum|series|taylor|solve|dsolve|desolve|implicitdiff|grad|"
    r"factor|expand|simplify|csolve|cfactor|pcoeff|quo|rem|quorem|degree|"
    r"canonical_form)\s*\(")
CONSTANTS = {"pi", "e", "i", "infinity", "oo", "inf", "true", "false"}
PROBE_SAMPLES = 3
PROBE_LIMIT = 1e7


def top_level(text, chars):
    """positions of the characters of `chars` outside brackets"""
    depth = 0
    out = []
    for i, c in enumerate(text):
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
        elif depth == 0 and c in chars:
            out.append(i)
    return out


def clauses(text):
    """top-level commas, ignoring the ones inside calls, vectors and matrices"""
    out, start, depth = [], 0, 0
    for i, c in enumerate(text):
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
        elif c == "," and depth == 0:
            out.append(text[start:i].strip())
            start = i + 1
    out.append(text[start:].strip())
    return [c for c in out if c]


def equalities(clause):
    """the top-level = of a clause, as (left, right); none for an inequality"""
    cuts = [i for i in top_level(clause, "=")
            if (i == 0 or clause[i - 1] not in "<>!=")
            and (i + 1 >= len(clause) or clause[i + 1] != "=")]
    if not cuts:
        return None
    parts = []
    last = 0
    for i in cuts:
        parts.append(clause[last:i].strip())
        last = i + 1
    parts.append(clause[last:].strip())
    return parts


def result_of(text, binary):
    """the value `giac-flow-steps -p` prints after ` -> `"""
    try:
        p = subprocess.run([binary, "-p", "-e", text], capture_output=True,
                           text=True, timeout=60)
    except subprocess.TimeoutExpired:
        return "timeout"
    out = (p.stdout + p.stderr).strip().splitlines()
    line = out[-1] if out else ""
    if " -> " in line:
        return line.rsplit(" -> ", 1)[1].strip()
    return ""


def zero(value):
    if value == "0":
        return True
    if NUMBER.match(value):
        try:
            return abs(float(value)) < 1e-9
        except ValueError:
            return False
    return False


def free_names(text):
    """the bare names in a clause: calls and constants left out"""
    names = []
    for m in NAME.finditer(text or ""):
        if re.match(r"\s*\(", text[m.end():]):
            continue
        name = m.group(1)
        if name in CONSTANTS or name in names:
            continue
        names.append(name)
    return names


def top_call(text):
    """(name, top-level comma-separated args) for a call that is the whole side"""
    s = (text or "").strip()
    m = TOP_CALL.match(s)
    if not m:
        return None, []
    start = m.end() - 1
    depth = 0
    for i in range(start, len(s)):
        if s[i] == "(":
            depth += 1
        elif s[i] == ")":
            depth -= 1
            if depth == 0:
                if i != len(s) - 1:
                    return None, []
                return m.group(1), clauses(s[start + 1:i])
    return None, []


def indefinite_integral_var(side):
    name, args = top_call(side)
    if name != "integrate" or len(args) != 2:
        return None
    variable = args[1].strip()
    return variable if BARE.match(variable) else None


def sample_envs(names, seed):
    """deterministic rational sample points, not the usual 0, 1 or -1"""
    rng = random.Random(seed)
    envs = []
    for _ in range(PROBE_SAMPLES):
        env = {}
        for name in names:
            numerator = rng.randint(100, 9999)
            denominator = rng.randint(100, 9999)
            if rng.random() < 0.5:
                numerator = -numerator
            value = Fraction(numerator, denominator)
            if value != 0 and value != 1 and value != -1:
                env[name] = value
            else:
                env[name] = Fraction(7, 11)
        envs.append(env)
    return envs


def eval_probe(expr, env, binary):
    subs = ",".join(
        f"{name}=({value.numerator}/{value.denominator})"
        for name, value in sorted(env.items()))
    value = result_of(f"evalf(subst(({expr}),{subs}))", binary)
    if not value or value in ("undef", "nan"):
        return None
    try:
        number = float(value)
    except ValueError:
        return None
    if not math.isfinite(number) or abs(number) > PROBE_LIMIT:
        return None
    return number


def probe_false(lhs, rhs, evaluate, seed_text=""):
    """whether two symbolic sides differ at a small deterministic sample

    Only clauses that could be identities are probed: both sides have the same
    non-empty free names, neither contains a binder the substitution would
    capture, and a top-level indefinite integral is compared by differentiating
    both sides (an antiderivative may differ by a constant).  A sample where
    either side is undefined, non-real or huge (near a pole) is skipped, so a
    valid identity is not refused at a singular point.
    """
    if not lhs or not rhs or BARE.match(lhs):
        return False
    if "..." in lhs or "..." in rhs or "±" in lhs or "±" in rhs:
        return False
    if BINDER.search(lhs) or BINDER.search(rhs):
        return False
    left_names = free_names(lhs)
    right_names = free_names(rhs)
    if not left_names or sorted(left_names) != sorted(right_names):
        return False
    variable = indefinite_integral_var(lhs) or indefinite_integral_var(rhs)
    if variable is not None and variable not in left_names:
        return False
    seed = zlib.crc32(f"{lhs}={rhs}".encode("utf-8"))
    for env in sample_envs(sorted(left_names), seed):
        if variable is not None:
            left = evaluate(f"diff(({lhs}),{variable})", env)
            right = evaluate(f"diff(({rhs}),{variable})", env)
        else:
            left = evaluate(lhs, env)
            right = evaluate(rhs, env)
        if left is None or right is None:
            continue
        tolerance = 1e-6 * max(1.0, abs(left), abs(right))
        if abs(left - right) > tolerance:
            return True
    return False


def check_clause(lhs, rhs, binary, cache, probe=True):
    expr = f"({lhs})-({rhs})"
    key = (expr, probe)
    if key in cache:
        return cache[key]
    value = result_of(f"normal({expr})", binary)
    status = "pass" if zero(value) else "unproved"
    if status != "pass":
        value2 = result_of(f"simplify({expr})", binary)
        if zero(value2):
            status, value = "pass", value2
        else:
            value = value or value2
    if probe and status != "pass" and probe_false(
            lhs, rhs, lambda text, env: eval_probe(text, env, binary)):
        status = "failed"
        value = "differs at a random sample (" + str(value or "unproved") + ")"
    cache[key] = (status, value)
    return status, value


def check_file(path, binary, verbose):
    records = [json.loads(line) for line in Path(path).read_text(encoding="utf-8").splitlines()
               if line.strip()]
    cache = {}
    counts = {"pass": 0, "unproved": 0, "failed": 0, "skipped": 0}
    bad = []
    for record in records:
        if not record.get("ok"):
            continue
        equation_record = top_call(record.get("expr") or "")[0] in ("solve", "csolve")
        for step in record["steps"]:
            math = step["math"]
            if any(s in math for s in SKIP):
                counts["skipped"] += 1
                continue
            done = False
            for clause in clauses(math):
                parts = equalities(clause)
                if not parts or len(parts) < 2:
                    continue
                done = True
                for a, b in zip(parts, parts[1:]):
                    if not a or not b or BARE.match(a):
                        counts["skipped"] += 1
                        continue
                    status, value = check_clause(a, b, binary, cache,
                                                  not equation_record)
                    counts[status] += 1
                    if status != "pass":
                        bad.append((record["expr"], step.get("title"), clause, status, value))
            if not done:
                counts["skipped"] += 1
    return counts, bad


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("jsonl", nargs="+")
    parser.add_argument("--bin", default=default_engine())
    parser.add_argument("--verbose", action="store_true")
    args = parser.parse_args()
    binary = args.bin
    if not binary:
        sys.exit("no engine: build giac-flow-steps, or use --bin or set STEPS_BIN")
    total = {"pass": 0, "unproved": 0, "failed": 0, "skipped": 0}
    all_bad = []
    for path in args.jsonl:
        counts, bad = check_file(path, binary, args.verbose)
        for k in total:
            total[k] += counts[k]
        all_bad += bad
        print(f"{path}: " + ", ".join(f"{k} {v}" for k, v in counts.items()))
    print("\n" + ", ".join(f"{k} {v}" for k, v in total.items()))
    if all_bad:
        print("\nNot proved:")
        for expr, title, clause, status, value in all_bad:
            print(f"  {status:8s} {expr}\n           {title or '='}: {clause}")
            if args.verbose:
                print(f"           normal -> {value[:120]}")
    if total["failed"]:
        sys.exit(1)


if __name__ == "__main__":
    main()
