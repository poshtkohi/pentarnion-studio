#include "worksheet_math_input.hpp"
#include "compact_scrollbar.hpp"

#include "worksheet_equation_edit.hpp"
#include "worksheet_math_grid.hpp"

#include <QApplication>
#include <QClipboard>
#include <QMenu>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>
#include <string_view>

namespace penta {
namespace {
using worksheet::MathNode;

MathNode leaf(std::string text = {}) { return {"value", std::move(text), {}}; }

bool oneOf(std::string_view kind, std::initializer_list<std::string_view> names) {
    return std::find(names.begin(), names.end(), kind) != names.end();
}

MathNode templateNode(std::string kind) {
    MathNode item{std::move(kind), {}, {leaf()}};
    const auto& k = item.kind;
    if (const auto shape = worksheet::mathGridShape(k)) {
        item.children.resize(shape->rows * shape->columns);
        return item;
    }
    if (const auto arity = worksheet::mathFunctionArity(k)) {
        item.children.resize(arity);
        return item;
    }
    if (oneOf(k, {"root", "group", "simplify", "components", "jacobian", "real", "complex",
                  "pentarnion-active"})) return item;
    item.children.push_back(leaf(k == "pentarnion" ? "1" : ""));
    if (oneOf(k, {"subs", "plot", "ode", "ode-jacobian", "builtin", "imported"}))
        item.children.push_back(leaf(k == "plot" ? "-5" : k == "builtin" ? "quaternion" : ""));
    if (k == "plot") item.children.push_back(leaf("5"));
    if (k == "builtin" || k == "imported") item.children[1].text = "A";
    return item;
}
} // namespace

WorksheetMathInput::WorksheetMathInput(MathNode input, ApplyEdit edit, Action run, Action focus,
                                       Action undo, Action redo, QWidget* parent)
    : QWidget(parent), m_equation(new WorksheetEquationEdit(std::move(input))),
      m_scroller(new QScrollArea(this)) {
    setObjectName(QStringLiteral("worksheetMathInput"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    m_scroller->setFrameShape(QFrame::NoFrame);
    m_scroller->setFocusPolicy(Qt::NoFocus);
    m_scroller->setWidgetResizable(true);
    m_scroller->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setCompactScrollBars(*m_scroller);
    m_scroller->setWidget(m_equation);
    m_scroller->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; }"));
    layout->addWidget(m_scroller);
    setFocusProxy(m_equation);

    connect(m_equation, &WorksheetEquationEdit::edited, this, [this, edit = std::move(edit)] {
        edit(m_equation->input());
        m_scroller->updateGeometry();
        updateGeometry();
    });
    connect(m_equation, &WorksheetEquationEdit::evaluationRequested, this, std::move(run));
    connect(m_equation, &WorksheetEquationEdit::activated, this, std::move(focus));
    connect(m_equation, &WorksheetEquationEdit::undoRequested, this, std::move(undo));
    connect(m_equation, &WorksheetEquationEdit::redoRequested, this, std::move(redo));
}

void WorksheetMathInput::setEditorFont(const QFont& chosen) {
    setFont(chosen);
    m_equation->setFont(chosen);
}

void WorksheetMathInput::observeWheel(QObject* receiver) {
    installEventFilter(receiver);
    m_scroller->viewport()->installEventFilter(receiver);
    m_equation->installEventFilter(receiver);
}

void WorksheetMathInput::restore(MathNode input) {
    if (input == m_equation->input()) return;
    m_equation->restore(std::move(input));
    updateGeometry();
}

int WorksheetMathInput::preferredHeight(int width) const {
    const auto preferred = m_equation->sizeHint();
    const int scrollbar = width < m_equation->minimumSizeHint().width()
        ? compactScrollBarExtent : 0;
    return preferred.height() + scrollbar;
}

bool WorksheetMathInput::insertTemplate(const QString& name) {
    const auto kind = name.toStdString();
    auto node = templateNode(kind);
    const bool declaration = oneOf(kind, {"real", "complex", "pentarnion", "pentarnion-active", "builtin", "imported"});
    const bool whole = oneOf(kind, {"simplify", "diff", "subs", "components", "ode", "ode-jacobian", "jacobian", "plot"});
    focusEquation();
    return whole || declaration ? m_equation->wrapEquation(std::move(node))
                                : m_equation->insertTemplate(std::move(node));
}

bool WorksheetMathInput::insertSymbol(const QString& symbol) {
    focusEquation();
    return m_equation->insertSymbol(symbol);
}

QString WorksheetMathInput::selectedText() const { return m_equation->selectedText(); }
QString WorksheetMathInput::helpToken() const { return m_equation->helpToken(); }
void WorksheetMathInput::focusEquation() { m_equation->setFocus(Qt::OtherFocusReason); }

} // namespace penta
