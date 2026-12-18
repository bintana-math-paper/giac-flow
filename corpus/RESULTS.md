# Measured coverage

## giac-flow

Engine: giac-flow, FlowCE's step engine ported to GeoGebra's desktop Giac,
through the C API (`build/giac-flow-steps`); the checkers' evaluations
through the same library.  2026-12-18.  All ten corpora, 486 problems;
`tests/corpus.sh` keeps these counts as floors: 464 with steps, 1655 proved
identity clauses, 467 unproved, 0 failed, 1189 skipped, no chain problem.

The expansion since 2026-12-11 adds the guide-examples definitions and the
rest of the selected AM II topics (composite and implicit functions, curves
and line integrals, multiple integrals and a surface area), the AM I
Mac Laurin series and limits by series, eight decimal-literal cases, the
algebra 2 chains, the number-theory chains (`gcd`, `lcm`, `irem`, `iquo`),
the rational-simplification chains (`normal`, `simplify`), six refused ODE
exercises, and the `vectors`, `algebra`, `analysis` and `synthetic` corpora
for vector and curve rules, partial fractions, systems, inequalities,
absolute values, rational/exponential/log/trig equations, repeated roots,
series tests, integral applications and synthetic division.

| tag | problems | with steps | no steps | median steps | median ms |
|---|---|---|---|---|---|
| absolute | 10 | 10 | 0 | 2.5 | 1.0 |
| application | 3 | 3 | 0 | 6 | 19 |
| complete-square | 3 | 3 | 0 | 5 | 1 |
| complex-arith | 13 | 13 | 0 | 1 | 1 |
| complex-zeros | 10 | 10 | 0 | 10.0 | 2.0 |
| curve | 22 | 22 | 0 | 4.5 | 1.0 |
| decimal | 8 | 8 | 0 | 3.5 | 1.0 |
| degree | 2 | 2 | 0 | 2.0 | 1.0 |
| derivative | 55 | 55 | 0 | 5 | 1 |
| division | 7 | 7 | 0 | 9 | 1 |
| exponential | 6 | 6 | 0 | 7.5 | 2.5 |
| factor | 20 | 19 | 1 | 4 | 2 |
| gcd | 2 | 2 | 0 | 2.5 | 1.0 |
| gradient | 2 | 0 | 2 | 0 | 0 |
| implicit | 6 | 6 | 0 | 6.0 | 1.0 |
| implicitdiff | 1 | 1 | 0 | 5 | 1 |
| inequality | 10 | 10 | 0 | 7.0 | 1.0 |
| integral | 107 | 103 | 4 | 6 | 3 |
| iquo | 1 | 1 | 0 | 2 | 1 |
| irem | 1 | 1 | 0 | 2 | 1 |
| lcm | 2 | 2 | 0 | 2.0 | 1.0 |
| limit | 41 | 40 | 1 | 2.0 | 2.0 |
| logarithm | 6 | 6 | 0 | 5.0 | 2.0 |
| normal | 2 | 2 | 0 | 1.0 | 1.0 |
| ode | 6 | 0 | 6 | 0 | 0 |
| partialfraction | 5 | 5 | 0 | 6 | 2 |
| poly-from-zeros | 6 | 6 | 0 | 7.0 | 1.0 |
| rational | 6 | 6 | 0 | 8.0 | 2.0 |
| series | 29 | 29 | 0 | 5 | 2 |
| simplify | 2 | 2 | 0 | 1.0 | 1.0 |
| solve | 12 | 8 | 4 | 4.0 | 1.0 |
| sum | 36 | 36 | 0 | 5.0 | 4.5 |
| system | 7 | 7 | 0 | 6 | 1 |
| trig | 15 | 15 | 0 | 4 | 4 |
| units | 4 | 0 | 4 | 0 | 0 |
| vector | 12 | 12 | 0 | 4.0 | 1.0 |
| vertex | 6 | 6 | 0 | 12.0 | 1.0 |
| **all** | **486** | **464** | **22** | | |

By corpus: core 56 of 62, guide 126 of 127, guide2 52 of 54, known 2 of 11,
units 0 of 4, algebra2 41 of 41, vectors 34 of 34, algebra 89 of 89,
analysis 61 of 61, synthetic 3 of 3.

