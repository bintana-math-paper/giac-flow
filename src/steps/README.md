# The step engine

From [FlowCE](https://github.com/tommyb3ll/FlowCE) by tommyb3ll (GPL-3.0),
commit `aa2c5cb44369265b7aceb727fbdf2ffb75d5c1cc` (2026-11-27), where it runs
on a calculator port of Giac (`tommyb3ll/ti-ce-giac` at `95bfe97`).  Here it
runs on the desktop Giac in `vendor/giac`.

| file | from FlowCE | what changed here |
|---|---|---|
| `steps.cc`, `steps.h`, `steps_text.h`, `steps_m3.inc`, `steps_m3c.inc`, `steps_series24.inc` | `src/` | four range inserts go through `flow_insert`; `steps.h` includes `flow_compat.h`; the evaluation helpers (`ev`, `degx`, `ratn`, `nrm`, `dnm`, `nmr`, `ab`, `evf`, `sub`, `evx`) turn the desktop Giac's exceptions into `undef` (`flow_undef_on_error`); `eq_factor` says "No real solution from this factor" only of a factor `realroot` finds no real root of, and refuses the chain otherwise (FlowCE said it of every factor of degree 2 or more: `x^3-2=0` and `x^5-x+1=0` have one) |
| `analyze.cc`, `analyze.h` | `src/` | two range inserts; the log pointer takes the desktop Giac's type; `analyze.h` includes `flow_compat.h` |
| `answer.cc`, `answer.h` | `src/` | one range insert; `flow_compat.h` in place of the calculator's `kdisplay.h`; `poly_all`, the with-sqrt setting around `factor(p)`, and the complex answer of `solve`/`csolve`/`cfactor` from FlowCE PR #7 |

The algebra 2 chains of [FlowCE PR #7](https://github.com/tommyb3ll/FlowCE/pull/7)
are on top of that commit: csolve and cfactor with the Fundamental Theorem,
a polynomial from its zeros (`expand`, `pcoeff`), `quo`/`rem`/`quorem` and
synthetic division, completing the square as `solve`'s second method, vertex
form and `degree`, the reason before a factoring method, the answer's signs,
and arithmetic with `i`.  The port keeps the desktop's `imvector` (two range
inserts and one `assign` go through `flow_insert`, `clear` and `push_back`),
does not take the calculator's `steps_ans` fast path or its time and heap
guards, and reads giac syntax: a numeric sum or product of complex numbers
that the parser has already evaluated (`5+i`) arrives as a value, so only the
forms giac leaves as operations (powers of `i`, roots of negatives, `conj`,
`abs`, quotients) get the arithmetic-with-`i` lines.  `answer.cc`'s answer
path is FlowCE's console and giac-flow does not call it: the C API's steps
request works out `factor(p)`'s answer with the roots off itself, so the
chain and the answer are one factorization (`eval` keeps the roots).
`solve` stays real: a negative discriminant, `x^2 = -9` and a factor with no
real root end at "no real solution", where giac's answer (`[]`) does;
FlowCE's console goes on to the complex solutions and answers them, and
here `csolve` shows them.

What the calculator Giac has and the desktop Giac lacks, kept out of the
copied files:

- `flow_compat.h` -- `flow_insert` (Giac's `imvector` has no range insert),
  `flow_undef_on_error`, `at_diff` as `at_derive` (as Giac's own `static.h`
  says), `_realroot` (from `csturm.h`, whose operators clash with the
  engine's), and the declarations below;
- `implicitdiff.cc` -- the `implicitdiff(F, x, [y])` command FlowCE adds to
  its Giac (`kmisc.cc`, under `FLOWCE`), registered with the parser at start;
- `student.inc` -- the paper's two student operations, `dirderiv` and
  `tangentplane`, registered as Giac functions and given their textbook
  chains (the gradient at the point, the unit direction, the dot product;
  the value and partial derivatives, the tangent plane and its simplified
  equation), on top of the core operations;
- `khicas_compat.cc` -- `gen::is_plus()` and its siblings and the
  one-argument `symb_neg`, `symb_plus`, `symb_prod`, which the desktop Giac
  declares "for showsteps" but builds only for its calculator port; the
  sequences' names (`ti_seq_names`), the emulator's phase probe
  (`focus_phase`), and an empty `khicas_implicit_mult`: the calculator's
  TI-notation pre-pass is not ported, giac-flow reads Giac syntax;
- `xcas_compat.cc` -- `has_radical`, `merge_sqrt` and `ispnt`, from the
  calculator's display code (`kdisplay.cc`), which `answer.cc` uses;
  `vreverse` there is `std::reverse`.

The engine's own macros: `FLOWCE_STEPS`, `FLOWCE_SERIES` and
`FLOWCE_VECTORS` are defined; `HOSTGIAC` (FlowCE's host build) only adds
debug output and is not.
