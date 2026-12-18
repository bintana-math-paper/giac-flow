#!/usr/bin/env python3
"""Run a corpus through the step engine and report its coverage.

The engine is a binary that prints FlowCE's host format (`-S`): the build's
`giac-flow-steps` beside this directory, $STEPS_BIN, or FlowCE's `hostgiac`.
See README.md.

    python3 corpus/steps.py run corpus/corpus/core.txt [--rules]
    python3 corpus/steps.py report corpus/results/core/steps.jsonl
"""

import argparse
import json
import os
import re
import signal
import statistics
import subprocess
import sys
from pathlib import Path

from check import default_engine

HERE = Path(__file__).resolve().parent
HEADER = re.compile(
    r"^== (?P<input>.*?)   \[(?P<status>ok|NO STEPS), (?P<n>\d+) steps, (?P<ms>\d+) ms\]$")
TITLE = re.compile(r"^(?P<indent>[ ]*)(?P<title>.+?):  (?P<math>.*)$")
ANSWER = "FlowCE answer:"


def parse_output(text):
    """One `-S` output -> the step contract (README.md)."""
    out = {"input": None, "ok": False, "steps": [], "answer": None,
           "method": None, "noise": [], "ms": 0, "rules": []}
    lines = text.splitlines()
    for i, line in enumerate(lines):
        m = HEADER.match(line)
        if m:
            out["input"] = m["input"]
            out["ok"] = m["status"] == "ok"
            out["ms"] = int(m["ms"])
            start = i + 1
            break
    else:
        return out
    for line in lines[start:]:
        s = line.strip()
        if not s:
            continue
        if s.startswith(ANSWER):
            out["answer"] = s[len(ANSWER):].strip()
            break
        if s.startswith("method "):
            out["method"] = s
            continue
        if s.startswith("@rule "):
            rule = s[len("@rule "):].strip()
            out["rules"].append(rule)
            if out["steps"]:
                out["steps"][-1]["rule"] = rule
            continue
        indent = len(line) - len(line.lstrip(" "))
        depth = max(0, (indent - 2) // 4)
        if s.startswith("= "):
            out["steps"].append({"depth": depth, "title": None,
                                 "math": s[2:].strip()})
            continue
        m = TITLE.match(line)
        if m:
            out["steps"].append({"depth": depth,
                                 "title": m["title"].strip(),
                                 "math": m["math"].strip()})
        else:
            out["noise"].append(s)
    return out


def read_corpus(path):
    for number, line in enumerate(Path(path).read_text(encoding="utf-8").splitlines(), 1):
        line = line.rstrip()
        if not line or line.startswith("#"):
            continue
        tag, sep, expr = line.partition("\t")
        if not sep:                      # a line with no tag: the tag is "misc"
            tag, expr = "misc", tag
        yield number, tag.strip(), expr.strip()


def run_one(binary, expr, timeout, show_rules=False, method=None):
    env = None
    if show_rules or method is not None:
        env = os.environ.copy()
        if show_rules:
            env["STEPS_RULES"] = "1"
        if method is not None:
            env["STEPS_METHOD"] = str(method)
    try:
        p = subprocess.run([binary, "-S", "-e", expr], capture_output=True,
                           text=True, timeout=timeout, start_new_session=True,
                           env=env)
        return "ok", p.stdout + p.stderr
    except subprocess.TimeoutExpired as e:
        if e.child is not None:
            try:
                os.killpg(os.getpgid(e.child.pid), signal.SIGKILL)
            except ProcessLookupError:
                pass
        return "timeout", ""
    except OSError as e:
        sys.exit(f"cannot run {binary}: {e}")


def command_run(args):
    binary = args.bin or default_engine()
    if not binary:
        sys.exit("no engine: build giac-flow-steps, or use --bin or set STEPS_BIN")
    if not os.access(binary, os.X_OK):
        sys.exit(f"not executable: {binary}")
    corpus = Path(args.corpus)
    out = Path(args.out) if args.out else HERE / "results" / corpus.stem
    raw = out / "raw"
    raw.mkdir(parents=True, exist_ok=True)
    records = []
    for number, tag, expr in read_corpus(corpus):
        status, text = run_one(binary, expr, args.timeout, args.rules,
                               args.method)
        (raw / f"{number:03d}.txt").write_text(text, encoding="utf-8")
        record = {"tag": tag, "expr": expr, "status": status, **parse_output(text)}
        record["status"] = status
        records.append(record)
        steps = len(record["steps"]) if record["ok"] else 0
        state = ("ok" if record["ok"] and record["steps"]
                 else "no-steps" if record["ok"] else "NO STEPS")
        print(f"{state:8s} {steps:3d} steps  {tag:10s} {expr}", flush=True)
    jsonl = out / "steps.jsonl"
    jsonl.write_text("".join(json.dumps(r, ensure_ascii=False) + "\n" for r in records),
                     encoding="utf-8")
    print(f"\n{len(records)} problems -> {jsonl}")


def median(values):
    return statistics.median(values) if values else 0


def command_report(args):
    records = []
    for path in args.jsonl:
        for line in Path(path).read_text(encoding="utf-8").splitlines():
            if line.strip():
                records.append(json.loads(line))
    tags = {}
    for r in records:
        tags.setdefault(r["tag"], []).append(r)
    print("| tag | problems | with steps | no steps | timeout | median steps | median ms |")
    print("|---|---|---|---|---|---|---|")
    for tag in sorted(tags):
        rows = tags[tag]
        ok = [r for r in rows if r["status"] == "ok" and r["ok"] and r["steps"]]
        none = [r for r in rows if r["status"] == "ok"
                and (not r["ok"] or not r["steps"])]
        bad = [r for r in rows if r["status"] != "ok"]
        print(f"| {tag} | {len(rows)} | {len(ok)} | {len(none)} | {len(bad)} | "
              f"{median([len(r['steps']) for r in ok])} | "
              f"{median([r.get('ms', 0) for r in ok])} |")
    print()
    for tag in sorted(tags):
        none = [r for r in tags[tag] if r["status"] == "ok"
                and (not r["ok"] or not r["steps"])]
        if none:
            print(f"No steps ({tag}):")
            for r in none:
                print(f"  {r['expr']}")
    bad = [r for r in records if r["status"] != "ok"]
    if bad:
        print("\nDid not run:")
        for r in bad:
            print(f"  {r['status']}: {r['expr']}")


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)
    run = sub.add_parser("run", help="run a corpus through the engine")
    run.add_argument("corpus")
    run.add_argument("--bin", help="the engine (default: $STEPS_BIN, or build/giac-flow-steps)")
    run.add_argument("--out", help="output directory (default: corpus/results/<name>)")
    run.add_argument("--timeout", type=int, default=60)
    run.add_argument("--rules", action="store_true",
                     help="ask giac-flow-steps to emit each step's rule id")
    run.add_argument("--method", type=int, default=None,
                     help="ask giac-flow-steps for a problem's alternate method")
    run.set_defaults(func=command_run)
    report = sub.add_parser("report", help="coverage table from one or more steps.jsonl")
    report.add_argument("jsonl", nargs="+")
    report.set_defaults(func=command_report)
    args = parser.parse_args()
    args.func(args)


if __name__ == "__main__":
    main()
