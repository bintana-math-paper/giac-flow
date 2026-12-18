// giac-flow.cc -- the C API (include/giac-flow.h): sessions, gf_call's
// requests, the list of the functions an expression may use, the timeout.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#include "giac-flow.h"

#include "analyze.h"
#include "steps.h"
#include "warnings.h"

#include <giac.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <climits>
#include <clocale>
#include <limits>
#include <memory>
#include <cctype>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <streambuf>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_set>
#include <vector>

#include <locale.h>
#ifdef __APPLE__
#include <xlocale.h>
#endif

using json = nlohmann::json;

// The step engine (answer.cc) reads the context through this global; each
// call points it at its session's.
giac::context *contextptr = 0;

namespace {

// ---------------------------------------------------------------- the list
// The functions an expression may name, by Giac's own spelling of them
// (unary_function_abstract::s): arithmetic and comparison, the elementary
// functions, calculus, algebra, linear algebra and what the step engine
// reads.  Not on it: files and the system (read, write, system, ...),
// what parses a string at run time (expr, eval, parse, ...), assignment and
// programming (:=, sto, purge, local, for, while, ...), and output.
const std::unordered_set<std::string> &allowed()
{
    static const std::unordered_set<std::string> names = {
        // operators and relations as Giac writes them
        "+", "-", "*", "/", "^", ".^", ".*", "./", "inv", "neg", "%", "!",
        "=", "==", "!=", "<", ">", "<=", ">=", "and", "or", "not", "xor",
        "of", "at", "pnt", "..", "interval", "sequence", "union", "intersect",
        "minus", "set", "list", "matrix", "vector", "makevector", "seq",
        "makelist", "range", "$",
        // numbers and constants
        "abs", "sign", "floor", "ceil", "round", "trunc", "frac", "fPart",
        "iPart", "max", "min", "re", "im", "conj", "arg", "evalf", "approx",
        "exact", "numer", "denom", "factorial", "comb", "binomial", "perm",
        "nCr", "nPr", "gcd", "lcm", "igcd", "ilcm", "iquo", "irem", "mod",
        "isprime", "nextprime", "prevprime", "ifactor", "ifactors", "divisors",
        "idivis", "euler", "powmod", "propfrac", "dfc", "convert",
        // elementary functions
        "sqrt", "surd", "root", "exp", "ln", "log", "log10", "logb",
        "alog10", "sin", "cos", "tan", "cot", "sec", "csc", "asin", "acos",
        "atan", "acot", "asec", "acsc", "arcsin", "arccos", "arctan",
        "atan2", "expm1", "log1p",
        "sinh", "cosh", "tanh", "coth", "sech", "csch", "asinh", "acosh",
        "atanh", "acoth", "arcsinh", "arccosh", "arctanh",
        // special functions
        "Gamma", "lgamma", "igamma", "ugamma", "Beta", "Psi", "Zeta", "erf",
        "erfc", "Si", "Ci", "Ei", "LambertW",
        "Heaviside", "Dirac", "when", "piecewise", "ifte",
        // calculus
        "diff", "derive", "deriver", "integrate", "int", "integrer", "risch",
        "limit", "limite", "sum", "product", "series", "taylor", "residue",
        "desolve", "dsolve", "deSolve", "laplace", "ilaplace", "invlaplace",
        "implicitdiff", "grad", "curl", "divergence", "hessian", "jacobian",
        "laplacian", "potential", "tangent", "area", "arcLen",
        // algebra
        "factor", "cfactor", "expand", "simplify", "normal", "ratnormal",
        "partfrac", "cpartfrac", "texpand", "tcollect", "tlin", "tsimplify",
        "lncollect", "lnexpand", "exp2trig", "trig2exp", "exp2pow",
        "pow2exp", "halftan", "trigsin", "trigcos", "trigtan", "collect",
        "subst", "solve", "csolve", "fsolve", "linsolve", "resultant",
        "quo", "rem", "quorem", "degree", "ldegree", "coeff", "coeffs",
        "lcoeff", "tcoeff", "proot", "roots", "horner", "sqrfree", "lvar",
        "symb2poly", "poly2symb", "pcoeff", "canonical_form", "complete_square",
        "assume", "additionally",
        // linear algebra
        "det", "inverse", "transpose", "tran", "trace", "rank", "ker",
        "image", "rref", "eigenvals", "eigenvects", "eigenvalues",
        "egvl", "egv", "jordan", "dot", "cross", "norm", "l2norm", "idn",
        "identity", "size", "dim", "rowdim", "coldim", "linsolve",
        // the step engine's own inputs
        "steps",
    };
    return names;
}

bool is_allowed(const char *name)
{
    return name && allowed().count(name) != 0;
}

// The first function g names that is not on the list, if any.
bool refused(const giac::gen &g, std::string &name, int depth = 0)
{
    if (depth > 4000) {
        name = "(nesting deeper than 4000)";
        return true;
    }
    switch (g.type) {
    case giac::_SYMB: {
        const char *s = g._SYMBptr->sommet.ptr()->s;
        if (!is_allowed(s)) {
            name = s ? s : "?";
            return true;
        }
        return refused(g._SYMBptr->feuille, name, depth + 1);
    }
    case giac::_FUNC: {
        const char *s = g._FUNCptr->ptr()->s;
        if (!is_allowed(s)) {
            name = s ? s : "?";
            return true;
        }
        return false;
    }
    case giac::_VECT:
        for (const giac::gen &e : *g._VECTptr)
            if (refused(e, name, depth + 1))
                return true;
        return false;
    case giac::_FRAC:
        return refused(g._FRACptr->num, name, depth + 1) ||
               refused(g._FRACptr->den, name, depth + 1);
    default:
        return false;
    }
}

// ---------------------------------------------------------------- decimals
// A decimal literal as the exact fraction it names: 0.5 is (1/2), 9.81 is
// (981/100), 1e-3 is (1/1000).  A textbook chain is exact: Giac keeps a
// decimal as a float and writes diff(1.5*x^2,x) as 1.5*2*x.  Digits inside
// a name (y1, x2e3) and strings are left alone.  The conversion uses 64-bit
// integers: a significand over 18 digits or a net scale outside [-18, 18]
// is left as Giac's decimal (approximate), a limit documented in the header
// and README.
std::string exact_decimals(const std::string &s)
{
    auto name_char = [](char c) {
        return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
    };
    auto digit = [](char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; };
    std::string out;
    size_t i = 0;
    while (i < s.size()) {
        const char c = s[i];
        if (c == '"') {
            const size_t j = s.find('"', i + 1);
            const size_t end = j == std::string::npos ? s.size() : j + 1;
            out.append(s, i, end - i);
            i = end;
            continue;
        }
        const bool starts = digit(c) || (c == '.' && i + 1 < s.size() && digit(s[i + 1]));
        if (!starts || (i > 0 && (name_char(s[i - 1]) || s[i - 1] == '.'))) {
            // a name and its digits, whole
            if (name_char(c)) {
                while (i < s.size() && name_char(s[i]))
                    out += s[i++];
            } else {
                out += c;
                ++i;
            }
            continue;
        }
        const size_t start = i;
        std::string digits;
        long fraction = 0;
        while (i < s.size() && digit(s[i]))
            digits += s[i++];
        bool dot = false;
        if (i < s.size() && s[i] == '.') {
            dot = true;
            ++i;
            while (i < s.size() && digit(s[i])) {
                digits += s[i++];
                ++fraction;
            }
        }
        long power = 0;
        bool exponent = false;
        if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
            size_t j = i + 1;
            long sign = 1;
            if (j < s.size() && (s[j] == '+' || s[j] == '-'))
                sign = s[j++] == '-' ? -1 : 1;
            if (j < s.size() && digit(s[j])) {
                exponent = true;
                while (j < s.size() && digit(s[j])) {
                    if (power < 100000)
                        power = power * 10 + (s[j] - '0');
                    ++j;
                }
                power *= sign;
                i = j;
            }
        }
        const std::string literal = s.substr(start, i - start);
        if ((!dot && !exponent) || (i < s.size() && name_char(s[i]))) {
            out += literal;
            continue;
        }
        // digits * 10^(power - fraction), reduced
        const long scale = power - fraction;
        unsigned long long num = 0, den = 1;
        bool overflow = digits.empty() || digits.size() > 18 || scale > 18 || scale < -18;
        for (size_t k = 0; !overflow && k < digits.size(); ++k)
            num = num * 10 + static_cast<unsigned long long>(digits[k] - '0');
        for (long k = 0; !overflow && k < (scale < 0 ? -scale : scale); ++k) {
            unsigned long long &v = scale > 0 ? num : den;
            if (v > ULLONG_MAX / 10)
                overflow = true;
            else
                v *= 10;
        }
        if (overflow) {
            out += literal;
            continue;
        }
        unsigned long long a = num, b = den;
        while (b) {
            const unsigned long long t = a % b;
            a = b;
            b = t;
        }
        if (a > 1) {
            num /= a;
            den /= a;
        }
        out += den == 1 ? std::to_string(num)
                        : "(" + std::to_string(num) + "/" + std::to_string(den) + ")";
    }
    return out;
}

