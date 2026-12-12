#pragma once

#include <QImage>
#include <QTextEdit>
#include <QStringList>
#include <QVector>
#include <optional>

class QMenu;

namespace penta {

// The console keeps a protected transcript and one active prompt or status.
// Output is inserted before the current input, never into a separate widget.
class CommandWindow final : public QTextEdit {
    Q_OBJECT
public:
    explicit CommandWindow(QWidget* parent = nullptr);
    void setEditorFont(const QFont&);
    QString inputText() const;
    QString transcriptText() const;
    int inputStart() const { return m_inputStart; }
    void setInputText(const QString& text, bool select = false);
    void commitCommand(const QString& command);
    void appendOutput(const QString& text);
    void appendMathematics(const QString& plain, const QString& latex);
    void beginTranscriptBatch();
    void endTranscriptBatch();
    void appendDiagnostic(const QString& text, quint64 identifier);
    void appendError(const QString& text) { appendDiagnostic(text, 0); }
    void interruptInput();
    void clearTranscript();
    void setBusy(bool busy);
    bool isBusy() const { return m_busy; }
    void requestScriptInput(const QString& prompt);
    void clearScriptInput();
    bool isAwaitingScriptInput() const { return m_scriptInput.has_value(); }
    void setStopping();
    bool isStopping() const { return m_stopping; }
    QStringList history() const { return m_history; }
    void setHistory(QStringList history);

signals:
    void commandSubmitted(const QString& command);
    void scriptInputSubmitted(const QString& reply);
    void interruptRequested();
    void diagnosticActivated(quint64 identifier);
    void diagnosticLinksRemoved(const QList<quint64>& identifiers);

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    QMimeData* createMimeDataFromSelection() const override;
    void insertFromMimeData(const QMimeData* source) override;
    bool canInsertFromMimeData(const QMimeData* source) const override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void inputMethodEvent(QInputMethodEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;

private:
    void rebuild(const QString& input, bool cursorAtEnd = false, bool selectInput = false);
    void refreshTranscript();
    QString expandMathematics(QString text, qsizetype first) const;
    void rebuildMathematics();
    void resizeMathematics();
    bool addEquationActions(QMenu& menu, quint64 identifier);
    void showEquationMenu(quint64 identifier, const QPoint& globalPosition);
    void saveEquation(const QString& latex);
    quint64 equationAt(const QPoint& position) const;
    quint64 equationAt(int position) const;
    bool acceptsInput() const { return !m_busy || isAwaitingScriptInput(); }
    QString inputPrefix() const;
    void updateInputAccess();
    void finishScriptInput(const QString& visibleReply);
    void makeInputEditable(bool deleting = false);
    bool selectionIsInput() const;
    void safeCut();
    static QString normalizedInput(QString text);
    quint64 diagnosticAt(int position) const;
    struct DiagnosticLink { qsizetype start=0, length=0; quint64 identifier=0; };
    QVector<DiagnosticLink> m_diagnosticLinks;
    quint64 m_pressedDiagnostic=0;
    QPoint m_pressPoint;
    struct Equation {
        qsizetype start = 0, length = 0;
        quint64 identifier = 0;
        QString plain, latex;
        QImage image;
        qreal renderPointSize = 13.0;
        qsizetype storage() const { return (plain.size() + latex.size()) * 2 + image.sizeInBytes(); }
    };
    QVector<Equation> m_equations;
    qsizetype m_equationStorage = 0;
    quint64 m_nextEquation = 0, m_pressedEquation = 0;
    QTextCursor m_equationPressCursor;
    qsizetype m_imageSlots = 0;
    int m_transcriptBatch = 0;
    int m_fontWheelRemainder = 0;
    bool m_transcriptPending = false;
    QString m_transcript; // Contains the terminating newline of every output line.
    QString m_input;
    struct ScriptInput { QString prompt, commandDraft; };
    std::optional<ScriptInput> m_scriptInput;
    int m_inputStart = 3;
    bool m_internalChange = false;
    bool m_busy = false;
    bool m_stopping = false;
    QStringList m_history;
    int m_historyIndex = 0;
    QString m_draft;
};

} // namespace penta
