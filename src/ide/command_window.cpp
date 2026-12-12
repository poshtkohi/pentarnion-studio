#include "command_window.hpp"
#include "compact_scrollbar.hpp"
#include "editor_font.hpp"
#include "math_results_view.hpp"
#include "runtime/interpreter.hpp"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QFileDialog>
#include <QFontDatabase>
#include <QFocusEvent>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QSaveFile>
#include <QScopedValueRollback>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextImageFormat>
#include <QUrl>

#include <algorithm>
#include <utility>

namespace penta {
namespace {
QString rawText(const QTextDocument* document) {
    QString value = document->toRawText();
    value.replace(QChar::ParagraphSeparator, QLatin1Char('\n'));
    return value;
}

QString imageName(qsizetype slot) { return QStringLiteral("penta-console-image:%1").arg(slot); }
QString equationAnchor(quint64 id) { return QStringLiteral("penta-console-equation:%1").arg(id); }
constexpr qsizetype maxTranscript = 8 * 1024 * 1024;
constexpr qsizetype maxEquationStorage = 32 * 1024 * 1024;
constexpr qsizetype maxEquations = 512;

bool fitsScriptReply(const QString& text) {
    constexpr auto maximum = static_cast<qsizetype>(runtime::maximumConsoleInputBytes);
    return text.size() <= maximum && text.toUtf8().size() <= maximum;
}

qreal equationPointSize(const QFont& font) { return editorPointSize(font) + 1.0; }

void setEquationSize(QTextImageFormat& format, const QImage& image, qreal originalPoints, qreal currentPoints) {
    const auto scale = currentPoints / originalPoints;
    format.setWidth(std::max(1.0, image.width() * scale));
    format.setHeight(std::max(1.0, image.height() * scale));
}
}

CommandWindow::CommandWindow(QWidget* parent) : QTextEdit(parent) {
    setObjectName(QStringLiteral("commandWindow"));
    setAccessibleName(tr("Command Window"));
    setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    setFrameShape(QFrame::NoFrame);
    setLineWrapMode(QTextEdit::NoWrap);
    setAcceptRichText(false);
    setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setCompactScrollBars(*this);
    setUndoRedoEnabled(false); // Native undo must never remove a protected prompt/history.
    setAcceptDrops(false);
    auto colors=palette();colors.setColor(QPalette::Base,Qt::white);
    colors.setColor(QPalette::Text,Qt::black);colors.setColor(QPalette::Link,QColor(190,0,0));
    setPalette(colors);
    viewport()->setMouseTracking(true);
    rebuild({});
    connect(this, &QTextEdit::textChanged, this, [this] {
        if (m_internalChange) return;
        if (!acceptsInput()) { rebuild(m_input); return; }
        const QString text = rawText(document());
        const QString prefix = m_transcript + inputPrefix();
        if (!text.startsWith(prefix)) { rebuild(m_input, true); return; }
        auto input = text.mid(m_inputStart);
        if (isAwaitingScriptInput() && !fitsScriptReply(input)) { rebuild(m_input, true); return; }
        m_input = std::move(input);
    });
}

void CommandWindow::setEditorFont(const QFont& chosen) {
    const auto next = boundedEditorFont(chosen);
    if (font() == next && document()->defaultFont() == next) return;
    const auto currentPoints = equationPointSize(font());
    setFont(next);
    document()->setDefaultFont(next);
    if (currentPoints != equationPointSize(next)) resizeMathematics();
}

void CommandWindow::wheelEvent(QWheelEvent* event) {
    auto next = font();
    if (editorWheelZoom(*event, m_fontWheelRemainder, next)) {
        setEditorFont(next);
        return;
    }
    QTextEdit::wheelEvent(event);
}

QString CommandWindow::normalizedInput(QString text) {
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    text.remove(QChar::Null);
    return text;
}

QString CommandWindow::inputText() const { return m_input; }

QString CommandWindow::transcriptText() const {
    return m_transcript.isEmpty() ? QString() : expandMathematics(m_transcript.left(m_transcript.size() - 1), 0);
}

void CommandWindow::rebuild(const QString& input, bool cursorAtEnd, bool selectInput) {
    const int oldStart = m_inputStart;
    const auto oldCursor = textCursor();
    const int oldPosition = oldCursor.position(), oldAnchor = oldCursor.anchor();
    const int scroll = verticalScrollBar()->value();
    const bool following = scroll >= verticalScrollBar()->maximum() - 1;
    m_internalChange = true;
    m_input = normalizedInput(input);
    qsizetype removed = std::max<qsizetype>(0, m_transcript.size() - maxTranscript);
    qsizetype retained = m_equationStorage;
    for (qsizetype index = 0; index < m_equations.size(); ++index) {
        if (m_equations.size() - index <= maxEquations && retained <= maxEquationStorage) break;
        const auto& equation = m_equations[index];
        removed = std::max(removed, equation.start + equation.length);
        retained -= equation.storage();
    }
    qsizetype prefixLength = 0;
    if (removed > 0) {
        const qsizetype nextLine = m_transcript.indexOf('\n', removed);
        removed = nextLine >= 0 ? nextLine + 1 : m_transcript.size();
        auto firstRetained = m_equations.begin();
        while (firstRetained != m_equations.end() && firstRetained->start < removed) {
            // A plain-text fallback can contain multiple output lines.
            removed = std::max(removed, firstRetained->start + firstRetained->length + 1);
            m_equationStorage -= firstRetained->storage();
            ++firstRetained;
        }
        m_equations.erase(m_equations.begin(), firstRetained);
        const QString prefix=tr("[Older command transcript trimmed]\n");prefixLength=prefix.size();
        for (auto& equation : m_equations) equation.start += prefixLength - removed;
        m_transcript = prefix + m_transcript.mid(removed);
        QList<quint64> discarded;
        for(auto it=m_diagnosticLinks.begin();it!=m_diagnosticLinks.end();) {
            if(it->start<removed){discarded.append(it->identifier);it=m_diagnosticLinks.erase(it);}
            else{it->start=it->start-removed+prefixLength;++it;}
        }
        if(!discarded.isEmpty())emit diagnosticLinksRemoved(discarded);
    }
    const QString prefix = inputPrefix();
    m_inputStart = static_cast<int>(m_transcript.size() + prefix.size());
    document()->setLayoutEnabled(false);
    setPlainText(m_transcript + prefix + (acceptsInput() ? m_input : QString()));
    // setPlainText can retain the cursor's previous anchor/foreground format.
    // Reset every character before applying only the diagnostic ranges.
    QTextCharFormat normal;normal.setForeground(Qt::black);normal.setAnchor(false);
    normal.setFontUnderline(false);
    QTextCursor all(document());all.select(QTextCursor::Document);all.setCharFormat(normal);
    for(const auto& link:m_diagnosticLinks) {
        QTextCursor format(document());format.setPosition(static_cast<int>(link.start));
        format.setPosition(static_cast<int>(link.start+link.length),QTextCursor::KeepAnchor);
        QTextCharFormat anchor;anchor.setAnchor(link.identifier!=0);
        if(link.identifier)anchor.setAnchorHref(QString::number(link.identifier));
        anchor.setForeground(QColor(190,0,0));anchor.setFontUnderline(link.identifier!=0);format.setCharFormat(anchor);
    }
    rebuildMathematics();
    document()->setLayoutEnabled(true);
    auto mapPosition = [this, oldStart, removed, prefixLength](int position) {
        const int mapped = position >= oldStart ? m_inputStart + position - oldStart
                                               : position - static_cast<int>(removed) + static_cast<int>(prefixLength);
        return std::clamp(mapped, 0, document()->characterCount() - 1);
    };
    QTextCursor cursor(document());
    if (selectInput) {
        cursor.setPosition(m_inputStart); cursor.movePosition(QTextCursor::End, QTextCursor::KeepAnchor);
    } else if (cursorAtEnd) cursor.movePosition(QTextCursor::End);
    else {
        cursor.setPosition(mapPosition(oldAnchor));
        cursor.setPosition(mapPosition(oldPosition), QTextCursor::KeepAnchor);
    }
    setTextCursor(cursor);
    if(!cursor.hasSelection())setCurrentCharFormat(normal);
    verticalScrollBar()->setValue(following ? verticalScrollBar()->maximum()
                                          : std::min(scroll, verticalScrollBar()->maximum()));
    m_internalChange = false;
    m_transcriptPending = false;
}

void CommandWindow::setInputText(const QString& text, bool select) {
    rebuild(text, !select, select);
}

void CommandWindow::setHistory(QStringList history) {
    while (history.size() > 200) history.removeFirst();
    m_history = std::move(history); m_historyIndex = static_cast<int>(m_history.size()); m_draft.clear();
}

void CommandWindow::commitCommand(const QString& command) {
    const QString normalized = normalizedInput(command);
    m_history.append(normalized);
    while (m_history.size() > 200) m_history.removeFirst();
    m_historyIndex = static_cast<int>(m_history.size()); m_draft.clear();
    QString visible = normalized;
    visible.replace(QStringLiteral("\n"), QStringLiteral("\n... "));
    m_transcript += QStringLiteral(">> ") + visible + '\n';
    rebuild({}, true);
}

void CommandWindow::beginTranscriptBatch() { ++m_transcriptBatch; }

void CommandWindow::endTranscriptBatch() {
    if (m_transcriptBatch <= 0) return;
    if (--m_transcriptBatch == 0 && m_transcriptPending) rebuild(m_input);
}

void CommandWindow::refreshTranscript() {
    if (m_transcriptBatch && m_equations.size() <= maxEquations &&
        m_equationStorage <= maxEquationStorage && m_transcript.size() <= maxTranscript) {
        m_transcriptPending = true;
    } else rebuild(m_input);
}

void CommandWindow::appendOutput(const QString& text) {
    m_transcript += text + '\n';
    refreshTranscript();
}

void CommandWindow::appendMathematics(const QString& plain, const QString& latex) {
    // Preserve text output and protect the transcript from exceptionally large
    // custom display requests beyond the native renderer's own image limits.
    constexpr qsizetype maxEquationSource = 128 * 1024;
    if (latex.trimmed().isEmpty() || latex.size() > maxEquationSource || plain.size() > maxEquationSource) {
        appendOutput(plain);
        return;
    }
    QFont equationFont = font();
    const auto points = equationPointSize(equationFont);
    equationFont.setPointSizeF(points);
    auto image = renderMathematicalResult(latex, equationFont, palette().color(QPalette::Text));
    const auto description = plain.isEmpty() ? latex : plain;
    const auto start = m_transcript.size();
    const auto visible = image.isNull() ? description : QString(QChar::ObjectReplacementCharacter);
    m_transcript += visible + '\n';
    m_equations.append({start, visible.size(), ++m_nextEquation, description, latex, std::move(image), points});
    m_equationStorage += m_equations.back().storage();
    refreshTranscript();
}

QString CommandWindow::expandMathematics(QString text, qsizetype first) const {
    const auto last = first + text.size();
    QString plain;
    qsizetype copied = 0;
    for (const auto& entry : m_equations) {
        if (entry.start >= last) break;
        if (entry.start < first || entry.image.isNull()) continue;
        const auto offset = entry.start - first;
        if (copied == 0) plain.reserve(text.size());
        plain += QStringView(text).mid(copied, offset - copied);
        plain += entry.plain;
        copied = offset + entry.length;
    }
    return copied == 0 ? text : plain + QStringView(text).mid(copied);
}

void CommandWindow::rebuildMathematics() {
    qsizetype slot = 0;
    for (const auto& entry : m_equations) {
        QTextCursor cursor(document());
        cursor.setPosition(static_cast<int>(entry.start));
        cursor.setPosition(static_cast<int>(entry.start + entry.length), QTextCursor::KeepAnchor);
        const auto configure = [&](QTextCharFormat& format) {
            format.setAnchor(true);
            format.setAnchorHref(equationAnchor(entry.identifier));
            format.setForeground(palette().color(QPalette::Text));
            format.setToolTip(tr("Click to copy or save this result as LaTeX"));
        };
        if (entry.image.isNull()) {
            QTextCharFormat format;
            configure(format);
            cursor.setCharFormat(format);
        } else {
            QTextImageFormat format;
            configure(format);
            const auto name = imageName(slot++);
            format.setName(name);
            setEquationSize(format, entry.image, entry.renderPointSize, equationPointSize(font()));
            format.setProperty(QTextFormat::ImageAltText, entry.plain);
            document()->addResource(QTextDocument::ImageResource, QUrl(name), entry.image);
            cursor.setCharFormat(format);
        }
    }
    for (auto unused = slot; unused < m_imageSlots; ++unused)
        document()->addResource(QTextDocument::ImageResource, QUrl(imageName(unused)), QVariant());
    m_imageSlots = slot;
}

void CommandWindow::resizeMathematics() {
    if (m_imageSlots == 0) return;
    auto* text = document();
    const auto points = equationPointSize(font());
    const bool layoutEnabled = text->isLayoutEnabled();
    const QScopedValueRollback<bool> editing(m_internalChange, true);
    if (layoutEnabled) text->setLayoutEnabled(false);
    for (const auto& entry : m_equations) {
        if (entry.image.isNull() || entry.start + entry.length >= text->characterCount()) continue;
        QTextCursor cursor(text);
        cursor.setPosition(static_cast<int>(entry.start));
        cursor.setPosition(static_cast<int>(entry.start + entry.length), QTextCursor::KeepAnchor);
        const auto existing = cursor.charFormat();
        if (!existing.isImageFormat()) continue;
        auto format = existing.toImageFormat();
        setEquationSize(format, entry.image, entry.renderPointSize, points);
        cursor.setCharFormat(format);
    }
    if (layoutEnabled) text->setLayoutEnabled(true);
}

quint64 CommandWindow::equationAt(const QPoint& position) const {
    constexpr QStringView prefix(u"penta-console-equation:");
    const auto anchor = anchorAt(position);
    return anchor.startsWith(prefix) ? QStringView(anchor).mid(prefix.size()).toULongLong() : 0;
}

quint64 CommandWindow::equationAt(int position) const {
    for (const auto& entry : m_equations)
        if (position >= entry.start && position < entry.start + entry.length) return entry.identifier;
    return 0;
}

bool CommandWindow::addEquationActions(QMenu& menu, quint64 identifier) {
    const auto entry = std::find_if(m_equations.cbegin(), m_equations.cend(),
        [identifier](const auto& equation) { return equation.identifier == identifier; });
    if (entry == m_equations.cend()) return false;
    menu.addAction(tr("Copy LaTeX"), this, [latex = entry->latex] {
        QApplication::clipboard()->setText(latex);
    })->setObjectName(QStringLiteral("commandCopyEquationLatex"));
    auto* save = menu.addAction(tr("Save LaTeX…"), this, [this, latex = entry->latex] {
        saveEquation(latex);
    });
    save->setObjectName(QStringLiteral("commandSaveEquationLatex"));
    save->setEnabled(!m_busy);
    menu.addAction(tr("Copy Text"), this, [plain = entry->plain] {
        QApplication::clipboard()->setText(plain);
    })->setObjectName(QStringLiteral("commandCopyEquationText"));
    return true;
}

void CommandWindow::showEquationMenu(quint64 identifier, const QPoint& globalPosition) {
    auto* menu = new QMenu(this);
    if (!addEquationActions(*menu, identifier)) {
        delete menu;
        return;
    }
    menu->setObjectName(QStringLiteral("commandEquationMenu"));
    connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
    menu->popup(globalPosition);
}

void CommandWindow::saveEquation(const QString& latex) {
    if (m_busy) return;
    QFileDialog dialog(this, tr("Save LaTeX result"), QStringLiteral("equation.tex"),
                       tr("LaTeX source (*.tex)"));
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setFileMode(QFileDialog::AnyFile);
    dialog.setDefaultSuffix(QStringLiteral("tex"));
    if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty()) return;
    QSaveFile file(dialog.selectedFiles().front());
    const auto text = QStringLiteral("\\documentclass{article}\n\\usepackage{amsmath,amssymb,xcolor}\n"
        "\\begin{document}\n\\[\n%1\n\\]\n\\end{document}\n").arg(latex).toUtf8();
    if (!file.open(QIODevice::WriteOnly) || file.write(text) != text.size() || !file.commit())
        QMessageBox::warning(this, tr("Save LaTeX result"), tr("The equation could not be saved. %1").arg(file.errorString()));
}

