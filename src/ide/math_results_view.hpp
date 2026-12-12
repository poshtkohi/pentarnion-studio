#pragma once

#include "runtime/interpreter.hpp"
#include <QWidget>

#include <functional>
#include <vector>

class QColor;
class QFont;
class QImage;
class QLabel;
class QPlainTextEdit;
class QTreeWidget;
class QTreeWidgetItem;
class QPushButton;
class QVBoxLayout;

namespace penta {

// Typeset the mathematical portion of an output event using worksheet notation.
QImage renderMathematicalResult(const QString& latex, const QFont& font, const QColor& color);

class MathResultsView final : public QWidget {
public:
    explicit MathResultsView(QWidget* parent = nullptr, bool inlinePresentation = false);
    ~MathResultsView() override;
    void append(const std::vector<runtime::OutputEvent>& outputs,
                std::function<void(language::SourceSpan)> navigate = {});
    void visitOutputs(const std::function<void(const runtime::OutputEvent&)>& visitor) const;
    using ExplainResultAction = std::function<void(const QString& text, const QString& latex, language::SourceSpan)>;
    void setExplainResultAction(ExplainResultAction action);
    using NumericApproximationAction = std::function<void(std::size_t)>;
    void setNumericApproximationAction(NumericApproximationAction action);
    void clear();
    int heightForWidth(int width) const override;

private:
    struct Entry {
        runtime::OutputEvent event;
        std::function<void(language::SourceSpan)> navigate;
    };
    const Entry* entry(QTreeWidgetItem*) const;
    void showSelection();
    void showNextPage();
    void addInlineResult(std::size_t index);
    void addInlineApproximation(QWidget* result, const runtime::OutputEvent& output);
    void setInlineActions(QWidget* widget, QWidget* result, std::size_t index, int view = -1);
    void copy(int field) const;
    QTreeWidget* m_list = nullptr;
    QLabel* m_math = nullptr;
    QPlainTextEdit* m_plain = nullptr;
    QPushButton* m_more = nullptr;
    QVBoxLayout* m_inlineLayout = nullptr;
    std::size_t m_visible = 0;
    std::vector<Entry> m_entries;
    ExplainResultAction m_explainResult;
    NumericApproximationAction m_numericApproximationAction;
};

}
