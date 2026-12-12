#include "syntax_highlighter.hpp"

#include "language/lexer.hpp"
#include "language/syntax_vocabulary.hpp"

#include <QByteArray>
#include <QColor>
#include <QFont>
#include <QTextBlock>
#include <algorithm>
#include <array>
#include <optional>
#include <vector>

namespace penta {
namespace {
using language::TokenKind;

#include "cpp_highlighting.inc"

QTextCharFormat cppTokenFormat(SyntaxStyle style) {
    QRgb colour = 0x202830;
    auto weight = QFont::Normal;
    switch (style) {
    case SyntaxStyle::Keyword:      colour = 0x203da2; weight = QFont::Bold; break;
    case SyntaxStyle::CppDirective: colour = 0x235d3a; weight = QFont::Bold; break;
    case SyntaxStyle::CppHeader:    colour = 0x276a3d; break;
    case SyntaxStyle::CppLibrary:   colour = 0x00705b; break;
    case SyntaxStyle::CppType:      colour = 0x62428d; weight = QFont::DemiBold; break;
    case SyntaxStyle::CppMacro:     colour = 0x873c70; weight = QFont::DemiBold; break;
    case SyntaxStyle::Number:       colour = 0x922c82; break;
    case SyntaxStyle::String:       colour = 0x3056af; break;
    case SyntaxStyle::Comment:      colour = 0x426f61; break;
    case SyntaxStyle::Operator:     colour = 0x9b382b; break;
    case SyntaxStyle::Basis:
    case SyntaxStyle::Builtin:
        return SyntaxHighlighter::formatForStyle(style);
    }
    QTextCharFormat format;
    format.setProperty(SyntaxHighlighter::styleProperty, static_cast<int>(style));
    format.setForeground(QColor::fromRgb(0xff000000u | colour));
    if (weight != QFont::Normal) format.setFontWeight(weight);
    return format;
}

// QSyntaxHighlighter reprocesses the following block when this state changes.
// Keep it compact and distinct from the worksheet's narrative marker.
constexpr int commentFlag = 1;
constexpr int classHeaderFlag = 2;
constexpr int memberStartFlag = 4;
constexpr int afterDotFlag = 8;
constexpr int namespaceMemberFlag = 16;
constexpr int depthShift = 5;
constexpr int maxClassDepth = 4095;

bool isWord(TokenKind kind) {
    return kind == TokenKind::Identifier || kind == TokenKind::Keyword ||
        kind == TokenKind::Builtin || kind == TokenKind::Basis;
}

std::string_view spelling(std::string_view source, const language::Token& token) {
    if (token.span.offset > source.size() || token.span.length > source.size() - token.span.offset) return {};
    return source.substr(token.span.offset, token.span.length);
}

bool memberModifier(std::string_view word) {
    constexpr std::array<std::string_view, 8> modifiers{
        "public", "protected", "private", "static", "abstract", "virtual", "override", "final"};
    return std::find(modifiers.begin(), modifiers.end(), word) != modifiers.end();
}

bool builtinNamespace(std::string_view name) {
    return name == "fs" || name == "text" || name == "regex" || name == "serialize";
}

class LineContext {
public:
    explicit LineContext(int previous) {
        if (previous < 0) return;
        classHeader_ = (previous & classHeaderFlag) != 0;
        memberStart_ = (previous & memberStartFlag) != 0;
        classDepth_ = previous >> depthShift;
        if (previous & afterDotFlag) previous_ = ".";
        namespaceMember_ = (previous & namespaceMemberFlag) != 0;
    }

    TokenKind classify(TokenKind lexical, std::string_view word, const language::Token* next,
                       std::string_view following, std::string_view afterFollowing) {
        if (lexical == TokenKind::Comment) return lexical;
        TokenKind kind = lexical;
        const bool namespaceReceiver = isWord(lexical) && previous_ != "." &&
            following == "." && builtinNamespace(word);
        if (isWord(lexical)) {
            if (previous_ == ".") {
                kind = namespaceMember_ && following == "(" ? TokenKind::Builtin : TokenKind::Identifier;
            } else if (namespaceReceiver) {
                kind = TokenKind::Builtin;
            } else if (previous_ == "import" && word == "extension") {
                kind = TokenKind::Keyword;
            } else if (!classDepth_ && !classHeader_ && statementStart_ &&
                       (word == "class" || word == "interface") && (!next || isWord(next->kind))) {
                classHeader_ = true;
                kind = TokenKind::Keyword;
            } else if (!classDepth_ && !classHeader_ && statementStart_ &&
                       (word == "abstract" || word == "final") && (following == "class" || !next)) {
                kind = TokenKind::Keyword;
            } else if ((classHeader_ && (word == "extends" || word == "implements")) ||
                       (classDepth_ == 1 && memberStart_ && (memberModifier(word) || word == "constructor")) ||
                       (classDepth_ && (word == "this" || (word == "super" &&
                           (following == "." || following == "(" || !next))))) {
                kind = TokenKind::Keyword;
            } else if ((statementStart_ && word == "try" && following == "{") ||
                       (word == "catch" && following == "(" && (afterFollowing == "error" || previous_ == "}")) ||
                       (statementStart_ && word == "throw" && next &&
                           (following == ";" || isWord(next->kind) || (following == "(" && afterFollowing == "error"))) ||
                       (classDepth_ == 1 && word == "operator" && next &&
                           next->kind == TokenKind::Operator && afterFollowing == "(")) {
                kind = TokenKind::Keyword;
            } else if ((word == "path" || word == "error") && next && isWord(next->kind)) {
                kind = TokenKind::Keyword;
            } else if (following == "=") {
                // Names in options(...) and real assignment targets retain
                // their identifier styling, even when spelled like a builtin.
                kind = TokenKind::Identifier;
            } else if (lexical == TokenKind::Identifier || lexical == TokenKind::Builtin) {
                const bool call = following == "(" || previous_ == "@" ||
                    (word == "lookfor" && next && next->kind == TokenKind::String);
                const bool type = next && (isWord(next->kind) || following == "<");
                if (call || type || word == "pi") {
                    const auto supplemental = language::supplementalSyntaxKind(word);
                    if (type && supplemental == TokenKind::Keyword) kind = supplemental;
                    else if (call && supplemental != TokenKind::Identifier) kind = TokenKind::Builtin;
                    else if (word == "pi") kind = supplemental;
                }
            }
        }
        advance(word, kind, namespaceReceiver);
        return kind;
    }

