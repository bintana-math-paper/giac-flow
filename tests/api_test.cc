// The C API's tests: each request kind, the list of functions, syntax
// errors, the timeout, an interruption from another thread, and that a
// session is usable after each of them.  Prints one line per check and
// exits with the number of failures.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#include "giac-flow.h"
#include "../src/api/warnings.h"

#include <nlohmann/json.hpp>

#include <chrono>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>

using json = nlohmann::json;

static int passed = 0, failed = 0;

static void check(bool ok, const std::string &what, const json &got = json())
{
    if (ok) {
        ++passed;
        std::printf("ok    %s\n", what.c_str());
    } else {
        ++failed;
        std::printf("FAIL  %s: %s\n", what.c_str(), got.dump().substr(0, 400).c_str());
    }
}

static json call(gf_session *s, const json &request)
{
    char *answer = gf_call(s, request.dump().c_str());
    json out = json::parse(answer, nullptr, false);
    gf_free(answer);
    return out;
}

static bool has(const json &j, const char *field, const std::string &text)
{
    return j.contains(field) && j[field].is_string() &&
           j[field].get<std::string>().find(text) != std::string::npos;
}

int main()
{
    gf_session *s = gf_open("{\"digits\":12,\"timeout_ms\":20000}");
    check(s != nullptr, "a session opens");
    check(gf_open("not json") == nullptr, "options that are not JSON are refused");
    check(gf_open("[]") == nullptr, "options that are not an object are refused");
    check(gf_open("{\"digits\":\"12\"}") == nullptr,
          "options with a non-number digits are refused");
    check(gf_open("{\"digits\":1.5}") == nullptr,
          "options with a fractional digits are refused");
    check(gf_open("{\"timeout_ms\":\"100\"}") == nullptr,
          "options with a non-number timeout_ms are refused");
    check(gf_open("{\"repeatable\":\"yes\"}") == nullptr,
          "options with a non-boolean repeatable are refused");
    gf_session *typed = gf_open("{\"digits\":5,\"timeout_ms\":1000,\"repeatable\":false}");
    check(typed != nullptr, "options with the right types open");
    gf_close(typed);

    json r = call(s, {{"op", "version"}});
    check(r["ok"] == true && r["error_code"] == "" && has(r, "version", "giac-flow"),
          "version", r);

    // eval
    r = call(s, {{"op", "eval"}, {"expr", "200/3"}});
    check(r["ok"] == true && r["answer"] == "200/3", "eval: an exact rational", r);
    check(has(r, "latex", "frac"), "eval: its LaTeX", r);
    r = call(s, {{"op", "eval"}, {"expr", "200/3"}, {"digits", 30}});
    check(has(r, "answer", "66.6666666666666666666666666667") ||
              has(r, "answer", "0.666666666666666666666666666667e2"),
          "eval: 30 digits", r);
    r = call(s, {{"op", "eval"}, {"expr", "factor(x^10-1)"}});
    check(has(r, "answer", "sqrt(5)"), "eval: factor keeps the roots outside the steps", r);
    r = call(s, {{"op", "eval"}, {"expr", "[sqrt(8), sqrt(x+1), 1/sqrt(3)]"}});
    check(r["answer"] == "[2*sqrt(2),sqrt(x+1),1/sqrt(3)]" ||
              r["answer"] == "[2*sqrt(2),sqrt(x+1),sqrt(3)/3]",
          "eval: square roots written as Giac reads them", r);

    // decimals: exact by default, as typed on request
    r = call(s, {{"op", "eval"}, {"expr", "2.5+2.5"}});
    check(r["answer"] == "5", "a decimal is its exact fraction", r);
    r = call(s, {{"op", "eval"}, {"expr", "subst(x^2,x,0.5)+1e-3+y1*2"}});
    check(has(r, "answer", "251/1000") && has(r, "answer", "y1*2"),
          "a decimal, an exponent, and a name's digits left alone", r);
    r = call(s, {{"op", "eval"}, {"expr", "[diff(3*x^2,x), diff(5*x^3,x)]"}});
    check(r["answer"] == "[6*x,15*x^2]", "an answer's integer products are folded", r);
    r = call(s, {{"op", "eval"}, {"expr", "propfrac(200/3)"}});
    check(r["answer"] == "66+2/3", "a form asked for is kept: propfrac(200/3)", r);
    // A definite integral across a pole of tan(x/2), with parameters: Giac
    // r70540 dropped the floor term of its antiderivative and answered 0,
    // -0.6046 and -1.2096 (vendor/giac a3959385 keeps it).
    const struct { const char *expr; double want; } across_pole[] = {
        {"evalf(subst(integrate(1/(a+b*cos(x)),x,0,2*pi),[a=2,b=1]))", 3.62759872847},
        {"evalf(subst(integrate(1/(a+b*cos(x)),x,0,3*pi/2),[a=2,b=1]))", 3.02299894039},
        {"evalf(subst(integrate(1/(a+b*sin(x)),x,0,3*pi/2),[a=2,b=1]))", 2.41839915231},
    };
    for (const auto &t : across_pole) {
        r = call(s, {{"op", "eval"}, {"expr", t.expr}});
        const double got = std::strtod(r.value("answer", "").c_str(), nullptr);
        check(r["ok"] == true && std::fabs(got - t.want) < 1e-9,
              std::string("eval: ") + t.expr, r);
    }
    r = call(s, {{"op", "eval"}, {"expr", "2.5+2.5"}, {"exact", false}});
    check(r["answer"] == "5.0", "exact false keeps the decimal", r);
    r = call(s, {{"op", "steps"}, {"expr", "diff(1.5*x^2,x)"}});
    check(r["ok"] == true && r["answer"] == "3*x", "a decimal source's chain is exact", r);

    // what is not on the list, and what does not parse
    r = call(s, {{"op", "eval"}, {"expr", "read(\"/etc/hostname\")"}});
    check(r["ok"] == false && r["error_code"] == "refused-function" &&
              has(r, "error", "read"), "read is refused", r);
    r = call(s, {{"op", "eval"}, {"expr", "1+expr(\"2+2\")"}});
    check(r["ok"] == false && has(r, "error", "expr"), "expr is refused", r);
    r = call(s, {{"op", "eval"}, {"expr", "a:=3"}});
    check(r["ok"] == false && has(r, "error", "does not evaluate"), "an assignment is refused", r);
    r = call(s, {{"op", "eval"}, {"expr", "[diff(Si(x)+Ci(x),x), integrate(sech(x),x), coth(0)+csch(1)]"}});
    check(r["ok"] == true && has(r, "answer", "sin(x)/x") && has(r, "answer", "atan(exp(x))"),
          "the reciprocal hyperbolic and the integral sine and cosine are on the list", r);
    r = call(s, {{"op", "eval"}, {"expr", "2+*3"}});
    check(r["ok"] == false && r["error_code"] == "syntax" &&
              has(r, "error", "syntax error"), "a syntax error", r);
    r = call(s, {{"op", "nope"}});
    check(r["ok"] == false && r["error_code"] == "unknown-op" &&
              has(r, "error", "unknown op"), "an unknown op", r);
    char *raw = gf_call(s, "{not json");
    json raw_answer = json::parse(raw, nullptr, false);
    check(raw_answer["ok"] == false && raw_answer["error_code"] == "bad-request",
          "a request that is not JSON", raw_answer);
    gf_free(raw);

    // typed request fields: a bad type is a clean refusal, never an exception
    // across the C boundary, and the session still works afterwards
    r = call(s, json{{"op", 3}});
    check(r["ok"] == false && r["error_code"] == "bad-request" &&
              has(r, "error", "op"), "a non-string op is refused", r);
    r = call(s, json{{"op", nullptr}});
    check(r["ok"] == false && r["error_code"] == "bad-request" &&
              has(r, "error", "op"), "a null op is refused", r);
    r = call(s, {{"op", "eval"}, {"expr", "2+2"}, {"timeout_ms", "x"}});
    check(r["ok"] == false && r["error_code"] == "bad-request" &&
              has(r, "error", "timeout_ms") && !has(r, "error", "json.exception"),
          "a non-number timeout_ms is refused cleanly", r);
    r = call(s, {{"op", "eval"}, {"expr", "2+2"}, {"timeout_ms", true}});
    check(r["ok"] == false && r["error_code"] == "bad-request" &&
              has(r, "error", "timeout_ms"),
          "a boolean timeout_ms is refused cleanly", r);
    r = call(s, {{"op", "eval"}, {"expr", "2+2"}, {"timeout_ms", 1.5}});
    check(r["ok"] == false && r["error_code"] == "bad-request" &&
              has(r, "error", "timeout_ms"),
          "a fractional timeout_ms is refused cleanly", r);
    r = call(s, {{"op", "eval"}, {"expr", "2+2"}, {"repeatable", "yes"}});
    check(r["ok"] == false && r["error_code"] == "bad-request" &&
              has(r, "error", "repeatable"),
          "a non-boolean repeatable is refused cleanly", r);
    r = call(s, {{"op", "eval"}, {"expr", "2+2"}, {"exact", "yes"}});
    check(r["ok"] == false && r["error_code"] == "bad-request" &&
              has(r, "error", "exact") && !has(r, "error", "json.exception"),
          "a non-boolean exact is refused cleanly", r);
    r = call(s, {{"op", "eval"}, {"expr", "2+2"}, {"digits", "x"}});
    check(r["ok"] == false && r["error_code"] == "bad-request" &&
              has(r, "error", "digits"),
          "a non-number digits is refused cleanly", r);
    r = call(s, {{"op", "eval"}, {"expr", "2+2"}, {"digits", 1.5}});
    check(r["ok"] == false && r["error_code"] == "bad-request" &&
              has(r, "error", "digits"),
          "a fractional digits is refused cleanly", r);
    r = call(s, {{"op", "eval"}, {"expr", "2+2"}, {"digits", -1}});
    check(r["ok"] == false && r["error_code"] == "bad-request" &&
              has(r, "error", "digits"),
          "a negative digits is refused cleanly", r);
    r = call(s, {{"op", "steps"}, {"expr", "1+1"}, {"method", "x"}});
    check(r["ok"] == false && r["error_code"] == "bad-request" &&
              has(r, "error", "method"),
          "a non-number method is refused cleanly", r);
    r = call(s, {{"op", "eval"}, {"expr", "2+2"}});
    check(r["answer"] == "4", "after a typed request refusal the session works", r);

    // Giac can throw a runtime error for a value it cannot report (distinct
    // one-sided limits, a series it cannot sum, a curve it cannot invert);
    // these are undef / no-steps, never an internal error
    r = call(s, {{"op", "eval"}, {"expr", "limit(abs(x)/x,x,0)"}});
    check(r["ok"] == false && r["error_code"] == "undef" &&
              !has(r, "error", "internal"),
          "a distinct one-sided limit is undef, not an internal error", r);
    r = call(s, {{"op", "steps"}, {"expr", "limit(abs(x)/x,x,0)"}});
    check(r["error_code"] == "no-steps" && !has(r, "error", "internal"),
          "steps: a distinct one-sided limit is refused cleanly", r);
    r = call(s, {{"op", "steps"}, {"expr", "arcparam([t,t^2])"}});
    check(r["error_code"] != "internal" && !has(r, "error", "internal"),
          "steps: arcparam without a closed t(s) is not an internal error", r);
    r = call(s, {{"op", "steps"}, {"expr", "sum(x^n/n^p,n,1,+infinity)"}});
    check(r["error_code"] == "no-steps" && !has(r, "error", "internal"),
          "steps: an unsupported power sum is refused cleanly", r);

    // steps
    r = call(s, {{"op", "steps"}, {"expr", "integrate(x*sin(x),x)"}});
    check(r["ok"] == true && r["steps"].size() >= 3 &&
              r["steps"][0]["title"] == "Integration by parts" &&
              r["steps"][0]["rule"] == "parts" &&
              has(r, "answer", "sin(x)"),
          "steps: integration by parts", r);
    r = call(s, {{"op", "steps"}, {"expr", "factor(x^10-1)"}});
    check(r["ok"] == true, "steps: x^10-1 factored over the rationals", r);
    r = call(s, {{"op", "steps"}, {"expr", "factor(25*x^4-49)"}});
    check(r["ok"] == true && has(r, "answer", "(5*x^2-7)") && !has(r, "answer", "sqrt"),
          "steps: factor's answer is over the integers, as its chain", r);
    r = call(s, {{"op", "steps"}, {"expr", "solve(x^2-5*x+6=0,x)"}});
    check(r["ok"] == true && r["methods"] == 2 &&
              r["method"] == "quadratic formula" &&
              r["method_id"] == "quadratic-formula",
          "steps: method has a stable id", r);
    r = call(s, {{"op", "steps"}, {"expr", "solve(x^2-5*x+6=0,x)"}, {"method", 1}});
    check(r["ok"] == true && r["method"] == "completing the square" &&
              r["method_id"] == "completing-the-square",
          "steps: the alternate method has its id", r);
    r = call(s, {{"op", "eval"}, {"expr", "factor(x^10-1)"}});
    check(has(r, "answer", "sqrt(5)"), "steps: withsqrt is back after a factor", r);
    r = call(s, {{"op", "steps"}, {"expr", "limit((1+1/x)^x,x,+infinity)"}});
    check(r["ok"] == true, "steps: an overflow at a sample point is undef", r);
    r = call(s, {{"op", "steps"}, {"expr", "read(\"/etc/hostname\")"}});
    check(r["ok"] == false && r["error_code"] == "refused-function" &&
              has(r, "error", "read"), "steps: read is refused", r);
    r = call(s, {{"op", "steps"}, {"expr", "1+1"}});
    check(r["ok"] == false && r["error"] == "" && r["error_code"] == "no-steps" &&
              r["answer"] == "2",
          "steps: no chain is no-steps, not an error", r);
    r = call(s, {{"op", "steps"}, {"expr", "quo(x^2-1,x-1)"}, {"method", 1}});
    bool structured_table = false;
    bool any_fresh = false;
    for (const json &step : r["steps"]) {
        if (!step.contains("table") || !step["table"].is_object())
            continue;
        const json &rows = step["table"]["rows"];
        if (!rows.is_array() || rows.size() != 3)
            continue;
        bool shape = true;
        for (const json &row : rows) {
            if (!row.is_array() || row.size() != 4)
                shape = false;
            for (const json &cell : row) {
                if (!cell.contains("text") || !cell["text"].is_string() ||
                    !cell.contains("new") || !cell["new"].is_boolean())
                    shape = false;
                if (cell.contains("new") && cell["new"] == true)
                    any_fresh = true;
            }
        }
        if (shape && rows[0][0]["text"] == "1")
            structured_table = true;
    }
    check(r["ok"] == true && r["steps"].size() > 1 &&
              r["method"] == "synthetic division" &&
              r["method_id"] == "synthetic-division" &&
              r["steps"][0]["table"].is_null() && structured_table && any_fresh,
          "steps: a synthetic-division table is exposed as rows", r);

    // analyze
    r = call(s, {{"op", "analyze"}, {"expr", "x^3-3*x"}});
    check(r["ok"] == true && r["lines"].size() > 3, "analyze: a cubic", r);
    r = call(s, {{"op", "analyze"}, {"expr", "x^2"}});
    bool analyze_items = false;
    bool analyze_text = false;
    bool no_sentinel = true;
    for (const json &line : r["lines"]) {
        if (!line.contains("items") || !line["items"].is_array() ||
            !line.contains("separator") || !line["separator"].is_string())
            continue;
        analyze_items = true;
        for (const json &item : line["items"]) {
            if (!item.contains("type") || !item["type"].is_string() ||
                !item.contains("value") || !item["value"].is_string() ||
                item["value"].get<std::string>().find('\1') != std::string::npos)
                no_sentinel = false;
            if (item["type"] == "text" && item["value"] == "all real numbers")
                analyze_text = true;
        }
    }
    check(r["ok"] == true && analyze_items && analyze_text && no_sentinel,
          "analyze: items split math and text without control markers", r);

    // timeout, then the session works
    auto t0 = std::chrono::steady_clock::now();
    r = call(s, {{"op", "eval"}, {"expr", "ifactor(2^199-1)"}, {"timeout_ms", 200}});
    double ms = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - t0).count();
    check(r["ok"] == false && r["timeout"] == true &&
              r["error_code"] == "timeout" && ms < 2000,
          "a timeout stops ifactor(2^199-1) (" + std::to_string((int)ms) + " ms)", r);
    r = call(s, {{"op", "steps"}, {"expr", "ifactor(2^199-1)"}, {"timeout_ms", 100}});
    check(r["timeout"] == true && r["error_code"] == "timeout" &&
              r["steps"].is_array() && r["steps"].empty() &&
              r.contains("methods") && r.contains("answer"),
          "a stopped steps call answers the steps' fields, empty", r);
    r = call(s, {{"op", "eval"}, {"expr", "2+2"}});
    check(r["answer"] == "4", "after a timeout the session works", r);

    // an interruption from another thread
    std::thread stopper([s] {
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
        gf_interrupt(s);
    });
    t0 = std::chrono::steady_clock::now();
    r = call(s, {{"op", "eval"}, {"expr", "ifactor(2^199-1)"}});
    ms = std::chrono::duration<double, std::milli>(
             std::chrono::steady_clock::now() - t0).count();
    stopper.join();
    check(r["timeout"] == true && r["error_code"] == "interrupted" &&
              has(r, "error", "interrupted") && ms < 2000,
          "gf_interrupt stops a call (" + std::to_string((int)ms) + " ms)", r);
    r = call(s, {{"op", "steps"}, {"expr", "diff(x^2*sin(x),x)"}});
    check(r["ok"] == true, "after an interruption the session works", r);

    // repeated timeouts and interrupters racing on one running call exercise
    // the reusable timer and the atomic interruption flags
    for (int i = 0; i < 5; ++i) {
        r = call(s, {{"op", "eval"}, {"expr", "ifactor(2^199-1)"},
                     {"timeout_ms", 30}});
        check(r["timeout"] == true && r["error_code"] == "timeout",
              "repeated timeout " + std::to_string(i), r);
    }
    r = call(s, {{"op", "eval"}, {"expr", "2+2"}});
    check(r["answer"] == "4", "after repeated timeouts the session works", r);
    for (int i = 0; i < 2; ++i) {
        std::thread first([s] {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            gf_interrupt(s);
        });
        std::thread second([s] {
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
            gf_interrupt(s);
        });
        r = call(s, {{"op", "eval"}, {"expr", "ifactor(2^199-1)"}});
        first.join();
        second.join();
        check(r["timeout"] == true && r["error_code"] == "interrupted",
              "two interrupters stop one call " + std::to_string(i), r);
        r = call(s, {{"op", "eval"}, {"expr", "2+2"}});
        check(r["answer"] == "4",
              "after concurrent interrupts the session works " + std::to_string(i), r);
    }

    // two sessions
    gf_session *t = gf_open(nullptr);
    r = call(t, {{"op", "eval"}, {"expr", "sqrt(8)"}});
    check(r["answer"] == "2*sqrt(2)", "a second session", r);
    gf_close(t);

    // Giac picks this integral's root at a random parameter value, and the
    // pick decides a term's sign: a repeatable call answers alike whatever
    // came before it, in any session, and says it chose
    const json charlwood{{"op", "eval"},
                         {"expr", "integrate(ln(x+sqrt(x^2+1))/(1-x^2)^(3/2),x)"}};
    const json first = call(s, charlwood);
    r = call(s, charlwood);
    t = gf_open(nullptr);
    const json other = call(t, charlwood);
    gf_close(t);
    check(first["ok"] == true && r["answer"] == first["answer"] &&
              other["answer"] == first["answer"],
          "a repeatable call answers alike after other calls and in another session", r);
    check(first["warnings"].size() == 1 && first["warnings"][0]["code"] == "root-choice" &&
              has(first["warnings"][0], "text", "choosing root"),
          "the answer says Giac chose a root at random: root-choice", first);
    r = call(s, {{"op", "eval"}, {"expr", "integrate(abs(x),x)"}});
    check(r["warnings"].size() == 1 && r["warnings"][0]["code"] == "constant-sign",
          "an antiderivative of abs holds by intervals: constant-sign", r);
    r = call(s, {{"op", "eval"}, {"expr", "integrate(1/tan(x),x)"}});
    check(r["warnings"].size() == 1 && r["warnings"][0]["code"] == "unchecked-solutions" &&
              has(r["warnings"][0], "text", "integer solutions"),
          "a periodic condition's solutions not enumerated: unchecked-solutions", r);
    r = call(s, {{"op", "steps"}, {"expr", "integrate(ln(x+sqrt(x^2+1))/(1-x^2)^(3/2),x)"}});
    bool listed = r["warnings"].is_array() && !r["warnings"].empty();
    for (const json &w : r["warnings"]) {
        bool found = false;
        for (const char *code : gf_warning_codes)
            found = found || w["code"] == code;
        listed = listed && found && w["text"].is_string();
    }
    check(listed, "every warning has a code from the list, and its text", r);
    r = call(s, {{"op", "eval"}, {"expr", "2+2"}});
    check(r["warnings"].is_array() && r["warnings"].empty(), "no warning, an empty list", r);
    const json sampled{{"op", "eval"},
                       {"expr", "integrate(ln(x+sqrt(a*x^2+1)),x)"}};
    const json sampled_once = call(s, sampled);
    r = call(s, sampled);
    check(sampled_once["ok"] == true && r["warnings"] == sampled_once["warnings"],
          "a repeatable call samples the same parameters again", r);
    t = gf_open("{\"repeatable\":false}");
    r = call(t, sampled);
    const json again = call(t, sampled);
    gf_close(t);
    check(r["warnings"] != again["warnings"],
          "a session that is not repeatable goes on drawing from call to call", again);

    // KI-017: Giac's integrator leaves state in the context, and this
    // integral answered one way alone and another after the previous one.
    // A repeatable call starts from a fresh context, so the history cannot
    // reach it.
    const json order_dependent{
        {"op", "eval"},
        {"expr", "integrate(x^6*(1-x^3)/(x^6-x^3+1),x)"},
        {"timeout_ms", 30000}};
    const json polluter{
        {"op", "eval"},
        {"expr", "integrate((-b*x+2)^(3/2)/sqrt(x),x)"},
        {"timeout_ms", 30000}};
    t = gf_open(nullptr);
    const json alone = call(t, order_dependent);
    gf_close(t);
    r = call(s, polluter);
    check(r["ok"] == true, "the integral that leaves state behind runs", r);
    r = call(s, order_dependent);
    check(alone["ok"] == true && r["answer"] == alone["answer"],
          "a repeatable call does not depend on the previous call's context", r);
    r = call(s, {{"op", "version"}});
    check(r["warnings"].is_array(), "version answers the common fields", r);

    // a host whose locale writes a decimal comma (libqalculate sets the
    // process's locale) still gets Giac's decimal point, and keeps its locale
    const char *comma[] = {"de_DE.UTF-8", "de_DE.utf8", "es_AR.UTF-8", "fr_FR.UTF-8",
                           "German_Germany.1252", "de-DE", nullptr};
    const char *host = nullptr;
    for (int i = 0; comma[i] && !host; ++i)
        if (std::setlocale(LC_ALL, comma[i]) && std::localeconv()->decimal_point[0] == ',')
            host = comma[i];
    if (host) {
        r = call(s, {{"op", "eval"}, {"expr", "evalf(200/3)"}});
        check(has(r, "answer", "66.6666") && !has(r, "answer", ","),
              std::string("a decimal point under ") + host, r);
        r = call(s, {{"op", "eval"}, {"expr", "1.5*3"}, {"exact", false}});
        check(r["answer"] == "4.5", std::string("a decimal read and written under ") + host, r);
        r = call(s, {{"op", "eval"}, {"expr", "evalf(2^64)"}});
        check(has(r, "answer", "e+19") && !has(r, "answer", ","),
              std::string("an exponent under ") + host, r);
        check(std::localeconv()->decimal_point[0] == ',', "the host keeps its locale");
        std::setlocale(LC_ALL, "C");
    } else {
        std::printf("skip  no locale with a decimal comma on this system\n");
    }
    gf_close(s);
    gf_close(nullptr);

    std::printf("api: %d passed, %d failed\n", passed, failed);
    return failed;
}
