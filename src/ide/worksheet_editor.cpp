#include "worksheet_editor.hpp"
#include "interactive_panel_widget.hpp"
#include "compact_scrollbar.hpp"
#include "editor_font.hpp"
#include "worksheet_math_input.hpp"
#include "worksheet_equation_edit.hpp"
#include "worksheet_symbol_panel.hpp"

#include "figure_manager.hpp"
#include "math_results_view.hpp"
#include "syntax_highlighter.hpp"
#include "plotting/native_export.hpp"
#include "runtime/help_catalog.hpp"

#include <QApplication>
#include <QAbstractTextDocumentLayout>
#include <QAbstractItemView>
#include <QAction>
#include <QBuffer>
#include <QImageReader>
#include <QPixmap>
#include <QCompleter>
#include <QRegularExpression>
#include <QStringListModel>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMimeData>
#include <QPainter>
#include <QSaveFile>
#include <QScopedValueRollback>
#include <QScopeGuard>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QTextBlock>
#include <QTextEdit>
#include <QTextFragment>
#include <QTextImageFormat>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUuid>
#include <QUrl>
#include <QVBoxLayout>
#include <QInputMethodEvent>

#include <algorithm>
#include <stdexcept>

namespace penta {
namespace {
constexpr int markerObject = QTextFormat::UserObject + 48;
constexpr int mathObject = QTextFormat::UserObject + 49;
constexpr int markerId = QTextFormat::UserProperty + 420;
constexpr int markerKind = QTextFormat::UserProperty + 421;
constexpr int mathTreeProperty = QTextFormat::UserProperty + 422;
constexpr int legacyMathNamesProperty = QTextFormat::UserProperty + 423;
constexpr int boundaryHeight = 16;
constexpr int resultGap = 10;
constexpr int pageInset = 18;

QLabel* plotPreview(const QByteArray& bytes,QWidget* parent) {
    if(bytes.isEmpty()||bytes.size()>static_cast<qsizetype>(worksheet::maxRecordedPlotBytes))return nullptr;
    QBuffer data;
    data.setData(bytes);
    if(!data.open(QIODevice::ReadOnly))return nullptr;
    QImageReader reader(&data,"PNG");
    reader.setAutoDetectImageFormat(false);
    // Check the dimensions before decompressing untrusted worksheet recordings.
    if(reader.size()!=QSize(480,320))return nullptr;
    const auto image=reader.read();
    if(image.isNull())return nullptr;
    auto* preview=new QLabel(parent);
    preview->setObjectName(QStringLiteral("worksheetPlotPreview"));
    preview->setAccessibleName(QObject::tr("Recorded worksheet plot"));
    preview->setAlignment(Qt::AlignCenter);
    preview->setCursor(Qt::ArrowCursor);
    preview->setPixmap(QPixmap::fromImage(image));
    return preview;
}

QImage printPlot(const runtime::WorksheetFigureFrame* frame,
                 const std::vector<runtime::FigureAction>& actions) {
    try {
        plotting::NativeFigureScene scene;
        if (frame) {
            std::vector<const runtime::WorksheetFigureFrame*> history;
            for (auto* part = frame; part; part = part->previous.get()) history.push_back(part);
            for (auto it = history.rbegin(); it != history.rend(); ++it) scene.ingest((*it)->actions);
        } else {
            scene.ingest(actions);
        }
        const auto panels = scene.panels();
        plotting::PngOptions options;
        options.width = 960;
        options.height = 640;
        options.maximumPoints = 200000;
        options.maximumRasterOperations = 20000000;
        options.rows = options.columns = 1;
        for (const auto& panel : panels) {
            options.rows = std::max(options.rows, panel.row + panel.rowSpan);
            options.columns = std::max(options.columns, panel.column + panel.columnSpan);
        }
        const auto pixels = plotting::rasterRgb(panels, options);
        return QImage(pixels.data(), options.width, options.height, options.width * 3,
                      QImage::Format_RGB888).copy();
    } catch (const plotting::ExportError&) {
        return {};
    }
}

QColor tint(const QColor& base, const QColor& accent, qreal strength) {
    const auto blend = [strength](qreal from, qreal to) { return from + (to - from) * strength; };
    return QColor::fromRgbF(blend(base.redF(), accent.redF()),
                            blend(base.greenF(), accent.greenF()),
                            blend(base.blueF(), accent.blueF()));
}

class WorksheetPanel final : public QWidget {
public:
    enum class Role { Toolbar, Result };
    WorksheetPanel(Role role, QWidget* parent) : QWidget(parent), m_role(role) {}

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        const auto base = palette().color(QPalette::Base);
        if (m_role == Role::Toolbar) {
            const QColor accent(69, 109, 137);
            painter.fillRect(rect(), tint(base, accent, 0.09));
            painter.setPen(tint(base, accent, 0.23));
            painter.drawLine(0, height() - 1, width(), height() - 1);
            return;
        }
        const QColor accent(34, 125, 131);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setBrush(tint(base, accent, 0.09));
        painter.setPen(tint(base, accent, 0.22));
        painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 7, 7);
    }

private:
    Role m_role;
};

QString uuid() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }
QString id(const worksheet::Cell& cell) { return QString::fromStdString(cell.id); }
QByteArray hash(const QByteArray& bytes) {
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
}

QString editorText(const QByteArray& bytes) {
    auto text = QString::fromUtf8(bytes);
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    return text.replace(QChar('\r'), QChar('\n'));
}

QString sourceText(QTextCursor cursor) {
    QStringList lines;
    int position = cursor.selectionStart();
    const auto selected = cursor.selectedText().split(QChar::ParagraphSeparator);
    for (const auto& line : selected) {
        if (line == QString(QChar::ObjectReplacementCharacter)) {
            QTextCursor object(cursor.document());
            object.setPosition(position);
            object.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
            const auto format = object.charFormat();
            if (format.objectType() == mathObject) {
                const auto bytes = format.property(mathTreeProperty).toByteArray();
                lines.append(QString::fromStdString(worksheet::mathSource(worksheet::decodeMathInput(
                    std::string_view(bytes.constData(), bytes.size())),
                    format.boolProperty(legacyMathNamesProperty))));
            }
        } else {
            auto copy = line;
            copy.remove(QChar::ObjectReplacementCharacter);
            lines.append(copy);
        }
        position += static_cast<int>(line.size()) + 1;
    }
    return lines.join(QChar('\n'));
}

QTextCharFormat mathFormat(const QString& key, const worksheet::MathNode& input, bool legacyNames = false) {
    QTextCharFormat format;
    format.setObjectType(mathObject);
    format.setProperty(markerId, key);
    format.setProperty(mathTreeProperty, QByteArray::fromStdString(worksheet::encodeMathInput(input)));
    if (legacyNames) format.setProperty(legacyMathNamesProperty, true);
    return format;
}

void insertBoundary(QTextCursor& cursor, const QString& key, worksheet::CellKind kind) {
    QTextCharFormat format;
    format.setObjectType(markerObject);
    format.setProperty(markerId, key);
    format.setProperty(markerKind, static_cast<int>(kind));
    cursor.insertText(QString(QChar::ObjectReplacementCharacter), format);
}

QTextCharFormat boundaryFormat(const QTextBlock& block) {
    const auto first = block.begin();
    if (!first.atEnd()) {
        const auto fragment = first.fragment();
        if (fragment.charFormat().objectType() == markerObject) return fragment.charFormat();
    }
    return {};
}

QByteArray boundedRead(const QString& path) {
    QFile input(path);
    if (!input.open(QIODevice::ReadOnly)) throw std::runtime_error(input.errorString().toStdString());
    auto data = input.read(static_cast<qint64>(worksheet::maxFileBytes + 1));
    if (input.error() != QFileDevice::NoError) throw std::runtime_error(input.errorString().toStdString());
    if (data.size() > static_cast<qsizetype>(worksheet::maxFileBytes))
        throw std::runtime_error("Worksheet file exceeds its 4 MiB limit.");
    return data;
}

void atomicSave(const QString& path, const std::string& source) {
    QSaveFile output(path);
    if (!output.open(QIODevice::WriteOnly) ||
        output.write(source.data(), static_cast<qint64>(source.size())) != static_cast<qint64>(source.size()) ||
        !output.commit())
        throw std::runtime_error(output.errorString().toStdString());
}

class WorksheetHighlighter final : public QSyntaxHighlighter {
public:
    using QSyntaxHighlighter::QSyntaxHighlighter;
protected:
    void highlightBlock(const QString& text) override {
        // Comments cannot extend through execution boundaries. Narrative text
        // uses the document font and does not participate in the lexer.
        constexpr int narrativeState = 1 << 30;
        const auto boundary = boundaryFormat(currentBlock());
        if (boundary.hasProperty(markerId)) {
            setCurrentBlockState(boundary.intProperty(markerKind) == static_cast<int>(worksheet::CellKind::Narrative)
                ? narrativeState : 0);
            return;
        }
        if (previousBlockState() == narrativeState) {
            setCurrentBlockState(narrativeState);
            return;
        }
        SyntaxHighlightState state{previousBlockState()};
        const auto spans = SyntaxHighlighter::formatsForLine(text, state, 16384);
        setCurrentBlockState(state.blockState);
        for (const auto& span : spans) setFormat(span.offset, span.length, span.format);
    }
};
}

class WorksheetSurface final : public QTextEdit {
public:
    explicit WorksheetSurface(WorksheetEditor* sheet) : QTextEdit(sheet), m_sheet(sheet) {
        setObjectName(QStringLiteral("worksheetPage"));
        setCompactScrollBars(*this);
        setAcceptRichText(false);
        setAcceptDrops(false);
        setTabChangesFocus(false);
        setFrameShape(QFrame::NoFrame);
        document()->setDocumentMargin(pageInset);
        setLineWrapMode(QTextEdit::WidgetWidth);
        m_completions = new QCompleter(this);
        m_completions->setObjectName(QStringLiteral("worksheetCompletion"));
        m_completionModel = new QStringListModel(m_completions);
        m_completions->setModel(m_completionModel);
        m_completions->setWidget(this);
        m_completions->setCaseSensitivity(Qt::CaseInsensitive);
        m_completions->popup()->setObjectName(QStringLiteral("worksheetCompletionPopup"));
        connect(m_completions, qOverload<const QString&>(&QCompleter::activated), this,
                [this](const QString& choice) {
            auto cursor = textCursor();
            const auto typed = completionPrefix();
            if (!typed.isEmpty()) cursor.select(QTextCursor::WordUnderCursor);
            cursor.insertText(choice);
            setTextCursor(cursor);
        });
    }

    void protectedCut() { normalizeCursor(); cut(); }
    void protectedPaste() { normalizeCursor(); paste(); }

protected:
    QMimeData* createMimeDataFromSelection() const override {
        auto* mime = new QMimeData;
        mime->setText(sourceText(textCursor()));
        return mime;
    }

    void insertFromMimeData(const QMimeData* source) override {
        if (!source || !source->hasText()) return;
        normalizeCursor();
        auto text = source->text();
        text.remove(QChar::ObjectReplacementCharacter);
        if (text.size() <= static_cast<qsizetype>(worksheet::maxFileBytes)) insertPlainText(text);
    }

    void inputMethodEvent(QInputMethodEvent* event) override {
        if (!event->commitString().isEmpty()) normalizeCursor();
        QTextEdit::inputMethodEvent(event);
    }