// ------------------------------------------------------------------ locale
// Giac writes a decimal with the C library, in the locale of the thread that
// calls it, and reads one so too on Windows: under a host whose locale writes
// a decimal comma (libqalculate sets the process's) an answer would read
// "66,67".  A call runs in the C locale on its own thread, and leaves the
// host's alone.
class CNumbers {
public:
    CNumbers()
    {
#ifdef _WIN32
        per_thread = _configthreadlocale(_ENABLE_PER_THREAD_LOCALE);
        const char *mine = setlocale(LC_ALL, nullptr);
        thread_locale = mine ? mine : "C";
        setlocale(LC_ALL, "C");
#else
        static const locale_t c = newlocale(LC_ALL_MASK, "C", (locale_t)0);
        previous = uselocale(c);
#endif
    }
    ~CNumbers()
    {
#ifdef _WIN32
        setlocale(LC_ALL, thread_locale.c_str());
        _configthreadlocale(per_thread);
#else
        uselocale(previous);
#endif
    }
    CNumbers(const CNumbers &) = delete;
    CNumbers &operator=(const CNumbers &) = delete;

private:
#ifdef _WIN32
    int per_thread;
    std::string thread_locale;
#else
    locale_t previous;
#endif
};

// ------------------------------------------------------------------ output
// GeoGebra's Giac (GIAC_GGB) prints a square root as √x or √(...); Giac
// reads, and its other builds write, sqrt(...).  Answers use the latter, so
// a caller can hand them back to Giac, or read them as Giac syntax.
std::string ascii_roots(const std::string &text)
{
    static const std::string root = "\xE2\x88\x9A"; // √ in UTF-8
    std::string out;
    out.reserve(text.size() + 16);
    size_t i = 0;
    while (i < text.size()) {
        if (text.compare(i, root.size(), root) != 0) {
            out += text[i++];
            continue;
        }
        i += root.size();
        if (i < text.size() && text[i] == '(') {
            out += "sqrt(";
            ++i;
            continue;
        }
        // √2, √x: a number or a name, without parentheses
        size_t j = i;
        while (j < text.size() &&
               (std::isalnum(static_cast<unsigned char>(text[j])) || text[j] == '_' || text[j] == '.'))
            ++j;
        out += "sqrt(" + text.substr(i, j - i) + ")";
        i = j;
    }
    return out;
}

