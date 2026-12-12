#include "worksheet_equation_edit.hpp"
#include "syntax_highlighter.hpp"
#include "worksheet_math_grid.hpp"
#include "language/lexer.hpp"

#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QFontMetricsF>
#include <QImage>
#include <QInputMethod>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QTextBoundaryFinder>
#include <QToolTip>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <exception>
#include <iterator>
#include <limits>
#include <span>
#include <utility>

namespace penta {
namespace {
using Node = worksheet::MathNode;
using Path = std::vector<std::size_t>;
constexpr qreal leftInset = 9.0;
constexpr qreal topInset = 6.0;
constexpr auto equationMime = "application/x-pentarnion-worksheet-equation";

bool primaryExpression(const Node& node) {
    static constexpr std::string_view operations[]{
        "real", "complex", "pentarnion", "pentarnion-active", "builtin", "imported", "plot", "code-lines"};
    return std::find(std::begin(operations), std::end(operations), node.kind) == std::end(operations);
}

Node value(const QString& text = {}) {
    return {"value", text.toUtf8().toStdString(), {}};
}

Node* locate(Node& tree, const Path& path) {
    auto* result = &tree;
    for (const auto i : path) {
        if (i >= result->children.size()) return nullptr;
        result = &result->children[i];
    }
    return result;
}

Path descend(Path path, std::size_t child) {
    path.push_back(child);
    return path;
}

struct Position {
    Path path;
    qsizetype offset = 0;
    // Root expressions saved in the earlier format also have a virtual start
    // and end, so they can be extended without rewriting the document first.
    int edge = 0;
    bool operator==(const Position&) const = default;
};

struct Glyph {
    QPointF baseline;
    QString text;
    QFont font;
    QColor color{};
};

struct Rule {
    QPainterPath path;
    qreal weight = 1.05;
};

struct Site {
    Position position;
    QString text;
    QVector<qreal> advances;
    QRectF field;
    bool silent = false;
};

struct Structure {
    Path path;
    QRectF bounds;
};

struct Box {
    qreal width = 0;
    qreal above = 0;
    qreal below = 0;
    QVector<Glyph> glyphs;
    QVector<Rule> rules;
    QVector<Site> sites;
    QVector<Structure> structures;
};

void add(Box& target, Box box, qreal x, qreal y) {
    target.width = std::max(target.width, x + box.width);
    target.above = std::max(target.above, box.above - y);
    target.below = std::max(target.below, box.below + y);
    for (auto& glyph : box.glyphs) {
        glyph.baseline += QPointF(x, y);
        target.glyphs.push_back(std::move(glyph));
    }
    for (auto& rule : box.rules) {
        rule.path.translate(x, y);
        target.rules.push_back(std::move(rule));
    }
    for (auto& site : box.sites) {
        site.field.translate(x, y);
        target.sites.push_back(std::move(site));
    }
    for (auto& item : box.structures) {
        item.bounds.translate(x, y);
        target.structures.push_back(std::move(item));
    }
}

void along(Box& target, Box box, qreal gap = 0) {
    add(target, std::move(box), target.width + gap, 0);
}

Box glyph(const QString& text, const QFont& font) {
    QFontMetricsF metrics(font);
    Box box;
    box.width = metrics.horizontalAdvance(text);
    box.above = metrics.ascent();
    box.below = metrics.descent();
    box.glyphs.push_back({QPointF(), text, font});
    return box;
}

bool binary(const Node& node) {
    return node.kind == "sum" || node.kind == "difference" ||
        node.kind == "product" || node.kind == "equals";
}

// Text entered into one editable slot can itself contain an expression.
// Keep atomic names and literals compact. In grouping-sensitive slots,
// conservatively fence other text unless a single matched pair already
// encloses the entire expression. These drawn fences never change source.
bool enclosedOperand(QStringView text) {
    if (text.isEmpty() || (text.front() != QLatin1Char('(') && text.front() != QLatin1Char('[')))
        return false;
    QVector<QChar> closing;
    bool quoted = false, escaped = false;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const auto character = text[i];
        if (quoted) {
            if (escaped) escaped = false;
            else if (character == QLatin1Char('\\')) escaped = true;
            else if (character == QLatin1Char('"')) quoted = false;
            continue;
        }
        if (character == QLatin1Char('"')) quoted = true;
        else if (character == QLatin1Char('(')) closing.push_back(QLatin1Char(')'));
        else if (character == QLatin1Char('[')) closing.push_back(QLatin1Char(']'));
        else if (character == QLatin1Char(')') || character == QLatin1Char(']')) {
            if (closing.isEmpty() || closing.takeLast() != character) return false;
            if (closing.isEmpty()) return i + 1 == text.size();
        }
    }
    return false;
}

bool compoundOperand(const Node& operand) {
    if (operand.kind != "value")
        return binary(operand) || operand.kind == "sequence" || operand.kind == "power";
    static const QRegularExpression atom(QStringLiteral(
        R"(\A(?:[\p{L}_][\p{L}\p{M}\p{N}_]*|(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?)\z)"));
    const auto text = QString::fromStdString(operand.text).trimmed();
    return !text.isEmpty() && !atom.match(text).hasMatch() && !enclosedOperand(text);
}

QString visualText(QString text) {
    text.replace(QLatin1Char('-'), QChar(0x2212));
    text.replace(QLatin1Char('*'), QChar(0x00B7));
    return text;
}

bool isOperator(QChar character) {
    return QStringLiteral("+-*=<>−×·÷≤≥≠").contains(character);
}

bool isWord(QChar character) {
    return character.isLetterOrNumber() || character == QLatin1Char('_') ||
           character.category() == QChar::Mark_NonSpacing;
}

Box leaf(const Node& node, Path path, const QFont& font, bool silent = false, int edge = 0,
         SyntaxHighlightState* code = nullptr) {
    QFontMetricsF metrics(font);
    Box box;
    box.above = metrics.ascent();
    box.below = metrics.descent();
    auto text = QString::fromStdString(node.text);
    const auto spans = code ? SyntaxHighlighter::formatsForLine(text, *code) : std::vector<SyntaxSpan>{};
    auto span = spans.cbegin();
    QVector<qreal> advances(text.size() + 1, 0);
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, text);
    qreal x = 0;
    for (qsizetype start = 0, end = finder.toNextBoundary(); end > start; end = finder.toNextBoundary()) {
        const auto cluster = text.mid(start, end - start);
        while (span != spans.cend() && span->offset + span->length <= start) ++span;
        const auto* format = span != spans.cend() && span->offset <= start ? &span->format : nullptr;
        const auto shown = code ? cluster : visualText(cluster);
        const bool operation = !code && isOperator(cluster.front());
        const bool unaryMinus = (cluster == QStringLiteral("-") || cluster == QStringLiteral("−")) &&
            (start == 0 || QStringLiteral("(,[=:").contains(text[start - 1]) || isOperator(text[start - 1]));
        const double margin = operation && !unaryMinus ? metrics.height() * 0.1 : 0.0;
        QFont form = font;
        if (!code && cluster.front().isLetter() && (start == 0 || !isWord(text[start - 1])) &&
            (end == text.size() || !isWord(text[end])))
            form.setItalic(true);
        if (format && format->hasProperty(QTextFormat::FontWeight))
            form.setWeight(static_cast<QFont::Weight>(format->fontWeight()));
        const qreal advance = QFontMetricsF(form).horizontalAdvance(shown);
        for (auto i = start; i < end; ++i) advances[i] = x;
        box.glyphs.push_back({QPointF(x + margin, 0), shown, form,
                             format ? format->foreground().color() : QColor{}});
        x += advance + 2 * margin;
        advances[end] = x;
        start = end;
    }
    box.width = std::max(x, text.isEmpty() ? (silent ? 2.5 : 13.0) : 1.0);
    if (text.isEmpty() && !silent) advances.front() = 6.5;
    box.sites.push_back({{std::move(path), 0, edge}, std::move(text), std::move(advances),
                         QRectF(0, -box.above, box.width, box.above + box.below), silent});
    return box;
}

