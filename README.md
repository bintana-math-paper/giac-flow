# giac-flow

A computer algebra library with textbook steps, built on Giac, meant to be
reused by other programs and to build on Linux, Windows and macOS from the
start.

**An independent project.**  It is not part of Giac, nor of FlowCE, and is
not endorsed by their authors:

- **Giac** is the computer algebra system of Bernard Parisse and Renée De
  Graeve (Institut Fourier, Université Grenoble Alpes).  `vendor/giac` is
  [GeoGebra's mirror](https://github.com/geogebra/giac) of it, at a pinned
  commit of the `giac-flow` branch of our fork,
  [bintana-math-paper/giac](https://github.com/bintana-math-paper/giac):
  GeoGebra's code and the patches giac-flow needs, one commit each, offered
  upstream.  Its only prerequisites are GMP and MPFR.
- The step engine comes from **[FlowCE](https://github.com/tommyb3ll/FlowCE)**
  by tommyb3ll, written for the TI-84 Plus CE on a calculator port of Giac;
  here it is ported to the desktop Giac.

## Status

Early.  What builds today:

```sh
git submodule update --init
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build -j
build/giac-flow-eval "factor(x^12-1)" "evalf(200/3,30)"
```

`giac-core` is Giac as a static library; `giac-flow-eval` evaluates its
arguments, one line each, with the time each took.  `giac-flow` is the step
engine (`src/steps`, see its README) behind the C API, and
`giac-flow-steps -S -e EXPR` prints a problem's steps through that API in the
format of FlowCE's host driver (`-p` evaluates), for the step corpus.

## Installing

Installing provides the header, the shared library `libgiacflow`, the
`giac-flow-server` executable, a CMake package and a pkg-config file:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
cmake --install build --prefix /usr/local
```

A CMake consumer uses `find_package(giac-flow CONFIG REQUIRED)` and links
`giac-flow::giac-flow`; a pkg-config consumer uses
`pkg-config --cflags --libs giac-flow`.  The static `giac-flow` target stays
available to projects that add this source tree with `add_subdirectory`.

## The step corpus

`corpus/` is the measured coverage: 486 school and university exercises
(derivatives, integrals, limits, series, sums, equations, factorisations and
algebra 2: complex zeros, a polynomial from its zeros, division, vertex form,
completing the square), a runner and two checkers, one for each line's
identity and one for the chain (it starts at its operation, ends at the
answer, claims nothing the answer contradicts).  `tests/corpus.sh` runs all of
it against floors, in the Linux and macOS CI: 464 of 486 problems with steps,
1655 identity lines proved and none wrong, no chain problem, and the chains the
engine once got wrong (`corpus/known.txt`) right or refused.  See
[corpus/README.md](corpus/README.md) and [corpus/RESULTS.md](corpus/RESULTS.md).

Against FlowCE's calculator build, on the earlier 195-problem corpus it was
measured on:

| | |
|---|---:|
| the same chain | 71 |
| the same rules, the math differing only in spacing, `√` or parentheses | 99 |
| the same rules, the math differing in a term's order or a simplification | 7 |
| a different chain (an extra closing line, a step order) | 5 |
| no steps in either | 9 |
| steps lost (two `grad`, which the calculator reads as `diff(f,[x,y])`; one one-sided limit) | 3 |
| steps gained | 1 |

Every displayed identity checked with the calculator's Giac as the oracle:
779 pass, 96 unproved, **0 wrong** (the calculator build: 785, 96, 0).  Of
the calculator's two known wrong chains, `dsolve` gets no steps here, and
the quintic's "no real solution" is fixed in the engine (`src/steps`), with
two cubics that said the same.

## The C API

`include/giac-flow.h`: a session and one call that takes a JSON request
and answers JSON, so a new field never changes a signature.

```c
gf_session *s = gf_open(NULL);  /* {"digits":12,"timeout_ms":20000,"repeatable":true} */
char *r = gf_call(s, "{\"op\":\"steps\",\"expr\":\"integrate(x*sin(x),x)\"}");
/* {"ok":true,"answer":"-x*cos(x)+sin(x)","steps":[{"title":"Integration by parts",
    "rule":"parts","formula":"...","math":"...","table":null,"depth":0},...],
    "methods":0,"method":"","method_id":"","error":"","timeout":false,"ms":3.1,
    "warnings":[]} */
gf_free(r);
gf_close(s);
```

| op | fields | answer |
|---|---|---|
| `eval` | `expr`, `digits` (an approximation) | `answer`, `latex` |
| `steps` | `expr`, `method` (a problem's other way) | `answer`, `steps`, `methods`, `method`, `method_id` |
| `analyze` | `expr` | `lines` (`kind`, `sep`, `separator`, `text`, `math`, `items`) |
| `version` | | `version` |

Every `steps` step has `title`, `rule`, `formula`, `math`, `table` and
`depth`; `rule` is a stable lowercase identifier from the engine's `R_*`
enum (for example `parts`), so a client or the corpus can track rules without
depending on the English title.  `method_id` is the stable identifier of a
chosen alternate method (`quadratic-formula`, `completing-the-square`,
`long-division`, `synthetic-division`, `factor-and-cancel`), while `method`
is its human title.  `table` is null or
`{"rows": [[{"text", "new"}, ...], ...]}` for a step drawn as a grid.  Every
`analyze` line also has `items`
(`[{"type":"text"|"math","value":"..."}]`) split at newlines without control
markers.

Every answer has `ok`, `error`, `error_code`, `timeout`, `ms` and
`warnings`, and a failed call answers its op's fields too, empty.  A request
field of the wrong type is refused with `"ok":false`, never an exception
across the C API.  `error_code` is empty on success and otherwise one of
`bad-request`, `unknown-op`, `no-session`, `syntax`, `refused-function`,
`no-steps`, `undef`, `timeout`, `interrupted`, `analysis-failed` or
`internal`; in particular, a `steps` call with no chain has `"ok":false`,
`"error":""` and `"error_code":"no-steps"`, with its `answer` still present.
A runtime error Giac raises for a value it cannot report (a distinct one-sided
limit, a series it cannot sum, a curve it cannot invert) comes back as `undef`
or `no-steps`, not as an internal error.  `timeout_ms` in any request overrides
the session's budget, and `gf_interrupt` stops a call from another thread.

**A decimal point.**  A call writes and reads decimals in the C locale, on
its own thread only, whatever the host's locale (libqalculate, for one, sets
the process's, and a decimal comma would give `66,67`).  Giac itself reads
a decimal without touching the process's locale: a patch of our fork,
[bintana-math-paper/giac](https://github.com/bintana-math-paper/giac),
branch `giac-flow`.

**One question, one answer.**  Giac draws random numbers inside a
computation: an algebraic extension with parameters picks its root at random
parameter values, and the pick can flip a term's sign
(`integrate(ln(x+sqrt(x^2+1))/(1-x^2)^(3/2),x)` is right or wrong by it).
The generator lives in the session's context, and a few paths draw from a
global fallback beside it, so a long-lived session would answer a question by
what it was asked before.  A call is repeatable by default: it starts from a
fresh Giac context and both generators from the state of the process's first
context, the same in every session and every process.  `"repeatable": false`,
for a session or a request, keeps the context and lets the generators go on
from call to call.

**Warnings.**  What Giac's log says an answer rests on comes back in
`warnings`, as `{"code": "root-choice", "text": "Warning, choosing root of
... at parameters values [7]"}`: the code is the contract, the text is
Giac's line for a person.  A caller may check such an answer numerically
or say so.

| code | the answer rests on |
|---|---|
| `root-choice` | a root of a polynomial with parameters chosen at sample parameter values |
| `root-sign` | a root's sign checked at sample values |
| `constant-sign` | `abs` or `sign` integrated as constant by intervals |
| `discontinuity` | an antiderivative that is not continuous everywhere |
| `unchecked-solutions` | solutions not substituted back, or possibly missed |
| `assumption` | a condition Giac assumed true |
| `approximate` | floating point inside an exact answer |
| `other` | a Giac warning with no code of its own |

`src/api/warnings.h` maps Giac's messages to the codes; a code is added,
never renamed, and `tests/api.sh` fails when an update of Giac rewords a
message the map reads.

`expr` is Giac syntax, read with two changes, both for a textbook's sake:
a decimal literal is the exact fraction it names (`0.5` is `1/2`, `9.81` is
`981/100`; `"exact": false` keeps it a decimal), and square roots in
answers are written `sqrt(...)`, as Giac reads them back, where GeoGebra's
Giac prints `√`.  The exact-decimal rewrite is bounded: it handles at most
18 digits in the significand and a net decimal scale (exponent minus
fractional digits) from -18 to 18.  A longer literal, such as
`1.234567890123456789` or `1e-19`, is passed through as Giac's decimal and
may be approximate even with `"exact": true`.  A stopped call leaves the
session usable: it starts again from a fresh Giac context.

**Only mathematics.**  An expression is parsed, then every function it names
must be on the library's list (`src/api/giac-flow.cc`) or the request is
refused before anything runs: Giac's file and system commands (`read`,
`write`, `system`), what parses a string at run time (`expr`, `eval`) and
assignment are not on it.  Giac's progress messages do not reach stdout.

Calls are serialized across the process (the step engine's state is global);
each session has its own Giac context.  Timeouts and `gf_interrupt` raise
Giac's interruption flags atomically, and one timer thread serves every call.

Three ways to use it:

- `giac-flow` -- the static library;
- `libgiacflow` (`.so`, `.dylib`, `.dll`) -- the same API as a shared
  library that exports the six `gf_*` functions and nothing else;
- `giac-flow-server` -- the library in a process of its own: one JSON request
  per line on stdin, one answer per line on stdout.  A caller that needs a
  hard deadline, or must outlive a crash in Giac, runs it and kills it.

`tests/api.sh` runs the API's tests (`tests/api_test.cc`), checks the server
and the shared library's exports; CI runs it on Linux, macOS and Windows
with `tests/smoke.sh`, and `tests/corpus.sh` on Linux and macOS.  The API
tests include repeated timeouts and concurrent `gf_interrupt` calls, and CI
also builds and runs them with ThreadSanitizer (`-DGIAC_FLOW_TSAN=ON`).

## License

GPL-3.0-or-later, as Giac and FlowCE are.