- **Lines** (`check.py`): 1655 proved, 467 unproved, 0 failed, 1189 skipped
  (definitions, conditions, substitutions, equations, `±`, series and the
  display-text lines of vectors and curves).  The unproved are substitutions
  (`integrate(f,x)=integrate(g,u)`, true only with `u` and `du`), equation
  steps (`2*x=8`, where `solve`/`csolve` chains are not probed as identities),
  a formula with `abs(a)`, a trigonometric substitution's triangle,
  antiderivatives differing by a constant and vector/curve display identities;
  none is wrong.  A deterministic rational probe compares an unproved identity
  with the same free names on both sides at a few points, differentiating a
  top-level indefinite integral, and skips samples that are undefined, non-real
  or near a pole; a real difference is `failed` and makes `check.py` exit
  nonzero.
- **Chains** (`chains.py`): no problem.  Decimal literals in series inputs
  normalize to their exact fractions so the chain's first line is found.
- **Rules** (`rules.py`, from `steps.py run --rules`): 379 of the engine's 481
  stable rule ids are used, in 2881 steps across 464 problems; the 102 unused
  ids are listed in `RULE_COVERAGE.md`.  Each `steps` step now carries its
  stable `rule` id, and alternate methods carry a stable `method_id` (the
  `synthetic` corpus runs with `--method 1` to exercise synthetic division).
- **Decimals** (`core.txt`, tag `decimal`): `diff`, indefinite and definite
  `integrate`, `limit`, `series`, `solve` and a real `0.5` denominator all
  get steps, with every decimal read as its exact fraction.
- **Known refusals** (`known.txt`): the two cubics and the quintic get no
  steps; the six ODE `dsolve` exercises (AM II guide Práctica 12 and
  `guide-examples.mpaper`) are refused because the step engine has no
  `dsolve` rules, with the paper's `OdeSolve` doing them; `implicitdiff` and
  `diff(atan(y/x),x)` now get their chains under the corpus' argument order
  and `atan` spelling.
- **Against the calculator build** (the sections below, measured on the
  earlier 195-problem corpus): the same chains in 71 problems, the same up to
  spacing, `√` and parentheses in 99, small textual differences in 12; three
  lost (the two `grad` exercises, an input convention of the calculator, and
  the limit `limit((((x-1)*sqrt(2-x))/(x^2-1))^(-(x^2+1)/(x-1)),x,1)`), one
  gained.  Of the calculator's two known wrong chains, `dsolve(diff(y,x)=y,y,x)`
  now gets no steps.
- **Earlier fixes kept below**: `eq_factor` says "no real solution" only when
  `realroot` finds none; `chains.py` reads both `list[...]` and `x=...`
  solution lists and asks `evalf` for the claim probe.

# FlowCE's host build (the first oracle)


Engine: FlowCE `aa2c5cb` (2026-11-27), its host build of the pinned Giac
`95bfe97` (`tools/hostgiac/build.sh worktree`). Corpus: `corpus/core.txt`
(54 unit-free problems) and `corpus/units.txt` (4 with units). One process per
problem; the engine's own 20 s alarm applies inside it.

| tag | problems | with steps | no steps | median steps | median ms |
|---|---|---|---|---|---|
| derivative | 10 | 10 | 0 | 3 | 0 |
| integral | 14 | 10 | 4 | 5 | 1 |
| limit | 8 | 8 | 0 | 4.5 | 1 |
| series | 4 | 4 | 0 | 2 | 1 |
| sum | 4 | 4 | 0 | 3.5 | 0.5 |
| solve | 7 | 6 | 1 | 4.5 | 0 |
| factor | 7 | 6 | 1 | 2.5 | 0 |
| **core** | **54** | **48 (89 %)** | **6** | | |
| units | 4 | 0 | 4 | — | — |

The six refusals are honest, not failures:

- `integrate(x^2*exp(-x^2),x)`, `integrate(exp(-x^2),x)`,
  `integrate(sqrt(1+x^3),x)`, `integrate(sin(x)/x,x)` — non-elementary
  (erf, elliptic, Si); the engine leaves them to Giac's answer.
- `solve(exp(x)=x,x)` — no real solution.
- `factor(x^3+y^3+z^3-3x*y*z)` — three variables beyond grouping.

The four unit problems have no steps because the host build is unitless: the
engine treats `_m` as a symbol. Units are the paper's problem to solve around
the engine (`Units` normalization), not something to expect from this build.

## The AM I guide

`corpus/guide.txt` is 127 exercises from the two Análisis Matemático I guides
(Práctica 2: limits; 4: derivatives; 5: antiderivatives; 8: sequences and
series), hand-transcribed to GiAC syntax. The PDF's fraction layout is not
copied.