    void contextMenuEvent(QContextMenuEvent* event) override {
        QMenu menu(this);
        menu.addAction(tr("Undo"), m_sheet, &WorksheetEditor::undo)->setEnabled(m_sheet->supportsUndo());
        menu.addAction(tr("Redo"), m_sheet, &WorksheetEditor::redo)->setEnabled(m_sheet->supportsRedo());
        menu.addSeparator();
        menu.addAction(tr("Cut"), m_sheet, &WorksheetEditor::cut)->setEnabled(textCursor().hasSelection());
        menu.addAction(tr("Copy"), m_sheet, &WorksheetEditor::copy)->setEnabled(textCursor().hasSelection());
        menu.addAction(tr("Paste"), m_sheet, &WorksheetEditor::paste)->setEnabled(canPaste());
        menu.addAction(tr("Select All"), m_sheet, &WorksheetEditor::selectAll);
        menu.addSeparator();
        menu.addAction(tr("Insert Code Group"), this, [this] { m_sheet->insert(worksheet::CellKind::Code); });
        menu.addAction(tr("Insert Text"), this, [this] { m_sheet->insert(worksheet::CellKind::Narrative); });
        menu.addAction(tr("Remove Group"), m_sheet, &WorksheetEditor::remove);
        menu.exec(event->globalPos());
    }

    void keyPressEvent(QKeyEvent* event) override {
        const int key = event->key();
        const bool enter = key == Qt::Key_Return || key == Qt::Key_Enter;
        if (m_completions->popup()->isVisible()) {
            if (enter || key == Qt::Key_Escape || key == Qt::Key_Tab || key == Qt::Key_Backtab) {
                event->ignore();
                return;
            }
            m_completions->popup()->hide();
        }
        if (key == Qt::Key_Space && event->modifiers() == Qt::ControlModifier) {
            showCompletion();
            event->accept();
            return;
        }
        if (key == Qt::Key_F12 && event->modifiers() == Qt::NoModifier) {
            auto cursor = textCursor();
            cursor.select(QTextCursor::WordUnderCursor);
            m_sheet->jumpToDefinition(cursor.selectedText());
            event->accept();
            return;
        }
        const auto modifiers = event->modifiers();
        if (enter && modifiers.testFlag(Qt::ControlModifier)) {
            if (modifiers.testFlag(Qt::AltModifier)) emit m_sheet->runToCursorRequested();
            else emit m_sheet->runRequested(modifiers.testFlag(Qt::ShiftModifier));
            event->accept();
            return;
        }
        const bool deleting = key == Qt::Key_Backspace || key == Qt::Key_Delete;
        if (deleting || enter || key == Qt::Key_Tab || event->matches(QKeySequence::Cut) ||
            event->matches(QKeySequence::Paste) || (!event->text().isEmpty() && event->text().at(0).isPrint())) {
            normalizeCursor();
            const int active = m_sheet->activeIndex();
            if (deleting && active >= 0 && !textCursor().hasSelection()) {
                const auto range = m_sheet->m_ranges.at(active);
                auto cursor = textCursor();
                const bool backwards = key == Qt::Key_Backspace;
                if (cursor.position() == (backwards ? range.start : range.end)) { event->accept(); return; }
                if (modifiers.testFlag(Qt::ControlModifier)) {
                    cursor.movePosition(backwards ? QTextCursor::PreviousWord : QTextCursor::NextWord,
                                        QTextCursor::KeepAnchor);
                    cursor.setPosition(std::clamp(cursor.position(), range.start, range.end), QTextCursor::KeepAnchor);
                    cursor.removeSelectedText();
                    event->accept();
                    return;
                }
            }
        }
        if (event->matches(QKeySequence::Cut) && !textCursor().hasSelection()) {
            event->accept();
            return;
        }
        QTextEdit::keyPressEvent(event);
    }

private:
    QString completionPrefix() const {
        const auto cursor = textCursor();
        static const QRegularExpression identifier(QStringLiteral("[A-Za-z_][A-Za-z_0-9]*$"));
        return identifier.match(cursor.block().text().left(cursor.positionInBlock())).captured();
    }

    void showCompletion() {
        const auto index = m_sheet->activeIndex();
        if (index < 0 || m_sheet->m_model.cells[index].kind != worksheet::CellKind::Code) return;
        normalizeCursor();
        static const auto builtins = [] {
            QStringList list;
            for (const auto& entry : runtime::help::entries())
                list += QString::fromUtf8(entry.names.data(), entry.names.size())
                    .split(QChar('|'), Qt::SkipEmptyParts);
            for (const auto* word : {"if", "else", "for", "while", "break", "continue", "return", "function",
                                     "native", "import", "as", "ode", "use_algebra", "true", "false", "end"})
                list.append(QString::fromLatin1(word));
            return list;
        }();
        auto names = builtins + m_sheet->checkedNames();
        names.removeDuplicates();
        names.sort(Qt::CaseInsensitive);
        m_completionModel->setStringList(names);
        m_completions->setCompletionPrefix(completionPrefix());
        if (!m_completions->completionCount()) return;
        auto rectangle = cursorRect();
        rectangle.setWidth(std::max(245, m_completions->popup()->sizeHintForColumn(0) + 24));
        m_completions->complete(rectangle);
        m_completions->popup()->setCurrentIndex(m_completions->completionModel()->index(0, 0));
    }

    void normalizeCursor() {
        const auto& ranges = m_sheet->m_ranges;
        if (ranges.isEmpty()) return;
        auto cursor = textCursor();
        auto endpoint = [&](int pos) {
            pos = std::clamp(pos, ranges.front().start, ranges.back().end);
            for (const auto& range : ranges)
                if (pos < range.start && pos >= range.marker) return range.start;
            return pos;
        };
        if (cursor.hasSelection()) {
            const int anchor = endpoint(cursor.anchor());
            const int position = endpoint(cursor.position());
            if (cursor.anchor() != anchor || cursor.position() != position) {
                cursor.setPosition(anchor);
                cursor.setPosition(position, QTextCursor::KeepAnchor);
                setTextCursor(cursor);
            }
        } else {
            const int position = endpoint(cursor.position());
            if (position != cursor.position()) {
                cursor.setPosition(position);
                setTextCursor(cursor);
            }
            const auto index = m_sheet->activeIndex();
            if (index >= 0) setCurrentCharFormat(QTextCharFormat());
        }
    }
    WorksheetEditor* m_sheet;
    QCompleter* m_completions = nullptr;
    QStringListModel* m_completionModel = nullptr;
};

class WorksheetBoundary final : public QObject, public QTextObjectInterface {
    Q_OBJECT
    Q_INTERFACES(QTextObjectInterface)
public:
    explicit WorksheetBoundary(WorksheetEditor* sheet) : QObject(sheet), m_sheet(sheet) {}

    QSizeF intrinsicSize(QTextDocument*, int, const QTextFormat& format) override {
        return m_sheet->boundarySize(format);
    }