    int state(bool inBlockComment) const {
        return (classDepth_ << depthShift) | (classHeader_ ? classHeaderFlag : 0) |
            (memberStart_ ? memberStartFlag : 0) | (previous_ == "." ? afterDotFlag : 0) |
            (namespaceMember_ ? namespaceMemberFlag : 0) | (inBlockComment ? commentFlag : 0);
    }

private:
    void advance(std::string_view word, TokenKind kind, bool namespaceReceiver) {
        namespaceMember_ = word == "." && namespaceReceiver_;
        namespaceReceiver_ = namespaceReceiver;
        if (classHeader_) {
            if (word == "{") {
                classDepth_ = 1;
                memberStart_ = true;
                classHeader_ = false;
            } else if (word == ";" || word == "}") classHeader_ = false;
        } else if (classDepth_) {
            if (word == "{") classDepth_ = std::min(classDepth_ + 1, maxClassDepth);
            if (word == "}") --classDepth_;
            if (!classDepth_) memberStart_ = false;
            else if (classDepth_ == 1 && (word == "}" || word == ";")) memberStart_ = true;
            else if (kind != TokenKind::Keyword || !memberModifier(word)) memberStart_ = false;
        }
        statementStart_ = word == ";" || word == "{" || word == "}" ||
            (statementStart_ && kind == TokenKind::Keyword && (word == "abstract" || word == "final"));
        previous_ = word;
    }