std::string printed(const giac::gen &g, giac::context *ctx)
{
    return ascii_roots(g.print(ctx));
}

// Whether g asks for a derivative or an antiderivative (or is a list of
// requests one of which does): Giac returns those with their products
// unfolded (diff(3*x^2,x) is 3*2*x).
bool unfolds(const giac::gen &g)
{
    if (g.type == giac::_VECT) {
        for (const giac::gen &e : *g._VECTptr)
            if (unfolds(e))
                return true;
        return false;
    }
    return g.is_symb_of_sommet(giac::at_derive) || g.is_symb_of_sommet(giac::at_integrate);
}

// An answer.  A derivative's or an integral's is evaluated once more, which
// folds its integers (3*2*x is 6*x); no other is, since that would undo a
// form asked for (propfrac(200/3) is 66+2/3, which evaluates to 200/3).  A
// rational coefficient may stay as it came (integrate(3/2*x,x) is
// 3/2*x^2/2): folding it takes ratnormal, which rewrites the whole
// expression.  A step chain ends in its own form.
giac::gen answer_of(const giac::gen &g, giac::context *ctx, bool *failed = nullptr)
{
    if (failed)
        *failed = false;
    try {
        const giac::gen r = giac::eval(g, 1, ctx);
        if (giac::is_undef(r) || !unfolds(g))
            return r;
        return giac::eval(r, 1, ctx);
    } catch (const std::runtime_error &) {
        // Giac reports an undefined result (for example distinct one-sided
        // limits) by throwing; the API reports it as undef, not an internal
        // failure.
        if (failed)
            *failed = true;
        return giac::undef;
    }
}