| tag | problems | with steps | no steps | median steps | median ms |
|---|---|---|---|---|---|
| derivative | 22 | 22 | 0 | 5 | 1 |
| factor | 2 | 2 | 0 | 6 | 2 |
| integral | 60 | 60 | 0 | 5 | 3 |
| limit | 18 | 17 | 1 | 2 | 2 |
| series | 15 | 15 | 0 | 5 | 2 |
| solve | 2 | 2 | 0 | 5.5 | 2 |
| sum | 8 | 8 | 0 | 5.5 | 4 |
| **guide** | **127** | **126** | **1** | | |

Line check: **524 clauses proved, 0 failed**, 48 unproved, 216 skipped. Chain
check: **0 problems**.

The PDF's fraction layout hid the most interesting items: a cube root read as
`5*sin`, `x^4` under a cube root, `(x+2)^2/√x`, `x/√(2+x)`, `e^(x^2)` read as
`e^x`, and `√3−√(3+x)` read as `3−√(3+x)`. Corrected, they show the engine
handling the conjugate, the cube root, the variable-exponent limits (one of
which has no two-sided limit: 0 from the left, +∞ from the right), the trig
powers, the improper integrals and the integral/ratio/alternating tests.

All but one limit have a chain. Its 60 antiderivatives are all elementary; the
core corpus' refusals are the non-elementary integrals (erf, elliptic, Si) the
guide does not ask for.

## The AM II guide

`corpus/guide2.txt` is 54 exercises from the Análisis Matemático II guide
(Práctica 4: partial derivatives; 5: gradient; 6: implicit differentiation;
9: multiple integrals).

| tag | problems | with steps | no steps |
|---|---|---|---|
| derivative | 20 | 20 | 0 |
| gradient | 2 | 0 | 2 |
| implicit | 6 | 6 | 0 |
| integral | 26 | 26 | 0 |
| **guide2** | **54** | **52** | **2** |

Line check: **424 clauses proved, 0 failed**, 61 unproved, 64 skipped. Chain
check: **0 problems**.

What is supported: first, second and mixed partial derivatives; the chain rule
in several variables; implicit differentiation; and iterated multiple integrals
with variable bounds, where the engine works the inner integral and then the
outer one.  The two gradient exercises are refused: this build has no `grad`
step chain.

Out of the step engine's scope, not gaps: a line or surface integral, and
Green/Gauss/Stokes, are set up by the paper (the parameterization, the region)
and reduced to the iterated integrals the engine already explains; ODEs are
`OdeSolve`'s. The genuine gap is multivariable Taylor and extrema (the paper
computes them, but no chain explains them).

## Known wrong chains and traps

Recorded in `corpus/known.txt`, not counted:

- `dsolve(diff(y,x)=y,y,x)`: the engine does not refuse it; it takes the
  `diff(y,x)` inside as a derivative of the variable `y` and ends at
  `d*solve(...)=0.0`. The paper solves ODEs in `OdeSolve`.
- `solve(x^5-x+1=0,x)`: the chain says *"No real solution from this factor"*
  and the answer is `x=-1.1673`, a real root. The engine's own check did not
  catch it.
- `implicitdiff(x^2+y^2=1,y,x)`: the step engine takes
  `implicitdiff(eq, independent, dependent)`, the reverse of Giac's own
  `(eq, dependent, independent)`; called with Giac's order it answers the
  reciprocal, correctly labelled `dx/dy`. The adapter (`StepSource.engine`,
  in the application) swaps.
- `diff(arctan(y/x),x)`: `arctan` is read as `a*r*c*tan`, a product; the answer
  is confidently wrong. The adapter writes `atan`.

Besides the argument order, the paper's `integrate(f, a, b, x)` (Qalculate's)
has to be reordered to Giac's `integrate(f, x, a, b)`; the corpus' multiple
integrals are written in Giac's order.

The second one is the important result of this stage: **"a chain is shown only
once checked" is not a guarantee we can inherit**. Every line has to be
verified by a second evaluator (the `factorcheck.py` pattern), or the paper
shows a wrong derivation with confidence.

## Verification

`check.py` evaluates every `A=B` clause of every step with the oracle's plain
cast: `normal((A)-(B))`, then `simplify` when that is not zero. On the core
corpus:

