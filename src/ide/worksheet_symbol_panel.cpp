#include "worksheet_symbol_panel.hpp"
#include "compact_scrollbar.hpp"

#include <QCoreApplication>
#include <QGridLayout>
#include <QLabel>
#include <QPainter>
#include <QPalette>
#include <QPolygonF>
#include <QScrollArea>
#include <QStyle>
#include <QSignalBlocker>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <span>
#include <utility>

namespace penta {
namespace {

struct Symbol {
    const char* id;
    const char* face;
    const char* name;
    const char* input;
    bool isTemplate = false;
};

constexpr Symbol expressions[] = {
    {"sum", "+", "Addition sign", "+"},
    {"difference", "−", "Minus sign", "−"},
    {"product", "·", "Ordered multiplication sign", "·"},
    {"fraction", "□⁄□", "Fraction", "fraction", true},
    {"power", "□ⁿ", "Power", "power", true},
    {"root", "√", "Square root", "root", true},
    {"group", "(□)", "Parenthesized group", "group", true},
    {"equals", "=", "Equation", "equals", true},
    {"decimal", ".", "Decimal point", "."},
    {"open_paren", "(", "Left parenthesis", "("},
    {"close_paren", ")", "Right parenthesis", ")"},
    {"less_equal", "≤", "Numeric less than or equal", "≤"},
    {"greater_equal", "≥", "Numeric greater than or equal", "≥"},
    {"not_equal", "≠", "Numeric not equal", "≠"},
    {"less", "<", "Numeric less than", "<"},
    {"greater", ">", "Numeric greater than", ">"},
};

constexpr Symbol letterVariables[] = {
    {"x", "x", "x", "x"},
    {"y", "y", "y", "y"},
    {"z", "z", "z", "z"},
    {"t", "t", "t", "t"},
    {"a", "a", "a", "a"},
    {"b", "b", "b", "b"},
    {"c", "c", "c", "c"},
    {"n", "n", "n", "n"},
    {"p", "p", "p", "p"},
    {"q", "q", "q", "q"},
    {"r", "r", "r", "r"},
    {"s", "s", "s", "s"},
    {"pi_constant", "π", "Exact constant pi", "pi"},
};

constexpr Symbol lowercaseGreek[] = {
    {"alpha", "α", "Alpha", "α"}, {"beta", "β", "Beta", "β"},
    {"gamma", "γ", "Gamma", "γ"}, {"delta", "δ", "Delta", "δ"},
    {"epsilon", "ε", "Epsilon", "ε"}, {"zeta", "ζ", "Zeta", "ζ"},
    {"eta", "η", "Eta", "η"}, {"theta", "θ", "Theta", "θ"},
    {"iota", "ι", "Iota", "ι"}, {"kappa", "κ", "Kappa", "κ"},
    {"lambda", "λ", "Lambda", "λ"}, {"mu", "μ", "Mu", "μ"},
    {"nu", "ν", "Nu", "ν"}, {"xi", "ξ", "Xi", "ξ"},
    {"omicron", "ο", "Omicron", "ο"}, {"pi", "π", "Pi", "π"},
    {"rho", "ρ", "Rho", "ρ"}, {"sigma", "σ", "Sigma", "σ"},
    {"tau", "τ", "Tau", "τ"}, {"upsilon", "υ", "Upsilon", "υ"},
    {"phi", "φ", "Phi", "φ"}, {"chi", "χ", "Chi", "χ"},
    {"psi", "ψ", "Psi", "ψ"}, {"omega", "ω", "Omega", "ω"},
};

constexpr Symbol uppercaseGreek[] = {
    {"capital_gamma", "Γ", "Capital gamma", "Γ"},
    {"capital_delta", "Δ", "Capital delta", "Δ"},
    {"capital_theta", "Θ", "Capital theta", "Θ"},
    {"capital_lambda", "Λ", "Capital lambda", "Λ"},
    {"capital_xi", "Ξ", "Capital xi", "Ξ"},
    {"capital_pi", "Π", "Capital pi", "Π"},
    {"capital_sigma", "Σ", "Capital sigma", "Σ"},
    {"capital_phi", "Φ", "Capital phi", "Φ"},
    {"capital_psi", "Ψ", "Capital psi", "Ψ"},
    {"capital_omega", "Ω", "Capital omega", "Ω"},
};

constexpr Symbol calculus[] = {
    {"diff", "d/dx", "Differentiate", "diff", true},
    {"subs", "x↦a", "Substitute", "subs", true},
    {"simplify", "f(x)", "Simplify", "simplify", true},
    {"evalf", "evalf", "Evaluate numerically", "evalf", true},
    {"components", "pᵢ", "Extract components", "components", true},
    {"ode", "ODE", "Component ODE", "ode", true},
    {"ode_jacobian", "Jₒ", "ODE Jacobian", "ode-jacobian", true},
    {"jacobian", "J", "Jacobian of a model", "jacobian", true},
    {"plot", "Plot", "Plot a real expression", "plot", true},
};

constexpr Symbol matrices[] = {
    {"matrix", "[□]₂", "2 by 2 matrix", "matrix", true},
    {"column", "[□]₃", "3 by 1 column vector", "column", true},
    {"column5", "5×1", "5 by 1 column vector", "grid-5x1", true},
    {"matrix5", "5×5", "5 by 5 matrix", "grid-5x5", true},
};

constexpr Symbol algebras[] = {
    {"real", "ℝ", "Real symbol declaration", "real", true},
    {"complex", "ℂ", "Complex symbol declaration", "complex", true},
    {"pentarnion", "Aγ", "Select A gamma and declare a Pentarnion", "pentarnion", true},
    {"pentarnion_active", "p∈Aγ", "Declare in the selected A gamma", "pentarnion-active", true},
    {"builtin", "A", "Declare an element of a built-in algebra", "builtin", true},
    {"imported", "A↥", "Declare an element of an imported algebra", "imported", true},
    {"basis_i", "i", "Basis i", "i"},
    {"basis_j", "j", "Basis j", "j"},
    {"basis_k", "k", "Basis k", "k"},
    {"basis_ell", "ℓ", "Basis ell", "ell"},
};

constexpr Symbol trigonometry[] = {
    {"sin", "sin", "Sine", "sin", true},
    {"cos", "cos", "Cosine", "cos", true},
    {"tan", "tan", "Tangent", "tan", true},
    {"cot", "cot", "Cotangent", "cot", true},
    {"sec", "sec", "Secant", "sec", true},
    {"csc", "csc", "Cosecant", "csc", true},
    {"asin", "asin", "Inverse sine", "asin", true},
    {"acos", "acos", "Inverse cosine", "acos", true},
    {"atan", "atan", "Inverse tangent", "atan", true},
    {"acot", "acot", "Inverse cotangent", "acot", true},
    {"asec", "asec", "Inverse secant", "asec", true},
    {"acsc", "acsc", "Inverse cosecant", "acsc", true},
    {"atan2", "atan2", "Quadrant-aware tangent angle from y and x", "atan2", true},
};

constexpr Symbol hyperbolic[] = {
    {"sinh", "sinh", "Hyperbolic sine", "sinh", true},
    {"cosh", "cosh", "Hyperbolic cosine", "cosh", true},
    {"tanh", "tanh", "Hyperbolic tangent", "tanh", true},
    {"coth", "coth", "Hyperbolic cotangent", "coth", true},
    {"sech", "sech", "Hyperbolic secant", "sech", true},
    {"csch", "csch", "Hyperbolic cosecant", "csch", true},
    {"asinh", "asinh", "Inverse hyperbolic sine", "asinh", true},
    {"acosh", "acosh", "Inverse hyperbolic cosine", "acosh", true},
    {"atanh", "atanh", "Inverse hyperbolic tangent", "atanh", true},
    {"acoth", "acoth", "Inverse hyperbolic cotangent", "acoth", true},
    {"asech", "asech", "Inverse hyperbolic secant", "asech", true},
    {"acsch", "acsch", "Inverse hyperbolic cosecant", "acsch", true},
};

constexpr Symbol logarithms[] = {
    {"root_logarithms", "√", "Square root", "root", true},
    {"cbrt", "∛", "Cube root", "cbrt", true},
    {"exp", "exp", "Exponential", "exp", true},
    {"expm1", "expm1", "Exponential minus one", "expm1", true},
    {"log", "ln", "Natural logarithm", "log", true},
    {"log10", "log₁₀", "Base ten logarithm", "log10", true},
    {"log2", "log₂", "Base two logarithm", "log2", true},
    {"log1p", "log1p", "Natural logarithm of one plus the argument", "log1p", true},
};

constexpr Symbol scalar[] = {
    {"abs", "|x|", "Absolute value", "abs", true},
    {"sign", "sign", "Sign", "sign", true},
    {"floor", "⌊x⌋", "Floor", "floor", true},
    {"ceil", "⌈x⌉", "Ceiling", "ceil", true},
    {"round", "round", "Round to nearest integer", "round", true},
    {"fix", "fix", "Round towards zero", "fix", true},
    {"erf", "erf", "Error function", "erf", true},
    {"erfc", "erfc", "Complementary error function", "erfc", true},
    {"hypot", "hypot", "Hypotenuse from two arguments", "hypot", true},
    {"conj", "conj", "Complex conjugate", "conj", true},
    {"arg", "arg", "Complex argument", "arg", true},
    {"realpart", "Re", "Real part", "realpart", true},
    {"imagpart", "Im", "Imaginary part", "imagpart", true},
};

struct Category {
    const char* id;
    const char* name;
    std::span<const Symbol> entries;
    QRgb accent;
    int columns = 4;
};

constexpr Category categories[] = {
    {"expressions", "Expressions", expressions, qRgb(53, 112, 150)},
    {"variables", "Variables and constants", letterVariables, qRgb(71, 105, 122)},
    {"trigonometry", "Trigonometry", trigonometry, qRgb(26, 124, 114), 3},
    {"hyperbolic", "Hyperbolic functions", hyperbolic, qRgb(66, 125, 86), 3},
    {"logarithms", "Exponents, logs and roots", logarithms, qRgb(156, 100, 41), 3},
    {"scalar", "Scalar functions", scalar, qRgb(142, 93, 58), 3},
    {"greekLower", "Greek lowercase", lowercaseGreek, qRgb(111, 90, 159)},
    {"greekUpper", "Greek uppercase", uppercaseGreek, qRgb(133, 93, 147)},
    {"calculus", "Calculus and actions", calculus, qRgb(69, 103, 162)},
    {"matrices", "Matrices and vectors", matrices, qRgb(35, 116, 139)},
    {"algebras", "Algebras", algebras, qRgb(146, 83, 111)},
};

QString translated(const char* text) {
    return QCoreApplication::translate("WorksheetSymbolPanel", text);
}

QColor tint(const QColor& base, const QColor& accent, qreal amount) {
    const auto mix = [amount](int first, int second) {
        return qRound(first + (second - first) * amount);
    };
    return {mix(base.red(), accent.red()), mix(base.green(), accent.green()), mix(base.blue(), accent.blue())};
}

const QColor sidebarAccent(66, 104, 131);

class PaletteButton final : public QToolButton {
public:
    enum class Kind { Section, Symbol };