// ----------------------------------------------------------------- warnings
// Giac writes progress ("Trying integration by part") and warnings to the
// context's log.  The progress is dropped; a warning is kept for the answer
// as {code, text}, its code from the list in warnings.h, since it may say
// the answer rests on something Giac did not prove ("Warning, choosing root
// of ... at parameters values ...").
const char *warning_code(const std::string &line)
{
    for (const gf_warning_row &row : gf_warning_rows)
        if (line.compare(0, std::strlen(row.start), row.start) == 0)
            return row.code;
    return line.compare(0, 7, "Warning") == 0 ? "other" : nullptr;
}

class WarningBuffer : public std::streambuf {
public:
    void clear()
    {
        line_.clear();
        kept_ = json::array();
    }
    json take()
    {
        end_line();
        return kept_;
    }

protected:
    int overflow(int c) override
    {
        if (c == '\n')
            end_line();
        else if (c != EOF && line_.size() < 1000)
            line_ += static_cast<char>(c);
        return c;
    }

private:
    void end_line()
    {
        const size_t first = line_.find_first_not_of(" \t");
        const std::string line = first == std::string::npos ? "" : line_.substr(first);
        line_.clear();
        const char *code = warning_code(line);
        if (!code || kept_.size() >= 20)
            return;
        const json warning{{"code", code}, {"text", line}};
        if (std::find(kept_.begin(), kept_.end(), warning) == kept_.end())
            kept_.push_back(warning);
    }
    std::string line_;
    json kept_ = json::array();
};

// ----------------------------------------------------------------- timeout
// Raises Giac's atomic interruption flags after the budget, unless the call
// ends first.  One worker thread serves every call (calls are serialized),
// instead of starting and joining a thread per call.  The desktop Giac then
// throws out of the computation; the step engine's entry points turn that
// into undef and its loops test the flags.
void raise_interrupt()
{
    giac::ctrl_c.store(true);
    giac::interrupted.store(true);
}

void clear_interrupt()
{
    giac::ctrl_c.store(false);
    giac::interrupted.store(false);
    giac::kbd_interrupted.store(false);
}

class InterruptTimer {
public:
    unsigned long long arm(long ms)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!worker_.joinable()) {
            stopping_ = false;
            worker_ = std::thread([this] { run(); });
        }
        ++generation_;
        active_ = true;
        fired_ = false;
        deadline_ = std::chrono::steady_clock::now() +
                    std::chrono::milliseconds(ms);
        cv_.notify_one();
        return generation_;
    }

    bool cancel(unsigned long long generation)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (active_ && generation == generation_)
            active_ = false;
        const bool hit = fired_ && generation == generation_;
        cv_.notify_one();
        return hit;
    }

    ~InterruptTimer()
    {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stopping_ = true;
            active_ = false;
        }
        cv_.notify_one();
        if (worker_.joinable() && worker_.get_id() != std::this_thread::get_id())
            worker_.join();
    }

private:
    void run()
    {
        std::unique_lock<std::mutex> lock(mutex_);
        while (!stopping_) {
            if (!active_) {
                cv_.wait(lock, [this] { return stopping_ || active_; });
                continue;
            }
            const unsigned long long generation = generation_;
            if (cv_.wait_until(lock, deadline_, [this, generation] {
                    return stopping_ || !active_ || generation_ != generation;
                }))
                continue;
            active_ = false;
            fired_ = true;
            raise_interrupt();
        }
    }

    std::mutex mutex_;
    std::condition_variable cv_;
    std::thread worker_;
    bool stopping_ = false;
    bool active_ = false;
    bool fired_ = false;
    unsigned long long generation_ = 0;
    std::chrono::steady_clock::time_point deadline_;
};

