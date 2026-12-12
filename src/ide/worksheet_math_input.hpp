#pragma once

#include "worksheet_format.hpp"

#include <QWidget>

#include <functional>

class QScrollArea;

namespace penta {

class WorksheetEquationEdit;

class WorksheetMathInput final : public QWidget {
public:
    using ApplyEdit = std::function<void(const worksheet::MathNode&)>;
    using Action = std::function<void()>;

    WorksheetMathInput(worksheet::MathNode input, ApplyEdit edit, Action run, Action focus,
                       Action undo, Action redo, QWidget* parent);

    void restore(worksheet::MathNode input);
    bool insertTemplate(const QString& name);
    bool insertSymbol(const QString& symbol);
    QString selectedText() const;
    WorksheetEquationEdit* equationEditor() const { return m_equation; }
    QString helpToken() const;
    int preferredHeight(int width) const;
    void focusEquation();
    void setEditorFont(const QFont&);
    void observeWheel(QObject* receiver);

private:
    WorksheetEquationEdit* m_equation;
    QScrollArea* m_scroller;
};

} // namespace penta
