#pragma once

#include "execution_coordinator.hpp"
#include "worksheet_format.hpp"

#include <QHash>
#include <QStringList>
#include <QWidget>
#include <functional>
#include <memory>

class QAction;
class QFileSystemWatcher;
class QTextDocument;
class QTextEdit;
class QTextFormat;

namespace penta {
class FigureManager;
class WorksheetBoundary;
class WorksheetSurface;
class WorksheetMathInput;
class WorksheetEquationEdit;
class WorksheetSymbolPanel;

class WorksheetEditor final : public QWidget {
    Q_OBJECT
public:
    explicit WorksheetEditor(bool renderingEnabled, QWidget* parent = nullptr);
    void setEditorFont(const QFont&);
    ~WorksheetEditor() override;
    bool open(const QString& path, QString* error);
    bool save(const QString& path, bool overwrite, QString* error);
    bool exportCode(const QString& path, bool overwrite, QString* error) const;
    std::unique_ptr<QTextDocument> printSnapshot() const;
    void adoptRenamedPath(const QString& path);
    QString path() const { return m_path; }
    QString session() const { return m_session; }
    quint64 sourceRevision() const { return m_revision; }
    void setBackgroundJobCount(std::size_t count);
    bool navigateBackgroundCell(const QString& id);
    const std::vector<worksheet::RecordedJob>& recordedBackgroundJobs() const { return m_model.backgroundJobs; }
    void recordBackgroundJobs(const std::vector<runtime::BackgroundJobSnapshot>&);
    bool isRecordedBackgroundJobCurrent(const worksheet::RecordedJob&) const;
    bool isBackgroundJobSourceCurrent(const runtime::BackgroundJobSnapshot&) const;
    SourceSnapshot archivedJobDestination() const;
    bool acceptsArchivedJobDestination(const SourceSnapshot&) const;
    bool isModified() const;
    bool hasUnsavedState() const;
    bool supportsUndo() const;
    bool supportsRedo() const;
    bool hasSelection() const;
    void undo();
    void redo();
    void cut();
    void copy();
    void paste();
    void selectAll();
    QTextEdit* activeEditor() const;
    QVector<SourceSnapshot> snapshots(bool all) const;
    QVector<SourceSnapshot> snapshotsThroughCursor() const;
    void beginRun(bool all,const SourceSnapshot& last);
    void finishRun() { m_runInFlight = false; }
    bool accepts(const SourceSnapshot& source) const;
    void acceptLiveFigure(const WorksheetPlotProgress& progress);
    void acceptResult(const FileWorkResult& file);
    using SavedPanelFactory = std::function<QWidget*(const runtime::UiPanelSnapshot&)>;
    void setSavedPanelFactory(SavedPanelFactory);
    QVector<SourceSnapshot> savedInteractivePrefix(const QString& cell) const;
    void rememberInteractivePanel(const runtime::UiPanelSnapshot&);
    void mountInteractivePanel(const QString& cell, const QString& key, QWidget*);
    void removeStoredPanelWidget(const QString& cell, const QString& key);
    void navigate(const SourceSnapshot& snapshot, language::SourceSpan span);
    void invalidateImports();
    void dependencyChanged(const QString& path);
    void clearOutputs();
    struct AssistantContext {
        QString groupId, source, selection, algebraId, languageVersion;
        double gamma = 1;
        quint64 revision = 0;
    };
    AssistantContext assistantContext() const;
    QString graphicalHelpToken() const;
    QString incompleteMathGroup(bool all, bool throughCursor) const;

signals:
    void changed();
    void worksheetStateChanged();
    void sessionRetired(const QString& session);
    void runRequested(bool all);
    void runToCursorRequested();
    void stopRequested();
    void backgroundJobsRequested();
    void exportRequested();
    void statusMessage(const QString&);
    void externalSourceRequested(const QString&, const QByteArray&, quint64 offset, quint64 length);
    void explainMathRequested(const QString& worksheetName, const QString& group, const QString& algebra,
                              double gamma, const QString& language, const QString& text,
                              const QString& latex, const QString& algebraDeclarations);

private:
    friend class WorksheetBoundary;
    friend class WorksheetSurface;
    struct InlineResult;
    struct GroupRange { QString id; int marker, start, end; };
    int activeIndex() const;
    WorksheetEquationEdit* activeEquationEditor() const;
    int position(const QString& id) const;
    void buildDocument();
    void synchronizeDocument();
    void insert(worksheet::CellKind kind, const std::optional<worksheet::MathNode>& math = {});
    void insertMath();
    void insertMathItem(const QString& item, bool isTemplate);
    void updateMathInputs();
    void selectMathGroup(const QString& key);
    void commitMathInput(const QString& key, const worksheet::MathNode& math);
    QString earlierAlgebraDeclarations(const QString& key) const;
    void remove();
    void resetPath(QString path, QByteArray hash);
    void refreshWatchers();
    void invalidateFrom(int position, bool retire = true);
    void retireSession();
    QVector<SourceSnapshot> snapshots(int first, int last) const;
    void queueLayout();
    void layoutOutputs();
    bool eventFilter(QObject* watched, QEvent* event) override;
    void showPlots(const QString& id);
    void replaceOutput(const QString& id, InlineResult* replacement = nullptr);
    void restoreRecordings();
    void restoreInteractivePanels();
    int layoutInteractivePanel(const QString& key, int marker, int width, int y, int viewportHeight);
    void resetOutputs();
    worksheet::ViewState captureViewState() const;
    void restoreViewState();
    void markStateChanged();
    void prepareResultPanel(InlineResult& output);
    void rememberNumericalDisplay(const QString& key,std::size_t eventIndex);
    QByteArray resultContextHash(int through,bool includeHistory=true) const;
    QSizeF boundarySize(const QTextFormat& format) const;
    QStringList checkedNames() const;
    void jumpToDefinition(const QString& name);

    worksheet::Worksheet m_model;
    std::vector<worksheet::Cell> m_savedCells;
    worksheet::ViewState m_savedViewState;
    std::optional<int> m_restoreScroll;
    bool m_stateDirty = false;
    QVector<GroupRange> m_ranges;
    QHash<QString, InlineResult*> m_outputs;
    SavedPanelFactory m_savedPanelFactory;
    QHash<QString, QWidget*> m_controlHosts;
    QHash<QString, int> m_controlsHeights;
    QHash<QString, WorksheetMathInput*> m_mathInputs;
    QHash<QString, int> m_mathHeights;
    QHash<QString, QString> m_previousByMarker;
    QString m_path, m_session, m_executionDirectory;
    QStringList m_retiredJobSessions;
    QString m_lastEquationGroup;
    WorksheetSurface* m_surface = nullptr;
    WorksheetSymbolPanel* m_symbols = nullptr;
    QAction* m_showSymbols = nullptr;
    QAction* m_backgroundJobs = nullptr;
    QFileSystemWatcher* m_watcher = nullptr;
    std::uint64_t m_plotDisplayOrder=0;
    QByteArray m_diskHash;
    int m_endMarker = 0;
    int m_fontWheelRemainder = 0;
    quint64 m_revision = 1;
    std::size_t m_execution = 0;
    bool m_renderingEnabled, m_rebuilding = false, m_layoutQueued = false;
    bool m_orderedRun = false, m_runInFlight = false;
    SourceSnapshot m_lastRunGroup;
};

} // namespace penta