Box fenced(Box inner, bool bracket) {
    const qreal above = inner.above + 1;
    const qreal below = inner.below + 1;
    const qreal side = bracket ? 8.0 : 7.0;
    Box box;
    add(box, std::move(inner), side + 2, 0);
    box.width += side + 2;
    box.above = above;
    box.below = below;
    for (bool right : {false, true}) {
        const auto outside = right ? box.width - 1.0 : 1.0;
        const auto inside = outside + (right ? -side : side);
        QPainterPath path;
        path.moveTo(inside, -above);
        if (bracket) {
            path.lineTo(outside, -above);
            path.lineTo(outside, below);
            path.lineTo(inside, below);
        } else {
            const auto middle = outside + (right ? 2.0 : -2.0);
            path.cubicTo(middle, -above * 0.53, middle, below * 0.5, inside, below);
        }
        box.rules.push_back({path, 1.1});
    }
    return box;
}

Box fraction(Box top, Box bottom, const QFont& font) {
    QFontMetricsF metrics(font);
    const auto axis = -metrics.height() * 0.23;
    const auto gap = std::max<qreal>(2.5, metrics.height() * 0.13);
    const auto width = std::max(top.width, bottom.width) + 8.0;
    const auto topX = (width - top.width) / 2;
    const auto bottomX = (width - bottom.width) / 2;
    const auto topY = axis - gap - top.below;
    const auto bottomY = axis + gap + bottom.above;
    Box box;
    add(box, std::move(top), topX, topY);
    add(box, std::move(bottom), bottomX, bottomY);
    box.width = width;
    QPainterPath rule;
    rule.moveTo(1.0, axis);
    rule.lineTo(width - 1.0, axis);
    box.rules.push_back({rule, 1.15});
    return box;
}

QFont smaller(QFont font) {
    if (font.pointSizeF() > 0) font.setPointSizeF(font.pointSizeF() * 0.77);
    else font.setPixelSize(std::max(9, qRound(font.pixelSize() * 0.77)));
    return font;
}

Box build(const Node& node, const Path& path, const QFont& font) {
    if (node.kind == "value") return leaf(node, path, font);
    const auto child = [&](std::size_t i) { return build(node.children[i], descend(path, i), font); };
    Box box;
    const auto& kind = node.kind;
    if (kind == "sequence") {
        for (std::size_t i = 0; i < node.children.size(); ++i) {
            const auto& item = node.children[i];
            const bool isText = item.kind == "value";
            auto part = isText ? leaf(item, descend(path, i), font, true) : child(i);
            if (!isText && compoundOperand(item)) part = fenced(std::move(part), false);
            along(box, std::move(part));
        }
    } else if (kind == "fraction") {
        box = fraction(child(0), child(1), font);
    } else if (kind == "root" || kind == "sqrt" || kind == "cbrt") {
        auto inside = child(0);
        const qreal width = inside.width + 18.0;
        const qreal top = -inside.above - 3.0;
        const qreal knee = inside.below * 0.45;
        add(box, std::move(inside), 15, 0);
        box.width = width;
        box.above = -top + 1.0;
        QPainterPath rule;
        rule.moveTo(1.5, knee - 4.0);
        rule.lineTo(4.5, knee - 5.0);
        rule.lineTo(8.0, knee);
        rule.lineTo(13.7, top);
        rule.lineTo(width - 1.0, top);
        box.rules.push_back({rule, 1.15});
        if (kind == "cbrt") add(box, glyph(QStringLiteral("3"), smaller(font)), 1.5, top + 5.0);
    } else if (kind == "power") {
        auto base = child(0);
        const auto& operand = node.children[0];
        if (compoundOperand(operand)) base = fenced(std::move(base), false);
        const auto baseline = -base.above * 0.56;
        along(box, std::move(base));
        add(box, build(node.children[1], descend(path, 1), smaller(font)), box.width + 0.5, baseline);
    } else if (kind == "group") {
        box = fenced(child(0), false);
    } else if (const auto shape = worksheet::mathGridShape(kind)) {
        const auto [rows,columns] = *shape;
        QVector<Box> cells;
        QVector<qreal> widths(columns, 12), above(rows, 0), below(rows, 0);
        for (std::size_t i = 0; i < node.children.size(); ++i) {
            auto cell = child(i);
            widths[i % columns] = std::max(widths[i % columns], cell.width);
            above[i / columns] = std::max(above[i / columns], cell.above);
            below[i / columns] = std::max(below[i / columns], cell.below);
            cells.push_back(std::move(cell));
        }
        const qreal gap = 3.0;
        qreal height = (rows - 1) * gap;
        for (std::size_t row = 0; row < rows; ++row) height += above[row] + below[row];
        qreal y = -height / 2.0 - QFontMetricsF(font).height() * 0.15;
        for (std::size_t row = 0; row < rows; ++row) {
            const auto baseline = y + above[row];
            qreal x = 0;
            for (std::size_t col = 0; col < columns; ++col) {
                auto& cell = cells[row * columns + col];
                const auto center = x + (widths[col] - cell.width) / 2.0;
                add(box, std::move(cell), center, baseline);
                x += widths[col] + 13.0;
            }
            box.width = std::max(box.width, x - 13.0);
            y = baseline + below[row] + gap;
        }
        box = fenced(std::move(box), true);
    } else if (binary(node)) {
        const auto code = kind == "sum" ? QStringLiteral("+") :
            kind == "difference" ? QStringLiteral("−") :
            kind == "product" ? QStringLiteral("·") : QStringLiteral("=");
        for (std::size_t i = 0; i < 2; ++i) {
            if (i) along(box, glyph(code, font), 5.0);
            auto part = child(i);
            if (compoundOperand(node.children[i])) part = fenced(std::move(part), false);
            along(box, std::move(part), i ? 5.0 : 0.0);
        }
    } else if (kind == "diff") {
        Box bottom = glyph(QStringLiteral("d"), font);
        along(bottom, child(1), 1.5);
        box = fraction(glyph(QStringLiteral("d"), font), std::move(bottom), font);
        along(box, fenced(child(0), false), 4.0);
    } else if (kind == "real" || kind == "complex" || kind == "pentarnion-active" ||
               kind == "pentarnion" || kind == "builtin" || kind == "imported") {
        const auto name = kind == "real" ? QStringLiteral("real ") :
            kind == "complex" ? QStringLiteral("complex ") :
            kind == "builtin" || kind == "imported" ? QStringLiteral("element ") :
            QStringLiteral("pentarnion ");
        box = glyph(name, font);
        along(box, child(0), 2);
        if (kind == "pentarnion") {
            along(box, glyph(QStringLiteral("   γ = "), font));
            along(box, child(1));
        } else if (kind == "builtin" || kind == "imported") {
            along(box, glyph(QStringLiteral(" ∈ "), font), 2);
            along(box, child(1));
            along(box, glyph(kind == "builtin" ? QStringLiteral("   builtin: ") :
                QStringLiteral("   table: "), font));
            along(box, child(2));
        }
    } else {
        const auto name = kind == "components" ? QStringLiteral("components") :
            kind == "ode-jacobian" ? QStringLiteral("ODE Jacobian") :
            kind == "log" || kind == "ln" ? QStringLiteral("ln") :
            kind == "log10" ? QStringLiteral("log₁₀") :
            kind == "log2" ? QStringLiteral("log₂") :
            kind == "realpart" ? QStringLiteral("Re") :
            kind == "imagpart" ? QStringLiteral("Im") : QString::fromStdString(kind);
        box = glyph(name, font);
        Box args;
        for (std::size_t i = 0; i < node.children.size(); ++i) {
            if (i) along(args, glyph(QStringLiteral(", "), font), 1);
            along(args, child(i));
        }
        along(box, fenced(std::move(args), false), 1.5);
    }
    box.structures.push_back({path, QRectF(0, -box.above, box.width, box.above + box.below)});
    return box;
}

