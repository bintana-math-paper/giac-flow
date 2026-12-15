#!/usr/bin/env python3
"""Chain-level checks that line identities do not make.

`check.py` proves the algebra of a line; this checks the chain:

- **start**: for a derivative, integral, limit, series or factorisation, the
  input's argument appears somewhere in the steps (`dsolve` is the special
  case: its operation never appears);
- **end**: the last step that is not a "Check:" line ends at the engine's
  answer, when the answer is one expression and not a list of solutions;
- **claim**: a "no real solution" claim when the answer is a real number.

    python3 corpus/chains.py corpus/results/core/steps.jsonl

The engine is `build/giac-flow-steps` beside this directory, or $STEPS_BIN.
"""

import argparse
import json
import os
import re
import sys
from fractions import Fraction
from pathlib import Path

from check import NUMBER, clauses, default_engine, equalities, zero

CLAIM = re.compile(r"no real (?:solution|roots?)", re.I)
TOP = re.compile(r"^\s*([A-Za-z_]\w*)\s*\(")
VALUE = re.compile(r"(?:^|,)\s*[A-Za-z_]\w*\s*=\s*([^,]+)")
REAL = re.compile(r"^[-+]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][-+]?\d+)?$")
LIST = re.compile(r"^\s*(?:list)?\[(.*)\]\s*$")


def top_op(text):
    m = TOP.match(text or "")
    return m.group(1) if m else None


def inside(text):
    """what is inside the first call, or None"""
    at = (text or "").find("(")
    if at < 0:
        return None
    depth = 0
    for i in range(at, len(text)):
        if text[i] == "(":
            depth += 1
        elif text[i] == ")":
            depth -= 1
            if depth == 0:
                return text[at + 1:i]
    return None


def first_piece(text):
    """the first top-level comma piece of the first call's argument"""
    arg = inside(text)
    if arg is None:
        return None
    parts = clauses(arg)
    return parts[0] if parts else None


DECIMAL = re.compile(r"(?<![A-Za-z0-9_.])(\d+\.\d+)(?![A-Za-z0-9_.])")


def decimal_fraction(match):
    value = Fraction(match.group(1))
    return (f"{value.numerator}/{value.denominator}"
            if value.denominator != 1 else str(value.numerator))


def normalized(text):
    return re.sub(r"[\s*]", "", DECIMAL.sub(decimal_fraction, text or ""))


def real_values(answer):
    """the plain real numbers among the solution values (`x=3*i` and `pi/6` are
    not): `x=2, x=3` as the calculator's Giac writes them, or `list[2,3]` and
    `[2,3]` as the desktop Giac does"""
    text = answer or ""
    m = LIST.match(text)
    if m:
        items = [item.strip() for item in m.group(1).split(",")]
        return [item for item in items if REAL.match(item)]
    values = []
    for m in VALUE.finditer(text):
        if REAL.match(m.group(1).strip()):
            values.append(m.group(1).strip())
    return values


def real_answer(answer):
    return bool(real_values(answer))


def claim_lhs(math):
    """F in the claim's `F=0`, or the math itself"""
    parts = equalities(math or "")
    return parts[0] if parts and len(parts) >= 2 and parts[0] else (math or "")


def claim_problems(record, probe=None):
    """a 'no real solution' claim against a real root of the claimed factor"""
    problems = []
    if not record.get("ok") or not record.get("steps"):
        return problems
    answer = record.get("answer") or ""
    values = real_values(answer)
    for step in record["steps"]:
        if not CLAIM.search(step.get("title") or "") or not values:
            continue
        if probe is None:
            problems.append(("claim-vs-answer", step["title"], answer))
            return problems
        factor = claim_lhs(step.get("math") or "")
        for value in values:
            # evalf: the library reads the decimal as an exact fraction
            result = probe(f"evalf(subst({factor},x,({value})))")
            try:
                if abs(float(result)) < 1e-3:
                    problems.append(("claim-vs-answer", step["title"], f"{factor} at x={value}"))
                    return problems
            except ValueError:
                continue
    return problems


def shape_problems(record):
    """start only, with no evaluator"""
    problems = []
    if not record.get("ok") or not record.get("steps"):
        return problems
    op = top_op(record.get("input"))
    if op in ("dsolve", "desolve"):
        if not any(op in (s.get("math") or "") for s in record["steps"]):
            problems.append(("wrong-start", op, record["steps"][0].get("math", "")))
    elif op in ("diff", "integrate", "limit"):
        if not any(op in (s.get("math") or "") for s in record["steps"]):
            problems.append(("wrong-start", op, record["steps"][0].get("math", "")))
    elif op in ("series", "factor"):
        arg = first_piece(record.get("input") or "")
        if arg:
            needle = normalized(arg)
            if not any(needle in normalized(s.get("math")) for s in record["steps"]):
                problems.append(("wrong-start", arg, record["steps"][0].get("math", "")))
    return problems


def end_problem(record, probe):
    """the last non-Check step against the answer, when the answer is one expression"""
    answer = (record.get("answer") or "").strip()
    if not answer or "=" in answer or answer.startswith(("converges", "diverges")):
        return None
    if answer.startswith(("[", "list[")):  # solve's list, [] when none is real
        return None
    answer = answer.split("~")[0].strip()
    for step in reversed(record["steps"]):
        if (step.get("title") or "").strip().lower().startswith("check"):
            continue
        parts = equalities(step.get("math") or "")
        if not parts or len(parts) < 2 or not parts[-1]:
            continue
        rhs = parts[-1]
        value = probe(f"normal(({rhs})-({answer}))")
        if zero(value):
            return None
        if NUMBER.match(value):
            return ("wrong-end", rhs, answer, value)
        return None
    return None


def check(record, probe=None):
    problems = shape_problems(record) + claim_problems(record, probe)
    if probe is not None:
        end = end_problem(record, probe)
        if end:
            problems.append(end)
    return problems


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("jsonl", nargs="+")
    parser.add_argument("--bin", default=default_engine())
    args = parser.parse_args()
    binary = args.bin
    if not binary:
        sys.exit("no engine: build giac-flow-steps, or use --bin or set STEPS_BIN")

    def probe(expr):
        import subprocess
        try:
            p = subprocess.run([binary, "-p", "-e", expr], capture_output=True,
                               text=True, timeout=60)
        except subprocess.TimeoutExpired:
            return ""
        line = (p.stdout + p.stderr).strip().splitlines()[-1] if p.stdout or p.stderr else ""
        return line.rsplit(" -> ", 1)[1].strip() if " -> " in line else ""

    found = 0
    for path in args.jsonl:
        for line in Path(path).read_text(encoding="utf-8").splitlines():
            if not line.strip():
                continue
            record = json.loads(line)
            problems = check(record, probe)
            if problems:
                found += len(problems)
                for problem in problems:
                    print(f"{problem[0]:16s} {record['expr']}")
                    print("                 " + "  ->  ".join(str(p) for p in problem[1:]))
    print(f"\n{found} chain problem(s)")
    sys.exit(1 if found else 0)


if __name__ == "__main__":
    main()