InterruptTimer &interrupt_timer()
{
    static InterruptTimer timer;
    return timer;
}

class Alarm {
public:
    explicit Alarm(long ms)
    {
        if (ms > 0) {
            generation_ = interrupt_timer().arm(ms);
            armed_ = true;
        }
    }
    ~Alarm() { stop(); }
    void stop()
    {
        if (armed_) {
            hit_ = interrupt_timer().cancel(generation_);
            armed_ = false;
        }
    }
    bool hit() const { return hit_; }

private:
    bool armed_ = false;
    bool hit_ = false;
    unsigned long long generation_ = 0;
};

std::mutex engine; // one call at a time, process-wide

// ----------------------------------------------------------------- repeatable
// Giac draws random numbers inside a computation, not only in rand(): an
// algebraic extension with parameters picks its root at random parameter
// values, and the root it picks can change the answer.  The generator lives
// in the context and goes on from call to call, so a long-lived session
// would answer one question by what it was asked before.  A repeatable call
// starts from the state of the first context the process made, the same in
// every session and every process.
const tinymt32_t &first_random_state(giac::context *ctx)
{
    static const tinymt32_t state = *giac::rand_seed(ctx);
    return state;
}

// A few Giac paths still draw from context0 (null), which uses a global
// fallback generator apart from the session's context.
const tinymt32_t &first_global_random_state()
{
    static const tinymt32_t state =
        *giac::rand_seed((const giac::context *)nullptr);
    return state;
}

} // namespace

struct gf_session {
    giac::context *ctx = nullptr;
    int digits = 12;
    long timeout_ms = 20000;
    bool repeatable = true;
    WarningBuffer warnings;
    std::ostream log{&warnings};
    std::atomic<bool> running{false};
    std::atomic<bool> stopped{false};

    void fresh_context()
    {
        std::unique_ptr<giac::context> next(new giac::context);
        first_random_state(next.get());
        first_global_random_state();
        giac::decimal_digits(digits, next.get());
        giac::logptr(&log, next.get());
        delete ctx;
        ctx = next.release();
    }
};

