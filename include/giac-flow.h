/*
 * giac-flow.h -- computer algebra with textbook steps, on Giac: the C API.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * One entry point takes a JSON request and answers JSON, so adding a field
 * never changes a signature:
 *
 *   gf_session *s = gf_open(NULL);
 *   char *r = gf_call(s, "{\"op\":\"steps\",\"expr\":\"integrate(x*sin(x),x)\"}");
 *   ... read r ...
 *   gf_free(r);
 *   gf_close(s);
 *
 * Requests (`op`, then its fields; `timeout_ms` and `repeatable` in any of
 * them override the session's, and `"exact":false` keeps decimal literals as
 * decimals: by default 0.5 is read as 1/2, as a textbook chain is exact).
 * The exact rewrite handles literals whose significand has at most 18 digits
 * and whose net decimal scale (exponent minus fractional digits) lies in
 * [-18, 18].  A literal outside that range is passed to Giac unchanged and
 * may be approximate even with "exact": true.
 *
 *   {"op":"eval",    "expr":"...", "digits":30}   digits: an approximation
 *   {"op":"steps",   "expr":"...", "method":0}    method: a problem's other way
 *   {"op":"analyze", "expr":"..."}
 *   {"op":"version"}
 *
 * Every answer has "ok", "error" (empty when ok), "error_code", "timeout",
 * "ms" and "warnings": [{code, text}], what Giac's log said the answer rests
 * on (text is Giac's line, for a person; code is the contract).  error_code
 * is empty when ok and otherwise one of:
 *
 *   bad-request         the request is not a JSON object, lacks a required
 *                       string, or has a field of the wrong type or value
 *   unknown-op          op is not eval, steps, analyze or version
 *   no-session          gf_call was given a NULL session
 *   syntax              the expression does not parse
 *   refused-function    the expression names a function not on the list
 *   no-steps            steps has no chain to show; "answer" is still there
 *                       and "error" is empty
 *   undef               eval left the expression undefined
 *   timeout             the call exceeded its budget
 *   interrupted         gf_interrupt stopped the call
 *   analysis-failed     analyze could not analyse the expression; "error"
 *                       says why
 *   internal            an unexpected failure in the engine
 *
 * Warning codes:
 *
 *   root-choice          a root of a polynomial with parameters was chosen
 *                        at sample parameter values; the branch may be wrong
 *   root-sign            a root's sign was checked at sample values
 *   constant-sign        abs or sign integrated as constant by intervals
 *   discontinuity        the antiderivative is not continuous everywhere
 *   unchecked-solutions  solutions not substituted back, or possibly missed
 *   assumption           a condition assumed true
 *   approximate          the exact answer went through floating point
 *   other                a Giac warning that has no code of its own
 *
 * A warning code is added, never renamed (src/api/warnings.h maps Giac's
 * messages to them).  eval adds "answer" and "latex"; steps adds "answer",
 * "steps" ([{title, rule, formula, math, table, depth}]), "methods", "method"
 * and "method_id"; "rule" is the stable lowercase identifier of the R_* rule
 * enum (for example "parts"), "method_id" is the stable identifier of the
 * method taken ("quadratic-formula", "completing-the-square", "long-division",
 * "synthetic-division" or "factor-and-cancel"), and "table" is null or
 * {"rows": [[{"text", "new"}, ...], ...]} for a step drawn as a grid; analyze
 * adds "lines" ([{kind, sep, separator, text, math, items}], see
 * src/steps/analyze.h), where items is [{"type": "text" or "math", "value"}]
 * split at newlines and free of the old control markers.  "expr" is Giac
 * syntax.
 *
 * Only mathematics: an expression is parsed, then every function in it must
 * be on the library's list (giac-flow.cc), or the request is refused before
 * anything is evaluated.  Giac's file and system commands (read, write,
 * system...) are not on it, nor those that parse a string at run time.
 *
 * Calls are serialized across the process: the step engine's state is
 * global.  Each session keeps its own Giac context (definitions do not leak
 * between sessions; assignments are not on the list anyway).  Timeouts and
 * gf_interrupt raise Giac's interruption flags atomically, one timer thread
 * serves every call, and gf_interrupt may be called from any thread.
 *
 * A call writes and reads decimals with a point, in the C locale on the
 * calling thread, and leaves the host's locale as it found it.
 *
 * Giac draws random numbers inside a computation (an algebraic extension
 * with parameters picks its root at random values, and the pick can change
 * the answer).  A repeatable call, the default, starts from a fresh Giac
 * context and its generator from the same state every time, so one question
 * has one answer whatever was asked before and in any session or process;
 * "repeatable":false keeps the context and lets the generator go on from call
 * to call.
 */
#ifndef GIAC_FLOW_H
#define GIAC_FLOW_H

#ifdef __cplusplus
extern "C" {
#endif

#if defined _WIN32 && defined GIAC_FLOW_SHARED_BUILD
#define GF_API __declspec(dllexport)
#elif defined _WIN32 && defined GIAC_FLOW_SHARED
#define GF_API __declspec(dllimport)
#elif defined __GNUC__
#define GF_API __attribute__((visibility("default")))
#else
#define GF_API
#endif

typedef struct gf_session gf_session;

/* A session with its options, or NULL for the defaults:
 * {"digits":12, "timeout_ms":20000, "repeatable":true}.  NULL when the
 * options are not a JSON object or a known field has the wrong type. */
GF_API gf_session *gf_open(const char *options_json);

/* Ends the session.  NULL is accepted. */
GF_API void gf_close(gf_session *session);

/* Answers a request; the answer is JSON and is freed with gf_free.  Never
 * NULL: a malformed request or a field of the wrong type is an answer with
 * "ok":false. */
GF_API char *gf_call(gf_session *session, const char *request_json);

/* Frees an answer of gf_call. */
GF_API void gf_free(char *answer);

/* Stops the session's call in progress, if any: it answers "timeout":true. */
GF_API void gf_interrupt(gf_session *session);

/* "giac-flow <version>, Giac <commit>". */
GF_API const char *gf_version(void);

#ifdef __cplusplus
}
#endif

#endif