bool validText(const QString& text) {
    for (const auto ch : text.toUcs4())
        if (!QChar::isPrint(ch) || ch == QChar::ObjectReplacementCharacter || ch == QChar::ReplacementCharacter)
            return false;
    return text.toUtf8().size() <= 512;
}

bool endsWithStatementTerminator(std::string_view text) {
    if (!text.ends_with(';')) return false;
    const auto lexed = language::lex(text);
    if (!lexed.diagnostics.empty() || lexed.tokens.size() < 3) return false;
    std::string closures;
    for (const auto& token : lexed.tokens) {
        if (token.kind != language::TokenKind::Punctuation) continue;
        const auto spelling = text.substr(token.span.offset, token.span.length);
        if (spelling == "(" || spelling == "[" || spelling == "{") {
            closures.push_back(spelling == "(" ? ')' : spelling == "[" ? ']' : '}');
        } else if (spelling == ")" || spelling == "]" || spelling == "}") {
            if (closures.empty() || closures.back() != spelling.front()) return false;
            closures.pop_back();
        }
    }
    const auto& last = lexed.tokens[lexed.tokens.size() - 2];
    return closures.empty() && last.kind == language::TokenKind::Punctuation &&
        text.substr(last.span.offset, last.span.length) == ";";
}

bool validTree(const Node& tree) {
    try {
        (void)worksheet::encodeMathInput(tree);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

enum class GridEdit { InsertRow, RemoveRow, InsertColumn, RemoveColumn };

struct GridCell {
    Path path;
    worksheet::MathGridShape shape;
    std::size_t row, column;
};

std::optional<GridCell> gridCell(Node& root, const Position& cursor) {
    std::optional<GridCell> selected;
    Path path;
    auto* node=&root;
    for (std::size_t depth=0; depth<cursor.path.size(); ++depth) {
        const auto index=cursor.path[depth];
        if (index>=node->children.size()) break;
        if (const auto shape=worksheet::mathGridShape(node->kind))
            selected=GridCell{path,*shape,index/shape->columns,index%shape->columns};
        path.push_back(index);
        node=&node->children[index];
    }
    return selected;
}

std::optional<worksheet::MathGridShape> editedShape(const GridCell& cell, GridEdit operation) {
    auto shape=cell.shape;
    switch (operation) {
    case GridEdit::InsertRow: ++shape.rows; break;
    case GridEdit::RemoveRow: --shape.rows; break;
    case GridEdit::InsertColumn: ++shape.columns; break;
    case GridEdit::RemoveColumn: --shape.columns; break;
    }
    if(!worksheet::validMathGridShape(shape.rows,shape.columns))return {};
    return shape;
}

std::optional<Position> editGrid(Node& root, const GridCell& selection, GridEdit operation) {
    auto* grid=locate(root,selection.path);
    const auto changed=editedShape(selection,operation);
    if(!grid||!changed)return {};
    const auto shape=*changed;
    const auto [row,column]=std::pair(selection.row,selection.column);
    std::vector<Node> cells;
    cells.reserve(shape.rows*shape.columns);
    for(std::size_t r=0;r<shape.rows;++r) {
        for(std::size_t c=0;c<shape.columns;++c) {
            if((operation==GridEdit::InsertRow&&r==row+1)||
               (operation==GridEdit::InsertColumn&&c==column+1)) {
                cells.push_back(value());
                continue;
            }
            auto oldRow=r;
            auto oldColumn=c;
            if(operation==GridEdit::InsertRow&&r>row+1)--oldRow;
            if(operation==GridEdit::RemoveRow&&r>=row)++oldRow;
            if(operation==GridEdit::InsertColumn&&c>column+1)--oldColumn;
            if(operation==GridEdit::RemoveColumn&&c>=column)++oldColumn;
            cells.push_back(std::move(grid->children[oldRow*selection.shape.columns+oldColumn]));
        }
    }
    *grid={worksheet::mathGridKind(shape),{},std::move(cells)};
    const auto nextRow=operation==GridEdit::InsertRow?row+1:std::min(row,shape.rows-1);
    const auto nextColumn=operation==GridEdit::InsertColumn?column+1:std::min(column,shape.columns-1);
    auto field=descend(selection.path,nextRow*shape.columns+nextColumn);
    for(auto* target=locate(root,field);target&&!target->children.empty();target=&target->children.front())
        field.push_back(0);
    return Position{std::move(field),0};
}

qsizetype previousGrapheme(const QString& text, qsizetype index) {
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, text);
    finder.setPosition(index);
    const auto boundary = finder.toPreviousBoundary();
    return boundary < 0 ? 0 : boundary;
}

qsizetype nextGrapheme(const QString& text, qsizetype index) {
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, text);
    finder.setPosition(index);
    const auto boundary = finder.toNextBoundary();
    return boundary < 0 ? text.size() : boundary;
}

QString sourceForClipboard(const Node& input) {
    if (input.kind == "value") return QString::fromStdString(input.text);
    // The source projection wraps function arguments for safe compilation.
    // Plain identifiers can be copied without those synthetic parentheses.
    if (worksheet::mathFunctionArity(input.kind)) {
        static const QRegularExpression identifier(QStringLiteral("^[a-zA-Z_][a-zA-Z_0-9]*$"));
        QStringList arguments;
        for (const auto& argument : input.children) {
            auto text = QString::fromStdString(argument.text).trimmed();
            if (argument.kind != "value" || !identifier.match(text).hasMatch()) break;
            arguments.append(std::move(text));
        }
        if (arguments.size() == static_cast<qsizetype>(input.children.size()))
            return QString::fromStdString(input.kind) + '(' + arguments.join(',') + ')';
    }
    auto text = QString::fromStdString(worksheet::mathSource(input));
    const auto prefix = QStringLiteral("mathdisplay(symexact(");
    if (text.startsWith(prefix) && text.endsWith(QStringLiteral("));")))
        return text.mid(prefix.size(), text.size() - prefix.size() - 3);
    if (text.startsWith(QStringLiteral("mathdisplay(")) && text.endsWith(QStringLiteral(");")))
        return text.mid(12, text.size() - 14);
    return text;
}

bool keyShortcut(QKeyEvent* event) {
    return event->matches(QKeySequence::Copy) || event->matches(QKeySequence::Cut) ||
        event->matches(QKeySequence::Paste) || event->matches(QKeySequence::SelectAll) ||
        event->matches(QKeySequence::Undo) || event->matches(QKeySequence::Redo) ||
        (event->key() == Qt::Key_Up && event->modifiers() == (Qt::ShiftModifier | Qt::ControlModifier));
}

} // namespace

