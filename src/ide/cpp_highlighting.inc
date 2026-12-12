struct CppContext {
    enum Mode { Code, BlockComment, LineComment, String, Character, RawString };
    Mode mode = Code;
    QString rawTerminator;
    bool escaped = false;
};

class CppBlockData final : public QTextBlockUserData {
public:
    explicit CppBlockData(CppContext context) : context(std::move(context)) {}
    CppContext context;
};

bool cppIdentifierStart(QChar ch) {
    return ch.isLetter() || ch == QLatin1Char('_') || ch.isHighSurrogate();
}

bool cppIdentifierPart(QChar ch) {
    return cppIdentifierStart(ch) || ch.isDigit() || ch.isMark() || ch.isLowSurrogate();
}

qsizetype cppIdentifierEnd(QStringView text, qsizetype start) {
    auto end = start;
    while (end < text.size() && cppIdentifierPart(text[end])) ++end;
    return end;
}

qsizetype cppSkipSpace(QStringView text, qsizetype start) {
    while (start < text.size() && text[start].isSpace()) ++start;
    return start;
}

bool cppKeyword(QStringView word) {
    static constexpr std::array keywords{
        QStringView(u"alignas"), QStringView(u"alignof"), QStringView(u"and"), QStringView(u"and_eq"),
        QStringView(u"asm"), QStringView(u"auto"), QStringView(u"bitand"), QStringView(u"bitor"),
        QStringView(u"bool"), QStringView(u"break"), QStringView(u"case"), QStringView(u"catch"),
        QStringView(u"char"), QStringView(u"char8_t"), QStringView(u"char16_t"), QStringView(u"char32_t"),
        QStringView(u"class"), QStringView(u"compl"), QStringView(u"concept"), QStringView(u"const"),
        QStringView(u"const_cast"), QStringView(u"consteval"), QStringView(u"constexpr"), QStringView(u"constinit"),
        QStringView(u"continue"), QStringView(u"co_await"), QStringView(u"co_return"), QStringView(u"co_yield"),
        QStringView(u"decltype"), QStringView(u"default"), QStringView(u"delete"), QStringView(u"do"),
        QStringView(u"double"), QStringView(u"dynamic_cast"), QStringView(u"else"), QStringView(u"enum"),
        QStringView(u"explicit"), QStringView(u"export"), QStringView(u"extern"),
        QStringView(u"final"), QStringView(u"float"), QStringView(u"for"), QStringView(u"friend"),
        QStringView(u"goto"), QStringView(u"if"), QStringView(u"import"), QStringView(u"inline"),
        QStringView(u"int"), QStringView(u"long"), QStringView(u"module"), QStringView(u"mutable"),
        QStringView(u"namespace"), QStringView(u"new"), QStringView(u"noexcept"), QStringView(u"not"),
        QStringView(u"not_eq"), QStringView(u"operator"), QStringView(u"or"),
        QStringView(u"or_eq"), QStringView(u"override"), QStringView(u"private"), QStringView(u"protected"),
        QStringView(u"public"), QStringView(u"register"), QStringView(u"reinterpret_cast"),
        QStringView(u"requires"), QStringView(u"return"), QStringView(u"short"), QStringView(u"signed"),
        QStringView(u"sizeof"), QStringView(u"static"), QStringView(u"static_assert"), QStringView(u"static_cast"),
        QStringView(u"struct"), QStringView(u"switch"), QStringView(u"template"), QStringView(u"this"),
        QStringView(u"thread_local"), QStringView(u"throw"), QStringView(u"try"),
        QStringView(u"typedef"), QStringView(u"typeid"), QStringView(u"typename"), QStringView(u"union"),
        QStringView(u"unsigned"), QStringView(u"using"), QStringView(u"virtual"), QStringView(u"void"),
        QStringView(u"volatile"), QStringView(u"wchar_t"), QStringView(u"while"), QStringView(u"xor"),
        QStringView(u"xor_eq")};
    return std::find(keywords.begin(), keywords.end(), word) != keywords.end();
}