void CommandWindow::appendDiagnostic(const QString& text,quint64 identifier) {
    constexpr qsizetype maximumLinks=4096;
    QList<quint64> discarded;
    while(m_diagnosticLinks.size()>=maximumLinks){discarded.append(m_diagnosticLinks.front().identifier);m_diagnosticLinks.removeFirst();}
    if(!discarded.isEmpty())emit diagnosticLinksRemoved(discarded);
    m_diagnosticLinks.append({m_transcript.size(),text.size(),identifier});
    m_transcript+=text+'\n';refreshTranscript();
}

quint64 CommandWindow::diagnosticAt(int position) const {
    for(const auto& link:m_diagnosticLinks)if(position>=link.start&&position<link.start+link.length)return link.identifier;
    return 0;
}

void CommandWindow::clearTranscript() {
    QList<quint64> discarded;for(const auto& link:m_diagnosticLinks)discarded.append(link.identifier);
    m_diagnosticLinks.clear();if(!discarded.isEmpty())emit diagnosticLinksRemoved(discarded);
    m_equations.clear();
    m_equationStorage = 0;
    m_transcript.clear();
    rebuild(m_input, true);
}

QString CommandWindow::inputPrefix() const {
    if (m_scriptInput) return m_scriptInput->prompt;
    if (!m_busy) return QStringLiteral(">> ");
    return m_stopping ? tr("Stopping…") : tr("Running… (Ctrl+C to stop)");
}