QImage renderWorksheetMathInput(const worksheet::MathNode& input, QFont font, int pixelScale) {
#ifdef Q_OS_WIN
    font.setFamily(QStringLiteral("Cambria Math"));
#endif
    const auto box = build(input, {}, font);
    const qreal width = box.width + 6;
    const qreal height = box.above + box.below + 6;
    if (width > 900 || height > 750 || !std::isfinite(width) || !std::isfinite(height)) return {};

    QImage image(pixelScale * qCeil(width), pixelScale * qCeil(height), QImage::Format_ARGB32_Premultiplied);
    if (image.isNull()) return {};
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);
    painter.scale(pixelScale, pixelScale);
    painter.translate(3, box.above + 3);
    for (const auto& token : box.glyphs) {
        painter.setPen(token.color.isValid() ? token.color : QColor(Qt::black));
        painter.setFont(token.font);
        painter.drawText(token.baseline, token.text);
    }
    for (const auto& mark : box.rules) {
        painter.setPen(QPen(Qt::black, mark.weight, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.drawPath(mark.path);
    }
    for (const auto& site : box.sites) {
        if (!site.text.isEmpty() || site.silent) continue;
        painter.setPen(QPen(Qt::gray, 1, Qt::DotLine));
        painter.drawLine(site.field.bottomLeft(), site.field.bottomRight());
    }
    painter.end();
    return image;
}

class WorksheetEquationEdit::State {
public:
    Node input;
    Box box;
    Position caret, anchor;
    QPointF dragStart;
    std::optional<Path> subtree;
    bool allSelected = false;
    bool reportedSelection = false;

    bool hasSelection() const { return allSelected || subtree || caret != anchor; }

    const Structure* structure(const Path& path) const {
        const auto found = std::ranges::find(box.structures, path, &Structure::path);
        return found == box.structures.end() ? nullptr : &*found;
    }

    const Structure* decorationAt(const QPointF& coordinate) const {
        if (std::ranges::any_of(box.sites, [&](const Site& site) {
                return !site.silent && site.field.contains(coordinate);
            })) return nullptr;
        const Structure* deepest = nullptr;
        for (const auto& item : box.structures)
            if (item.bounds.contains(coordinate) && (!deepest || item.path.size() > deepest->path.size()))
                deepest = &item;
        return deepest;
    }

    std::optional<Path> draggedStructure(const QPointF& from, const QPointF& to) const {
        if (std::abs(from.x() - to.x()) < 5) return {};
        const auto left = std::min(from.x(), to.x());
        const auto right = std::max(from.x(), to.x());
        const Structure* best = nullptr;
        for (const auto& item : box.structures) {
            const auto& bounds = item.bounds;
            const auto area = bounds.adjusted(-8, -4, 8, 4);
            if (!area.contains(from) || !area.contains(to)) continue;
            const qreal edge = std::min(10., bounds.width() * .22);
            if (left > bounds.left() + edge || right < bounds.right() - edge) continue;
            if (!best || item.path.size() < best->path.size()) best = &item;
        }
        return best ? std::optional(best->path) : std::nullopt;
    }

    void selectStructure(const Path& path) {
        subtree = path;
        allSelected = false;
        anchor = caret;
    }

    Path bodyPath() const {
        return input.kind == "code-lines" ? Path{input.children.size() - 1} : Path{};
    }

    bool inCodeLine() const {
        return input.kind == "code-lines" && !caret.path.empty() &&
            caret.path.front() < input.children.size() - 1;
    }

    void rebuild(QFont font) {
        const auto codeFont = font;
        if (font.pointSizeF() > 0) font.setPointSizeF(std::max<qreal>(8, font.pointSizeF() + 1.75));
#ifdef Q_OS_WIN
        font.setFamily(QStringLiteral("Cambria Math"));
#endif
        const auto mathRow = [&](const Node& math, const Path& path) {
            Box row;
            const bool edges = math.kind != "value" && math.kind != "sequence" && primaryExpression(math);
            if (edges) along(row, leaf(value(), path, font, true, -1));
            along(row, build(math, path, font));
            if (edges) along(row, leaf(value(), path, font, true, 1));
            return row;
        };
        box = {};
        if (input.kind == "code-lines") {
            SyntaxHighlightState code;
            const auto last = input.children.size() - 1;
            for (std::size_t i = 0; i <= last; ++i) {
                const auto& node = input.children[i];
                auto row = i == last ? mathRow(node, {i}) : leaf(node, {i}, codeFont, false, 0, &code);
                const auto baseline = i == 0 ? 0 : box.below + 5.0 + row.above;
                add(box, std::move(row), 0, baseline);
            }
        } else box = mathRow(input, {});
        clamp(caret);
        clamp(anchor);
    }

    qsizetype indexOf(const Position& position) const {
        for (qsizetype i = 0; i < box.sites.size(); ++i)
            if (box.sites[i].position.path == position.path && box.sites[i].position.edge == position.edge)
                return i;
        return -1;
    }

    void clamp(Position& position) const {
        auto index = indexOf(position);
        if (index < 0) {
            index = 0;
            for (qsizetype i = 0; i < box.sites.size(); ++i) {
                const auto& path = box.sites[i].position.path;
                if (path == position.path || (path.size() > position.path.size() &&
                    std::equal(position.path.begin(), position.path.end(), path.begin()))) {
                    index = i;
                    break;
                }
            }
        }
        const auto offset = position.offset;
        position = box.sites[index].position;
        position.offset = std::clamp<qsizetype>(offset, 0, box.sites[index].text.size());
        QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, box.sites[index].text);
        finder.setPosition(position.offset);
        if (!finder.isAtBoundary()) position.offset = previousGrapheme(box.sites[index].text, position.offset);
    }

    Position hit(const QPointF& coordinate) const {
        qsizetype nearest = 0;
        qreal distance = std::numeric_limits<qreal>::infinity();
        for (qsizetype i = 0; i < box.sites.size(); ++i) {
            const auto& field = box.sites[i].field;
            const qreal dx = coordinate.x() - std::clamp(coordinate.x(), field.left(), field.right());
            const qreal dy = coordinate.y() - std::clamp(coordinate.y(), field.top(), field.bottom());
            const auto candidate = dx * dx + dy * dy * 4.0;
            if (candidate < distance) {
                distance = candidate;
                nearest = i;
            }
        }
        const auto& site = box.sites[nearest];
        Position position = site.position;
        const qreal x = coordinate.x() - site.field.left();
        QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, site.text);
        for (qsizetype previous = 0, next = finder.toNextBoundary(); next >= 0; next = finder.toNextBoundary()) {
            if (x < (site.advances[previous] + site.advances[next]) / 2) break;
            position.offset = next;
            previous = next;
        }
        return position;
    }

    std::pair<Position, Position> selection() const {
        const auto first = std::pair(indexOf(anchor), anchor.offset);
        const auto last = std::pair(indexOf(caret), caret.offset);
        return first <= last ? std::pair(anchor, caret) : std::pair(caret, anchor);
    }

    std::pair<qsizetype, qsizetype> selectionAt(qsizetype index) const {
        const auto& site = box.sites[index];
        if (allSelected) return {0, site.text.size()};
        const auto [first, last] = selection();
        const auto lower = indexOf(first);
        const auto upper = indexOf(last);
        if (index < lower || index > upper) return {0, 0};
        return {index == lower ? first.offset : 0, index == upper ? last.offset : site.text.size()};
    }

    void move(Position position, bool selecting = false) {
        caret = std::move(position);
        allSelected = false;
        subtree.reset();
        if (!selecting) anchor = caret;
    }

    Position slot(qsizetype index, bool last = false) const {
        const auto& site = box.sites[std::clamp<qsizetype>(index, 0, box.sites.size() - 1)];
        auto result = site.position;
        if (last) result.offset = site.text.size();
        return result;
    }

    Position lineEdge(bool last, bool wholeGroup = false) const {
        if (!wholeGroup && input.kind == "code-lines") {
            if (inCodeLine()) return slot(indexOf(caret), last);
            if (!last) {
                const auto first = std::ranges::find_if(box.sites, [&](const Site& site) {
                    return site.position.path.front() == input.children.size() - 1;
                });
                return slot(std::distance(box.sites.cbegin(), first));
            }
        }
        return slot(last ? box.sites.size() - 1 : 0, last);
    }

    Position step(bool forward) const {
        const auto index = indexOf(caret);
        const auto& text = box.sites[index].text;
        auto next = caret;
        if (forward && caret.offset < text.size()) next.offset = nextGrapheme(text, caret.offset);
        else if (!forward && caret.offset > 0) next.offset = previousGrapheme(text, caret.offset);
        else if (forward && index + 1 < box.sites.size()) next = slot(index + 1);
        else if (!forward && index > 0) next = slot(index - 1, true);
        return next;
    }

    Position vertical(bool down) const {
        const auto index = indexOf(caret);
        const auto& current = box.sites[index];
        const auto x = caretX();
        auto y = current.field.center().y();
        qsizetype best = -1;
        qreal distance = std::numeric_limits<qreal>::infinity();
        for (qsizetype i = 0; i < box.sites.size(); ++i) {
            const auto& field = box.sites[i].field;
            const auto dy = field.center().y() - y;
            if ((down && dy < 4.0) || (!down && dy > -4.0)) continue;
            const auto dx = x - std::clamp(x, field.left(), field.right());
            const auto score = dx * dx + dy * dy;
            if (score < distance) {
                distance = score;
                best = i;
            }
        }
        if (best < 0) return caret;
        const auto& target = box.sites[best].field;
        return hit(QPointF(std::clamp(x, target.left() + 0.1, target.right() - 0.1), target.center().y()));
    }

    qreal caretX() const {
        const auto& site = box.sites[indexOf(caret)];
        return site.field.left() + site.advances[caret.offset];
    }

    QRectF caretBox() const {
        const auto& site = box.sites[indexOf(caret)];
        return QRectF(caretX(), site.field.top() + 2.0, 1.4, site.field.height() - 4.0);
    }

    QPointF origin() const { return QPointF(leftInset, topInset + box.above); }

    // A selection spanning multiple slots clears the covered slot content.
    // The structural nodes and their operand order stay intact.
    Position clearSelection(Node& next) const {
        if (allSelected) {
            next = value();
            return {};
        }
        if (subtree) {
            *locate(next, *subtree) = value();
            return {*subtree, 0};
        }
        auto first = caret;
        if (anchor == caret) return first;
        first = selection().first;
        for (qsizetype index = 0; index < box.sites.size(); ++index) {
            const auto [low, high] = selectionAt(index);
            if (low == high) continue;
            const auto& site = box.sites[index];
            auto changed = site.text;
            changed.remove(low, high - low);
            locate(next, site.position.path)->text = changed.toUtf8().toStdString();
        }
        return first;
    }
};