template<std::size_t Size>
bool cppNamed(QStringView word, const QStringView (&names)[Size]) {
    return std::find(names, names + Size, word) != names + Size;
}

enum class CppLibraryScope { Unqualified, Unknown, Standard, Boost, Multiprecision, Penta, Extension };

CppLibraryScope cppLibraryName(CppLibraryScope scope, QStringView word, bool qualifier) {
    using Scope = CppLibraryScope;
    static constexpr QStringView standard[]{
        // Containers and views.
        u"array", u"basic_string", u"deque", u"forward_list", u"list", u"map", u"multimap",
        u"multiset", u"queue", u"priority_queue", u"set", u"span", u"stack", u"string", u"string_view",
        u"u8string", u"u16string", u"u32string", u"unordered_map", u"unordered_multimap",
        u"unordered_multiset", u"unordered_set", u"vector", u"wstring",
        // Vocabulary types, memory and type traits.
        u"addressof", u"allocator", u"any", u"any_cast", u"bitset", u"byte", u"complex", u"declval",
        u"default_delete", u"enable_if", u"enable_if_t", u"expected", u"function", u"get", u"get_if",
        u"hash", u"initializer_list", u"invoke", u"is_same", u"is_same_v", u"make_pair", u"make_shared",
        u"make_tuple", u"make_unique", u"monostate", u"move", u"nullopt", u"numeric_limits", u"optional",
        u"pair", u"ref", u"reference_wrapper", u"shared_ptr", u"size_t", u"tie", u"tuple", u"type_identity",
        u"unique_ptr", u"variant", u"visit", u"weak_ptr", u"forward", u"exchange",
        // Algorithms, numerics and common utilities.
        u"abs", u"accumulate", u"all_of", u"any_of", u"begin", u"clamp", u"copy", u"count", u"end",
        u"fill", u"find", u"find_if", u"for_each", u"iota", u"lower_bound", u"max", u"min", u"minmax",
        u"none_of", u"reduce", u"remove", u"remove_if", u"reverse", u"shuffle", u"sort", u"stable_sort",
        u"swap", u"transform", u"upper_bound", u"hypot", u"isfinite", u"pow", u"sqrt", u"numbers", u"pi",
        u"format", u"format_to", u"print", u"println", u"to_chars", u"from_chars", u"to_string",
        // I/O, errors, threads and standard sub-namespaces.
        u"atomic", u"async", u"cerr", u"cin", u"clog", u"cout", u"endl", u"exception", u"error_code",
        u"domain_error", u"future", u"getline", u"ifstream", u"invalid_argument", u"iostream", u"istream",
        u"jthread", u"lock_guard", u"logic_error", u"mutex", u"ofstream", u"ostream", u"out_of_range",
        u"ostringstream", u"runtime_error", u"scoped_lock", u"sig_atomic_t", u"signal", u"stringstream",
        u"thread", u"unique_lock", u"chrono", u"duration", u"duration_cast", u"high_resolution_clock",
        u"milliseconds", u"nanoseconds", u"now", u"seconds", u"steady_clock", u"system_clock", u"time_point",
        u"filesystem", u"directory_iterator", u"exists", u"path", u"ranges", u"views", u"pmr",
        u"mt19937", u"random_device", u"uniform_int_distribution", u"uniform_real_distribution"
    };
    static constexpr QStringView publicTypes[]{
        u"int8_t", u"int16_t", u"int32_t", u"int64_t", u"uint8_t", u"uint16_t", u"uint32_t", u"uint64_t",
        u"intptr_t", u"uintptr_t", u"ptrdiff_t", u"size_t",
        u"PentaNativeCall", u"PentaNativeExport", u"PentaNativeFunction", u"PentaNativeInput",
        u"PentaNativeKind", u"PentaNativeModule", u"PentaNativeOutput", u"PentaNativeQuery",
        u"penta_native_extension_query_v1"
    };
    static constexpr QStringView multiprecision[]{
        u"cpp_bin_float", u"cpp_dec_float", u"cpp_dec_float_50", u"cpp_dec_float_100",
        u"cpp_int", u"cpp_int_backend", u"cpp_rational", u"number"
    };
    static constexpr QStringView extension[]{
        u"coefficientCount", u"diagnostic", u"input", u"invoke", u"output", u"require"
    };

    switch (scope) {
    case Scope::Unqualified:
        if (qualifier && word == u"std") return Scope::Standard;
        if (qualifier && word == u"boost") return Scope::Boost;
        if (qualifier && word == u"penta") return Scope::Penta;
        if (!qualifier && cppNamed(word, publicTypes)) return Scope::Extension;
        break;
    case Scope::Standard:
        if (cppNamed(word, standard) || cppNamed(word, publicTypes)) return Scope::Standard;
        break;
    case Scope::Boost:
        if (qualifier && word == u"multiprecision") return Scope::Multiprecision;
        break;
    case Scope::Multiprecision:
        if (cppNamed(word, multiprecision)) return Scope::Multiprecision;
        break;
    case Scope::Penta:
        if (qualifier && word == u"extension") return Scope::Extension;
        break;
    case Scope::Extension:
        if (cppNamed(word, extension)) return Scope::Extension;
        break;
    case Scope::Unknown:
        break;
    }
    return Scope::Unknown;
}