    void drawObject(QPainter* painter, const QRectF& bounds, QTextDocument*, int,
                    const QTextFormat& format) override {
        const auto cell = format.stringProperty(markerId);
        if (cell.isEmpty() || format.objectType() == mathObject) return;
        const auto kind = static_cast<worksheet::CellKind>(format.intProperty(markerKind));
        const QPointF at(bounds.left(), bounds.bottom() - 8);
        painter->save();
        const auto palette = m_sheet->m_surface->palette();
        const auto base = palette.color(QPalette::Base);
        const bool code = kind == worksheet::CellKind::Code;
        painter->setPen(tint(base, palette.color(QPalette::Text), 0.17));
        painter->drawLine(at + QPointF(code ? 15 : 0, 0),
                          at + QPointF(std::max(15, m_sheet->m_surface->viewport()->width() - 2 * pageInset), 0));
        if (code) {
            painter->setRenderHint(QPainter::Antialiasing);
            painter->setPen(QPen(tint(base, palette.color(QPalette::Text), 0.62), 1.3,
                                 Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const QPointF chevron[]{at + QPointF(2, -3), at + QPointF(5, 0), at + QPointF(2, 3)};
            painter->drawPolyline(chevron, 3);
        }
        painter->restore();
    }
private:
    WorksheetEditor* m_sheet;
};

struct WorksheetEditor::InlineResult {
    QWidget* widget = nullptr;
    QVBoxLayout* layout = nullptr;
    QBoxLayout* content = nullptr;
    bool hasMath = false, recorded = false, livePlot = false;
    QVector<ImportedSourceSnapshot> importedSources;
    QToolButton* plot = nullptr;
    QLabel* stale = nullptr;
    std::vector<runtime::FigureAction> actions;
    std::shared_ptr<const runtime::WorksheetFigureFrame> figureFrame;
    FigureManager* figures=nullptr;
    MathResultsView* results=nullptr;
    QLabel* preview=nullptr;
    std::uint64_t displayOrder=0;
    QStringList liveDependencies;
    QVector<QPair<QString, language::SourceSpan>> declarations;
    int height = 0;
};

WorksheetEditor::WorksheetEditor(bool renderingEnabled, QWidget* parent)
    : QWidget(parent), m_session(uuid()), m_renderingEnabled(renderingEnabled) {
    setObjectName(QStringLiteral("worksheetEditor"));
    m_model.id = uuid().toStdString();
    m_model.cells.push_back({uuid().toStdString(), {}, worksheet::CellKind::Code, {}});

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto* toolbar = new WorksheetPanel(WorksheetPanel::Role::Toolbar, this);
    toolbar->setObjectName(QStringLiteral("worksheetToolbarPanel"));
    auto* toolbarLayout = new QVBoxLayout(toolbar);
    toolbarLayout->setContentsMargins(8, 4, 8, 5);
    auto* tools = new QToolBar(toolbar);
    tools->setObjectName(QStringLiteral("worksheetToolbar"));
    tools->setAccessibleName(tr("Worksheet commands"));
    tools->setMovable(false);
    tools->setFloatable(false);
    tools->setToolButtonStyle(Qt::ToolButtonTextOnly);
    tools->setStyleSheet(QStringLiteral(
        "QToolBar#worksheetToolbar { background: transparent; border: 0; padding: 0; spacing: 4px; }"));
    toolbarLayout->addWidget(tools);
    layout->addWidget(toolbar);

    const auto add = [this, tools](const QString& title, const QString& tip, auto callback) {
        auto* action = tools->addAction(title);
        action->setToolTip(tip);
        connect(action, &QAction::triggered, this, callback);
        return action;
    };
    const auto buttonFor = [tools](QAction* action, const QString& name) {
        auto* button = qobject_cast<QToolButton*>(tools->widgetForAction(action));
        if (button) button->setObjectName(name);
        return button;
    };
    add(tr("Run Group"), tr("Execute the group at the cursor (Ctrl+Enter)."), [this] { emit runRequested(false); });
    add(tr("Run to Cursor"), tr("Run from the beginning through the current group."),
        [this] { emit runToCursorRequested(); });
    add(tr("Run All"), tr("Run the entire sheet in a fresh session (Ctrl+Shift+Enter)."),
        [this] { emit runRequested(true); });
    add(tr("Stop"), tr("Stop the worksheet calculation."), [this] { emit stopRequested(); });
    m_backgroundJobs = add(tr("Jobs"), tr("Inspect or stop background jobs."), [this] { emit backgroundJobsRequested(); });
    buttonFor(m_backgroundJobs, QStringLiteral("worksheetBackgroundJobs"));
    add(tr("+ Code"), tr("Insert a code group below the current group."), [this] { insert(worksheet::CellKind::Code); });
    add(tr("+ Text"), tr("Insert a text group below the current group."), [this] { insert(worksheet::CellKind::Narrative); });
    auto* math = add(tr("+ Math"), tr("Start a new editable equation."), [this] { insertMath(); });
    buttonFor(math, QStringLiteral("worksheetInsertMath"));
    m_showSymbols = tools->addAction(tr("Symbols"));
    auto* showSymbols = m_showSymbols;
    showSymbols->setToolTip(tr("Show mathematical symbols and templates beside the worksheet."));
    showSymbols->setCheckable(true);
    showSymbols->setChecked(true);
    if (auto* button = buttonFor(showSymbols, QStringLiteral("worksheetShowSymbols")))
        connect(button, &QToolButton::toggled, showSymbols, &QAction::setChecked);
    add(tr("Clear Outputs"), tr("Clear the displayed worksheet results."), [this] { clearOutputs(); });
    add(tr("Export Code"), tr("Export the code as a Pentarnion script."), [this] { emit exportRequested(); });

    m_surface = new WorksheetSurface(this);
    auto fixed = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    fixed.setPointSizeF(editorPointSize(m_surface->font()));
    setEditorFont(fixed);
    auto* highlighter = new WorksheetHighlighter(m_surface->document());
    highlighter->setDocument(m_surface->document());
    auto* boundary = new WorksheetBoundary(this);
    m_surface->document()->documentLayout()->registerHandler(markerObject, boundary);
    m_surface->document()->documentLayout()->registerHandler(mathObject, boundary);
    m_surface->viewport()->installEventFilter(this);
    auto* page = new QHBoxLayout;
    page->setContentsMargins(0, 0, 0, 0);
    page->setSpacing(5);
    m_symbols = new WorksheetSymbolPanel(
        [this](const QString& symbol) { insertMathItem(symbol, false); },
        [this](const QString& type) { insertMathItem(type, true); }, this);
    page->addWidget(m_symbols);
    page->addWidget(m_surface, 1);
    layout->addLayout(page, 1);
    connect(showSymbols, &QAction::toggled, m_symbols, &QWidget::setVisible);
    connect(showSymbols, &QAction::toggled, this, &WorksheetEditor::markStateChanged);
    connect(m_symbols, &WorksheetSymbolPanel::expansionChanged, this, &WorksheetEditor::markStateChanged);
    connect(m_surface, &QTextEdit::textChanged, this, &WorksheetEditor::synchronizeDocument);
    connect(m_surface, &QTextEdit::copyAvailable, this, &WorksheetEditor::changed);
    connect(m_surface, &QTextEdit::undoAvailable, this, &WorksheetEditor::changed);
    connect(m_surface, &QTextEdit::redoAvailable, this, &WorksheetEditor::changed);
    connect(m_surface->verticalScrollBar(), &QScrollBar::valueChanged, this, &WorksheetEditor::queueLayout);
    connect(m_surface->document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged,
            this, &WorksheetEditor::queueLayout);

    m_watcher = new QFileSystemWatcher(this);
    connect(m_watcher, &QFileSystemWatcher::fileChanged, this, [this](const QString& path) {
        if (path != m_path) {
            invalidateImports();
            return;
        }
        bool changedOnDisk = true;
        try { changedOnDisk = hash(boundedRead(path)) != m_diskHash; }
        catch (const std::exception&) { /* Missing files also need manual resolution. */ }
        refreshWatchers();
        if (changedOnDisk) emit statusMessage(tr("The worksheet changed on disk. Save As keeps your current changes."));
    });
    buildDocument();
}

WorksheetEditor::~WorksheetEditor() {
    disconnect(m_surface, nullptr, this, nullptr);
    disconnect(m_surface->document()->documentLayout(), nullptr, this, nullptr);
    disconnect(m_watcher, nullptr, this, nullptr);
    m_surface->viewport()->removeEventFilter(this);
    m_surface->document()->documentLayout()->unregisterHandler(markerObject);
    m_surface->document()->documentLayout()->unregisterHandler(mathObject);
    resetOutputs();
}


bool WorksheetEditor::open(const QString& path, QString* error) {
    try {
        const auto bytes = boundedRead(path);
        auto model = worksheet::decode(std::string_view(bytes.constData(), bytes.size()));
        resetOutputs();
        if (!m_path.isEmpty() || m_runInFlight) retireSession();
        m_executionDirectory.clear();
        m_model = std::move(model);
        m_retiredJobSessions.clear();
        if (m_model.cells.empty())
            m_model.cells.push_back({uuid().toStdString(), {}, worksheet::CellKind::Code, {}});
        for (auto& cell : m_model.cells) {
            if (!cell.math) cell.source = editorText(QByteArray::fromStdString(cell.source)).toUtf8().toStdString();
            m_execution = std::max(m_execution, cell.history.execution);
        }
        m_savedCells = m_model.cells;
        resetPath(path, hash(bytes));
        buildDocument();
        restoreRecordings();
        restoreInteractivePanels();
        restoreViewState();
        m_savedViewState=captureViewState();
        m_stateDirty=false;
        if(m_model.ignoredRecordings)
            emit statusMessage(tr("Some recorded outputs could not be restored. Worksheet source was recovered."));
        return true;
    } catch (const std::exception& problem) {
        if (error) *error = QString::fromUtf8(problem.what());
        return false;
    }
}

bool WorksheetEditor::save(const QString& selected, bool overwrite, QString* error) {
    try {
        const QFileInfo file(selected);
        const auto path = file.exists() ? file.canonicalFilePath() : file.absoluteFilePath();
        if (selected.isEmpty() || file.suffix().compare(QStringLiteral("pw"), Qt::CaseInsensitive) != 0)
            throw std::runtime_error("Choose a .pw worksheet filename.");
        if (path == m_path) {
            if (hash(boundedRead(path)) != m_diskHash)
                throw std::runtime_error("The worksheet changed on disk. Use Save As to keep your current edits.");
        } else if (file.exists() && !overwrite) {
            throw std::runtime_error("The destination already exists.");
        }
        const bool changedBase = m_path.isEmpty() && !m_executionDirectory.isEmpty() &&
            QDir(m_executionDirectory) != QFileInfo(path).dir();
        const bool moved = (!m_path.isEmpty() && m_path != path) || changedBase;
        auto output = m_model;
        output.viewState=captureViewState();
        if (moved) for (auto& cell : output.cells)
            if (cell.history.execution) cell.history.status = "stale";
        std::string source;
        try {
            source=worksheet::encode(output);
        } catch(const std::runtime_error& problem) {
            if(std::string_view(problem.what())!="Worksheet exceeds the 4 MiB output limit.")throw;
            const bool hadJobs=!output.backgroundJobs.empty();
            if(hadJobs) {
                output.backgroundJobs.clear();
                try {
                    source=worksheet::encode(output);
                } catch(const std::runtime_error& shortProblem) {
                    if(std::string_view(shortProblem.what())!="Worksheet exceeds the 4 MiB output limit.")throw;
                }
                if(!source.empty())emit statusMessage(tr("Worksheet saved without background job summaries to fit the file limit."));
            }
            if(source.empty()) {
                bool hadRecordings=false;
                for(auto& cell:output.cells)if(cell.recorded) {
                    hadRecordings=true;
                    cell.recorded.reset();
                }
                if(!hadRecordings)throw;
                source=worksheet::encode(output);
                emit statusMessage(hadJobs ? tr("Worksheet saved without recorded outputs and job summaries to fit the file limit.")
                                           : tr("Worksheet saved without recorded outputs to fit the file limit."));
            }
        }
        atomicSave(path, source);
        m_savedCells=std::move(output.cells);
        m_savedViewState=*output.viewState;
        m_stateDirty=false;
        resetPath(path, hash(QByteArray::fromStdString(source)));
        if (moved) invalidateFrom(0);
        emit changed();
        return true;
    } catch (const std::exception& problem) {
        if (error) *error = QString::fromUtf8(problem.what());
        return false;
    }
}

bool WorksheetEditor::exportCode(const QString& path, bool overwrite, QString* error) const {
    try {
        const QFileInfo file(path);
        if (file.suffix().compare(QStringLiteral("p"), Qt::CaseInsensitive) != 0)
            throw std::runtime_error("Choose a .p program filename.");
        if (file.exists() && !overwrite) throw std::runtime_error("The destination already exists.");
        atomicSave(path, worksheet::exportSource(m_model));
        return true;
    } catch (const std::exception& problem) {
        if (error) *error = QString::fromUtf8(problem.what());
        return false;
    }
}

std::unique_ptr<QTextDocument> WorksheetEditor::printSnapshot() const {
    constexpr int imageScale = 3;
    constexpr qreal preferredFormulaWidth = 580;
    constexpr qsizetype imageBudget = 96 * 1024 * 1024;
    auto document = std::make_unique<QTextDocument>();
    document->setUndoRedoEnabled(false);
    document->setMetaInformation(QTextDocument::DocumentTitle,
        m_path.isEmpty() ? tr("Untitled worksheet") : QFileInfo(m_path).fileName());
    document->setProperty("worksheetPrint", true);
    QFont bodyFont;
    bodyFont.setFamilies({QStringLiteral("Segoe UI"), QStringLiteral("Arial"), QStringLiteral("DejaVu Sans")});
    bodyFont.setStyleHint(QFont::SansSerif);
    bodyFont.setPointSizeF(10.5);
    document->setDefaultFont(bodyFont);
    QFont codeFont;
    codeFont.setFamilies({QStringLiteral("Consolas"), QStringLiteral("DejaVu Sans Mono"), QStringLiteral("Courier New")});
    codeFont.setStyleHint(QFont::Monospace);
    codeFont.setPointSizeF(std::clamp(editorPointSize(m_surface->font()), 8.0, 12.0));
    auto mathFont = bodyFont;
    mathFont.setPointSizeF(12);
    auto highResolutionMathFont = mathFont;
    highResolutionMathFont.setPointSizeF(mathFont.pointSizeF() * imageScale);
    QTextCharFormat textStyle, codeStyle, labelStyle, noticeStyle;
    textStyle.setForeground(Qt::black);
    codeStyle = textStyle;
    codeStyle.setFont(codeFont);
    labelStyle = textStyle;
    labelStyle.setFontWeight(QFont::DemiBold);
    noticeStyle = textStyle;
    noticeStyle.setForeground(QColor(82, 82, 82));
    noticeStyle.setFontItalic(true);

    QTextCursor cursor(document.get());
    bool first = true;
    int assetId = 0;
    qsizetype remainingImageBytes = imageBudget;
    const auto block = [&](qreal space, Qt::Alignment alignment = Qt::AlignLeft) {
        QTextBlockFormat format;
        format.setAlignment(alignment);
        format.setTopMargin(first ? 0 : space);
        if (first) cursor.setBlockFormat(format);
        else cursor.insertBlock(format, textStyle);
        first = false;
    };
    const auto text = [&](const QString& value, const QTextCharFormat& style, qreal space) {
        if (value.isEmpty()) return;
        block(space);
        bool subsequent = false;
        for (const auto line : QStringView(value).split(QLatin1Char('\n'))) {
            if (subsequent) block(0);
            cursor.insertText(line.toString(), style);
            subsequent = true;
        }
    };
    const auto picture = [&](const QImage& image, const QSizeF& size, const QString& alt, qreal space) {
        if (image.isNull() || image.sizeInBytes() > remainingImageBytes) return false;
        remainingImageBytes -= image.sizeInBytes();
        const auto name = QStringLiteral("penta-worksheet-print:/%1.png").arg(++assetId);
        document->addResource(QTextDocument::ImageResource, QUrl(name), image);
        QTextImageFormat format;
        format.setName(name);
        format.setWidth(size.width());
        format.setHeight(size.height());
        format.setProperty(QTextFormat::ImageAltText, alt);
        block(space, Qt::AlignHCenter);
        cursor.insertImage(format);
        return true;
    };
    const auto formula = [&](const QImage& image, const QString& fallback, qreal space) {
        QSizeF size = QSizeF(image.size()) / imageScale;
        // Keep ordinary matrices and long equations on the page. Fall back to
        // wrapping their complete transcript when fitting would make them tiny.
        if (size.width() <= preferredFormulaWidth * 1.5 && size.height() <= 650) {
            if (size.width() > preferredFormulaWidth) size *= preferredFormulaWidth / size.width();
            if (picture(image, size, fallback, space)) return;
        }
        text(fallback, codeStyle, space);
    };
    const auto resultBody = [&](const QString& plain, const QString& latex, qreal space) {
        if (latex.isEmpty()) text(plain, textStyle, space);
        else formula(renderMathematicalResult(latex, highResolutionMathFont, Qt::black),
                     plain.isEmpty() ? latex : plain, space);
    };

    for (const auto& cell : m_model.cells) {
        if (cell.math) {
            const auto* input = &*cell.math;
            if (input->kind == "code-lines" && !input->children.empty()) {
                for (std::size_t line = 0; line + 1 < input->children.size(); ++line)
                    text(QString::fromStdString(input->children[line].text), codeStyle, line == 0 ? 12 : 0);
                input = &input->children.back();
            }
            formula(renderWorksheetMathInput(*input, mathFont, imageScale),
                    QString::fromStdString(worksheet::mathSource(*input, cell.legacyMathNames)), 12);
        } else {
            const auto source = QString::fromStdString(cell.source);
            text(source, cell.kind == worksheet::CellKind::Code ? codeStyle : textStyle, 12);
        }

        const auto* output = m_outputs.value(id(cell));
        if (!output || (!output->results && !output->preview && !output->figureFrame && output->actions.empty())) continue;
        if (cell.history.status == "stale" || output->recorded || output->livePlot)
            text(output->livePlot ? tr("Live plot · calculation in progress") : output->stale->text(), noticeStyle, 6);

        if (output->results) output->results->visitOutputs([&](const runtime::OutputEvent& event) {
            text(QString::fromStdString(event.label), labelStyle, 6);
            auto plain = QString::fromStdString(event.text);
            // The runtime transcript can repeat details under their own heading.
            for (auto view = event.views.rbegin(); view != event.views.rend(); ++view) {
                const auto suffix = QStringLiteral("\n%1:\n%2").arg(QString::fromStdString(view->title),
                                                                    QString::fromStdString(view->text));
                if (plain.endsWith(suffix)) plain.chop(suffix.size());
            }
            resultBody(plain, QString::fromStdString(event.latex), 4);
            if (event.numericApproximationShown && !event.numericApproximation.empty()) {
                const auto latex = QString::fromStdString(event.numericApproximationLatex);
                resultBody(QStringLiteral("≈ ") + QString::fromStdString(event.numericApproximation),
                           latex.isEmpty() ? latex : QStringLiteral("\\approx ") + latex, 4);
            }
            for (const auto& view : event.views) {
                text(QString::fromStdString(view.title), labelStyle, 4);
                resultBody(QString::fromStdString(view.text), QString::fromStdString(view.latex), 4);
            }
        });

        if (output->preview || output->figureFrame || !output->actions.empty()) {
            const auto image = output->preview ? output->preview->pixmap().toImage()
                                               : printPlot(output->figureFrame.get(), output->actions);
            QSizeF size = image.size();
            if (size.width() > 480) size *= 480 / size.width();
            if (!picture(image, size, tr("Worksheet plot"), 6))
                text(tr("Plot preview unavailable."), noticeStyle, 6);
        }
    }
    document->setModified(false);
    return document;
}

void WorksheetEditor::adoptRenamedPath(const QString& path) {
    if (m_path == path) return;
    resetPath(path, m_diskHash);
    invalidateFrom(0);
    emit changed();
}

void WorksheetEditor::resetPath(QString path, QByteArray diskHash) {
    m_path = std::move(path);
    m_diskHash = std::move(diskHash);
    refreshWatchers();
}

void WorksheetEditor::refreshWatchers() {
    QStringList paths;
    if (!m_path.isEmpty() && QFileInfo::exists(m_path)) paths.append(m_path);
    for (const auto& cell : m_model.cells) {
        const auto* result = m_outputs.value(id(cell));
        if (!result || (cell.history.status == "stale" && !result->livePlot)) continue;
        for (const auto& path : result->liveDependencies) {
            if (!paths.contains(path) && QFileInfo::exists(path)) paths.append(path);
            if (paths.size() >= 256) break;
        }
        if (paths.size() >= 256) break;
    }
    const auto watched = m_watcher->files();
    for (const auto& path : watched) if (!paths.contains(path)) m_watcher->removePath(path);
    for (const auto& path : paths) if (!watched.contains(path)) m_watcher->addPath(path);
}

int WorksheetEditor::position(const QString& cellId) const {
    const auto at = std::find_if(m_model.cells.begin(), m_model.cells.end(),
                                 [&](const auto& cell) { return id(cell) == cellId; });
    return at == m_model.cells.end() ? -1 : static_cast<int>(at - m_model.cells.begin());
}

int WorksheetEditor::activeIndex() const {
    const auto cursor = m_surface->textCursor().position();
    int index = 0;
    while (index < m_ranges.size() && m_ranges[index].end < cursor) ++index;
    return std::min(index, static_cast<int>(m_ranges.size()) - 1);
}

QTextEdit* WorksheetEditor::activeEditor() const { return m_surface; }

bool WorksheetEditor::isModified() const {
    return m_path.isEmpty() || !std::equal(m_model.cells.begin(), m_model.cells.end(),
        m_savedCells.begin(), m_savedCells.end(), [](const auto& left, const auto& right) {
            return left.id == right.id && left.kind == right.kind && left.source == right.source && left.math == right.math;
        });
}

worksheet::ViewState WorksheetEditor::captureViewState() const {
    worksheet::ViewState state;
    state.symbolsVisible=m_showSymbols->isChecked();
    state.expandedSymbols.clear();
    for(const auto& section:m_symbols->expandedSections())
        state.expandedSymbols.push_back(section.toStdString());
    if(const auto index=activeIndex();index>=0) {
        const auto& range=m_ranges[index];
        state.activeCell=range.id.toStdString();
        state.cursorOffset=std::clamp(m_surface->textCursor().position(),range.start,range.end)-range.start;
    }
    state.verticalScroll=m_restoreScroll.value_or(m_surface->verticalScrollBar()->value());
    return state;
}

void WorksheetEditor::restoreViewState() {
    const auto state=m_model.viewState.value_or(worksheet::ViewState{});
    const QSignalBlocker quiet(m_showSymbols);
    m_showSymbols->setChecked(state.symbolsVisible);
    m_symbols->setVisible(state.symbolsVisible);
    QStringList expanded;
    for(const auto& section:state.expandedSymbols)expanded.append(QString::fromStdString(section));
    m_symbols->setExpandedSections(expanded);
    if(const auto index=position(QString::fromStdString(state.activeCell));index>=0) {
        const auto& range=m_ranges[index];
        auto cursor=m_surface->textCursor();
        cursor.setPosition(range.start+std::min(state.cursorOffset,range.end-range.start));
        m_surface->setTextCursor(cursor);
    }
    m_restoreScroll=state.verticalScroll;
    queueLayout();
}

bool WorksheetEditor::hasUnsavedState() const {
    return m_stateDirty||captureViewState()!=m_savedViewState;
}

void WorksheetEditor::markStateChanged() {
    if(m_stateDirty)return;
    m_stateDirty=true;
    emit worksheetStateChanged();
}

bool WorksheetEditor::supportsUndo() const { return m_surface->document()->isUndoAvailable(); }
bool WorksheetEditor::supportsRedo() const { return m_surface->document()->isRedoAvailable(); }
WorksheetEquationEdit* WorksheetEditor::activeEquationEditor() const {
    auto* focus = QApplication::focusWidget();
    if (auto* math = qobject_cast<WorksheetEquationEdit*>(focus); math && isAncestorOf(math))
        return math;
    // A toolbar or popup can temporarily take focus during an Edit action.
    if (focus && !qobject_cast<QMenu*>(focus) && !qobject_cast<QToolButton*>(focus)) return nullptr;
    const auto index = activeIndex();
    if (index < 0 || m_ranges.at(index).id != m_lastEquationGroup) return nullptr;
    const auto* input = m_mathInputs.value(m_lastEquationGroup);
    return input ? input->equationEditor() : nullptr;
}

bool WorksheetEditor::hasSelection() const {
    if (const auto* math = activeEquationEditor()) return math->hasSelection();
    return m_surface->textCursor().hasSelection();
}
void WorksheetEditor::undo() { m_surface->undo(); }
void WorksheetEditor::redo() { m_surface->redo(); }
void WorksheetEditor::cut() {
    if (auto* math = activeEquationEditor()) math->cutSelection();
    else m_surface->protectedCut();
}
void WorksheetEditor::copy() {
    if (auto* math = activeEquationEditor()) math->copySelection();
    else m_surface->copy();
}
void WorksheetEditor::paste() {
    if (auto* math = activeEquationEditor()) math->paste();
    else m_surface->protectedPaste();
}
void WorksheetEditor::selectAll() {
    if (auto* math = activeEquationEditor()) math->selectAll();
    else m_surface->selectAll();
}

void WorksheetEditor::buildDocument() {
    {
        const QScopedValueRollback rebuilding(m_rebuilding, true);
        m_surface->setUndoRedoEnabled(false);
        m_surface->clear();
        QTextCursor cursor(m_surface->document());
        for (const auto& cell : m_model.cells) {
            insertBoundary(cursor, id(cell), cell.kind);
            const QTextCharFormat format;
            cursor.insertBlock(QTextBlockFormat(), format);
            if (cell.math) cursor.insertText(QString(QChar::ObjectReplacementCharacter), mathFormat(id(cell), *cell.math, cell.legacyMathNames));
            else cursor.insertText(editorText(QByteArray::fromStdString(cell.source)), format);
            cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());
        }
        insertBoundary(cursor, {}, worksheet::CellKind::Code);
        m_surface->setUndoRedoEnabled(true);
    }
    synchronizeDocument();
    if (!m_ranges.isEmpty()) {
        auto cursor = m_surface->textCursor();
        cursor.setPosition(m_ranges.front().start);
        m_surface->setTextCursor(cursor);
    }
}

void WorksheetEditor::synchronizeDocument() {
    if (m_rebuilding) return;
    const QScopedValueRollback rebuilding(m_rebuilding, true);
    auto* document = m_surface->document();
    QVector<GroupRange> ranges;
    std::vector<worksheet::Cell> next;
    QHash<QString, QString> previousByMarker;
    int end = -1;
    qsizetype bytes = 0;
    QString previous;
    for (auto block = document->begin(); block.isValid(); block = block.next()) {
        const auto format = boundaryFormat(block);
        if (!format.hasProperty(markerId)) continue;
        if (block.length() != 2) break;
        const auto key = format.stringProperty(markerId);
        previousByMarker.insert(key, previous);
        if (!ranges.isEmpty()) {
            auto& range = ranges.back();
            range.end = block.position() - 1;
            if (range.end < range.start) break;
            QTextCursor cursor(document);
            cursor.setPosition(range.start);
            cursor.setPosition(range.end, QTextCursor::KeepAnchor);
            auto& cell = next.back();
            const auto first = document->findBlock(range.start).begin();
            const auto object = first.atEnd() ? QTextCharFormat() : first.fragment().charFormat();
            if (object.objectType() == mathObject) {
                if (range.end != range.start + 1 || object.stringProperty(markerId) != range.id ||
                    cursor.selectedText() != QString(QChar::ObjectReplacementCharacter)) break;
                const auto data = object.property(mathTreeProperty).toByteArray();
                try {
                    cell.math = worksheet::decodeMathInput(std::string_view(data.constData(), data.size()));
                    cell.legacyMathNames = object.boolProperty(legacyMathNamesProperty);
                    cell.source = worksheet::mathSource(*cell.math, cell.legacyMathNames);
                } catch (const std::exception&) {
                    break;
                }
            } else {
                if (cursor.selectedText().contains(QChar::ObjectReplacementCharacter)) break;
                cell.source = sourceText(cursor).toUtf8().toStdString();
            }
            const auto sourceSize = static_cast<qsizetype>(cell.source.size());
            bytes += sourceSize;
            if (sourceSize > static_cast<qsizetype>(worksheet::maxCellBytes) ||
                bytes > static_cast<qsizetype>(worksheet::maxFileBytes)) break;
        }
        if (key.isEmpty()) {
            end = block.next().isValid() ? -1 : block.position();
            break;
        }
        if ((!ranges.isEmpty() && !ranges.back().id.isEmpty() &&
             ranges.back().id == key) || ranges.size() >= static_cast<qsizetype>(worksheet::maxCells))
            break;
        if (ranges.isEmpty() && block.position() != 0) break;
        const int prior = position(key);
        const auto kind = static_cast<worksheet::CellKind>(format.intProperty(markerKind));
        ranges.append({key, block.position(), block.next().position(), -1});
        next.push_back({key.toStdString(), {}, kind, prior < 0 ? worksheet::Provenance{} : m_model.cells[prior].history});
        previous = key;
    }
    if (end < 0 || ranges.isEmpty()) {
        if (m_surface->document()->isUndoAvailable()) m_surface->undo();
        emit statusMessage(tr("The worksheet edit exceeded a size limit or crossed a protected boundary."));
        return;
    }

    int firstChanged = -1;
    bool structureChanged = m_model.cells.size() != next.size();
    const auto common = std::min(m_model.cells.size(), next.size());
    for (std::size_t i = 0; i < common; ++i) {
        const auto& a = m_model.cells[i];
        const auto& b = next[i];
        const bool changedGroup = a.id != b.id || a.kind != b.kind;
        structureChanged |= changedGroup;
        if (firstChanged<0 && (changedGroup ||
            (a.kind == worksheet::CellKind::Code && (a.source != b.source || a.math != b.math))))
            firstChanged=static_cast<int>(i);
    }
    if (firstChanged < 0 && m_model.cells.size() != next.size()) firstChanged = static_cast<int>(common);

    for(auto& cell:next)if(const int prior=position(id(cell));prior>=0)
        cell.recorded=std::move(m_model.cells[prior].recorded);
    const bool changesExecutedStructure=structureChanged&&firstChanged>=0&&
        std::ranges::any_of(m_model.cells.begin()+firstChanged,m_model.cells.end(),
            [](const auto& cell) {return cell.history.execution!=0;});
    m_model.cells = std::move(next);
    m_ranges = std::move(ranges);
    m_endMarker = end;
    m_previousByMarker.swap(previousByMarker);
    if (!m_outputs.empty()) {
        // A result is laid out in the next group's boundary. A structural edit
        // can move it without changing its height, so invalidate both affected
        // boundaries before Qt places the cursor using their cached sizes.
        const auto refreshBoundary = [&](const QString& markerId, int offset) {
            const auto oldPredecessor = previousByMarker.value(markerId);
            const auto newPredecessor = m_previousByMarker.value(markerId);
            if (oldPredecessor == newPredecessor) return;
            const auto* oldOutput = m_outputs.value(oldPredecessor);
            const auto* newOutput = m_outputs.value(newPredecessor);
            if ((oldOutput && oldOutput->height > 0) || (newOutput && newOutput->height > 0))
                document->markContentsDirty(offset, 1);
        };
        for (const auto& range : m_ranges) refreshBoundary(range.id, range.marker);
        refreshBoundary({}, m_endMarker);
    }
    updateMathInputs();
    const auto keys = m_outputs.keys();
    for (const auto& key : keys)
        if (position(key) < 0) replaceOutput(key);
    if (firstChanged >= 0) {
        ++m_revision;
        const bool changesRun=m_runInFlight&&!accepts(m_lastRunGroup);
        if(changesRun||changesExecutedStructure||(!m_runInFlight&&structureChanged))retireSession();
        invalidateFrom(firstChanged, false);
    }
    queueLayout();
    emit changed();
}

void WorksheetEditor::insert(worksheet::CellKind kind, const std::optional<worksheet::MathNode>& math) {
    if (m_ranges.size() >= static_cast<qsizetype>(worksheet::maxCells)) {
        emit statusMessage(tr("A worksheet can contain at most 128 groups."));
        return;
    }
    const auto next = activeIndex() + 1;
    const auto boundary = next < m_ranges.size() ? m_ranges[next].marker : m_endMarker;
    QTextCursor cursor(m_surface->document());
    cursor.setPosition(boundary);
    cursor.beginEditBlock();
    const auto key = uuid();
    insertBoundary(cursor, key, kind);
    cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());
    if (math) cursor.insertText(QString(QChar::ObjectReplacementCharacter), mathFormat(key, *math));
    cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());
    cursor.endEditBlock();
    const auto inserted = position(key);
    if (inserted < 0) return;
    m_restoreScroll.reset();
    cursor.setPosition(m_ranges[inserted].start);
    m_surface->setTextCursor(cursor);
    m_surface->setFocus();
    m_surface->ensureCursorVisible();
}