namespace {

// Choose the preceding single operand when a fraction, power, or binary
// operator is added after input. Bracketed operands count as one unit.
qsizetype operandStart(const QString& prefix) {
    qsizetype at = prefix.size();
    while (at > 0 && prefix[at - 1].isSpace()) --at;
    int parentheses = 0;
    int brackets = 0;
    while (at > 0) {
        const auto ch = prefix.at(at - 1);
        if (ch == QLatin1Char(')')) ++parentheses;
        else if (ch == QLatin1Char(']')) ++brackets;
        else if (ch == QLatin1Char('(')) {
            if (!parentheses) break;
            --parentheses;
        } else if (ch == QLatin1Char('[')) {
            if (!brackets) break;
            --brackets;
        } else if (parentheses == 0 && brackets == 0 &&
                  (isOperator(ch) || QStringLiteral("/^,;:").contains(ch))) {
            break;
        }
        --at;
    }
    return at;
}

std::pair<Node, Path> insertStructure(Node root, Position point, const QString& before, Node structure,
                                     const QString& after) {
    if (point.edge) {
        auto& target = *locate(root, point.path);
        std::vector<Node> children;
        children.emplace_back(value());
        if (point.edge < 0) {
            children.emplace_back(std::move(structure));
            children.emplace_back(value());
            children.emplace_back(std::move(target));
        } else {
            children.emplace_back(std::move(target));
            children.emplace_back(value());
            children.emplace_back(std::move(structure));
        }
        children.emplace_back(value());
        target = {"sequence", {}, std::move(children)};
        return {std::move(root), descend(std::move(point.path), point.edge < 0 ? 1U : 3U)};
    }
    if (!point.path.empty()) {
        auto parent = point.path;
        const auto index = parent.back();
        parent.pop_back();
        auto* const enclosing = locate(root, parent);
        if (enclosing && enclosing->kind == "sequence" && index % 2 == 0) {
            auto& fields = enclosing->children;
            fields[index] = value(before);
            fields.insert(fields.begin() + static_cast<std::ptrdiff_t>(index + 1), std::move(structure));
            fields.insert(fields.begin() + static_cast<std::ptrdiff_t>(index + 2), value(after));
            return {std::move(root), descend(std::move(parent), index + 1)};
        }
    }
    auto* const target = locate(root, point.path);
    *target = {"sequence", {}, {value(before), std::move(structure), value(after)}};
    return {std::move(root), descend(point.path, 1)};
}

bool eraseStructure(Node& next, Position& point, bool backwards) {
    if (point.edge) {
        if ((backwards && point.edge > 0) || (!backwards && point.edge < 0)) {
            *locate(next, point.path) = value();
            point.edge = 0;
            return true;
        }
        return false;
    }
    if (point.path.empty()) return false;
    auto path = point.path;
    const auto index = path.back();
    path.pop_back();
    auto* const node = locate(next, path);
    if (!node || node->kind != "sequence" || index % 2 != 0) return false;
    if ((backwards && index == 0) || (!backwards && index + 1 == node->children.size())) return false;
    const auto first = backwards ? index - 2 : index;
    auto& fields = node->children;
    const auto offset = QString::fromStdString(fields[first].text).size();
    fields[first].text += fields[first + 2].text;
    fields.erase(fields.begin() + static_cast<std::ptrdiff_t>(first + 1),
                 fields.begin() + static_cast<std::ptrdiff_t>(first + 3));
    if (fields.size() == 1) {
        auto rest = std::move(fields[0]);
        *node = std::move(rest);
        point = {std::move(path), offset};
    } else {
        point = {descend(std::move(path), first), offset};
    }
    return true;
}

} // namespace

WorksheetEquationEdit::WorksheetEquationEdit(Node input, QWidget* parent)
    : QWidget(parent), m_state(std::make_unique<State>()) {
    setObjectName(QStringLiteral("worksheetEquationEdit"));
    setAccessibleName(tr("Equation editor"));
    setAccessibleDescription(tr("Use arrow keys or Tab to move between terms. Enter starts a new line after a completed code statement or evaluates the equation."));
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_InputMethodEnabled);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    m_state->input = std::move(input);
    refresh();
    // An existing template should start in its first visible editable term.
    for (const auto& site : m_state->box.sites) {
        if (!site.silent) {
            m_state->move(site.position);
            break;
        }
    }
}

WorksheetEquationEdit::~WorksheetEquationEdit() = default;

const Node& WorksheetEquationEdit::input() const { return m_state->input; }

void WorksheetEquationEdit::restore(Node input) {
    if (input == m_state->input) return;
    m_state->input = std::move(input);
    m_state->move(m_state->caret);
    refresh();
}

void WorksheetEquationEdit::refresh() {
    m_state->rebuild(font());
    notifySelection();
    updateGeometry();
    update();
    if (hasFocus()) QApplication::inputMethod()->update(Qt::ImCursorRectangle);
}

QSize WorksheetEquationEdit::sizeHint() const {
    const auto& box = m_state->box;
    return {std::max(70, qCeil(box.width + 2 * leftInset)),
            std::max(35, qCeil(box.above + box.below + 2 * topInset))};
}

QSize WorksheetEquationEdit::minimumSizeHint() const {
    return sizeHint();
}

bool WorksheetEquationEdit::insertTemplate(Node shell) {
    if (!primaryExpression(shell) || shell.children.empty()) return false;
    auto& state = *m_state;
    auto next = state.input;
    auto point = state.caret;
    if (state.inCodeLine() && !state.allSelected) {
        point = {state.bodyPath(), 0};
        state.clamp(point);
        state.move(point);
    }
    QString before, after, copied;
    if (state.subtree) {
        const auto path = *state.subtree;
        auto* target = locate(next, path);
        if (!primaryExpression(*target)) return false;
        shell.children[0] = std::move(*target);
        const auto field = shell.children.size() > 1 ? 1U : 0U;
        *target = std::move(shell);
        if (!validTree(next)) return false;
        state.input = std::move(next);
        state.move({descend(path, field), 0});
        refresh();
        setFocus(Qt::OtherFocusReason);
        notifySelection();
        emit edited();
        return true;
    }
    if (state.allSelected) {
        if (!primaryExpression(next)) return false;
        shell.children[0] = std::move(next);
        next = value();
        point = {};
    } else if (!point.edge) {
        if (state.anchor != point && state.anchor.path != point.path) point = state.clearSelection(next);
        if (!point.edge) {
            const auto text = QString::fromStdString(locate(next, point.path)->text);
            auto first = point.offset;
            auto last = point.offset;
            if (state.caret == point && state.anchor.path == point.path && !state.anchor.edge) {
                first = std::min(first, state.anchor.offset);
                last = std::max(last, state.anchor.offset);
            }
            if (first == last && (binary(shell) || shell.kind == "fraction" || shell.kind == "power"))
                first = operandStart(text.left(first));
            before = text.left(first);
            after = text.mid(last);
            copied = text.mid(first, last - first);
            if (!copied.isEmpty()) shell.children[0] = value(copied);
        }
    }
    const bool firstEmpty = shell.children[0].kind == "value" && shell.children[0].text.empty();
    const auto field = !firstEmpty && shell.children.size() > 1 ? 1U : 0U;
    auto [candidate, path] = insertStructure(std::move(next), point, before, std::move(shell), after);
    if (!validTree(candidate)) return false;
    state.input = std::move(candidate);
    state.move({descend(std::move(path), field), 0});
    refresh();
    const auto& site = state.box.sites[state.indexOf(state.caret)];
    if (field == 1U && !site.text.isEmpty()) state.anchor.offset = site.text.size();
    setFocus(Qt::OtherFocusReason);
    update();
    emit edited();
    return true;
}

