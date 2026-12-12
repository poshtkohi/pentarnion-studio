// Included by worksheet_format.cpp inside its private namespace.
bool validGamma(double gamma);
constexpr std::size_t maxMathDepth = 7;
constexpr std::size_t maxMathNodes = 128;
constexpr std::size_t maxMathLeafBytes = 512;

std::size_t mathArity(std::string_view kind) {
    if (kind == "value") return 0;
    if (const auto shape = mathGridShape(kind)) return shape->rows * shape->columns;
    if (kind == "root" || kind == "group" || kind == "simplify" ||
        kind == "components" || kind == "jacobian" || kind == "real" || kind == "complex" ||
        kind == "pentarnion-active") return 1;
    if (kind == "sum" || kind == "difference" || kind == "product" || kind == "fraction" ||
        kind == "power" || kind == "equals" || kind == "diff" || kind == "pentarnion") return 2;
    if (kind == "subs" || kind == "builtin" || kind == "imported" ||
        kind == "ode" || kind == "ode-jacobian") return 3;
    if (kind == "plot") return 4;
    if (const auto arity = mathFunctionArity(kind)) return arity;
    throw std::runtime_error("Unknown graphical math template.");
}

bool validMathArity(std::string_view kind, std::size_t arity) {
    if (kind == "sequence") return arity >= 3 && arity < maxMathNodes && arity % 2 == 1;
    if (kind == "code-lines") return arity >= 2 && arity < maxMathNodes;
    return arity == mathArity(kind);
}

void checkMathShape(const MathNode& input, std::size_t depth, std::size_t& count, bool root) {
    if (depth > maxMathDepth || ++count > maxMathNodes)
        throw std::runtime_error("This equation is too large for graphical editing.");
    if (!validMathArity(input.kind, input.children.size()) || input.text.size() > maxMathLeafBytes ||
        input.text.find_first_of("\r\n") != std::string::npos || input.text.find('\0') != std::string::npos ||
        (input.kind != "value" && !input.text.empty()))
        throw std::runtime_error("Invalid graphical math field or number of arguments.");
    if (input.kind == "sequence")
        for (std::size_t i = 0; i < input.children.size(); i += 2)
            if (input.children[i].kind != "value")
                throw std::runtime_error("A graphical sequence needs text around its templates.");
    if (input.kind == "code-lines" && (!root ||
        !std::all_of(input.children.begin(), input.children.end() - 1,
            [](const auto& line) { return line.kind == "value"; })))
        throw std::runtime_error("Code lines must precede the graphical expression at the top of the group.");
}

void checkMathNode(const MathNode& input, std::size_t depth, std::size_t& count, bool root = true) {
    checkMathShape(input, depth, count, root);
    // The group wrapper does not count as a level of mathematical nesting.
    const auto childDepth = depth + (input.kind != "code-lines");
    for (const auto& child : input.children) checkMathNode(child, childDepth, count, false);
}

MathNode readMathNode(const Json& json, std::size_t depth, std::size_t& count, bool root = true) {
    if (!json.is_array() || json.empty() || json.size() > maxMathNodes ||
        depth > maxMathDepth || count >= maxMathNodes)
        throw std::runtime_error("Invalid or oversized graphical equation.");
    MathNode node;
    node.kind = json.at(0).get<std::string>();
    if (node.kind == "code-lines" && !root)
        throw std::runtime_error("Code lines must precede the graphical expression at the top of the group.");
    if (node.kind == "value") {
        if (json.size() != 2) throw std::runtime_error("A graphical math field needs one value.");
        node.text = json.at(1).get<std::string>();
    } else {
        if (!validMathArity(node.kind, json.size() - 1))
            throw std::runtime_error("Invalid graphical math argument count.");
        const auto childDepth = depth + (node.kind != "code-lines");
        for (std::size_t i = 1; i < json.size(); ++i)
            node.children.push_back(readMathNode(json.at(i), childDepth, count, false));
    }
    checkMathShape(node, depth, count, root);
    return node;
}

