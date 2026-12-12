#pragma once

#include <QSyntaxHighlighter>
#include <QTextCharFormat>

#include <vector>

namespace penta {

enum class SyntaxStyle {
    Keyword = 1,
    Basis,
    Builtin,
    Number,
    String,
    Comment,
    Operator,
    CppDirective,
    CppHeader,
    CppLibrary,
    CppType,
    CppMacro
};

struct SyntaxSpan {
    int offset;
    int length;
    QTextCharFormat format;
};

struct SyntaxHighlightState {
    int blockState = 0;
};

// Uses lexer tokens and lightweight presentation context. Highlighting neither
// reserves a source identifier nor executes code.
class SyntaxHighlighter final : public QSyntaxHighlighter {
    Q_OBJECT
public:
    explicit SyntaxHighlighter(QObject* parent = nullptr);
    void setCppMode(bool enabled);
    bool isCppMode() const noexcept { return cppMode_; }
    static constexpr int styleProperty = QTextFormat::UserProperty + 101;
    static QTextCharFormat formatForStyle(SyntaxStyle style);
    static std::vector<SyntaxSpan> formatsForLine(const QString& text, SyntaxHighlightState& state,
                                                   qsizetype maximumStyledBytes = 0);

protected:
    void highlightBlock(const QString& text) override;

private:
    bool cppMode_ = false;
};

} // namespace penta