- **165 clauses proved**, **0 failed**, 27 unproved, 82 skipped.
- The 82 skipped are not identities: definitions (`u=...`, `dv=...`), solutions
  (`x=...`), parameters (`a=1`), conditions (`x<1`), roots with `±`, series
  with `...`, units (`_m`) and lines with no `=`.
- The 27 unproved are context, not errors: substitution lines (`u=...` puts the
  two sides in different variables), the trig substitution of `sqrt(x^2+9)`,
  limit values, a series' convergence condition, and equation operations
  (`2* x+3-3=(11-3)`) that validate an equation, not an identity.

The two known-wrong chains show the limit of line checking:

- `dsolve`: the line `d*solve(...)=0.0` is *algebraically* 0.0, so it passes.
  The chain still does not explain the input.
- `solve(x^5-x+1)`: "No real solution" is a claim, not an identity, and the
  answer is a real root.

So line-level verification is necessary but not sufficient. `chains.py` checks
the chain instead:

- **start**: a derivative, integral or limit chain mentions its operation, and
  a series or factorisation chain mentions its argument;
- **end**: the last step that is not a "Check:" line ends at the engine's
  answer (40 core problems have one expression to compare);
- **claim**: a "no real solution" claim when the answer is a real number.

It catches both known chains (`wrong-start` for `dsolve`, `claim-vs-answer` for
the quintic) and reports **0** problems on the core corpus.

## What the output looks like

`-S` prints one line per step, indented by `2 + 4*depth`, a titled step as
`title:  math` and a continuation as `= math`, then `FlowCE answer:`. The
parser turns that into the contract in `README.md`. A title can contain a
single colon (`Two numbers: product c, sum b:  ...`); the parser had to accept
it, and `test_parse.py` now pins it.

Two quality notes for the next stage:

- `integrate(1/(a^2+x^2),x)` shows `atan(x/|a|)/|a|` in the chain but the
  answer is `atan(x/a)/a`: the assumption on `a` is not stated.
- `diff(atan(x/a),x)` goes through `1/((1+(x/a)^2)*a)`; fine for `a≠0`, but
  the assumption is implicit.

## Reproduce

```sh
STEPS_BIN=/path/to/hostgiac-worktree \
    python3 corpus/steps.py run corpus/corpus/core.txt
STEPS_BIN=/path/to/hostgiac-worktree \
    python3 corpus/steps.py run corpus/corpus/units.txt
python3 corpus/steps.py report \
    corpus/results/core/steps.jsonl corpus/results/units/steps.jsonl
python3 corpus/check.py corpus/results/core/steps.jsonl
python3 corpus/chains.py corpus/results/core/steps.jsonl
python3 corpus/test_parse.py
python3 corpus/test_check.py
python3 corpus/test_chains.py
```

`check.py` proves the identity clauses of the steps with the oracle's plain
cast (`normal(A-B)`), and reports the ones it cannot (a substitution, an
equation step, a limit value). `results/` is ignored; the goldens in
`corpus/golden/` keep the parser tests independent of the engine.

## Next

1. The stage 2 plugin is built (`../bintana-giac`) and the app has **Show
   steps**, **Insert in the paper** and **What is this?** over it; the corpus
   still runs against the host build, as an oracle for both.
2. Units: the engine is unitless.  The application now takes a literal unit as
   a safe constant symbol when it is outside the limits, functions, exponents
   and solves (`3 m/s^2 * x^2` differentiates with the unit along for the
   ride), and refuses it otherwise; a unit a definition carries is already a
   symbol.
3. Assumptions: `a ≠ 0`, `a > 0` are not stated, which is why
   `integrate(1/(a^2+x^2),x)` shows `atan(x/|a|)` and answers `atan(x/a)`.
   The application now refuses a chain whose parameters sit where the engine
   may assume something (`StepSource.conditions`): 5 of these corpus
   problems, all of them the real class (this one, `atan(x/a)`,
   `atan(y/x)`, a quotient with parameters, `sum(x^n, n, 0, ∞)`).  Stating or
   passing the assumption is still the paper's work.
4. More coverage: the AM II `guide-examples.mpaper` needs its definitions
   expanded before the corpus can read it, and the PDF items the fraction
   layout made ambiguous are still hand-corrected.
5. The dialogs run the same chain checks as `chains.py` through `Giac.Eval`
   (`StepSource.verify`), plus the numeric part of `check.py`
   (`StepSource.wrongLine`): over the earlier corpus, 1 046 lines evaluated, the same
   two problems and no false line.  A decimal literal used to kill the host
   build; the plugin writes it as an exact fraction first.
