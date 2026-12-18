# The step corpus

`corpus/` is the measured coverage behind the step engine: school and
university exercises, a runner that sends each through the engine and records
what it answers, and two checkers that test the chains it shows.  It came here
from `bintana-giac-flow`, the Bintana library over giac-flow, where it was
first measured against FlowCE's own host build.

`tests/corpus.sh` runs it as a check (Linux and macOS CI): the checkers'
tests, the six corpora through `build/giac-flow-steps`, the line checker and
the chain checker, against floors measured on giac-flow.  `GiacFlow.Verify` in
the Bintana library ports the same checks (start, end, claim and numeric
line); the Bintana application calls it from its dialog after
`lib/mathpaper/StepSource.js` has translated the paper's source.

## The engine it runs

`build/giac-flow-steps -S -e EXPR` prints a problem's steps through the C API
(`gf_call`), in the format of FlowCE's host driver (`hostgiac -S`), and
`giac-flow-steps -p -e EXPR` an evaluation (`EXPR -> value`), which the
checkers use.  The scripts take `build/giac-flow-steps` beside this directory,
or `$STEPS_BIN`, or `--bin`; FlowCE's `hostgiac` still runs them.

The checkers' evaluations go through the same library as the chains, so a
proved line means Giac's `normal` or `simplify` of its two sides' difference
is 0, not that a second engine agrees.  The first runs used the calculator
Giac (FlowCE's host build) as the oracle; `RESULTS.md` keeps both.

The engine is unitless, so `corpus/units.txt` records what happens to
expressions with units (no steps).  The Bintana application carries a literal
unit as a safe constant factor when it can (`3 m/s^2 * x^2` differentiates
with the unit along) and refuses it in the limits, in a function, in an
exponent or in a solve.

## The step contract

The parser turns one `-S` output into:

```json
{
  "title": "Integration by parts",
  "math": "integrate(x*sin(x),x)=(-x*cos(x)+integrate(cos(x),x))",
  "depth": 0,
  "formula": null,
  "method": null
}
```

- `title` is the rule's name; `null` is a line that continues the step above
  (`= ...` in the output).
- `depth` nests a part worked out inside a step (0 is the main line).
- `math` is Giac syntax; a caller's renderer turns it into its 2D form.
- `formula` is `null` here: the `-S` text does not carry it.  The C API's
  `steps` answer does (`steps_formula()` of each `step_t`).
- `method` is the number of ways the problem has and the name of the one taken
  (`F4` on the calculator), or `null`.

The point of the contract is that the `-S` text, the C API's answer and any
other engine produce the same objects; the corpus and the checkers are what
make them comparable.

## Corpus format

One problem per line: `tag<TAB>expression`. `#` starts a comment. The tags
group the report: `derivative`, `integral`, `limit`, `series`, `sum`, `solve`,
`factor`, `implicit`, `implicitdiff`, `gradient`, `decimal`, `ode`, `units`,
and the algebra 2 tags (`complex-zeros`, `division`, `vertex`, …).

## Run

```sh
tests/corpus.sh                                  # all of it, as a check
python3 corpus/steps.py run corpus/corpus/core.txt --rules
python3 corpus/steps.py report corpus/results/core/steps.jsonl
python3 corpus/check.py corpus/results/core/steps.jsonl
python3 corpus/chains.py corpus/results/core/steps.jsonl
python3 corpus/rules.py corpus/results/*/steps.jsonl
(cd corpus && python3 -m unittest test_parse test_check test_chains)
tests/docs.sh                                # docs quote the floors
```

`run` writes `results/<name>/raw/*.txt` (the engine's output, untouched) and
`results/<name>/steps.jsonl`; `--rules` asks `giac-flow-steps` to print each
step's stable rule id, which `rules.py` compares with the engine's `R_*` enum
to report used and unused rules (`RULE_COVERAGE.md` is the current snapshot).
`--method N` asks for a problem's alternate method, as `synthetic.txt` does
with `--method 1` for synthetic division.
`report` prints coverage by tag: how many
problems have steps, the median number of steps and the median time, and the
problems with no steps.  `results/` is ignored by git; a measured report is
`RESULTS.md` next to this file.  The parser and checker tests need no engine.

## Status

On giac-flow (`RESULTS.md`, including `vectors.txt`, `algebra.txt`,
`analysis.txt` and `synthetic.txt`): 464 of 486 problems get steps; the line checker proves 1655 identity clauses,
leaves 467 unproved and finds none wrong; the chain checker
finds no problem.  The refusals are honest (non-elementary integrals,
`e^x=x`, a three-variable factorisation, units, the six ODE `dsolve`
exercises the paper solves in `OdeSolve`), apart from the gaps: the two `grad`
exercises have an answer but no step chain, and one limit of a power whose
exponent and base both depend on `x`.
The **former wrong chains** (`corpus/known.txt`) are refused: `dsolve` gets
no steps, and so do `x^5-x+1=0`, `x^3-2=0` and `x^3-3x+1=0`, of which
FlowCE's engine said "no real solution from this factor" though each has a
real root; giac-flow says it only of a factor `realroot` finds no real root
of.  `tests/corpus.sh` requires those three and the six ODE items refused.
The chain checker alone would miss `x^3-2`: it reads a real root only when
the answer writes it as a plain number, and `2^(1/3)` is not one.

`check.py` also probes each unproved identity-shaped clause at a few
deterministic rational points: a top-level indefinite integral is compared
through its derivative (an antiderivative may differ by a constant), a sample
where either side is undefined, non-real or near a pole is skipped, and a
real mismatch is reported as **failed** (the check exits nonzero).  The
corpus keeps no failed line.

`DELTACE.md` is a read of DeltaCE, FlowCE's fork, for rules worth borrowing.