void WorksheetEditor::remove() {
    const int index = activeIndex();
    if (index < 0) return;
    QTextCursor cursor(m_surface->document());
    if (m_ranges.size() == 1) {
        cursor.setPosition(m_ranges[index].start);
        cursor.setPosition(m_ranges[index].end, QTextCursor::KeepAnchor);
    } else {
        cursor.setPosition(m_ranges[index].marker);
        cursor.setPosition(index + 1 < m_ranges.size() ? m_ranges[index + 1].marker : m_endMarker,
                           QTextCursor::KeepAnchor);
    }
    cursor.removeSelectedText();
    cursor.setPosition(m_ranges[std::min(index, static_cast<int>(m_ranges.size()) - 1)].start);
    m_surface->setTextCursor(cursor);
    m_surface->setFocus();
}

#include "worksheet_graphical_integration.inc"
#include "worksheet_controls_ui.inc"

void WorksheetEditor::retireSession() {
    for(const auto& key:m_outputs.keys())
        if(const auto* output=m_outputs.value(key);output&&output->livePlot)replaceOutput(key);
    m_retiredJobSessions.prepend(m_session);
    if(m_retiredJobSessions.size()>128)m_retiredJobSessions.removeLast();
    emit sessionRetired(m_session);
    m_session = uuid();
    std::erase_if(m_model.controls,[this](const auto& panel) {
        return position(QString::fromStdString(panel.cell))<0;
    });
    restoreInteractivePanels();
    setBackgroundJobCount(0);
}