void CommandWindow::updateInputAccess() {
    setReadOnly(!acceptsInput());
    viewport()->setCursor(acceptsInput() ? Qt::IBeamCursor : Qt::ArrowCursor);
}

void CommandWindow::setBusy(bool busy) {
    if (m_busy == busy) return;
    m_busy = busy;
    m_stopping = false;
    if (m_scriptInput) clearScriptInput();
    else {
        updateInputAccess();
        rebuild(m_input);
    }
}

void CommandWindow::requestScriptInput(const QString& prompt) {
    if (!m_busy || m_stopping || m_scriptInput) return;
    m_scriptInput = ScriptInput{normalizedInput(prompt), m_input};
    updateInputAccess();
    rebuild({}, true);
    ensureCursorVisible();
}

void CommandWindow::finishScriptInput(const QString& visibleReply) {
    m_transcript += m_scriptInput->prompt + visibleReply + QLatin1Char('\n');
    const auto draft = std::move(m_scriptInput->commandDraft);
    m_scriptInput.reset();
    updateInputAccess();
    rebuild(draft, true);
}

void CommandWindow::clearScriptInput() {
    if (m_scriptInput) finishScriptInput({});
}

void CommandWindow::setStopping() {
    if (!m_busy || m_stopping) return;
    m_stopping = true;
    if (m_scriptInput) clearScriptInput();
    else rebuild(m_input);
}

