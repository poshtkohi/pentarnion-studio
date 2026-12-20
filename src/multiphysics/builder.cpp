#include "penta/builder.hpp"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <unordered_set>

namespace penta::mp::builder {
namespace {
using View = std::string_view;
constexpr View header = "% Pentarnion Model Builder 1";
constexpr std::size_t maxBytes = 1024 * 1024;

bool oneOf(View word, View choices) {
    // Compare complete tokens, including the multi-character operators.
    if (word.empty()) return false;
    while (!choices.empty()) {
        const auto end = choices.find(' ');
        if (choices.substr(0, end) == word) return true;
        if (end == View::npos) break;
        choices.remove_prefix(end + 1);
    }
    return false;
}

bool declaration(View name) { return oneOf(name, "real string matrix record algebra"); }
bool action(View name) {
    return oneOf(name, "assert display figure clf subplot plot plot3 title xlabel ylabel zlabel "
                       "legend axis hold plotstyle figcamera mpplot mpslice cadplot caption xlim ylim zlim");
}

// Keep this library independent of the Studio interpreter. New side-effecting
// commands must never become available here just because the host adds them.
bool valueCall(View name) {
    if (name.starts_with("mp"))
        return oneOf(name, "mpunknown mpweak mpessential mplaw mplink mpweakproduct mpweaksolve "
            "mpions mpmembrane mpcell mpverify mporder mpmotion mpmovingtransport mpdynamics mpale mpfsi mpfsibenchmark "
            "mpflowrate mpframe mpstreamline mppathline mpenergy mpcoupling mpforce "
            "mpmodel mpphysics mpreaction mpcomponent mpselect mpindices mpmaterial mpproperty "
            "mpfield mpboundary mpinterface mpstudy mpexchange mpequation mpcouple mpresult "
            "mpparameter mptransfer mpkinetics mpintegrate mpaverage mpflux mpbalance mptrace "
            "mpjump mpprobe mpevent mpsweep mpresume mpconvergence mpsolve mpconvert");
    if (name.starts_with("cad"))
        return oneOf(name, "cadrectangle caddisk cadellipse cadpolygon cadbox cadsphere cadcylinder "
            "cadcone cadtorus cadunion cadintersect caddifference cadfragment cadtranslate cadrotate "
            "cadscale cadmirror cadextrude cadrevolve cadloft cadsweep cadsew cadfillet cadchamfer "
            "cadread cadmesh cadgroups");
    return oneOf(name, "builtin_algebra import_algebra options abs acos acosh asin asinh atan atan2 "
        "atanh ceil cos cosh exp expm1 floor hypot log log10 log1p log2 mod pow round sign sin sinh "
        "sqrt tan tanh all any coeff conj dot cross det diag diff eye find hcat imag inverse isfinite "
        "isinf isnan length linspace logspace max mean min norm norm2 numel ones prod real reshape "
        "size sort std sum trace transpose vcat zeros");
}

bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
bool digit(char c) { return c >= '0' && c <= '9'; }
bool identifier(View word) {
    return !word.empty() && letter(word.front()) &&
        std::all_of(word.begin() + 1, word.end(), [](char c) { return letter(c) || digit(c); });
}

[[noreturn]] void fail(std::size_t line, const std::string& reason) {
    throw std::invalid_argument("Model Builder line " + std::to_string(line) + ": " + reason);
}

struct Token {
    View text;
    std::size_t line;
};

// This is a structural reader, not an evaluator. Retain source slices for
// expressions, including explicit grouping, array indices and quoted strings.
class Reader {
public:
    explicit Reader(View text) {
        if (text.size() > maxBytes) fail(1, "model exceeds 1 MiB");
        input.reserve(text.size());
        for (std::size_t i = 0; i < text.size(); ++i) {
            char c = text[i];
            if (c == '\r') {
                if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
                c = '\n';
            }
            input += c;
        }
        tokenize();
    }

    Model read() {
        Model model;
        while (!peek().empty()) {
            if (model.steps.size() == 4096) fail(line(), "too many model steps");
            auto step = readStep();
            while (nextComment < comments.size() && comments[nextComment].first < pos) {
                append(step.comment, comments[nextComment++].second);
            }
            model.steps.push_back(std::move(step));
        }
        while (nextComment < comments.size())
            append(model.trailingComment, comments[nextComment++].second);
        return model;
    }

private:
    std::string input;
    std::vector<Token> tokens;
    std::vector<std::pair<std::size_t,std::string>> comments;
    std::unordered_set<View> variables;
    std::size_t pos = 0, nextComment = 0;

    static void append(std::string& out, const std::string& comment) {
        if (!out.empty()) out += '\n';
        out += comment;
    }