bool cppSdkMacro(QStringView word) {
    static constexpr QStringView macros[]{
        u"PENTA_NATIVE_EXTENSION_EXPORT", u"PENTA_NATIVE_EXTENSION_ABI_V1", u"PENTA_NATIVE_REAL",
        u"PENTA_NATIVE_REAL_MATRIX", u"PENTA_NATIVE_PENTARNION", u"PENTA_NATIVE_PENTARNION_MATRIX"
    };
    return cppNamed(word, macros);
}

CppContext::Mode cppQuotationMode(QChar ch) {
    if (ch == QLatin1Char('"')) return CppContext::String;
    if (ch == QLatin1Char('\'')) return CppContext::Character;
    return CppContext::Code;
}

struct CppQuotation {
    qsizetype contents = 0;
    CppContext context;
};

CppQuotation cppQuotation(QStringView text, qsizetype start) {
    auto at = start;
    auto rest = text.sliced(at);
    if (rest.startsWith(u"u8")) at += 2;
    else if (rest.startsWith(u"u") || rest.startsWith(u"U") || rest.startsWith(u"L")) ++at;
    if (at >= text.size()) return {};

    const auto mode = cppQuotationMode(text[at]);
    if (mode != CppContext::Code) return {at + 1, {mode, {}, false}};
    if (!text.sliced(at).startsWith(u"R\"")) return {};
    const auto delimiterStart = at + 2;
    const auto maximum = std::min(text.size(), delimiterStart + 17);
    for (auto cursor = delimiterStart; cursor < maximum; ++cursor) {
        const auto ch = text[cursor];
        if (ch == QLatin1Char('(')) {
            auto delimiter = text.sliced(delimiterStart, cursor - delimiterStart).toString();
            return {cursor + 1, {CppContext::RawString, QLatin1Char(')') + delimiter + QLatin1Char('"'), false}};
        }
        if (ch.isSpace() || !ch.isPrint() || ch == QLatin1Char(')') || ch == QLatin1Char('\\'))
            return {};
    }
    return {};
}