bool CommandWindow::selectionIsInput() const {
    if (!acceptsInput()) return false;
    const auto cursor = textCursor();
    return cursor.selectionStart() >= m_inputStart;
}

void CommandWindow::makeInputEditable(bool deleting) {
    auto cursor = textCursor();
    if (cursor.selectionStart() < m_inputStart) {
        if (deleting && cursor.hasSelection() && cursor.selectionEnd() > m_inputStart) {
            const int end = cursor.selectionEnd();
            cursor.setPosition(m_inputStart); cursor.setPosition(end, QTextCursor::KeepAnchor);
        } else cursor.movePosition(QTextCursor::End);
        setTextCursor(cursor);
    }
}

void CommandWindow::safeCut() {
    if (!selectionIsInput()) { copy(); return; }
    QTextEdit::cut();
}

void CommandWindow::interruptInput() {
    if (m_busy) {
        if (m_stopping) return;
        m_historyIndex = static_cast<int>(m_history.size()); m_draft.clear();
        m_stopping = true;
        if (m_scriptInput) finishScriptInput(m_input + QStringLiteral("^C"));
        else {
            m_transcript += QStringLiteral("^C\n");
            rebuild({}, true);
        }
        ensureCursorVisible(); emit interruptRequested();
        return;
    }
    QString visible=m_input;visible.replace(QStringLiteral("\n"),QStringLiteral("\n... "));
    m_transcript+=QStringLiteral(">> ")+visible+QStringLiteral("^C\n");
    m_historyIndex=static_cast<int>(m_history.size());m_draft.clear();
    rebuild({},true);ensureCursorVisible();emit interruptRequested();
}