Json writeMathNode(const MathNode& input) {
    auto json = Json::array({input.kind});
    if (input.kind == "value") json.push_back(input.text);
    else for (const auto& child : input.children) json.push_back(writeMathNode(child));
    return json;
}

bool mathIdentifier(std::string_view text) {
    auto at = language::identifierStartBytes(text, 0);
    if (!at) return false;
    while (const auto width = language::identifierContinueBytes(text, at)) at += width;
    return at == text.size();
}

std::string mathLiteral(std::string_view text) {
    std::string literal = "\"";
    for (char c : text) {
        if (c == '"' || c == '\\') literal += '\\';
        literal += c;
    }
    return literal + '"';
}

std::string_view mathTrim(std::string_view text) {
    const auto first = text.find_first_not_of(" \t");
    if (first == std::string_view::npos) return {};
    return text.substr(first, text.find_last_not_of(" \t") + 1 - first);
}

// The worksheet keeps the displayed glyphs and projects them to ordinary
// Studio operators and formal identifiers for the checked source language.
std::string mathSpelling(std::string_view text, bool unicode, bool legacyNames) {
    if (!unicode) return std::string(text);
    struct Alias { std::string_view glyph, spelling; };
    static constexpr Alias aliases[] = {
        {"−", "-"}, {"×", "*"}, {"·", "*"}, {"⋅", "*"}, {"∗", "*"}, {"÷", "/"},
        {"≤", "<="}, {"≥", ">="}, {"≠", "!="}, {"\u00a0", " "}, {"\u2009", " "},
        {"α", "alpha"}, {"β", "beta"}, {"γ", "gamma"}, {"δ", "delta"},
        {"ε", "epsilon"}, {"ζ", "zeta"}, {"η", "eta"}, {"θ", "theta"},
        {"ι", "iota"}, {"κ", "kappa"}, {"λ", "lambda"}, {"μ", "mu"},
        {"ν", "nu"}, {"ξ", "xi"}, {"ο", "omicron"}, {"π", "pi"},
        {"ρ", "rho"}, {"σ", "sigma"}, {"ς", "sigma"}, {"τ", "tau"},
        {"υ", "upsilon"}, {"φ", "phi"}, {"χ", "chi"}, {"ψ", "psi"},
        {"ω", "omega"}, {"ϕ", "phi"}, {"ϑ", "theta"}, {"ϵ", "epsilon"},
        {"Α", "Alpha"}, {"Β", "Beta"}, {"Γ", "Gamma"}, {"Δ", "Delta"},
        {"Ε", "Epsilon"}, {"Ζ", "Zeta"}, {"Η", "Eta"}, {"Θ", "Theta"},
        {"Ι", "Iota"}, {"Κ", "Kappa"}, {"Λ", "Lambda"}, {"Μ", "Mu"},
        {"Ν", "Nu"}, {"Ξ", "Xi"}, {"Ο", "Omicron"}, {"Π", "Pi"},
        {"Ρ", "Rho"}, {"Σ", "Sigma"}, {"Τ", "Tau"}, {"Υ", "Upsilon"},
        {"Φ", "Phi"}, {"Χ", "Chi"}, {"Ψ", "Psi"}, {"Ω", "Omega"}, {"ℓ", "ell"}
    };
    const auto letter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
    std::string code;
    bool insideString = false;
    bool escaped = false;
    for (std::size_t i = 0; i < text.size();) {
        const char c = text[i];
        if (insideString) {
            code += c;
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') insideString = false;
            ++i;
            continue;
        }
        if (static_cast<unsigned char>(c) < 128) {
            if (c == '"') insideString = true;
            code += c;
            ++i;
            continue;
        }
        const auto rest = text.substr(i);
        constexpr std::string_view radical = "√";
        if (rest.starts_with(radical) && mathTrim(rest.substr(radical.size())).starts_with('(')) {
            code += "sqrt";
            i += radical.size();
            continue;
        }
        const auto match = std::find_if(std::begin(aliases), std::end(aliases),
            [&](const Alias& item) {
                return (legacyNames || !letter(item.spelling.front())) && rest.starts_with(item.glyph);
            });
        if (match == std::end(aliases)) {
            code += c;
            ++i;
            continue;
        }
        i += match->glyph.size();
        const bool name = letter(match->spelling.front());
        // Keep neighboring names distinct. An explicit operator is required
        // for multiplication, including products of algebra elements.
        if (name && !code.empty() && (letter(code.back()) || (code.back() >= '0' && code.back() <= '9')))
            code += ' ';
        code += match->spelling;
        if (name && i < text.size() && letter(text[i])) code += ' ';
    }
    return code;
}

