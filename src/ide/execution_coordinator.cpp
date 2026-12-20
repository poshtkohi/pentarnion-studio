#include "execution_coordinator.hpp"
#include "runtime/model_workspace.hpp"
#include "worksheet_format.hpp"
#include "plotting/native_export.hpp"

#include <QMetaObject>
#include <QFileInfo>
#include <QStandardPaths>
#include <QCryptographicHash>
#include <QBuffer>
#include <QImage>
#include <QImageWriter>
#include <QUuid>

#include <algorithm>
#include <cmath>

#include <exception>
#include <map>
#include <utility>

namespace penta {
namespace {
std::filesystem::path nativePath(const QString& path) {
#ifdef _WIN32
    return std::filesystem::path(path.toStdWString());
#else
    return std::filesystem::path(path.toUtf8().constData());
#endif
}

void setNativeDocumentOptions(const SourceSnapshot& source, const QString& cacheBase,
                              language::AnalysisOptions& analysis, runtime::ExecutionOptions& execution) {
    auto cacheRoot = nativePath(cacheBase);
    if (source.command) {
        if (!source.odeProjectManifestPath.isEmpty())
            execution.odeProjectLibrary = ode::ProjectLibraryOptions{nativePath(source.odeProjectManifestPath)};
    } else if (!source.path.isEmpty()) {
        const auto path = nativePath(QFileInfo(source.path).absoluteFilePath());
        execution.odeProjectLibrary = runtime::documentNativeLibraryForSource(path);
        cacheRoot = (execution.odeProjectLibrary ? execution.odeProjectLibrary->identity : path).parent_path();
    } else if (!source.worksheetCell.isEmpty()) {
        const auto& document = source.worksheetDocument.isEmpty()
            ? source.worksheetSession : source.worksheetDocument;
        execution.odeProjectLibrary = runtime::documentNativeLibraryForSource(
            cacheRoot / nativePath(QStringLiteral("untitled-worksheet-") + document + QStringLiteral(".pw")));
    }
    execution.odeCacheDirectory = cacheRoot / ".penta-cache" / "odes";
    if (source.worksheetCell.isEmpty()) return;

    std::string owner = "Untitled worksheet";
    if (!source.path.isEmpty()) {
        const auto path = execution.odeProjectLibrary ? execution.odeProjectLibrary->identity
            : nativePath(QFileInfo(source.path).absoluteFilePath());
        const auto utf8 = path.generic_u8string();
        owner.assign(utf8.begin(), utf8.end());
    }
    analysis.sourceIdentity = worksheet::cellIdentity(owner, source.worksheetCell.toStdString());
    if (!source.worksheetCodeCells.isEmpty()) {
        auto& cells = execution.nativeWorksheetCells.emplace();
        cells.reserve(static_cast<std::size_t>(source.worksheetCodeCells.size()));
        for (const auto& cell : source.worksheetCodeCells)
            cells.push_back(worksheet::cellIdentity(owner, cell.toStdString()));
    }
}

QString interactiveOwner(const SourceSnapshot& source) {
    if (!source.worksheetSession.isEmpty()) return QStringLiteral("worksheet:") + source.worksheetSession;
    if (source.documentId) return QStringLiteral("source:") + QString::number(source.documentId);
    if (source.command) return QStringLiteral("command");
    return QStringLiteral("path:") + source.path;
}
void appendSnapshotImports(SourceSnapshot& snapshot,const QVector<ImportedSourceSnapshot>& imported) {
    for(const auto& source:imported)
        if(std::ranges::none_of(snapshot.imports,[&](const auto& prior) {
            return source.path==prior.path&&source.diskHash==prior.diskHash;
        }))snapshot.imports.append(source);
}

void appendImportSnapshots(SourceSnapshot& snapshot,const language::AnalysisResult& analysis) {
    for(const auto& dependency:analysis.dependencies){
        if(!dependency.source)continue;
        ImportedSourceSnapshot imported;
        imported.path=QString::fromUtf8(dependency.identity.data(),static_cast<qsizetype>(dependency.identity.size()));
        const QByteArray bytes(dependency.source->data(),static_cast<qsizetype>(dependency.source->size()));
        imported.diskHash=QCryptographicHash::hash(bytes,QCryptographicHash::Sha256);
        QString editorText=QString::fromUtf8(bytes);
        if(!editorText.isEmpty()&&editorText.front()==QChar(0xfeff))editorText.remove(0,1);
        editorText.replace(QStringLiteral("\r\n"),QStringLiteral("\n"));
        editorText.replace(QChar('\r'),QChar('\n'));
        imported.editorHash=QCryptographicHash::hash(editorText.toUtf8(),QCryptographicHash::Sha256);
        snapshot.imports.append(std::move(imported));
    }
}

std::vector<unsigned char> encodeWorksheetImage(int width,int height,int dpi,
    const std::vector<unsigned char>& rgb,const char* format) {
    QImage image(width,height,QImage::Format_RGB888);
    if(image.isNull())throw std::runtime_error("Cannot allocate the worksheet export image.");
    const auto stride=static_cast<std::size_t>(width)*3;
    for(int row=0;row<height;++row)
        std::copy_n(rgb.data()+static_cast<std::size_t>(row)*stride,stride,image.scanLine(row));
    const auto pixelsPerMetre=static_cast<int>(std::lround(dpi/.0254));
    image.setDotsPerMeterX(pixelsPerMetre);
    image.setDotsPerMeterY(pixelsPerMetre);
    QByteArray bytes;
    QBuffer output(&bytes);
    if(!output.open(QIODevice::WriteOnly))throw std::runtime_error("Cannot open the worksheet export image buffer.");
    QImageWriter writer(&output,format);
    if(QByteArrayView(format)=="JPEG")writer.setQuality(95);
    if(!writer.write(image))throw std::runtime_error(writer.errorString().toStdString());
    return {bytes.begin(),bytes.end()};
}
}

ExecutionCoordinator::ExecutionCoordinator(QObject* parent)
    : QObject(parent),
      m_backgroundSession(QUuid::createUuid().toString(QUuid::WithoutBraces)),
      m_backgroundJobs(std::make_shared<runtime::BackgroundJobs>()),
      m_worker([this](std::stop_token stop) { workerLoop(stop); }) {}

ExecutionCoordinator::~ExecutionCoordinator() {
    cancel();
    cancelAllBackground();
    m_worker.request_stop();
    m_condition.notify_all();
    // Core analysis/evaluation are cancellable and resource bounded. Joining
    // prevents any callback from surviving its owning window.
    if (m_worker.joinable()) m_worker.join();
    cancelAllBackground();
}

std::vector<runtime::BackgroundJobSnapshot> ExecutionCoordinator::backgroundSnapshots() const {
    return m_backgroundJobs->snapshots();
}

bool ExecutionCoordinator::cancelBackground(std::uint64_t id) {
    return m_backgroundJobs->cancel(id);
}

void ExecutionCoordinator::cancelAllBackground() {
    m_backgroundJobs->cancelAll();
}

QString ExecutionCoordinator::backgroundSession() const {
    std::lock_guard lock(m_mutex);
    return m_backgroundSession + QLatin1Char('/') + QString::number(m_generation);
}

quint64 ExecutionCoordinator::submit(WorkKind kind, QVector<SourceSnapshot> sources) {
    Request request;
    request.kind = kind;
    request.sources = std::move(sources);
    return enqueue(std::move(request));
}

quint64 ExecutionCoordinator::previewGeometry(GeometryTask build) {
    Request request;
    request.kind=WorkKind::RunModel;
    request.geometry=std::move(build);
    return enqueue(std::move(request));
}

quint64 ExecutionCoordinator::restoreArchivedJob(SourceSnapshot destination,
        std::shared_ptr<const std::string> archive, QString binding) {
    Request request;
    request.kind=WorkKind::RestoreWorksheetJobResult;
    request.sources.append(std::move(destination));
    request.archivedJobResult=std::move(archive);
    request.archiveBinding=std::move(binding);
    return enqueue(std::move(request));
}

quint64 ExecutionCoordinator::enqueue(Request request) {
    std::lock_guard lock(m_mutex);
    if (m_activeCancellation) m_activeCancellation->store(true);
    if (m_pending) m_pending->cancellation->store(true);
    request.id = ++m_nextRequest;
    request.generation = m_generation;
    request.cancellation = std::make_shared<std::atomic_bool>(false);
    const quint64 id = request.id;
    m_pending = std::move(request);
    m_condition.notify_all();
    return id;
}

quint64 ExecutionCoordinator::resetWorkspace() {
    std::lock_guard lock(m_mutex);
    if (m_activeCancellation) m_activeCancellation->store(true);
    if (m_pending) m_pending->cancellation->store(true);
    Request request;
    request.id = ++m_nextRequest;
    request.generation = ++m_generation;
    m_interactions.clear();
    retireLiveResults();
    request.kind = WorkKind::ResetWorkspace;
    request.cancellation = std::make_shared<std::atomic_bool>(false);
    const quint64 id = request.id;
    m_pending = std::move(request);
    m_condition.notify_all();
    return id;
}

void ExecutionCoordinator::cancel() {
    std::lock_guard lock(m_mutex);
    if (m_activeCancellation) m_activeCancellation->store(true);
    if (m_pending) m_pending->cancellation->store(true);
    m_condition.notify_all();
}

bool ExecutionCoordinator::submitScriptInput(quint64 requestId, quint64 promptId, const QString& reply) {
    std::lock_guard lock(m_mutex);
    if (!m_pendingScriptInput || m_pendingScriptInput->requestId!=requestId ||
        m_pendingScriptInput->promptId!=promptId || m_pendingScriptInput->reply ||
        !m_activeCancellation || m_activeCancellation->load()) return false;
    m_pendingScriptInput->reply=reply.toUtf8().toStdString();
    m_condition.notify_all();
    return true;
}

std::optional<std::string> ExecutionCoordinator::requestScriptInput(quint64 requestId,
    const std::shared_ptr<std::atomic_bool>& cancellation, std::string_view prompt, std::stop_token stop) {
    std::unique_lock lock(m_mutex);
    if (m_activeCancellation!=cancellation || cancellation->load() || stop.stop_requested()) return {};
    const auto promptId=++m_nextPrompt;
    m_pendingScriptInput.emplace(PendingScriptInput{requestId,promptId,{}});
    const auto text=QString::fromUtf8(prompt.data(),static_cast<qsizetype>(prompt.size()));
    if (!QMetaObject::invokeMethod(this,[this,requestId,promptId,text,cancellation] {
        if (!cancellation->load()) emit scriptInputRequested(requestId,promptId,text);
    },Qt::QueuedConnection)) {
        m_pendingScriptInput.reset();
        return {};
    }
    m_condition.wait(lock,stop,[&] { return cancellation->load() || m_pendingScriptInput->reply.has_value(); });
    auto reply=std::move(m_pendingScriptInput->reply);
    m_pendingScriptInput.reset();
    if (cancellation->load() || stop.stop_requested()) return {};
    return reply;
}

void ExecutionCoordinator::postScriptInputOutput(quint64 requestId, const runtime::ExecutionResult& result) {
    ConsoleInputOutput output;
    output.requestId=requestId;
    output.clear=result.clearConsole;
    const auto first=std::min(result.consoleInputShown,result.output.size());
    output.lines.assign(result.output.begin()+first,result.output.end());
    if (first<result.outputEvents.size())
        output.events.assign(result.outputEvents.begin()+first,result.outputEvents.end());
    for (const auto index : result.warningOutputLines)
        if (index>=first) output.warnings.push_back(index-first);
    QMetaObject::invokeMethod(this,[this,output=std::move(output)] { emit scriptInputProgress(output); },
        Qt::QueuedConnection);
}

void ExecutionCoordinator::releaseWorksheet(const QString& id) {
    if (id.isEmpty()) return;
    std::lock_guard lock(m_mutex);
    m_releasedWorksheets.insert(id);
    retireLiveResults(QStringLiteral("worksheet:") + id);
    std::erase_if(m_interactions,[&id](const Request& request) {
        return request.sources.front().worksheetSession==id;
    });
    if(m_activeWorksheet==id&&m_activeCancellation)m_activeCancellation->store(true);
    if(m_pending&&!m_pending->sources.isEmpty()&&m_pending->sources.front().worksheetSession==id)
        m_pending->cancellation->store(true);
    m_condition.notify_all();
}

#include "interactive_coordinator.inc"

void ExecutionCoordinator::setWorksheetValidator(std::function<bool(quint64,const SourceSnapshot&)> validator) {
    m_worksheetValidator=std::move(validator);
}

bool ExecutionCoordinator::approveWorksheetOperation(quint64 requestId,SourceSnapshot snapshot,
    const std::shared_ptr<std::atomic_bool>& cancellation) {
    struct Approval {
        std::mutex mutex;
        std::condition_variable updated;
        std::optional<bool> accepted;
    };
    auto approval=std::make_shared<Approval>();
    if(!QMetaObject::invokeMethod(this,[this,requestId,snapshot=std::move(snapshot),approval,cancellation] {
        const bool accepted=!cancellation->load()&&m_worksheetValidator&&m_worksheetValidator(requestId,snapshot);
        {
            std::lock_guard lock(approval->mutex);
            approval->accepted=accepted;
        }
        approval->updated.notify_one();
    },Qt::QueuedConnection))return false;
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
    std::unique_lock lock(approval->mutex);
    while(!approval->accepted&&!cancellation->load()&&std::chrono::steady_clock::now()<deadline)
        approval->updated.wait_for(lock,std::chrono::milliseconds(25));
    return approval->accepted.value_or(false)&&!cancellation->load();
}

void ExecutionCoordinator::postConsoleProgress(ConsoleProgress progress) {
    std::shared_ptr<ConsoleProgress> queued;
    {
        std::lock_guard lock(m_mutex);
        // A clear starts its own delivery so lines cannot coalesce across it.
        if (!m_pendingConsoleProgress || m_pendingConsoleProgress->requestId!=progress.requestId ||
            progress.clear) {
            queued=std::make_shared<ConsoleProgress>(std::move(progress));
            m_pendingConsoleProgress=queued;
        } else if (progress.hasOutput) {
            if (m_pendingConsoleProgress->hasOutput) m_pendingConsoleProgress->text+=QLatin1Char('\n');
            m_pendingConsoleProgress->text+=progress.text;
            m_pendingConsoleProgress->hasOutput=true;
        }
    }
    if (queued) QMetaObject::invokeMethod(this,[this,queued] {
        {
            std::lock_guard lock(m_mutex);
            if (m_pendingConsoleProgress==queued) m_pendingConsoleProgress.reset();
        }
        emit consoleProgress(*queued);
    },Qt::QueuedConnection);
}

void ExecutionCoordinator::postWorksheetPlot(WorksheetPlotProgress progress) {
    bool alreadyQueued=false;
    {
        std::lock_guard lock(m_mutex);
        alreadyQueued=m_pendingWorksheetPlot.has_value();
        m_pendingWorksheetPlot=std::move(progress);
    }
    if(alreadyQueued)return;
    QMetaObject::invokeMethod(this,[this] {
        std::optional<WorksheetPlotProgress> latest;
        {
            std::lock_guard lock(m_mutex);
            latest.swap(m_pendingWorksheetPlot);
        }
        if(latest)emit worksheetPlotProgress(*latest);
    },Qt::QueuedConnection);
}

void ExecutionCoordinator::workerLoop(std::stop_token stop) {
    runtime::InterpreterSession session;
    std::map<QString, runtime::InterpreterSession> worksheets;
    std::map<std::uint64_t, RestoredPanelSession> restoredPanels;
    quint64 sessionGeneration = 0;
    while (!stop.stop_requested()) {
        Request request;
        QSet<QString> released;
        {
            std::unique_lock lock(m_mutex);
            if (!m_condition.wait(lock, stop, [this] {
                return m_pending.has_value() || !m_releasedWorksheets.isEmpty() || !m_interactions.empty();
            })) return;
            if (stop.stop_requested()) return;
            released.swap(m_releasedWorksheets);
            if (m_pending) {
                request = std::move(*m_pending);
                m_pending.reset();
            } else if (!m_interactions.empty()) {
                request=std::move(m_interactions.front());
                m_interactions.pop_front();
            }
            if (request.id) {
                m_activeInteraction=request.interactive ? request.interactive->panel : 0;
                m_activeInteractionOwner=request.interactive ? interactiveOwner(request.sources.front()) : QString();
                m_activeCancellation = request.cancellation;
                m_activeWorksheet=request.sources.isEmpty()?QString():request.sources.front().worksheetSession;
            }
        }
        if (!released.isEmpty()) {
            for (const auto& id : released) worksheets.erase(id);
            std::erase_if(restoredPanels,[&released](const auto& item) {
                return released.contains(item.second.worksheet);
            });
            for (const auto& job : backgroundSnapshots()) {
                if (!job.origin.cell.empty() && released.contains(QString::fromStdString(job.origin.document)))
                    cancelBackground(job.id);
            }
        }
        if (!request.id) continue;
        if (request.interactive) {
            runInteractive(request,session,worksheets,restoredPanels,sessionGeneration);
            continue;
        }
        WorkResult result;
        result.requestId = request.id;
        result.kind = request.kind;
        const bool worksheetRun = request.kind == WorkKind::RunWorksheetAll || request.kind == WorkKind::RunWorksheetCell;
        const bool restoreJob=request.kind==WorkKind::RestoreWorksheetJobResult;
        if ((worksheetRun||restoreJob) && !request.sources.isEmpty())
            result.worksheetSession=request.sources.front().worksheetSession;
        try {
            if (request.generation != sessionGeneration || request.kind == WorkKind::ResetWorkspace) {
                cancelAllBackground();
                session.reset();
                sessionGeneration = request.generation;
            }
            auto* worksheetSession=(worksheetRun||restoreJob)&&!result.worksheetSession.isEmpty()
                ? &worksheets[result.worksheetSession] : nullptr;
            if (worksheetSession && request.kind == WorkKind::RunWorksheetAll) {
                for (const auto& job : backgroundSnapshots())
                    if (!job.origin.cell.empty() && job.origin.document == result.worksheetSession.toStdString())
                        cancelBackground(job.id);
                worksheetSession->reset();
            }
            struct CheckedWorksheet {
                std::vector<language::Symbol> bindings;
                std::string algebraId, gammaSource;
                double gamma = 1;
                bool initialized = false;
                bool failed = false;
            };
            std::map<QString, CheckedWorksheet> checkedWorksheets;
            // Geometry preview has no source snapshots. It never enters the
            // interpreter and cannot execute user statements or alter a session.
            if (request.geometry && !request.cancellation->load()) request.geometry(*request.cancellation);
            SourceSnapshot invokedWorksheetDependencies;
            for (auto& source : request.sources) {
                if (request.cancellation->load() || stop.stop_requested()) { result.cancelled = true; break; }
                language::AnalysisOptions options;
                options.algebraId = source.algebraId.toStdString();
                options.languageVersion = source.languageVersion.toStdString();
                options.gamma = source.gamma;
                options.cancellation = request.cancellation;
                FileWorkResult file;
                file.snapshot = std::move(source);
                if(worksheetRun)appendSnapshotImports(file.snapshot,invokedWorksheetDependencies.imports);
                options.sourceIdentity=file.snapshot.path.toUtf8().toStdString();
                if(restoreJob) {
                    if(!worksheetSession||!request.archivedJobResult)
                        throw std::runtime_error("Missing destination worksheet or archived result.");
                    if(!approveWorksheetOperation(request.id,file.snapshot,request.cancellation)) {
                        result.cancelled=true;
                    } else {
                        runtime::ExecutionOptions execution;
                        execution.cancellation=request.cancellation;
                        const auto restored=worksheetSession->restoreArchivedJobResult(*request.archivedJobResult,
                            request.archiveBinding.toStdString(),options,execution);
                        result.cancelled=restored.status==runtime::ExecutionStatus::Cancelled;
                        if(restored.ok())result.restoredBinding=request.archiveBinding;
                        else if(!result.cancelled) {
                            const auto* error=restored.runtimeDiagnostics.empty()?nullptr:&restored.runtimeDiagnostics.front();
                            result.internalError=error?QString::fromStdString(error->message)
                                : tr("The archived result could not be restored.");
                        }
                    }
                    result.files.append(std::move(file));
                    break;
                }
                const bool worksheetGroup = !file.snapshot.worksheetCell.isEmpty();
                if (worksheetGroup) {
                    if (options.sourceIdentity.empty()) options.sourceIdentity = "Untitled worksheet";
                    options.sourceIdentity = worksheet::cellIdentity(options.sourceIdentity, file.snapshot.worksheetCell.toStdString());
                }
                auto* checkState = worksheetGroup && request.kind == WorkKind::CheckProject
                    ? &checkedWorksheets[file.snapshot.path] : nullptr;
                if (checkState && checkState->failed) continue;
                if (checkState && checkState->initialized) {
                    options.initialSymbols = checkState->bindings;
                    options.algebraId = checkState->algebraId;
                    options.gammaSource = checkState->gammaSource;
                    options.gamma = checkState->gamma;
                }
                const QString sourceDirectory=worksheetGroup&&!file.snapshot.worksheetDirectory.isEmpty()
                    ? file.snapshot.worksheetDirectory
                    : file.snapshot.command&&!file.snapshot.commandDirectory.isEmpty()
                    ? file.snapshot.commandDirectory
                    : !file.snapshot.command&&!file.snapshot.path.isEmpty()
                    ? QFileInfo(file.snapshot.path).absolutePath()
                    : !file.snapshot.projectPath.isEmpty()?QFileInfo(file.snapshot.projectPath).absolutePath()
                    : QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
                options.sourceDirectory = nativePath(sourceDirectory);
                const std::string_view text(file.snapshot.source.constData(),
                                            static_cast<std::size_t>(file.snapshot.source.size()));
                if (request.kind == WorkKind::RunModel) {
                    runtime::ExecutionOptions run;
                    run.cancellation=request.cancellation;
                    run.dataDirectory=file.snapshot.projectPath.isEmpty()?options.sourceDirectory:
                        nativePath(QFileInfo(file.snapshot.projectPath).absolutePath());
                    const auto inspect=std::move(file.snapshot.inspectModel);
                    file.execution=runtime::executeModel(text,options,run,inspect);
                    file.analysis=file.execution->analysis;
                    result.cancelled=request.cancellation->load() ||
                        file.execution->status==runtime::ExecutionStatus::Cancelled;
                } else if (request.kind == WorkKind::RunFile || request.kind == WorkKind::RunCommand || worksheetRun) {
                    runtime::ExecutionOptions execution;
                    execution.cancellation = request.cancellation;
                    execution.backgroundJobs = m_backgroundJobs;
                    execution.uiGuiHost = true;
                    execution.consoleInput=[this,id=request.id,cancellation=request.cancellation,stop]
                            (std::string_view prompt,bool) {
                        return requestScriptInput(id,cancellation,prompt,stop);
                    };
                    if (!worksheetRun) execution.consoleInputProgress=[this,id=request.id]
                            (const runtime::ExecutionResult& current) {
                        postScriptInputOutput(id,current);
                    };
                    execution.movieView = file.snapshot.movieView;
                    execution.uiRestoredPanels = file.snapshot.restoredControlPanels;
                    execution.backgroundOrigin.session =
                        (m_backgroundSession + QLatin1Char('/') + QString::number(request.generation)).toStdString();
                    execution.backgroundOrigin.document = worksheetGroup ? file.snapshot.worksheetSession.toStdString()
                        : file.snapshot.command ? "command" : file.snapshot.documentId
                        ? "source:" + std::to_string(file.snapshot.documentId) : file.snapshot.path.toStdString();
                    execution.backgroundOrigin.cell = file.snapshot.worksheetCell.toStdString();
                    execution.backgroundOrigin.revision = std::to_string(file.snapshot.revision);
                    execution.backgroundOrigin.worksheetInputHash=file.snapshot.worksheetInputHash.toStdString();
                    if (!worksheetRun) execution.consoleProgress=[&](std::string_view line,bool clear) {
                        postConsoleProgress({request.id,file.snapshot,
                            QString::fromUtf8(line.data(),static_cast<qsizetype>(line.size())),clear});
                    };
                    std::vector<runtime::FigureAction> pendingFigures;
                    std::size_t pendingPoints=0;
                    auto lastPublish=std::chrono::steady_clock::time_point{};
                    auto publishFigures=[&]{
                        if(pendingFigures.empty())return;
                        FigureProgress progress;progress.requestId=request.id;progress.snapshot=file.snapshot;progress.actions=std::move(pendingFigures);
                        pendingFigures.clear();pendingPoints=0;lastPublish=std::chrono::steady_clock::now();
                        QMetaObject::invokeMethod(this,[this,progress=std::move(progress)]{emit figureProgress(progress);},Qt::QueuedConnection);
                    };
                    if (!worksheetRun) execution.figureProgress=[&](const std::vector<runtime::FigureAction>& actions){
                        for(const auto& action:actions){for(const auto& curve:action.curves)pendingPoints+=curve.points.size();if(action.mesh)pendingPoints+=action.mesh->points.size();}
                        pendingFigures.insert(pendingFigures.end(),actions.begin(),actions.end());
                        if(pendingFigures.size()>=128||pendingPoints>=200000||std::chrono::steady_clock::now()-lastPublish>=std::chrono::milliseconds(100))publishFigures();
                    };
                    execution.immediateEffect=[&](runtime::ImmediateEffect effect,const runtime::ExecutionResult& current) {
                        auto snapshot=file.snapshot;
                        appendImportSnapshots(snapshot,current.analysis);
                        if (effect==runtime::ImmediateEffect::ClearConsole) {
                            postConsoleProgress({request.id,std::move(snapshot),{},true,false});
                            return true;
                        }
                        publishFigures();
                        const auto& actions=current.figureActions;
                        FigureProgress progress{request.id,std::move(snapshot),
                            {actions.begin()+current.figureActionsShown,actions.end()-1},true};
                        return QMetaObject::invokeMethod(this,[this,progress=std::move(progress)] {
                            emit figureProgress(progress);
                        },Qt::QueuedConnection);
                    };
                    const QString cacheBase = file.snapshot.command && !file.snapshot.projectPath.isEmpty()
                        ? QFileInfo(file.snapshot.projectPath).absolutePath()
                        : QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
                    const QString dataBase = !file.snapshot.command && !worksheetRun && !file.snapshot.projectPath.isEmpty()
                        ? QFileInfo(file.snapshot.projectPath).absolutePath() : sourceDirectory;
                    execution.dataDirectory = nativePath(dataBase);
                    setNativeDocumentOptions(file.snapshot, cacheBase, options, execution);
                    if (worksheetSession) {
                        auto lastPlot=std::chrono::steady_clock::time_point{};
                        execution.worksheetFigureProgress=[&](const language::AnalysisResult& analysis,
                                std::span<const runtime::FigureAction> actions) {
                            const auto now=std::chrono::steady_clock::now();
                            if(request.cancellation->load())return;
                            if(actions.empty()) {
                                auto snapshot=file.snapshot;
                                appendImportSnapshots(snapshot,analysis);
                                lastPlot={};
                                postWorksheetPlot({request.id,std::move(snapshot),{}});
                                return;
                            }
                            if(now-lastPlot<std::chrono::milliseconds(120))return;
                            constexpr std::size_t previewPayloadLimit=200000;
                            std::size_t payload=0;
                            for(const auto& action:actions) {
                                const auto increment=plotting::worksheetFigurePayload(action);
                                if(increment>previewPayloadLimit-payload)return;
                                payload+=increment;
                            }
                            if(!payload)return;
                            std::vector<runtime::FigureAction> visible;
                            using Kind=runtime::FigureActionKind;
                            for(const auto& action:actions) {
                                if(!plotting::worksheetExportAction(action)&&action.kind!=Kind::Undock&&
                                   action.kind!=Kind::Dock&&action.kind!=Kind::TileDesktop&&action.kind!=Kind::TileStudio)
                                    visible.push_back(action);
                            }
                            if(visible.empty())return;
                            auto snapshot=file.snapshot;
                            appendImportSnapshots(snapshot,analysis);
                            auto frame=std::make_shared<const runtime::WorksheetFigureFrame>(
                                runtime::WorksheetFigureFrame{{},std::move(visible)});
                            lastPlot=now;
                            postWorksheetPlot({request.id,std::move(snapshot),std::move(frame)});
                        };
                        execution.worksheetNumericPreviews=true;
                        execution.nativeFigureExport=true;
                        execution.encodeWorksheetJpeg=[](int width,int height,int dpi,const std::vector<unsigned char>& rgb){
                            return encodeWorksheetImage(width,height,dpi,rgb,"JPEG");
                        };
                        execution.encodeWorksheetPlotPreview=[](int width,int height,int dpi,const std::vector<unsigned char>& rgb){
                            return encodeWorksheetImage(width,height,dpi,rgb,"PNG");
                        };
                        execution.acceptWorksheetExports=[&](const language::AnalysisResult& analysis) {
                            auto snapshot=file.snapshot;
                            appendImportSnapshots(snapshot,analysis);
                            return approveWorksheetOperation(request.id,std::move(snapshot),request.cancellation);
                        };
                        file.execution = worksheetSession->runCell(text, options, execution);
                    }
                    else if (request.kind == WorkKind::RunCommand) file.execution = session.submit(text, options, execution);
                    else file.execution = session.runFile(text, options, execution);
                    publishFigures();
                    file.analysis = file.execution->analysis;
                    result.cancelled = file.execution->status == runtime::ExecutionStatus::Cancelled;
                } else {
                    file.analysis = language::analyse(text, options);
                    result.cancelled = file.analysis.cancelled;
                    if (checkState) {
                        checkState->failed = !file.analysis.ok();
                        if (!checkState->failed) {
                            checkState->initialized = true;
                            checkState->bindings = file.analysis.symbols;
                            checkState->algebraId = file.analysis.program.algebraId;
                            checkState->gammaSource = file.analysis.program.gammaSource;
                            checkState->gamma = file.analysis.program.gamma;
                        }
                    }
                }
                appendImportSnapshots(file.snapshot,file.analysis);
                const bool failedCell = worksheetRun && file.execution && !file.execution->ok();
                if(worksheetRun&&!failedCell&&!result.cancelled)
                    appendSnapshotImports(invokedWorksheetDependencies,file.snapshot.imports);
                result.files.append(std::move(file));
                if (result.cancelled || failedCell) break;
            }
            if (request.kind == WorkKind::CheckFile || request.kind == WorkKind::CheckProject || result.files.isEmpty())
                result.cancelled = result.cancelled || request.cancellation->load();
        } catch (const std::exception& error) {
            result.internalError = QString::fromUtf8(error.what());
        } catch (...) {
            result.internalError = QStringLiteral("Unexpected worker failure.");
        }
        {
            std::lock_guard lock(m_mutex);
            m_activeCancellation.reset();
            m_activeWorksheet.clear();
        }
        if (!stop.stop_requested()) {
            QMetaObject::invokeMethod(this, [this, result = std::move(result)] {
                emit finished(result);
            }, Qt::QueuedConnection);
        }
    }
}

} // namespace penta