void CommandWindow::keyPressEvent(QKeyEvent* event) {
    if ((m_busy && event->key() == Qt::Key_C && event->modifiers() == Qt::ControlModifier) ||
        (isAwaitingScriptInput() && event->key() == Qt::Key_Escape)) {
        interruptInput(); event->accept(); return;
    }
    if(event->matches(QKeySequence::Copy)) {
        if(textCursor().hasSelection())copy();else if(!m_busy)interruptInput();
        event->accept();return;
    }
    if (event->matches(QKeySequence::SelectAll)) {
        QTextEdit::keyPressEvent(event); return;
    }
    if (event->matches(QKeySequence::Cut)) { safeCut(); return; }
    if (event->matches(QKeySequence::Paste)) {
        if (acceptsInput()) insertFromMimeData(QApplication::clipboard()->mimeData());
        return;
    }
    if (event->matches(QKeySequence::Undo) || event->matches(QKeySequence::Redo)) return;
    const int key = event->key();
    if (key == Qt::Key_Return || key == Qt::Key_Enter) {
        if(const auto identifier=diagnosticAt(textCursor().position());identifier&&textCursor().position()<m_inputStart) {
            emit diagnosticActivated(identifier);return;
        }
        if (const auto identifier = equationAt(textCursor().position()); identifier && textCursor().position() < m_inputStart) {
            showEquationMenu(identifier, viewport()->mapToGlobal(cursorRect().bottomLeft()));
            return;
        }
        if (isAwaitingScriptInput()) {
            const auto reply = m_input;
            finishScriptInput(reply);
            emit scriptInputSubmitted(reply);
            return;
        }
        if (m_busy) return;
        if (event->modifiers() & Qt::ShiftModifier) {
            makeInputEditable(); QTextEdit::insertPlainText(QStringLiteral("\n"));
        } else if (!m_input.trimmed().isEmpty()) emit commandSubmitted(m_input);
        return;
    }
    const auto cursor = textCursor();
    if (!m_busy && cursor.position() >= m_inputStart && !m_history.isEmpty() &&
        ((key == Qt::Key_Up && cursor.block().position() <= m_inputStart) ||
         (key == Qt::Key_Down && cursor.block() == document()->lastBlock()))) {
        if (m_historyIndex == m_history.size()) m_draft = m_input;
        m_historyIndex = std::clamp(m_historyIndex + (key == Qt::Key_Up ? -1 : 1),
                                    0, static_cast<int>(m_history.size()));
        setInputText(m_historyIndex == m_history.size() ? m_draft : m_history[m_historyIndex]);
        return;
    }
    if (key == Qt::Key_Backspace || key == Qt::Key_Delete) {
        if (!acceptsInput()) return;
        if (!cursor.hasSelection() && cursor.position() < m_inputStart) return;
        if (!cursor.hasSelection() && key == Qt::Key_Backspace && cursor.position() == m_inputStart) return;
        if (cursor.hasSelection() && cursor.selectionEnd() <= m_inputStart) return;
        makeInputEditable(true); QTextEdit::keyPressEvent(event); return;
    }
    if (key == Qt::Key_Home && !(event->modifiers() & Qt::ControlModifier) && cursor.position() >= m_inputStart) {
        auto home = cursor;
        home.setPosition(std::max(m_inputStart, cursor.block().position()),
            event->modifiers() & Qt::ShiftModifier ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor);
        setTextCursor(home); return;
    }
    const bool insertion = !event->text().isEmpty() && !(event->modifiers() & Qt::ControlModifier);
    if (insertion || key == Qt::Key_Tab) {
        if (!acceptsInput()) return;
        makeInputEditable();
        if (key == Qt::Key_Tab) QTextEdit::insertPlainText(QStringLiteral("    "));
        else QTextEdit::keyPressEvent(event);
        return;
    }
    QTextEdit::keyPressEvent(event);
}