// Each leaf is a single expression fragment. The normal frontend checks its
// syntax and type. Separators inside matrix literals are part of that fragment.
bool mathFragment(std::string_view text) {
    if (text.empty()) return false;
    std::string brackets;
    for (const auto& token : language::lex(text).tokens) {
        if (token.kind == language::TokenKind::Comment) return false;
        if (token.kind == language::TokenKind::String) continue;
        const auto value = text.substr(token.span.offset, token.span.length);
        if (value == "(" || value == "[") brackets += value == "(" ? ')' : ']';
        else if (value == ")" || value == "]") {
            if (brackets.empty() || brackets.back() != value.front()) return false;
            brackets.pop_back();
        } else if ((value == ";" && brackets.find(']') == std::string::npos) ||
                   value == "{" || value == "}") return false;
    }
    return brackets.empty();
}

// Only decimal/scientific number tokens opt in to numerical literals. Exact
// requests and option records keep their own literal semantics.
bool mathDecimalInput(std::string_view expression) {
    std::vector<bool> exact;
    std::string_view previous;
    for (const auto& token : language::lex(expression).tokens) {
        const auto spelling = expression.substr(token.span.offset, token.span.length);
        const bool protectedScope = !exact.empty() && exact.back();
        if (!protectedScope && (token.kind == language::TokenKind::Real || spelling == "symdecimal"))
            return true;
        if (spelling == "(")
            exact.push_back(protectedScope || previous == "symexact" || previous == "options");
        else if (spelling == ")" && !exact.empty())
            exact.pop_back();
        previous = spelling;
    }
    return false;
}

std::string mathSymbolicInput(std::string_view expression, bool decimalLiterals) {
    return std::string(decimalLiterals && mathDecimalInput(expression) ? "symdecimal(" : "symexact(") +
        std::string(expression) + ')';
}

bool mathExplicitEvaluation(std::string_view expression) {
    const auto tokens = language::lex(expression).tokens;
    const auto spelling = [&](std::size_t at) {
        return expression.substr(tokens[at].span.offset, tokens[at].span.length);
    };
    const auto end = tokens.size() - 1; // EOF
    std::size_t first = 0;
    while (first < end && spelling(first) == "(") ++first;
    if (end <= first + 2 || spelling(first) != "evalf" || spelling(first + 1) != "(") return false;

    int depth = 0;
    for (auto i = first + 1; i < end; ++i) {
        if (spelling(i) == "(") ++depth;
        else if (spelling(i) == ")" && --depth == 0) {
            if (end - i - 1 != first) return false;
            for (++i; i < end; ++i)
                if (spelling(i) != ")") return false;
            return true;
        }
    }
    return false;
}