    PaletteButton(Kind kind, QRgb accent, QWidget* parent)
        : QToolButton(parent), m_kind(kind), m_accent(QColor::fromRgb(accent)) {
        setFocusPolicy(Qt::TabFocus);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setToolButtonStyle(Qt::ToolButtonTextOnly);
        setAutoRaise(true);
        setAttribute(Qt::WA_Hover);
        setCursor(Qt::PointingHandCursor);
    }

    QSize sizeHint() const override {
        if (m_kind == Kind::Section)
            return {fontMetrics().horizontalAdvance(text()) + 30, fontMetrics().height() + 11};
        return QToolButton::sizeHint().expandedTo(QSize(28, 27));
    }

    QSize minimumSizeHint() const override {
        if (m_kind == Kind::Section) return {0, sizeHint().height()};
        return sizeHint();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        const auto colors = palette();
        const auto base = colors.color(QPalette::Base);
        const auto textColor = colors.color(QPalette::ButtonText);
        const bool section = m_kind == Kind::Section;
        qreal emphasis = section ? 0.09 : 0.035;
        if (isDown()) emphasis = 0.23;
        else if (underMouse()) emphasis = 0.18;
        else if (isChecked()) emphasis = 0.15;
        const auto background = tint(base, m_accent, emphasis);
        const auto ink = tint(textColor, m_accent, base.lightness() < 128 ? 0.22 : 0.44);
        const auto border = hasFocus() ? colors.color(QPalette::Highlight)
                                      : tint(background, m_accent, section ? 0.20 : 0.12);

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(border, hasFocus() ? 1.5 : 1));
        painter.setBrush(background);
        painter.drawRoundedRect(QRectF(rect()).adjusted(0.75, 0.75, -0.75, -0.75), 4, 4);
        painter.setPen(ink);
        if (!section) {
            painter.drawText(rect(), Qt::AlignCenter, text());
            return;
        }