namespace {

char *json_answer(const json &j)
{
    const std::string s = j.dump(-1, ' ', false, json::error_handler_t::replace);
    char *out = static_cast<char *>(std::malloc(s.size() + 1));
    if (out)
        std::memcpy(out, s.c_str(), s.size() + 1);
    return out;
}

// Read a JSON integer that fits T, without letting nlohmann throw.
template <typename T>
bool json_integer(const json &j, T &out)
{
    if (!j.is_number_integer())
        return false;
    long long value;
    if (j.is_number_unsigned()) {
        const unsigned long long u = j.get<unsigned long long>();
        if (u > static_cast<unsigned long long>(std::numeric_limits<T>::max()))
            return false;
        value = static_cast<long long>(u);
    } else {
        value = j.get<long long>();
    }
    if (value < static_cast<long long>(std::numeric_limits<T>::min()) ||
        value > static_cast<long long>(std::numeric_limits<T>::max()))
        return false;
    out = static_cast<T>(value);
    return true;
}

// An answer's fields for its op, empty: a failed call (a refusal, an error,
// a timeout) answers them too, so a caller reads the same shape either way.
json skeleton(const std::string &op)
{
    json out{{"ok", false}, {"error", ""}, {"error_code", ""},
             {"timeout", false}, {"ms", 0}, {"warnings", json::array()}};
    if (op == "eval") {
        out["answer"] = "";
        out["latex"] = "";
    } else if (op == "steps") {
        out["answer"] = "";
        out["steps"] = json::array();
        out["methods"] = 0;
        out["method"] = "";
        out["method_id"] = "";
    } else if (op == "analyze") {
        out["lines"] = json::array();
    }
    return out;
}

json failure(const std::string &message, const std::string &op,
             const std::string &error_code)
{
    json out = skeleton(op);
    out["error"] = message;
    out["error_code"] = error_code;
    return out;
}

void set_error(json &out, const std::string &error_code, const std::string &message)
{
    out["error_code"] = error_code;
    out["error"] = message;
}

// The parsed expression, or a message: a syntax error, or a function not on
// the list.
bool parse(const json &req, giac::context *ctx, giac::gen &g,
           std::string &error, std::string &error_code)
{
    bool exact = true;
    if (req.contains("exact")) {
        if (!req["exact"].is_boolean()) {
            error = "exact must be a boolean";
            error_code = "bad-request";
            return false;
        }
        exact = req["exact"].get<bool>();
    }
    std::string text = req.value("expr", std::string());
    if (exact)
        text = exact_decimals(text);
    giac::first_error_line(0, ctx);
    g = giac::gen(text, ctx);
    if (giac::first_error_line(ctx) > 0) {
        error = "syntax error";
        const std::string near = giac::error_token_name(ctx);
        if (!near.empty())
            error += " near " + near;
        error_code = "syntax";
        return false;
    }
    std::string name;
    if (refused(g, name)) {
        error = "giac-flow does not evaluate " + name;
        error_code = "refused-function";
        return false;
    }
    return true;
}

json eval_request(const json &req, gf_session *s)
{
    json out = skeleton("eval");
    giac::gen g;
    std::string error, error_code;
    if (!parse(req, s->ctx, g, error, error_code)) {
        set_error(out, error_code, error);
        return out;
    }
    giac::gen r;
    if (req.contains("digits")) {
        int digits = 0;
        if (!json_integer(req["digits"], digits) || digits < 0) {
            set_error(out, "bad-request", "digits must be a non-negative integer");
            return out;
        }
        try {
            r = giac::_evalf(giac::makesequence(g, digits), s->ctx);
        } catch (const std::runtime_error &) {
            r = giac::undef;
        }
    } else {
        r = answer_of(g, s->ctx);
    }
    out["ok"] = !giac::is_undef(r) || giac::is_undef(g);
    out["error_code"] = out["ok"] ? "" : "undef";
    out["answer"] = printed(r, s->ctx);
    out["latex"] = giac::gen2tex(r, s->ctx);
    return out;
}

json step_table(const step_t &st, giac::context *ctx)
{
    const std::string text = steps_table(st, ctx);
    if (text.empty())
        return nullptr;
    json rows = json::array();
    size_t start = 0;
    while (start <= text.size()) {
        const size_t end = text.find('\n', start);
        const std::string row = text.substr(
            start, end == std::string::npos ? std::string::npos : end - start);
        json cells = json::array();
        size_t cell_start = 0;
        while (cell_start <= row.size()) {
            const size_t cell_end = row.find('\t', cell_start);
            std::string cell = row.substr(
                cell_start, cell_end == std::string::npos ? std::string::npos : cell_end - cell_start);
            bool fresh = !cell.empty() && cell[0] == '\1';
            if (fresh)
                cell.erase(0, 1);
            cells.push_back({{"text", cell}, {"new", fresh}});
            if (cell_end == std::string::npos)
                break;
            cell_start = cell_end + 1;
        }
        rows.push_back(cells);
        if (end == std::string::npos)
            break;
        start = end + 1;
    }
    return json{{"rows", rows}};
}

json steps_request(const json &req, gf_session *s)
{
    json out = skeleton("steps");
    giac::gen g;
    std::string error, error_code;
    if (!parse(req, s->ctx, g, error, error_code)) {
        set_error(out, error_code, error);
        return out;
    }
    int method = 0;
    if (req.contains("method") && !json_integer(req["method"], method)) {
        set_error(out, "bad-request", "method must be an integer");
        return out;
    }
    // a textbook factorization is over the rationals: x^10-1 into (x-1),
    // (x+1) and two quartics, not quadratics over Q(sqrt(5)), and so is the
    // answer its chain ends at (25x^4-49 is (5x^2-7)(5x^2+7)); eval keeps
    // the roots, and so do integrals and equations
    const bool roots = giac::withsqrt(s->ctx);
    if (g.is_symb_of_sommet(giac::at_factor))
        giac::withsqrt(false, s->ctx);
    steps_method = method;
    std::vector<step_t> steps;
    bool ok = false;
    giac::gen answer;
    try {
        try {
            ok = steps_of(g, steps, s->ctx);
        } catch (const std::runtime_error &) {
            // an exception from Giac inside a rule is "no chain", not an
            // internal error; answer_of reports the answer independently
            steps.clear();
            ok = false;
        }
        bool answer_failed = false;
        answer = answer_of(g, s->ctx, &answer_failed);
        if (answer_failed) {
            // the answer could not be computed: the chain is not shown
            steps.clear();
            ok = false;
        }
    } catch (...) {
        giac::withsqrt(roots, s->ctx);
        throw;
    }
    giac::withsqrt(roots, s->ctx);
    json list = json::array();
    for (const step_t &st : steps) {
        const char *title = steps_title(st);
        const char *formula = steps_formula(st);
        list.push_back({{"title", title ? title : ""},
                        {"rule", steps_rule_id(st)},
                        {"formula", formula ? formula : ""},
                        {"math", printed(steps_math(st, s->ctx), s->ctx)},
                        {"table", step_table(st, s->ctx)},
                        {"depth", st.depth}});
    }
    out["ok"] = ok;
    out["error_code"] = ok ? "" : "no-steps";
    out["steps"] = ok ? list : json::array();
    out["methods"] = steps_methods;
    out["method"] = steps_method_name ? steps_method_name : "";
    out["method_id"] = steps_method_id ? steps_method_id : "";
    out["answer"] = printed(answer, s->ctx);
    return out;
}

json analyze_items(const std::string &math)
{
    json items = json::array();
    if (math.empty())
        return items;
    size_t start = 0;
    while (start <= math.size()) {
        const size_t end = math.find('\n', start);
        std::string item = math.substr(
            start, end == std::string::npos ? std::string::npos : end - start);
        const bool is_text = !item.empty() && item[0] == '\1';
        if (is_text)
            item.erase(0, 1);
        items.push_back({{"type", is_text ? "text" : "math"},
                         {"value", ascii_roots(item)}});
        if (end == std::string::npos)
            break;
        start = end + 1;
    }
    return items;
}

json analyze_request(const json &req, gf_session *s)
{
    json out = skeleton("analyze");
    giac::gen g;
    std::string error, error_code;
    if (!parse(req, s->ctx, g, error, error_code)) {
        set_error(out, error_code, error);
        return out;
    }
    std::vector<an_line> lines;
    const char *why = nullptr;
    try {
        why = analyze_of(g, lines, s->ctx);
    } catch (const std::runtime_error &) {
        why = "the expression could not be analysed";
    }
    json list = json::array();
    for (const an_line &l : lines) {
        const char *separator = l.sep == AN_OR ? " or "
                              : l.sep == AN_SPACE ? " " : ", ";
        list.push_back({{"kind", l.kind}, {"sep", l.sep},
                        {"separator", separator},
                        {"text", l.text ? l.text : ""},
                        {"math", ascii_roots(l.math)},
                        {"items", analyze_items(l.math)}});
    }
    out["ok"] = why == nullptr;
    out["error"] = why ? why : "";
    out["error_code"] = why ? "analysis-failed" : "";
    out["lines"] = list;
    return out;
}

} // namespace