std::string mathExpression(const MathNode& node, bool unicode, bool decimalLiterals, bool legacyNames) {
    if (node.kind == "value") {
        auto text = mathSpelling(mathTrim(node.text), unicode, legacyNames);
        return mathFragment(text) ? text : std::string();
    }
    if (node.kind == "sequence") {
        if (!unicode) return {};
        std::string result;
        for (std::size_t i = 0; i < node.children.size(); ++i) {
            const auto& child = node.children[i];
            if (i % 2 == 0) {
                const auto fragment = mathSpelling(child.text, unicode, legacyNames);
                const auto after = mathTrim(fragment);
                if (i != 0 && !after.empty() &&
                    std::string_view("+-*/\\^=<>!~,;)]'").find(after.front()) == std::string_view::npos)
                    return {};
                result += fragment;
            } else {
                const auto inserted = mathExpression(child, unicode, decimalLiterals, legacyNames);
                if (inserted.empty()) return {};
                const auto before = mathTrim(result);
                // Juxtaposition could pass x followed by a template as an
                // unrelated call like x(sqrt(...)).
                if (!before.empty() && std::string_view("+-*/\\^=<>!~,;([").find(before.back()) == std::string_view::npos)
                    return {};
                result += '(' + inserted + ')';
            }
        }
        return mathFragment(result) ? result : std::string();
    }
    std::vector<std::string> args;
    for (const auto& child : node.children) {
        auto arg = mathExpression(child, unicode, decimalLiterals, legacyNames);
        if (arg.empty()) return {};
        args.push_back(std::move(arg));
    }
    const auto& k = node.kind;
    const auto call = [&](std::string_view name) {
        std::string code(name);
        code += '(';
        for (std::size_t i = 0; i < args.size(); ++i) {
            if (i) code += ',';
            code += '(' + args[i] + ')';
        }
        return code + ')';
    };
    if (k == "root") return call("sqrt");
    if (unicode && mathFunctionArity(k)) return call(k);
    if (k == "group") return '(' + args[0] + ')';
    if (k == "sum" || k == "difference" || k == "product" || k == "fraction" || k == "power") {
        const char op = k == "sum" ? '+' : k == "difference" ? '-' : k == "product" ? '*' : k == "fraction" ? '/' : '^';
        return "(" + args[0] + ')' + op + '(' + args[1] + ')';
    }
    if (const auto shape = mathGridShape(k)) {
        std::string result("[");
        for (std::size_t i=0;i<args.size();++i) {
            if (i) result+=i%shape->columns==0?';':',';
            result+=args[i];
        }
        return result+']';
    }
    if (k == "equals") return "symeq(" + mathSymbolicInput(args[0], decimalLiterals) + ',' +
        mathSymbolicInput(args[1], decimalLiterals) + ')';
    if (k == "simplify" || k == "diff" || k == "subs")
        return k + '(' + mathSymbolicInput(args[0], decimalLiterals) + (args.size() >= 2 ? ',' + args[1] : "") +
            (args.size() == 3 ? ',' + mathSymbolicInput(args[2], decimalLiterals) : "") + ')';
    if (k == "components") return call("symcomponents");
    if (k == "jacobian") return call("symjacobian");
    if (k == "ode" || k == "ode-jacobian") {
        const auto model = "symode(" + args[0] + ",symcomponents(" + args[1] + ")," + args[2] + ')';
        return k == "ode" ? model : "symjacobian(" + model + ')';
    }
    return {};
}

std::optional<language::SourceSpan> topMathRelation(std::string_view expression) {
    int depth = 0;
    for (const auto& token : language::lex(expression).tokens) {
        if (token.kind != language::TokenKind::Operator && token.kind != language::TokenKind::Punctuation)
            continue;
        const auto text = expression.substr(token.span.offset, token.span.length);
        if (text == "(" || text == "[") ++depth;
        else if (text == ")" || text == "]") --depth;
        else if (depth == 0 && (text == "=" || text == "==" || text == "!=" || text == "~=" ||
                                text == "<" || text == "<=" || text == ">" || text == ">="))
            return token.span;
    }
    return {};
}

bool legacyMathInput(const MathNode& input) {
    return input.kind != "sequence" && input.kind != "code-lines" && !mathFunctionArity(input.kind) &&
        std::all_of(input.children.begin(), input.children.end(), legacyMathInput);
}