QMimeData* CommandWindow::createMimeDataFromSelection() const {
    const auto cursor = textCursor();
    auto text = cursor.selectedText();
    if (!text.contains(QChar::ObjectReplacementCharacter)) return QTextEdit::createMimeDataFromSelection();
    text.replace(QChar::ParagraphSeparator, QLatin1Char('\n'));
    auto* data = new QMimeData;
    data->setText(expandMathematics(std::move(text), cursor.selectionStart()));
    return data;
}

bool CommandWindow::canInsertFromMimeData(const QMimeData* source) const {
    return source && source->hasText() && acceptsInput();
}

void CommandWindow::insertFromMimeData(const QMimeData* source) {
    if (!canInsertFromMimeData(source)) return;
    const auto text = normalizedInput(source->text());
    if (isAwaitingScriptInput() && !fitsScriptReply(text)) return;
    makeInputEditable();
    QTextEdit::insertPlainText(text);
}

void CommandWindow::inputMethodEvent(QInputMethodEvent* event) {
    if (!acceptsInput()) { event->ignore(); return; }
    makeInputEditable(); QTextEdit::inputMethodEvent(event);
}

void CommandWindow::focusInEvent(QFocusEvent* event) {
    const int previous = verticalScrollBar()->value();
    const bool following = previous >= verticalScrollBar()->maximum() - 1;
    QTextEdit::focusInEvent(event);
    if (!following) verticalScrollBar()->setValue(previous);
}