void WorksheetEditor::setBackgroundJobCount(std::size_t count) {
    const auto label=count ? tr("Jobs (%1)").arg(count) : tr("Jobs");
    if (m_backgroundJobs->text()!=label) m_backgroundJobs->setText(label);
}

bool WorksheetEditor::navigateBackgroundCell(const QString& id) {
    const auto index=position(id);
    if(index<0)return false;
    SourceSnapshot snapshot;
    snapshot.worksheetCell=id;
    snapshot.source=QByteArray::fromStdString(m_model.cells.at(index).source);
    navigate(snapshot,{0,0});
    return true;
}

namespace {
std::string boundedJobText(const std::string& text, std::size_t limit) {
    auto utf8=QString::fromStdString(text).toUtf8();
    if(static_cast<std::size_t>(utf8.size())<=limit)return utf8.toStdString();
    auto cutoff=static_cast<qsizetype>(limit-3);
    while(cutoff>0&&(static_cast<unsigned char>(utf8.at(cutoff))&0xc0)==0x80)--cutoff;
    utf8.truncate(cutoff);
    utf8.append("...");
    return utf8.toStdString();
}
}

void WorksheetEditor::recordBackgroundJobs(const std::vector<runtime::BackgroundJobSnapshot>& observed) {
    auto records=m_model.backgroundJobs;
    for(const auto& job:observed) {
        const auto origin=QString::fromStdString(job.origin.document);
        if(job.origin.cell.empty() || (m_session!=origin && !m_retiredJobSessions.contains(origin)))continue;
        worksheet::RecordedJob row;
        row.id=job.id;
        row.worksheetId=m_model.id;
        row.session=job.origin.session;
        row.document=job.origin.document;
        row.cell=job.origin.cell;
        row.revision=job.origin.revision;
        row.sourceHash=job.sourceHash;
        row.worksheetInputHash=job.origin.worksheetInputHash;
        row.sourceIdentity=boundedJobText(job.sourceIdentity,worksheet::maxJobIdentityBytes);
        const bool succeeded=job.state=="succeeded"||job.state=="completed";
        const bool terminal=succeeded||job.state=="failed"||job.state=="cancelled";
        row.state=succeeded?"completed":terminal?job.state:"interrupted";
        row.workers=job.workers;
        if(terminal) {
            row.elapsedSeconds=job.elapsedSeconds;
            row.result=boundedJobText(job.result,worksheet::maxJobDisplayBytes);
            row.error=boundedJobText(job.error,worksheet::maxJobDisplayBytes);
            static_assert(worksheet::maxJobTypedResultBytes==runtime::maxArchivedJobResultBytes);
            if(succeeded)row.typedResult=job.typedResult;
            const auto& stats=job.telemetry;
            if(stats.operations||stats.workItemsTotal||stats.peakRetainedBytes||stats.workersGranted||
               stats.nativeOperations||stats.compilationSeconds>0||stats.taskWaitSeconds>0||stats.resultQueueWaitSeconds>0)
                row.telemetry=worksheet::RecordedJobTelemetry{stats.operations,stats.workItemsTotal,
                    stats.workItemsSucceeded,stats.peakRetainedBytes,stats.workItemsFailed,
                    stats.workItemsCancelled,stats.resultQueueHighWater,stats.workersRequested,
                    stats.workersGranted,stats.workersPeak,stats.nativeOperations,stats.compilationSeconds,
                    stats.taskWaitSeconds,stats.resultQueueWaitSeconds};
        }
        const auto prior=std::ranges::find_if(records,[&](const auto& existing) {
            return existing.id==row.id&&existing.session==row.session&&existing.document==row.document;
        });
        if(prior==records.end()) {
            const auto window=std::string_view(row.session).substr(0,row.session.find('/'));
            const auto next=std::ranges::find_if(records,[&](const auto& existing) {
                return std::string_view(existing.session).substr(0,existing.session.find('/'))==window&&
                       existing.id>row.id;
            });
            records.insert(next,std::move(row));
        }
        else if(prior->state=="interrupted"||terminal)*prior=std::move(row);
    }
    if(records.size()>worksheet::maxRecordedJobs)
        records.erase(records.begin(),records.end()-worksheet::maxRecordedJobs);
    worksheet::trimTypedJobHistory(records);
    if(records!=m_model.backgroundJobs) {
        m_model.backgroundJobs=std::move(records);
        markStateChanged();
    }
}