bool WorksheetEquationEdit::wrapEquation(Node shell) {
    if (shell.children.empty()) return false;
    auto& state = *m_state;
    const bool declaration = shell.kind == "real" || shell.kind == "complex" ||
        shell.kind == "pentarnion" || shell.kind == "pentarnion-active" ||
        shell.kind == "builtin" || shell.kind == "imported";
    auto next = state.input;
    auto path = state.bodyPath();
    auto& body = *locate(next, path);
    const bool empty = body.kind == "value" && body.text.empty();
    if (declaration && !empty) return false;
    if (!declaration && state.subtree) return insertTemplate(std::move(shell));
    if (!declaration && !primaryExpression(body)) return false;
    if (!declaration) shell.children[0] = std::move(body);
    const auto field = !declaration && shell.children.size() > 1 && !empty ? 1U : 0U;
    body = std::move(shell);
    if (!validTree(next)) return false;
    state.input = std::move(next);
    state.move({descend(std::move(path), field), 0});
    refresh();
    setFocus(Qt::OtherFocusReason);
    emit edited();
    return true;
}

bool WorksheetEquationEdit::insertSymbol(const QString& symbol) {
    if (symbol.isEmpty() || !validText(symbol)) return false;
    const auto changed = replaceSelection(symbol);
    if (changed) setFocus(Qt::OtherFocusReason);
    return changed;
}

bool WorksheetEquationEdit::replaceSelection(const QString& text) {
    auto& state = *m_state;
    auto next = state.input;
    auto point = state.clearSelection(next);
    if (point.edge) {
        if (text.isEmpty()) return false;
        const bool before = point.edge < 0;
        auto& target = *locate(next, point.path);
        auto equation = std::move(target);
        target = {"sequence", {}, {value(before ? text : QString()), std::move(equation),
                                   value(before ? QString() : text)}};
        point = {descend(std::move(point.path), before ? 0U : 2U), text.size()};
    } else {
        auto* const target = locate(next, point.path);
        if (!target) return false;
        auto contents = QString::fromStdString(target->text);
        contents.insert(point.offset, text);
        if (!validText(contents)) return false;
        target->text = contents.toUtf8().toStdString();
        point.offset += text.size();
    }
    if (state.input == next || !validTree(next)) return false;
    state.input = std::move(next);
    state.move(std::move(point));
    refresh();
    emit edited();
    return true;
}

void WorksheetEquationEdit::erase(bool backwards) {
    auto& state = *m_state;
    if (state.hasSelection()) {
        replaceSelection({});
        return;
    }
    auto next = state.input;
    auto point = state.caret;
    const auto& site = state.box.sites[state.indexOf(point)];
    if ((backwards && point.offset > 0) || (!backwards && point.offset < site.text.size())) {
        auto changed = site.text;
        const auto first = backwards ? previousGrapheme(changed, point.offset) : point.offset;
        const auto last = backwards ? point.offset : nextGrapheme(changed, point.offset);
        changed.remove(first, last - first);
        locate(next, point.path)->text = changed.toUtf8().toStdString();
        point.offset = first;
    } else if (!eraseStructure(next, point, backwards)) {
        state.move(state.step(!backwards));
        update();
        return;
    }
    if (!validTree(next)) return;
    state.input = std::move(next);
    state.move(std::move(point));
    refresh();
    emit edited();
}

QString WorksheetEquationEdit::selectedText() const {
    const auto& state = *m_state;
    if (state.allSelected) return sourceForClipboard(state.input);
    if (state.subtree) return sourceForClipboard(*locate(m_state->input, *state.subtree));
    QString result;
    for (qsizetype index = 0; index < state.box.sites.size(); ++index) {
        const auto [low, high] = state.selectionAt(index);
        if (low != high) {
            if (!result.isEmpty()) result += QLatin1Char(' ');
            result += state.box.sites[index].text.mid(low, high - low);
        }
    }
    return result;
}

QString WorksheetEquationEdit::helpToken() const {
    const auto selected = selectedText().trimmed();
    if (!selected.isEmpty()) return selected;
    const auto& state = *m_state;
    const auto& site = state.box.sites[state.indexOf(state.caret)];
    auto first = state.caret.offset;
    auto last = first;
    while (first > 0 && isWord(site.text[first - 1])) --first;
    while (last < site.text.size() && isWord(site.text[last])) ++last;
    return site.text.mid(first, last - first);
}

bool WorksheetEquationEdit::hasSelection() const { return m_state->hasSelection(); }

void WorksheetEquationEdit::notifySelection(bool entering) {
    const bool selected = hasSelection();
    if (!entering && m_state->reportedSelection == selected) return;
    m_state->reportedSelection = selected;
    emit selectionChanged();
}

void WorksheetEquationEdit::selectAll() {
    m_state->subtree.reset();
    m_state->allSelected = true;
    update();
    notifySelection();
}

void WorksheetEquationEdit::cutSelection() {
    if (!hasSelection()) return;
    copySelection();
    replaceSelection({});
}

void WorksheetEquationEdit::copySelection() {
    if (!hasSelection()) return;
    auto* mime = new QMimeData;
    mime->setText(selectedText());
    const auto* tree = m_state->allSelected ? &m_state->input :
                       m_state->subtree ? locate(m_state->input, *m_state->subtree) : nullptr;
    if (tree)
        mime->setData(QString::fromLatin1(equationMime),
                      QByteArray::fromStdString(worksheet::encodeMathInput(*tree)));
    QApplication::clipboard()->setMimeData(mime);
}

void WorksheetEquationEdit::paste() {
    const auto* mime = QApplication::clipboard()->mimeData();
    if (!mime) return;
    auto& state = *m_state;
    const auto kind = QString::fromLatin1(equationMime);
    if (mime->hasFormat(kind)) {
        const auto bytes = mime->data(kind);
        try {
            auto restored = worksheet::decodeMathInput(std::string_view(bytes.constData(), bytes.size()));
            auto next = state.input;
            auto point = state.clearSelection(next);
            Path inserted;
            const auto* target = point.edge ? nullptr : locate(next, point.path);
            bool replaceEmptySlot = target && target->kind == "value" && target->text.empty();
            if (replaceEmptySlot && !point.path.empty()) {
                auto parent = point.path;
                const auto index = parent.back();
                parent.pop_back();
                const auto* enclosing = locate(next, parent);
                replaceEmptySlot = enclosing->kind != "sequence" || index % 2 != 0;
            }
            if (replaceEmptySlot || state.subtree) {
                if (!point.path.empty() && !primaryExpression(restored)) return;
                inserted = point.path;
                *locate(next, inserted) = std::move(restored);
            } else {
                if (!primaryExpression(restored)) return;
                const auto contents = point.edge ? QString{} :
                    QString::fromStdString(locate(next, point.path)->text);
                auto placed = insertStructure(std::move(next), point, contents.left(point.offset),
                                              std::move(restored), contents.mid(point.offset));
                next = std::move(placed.first);
                inserted = std::move(placed.second);
            }
            if (!validTree(next)) return;
            state.input = std::move(next);
            state.move({inserted, 0});
            refresh();
            for (qsizetype i = state.box.sites.size(); i > 0; --i) {
                const auto& path = state.box.sites[i-1].position.path;
                if (path.size() >= inserted.size() && std::ranges::equal(inserted, std::span(path).first(inserted.size()))) {
                    state.move(state.slot(i-1, true));
                    break;
                }
            }
            update();
            notifySelection();
            emit edited();
            return;
        } catch (const std::exception&) {
            // Fall back to plain clipboard text.
        }
    }
    const auto text = mime->text();
    if (!text.isEmpty() && validText(text)) replaceSelection(text);
}