std::string projectMathInput(const MathNode& root, bool unicode = true, bool decimalLiterals = true, bool legacyNames = false) {
    const auto& k = root.kind;
    if (k == "code-lines") {
        const auto& body = root.children.back();
        const auto expression = projectMathInput(body, unicode, decimalLiterals, legacyNames);
        if (expression.empty() && (body.kind != "value" || !mathTrim(body.text).empty())) return {};
        std::string source;
        for (auto line = root.children.begin(); line != root.children.end() - 1; ++line) {
            source += line->text;
            source += '\n';
        }
        if (expression.empty() && source.find_first_not_of(" \t\n") == std::string::npos) return {};
        return source + expression;
    }
    const auto field = [&](std::size_t index) -> std::string_view {
        const auto& node = root.children.at(index);
        return node.kind == "value" ? mathTrim(node.text) : std::string_view();
    };
    if (k == "real" || k == "complex" || k == "pentarnion" || k == "pentarnion-active" ||
        k == "builtin" || k == "imported") {
        const auto name = mathSpelling(field(0), unicode, legacyNames);
        if (!mathIdentifier(name)) return {};
        if (k == "real" || k == "complex") return k + ' ' + name + ';';
        if (k == "pentarnion-active") return "pentarnion " + name + ';';
        if (k == "pentarnion") {
            const auto gamma = field(1);
            if (gamma.empty()) return {};
            double value = -1;
            const auto parsed = std::from_chars(gamma.data(), gamma.data() + gamma.size(), value);
            if (parsed.ec != std::errc{} || parsed.ptr != gamma.data() + gamma.size() ||
                !validGamma(value)) return {};
            return "use_algebra(\"A_gamma\", gamma=" + std::string(gamma) + ");\npentarnion " + name + ';';
        }
        const auto alias = mathSpelling(field(1), unicode, legacyNames);
        if (!mathIdentifier(alias) || field(2).empty()) return {};
        const auto loader = k == "builtin" ? "builtin_algebra(" : "import_algebra(";
        return "algebra " + alias + " = " + loader + mathLiteral(field(2)) + ");\nelement<" +
            alias + "> " + name + ';';
    }
    if (k == "plot") {
        const auto expression = mathExpression(root.children[0], unicode, false, legacyNames);
        const auto from = mathExpression(root.children[2], unicode, false, legacyNames);
        const auto to = mathExpression(root.children[3], unicode, false, legacyNames);
        const auto variable = mathSpelling(field(1), unicode, legacyNames);
        if (expression.empty() || !mathIdentifier(variable) || from.empty() || to.empty()) return {};
        return "if (true) {\n"
            "    symbolic ws_plot_f = symexact(" + expression + ");\n"
            "    matrix ws_plot_x = linspace(" + from + "," + to + ",121);\n"
            "    matrix ws_plot_y = zeros(1,121);\n"
            "    for (ws_plot_n = 1:121) {\n"
            "        ws_plot_y(ws_plot_n) = symnumeric(ws_plot_f,options(" + variable +
            "=ws_plot_x(ws_plot_n)));\n"
            "    }\n    figure(1);\n    plot(ws_plot_x,ws_plot_y);\n}";
    }
    const auto expression = mathExpression(root, unicode, decimalLiterals, legacyNames);
    if (expression.empty()) return {};
    if (unicode && (k == "value" || k == "sequence")) {
        if (const auto relation = topMathRelation(expression)) {
            if (expression.substr(relation->offset, relation->length) != "=")
                return "display(" + expression + ");";
            const auto left = mathTrim(std::string_view(expression).substr(0, relation->offset));
            const auto right = mathTrim(std::string_view(expression).substr(relation->offset + relation->length));
            if (left.empty() || right.empty() || topMathRelation(right)) return {};
            return "mathdisplay(symeq(" + mathSymbolicInput(left, decimalLiterals) + ',' +
                mathSymbolicInput(right, decimalLiterals) + "));";
        }
    }
    const bool resultIsKnown = k == "equals" || k == "ode" || k == "ode-jacobian" ||
        k == "jacobian" || k == "diff" || k == "simplify" || k == "subs" || k == "components";
    if (decimalLiterals && mathExplicitEvaluation(expression))
        return "mathdisplay(" + expression + ");";
    const bool decimal = decimalLiterals && k != "equals" && mathDecimalInput(expression);
    const auto result = resultIsKnown ? expression : mathSymbolicInput(expression, decimalLiterals);
    return "mathdisplay(" + result + (decimal ? ",\"decimal\");" : ");");
}