    void tokenize() {
        std::size_t row = 1;
        bool seenHeader = false;
        const View s(input);
        auto at = [&](std::size_t i) { return i < s.size() ? s[i] : '\0'; };
        std::size_t i = s.starts_with("\xef\xbb\xbf") ? 3 : 0;
        if (s.find('\0') != View::npos) fail(1, "unexpected NUL byte");
        while (i < s.size()) {
            const auto start = i;
            const char c = s[i++];
            if (c == ' ' || c == '\t') continue;
            if (c == '\n') { ++row; continue; }
            if (c == '%') {
                while (i < s.size() && s[i] != '\n') ++i;
                auto note = s.substr(start, i - start);
                if (note.starts_with("%{") || note.starts_with("%}"))
                    fail(row, "use single-line % comments");
                if (note == header && !seenHeader && tokens.empty() && comments.empty()) {
                    seenHeader = true;
                    continue;
                }
                if (note.starts_with("% Pentarnion Model Builder "))
                    fail(row, "unsupported or misplaced model version");
                comments.emplace_back(tokens.size(), note);
                std::fill(input.begin() + start, input.begin() + i, ' ');
                continue;
            }
            if (c == '"') {
                while (i < s.size() && s[i] != '"' && s[i] != '\n') {
                    if (s[i] == '\\') {
                        ++i;
                        if (View("\"\\nrt").find(at(i)) == View::npos) fail(row, "invalid escape");
                    }
                    ++i;
                }
                if (at(i) != '"') fail(row, "unterminated string");
                ++i;
            } else if (letter(c)) {
                while (letter(at(i)) || digit(at(i))) ++i;
            } else if (digit(c) || (c == '.' && digit(at(i)))) {
                while (digit(at(i))) ++i;
                if (c != '.' && at(i) == '.' && View("*/^").find(at(i + 1)) == View::npos) {
                    ++i;
                    while (digit(at(i))) ++i;
                }
                if (at(i) == 'e' || at(i) == 'E') {
                    ++i;
                    if (at(i) == '-' || at(i) == '+') ++i;
                    if (!digit(at(i))) fail(row, "expected exponent digits");
                    while (digit(at(i))) ++i;
                }
            } else if (i < s.size() && oneOf(s.substr(start, 2), "== != ~= <= >= && || .* ./ .^")) {
                ++i;
            } else if (c == '{' || c == '}') {
                fail(row, "control flow and function bodies require the script editor");
            } else if (View("@()[],:;.!~*/+-^=<>").find(c) == View::npos) {
                fail(row, "unsupported syntax in declarative model");
            }
            if (tokens.size() >= 150000) fail(row, "too many tokens");
            tokens.push_back({s.substr(start, i - start), row});
        }
        tokens.push_back({{}, row});
    }

    View peek() const { return tokens[pos].text; }
    std::size_t line() const { return tokens[pos].line; }
    bool take(View what) {
        if (peek() != what) return false;
        ++pos;
        return true;
    }
    void expect(View what) {
        if (!take(what)) fail(line(), "expected '" + std::string(what) + "'");
    }
    View name() {
        if (!identifier(peek())) fail(line(), "expected an identifier");
        return tokens[pos++].text;
    }
    std::string slice(std::size_t first) const {
        const auto last = tokens[pos - 1].text;
        return std::string(tokens[first].text.data(), last.data() + last.size());
    }

    void optionList(int depth, Step* step) {
        std::unordered_set<View> keys;
        expect("(");
        if (take(")")) return;
        do {
            const auto key = name();
            if (!keys.insert(key).second) fail(line(), "duplicate option " + std::string(key));
            expect("=");
            const auto first = pos;
            expression(depth + 1);
            if (step) step->options.emplace_back(key, slice(first));
        } while (take(","));
        expect(")");
    }

    void arguments(int depth, Step* step, bool indexing = false) {
        expect("(");
        if (take(")")) return;
        do {
            const auto first = pos;
            if (step && peek() == "options" && tokens[pos + 1].text == "(") {
                ++pos;
                optionList(depth, step);
                // Empty options still count as a supplied argument.
                if (step->options.empty()) step->args.push_back(slice(first));
                expect(")");
                return;
            }
            if (!indexing || !take(":")) expression(depth + 1);
            if (step) step->args.push_back(slice(first));
        } while (take(","));
        expect(")");
    }

    void expression(int depth) {
        if (depth > 64) fail(line(), "expression too deeply nested");
        do {
            while (take("-") || take("+") || take("!") || take("~")) {}
            if (take("(")) {
                expression(depth + 1);
                expect(")");
            } else if (take("[")) {
                if (take("]")) continue;
                do { expression(depth + 1); } while (take(",") || take(";"));
                expect("]");
            } else if (take("@")) {
                expect("(");
                if (!take(")")) {
                    do { name(); } while (take(","));
                    expect(")");
                }
                expression(depth + 1);
            } else if (identifier(peek())) {
                const auto variable = name();
                if (peek() == "(") {
                    if (variable == "options") optionList(depth, nullptr);
                    else if (valueCall(variable)) arguments(depth, nullptr);
                    else if (variables.contains(variable)) arguments(depth, nullptr, true);
                    else fail(line(), "unsupported call or unknown index " + std::string(variable));
                }
                while (take(".")) {
                    const View field = name();
                    if (peek() == "(") {
                        if (!variables.contains(variable) || !oneOf(field,
                            "applied_force energy_history event_times exchange frequency grad link_rates "
                            "points quality_history samples stored stress times tip_history tip values "
                            "cells vertices reactions flux parameters table history spatial_history"))
                            fail(line(), "method calls are not supported");
                        arguments(depth, nullptr, true);
                    }
                }
            } else if (!peek().empty() && (digit(peek().front()) || peek().front() == '"' ||
                                          (peek().front() == '.' && peek().size() > 1 && digit(peek()[1])))) {
                ++pos;
            } else {
                fail(line(), "expected a value, variable or supported call");
            }
        } while (binaryOperator());
    }

