// giac-flow-steps -- the C API on the command line, for the step corpus
// (corpus/): a problem's steps in the format of FlowCE's host driver
// (tools/hostgiac/driver.cc), and an evaluation in the format the checkers
// read.
//
//   giac-flow-steps -S -e "integrate(x*sin(x),x)" [-e ...]
//
//   == integrate(x*sin(x),x)   [ok, 2 steps, 3 ms]
//     Integration by parts:  integrate(x*sin(x),x)=...
//     = ...
//      FlowCE answer: -x*cos(x)+sin(x)
//
//   giac-flow-steps -p -e "normal(x^2-x*x)"
//
//   normal(x^2-x*x) -> 0
//
// Both go through gf_call, so they measure what a caller of the library
// gets: the list of functions, decimals read as fractions, square roots as
// sqrt(...).  STEPS_ALARM_MS (20000 by default) is the budget; STEPS_METHOD
// picks a problem's other method, as in FlowCE.  FlowCE's driver also runs
// the calculator's input pre-pass (TI notation: 2sinx, log as log10); this
// one reads Giac syntax as it is.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#include "giac-flow.h"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using json = nlohmann::json;

namespace {

json call(gf_session *s, const json &request)
{
    char *answer = gf_call(s, request.dump().c_str());
    json out = json::parse(answer, nullptr, false);
    gf_free(answer);
    return out;
}

std::string text(const json &j, const char *field)
{
    return j.contains(field) && j[field].is_string() ? j[field].get<std::string>() : "";
}

void print_steps(gf_session *s, const char *expr)
{
    const char *method = std::getenv("STEPS_METHOD");
    const int chosen = method ? std::atoi(method) : 0;
    const json r = call(s, {{"op", "steps"}, {"expr", expr}, {"method", chosen}});
    const bool ok = r.value("ok", false);
    const json steps = r.value("steps", json::array());
    std::printf("== %s   [%s, %d steps, %.0f ms]\n", expr, ok ? "ok" : "NO STEPS",
                static_cast<int>(steps.size()), r.value("ms", 0.0));
    const std::string error = text(r, "error");
    if (!error.empty())
        std::printf("   error: %s\n", error.c_str());
    const int methods = r.value("methods", 0);
    if (methods > 1)
        std::printf("   method %d of %d: %s\n", chosen % methods + 1, methods,
                    text(r, "method").c_str());
    const bool with_rules = std::getenv("STEPS_RULES") != nullptr;
    for (const json &step : steps) {
        const std::string title = text(step, "title");
        const int depth = step.value("depth", 0);
        std::printf("%*s%s%s%s\n", 2 + 4 * depth, "", title.c_str(),
                    title.empty() ? "= " : ":  ", text(step, "math").c_str());
        if (with_rules) {
            const std::string rule = text(step, "rule");
            if (!rule.empty())
                std::printf("%*s@rule %s\n", 2 + 4 * depth, "", rule.c_str());
        }
    }
    std::printf("   FlowCE answer: %s\n", text(r, "answer").c_str());
    std::fflush(stdout);
}

void print_value(gf_session *s, const char *expr)
{
    const json r = call(s, {{"op", "eval"}, {"expr", expr}});
    if (r.value("ok", false))
        std::printf("%s -> %s\n", expr, text(r, "answer").c_str());
    else
        std::printf("%s: %s\n", expr, text(r, "error").c_str());
    std::fflush(stdout);
}

} // namespace

int main(int argc, char *argv[])
{
    char mode = 0;
    std::vector<const char *> inputs;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "-S"))
            mode = 'S';
        else if (!std::strcmp(argv[i], "-p"))
            mode = 'p';
        else if (!std::strcmp(argv[i], "-e") && i + 1 < argc)
            inputs.push_back(argv[++i]);
    }
    if (!mode) {
        std::fprintf(stderr, "usage: giac-flow-steps -S|-p -e EXPR [-e EXPR ...]\n");
        return 2;
    }
    const char *alarm = std::getenv("STEPS_ALARM_MS");
    const json options{{"timeout_ms", alarm ? std::atol(alarm) : 20000L}};
    gf_session *s = gf_open(options.dump().c_str());
    for (const char *expr : inputs) {
        if (mode == 'S')
            print_steps(s, expr);
        else
            print_value(s, expr);
    }
    gf_close(s);
    return 0;
}
