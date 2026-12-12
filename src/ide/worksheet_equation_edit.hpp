#pragma once

#include "worksheet_format.hpp"

#include <QWidget>

#include <memory>

class QImage;

namespace penta {

QImage renderWorksheetMathInput(const worksheet::MathNode& input, QFont font, int pixelScale);

class WorksheetEquationEdit final : public QWidget {
    Q_OBJECT
public:
    explicit WorksheetEquationEdit(worksheet::MathNode input, QWidget* parent = nullptr);
    ~WorksheetEquationEdit() override;

    const worksheet::MathNode& input() const;
    void restore(worksheet::MathNode input);

    // Insert a structural template at the caret, or act on the whole equation.
    // The shell carries default children supplied by the worksheet palette.
    bool insertTemplate(worksheet::MathNode shell);
    bool wrapEquation(worksheet::MathNode shell);
    bool insertSymbol(const QString& symbol);
    QString selectedText() const;
    bool hasSelection() const;
    void copySelection();
    void cutSelection();
    void paste();
    void selectAll();
    QString helpToken() const;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void edited();
    void activated();
    void selectionChanged();
    void evaluationRequested();
    void undoRequested();
    void redoRequested();

protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void inputMethodEvent(QInputMethodEvent* event) override;
    QVariant inputMethodQuery(Qt::InputMethodQuery query) const override;

private:
    class State;
    std::unique_ptr<State> m_state;
    bool replaceSelection(const QString& text);
    void erase(bool backwards);
    bool requestCodeLineBreak();
    void refresh();
    void notifySelection(bool entering = false);
};

} // namespace penta