bool WorksheetEditor::isRecordedBackgroundJobCurrent(const worksheet::RecordedJob& job) const {
    if(job.worksheetId!=m_model.id||job.sourceHash.empty())return false;
    const auto at=position(QString::fromStdString(job.cell));
    return at>=0 && hash(QByteArray::fromStdString(m_model.cells.at(at).source)).toStdString()==job.sourceHash &&
        (job.worksheetInputHash.empty() ||
             (job.worksheetInputHash==resultContextHash(at,false).toStdString() &&
              m_model.cells.at(at).history.status!="stale"));
}

bool WorksheetEditor::isBackgroundJobSourceCurrent(const runtime::BackgroundJobSnapshot& job) const {
    if(job.origin.document!=m_session.toStdString())return false;
    const auto at=position(QString::fromStdString(job.origin.cell));
    if(at<0||hash(QByteArray::fromStdString(m_model.cells.at(at).source)).toStdString()!=job.sourceHash)return false;
    if(job.origin.worksheetInputHash.empty())return job.origin.revision==std::to_string(m_revision);
    return job.origin.worksheetInputHash==resultContextHash(at,false).toStdString() &&
        m_model.cells.at(at).history.status!="stale";
}

SourceSnapshot WorksheetEditor::archivedJobDestination() const {
    SourceSnapshot result;
    result.path=m_path;
    result.revision=m_revision;
    result.worksheetSession=m_session;
    result.algebraId=QString::fromStdString(m_model.algebra);
    result.languageVersion=QString::fromStdString(m_model.language);
    result.gamma=m_model.gamma;
    return result;
}

bool WorksheetEditor::acceptsArchivedJobDestination(const SourceSnapshot& snapshot) const {
    return snapshot.worksheetSession==m_session && snapshot.revision==m_revision &&
        snapshot.algebraId==QString::fromStdString(m_model.algebra) && snapshot.gamma==m_model.gamma;
}

void WorksheetEditor::invalidateFrom(int first, bool retire) {
    for (int i = first; i < static_cast<int>(m_model.cells.size()); ++i)
        if (auto& history = m_model.cells.at(i).history; history.execution) history.status = "stale";
    if (retire) {
        ++m_revision;
        retireSession();
    }
    queueLayout();
}

void WorksheetEditor::invalidateImports() {
    invalidateFrom(0);
    refreshWatchers();
    emit statusMessage(tr("A worksheet import changed. Run All to rebuild the session."));
}

void WorksheetEditor::dependencyChanged(const QString& path) {
    if (path.isEmpty()) return;
    for (auto* result : m_outputs) {
        if (result->liveDependencies.contains(path)) {
            invalidateImports();
            return;
        }
    }
}

QVector<SourceSnapshot> WorksheetEditor::snapshots(bool all) const {
    const auto index = activeIndex();
    return all ? snapshots(0, static_cast<int>(m_model.cells.size()) - 1) : snapshots(index, index);
}

QVector<SourceSnapshot> WorksheetEditor::snapshotsThroughCursor() const {
    return snapshots(0, activeIndex());
}

QVector<SourceSnapshot> WorksheetEditor::snapshots(int first, int last) const {
    QStringList codeCells;
    for (const auto& cell : m_model.cells)
        if (cell.kind == worksheet::CellKind::Code) codeCells.append(id(cell));
    QVector<SourceSnapshot> result;
    for (int index = std::max(0, first); index <= last; ++index) {
        const auto& cell = m_model.cells.at(index);
        if (cell.kind != worksheet::CellKind::Code) continue;
        SourceSnapshot snapshot;
        snapshot.revision = m_revision;
        snapshot.path = m_path;
        snapshot.source = QByteArray::fromStdString(cell.source);
        snapshot.diskHash = m_diskHash;
        snapshot.algebraId = QString::fromStdString(m_model.algebra);
        snapshot.languageVersion = QString::fromStdString(m_model.language);
        snapshot.gamma = m_model.gamma;
        snapshot.worksheetSession = m_session;
        snapshot.worksheetCell = id(cell);
        snapshot.worksheetDocument = QString::fromStdString(m_model.id);
        snapshot.worksheetCodeCells = codeCells;
        snapshot.worksheetInputHash=resultContextHash(index,false);
        for (const auto& stored:m_model.controls)
            if (stored.cell==cell.id) snapshot.restoredControlPanels.push_back(stored);
        if(first==last) {
            const InlineResult* viewer=nullptr;
            for(const auto* item:m_outputs)
                if(item&&item->figures&&(!viewer||item->displayOrder>viewer->displayOrder))viewer=item;
            if(viewer)snapshot.movieView=viewer->figures->movieViewSnapshot(false);
            // A standalone run reuses checked upstream bindings. Retain their
            // captured import versions so previews cannot attribute changed inputs.
            for(int prior=0;prior<index;++prior)
                if(const auto* output=m_outputs.value(id(m_model.cells[prior]));output)
                    for(const auto& imported:output->importedSources)
                        if(std::ranges::none_of(snapshot.imports,[&](const auto& existing) {
                            return existing.path==imported.path&&existing.diskHash==imported.diskHash;
                        }))snapshot.imports.append(imported);
        }
        result.append(std::move(snapshot));
    }
    return result;
}

void WorksheetEditor::beginRun(bool all,const SourceSnapshot& last) {
    m_orderedRun = all;
    m_runInFlight = true;
    m_lastRunGroup=last;
    invalidateFrom(all ? 0 : activeIndex() + 1, false);
}

bool WorksheetEditor::accepts(const SourceSnapshot& source) const {
    const int at = position(source.worksheetCell);
    return at>=0 && source.worksheetSession==m_session &&
        source.source==QByteArray::fromStdString(m_model.cells.at(at).source) &&
        (source.worksheetInputHash.isEmpty()?source.revision==m_revision
            :source.worksheetInputHash==resultContextHash(at,false));
}

void WorksheetEditor::acceptLiveFigure(const WorksheetPlotProgress& progress) {
    if (!m_runInFlight || !accepts(progress.snapshot)) return;
    const auto& key=progress.snapshot.worksheetCell;
    auto* output=m_outputs.value(key);
    if (!progress.frame) {
        if (output && output->livePlot) {
            replaceOutput(key);
            refreshWatchers();
            queueLayout();
        }
        return;
    }
    if(!output||!output->livePlot) {
        replaceOutput(key);
        output=new InlineResult;
        output->livePlot=true;
        m_outputs.insert(key,output);
        prepareResultPanel(*output);
        auto* label=new QLabel(tr("Live plot · calculation in progress"),output->widget);
        label->setObjectName(QStringLiteral("worksheetLivePlotLabel"));
        output->content->addWidget(label);
        output->plot=new QToolButton(output->widget);
        output->plot->setAutoRaise(true);
        output->plot->setText(tr("Show Plot"));
        output->layout->addWidget(output->plot,0,Qt::AlignHCenter);
        connect(output->plot,&QToolButton::clicked,this,[this,key]{showPlots(key);});
        output->layout->addLayout(output->content);
        output->figureFrame=progress.frame;
        showPlots(key);
    } else {
        const auto before=output->figureFrame?output->figureFrame->actions.size():0;
        output->figureFrame=progress.frame;
        if(output->figures) {
            const auto& actions=progress.frame->actions;
            if(before<=actions.size()) {
                output->figures->apply(std::vector<runtime::FigureAction>(actions.begin()+before,actions.end()));
            } else {
                // A native iteration callback may replace its prior preview.
                runtime::FigureAction reset;
                reset.kind=runtime::FigureActionKind::CloseAll;
                output->figures->apply({std::move(reset)});
                output->figures->apply(actions);
            }
        }
        queueLayout();
    }
    bool addedDependency=false;
    for(const auto& source:progress.snapshot.imports) {
        if(output->liveDependencies.contains(source.path))continue;
        output->liveDependencies.append(source.path);
        addedDependency=true;
    }
    if(addedDependency)refreshWatchers();
}