    bool binaryOperator() {
        if (!oneOf(peek(), "+ - * / ^ .* ./ .^ : == ~= != < > <= >= && ||")) return false;
        ++pos;
        return true;
    }

    Step readStep() {
        Step step;
        const auto row = line();
        if (declaration(peek())) step.type = name();
        auto id = name();
        if (step.type.empty() && action(id) && peek() == "(") {
            step.call = id;
            arguments(0, &step);
        } else {
            if (declaration(id) || action(id) || oneOf(id, "if else for while break continue "
                "return native function class throw try catch clear run import"))
                fail(row, "reserved variable or unsupported procedural statement");
            if (step.type.empty() && peek() != "=")
                fail(row, "expected assignment or supported action. Keep other declaration types in the editor");
            step.name = id;
            expect("=");
            const auto first = pos;
            if (valueCall(peek()) && peek() != "options" && tokens[pos + 1].text == "(") {
                step.call = name();
                arguments(0, &step);
                if (peek() != ";") {
                    // The call starts a larger expression, e.g. sqrt(2)/2.
                    pos = first;
                    step.call.clear();
                    step.args.clear();
                    step.options.clear();
                }
            }
            if (step.call.empty()) {
                expression(0);
                step.args.push_back(slice(first));
            }
            variables.insert(id);
        }
        expect(";");
        return step;
    }
};

void comments(std::string& out, View lines, std::size_t row) {
    while (!lines.empty()) {
        const auto newline = lines.find('\n');
        const View note = lines.substr(0, newline);
        if (!note.starts_with("%") || note.find('\r') != View::npos)
            fail(row, "comment lines must begin with %");
        out += note;
        out += '\n';
        if (newline == View::npos) break;
        lines.remove_prefix(newline + 1);
        ++row;
    }
}
} // namespace

Model parse(std::string_view text) { return Reader(text).read(); }

std::string statement(const Step& step) {
    std::string out;
    if (!step.type.empty()) out += step.type + " ";
    if (!step.name.empty()) out += step.name + " = ";
    if (step.call.empty()) {
        if (step.name.empty() || step.args.size() != 1 || !step.options.empty())
            throw std::invalid_argument("A plain expression needs a name and one value");
        return out + step.args[0] + ";";
    }
    out += step.call + "(";
    for (std::size_t i = 0; i < step.args.size(); ++i) {
        if (i) out += ", ";
        out += step.args[i];
    }
    if (!step.options.empty()) {
        if (!step.args.empty()) out += ", ";
        out += "options(";
        for (std::size_t i = 0; i < step.options.size(); ++i) {
            if (i) out += ", ";
            out += step.options[i].first + "=" + step.options[i].second;
        }
        out += ')';
    }
    return out + ");";
}

std::string source(const Model& model) {
    std::string out(header);
    out += '\n';
    std::size_t row = 2;
    for (const auto& step : model.steps) {
        const auto start = out.size();
        comments(out, step.comment, row);
        out += statement(step);
        out += '\n';
        if (out.size() > maxBytes) fail(row, "model exceeds 1 MiB");
        row += std::count(out.begin() + start, out.end(), '\n');
    }
    comments(out, model.trailingComment, row);
    // A field containing e.g. "0); display(...); plot(1" must never turn
    // into a different set of steps, even when all the calls are allowed.
    const Model checked = parse(out);
    if (checked.steps.size() != model.steps.size() || checked.trailingComment != model.trailingComment)
        fail(1, "an edited field changed the model structure");
    for (std::size_t i = 0; i < model.steps.size(); ++i) {
        const Step& actual = checked.steps[i];
        const Step& expected = model.steps[i];
        if (actual.type != expected.type || actual.name != expected.name ||
            actual.comment != expected.comment || (!expected.call.empty() &&
            (actual.call != expected.call || actual.args.size() != expected.args.size() ||
             actual.options.size() != expected.options.size())))
            throw std::invalid_argument("Model Builder step " + std::to_string(i+1) +
                                        ": check expression and option boundaries");
        for (std::size_t j = 0; j < expected.options.size(); ++j)
            if (actual.options[j].first != expected.options[j].first)
                throw std::invalid_argument("Model Builder step " + std::to_string(i+1) +
                                            ": invalid option name");
    }
    return out;
}
} // namespace penta::mp::builder