qsizetype cppQuotedEnd(QStringView text, qsizetype start, CppContext& context) {
    if (context.mode == CppContext::RawString) {
        const auto terminator = text.indexOf(context.rawTerminator, start);
        if (terminator < 0) return text.size();
        const auto end = terminator + context.rawTerminator.size();
        context = {};
        return end;
    }
    const auto quote = context.mode == CppContext::Character ? QLatin1Char('\'') : QLatin1Char('"');
    const bool continuation = text.endsWith(QLatin1Char('\\'));
    const auto limit = text.size() - static_cast<qsizetype>(continuation);
    for (auto cursor = start; cursor < limit; ++cursor) {
        const auto ch = text[cursor];
        if (context.escaped) context.escaped = false;
        else if (ch == QLatin1Char('\\')) context.escaped = true;
        else if (ch == quote) {
            context = {};
            return cursor + 1;
        }
    }
    if (!continuation) context = {};
    return text.size();
}

qsizetype cppNumberEnd(QStringView text, qsizetype start) {
    const auto rest = text.sliced(start);
    const bool hexadecimal = rest.startsWith(u"0x") || rest.startsWith(u"0X");
    const bool binary = rest.startsWith(u"0b") || rest.startsWith(u"0B");
    const auto exponents = hexadecimal ? QStringView(u"pP") : QStringView(u"eE");
    auto end = start + 1;
    while (end < text.size()) {
        const auto ch = text[end];
        if (cppIdentifierPart(ch) || ch == QLatin1Char('.')) ++end;
        else if (ch == QLatin1Char('\'') && end + 1 < text.size() && cppIdentifierPart(text[end + 1])) ++end;
        else if (!binary && (ch == QLatin1Char('+') || ch == QLatin1Char('-')) &&
                 exponents.contains(text[end - 1])) ++end;
        else break;
    }
    return end;
}

enum class CppOperand { None, Header, Macro, TypeName, Alias };

CppOperand cppDirectiveOperand(QStringView directive) {
    if (directive == u"include" || directive == u"include_next" || directive == u"import" ||
        directive == u"embed") return CppOperand::Header;
    if (directive == u"define" || directive == u"undef" || directive == u"ifdef" ||
        directive == u"ifndef" || directive == u"elifdef" || directive == u"elifndef") return CppOperand::Macro;
    return CppOperand::None;
}

qsizetype cppHeaderEnd(QStringView text, qsizetype start) {
    const auto ch = text[start];
    if (ch != QLatin1Char('<') && ch != QLatin1Char('"')) return -1;
    const auto terminator = ch == QLatin1Char('<') ? QLatin1Char('>') : QLatin1Char('"');
    const auto close = text.indexOf(terminator, start + 1);
    return close < 0 ? -1 : close + 1;
}