bool WorksheetEquationEdit::event(QEvent* event) {
    if (event->type() == QEvent::FontChange && m_state) refresh();
    if (event->type() == QEvent::ShortcutOverride) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (keyShortcut(key)) {
            key->accept();
            return true;
        }
    } else if (event->type() == QEvent::KeyPress) {
        auto* key = static_cast<QKeyEvent*>(event);
        if ((key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab) &&
            !key->modifiers().testFlag(Qt::ControlModifier)) {
            keyPressEvent(key);
            return key->isAccepted();
        }
    }
    return QWidget::event(event);
}

bool WorksheetEquationEdit::requestCodeLineBreak() {
    auto& state = *m_state;
    const auto& point = state.caret;
    auto next = state.input;
    Path nextLine;
    if (state.inCodeLine()) {
        const auto row = point.path.front();
        const auto text = QString::fromStdString(next.children[row].text);
        nextLine = {row + 1};
        if (state.hasSelection() || point.offset == text.size()) {
            Position destination{std::move(nextLine), 0};
            state.clamp(destination);
            state.move(std::move(destination));
            QApplication::inputMethod()->update(Qt::ImCursorRectangle);
            update();
            return true;
        }
        next.children[row].text = text.left(point.offset).toStdString();
        next.children.insert(next.children.begin() + static_cast<std::ptrdiff_t>(row + 1),
                             value(text.mid(point.offset)));
    } else {
        if (state.hasSelection() || point.edge) return false;
        const auto bodyPath = state.bodyPath();
        auto& body = *locate(next, bodyPath);
        const bool leadingSequenceText = body.kind == "sequence" && point.path == descend(bodyPath, 0);
        if (!leadingSequenceText && !(body.kind == "value" && point.path == bodyPath)) return false;

        auto& leading = leadingSequenceText ? body.children.front() : body;
        const auto text = QString::fromStdString(leading.text);
        const auto code = text.left(point.offset);
        if (!endsWithStatementTerminator(code.trimmed().toStdString())) return false;
        leading.text = text.mid(point.offset).toStdString();
        if (leadingSequenceText && body.children.size() == 3 &&
            QString::fromStdString(leading.text).trimmed().isEmpty() &&
            QString::fromStdString(body.children.back().text).trimmed().isEmpty()) {
            auto expression = std::move(body.children[1]);
            body = std::move(expression);
        }
        if (next.kind == "code-lines") next.children.insert(next.children.end() - 1, value(code));
        else {
            auto expression = std::move(next);
            next = {"code-lines", {}, {value(code), std::move(expression)}};
        }
        nextLine = {next.children.size() - 1};
    }
    if (validTree(next)) {
        state.input = std::move(next);
        state.move({std::move(nextLine), 0});
        refresh();
        emit edited();
    }
    return true;
}

void WorksheetEquationEdit::keyPressEvent(QKeyEvent* event) {
    auto& state = *m_state;
    const auto key = event->key();
    const auto modifiers = event->modifiers();
    const bool extend = modifiers.testFlag(Qt::ShiftModifier);
    if (event->matches(QKeySequence::Copy)) copySelection();
    else if (event->matches(QKeySequence::Cut)) cutSelection();
    else if (event->matches(QKeySequence::Paste)) paste();
    else if (event->matches(QKeySequence::SelectAll)) selectAll();
    else if (key == Qt::Key_Up && modifiers == (Qt::ShiftModifier | Qt::ControlModifier)) {
        auto path = state.subtree.value_or(state.caret.path);
        while (!path.empty()) {
            path.pop_back();
            if (state.structure(path)) {
                state.selectStructure(path);
                break;
            }
        }
        update();
    } else if (event->matches(QKeySequence::Redo) ||
               (key == Qt::Key_Z && modifiers == (Qt::ControlModifier | Qt::ShiftModifier))) {
        emit redoRequested();
    } else if (event->matches(QKeySequence::Undo)) emit undoRequested();
    else if (key == Qt::Key_Return || key == Qt::Key_Enter) {
        if ((modifiers & ~Qt::KeypadModifier) != Qt::NoModifier || !requestCodeLineBreak())
            emit evaluationRequested();
    } else if (key == Qt::Key_Backspace || key == Qt::Key_Delete) erase(key == Qt::Key_Backspace);
    else if (key == Qt::Key_Escape) {
        state.move(state.caret);
        update();
    } else if (key == Qt::Key_Tab || key == Qt::Key_Backtab ||
        key == Qt::Key_Left || key == Qt::Key_Right ||
        key == Qt::Key_Up || key == Qt::Key_Down || key == Qt::Key_Home || key == Qt::Key_End) {
        const auto edge = state.box.sites.size() - 1;
        const auto slot = state.indexOf(state.caret);
        if (key == Qt::Key_Tab || key == Qt::Key_Backtab) {
            const bool backward = key == Qt::Key_Backtab || extend;
            auto index = slot + (backward ? -1 : 1);
            // Invisible continuation positions belong to the arrow navigation.
            // Tab moves between actual argument slots within the equation.
            while (index >= 0 && index <= edge &&
                   state.box.sites[index].silent && state.box.sites[index].text.isEmpty())
                index += backward ? -1 : 1;
            state.move(state.slot(index < 0 ? edge : index > edge ? 0 : index, backward));
        } else if (key == Qt::Key_Home || key == Qt::Key_End) {
            state.move(state.lineEdge(key == Qt::Key_End, modifiers.testFlag(Qt::ControlModifier)), extend);
        } else if (key == Qt::Key_Up || key == Qt::Key_Down) {
            state.move(state.vertical(key == Qt::Key_Down), extend);
        } else {
            const bool forward = key == Qt::Key_Right;
            if (state.allSelected && !extend) state.move(state.slot(forward ? edge : 0, forward));
            else if (state.anchor != state.caret && !extend) {
                const auto [low, high] = state.selection();
                state.move(forward ? high : low);
            } else {
                state.move(state.step(forward), extend);
            }
        }
        QApplication::inputMethod()->update(Qt::ImCursorRectangle);
        update();
    } else if (!event->text().isEmpty() &&
               (!modifiers.testFlag(Qt::ControlModifier) || modifiers.testFlag(Qt::AltModifier)) &&
               !modifiers.testFlag(Qt::MetaModifier) && validText(event->text())) {
        replaceSelection(event->text());
    } else {
        QWidget::keyPressEvent(event);
        return;
    }
    notifySelection();
    event->accept();
}