void CommandWindow::mousePressEvent(QMouseEvent* event) {
    m_pressPoint = event->position().toPoint();
    const bool left = event->button() == Qt::LeftButton;
    m_pressedDiagnostic = left ? diagnosticAt(cursorForPosition(m_pressPoint).position()) : 0;
    m_pressedEquation = left ? equationAt(m_pressPoint) : 0;
    m_equationPressCursor = m_pressedEquation && selectionIsInput() ? textCursor() : QTextCursor();
    QTextEdit::mousePressEvent(event);
}

void CommandWindow::mouseReleaseEvent(QMouseEvent* event) {
    QTextEdit::mouseReleaseEvent(event);
    const auto diagnostic = std::exchange(m_pressedDiagnostic, 0);
    const auto equation = std::exchange(m_pressedEquation, 0);
    const auto commandCursor = std::exchange(m_equationPressCursor, QTextCursor());
    const auto position = event->position().toPoint();
    if (event->button() != Qt::LeftButton ||
        (position - m_pressPoint).manhattanLength() >= QApplication::startDragDistance()) return;
    if (diagnostic && diagnosticAt(cursorForPosition(position).position()) == diagnostic)
        emit diagnosticActivated(diagnostic);
    else if (equation && equationAt(position) == equation) {
        if (!commandCursor.isNull()) {
            const int vertical = verticalScrollBar()->value();
            const int horizontal = horizontalScrollBar()->value();
            setTextCursor(commandCursor);
            verticalScrollBar()->setValue(vertical);
            horizontalScrollBar()->setValue(horizontal);
        }
        showEquationMenu(equation, event->globalPosition().toPoint());
    }
}

void CommandWindow::mouseMoveEvent(QMouseEvent* event) {
    QTextEdit::mouseMoveEvent(event);
    const auto position = event->position().toPoint();
    const bool linked = equationAt(position) || diagnosticAt(cursorForPosition(position).position());
    viewport()->setCursor(linked ? Qt::PointingHandCursor : (acceptsInput() ? Qt::IBeamCursor : Qt::ArrowCursor));
}

void CommandWindow::contextMenuEvent(QContextMenuEvent* event) {
    QMenu menu(this);
    if (const auto identifier = equationAt(event->pos()); identifier && addEquationActions(menu, identifier))
        menu.addSeparator();
    if(const auto identifier=diagnosticAt(cursorForPosition(event->pos()).position())) {
        menu.addAction(tr("Go to diagnostic source"),this,[this,identifier]{emit diagnosticActivated(identifier);});
        menu.addSeparator();
    }
    auto* copyAction = menu.addAction(tr("Copy"), this, &QTextEdit::copy);
    copyAction->setEnabled(textCursor().hasSelection());
    auto* cutAction = menu.addAction(tr("Cut"), this, &CommandWindow::safeCut);
    cutAction->setEnabled(textCursor().hasSelection() && selectionIsInput());
    auto* pasteAction = menu.addAction(tr("Paste"), this, [this] { insertFromMimeData(QApplication::clipboard()->mimeData()); });
    pasteAction->setEnabled(canInsertFromMimeData(QApplication::clipboard()->mimeData()));
    menu.addSeparator(); menu.addAction(tr("Select All"), this, &QTextEdit::selectAll);
    menu.exec(event->globalPos());
}

} // namespace penta