void WorksheetEditor::acceptResult(const FileWorkResult& file) {
    if (!accepts(file.snapshot) || !file.execution) return;
    const auto key = file.snapshot.worksheetCell;
    const auto& result = *file.execution;
    const int groupIndex=position(key);
    const auto* provisional=m_outputs.value(key);
    const bool interactive=file.snapshot.interactiveCallback;
    const bool keepPlotOpen=interactive || (provisional&&provisional->livePlot&&provisional->figures);
    auto* scrollBar=m_surface->verticalScrollBar();
    const int viewTop=scrollBar->value();
    const auto restoreView=qScopeGuard([this,scrollBar,viewTop,interactive] {
        if (!interactive || !m_surface->isVisible()) return;
        layoutOutputs();
        scrollBar->setValue(viewTop);
    });
    const auto partial=provisional&&provisional->livePlot&&!result.ok()
        ? provisional->figureFrame : std::shared_ptr<const runtime::WorksheetFigureFrame>{};
    auto& cell=m_model.cells.at(groupIndex);
    markStateChanged();
    cell.recorded.reset();
    auto& history = cell.history;
    history = {};
    history.sourceHash = hash(file.snapshot.source).toStdString();
    history.algebra = file.analysis.ok() ? file.analysis.program.algebraId : file.snapshot.algebraId.toStdString();
    history.gamma = file.analysis.ok() ? file.analysis.program.gamma : file.snapshot.gamma;
    history.execution = ++m_execution;
    history.status = result.ok() ? (m_orderedRun ? "completed" : "run individually")
                   : result.status == runtime::ExecutionStatus::Cancelled ? "cancelled" : "failed";

    auto* output = new InlineResult;
    if (interactive) replaceOutput(key, output);
    else {
        replaceOutput(key);
        m_outputs.insert(key, output);
    }
    if (file.analysis.ok()) for (const auto& symbol : file.analysis.symbols) {
        if (output->declarations.size() >= 4096) break;
        const auto span = symbol.declarationSpan;
        const auto sourceBytes = static_cast<std::size_t>(file.snapshot.source.size());
        if (span.length != 0 && span.offset <= sourceBytes && span.length <= sourceBytes - span.offset)
            output->declarations.append({QString::fromStdString(symbol.name), span});
    }
    m_executionDirectory = m_path.isEmpty() ? file.snapshot.worksheetDirectory : QFileInfo(m_path).absolutePath();
    const QDir directory(m_executionDirectory);
    for (const auto& import : file.snapshot.imports) {
        output->liveDependencies.append(import.path);
        if (history.dependencies.size() < 128) history.dependencies.push_back(
            {directory.relativeFilePath(import.path).toStdString(), import.diskHash.toHex().toStdString()});
    }
    refreshWatchers();

    auto events = result.outputEvents;
    auto addDiagnostics = [&](const std::vector<language::Diagnostic>& diagnostics) {
        for (const auto& diagnostic : diagnostics) {
            runtime::OutputEvent event;
            event.label = diagnostic.code;
            event.span = diagnostic.span;
            event.text = diagnostic.message;
            events.push_back(std::move(event));
        }
    };
    addDiagnostics(result.analysis.diagnostics);
    addDiagnostics(result.runtimeDiagnostics);
    output->figureFrame=result.worksheetFigureFrame?result.worksheetFigureFrame:partial;
    output->importedSources=file.snapshot.imports;
    if(!output->figureFrame)output->actions=result.figureActions;
    const auto& currentActions = output->figureFrame ? output->figureFrame->actions : output->actions;
    const bool playMovie = std::ranges::any_of(currentActions, [](const auto& action) {
        return action.kind == runtime::FigureActionKind::ShowMovie;
    });
    const bool closedFigures = !playMovie && !currentActions.empty() &&
        currentActions.back().kind == runtime::FigureActionKind::CloseAll;
    const bool hasPlot = !closedFigures && (output->figureFrame || !output->actions.empty());
    if (events.empty() && !hasPlot) { queueLayout(); return; }
    const QByteArray png(reinterpret_cast<const char*>(result.worksheetPlotPreview.data()),
                         static_cast<qsizetype>(result.worksheetPlotPreview.size()));
    if(result.worksheetPlotPreviewUnavailable)
        emit statusMessage(tr("The active figure is available interactively but exceeds the worksheet preview allowance."));
    if(result.ok()&&(!events.empty()||!png.isEmpty())) {
        try {
            worksheet::RecordedOutput saved{resultContextHash(groupIndex).toStdString(),{},{}};
            for(const auto& event:events) {
                worksheet::RecordedEvent item{event.kind==runtime::OutputEvent::Kind::Mathematics,
                    event.text,event.source,event.latex,event.label,{},event.numericApproximation,
                    event.numericApproximationLatex,event.numericApproximationShown};
                for(const auto& view:event.views)
                    item.views.push_back({view.title,view.text,view.source,view.latex});
                saved.events.push_back(std::move(item));
            }
            if(!png.isEmpty())saved.plotPng=png.toBase64().toStdString();
            std::size_t used=0;
            for(const auto& other:m_model.cells)
                if(other.recorded)used+=worksheet::encodeRecordedOutput(*other.recorded).size();
            const auto fits=[&]{
                try {return used+worksheet::encodeRecordedOutput(saved).size()<=worksheet::maxRecordedWorksheetBytes;}
                catch(const std::runtime_error&) {return false;}
            };
            if(!fits()&&!saved.plotPng.empty()&&!saved.events.empty()){
                saved.plotPng.clear();
                emit statusMessage(tr("The plot is visible but exceeds the worksheet recording allowance."));
            }
            if(!fits())throw std::runtime_error("Worksheet recording allowance is full.");
            cell.recorded=std::move(saved);
        } catch(const std::exception&) {
            emit statusMessage(tr("This result is visible but exceeds the worksheet recording allowance."));
        }
    }
    prepareResultPanel(*output);
    if(partial) {
        auto* label=new QLabel(tr("Partial plot · calculation did not complete"),output->widget);
        label->setObjectName(QStringLiteral("worksheetPartialPlotLabel"));
        output->content->addWidget(label);
    }
    output->hasMath = std::any_of(events.begin(), events.end(), [](const auto& event) {
        return event.kind == runtime::OutputEvent::Kind::Mathematics;
    });
    if (!events.empty()) {
        auto* results = new MathResultsView(output->widget, true);
        output->results = results;
        output->content->addWidget(results, 1);
        results->setExplainResultAction([this, key, source = file.snapshot.source](const QString& text, const QString& latex, auto) {
            const int index = position(key);
            if (index < 0 || m_model.cells[index].history.status == "stale" ||
                m_model.cells[index].source != source.toStdString()) {
                emit statusMessage(tr("Run this group again before explaining its result."));
                return;
            }
            const auto& state = m_model.cells[index].history;
            emit explainMathRequested(m_path.isEmpty() ? tr("Untitled worksheet") : QFileInfo(m_path).fileName(),
                QString::fromUtf8(source), QString::fromStdString(state.algebra), state.gamma,
                QString::fromStdString(m_model.language), text, latex, earlierAlgebraDeclarations(key));
        });
        results->setNumericApproximationAction([this,key](std::size_t index){rememberNumericalDisplay(key,index);});
        auto origin = file.snapshot;
        origin.imports.clear();
        results->append(events, [this, origin = std::move(origin)](auto span) { navigate(origin, span); });
    }
    if (hasPlot) {
        output->plot = new QToolButton(output->widget);
        output->plot->setText(tr("Show Plot"));
        output->plot->setAutoRaise(true);
        output->plot->setCursor(Qt::ArrowCursor);
        output->layout->addWidget(output->plot, 0, Qt::AlignHCenter);
        connect(output->plot, &QToolButton::clicked, this, [this, key] { showPlots(key); });
        output->preview=plotPreview(png,output->widget);
        if(output->preview)output->content->addWidget(output->preview);
    }
    output->layout->addLayout(output->content);
    if((keepPlotOpen||playMovie)&&output->plot)showPlots(key);
    queueLayout();
}

QByteArray WorksheetEditor::resultContextHash(int through,bool includeHistory) const {
    QCryptographicHash stamp(QCryptographicHash::Sha256);
    const auto add=[&](const std::string& item) {
        const auto data=QByteArray::fromStdString(item);
        stamp.addData(QByteArray::number(data.size()));
        stamp.addData(QByteArrayView(":",1));
        stamp.addData(data);
    };
    add(m_model.language);
    add(m_model.algebra);
    add(QByteArray::number(m_model.gamma,'g',17).toStdString());
    for(int index=0;index<=through;++index) {
        const auto& cell=m_model.cells.at(index);
        if(cell.kind!=worksheet::CellKind::Code)continue;
        add(cell.id);
        add(cell.source);
        if(!includeHistory)continue;
        add(cell.history.sourceHash);
        add(std::to_string(cell.history.execution));
        for(const auto& dependency:cell.history.dependencies) {
            add(dependency.path);
            add(dependency.hash);
        }
    }
    return stamp.result().toHex();
}

void WorksheetEditor::rememberNumericalDisplay(const QString& key,std::size_t eventIndex) {
    const int index=position(key);
    if(index>=0) {
        auto& recorded=m_model.cells[index].recorded;
        if(recorded&&eventIndex<recorded->events.size()) {
            recorded->events[eventIndex].numericApproximationShown=true;
            markStateChanged();
        }
    }
    queueLayout();
}

void WorksheetEditor::prepareResultPanel(InlineResult& output) {
    output.widget=new WorksheetPanel(WorksheetPanel::Role::Result,m_surface->viewport());
    output.widget->setObjectName(QStringLiteral("worksheetResultPanel"));
    output.widget->installEventFilter(this);
    output.layout=new QVBoxLayout(output.widget);
    output.layout->setContentsMargins(14,9,14,9);
    output.layout->setSpacing(6);
    output.stale=new QLabel(tr("Output is stale. Run to Cursor to recompute."),output.widget);
    output.stale->setObjectName(QStringLiteral("worksheetStaleOutput"));
    output.stale->setAlignment(Qt::AlignHCenter);
    output.stale->setWordWrap(true);
    output.stale->hide();
    output.layout->addWidget(output.stale);
    output.content=new QBoxLayout(QBoxLayout::TopToBottom);
    output.content->setSpacing(20);
}

void WorksheetEditor::restoreRecordings() {
    const QDir directory(QFileInfo(m_path).absolutePath());
    const auto insideDirectory=[](const QString& relative) {
        return !QDir::isAbsolutePath(relative)&&relative!=QStringLiteral("..")&&
               !relative.startsWith(QStringLiteral("../"));
    };
    QHash<QString,QByteArray> diskHashes;
    QStringList sourcePaths;
    std::size_t remaining=8*1024*1024;
    bool earlierChanged=false;
    for(int index=0;index<static_cast<int>(m_model.cells.size());++index) {
        auto& cell=m_model.cells[index];
        auto& history=cell.history;
        if(!history.sourceHash.empty()&&hash(QByteArray::fromStdString(cell.source)).toStdString()!=history.sourceHash)
            earlierChanged=true;
        for(const auto& dependency:history.dependencies) {
            if(earlierChanged)break;
            // Opening checks bounded local .p paths relative to this document.
            // Historical imports outside this directory need explicit execution.
            const auto path=QDir::cleanPath(QString::fromStdString(dependency.path));
            if(!insideDirectory(path)||!path.endsWith(QStringLiteral(".p"))){
                earlierChanged=true;
                break;
            }
            const QFileInfo info(directory.filePath(path));
            const auto local=info.canonicalFilePath();
            if(local.isEmpty()||!insideDirectory(directory.relativeFilePath(local))||!info.isFile()){
                earlierChanged=true;
                break;
            }
            auto cached=diskHashes.constFind(local);
            if(cached==diskHashes.cend()) {
                const auto bytes=info.size();
                if(bytes<0||static_cast<std::size_t>(bytes)>remaining||diskHashes.size()>=256) {
                    earlierChanged=true;
                    break;
                }
                try {
                    const auto source=boundedRead(local);
                    if(static_cast<std::size_t>(source.size())>remaining) {
                        earlierChanged=true;
                        break;
                    }
                    remaining-=static_cast<std::size_t>(source.size());
                    cached=diskHashes.insert(local,hash(source));
                    sourcePaths.append(local);
                } catch(const std::runtime_error&) {
                    earlierChanged=true;
                    break;
                }
            }
            if(cached.value().toStdString()!=dependency.hash)earlierChanged=true;
        }
        if(earlierChanged&&history.execution)history.status="stale";
        if(!cell.recorded)continue;
        auto* output=new InlineResult;
        m_outputs.insert(id(cell),output);
        output->recorded=true;
        if(!earlierChanged)output->liveDependencies=sourcePaths;
        prepareResultPanel(*output);
        const bool different=cell.recorded->contextHash!=resultContextHash(index).toStdString()||
            cell.history.status=="stale";
        output->stale->setText(different?tr("Stale recorded result. Run to Cursor to recompute."):
            tr("Recorded result. Run to Cursor to reproduce."));
        std::vector<runtime::OutputEvent> events;
        for(const auto& event:cell.recorded->events) {
            runtime::OutputEvent converted;
            converted.kind=event.mathematical?runtime::OutputEvent::Kind::Mathematics:runtime::OutputEvent::Kind::Text;
            converted.text=event.text;
            converted.source=event.source;
            converted.latex=event.latex;
            converted.label=event.label;
            converted.numericApproximation=event.numericApproximation;
            converted.numericApproximationLatex=event.numericApproximationLatex;
            converted.numericApproximationShown=event.numericApproximationShown;
            for(const auto& view:event.views)
                converted.views.push_back({view.title,view.text,view.source,view.latex});
            events.push_back(std::move(converted));
        }
        if(!events.empty()){
            auto* results=new MathResultsView(output->widget,true);
            output->results=results;
            results->setNumericApproximationAction([this,key=id(cell)](std::size_t event){
                rememberNumericalDisplay(key,event);
            });
            results->append(events,{});
            output->content->addWidget(results);
        }
        output->hasMath=std::any_of(events.begin(),events.end(),[](const auto& event) {
            return event.kind==runtime::OutputEvent::Kind::Mathematics;
        });
        if(!cell.recorded->plotPng.empty()){
            const auto bytes=QByteArray::fromBase64(QByteArray::fromStdString(cell.recorded->plotPng),
                QByteArray::AbortOnBase64DecodingErrors);
            output->preview=plotPreview(bytes,output->widget);
            if(output->preview)output->content->addWidget(output->preview);
            else {
                auto* note=new QLabel(tr("Damaged plot recording. Run this group again to regenerate it."),output->widget);
                note->setWordWrap(true);
                output->content->addWidget(note);
                cell.recorded->plotPng.clear();
                if(cell.recorded->events.empty())cell.recorded.reset();
            }
        }
        output->layout->addLayout(output->content);
    }
    refreshWatchers();
    queueLayout();
}