    bool statementStart_ = true;
    bool classHeader_ = false;
    bool memberStart_ = false;
    bool namespaceReceiver_ = false;
    bool namespaceMember_ = false;
    int classDepth_ = 0;
    std::string_view previous_;
};

std::optional<SyntaxStyle> styleForKind(language::TokenKind kind) {
    using language::TokenKind;
    switch (kind) {
    case TokenKind::Keyword: return SyntaxStyle::Keyword;
    case TokenKind::Basis: return SyntaxStyle::Basis;
    case TokenKind::Builtin: return SyntaxStyle::Builtin;
    case TokenKind::Integer:
    case TokenKind::Real: return SyntaxStyle::Number;
    case TokenKind::String: return SyntaxStyle::String;
    case TokenKind::Comment: return SyntaxStyle::Comment;
    case TokenKind::Operator:
    case TokenKind::Punctuation: return SyntaxStyle::Operator;
    default: return std::nullopt;
    }
}

// A QString stores UTF-16; the language service deliberately reports UTF-8 byte
// offsets. Build this map once per block so emojis before later tokens do not
// shift their formatting. Interior UTF-8 byte offsets map to the scalar start.
std::vector<int> utf16Positions(const QByteArray& utf8) {
    std::vector<int> positions(static_cast<std::size_t>(utf8.size()) + 1);
    qsizetype byte = 0;
    int utf16 = 0;
    while (byte < utf8.size()) {
        const auto first = static_cast<unsigned char>(utf8.at(byte));
        int length = 1;
        if ((first & 0xe0u) == 0xc0u) length = 2;
        else if ((first & 0xf0u) == 0xe0u) length = 3;
        else if ((first & 0xf8u) == 0xf0u) length = 4;
        length = std::min(length, static_cast<int>(utf8.size() - byte));
        for (int index = 0; index < length; ++index)
            positions[static_cast<std::size_t>(byte + index)] = utf16;
        byte += length;
        utf16 += length == 4 ? 2 : 1;
        positions[static_cast<std::size_t>(byte)] = utf16;
    }
    return positions;
}
}

SyntaxHighlighter::SyntaxHighlighter(QObject* parent) : QSyntaxHighlighter(parent) {}

void SyntaxHighlighter::setCppMode(bool enabled) {
    if (cppMode_ == enabled) return;
    cppMode_ = enabled;
    rehighlight();
}

QTextCharFormat SyntaxHighlighter::formatForStyle(SyntaxStyle style) {
    QTextCharFormat format;
    format.setProperty(styleProperty, static_cast<int>(style));
    switch (style) {
    case SyntaxStyle::Keyword:
        format.setForeground(QColor(QStringLiteral("#0000cc")));
        format.setFontWeight(QFont::Bold);
        break;
    case SyntaxStyle::Basis:
        format.setForeground(QColor(QStringLiteral("#006080")));
        format.setFontWeight(QFont::DemiBold);
        break;
    case SyntaxStyle::Builtin:
        format.setForeground(QColor(QStringLiteral("#006666")));
        break;
    case SyntaxStyle::Number:
        format.setForeground(QColor(QStringLiteral("#7f007f")));
        break;
    case SyntaxStyle::String:
        format.setForeground(QColor(QStringLiteral("#9c2020")));
        break;
    case SyntaxStyle::Comment:
        format.setForeground(QColor(QStringLiteral("#008000")));
        break;
    case SyntaxStyle::Operator:
        format.setForeground(QColor(QStringLiteral("#404040")));
        break;
    case SyntaxStyle::CppDirective:
    case SyntaxStyle::CppHeader:
    case SyntaxStyle::CppLibrary:
    case SyntaxStyle::CppType:
    case SyntaxStyle::CppMacro:
        return cppTokenFormat(style);
    }
    return format;
}

std::vector<SyntaxSpan> SyntaxHighlighter::formatsForLine(const QString& text, SyntaxHighlightState& state,
                                                         qsizetype maximumStyledBytes) {
    const QByteArray utf8 = text.toUtf8();
    const std::string_view source(utf8.constData(), static_cast<std::size_t>(utf8.size()));
    const bool inBlockComment = state.blockState >= 0 && (state.blockState & commentFlag);
    const auto result = language::lexLine(source, {inBlockComment, 0});
    LineContext context(state.blockState);
    const auto positions = !maximumStyledBytes || utf8.size() <= maximumStyledBytes
        ? utf16Positions(utf8) : std::vector<int>{};
    std::vector<SyntaxSpan> spans;
    const auto& tokens = result.tokens;
    std::size_t next = 1;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const auto& token = tokens[i];
        const auto word = spelling(source, token);
        if (word.empty()) continue;
        next = std::max(next, i + 1);
        while (next < tokens.size() && tokens[next].kind == TokenKind::Comment) ++next;
        const auto* following = next < tokens.size() ? &tokens[next] : nullptr;
        std::string_view afterFollowing;
        if (following && (word == "catch" || word == "throw" || word == "operator")) {
            auto lookahead = next + 1;
            while (lookahead < tokens.size() && tokens[lookahead].kind == TokenKind::Comment) ++lookahead;
            if (lookahead < tokens.size()) afterFollowing = spelling(source, tokens[lookahead]);
        }
        const auto style = styleForKind(context.classify(token.kind, word, following,
            following ? spelling(source, *following) : std::string_view{}, afterFollowing));
        if (!style || positions.empty()) continue;
        const int start = positions[token.span.offset];
        const int end = positions[token.span.offset + token.span.length];
        if (end > start) spans.push_back({start, end - start, formatForStyle(*style)});
    }
    state.blockState = context.state(result.state.inBlockComment);
    return spans;
}

void SyntaxHighlighter::highlightBlock(const QString& text) {
    const auto* oldData = dynamic_cast<const CppBlockData*>(currentBlock().userData());
    if (cppMode_) {
        const auto* previous = dynamic_cast<const CppBlockData*>(currentBlock().previous().userData());
        CppContext context = previous ? previous->context : CppContext{};
        highlightCpp(text, context, [this](qsizetype start, qsizetype end, SyntaxStyle style) {
            if (end > start)
                setFormat(static_cast<int>(start), static_cast<int>(end - start), cppTokenFormat(style));
        });
        int state = static_cast<int>(context.mode) * 2;
        if (context.mode != CppContext::Code) {
            // Qt only propagates a changed numeric state to the next block.
            // Toggle its low bit when the raw delimiter or escape carry changes.
            const auto changed = !oldData || oldData->context.mode != context.mode ||
                oldData->context.rawTerminator != context.rawTerminator ||
                oldData->context.escaped != context.escaped;
            state += changed ? ((currentBlockState() & 1) ^ 1) : (currentBlockState() & 1);
            setCurrentBlockUserData(new CppBlockData(std::move(context)));
        } else if (oldData) {
            setCurrentBlockUserData(nullptr);
        }
        setCurrentBlockState(state);
        return;
    }
    if (oldData) setCurrentBlockUserData(nullptr);
    SyntaxHighlightState state{previousBlockState()};
    const auto spans = formatsForLine(text, state);
    setCurrentBlockState(state.blockState);
    for (const auto& span : spans) setFormat(span.offset, span.length, span.format);
}

} // namespace penta