        const bool rightToLeft = layoutDirection() == Qt::RightToLeft;
        const auto label = QStyle::visualRect(layoutDirection(), rect(), rect().adjusted(23, 0, -7, 0));
        painter.drawText(label, Qt::AlignVCenter | (rightToLeft ? Qt::AlignRight : Qt::AlignLeft),
                         fontMetrics().elidedText(text(), Qt::ElideRight, label.width()));

        const qreal x = rightToLeft ? width() - 12.0 : 12.0;
        const qreal y = height() / 2.0;
        const qreal direction = rightToLeft ? -1.0 : 1.0;
        painter.setPen(QPen(ink, 1.35, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        const QPolygonF points = isChecked()
            ? QPolygonF{{x - 3.0, y - 1.5}, {x, y + 1.5}, {x + 3.0, y - 1.5}}
            : QPolygonF{{x - direction * 1.5, y - 3.0}, {x + direction * 1.5, y}, {x - direction * 1.5, y + 3.0}};
        painter.drawPolyline(points);
    }

private:
    Kind m_kind;
    QColor m_accent;
};

QWidget* symbolPage(const Category& category, const WorksheetSymbolPanel::Insert& insertLiteral,
                    const WorksheetSymbolPanel::Insert& insertTemplate, QWidget* parent) {
    auto* page = new QWidget(parent);
    auto* grid = new QGridLayout(page);
    grid->setContentsMargins(2, 2, 2, 5);
    grid->setHorizontalSpacing(3);
    grid->setVerticalSpacing(3);
    const int columns = category.columns;
    int index = 0;
    const auto makeButton = [&](const Symbol& symbol) {
        auto* button = new PaletteButton(PaletteButton::Kind::Symbol, category.accent, page);
        button->setObjectName(QStringLiteral("worksheetMathSymbol_") + QString::fromLatin1(symbol.id));
        button->setText(QString::fromUtf8(symbol.face));
        button->setAccessibleName(translated(symbol.name));
        button->setToolTip(translated(symbol.name));
        auto font = button->font();
        if (font.pointSizeF() > 0.0) font.setPointSizeF(std::max(11.0, font.pointSizeF() + 1.0));
        button->setFont(font);
        const auto insert = symbol.isTemplate ? insertTemplate : insertLiteral;
        const auto input = QString::fromUtf8(symbol.input);
        QObject::connect(button, &QToolButton::clicked, button, [insert, input] {
            if (insert) insert(input);
        });
        return button;
    };
    for (const auto& symbol : category.entries) {
        grid->addWidget(makeButton(symbol), index / columns, index % columns);
        ++index;
    }
    for (int column = 0; column < columns; ++column) grid->setColumnStretch(column, 1);
    return page;
}

} // namespace

WorksheetSymbolPanel::WorksheetSymbolPanel(Insert insertLiteral, Insert insertTemplate, QWidget* parent)
    : QWidget(parent) {
    setObjectName(QStringLiteral("worksheetSymbolPanel"));
    setAccessibleName(translated("Math Symbols"));
    setMinimumWidth(200);
    setMaximumWidth(270);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(9, 9, 10, 8);
    layout->setSpacing(7);

    auto* title = new QLabel(translated("Math Symbols"), this);
    auto titleFont = title->font();
    titleFont.setBold(true);
    title->setFont(titleFont);
    layout->addWidget(title);

    auto* scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("worksheetSymbolScrollArea"));
    setCompactScrollBars(*scroll);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->viewport()->setAutoFillBackground(false);
    scroll->setFocusPolicy(Qt::NoFocus);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    layout->addWidget(scroll, 1);