template<class Format>
void highlightCpp(QStringView text, CppContext& context, Format format) {
    using Mode = CppContext::Mode;
    using Scope = CppLibraryScope;
    qsizetype at = 0;
    bool directiveAllowed = context.mode == Mode::Code || context.mode == Mode::BlockComment;
    bool conditionalDirective = false;
    auto operand = CppOperand::None;
    auto scope = Scope::Unqualified;
    if (context.mode == Mode::LineComment) {
        if (!text.endsWith(QLatin1Char('\\'))) context = {};
        format(0, text.size(), SyntaxStyle::Comment);
        return;
    }
    while (at < text.size()) {
        if (context.mode == Mode::BlockComment) {
            const auto closing = text.indexOf(u"*/", at);
            if (closing < 0) {
                format(at, text.size(), SyntaxStyle::Comment);
                return;
            }
            format(at, closing + 2, SyntaxStyle::Comment);
            at = closing + 2;
            context = {};
            continue;
        }
        if (context.mode != Mode::Code) {
            const auto end = cppQuotedEnd(text, at, context);
            format(at, end, SyntaxStyle::String);
            at = end;
            continue;
        }
        const auto ch = text[at];
        if (ch.isSpace()) { ++at; continue; }
        const auto rest = text.sliced(at);
        if (rest.startsWith(u"//")) {
            format(at, text.size(), SyntaxStyle::Comment);
            if (text.endsWith(QLatin1Char('\\'))) context.mode = Mode::LineComment;
            return;
        }
        if (rest.startsWith(u"/*")) {
            format(at, at + 2, SyntaxStyle::Comment);
            context.mode = Mode::BlockComment;
            at += 2;
            continue;
        }
        if (directiveAllowed && ch == QLatin1Char('#')) {
            const auto start = cppSkipSpace(text, at + 1);
            const auto end = cppIdentifierEnd(text, start);
            format(at, end, SyntaxStyle::CppDirective);
            const auto directive = text.sliced(start, end - start);
            operand = cppDirectiveOperand(directive);
            conditionalDirective = directive == u"if" || directive == u"elif";
            at = end;
            directiveAllowed = false;
            continue;
        }
        directiveAllowed = false;
        if (operand == CppOperand::Header) {
            operand = CppOperand::None;
            const auto end = cppHeaderEnd(text, at);
            if (end >= 0) {
                format(at, end, SyntaxStyle::CppHeader);
                at = end;
                continue;
            }
        }
        auto quotation = cppQuotation(text, at);
        if (quotation.context.mode != Mode::Code) {
            context = std::move(quotation.context);
            const auto end = cppQuotedEnd(text, quotation.contents, context);
            format(at, end, SyntaxStyle::String);
            at = end;
            operand = CppOperand::None;
            scope = Scope::Unqualified;
        } else if (cppIdentifierStart(ch)) {
            const auto end = cppIdentifierEnd(text, at);
            const auto word = text.sliced(at, end - at);
            const auto following = cppSkipSpace(text, end);
            const bool qualifier = text.sliced(following).startsWith(u"::");
            const auto library = cppLibraryName(scope, word, qualifier);
            auto nextOperand = CppOperand::None;

            if (operand == CppOperand::Macro || cppSdkMacro(word)) {
                format(at, end, SyntaxStyle::CppMacro);
            } else if (conditionalDirective && word == u"defined") {
                format(at, end, SyntaxStyle::CppDirective);
                nextOperand = CppOperand::Macro;
            } else if (word == u"true" || word == u"false" || word == u"nullptr") {
                format(at, end, SyntaxStyle::Number);
            } else if (cppKeyword(word)) {
                format(at, end, SyntaxStyle::Keyword);
                if (word == u"class" || word == u"struct" || word == u"union" || word == u"enum")
                    nextOperand = CppOperand::TypeName;
                else if (word == u"using") nextOperand = CppOperand::Alias;
                else if (word == u"import") nextOperand = CppOperand::Header;
            } else if (operand == CppOperand::TypeName ||
                       (operand == CppOperand::Alias && text.sliced(following).startsWith(u"=") &&
                        !text.sliced(following).startsWith(u"=="))) {
                format(at, end, SyntaxStyle::CppType);
            } else if (library != Scope::Unknown) {
                format(at, end, SyntaxStyle::CppLibrary);
            }
            operand = nextOperand;
            scope = Scope::Unqualified;
            at = end;
            if (qualifier) {
                format(following, following + 2, SyntaxStyle::Operator);
                at = following + 2;
                scope = library;
            }
        } else if (ch.isDigit() ||
                   (ch == QLatin1Char('.') && at + 1 < text.size() && text[at + 1].isDigit())) {
            const auto end = cppNumberEnd(text, at);
            format(at, end, SyntaxStyle::Number);
            at = end;
            operand = CppOperand::None;
            scope = Scope::Unqualified;
        } else {
            format(at, at + 1, SyntaxStyle::Operator);
            ++at;
            if (!(conditionalDirective && operand == CppOperand::Macro && ch == QLatin1Char('(')))
                operand = CppOperand::None;
            scope = Scope::Unqualified;
        }
    }
    if (text.isEmpty() && (context.mode == Mode::String || context.mode == Mode::Character))
        context = {};
}
