#!/usr/bin/env python3
"""Report the step-rule coverage of corpus results.

    python3 corpus/rules.py corpus/results/*/steps.jsonl

Reads the `rules` recorded by `corpus/steps.py run --rules` and compares them
with the R_* enum in src/steps/steps.cc.  Exits nonzero when no rule was
recorded or when a result names a rule not in the enum.
"""
import argparse
import json
import sys
from collections import Counter
from pathlib import Path

sys.dont_write_bytecode = True

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(ROOT / "tools"))
import catpack  # noqa: E402


def wrap(words, width=78):
    lines, line = [], ""
    for word in words:
        if line and len(line) + 1 + len(word) > width:
            lines.append(line)
            line = word
        else:
            line = word if not line else line + " " + word
    if line:
        lines.append(line)
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("jsonl", nargs="+")
    parser.add_argument("--source", default=str(ROOT / "src/steps/steps.cc"))
    args = parser.parse_args()
    source = Path(args.source).read_text(encoding="utf-8")
    all_rules = catpack.rule_ids_from_source(source)
    known = set(all_rules)
    used = Counter()
    problems = with_rules = 0
    unknown = set()
    for path in args.jsonl:
        for line in Path(path).read_text(encoding="utf-8").splitlines():
            if not line.strip():
                continue
            record = json.loads(line)
            problems += 1
            rules = record.get("rules") or []
            if rules:
                with_rules += 1
            for rule in rules:
                if rule in known:
                    used[rule] += 1
                else:
                    unknown.add(rule)
    if not used:
        print("rules: no rule ids recorded (run corpus/steps.py run --rules)",
              file=sys.stderr)
        sys.exit(1)
    if unknown:
        print("rules: unknown rule id(s): " + ", ".join(sorted(unknown)),
              file=sys.stderr)
        sys.exit(1)
    unused = [rule for rule in all_rules if rule not in used]
    print(f"rules: {len(used)} of {len(all_rules)} used "
          f"({sum(used.values())} uses in {with_rules} of {problems} problems)")
    print(f"unused ({len(unused)}):")
    print(wrap(unused))


if __name__ == "__main__":
    main()