    auto* contents = new QWidget(scroll);
    auto* sections = new QVBoxLayout(contents);
    sections->setSizeConstraint(QLayout::SetMinimumSize);
    sections->setContentsMargins(0, 0, 1, 1);
    sections->setSpacing(3);
    for (const auto& category : categories) {
        auto* header = new PaletteButton(PaletteButton::Kind::Section, category.accent, contents);
        const auto id = QString::fromLatin1(category.id);
        header->setObjectName(QStringLiteral("worksheetSymbolSection_") + id);
        m_sectionHeaders.emplace_back(id,header);
        header->setText(translated(category.name));
        header->setToolTip(header->text());
        header->setCheckable(true);
        auto* page = symbolPage(category, insertLiteral, insertTemplate, contents);
        sections->addWidget(header);
        sections->addWidget(page);
        header->setChecked(&category == std::begin(categories));
        page->setVisible(header->isChecked());
        connect(header, &QToolButton::toggled, this, [this,page](bool expanded) {
            page->setVisible(expanded);
            emit expansionChanged();
        });
    }
    sections->addStretch();
    scroll->setWidget(contents);
    contents->setAutoFillBackground(false);
}

QStringList WorksheetSymbolPanel::expandedSections() const {
    QStringList expanded;
    for(const auto& [id,header]:m_sectionHeaders)
        if(header->isChecked())expanded.append(id);
    return expanded;
}

void WorksheetSymbolPanel::setExpandedSections(const QStringList& sections) {
    const QSignalBlocker restoring(this);
    for(const auto& [id,header]:m_sectionHeaders)
        header->setChecked(sections.contains(id));
}

void WorksheetSymbolPanel::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    const auto base = palette().color(QPalette::Base);
    const auto surface = tint(base, sidebarAccent, 0.065);
    painter.fillRect(rect(), surface);
    painter.fillRect(width() - 1, 0, 1, height(), tint(surface, sidebarAccent, 0.17));
}

} // namespace penta