void WorksheetEquationEdit::paintEvent(QPaintEvent*) {
    const auto& state = *m_state;
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);
    painter.translate(state.origin());
    const auto palette = this->palette();
    const auto ink = palette.color(QPalette::Text);
    const auto accent = palette.color(QPalette::Highlight);
    if (state.subtree) {
        auto color = accent;
        color.setAlpha(65);
        if (const auto* item = state.structure(*state.subtree))
            painter.fillRect(item->bounds.adjusted(-1, -1, 1, 1), color);
    }
    if (state.allSelected) {
        QColor selection = accent;
        selection.setAlpha(44);
        painter.setPen(Qt::NoPen);
        painter.setBrush(selection);
        painter.drawRoundedRect(QRectF(-3, -state.box.above - 2, state.box.width + 6,
                    state.box.above + state.box.below + 4), 3, 3);
    }
    for (qsizetype i = 0; i < state.box.sites.size(); ++i) {
        const auto& site = state.box.sites[i];
        if (site.text.isEmpty() && !site.silent) {
            QColor placeholder = accent;
            placeholder.setAlpha(87);
            QPen outline(placeholder, 1);
            outline.setStyle(Qt::DotLine);
            painter.setPen(outline);
            painter.setBrush(Qt::NoBrush);
            painter.drawLine(QPointF(site.field.left() + 2, site.field.bottom() - 2),
                             QPointF(site.field.right() - 2, site.field.bottom() - 2));
        }
        if (state.allSelected || state.subtree) continue;
        const auto [low, high] = state.selectionAt(i);
        if (low == high) continue;
        auto selection = accent;
        selection.setAlpha(55);
        painter.fillRect(QRectF(site.field.left() + site.advances[low], site.field.top(),
                    site.advances[high] - site.advances[low], site.field.height()), selection);
    }
    for (const auto& token : state.box.glyphs) {
        painter.setPen(token.color.isValid() ? token.color : ink);
        painter.setFont(token.font);
        painter.drawText(token.baseline, token.text);
    }
    for (const auto& mark : state.box.rules) {
        QPen pen(ink, mark.weight);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(mark.path);
    }
    if (hasFocus() && !state.allSelected && !state.subtree) painter.fillRect(state.caretBox(), accent);
}

void WorksheetEquationEdit::mousePressEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    setFocus(Qt::MouseFocusReason);
    auto& state = *m_state;
    state.dragStart = event->position() - state.origin();
    state.move(state.hit(state.dragStart), event->modifiers().testFlag(Qt::ShiftModifier));
    QApplication::inputMethod()->update(Qt::ImCursorRectangle);
    update();
    notifySelection();
    event->accept();
}

void WorksheetEquationEdit::mouseMoveEvent(QMouseEvent* event) {
    if (!event->buttons().testFlag(Qt::LeftButton)) {
        QWidget::mouseMoveEvent(event);
        return;
    }
    auto& state = *m_state;
    const auto point = event->position() - state.origin();
    auto picked = state.draggedStructure(state.dragStart, point);
    state.move(state.hit(point), true);
    if (picked) state.subtree.emplace(std::move(*picked));
    update();
    notifySelection();
    event->accept();
}

void WorksheetEquationEdit::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) {
        QWidget::mouseDoubleClickEvent(event);
        return;
    }
    auto& state = *m_state;
    const auto point = event->position() - state.origin();
    auto position = state.hit(point);
    if (const auto* item = state.decorationAt(point)) {
        state.move(position);
        state.selectStructure(item->path);
        update();
        notifySelection();
        event->accept();
        return;
    }
    const auto& site = state.box.sites[state.indexOf(position)];
    auto start = position.offset;
    auto end = start;
    while (start > 0 && isWord(site.text[start - 1])) --start;
    while (end < site.text.size() && isWord(site.text[end])) ++end;
    position.offset = start;
    state.move(position);
    position.offset = end;
    state.move(position, true);
    update();
    notifySelection();
    event->accept();
}

void WorksheetEquationEdit::contextMenuEvent(QContextMenuEvent* event) {
    auto& state = *m_state;
    const bool selectionExists = state.hasSelection();
    QMenu menu(this);
    auto* cut = menu.addAction(tr("Cut"));
    auto* copy = menu.addAction(tr("Copy"));
    auto* pasteAction = menu.addAction(tr("Paste"));
    auto* select = menu.addAction(tr("Select Equation"));
    const auto point=event->reason()==QContextMenuEvent::Mouse?
        state.hit(QPointF(event->pos())-state.origin()):state.caret;
    auto path = point.path;
    const auto* subexpression = event->reason() == QContextMenuEvent::Mouse
        ? state.decorationAt(QPointF(event->pos()) - state.origin()) : nullptr;
    while (!subexpression) {
        subexpression = state.structure(path);
        if (path.empty()) break;
        path.pop_back();
    }
    const auto selectedPath = subexpression ? std::optional(subexpression->path) : std::nullopt;
    auto* selectPart = menu.addAction(tr("Select Subexpression"));
    selectPart->setEnabled(selectedPath.has_value());
    const auto grid=gridCell(state.input,point);
    std::vector<std::pair<QAction*,GridEdit>> gridActions;
    if(grid) {
        menu.addSeparator();
        const auto addGridAction=[&](QString title,const char* name,GridEdit edit) {
            auto* action=menu.addAction(std::move(title));
            action->setObjectName(QString::fromLatin1(name));
            action->setEnabled(editedShape(*grid,edit).has_value());
            gridActions.emplace_back(action,edit);
        };
        addGridAction(tr("Insert Row Below"),"worksheetInsertGridRow",GridEdit::InsertRow);
        addGridAction(tr("Remove Row"),"worksheetRemoveGridRow",GridEdit::RemoveRow);
        addGridAction(tr("Insert Column After"),"worksheetInsertGridColumn",GridEdit::InsertColumn);
        addGridAction(tr("Remove Column"),"worksheetRemoveGridColumn",GridEdit::RemoveColumn);
    }
    menu.addSeparator();
    auto* evaluate = menu.addAction(tr("Evaluate"));
    cut->setEnabled(selectionExists);
    copy->setEnabled(selectionExists);
    const auto* clipboard = QApplication::clipboard()->mimeData();
    pasteAction->setEnabled(clipboard && (clipboard->hasText() ||
                            clipboard->hasFormat(QString::fromLatin1(equationMime))));
    const auto* chosen = menu.exec(event->globalPos());
    if (chosen == cut) cutSelection();
    else if (chosen == copy) copySelection();
    else if (chosen == pasteAction) paste();
    else if (chosen == select) selectAll();
    else if (chosen == selectPart && selectedPath && state.structure(*selectedPath)) {
        state.move(point);
        state.selectStructure(*selectedPath);
        update();
        notifySelection();
    } else if (chosen == evaluate) emit evaluationRequested();
    else if (chosen && grid) {
        const auto operation=std::find_if(gridActions.begin(),gridActions.end(),
            [chosen](const auto& item){return item.first==chosen;});
        if(operation!=gridActions.end()) {
            auto next=state.input;
            const auto updated=editGrid(next,*grid,operation->second);
            if(!updated||!validTree(next)) {
                QToolTip::showText(event->globalPos(),tr("Changing this matrix would exceed the graphical editing limit."),this);
                return;
            }
            state.input=std::move(next);
            state.move(*updated);
            refresh();
            emit edited();
        }
    }
}

void WorksheetEquationEdit::focusInEvent(QFocusEvent* event) {
    QWidget::focusInEvent(event);
    update();
    emit activated();
    notifySelection(true);
}

void WorksheetEquationEdit::focusOutEvent(QFocusEvent* event) {
    QWidget::focusOutEvent(event);
    update();
}

void WorksheetEquationEdit::inputMethodEvent(QInputMethodEvent* event) {
    const auto commit = event->commitString();
    if (!commit.isEmpty() && validText(commit)) replaceSelection(commit);
    event->accept();
}

QVariant WorksheetEquationEdit::inputMethodQuery(Qt::InputMethodQuery query) const {
    const auto& state = *m_state;
    const auto& site = state.box.sites[state.indexOf(state.caret)];
    switch (query) {
    case Qt::ImCursorRectangle: return state.caretBox().translated(state.origin());
    case Qt::ImCursorPosition: return state.caret.offset;
    case Qt::ImAnchorPosition:
        return state.anchor.path == state.caret.path ? state.anchor.offset : state.caret.offset;
    case Qt::ImSurroundingText: return site.text;
    case Qt::ImCurrentSelection: return selectedText();
    default: return QWidget::inputMethodQuery(query);
    }
}

} // namespace penta