extern "C" {

gf_session *gf_open(const char *options_json)
{
    try {
        json options = json::object();
        if (options_json && *options_json) {
            options = json::parse(options_json, nullptr, false);
            if (options.is_discarded() || !options.is_object())
                return nullptr;
        }
        int digits = 12;
        long timeout_ms = 20000;
        bool repeatable = true;
        if (options.contains("digits")) {
            if (!json_integer(options["digits"], digits))
                return nullptr;
        }
        if (options.contains("timeout_ms")) {
            if (!json_integer(options["timeout_ms"], timeout_ms))
                return nullptr;
        }
        if (options.contains("repeatable")) {
            if (!options["repeatable"].is_boolean())
                return nullptr;
            repeatable = options["repeatable"].get<bool>();
        }
        std::lock_guard<std::mutex> lock(engine);
        gf_session *s = new gf_session;
        s->digits = digits;
        s->timeout_ms = timeout_ms;
        s->repeatable = repeatable;
        try {
            s->fresh_context();
        } catch (...) {
            delete s;
            return nullptr;
        }
        return s;
    } catch (...) {
        return nullptr;
    }
}

void gf_close(gf_session *s)
{
    if (!s)
        return;
    std::lock_guard<std::mutex> lock(engine);
    delete s->ctx;
    delete s;
}

void gf_free(char *answer)
{
    std::free(answer);
}

void gf_interrupt(gf_session *s)
{
    if (s && s->running) {
        s->stopped = true;
        raise_interrupt();
    }
}

const char *gf_version(void)
{
    return "giac-flow " GIAC_FLOW_VERSION ", Giac " GIAC_FLOW_GIAC_COMMIT;
}

char *gf_call(gf_session *s, const char *request_json)
{
    if (!s)
        return json_answer(failure("no session", "", "no-session"));
    std::string op;
    try {
        json req = json::parse(request_json ? request_json : "", nullptr, false);
        if (req.is_discarded() || !req.is_object())
            return json_answer(failure("the request is not a JSON object", "", "bad-request"));
        if (!req.contains("op") || !req["op"].is_string())
            return json_answer(failure("the request has no \"op\" string", "", "bad-request"));
        op = req["op"].get<std::string>();
        if (op != "version" && op != "eval" && op != "steps" && op != "analyze")
            return json_answer(failure("unknown op '" + op + "'", "", "unknown-op"));
        bool repeatable = s->repeatable;
        if (req.contains("repeatable")) {
            if (!req["repeatable"].is_boolean())
                return json_answer(failure("repeatable must be a boolean", op, "bad-request"));
            repeatable = req["repeatable"].get<bool>();
        }
        long budget = s->timeout_ms;
        if (req.contains("timeout_ms")) {
            if (!json_integer(req["timeout_ms"], budget))
                return json_answer(failure("timeout_ms must be an integer", op, "bad-request"));
        }
        if (op == "version") {
            json out = skeleton(op);
            out["ok"] = true;
            out["version"] = gf_version();
            return json_answer(out);
        }
        if (!req.contains("expr") || !req["expr"].is_string())
            return json_answer(failure("the request has no \"expr\" string", op, "bad-request"));

        std::lock_guard<std::mutex> lock(engine);
        CNumbers c_numbers;
        // A repeatable call starts from a fresh context: Giac's integrator and
        // algebraic-extension code leave state in the context that can change a
        // later answer (the benchmark's KI-017: the same integral answers one way
        // alone and another after an earlier integral).  A fresh context costs
        // microseconds and guarantees one question, one answer.
        if (repeatable)
            s->fresh_context();
        contextptr = s->ctx;
        clear_interrupt();
        s->stopped = false;
        if (repeatable) {
            *giac::rand_seed(s->ctx) = first_random_state(s->ctx);
            *giac::rand_seed((const giac::context *)nullptr) =
                first_global_random_state();
        }
        s->warnings.clear();
        const auto start = std::chrono::steady_clock::now();
        json out;
        bool hit = false;
        {
            std::atomic<bool> &running = s->running;
            struct RunningGuard {
                std::atomic<bool> &flag;
                explicit RunningGuard(std::atomic<bool> &f) : flag(f) { flag = true; }
                ~RunningGuard() { flag = false; }
            } running_guard(running);
            Alarm alarm(budget);
            try {
                if (op == "eval")
                    out = eval_request(req, s);
                else if (op == "steps")
                    out = steps_request(req, s);
                else
                    out = analyze_request(req, s);
            } catch (const std::exception &) {
                out = failure("internal error", op, "internal");
            } catch (...) {
                out = failure("internal error", op, "internal");
            }
            alarm.stop();
            hit = alarm.hit() || s->stopped;
        }
        clear_interrupt();
        if (hit) {
            // a computation stopped half way leaves Giac's state uncertain: the
            // next call starts from a fresh context
            s->fresh_context();
            out = failure(s->stopped ? "interrupted"
                                     : "the engine did not finish within " +
                                           std::to_string(budget) + " ms",
                          op, s->stopped ? "interrupted" : "timeout");
            out["timeout"] = true;
        } else {
            out["timeout"] = false;
        }
        out["warnings"] = s->warnings.take();
        out["ms"] = std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - start).count();
        return json_answer(out);
    } catch (const std::exception &) {
        return json_answer(failure("internal error", op, "internal"));
    } catch (...) {
        return json_answer(failure("internal error", op, "internal"));
    }
}

} // extern "C"