QStringList WorksheetEditor::checkedNames() const {
    QStringList names;
    for (int index = 0; index <= activeIndex(); ++index) {
        const auto& group = m_model.cells[index];
        if (group.history.status == "stale") continue;
        const auto* output = m_outputs.value(id(group));
        if (!output) continue;
        for (const auto& [name, span] : output->declarations) {
            (void)span;
            if (names.size() >= 4096) return names;
            names.append(name);
        }
    }
    return names;
}

void WorksheetEditor::jumpToDefinition(const QString& name) {
    const auto groupAtCursor = activeIndex();
    if (name.isEmpty() || groupAtCursor < 0 || m_model.cells[groupAtCursor].kind != worksheet::CellKind::Code) return;
    for (int index = groupAtCursor; index >= 0; --index) {
        const auto& group = m_model.cells[index];
        if (group.history.status == "stale") continue;
        const auto key = id(group);
        const auto* output = m_outputs.value(key);
        if (!output) continue;
        for (const auto& [declared, span] : output->declarations)
            if (declared == name) {
                SourceSnapshot source;
                source.worksheetCell = key;
                source.source = QByteArray::fromStdString(group.source);
                navigate(source, span);
                return;
            }
    }
    emit statusMessage(tr("Run to Cursor to check the declaration of %1.").arg(name));
}

void WorksheetEditor::showPlots(const QString& key) {
    auto* output=m_outputs.value(key);
    if(!output||!output->widget||!output->plot)return;
    const auto hide=[&](InlineResult& result) {
        delete result.figures;
        result.figures=nullptr;
        if(result.preview)result.preview->show();
        result.plot->setText(tr("Show Plot"));
    };
    if(output->figures){hide(*output);queueLayout();return;}

    // Historical displays are independent of the worker's live scene. Keep a
    // small number of viewers open so long worksheets do not accumulate GL contexts.
    constexpr int maximumOpenViewers=3;
    int count=0;
    InlineResult* oldest=nullptr;
    for(auto* candidate:m_outputs)
        if(candidate->figures){
            ++count;
            if(!oldest||candidate->displayOrder<oldest->displayOrder)oldest=candidate;
        }
    if(count>=maximumOpenViewers&&oldest)hide(*oldest);
    output->figures=new FigureManager(output->widget,m_renderingEnabled);
    output->figures->setCursor(Qt::ArrowCursor);
    output->figures->setMinimumHeight(345);
    output->displayOrder=++m_plotDisplayOrder;
    output->content->addWidget(output->figures,1);
    connect(output->figures,&FigureManager::error,this,&WorksheetEditor::statusMessage);
    using Kind=runtime::FigureActionKind;
    const auto apply=[&](const std::vector<runtime::FigureAction>& actions,bool historical) {
        std::vector<runtime::FigureAction> inert;
        for(const auto& action:actions) {
            if(action.kind==Kind::Undock||action.kind==Kind::Dock||
               action.kind==Kind::TileDesktop||action.kind==Kind::TileStudio||
               action.kind==Kind::ExportPlot||action.kind==Kind::SavePlotTemplate||
               (historical&&(action.kind==Kind::ShowMovie||action.kind==Kind::HideMovie)))continue;
            inert.push_back(action);
        }
        output->figures->apply(inert);
    };
    if(output->figureFrame){
        std::vector<const runtime::WorksheetFigureFrame*> history;
        for(auto frame=output->figureFrame.get();frame;frame=frame->previous.get())history.push_back(frame);
        for(auto frame=history.rbegin();frame!=history.rend();++frame)apply((*frame)->actions,*frame!=output->figureFrame.get());
    } else apply(output->actions,false);
    if(output->figures->figureCount()){
        if(output->preview)output->preview->hide();
        output->plot->setText(tr("Hide Plot"));
    }
    else {hide(*output);output->plot->hide();}
    queueLayout();
}

void WorksheetEditor::navigate(const SourceSnapshot& snapshot, language::SourceSpan span) {
    const int index = position(snapshot.worksheetCell);
    if (index < 0 || m_model.cells[index].source != snapshot.source.toStdString()) {
        emit statusMessage(tr("This result belongs to an earlier group revision."));
        return;
    }
    const auto offset = std::min<std::size_t>(span.offset, snapshot.source.size());
    const auto length = std::min<std::size_t>(span.length, snapshot.source.size() - offset);
    if (m_model.cells[index].math) {
        selectMathGroup(snapshot.worksheetCell);
        m_surface->ensureCursorVisible();
        if (auto* input = m_mathInputs.value(snapshot.worksheetCell)) input->focusEquation();
        return;
    }
    const auto start = m_ranges[index].start;
    QTextCursor cursor(m_surface->document());
    cursor.setPosition(start + static_cast<int>(editorText(snapshot.source.first(offset)).size()));
    cursor.setPosition(start + static_cast<int>(editorText(snapshot.source.first(offset + length)).size()), QTextCursor::KeepAnchor);
    m_surface->setTextCursor(cursor);
    m_surface->ensureCursorVisible();
    m_surface->setFocus();
}

void WorksheetEditor::replaceOutput(const QString& key, InlineResult* replacement) {
    auto* output = m_outputs.take(key);
    if (replacement) {
        // Keep the marker's old height until the new result can be measured.
        if (output) replacement->height=output->height;
        m_outputs.insert(key, replacement);
    }
    if (!output) return;
    if (!replacement && output->height > 0) {
        const auto index = position(key);
        if (index >= 0 && index < m_ranges.size()) {
            const int boundary = index + 1 < m_ranges.size() ? m_ranges[index + 1].marker : m_endMarker;
            m_surface->document()->markContentsDirty(boundary, 1);
        }
    }
    if (output->widget) output->widget->removeEventFilter(this);
    delete output->widget;
    delete output;
}

void WorksheetEditor::clearOutputs() {
    const bool hadSavedState=std::any_of(m_model.cells.begin(),m_model.cells.end(),[](const auto& cell) {
        return cell.history.execution!=0||cell.recorded.has_value();
    });
    resetOutputs();
    if(hadSavedState)markStateChanged();
}

void WorksheetEditor::resetOutputs() {
    const auto keys = m_outputs.keys();
    for (const auto& key : keys) replaceOutput(key);
    for (auto& cell : m_model.cells) {
        cell.history = {};
        cell.recorded.reset();
    }
    refreshWatchers();
    queueLayout();
}

QSizeF WorksheetEditor::boundarySize(const QTextFormat& format) const {
    const auto marker = format.stringProperty(markerId);
    if (format.objectType() == mathObject)
        return {1.0, static_cast<qreal>(std::max(40, m_mathHeights.value(marker)))};
    const auto key = m_previousByMarker.value(marker);
    const auto output = m_outputs.value(key);
    const int height = output && output->height > 0 ? output->height + resultGap : 0;
    const auto controls=m_controlsHeights.value(key);
    return {1.0, static_cast<qreal>(height + (controls>0 ? controls+resultGap : 0) +
        (marker.isEmpty() ? 1 : boundaryHeight))};
}

void WorksheetEditor::queueLayout() {
    if (m_layoutQueued) return;
    m_layoutQueued = true;
    QTimer::singleShot(0, this, [this] {
        m_layoutQueued = false;
        layoutOutputs();
    });
}

void WorksheetEditor::layoutOutputs() {
    const int width = std::max(1, m_surface->viewport()->width() - 2 * pageInset);
    const int viewportHeight = m_surface->viewport()->height();
    auto* document = m_surface->document();
    const auto scroll = m_surface->verticalScrollBar()->value();
    for (int i = 0; i < m_ranges.size(); ++i) {
        const auto& group = m_ranges.at(i);
        if (auto* input = m_mathInputs.value(group.id)) {
            const int height = input->preferredHeight(width);
            if (height != m_mathHeights.value(group.id)) {
                m_mathHeights.insert(group.id, height);
                document->markContentsDirty(group.start, 1);
            }
            const auto bounds = document->documentLayout()->blockBoundingRect(document->findBlock(group.start));
            const int y = qRound(bounds.top()) - scroll;
            input->setGeometry(pageInset, y, width, height);
            input->setVisible(y + height > 0 && y < viewportHeight);
        }
        const int marker = i + 1 < m_ranges.size() ? m_ranges.at(i + 1).marker : m_endMarker;
        const auto block = document->findBlock(marker);
        const int top = qRound(document->documentLayout()->blockBoundingRect(block).top()) - scroll + 2;
        const int controls = layoutInteractivePanel(group.id,marker,width,top,viewportHeight);
        const auto output = m_outputs.value(group.id);
        if (!output) continue;
        if (!output->widget) {
            if (output->height > 0) {
                output->height=0;
                document->markContentsDirty(marker, 1);
            }
            continue;
        }
        if(output->recorded&&m_model.cells[i].history.status=="stale")
            output->stale->setText(tr("Stale recorded result. Run to Cursor to recompute."));
        output->stale->setVisible(output->recorded||m_model.cells[i].history.status=="stale");
        output->content->setDirection(output->hasMath && (output->figures || output->preview) && width >= 820
            ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
        const bool hasContent = output->content->count() > 0 || (output->plot && !output->plot->isHidden());
        const auto size = output->layout->heightForWidth(width);
        const int height = hasContent ? std::max(0, size < 0 ? output->layout->sizeHint().height() : size) : 0;
        if (height != output->height) {
            output->height = height;
            document->markContentsDirty(marker, 1);
        }
        const auto bounds = document->documentLayout()->blockBoundingRect(document->findBlock(marker));
        const int y = qRound(bounds.top()) - scroll + 2 + controls;
        output->widget->setGeometry(pageInset, y, width, height);
        output->widget->setVisible(height > 0 && y + height > 0 && y < viewportHeight);
    }
    if(m_restoreScroll&&m_surface->isVisible()) {
        const int saved=*m_restoreScroll;
        m_restoreScroll.reset();
        m_surface->verticalScrollBar()->setValue(saved);
        m_savedViewState.verticalScroll=m_surface->verticalScrollBar()->value();
    }
}

void WorksheetEditor::setEditorFont(const QFont& chosen) {
    const auto next = boundedEditorFont(chosen);
    if (m_surface->font() == next && m_surface->document()->defaultFont() == next) return;
    m_surface->setFont(next);
    m_surface->viewport()->setFont(next);
    m_surface->document()->setDefaultFont(next);
    for (auto* input : m_mathInputs) input->setEditorFont(next);
    queueLayout();
}

bool WorksheetEditor::eventFilter(QObject* watched, QEvent* event) {
    if (m_surface && event->type() == QEvent::Wheel) {
        auto next = m_surface->font();
        if (editorWheelZoom(*static_cast<QWheelEvent*>(event), m_fontWheelRemainder, next)) {
            setEditorFont(next);
            return true;
        }
    }
    if (event->type() == QEvent::LayoutRequest ||
        (m_surface && watched == m_surface->viewport() && event->type() == QEvent::Resize))
        queueLayout();
    return QWidget::eventFilter(watched, event);
}

} // namespace penta

#include "worksheet_editor.moc"
