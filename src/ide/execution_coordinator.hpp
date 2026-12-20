#pragma once

#include "runtime/interpreter.hpp"

#include <QByteArray>
#include <QMetaType>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QSet>
#include <QVector>

#include <atomic>
#include <condition_variable>
#include <functional>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

namespace penta {

namespace runtime { struct ModelWorkspace; }

enum class WorkKind { RunModel, CheckFile, CheckProject, RunFile, RunCommand, ResetWorkspace,
                      RunWorksheetAll, RunWorksheetCell, RestoreWorksheetJobResult };

struct ImportedSourceSnapshot {
    QString path;
    QByteArray diskHash;
    QByteArray editorHash;
};

struct SourceSnapshot {
    quint64 documentId = 0; // Zero denotes a source not open in an editor.
    quint64 revision = 0;
    QString path;
    QByteArray source;
    QByteArray diskHash;
    QString projectPath;
    QString commandDirectory; // Explicit current folder for this Command Window submission.
    QString algebraId = QStringLiteral("A_gamma_v1");
    QString languageVersion = QStringLiteral("0.2");
    double gamma = 1.0;
    bool command = false;
    QVector<ImportedSourceSnapshot> imports;
    std::shared_ptr<const plotting::MovieView> movieView;
    std::vector<runtime::UiPanelSnapshot> restoredControlPanels{};
    std::shared_ptr<const std::string> sourceOwner{}; // Lifetime for zero-copy retained callee text.
    bool retainedFrame=false;
    bool interactiveCallback=false;
    QString worksheetSession;
    QString worksheetCell;
    QString worksheetDocument; // Stable worksheet ID across execution session resets.
    QStringList worksheetCodeCells; // All code groups, including groups outside a partial run.
    QString worksheetDirectory; // Relative paths in an untitled worksheet follow the location bar.
    QByteArray worksheetInputHash; // Stable across edits after the executing group's source prefix.
    std::function<void(const runtime::ModelWorkspace&)> inspectModel{}; // Worker only, never capture UI objects.
    QString odeProjectManifestPath; // Explicit membership or Command Window project.
};

struct FileWorkResult {
    SourceSnapshot snapshot;
    language::AnalysisResult analysis;
    std::optional<runtime::ExecutionResult> execution;
};

struct WorkResult {
    quint64 requestId = 0;
    WorkKind kind = WorkKind::CheckFile;
    QVector<FileWorkResult> files;
    bool cancelled = false;
    QString internalError;
    QString worksheetSession;
    QString restoredBinding;
};
struct InteractiveWorkResult {
    std::uint64_t panel=0;
    std::uint64_t restoredPanel=0; // Runtime identity when the GUI submits with a temporary identity.
    FileWorkResult file;
    QString error;
    bool cancelled=false;
    bool pending=false;
    bool superseded=false;
};
struct FigureProgress {
    quint64 requestId=0;
    SourceSnapshot snapshot;
    std::vector<runtime::FigureAction> actions;
    bool closeAll=false;
};
struct ConsoleProgress {
    quint64 requestId=0;
    SourceSnapshot snapshot;
    QString text;
    bool clear=false;
    bool hasOutput=true;
};
struct ConsoleInputOutput {
    quint64 requestId=0;
    std::vector<std::string> lines;
    std::vector<runtime::OutputEvent> events;
    std::vector<std::size_t> warnings;
    bool clear=false;
};
struct WorksheetPlotProgress {
    quint64 requestId=0;
    SourceSnapshot snapshot;
    std::shared_ptr<const runtime::WorksheetFigureFrame> frame;
};

// Exactly one worker and one replaceable pending request. Inputs and outputs
// contain values only; the worker never reads documents or touches widgets.
class ExecutionCoordinator final : public QObject {
    Q_OBJECT
public:
    explicit ExecutionCoordinator(QObject* parent = nullptr);
    ~ExecutionCoordinator() override;
    quint64 submit(WorkKind kind, QVector<SourceSnapshot> sources);
    // Serial, replaceable CAD work. Capture immutable values only, never widgets.
    using GeometryTask = std::function<void(const std::atomic_bool&)>;
    quint64 previewGeometry(GeometryTask build);
    quint64 restoreArchivedJob(SourceSnapshot destination, std::shared_ptr<const std::string> archive, QString binding);
    quint64 resetWorkspace();
    bool submitInteractive(const SourceSnapshot&, const runtime::UiInput&);
    bool submitRestoredInteractive(QVector<SourceSnapshot> prefix, const std::string& panelKey,
        const runtime::UiInput&);
    void cancelInteractive(std::uint64_t panel);
    void stopInteractiveOwner(const SourceSnapshot&);
    void releaseWorksheet(const QString& id);
    // Configure on the GUI thread. The worker waits cancellably before publishing a side effect.
    void setWorksheetValidator(std::function<bool(quint64,const SourceSnapshot&)> validator);
    void cancel();
    bool submitScriptInput(quint64 requestId, quint64 promptId, const QString& reply);
    std::vector<runtime::BackgroundJobSnapshot> backgroundSnapshots() const;
    bool cancelBackground(std::uint64_t id);
    void cancelAllBackground();
    QString backgroundSession() const;

signals:
    void finished(const penta::WorkResult& result);
    void interactiveFinished(const penta::InteractiveWorkResult& result);
    void figureProgress(const penta::FigureProgress& result);
    void consoleProgress(const penta::ConsoleProgress& result);
    void scriptInputProgress(const penta::ConsoleInputOutput& output);
    void scriptInputRequested(quint64 requestId, quint64 promptId, const QString& prompt);
    void worksheetPlotProgress(const penta::WorksheetPlotProgress& result);

private:
    struct Request {
        quint64 id = 0;
        quint64 generation = 0;
        WorkKind kind = WorkKind::CheckFile;
        QVector<SourceSnapshot> sources;
        GeometryTask geometry;
        std::shared_ptr<const std::string> archivedJobResult;
        QString archiveBinding;
        std::optional<runtime::UiInput> interactive;
        std::string restoredPanelKey;
        std::shared_ptr<std::atomic_bool> discardLiveResult;
        std::shared_ptr<std::atomic_bool> cancellation;
    };
    quint64 enqueue(Request request);
    void retireLiveResults(const QString& owner = {}); // With m_mutex held.
    void workerLoop(std::stop_token stop);
    struct RestoredPanelSession {
        QString worksheet;
        QByteArray inputHash;
        std::uint64_t panel;
        runtime::InterpreterSession interpreter;
    };
    bool enqueueInteractive(QVector<SourceSnapshot>, const runtime::UiInput&, std::string panelKey);
    std::optional<RestoredPanelSession> prepareRestoredPanel(Request&, InteractiveWorkResult&);
    void runInteractive(Request&, runtime::InterpreterSession&, std::map<QString, runtime::InterpreterSession>&,
        std::map<std::uint64_t, RestoredPanelSession>&, quint64 sessionGeneration);
    void postConsoleProgress(ConsoleProgress progress);
    void postScriptInputOutput(quint64 requestId, const runtime::ExecutionResult& result);
    std::optional<std::string> requestScriptInput(quint64 requestId,
        const std::shared_ptr<std::atomic_bool>& cancellation, std::string_view prompt,
        std::stop_token stop);
    void postWorksheetPlot(WorksheetPlotProgress progress);
    bool approveWorksheetOperation(quint64 requestId,SourceSnapshot snapshot,
        const std::shared_ptr<std::atomic_bool>& cancellation);
    mutable std::mutex m_mutex;
    std::condition_variable_any m_condition;
    std::optional<Request> m_pending;
    std::deque<Request> m_interactions;
    struct LiveResult {
        QString owner;
        std::weak_ptr<std::atomic_bool> discard;
    };
    // Each entry marks the latest accepted live request before the next
    // deliberate action. The request and queued publication own its token.
    std::map<std::uint64_t,LiveResult> m_liveResults;
    std::uint64_t m_activeInteraction = 0;
    QString m_activeInteractionOwner;
    std::shared_ptr<ConsoleProgress> m_pendingConsoleProgress;
    struct PendingScriptInput {
        quint64 requestId;
        quint64 promptId;
        std::optional<std::string> reply;
    };
    std::optional<PendingScriptInput> m_pendingScriptInput;
    quint64 m_nextPrompt = 0;
    std::optional<WorksheetPlotProgress> m_pendingWorksheetPlot;
    QSet<QString> m_releasedWorksheets;
    std::shared_ptr<std::atomic_bool> m_activeCancellation;
    QString m_activeWorksheet;
    std::function<bool(quint64,const SourceSnapshot&)> m_worksheetValidator;
    quint64 m_nextRequest = 0;
    quint64 m_generation = 0;
    const QString m_backgroundSession;
    const std::shared_ptr<runtime::BackgroundJobs> m_backgroundJobs;
    std::jthread m_worker;
};

} // namespace penta

Q_DECLARE_METATYPE(penta::SourceSnapshot)
Q_DECLARE_METATYPE(penta::WorkResult)
Q_DECLARE_METATYPE(penta::FigureProgress)
Q_DECLARE_METATYPE(penta::ConsoleProgress)
