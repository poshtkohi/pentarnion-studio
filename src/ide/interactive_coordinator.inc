bool ExecutionCoordinator::submitInteractive(const SourceSnapshot& source, const runtime::UiInput& event) {
    return enqueueInteractive({source},event,{});
}

bool ExecutionCoordinator::submitRestoredInteractive(QVector<SourceSnapshot> prefix,
        const std::string& panelKey, const runtime::UiInput& event) {
    if (prefix.isEmpty() || prefix.back().worksheetSession.isEmpty() || panelKey.empty()) return false;
    return enqueueInteractive(std::move(prefix),event,panelKey);
}

bool ExecutionCoordinator::enqueueInteractive(QVector<SourceSnapshot> sources, const runtime::UiInput& event,
        std::string panelKey) {
    const auto& source=sources.back();
    std::lock_guard lock(m_mutex);
    if (m_releasedWorksheets.contains(source.worksheetSession)) return false;
    if (!m_interactions.empty() && event.kind==runtime::UiInputKind::Change) {
        auto& tail=m_interactions.back();
        if (tail.interactive->kind==runtime::UiInputKind::Change &&
            tail.interactive->panel==event.panel && tail.generation==m_generation) {
            for (const auto& [key,value]:event.changes) tail.interactive->changes.insert_or_assign(key,value);
            return true;
        }
    }
    constexpr std::size_t maximumQueuedInteractions=64;
    if (m_interactions.size()>=maximumQueuedInteractions) return false;
    Request request;
    request.id=++m_nextRequest;
    request.generation=m_generation;
    request.interactive=event;
    request.restoredPanelKey=std::move(panelKey);
    request.cancellation=std::make_shared<std::atomic_bool>(false);
    std::erase_if(m_liveResults,[](const auto& item) {return item.second.discard.expired();});
    if (event.kind==runtime::UiInputKind::Change) {
        request.discardLiveResult=std::make_shared<std::atomic_bool>(false);
        auto& current=m_liveResults[event.panel];
        if (const auto previous=current.discard.lock()) previous->store(true);
        current={interactiveOwner(source),request.discardLiveResult};
    } else {
        // A Run or button separates live updates without revoking the result
        // accepted ahead of it. The next Change gets a fresh association.
        m_liveResults.erase(event.panel);
    }
    request.sources=std::move(sources);
    m_interactions.push_back(std::move(request));
    m_condition.notify_all();
    return true;
}

void ExecutionCoordinator::cancelInteractive(std::uint64_t panel) {
    std::lock_guard lock(m_mutex);
    if (m_activeInteraction==panel && m_activeCancellation) {
        m_activeCancellation->store(true);
    }
    if (const auto live=m_liveResults.find(panel);live!=m_liveResults.end()) {
        if (const auto discard=live->second.discard.lock()) discard->store(true);
        m_liveResults.erase(live);
    }
    // Retiring this panel preserves ordinary work and actions for other panels.
    std::erase_if(m_interactions,[panel](const Request& request) {
        return request.interactive->panel==panel;
    });
    m_condition.notify_all();
}

void ExecutionCoordinator::stopInteractiveOwner(const SourceSnapshot& source) {
    const auto owner=interactiveOwner(source);
    std::lock_guard lock(m_mutex);
    retireLiveResults(owner);
    if (m_activeInteraction!=0 && m_activeInteractionOwner==owner && m_activeCancellation)
        m_activeCancellation->store(true);
    std::erase_if(m_interactions,[&owner](const Request& request) {
        return request.interactive->kind!=runtime::UiInputKind::Close &&
               interactiveOwner(request.sources.front())==owner;
    });
    m_condition.notify_all();
}

void ExecutionCoordinator::retireLiveResults(const QString& owner) {
    for (auto it=m_liveResults.begin();it!=m_liveResults.end();) {
        if (!owner.isEmpty() && it->second.owner!=owner) {
            ++it;
            continue;
        }
        if (const auto discard=it->second.discard.lock()) discard->store(true);
        it=m_liveResults.erase(it);
    }
}

std::optional<ExecutionCoordinator::RestoredPanelSession> ExecutionCoordinator::prepareRestoredPanel(
        Request& request, InteractiveWorkResult& result) {
    auto& origin=result.file.snapshot;
    const auto reject=[&](QString message) -> std::optional<RestoredPanelSession> {
        result.error=std::move(message);
        return std::nullopt;
    };
    if (!approveWorksheetOperation(request.id,origin,request.cancellation)) {
        result.cancelled=true;
        return std::nullopt;
    }

    runtime::InterpreterSession candidate;
    for (const auto& source:request.sources) {
        if (source.worksheetSession!=origin.worksheetSession)
            return reject(tr("The saved control has an invalid worksheet source. Run to Cursor once to enable it."));
        const bool target=&source==&request.sources.back();
        language::AnalysisOptions analysis;
        analysis.algebraId=source.algebraId.toStdString();
        analysis.languageVersion=source.languageVersion.toStdString();
        analysis.gamma=source.gamma;
        analysis.cancellation=request.cancellation;
        analysis.sourceIdentity=source.path.toUtf8().toStdString();
        analysis.sourceDirectory=nativePath(source.worksheetDirectory.isEmpty()
            ? QFileInfo(source.path).absolutePath() : source.worksheetDirectory);

        runtime::ExecutionOptions setup;
        setup.cancellation=request.cancellation;
        setup.nativeFigureExport=true;
        setup.uiGuiHost=true;
        setup.uiRestoringWorksheet=true;
        if (target) setup.uiRestorePanelKey=request.restoredPanelKey;
        setup.uiRestoredPanels=source.restoredControlPanels;
        setup.movieView=source.movieView;
        setup.worksheetNumericPreviews=true;
        setup.backgroundOrigin.document=source.worksheetSession.toStdString();
        setup.backgroundOrigin.cell=source.worksheetCell.toStdString();
        setup.backgroundOrigin.worksheetInputHash=source.worksheetInputHash.toStdString();
        setup.backgroundOrigin.revision=std::to_string(source.revision);
        setup.backgroundOrigin.session=(m_backgroundSession + QLatin1Char('/') +
            QString::number(request.generation)).toStdString();
        setup.dataDirectory=analysis.sourceDirectory;
        setNativeDocumentOptions(source, QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation),
                                 analysis, setup);
        setup.acceptWorksheetExports=[](const language::AnalysisResult&) { return false; };

        const std::string_view text(source.source.constData(),static_cast<std::size_t>(source.source.size()));
        const auto execution=candidate.runCell(text,analysis,setup);
        if (execution.status==runtime::ExecutionStatus::Cancelled) {
            result.cancelled=true;
            return std::nullopt;
        }
        if (!execution.ok()) {
            const auto& diagnostics=execution.runtimeDiagnostics;
            if (!diagnostics.empty() && diagnostics.front().code=="R2740")
                return reject(QString::fromStdString(diagnostics.front().message));
            return reject(tr("The saved control could not be restored from its setup. Run to Cursor once to enable it."));
        }
        appendImportSnapshots(origin,execution.analysis);
    }
    const auto panel=candidate.interactivePanelId(origin.worksheetSession.toStdString(),origin.worksheetCell.toStdString(),
        request.restoredPanelKey,origin.worksheetInputHash.toStdString());
    if (!panel) return reject(tr("The saved control no longer matches its defining group. Run to Cursor once to enable it."));
    if (!approveWorksheetOperation(request.id,origin,request.cancellation)) {
        result.cancelled=true;
        return std::nullopt;
    }
    return RestoredPanelSession{origin.worksheetSession,origin.worksheetInputHash,panel,std::move(candidate)};
}

void ExecutionCoordinator::runInteractive(Request& request, runtime::InterpreterSession& session,
        std::map<QString,runtime::InterpreterSession>& worksheets,
        std::map<std::uint64_t,RestoredPanelSession>& restoredPanels, quint64 sessionGeneration) {
    InteractiveWorkResult result;
    auto event=*request.interactive;
    result.panel=event.panel;
    result.file.snapshot=request.restoredPanelKey.empty() ? std::move(request.sources.back()) : request.sources.back();
    result.file.snapshot.interactiveCallback=true;
    const auto& origin=result.file.snapshot;
    auto* selected=&session;
    if (!origin.worksheetSession.isEmpty()) {
        const auto worksheet=worksheets.find(origin.worksheetSession);
        selected=worksheet==worksheets.end()?nullptr:&worksheet->second;
    }
    const bool restored=!request.restoredPanelKey.empty();
    if (request.generation==sessionGeneration && !request.cancellation->load()) {
        try {
            auto isolated=restored ? restoredPanels.find(event.panel) :
                std::ranges::find_if(restoredPanels,[&](const auto& item) {
                    return item.second.worksheet==origin.worksheetSession && item.second.panel==event.panel;
                });
            if (isolated!=restoredPanels.end()) {
                if (event.kind==runtime::UiInputKind::Close) {
                    restoredPanels.erase(isolated);
                    selected=nullptr;
                } else if (isolated->second.worksheet==origin.worksheetSession &&
                           isolated->second.inputHash==origin.worksheetInputHash) {
                    selected=&isolated->second.interpreter;
                    event.panel=isolated->second.panel;
                } else {
                    result.cancelled=true;
                    selected=nullptr;
                }
            } else if (restored) {
                if (event.kind==runtime::UiInputKind::Close) selected=nullptr;
                else {
                    const auto live=selected ? selected->interactivePanelId(origin.worksheetSession.toStdString(),
                        origin.worksheetCell.toStdString(),request.restoredPanelKey,origin.worksheetInputHash.toStdString()) : 0;
                    if (live) event.panel=live;
                    else {
                        selected=nullptr;
                        if (auto prepared=prepareRestoredPanel(request,result)) {
                            const auto inserted=restoredPanels.emplace(result.panel,std::move(*prepared)).first;
                            selected=&inserted->second.interpreter;
                            event.panel=inserted->second.panel;
                        }
                    }
                }
            }
            if (selected) {
                if (restored) result.restoredPanel=event.panel;
                runtime::ExecutionOptions options;
                options.cancellation=request.cancellation;
                options.uiGuiHost=true;
                options.backgroundJobs=m_backgroundJobs;
                options.backgroundOrigin.document=origin.worksheetSession.toStdString();
                options.backgroundOrigin.cell=origin.worksheetCell.toStdString();
                options.backgroundOrigin.worksheetInputHash=origin.worksheetInputHash.toStdString();
                options.backgroundOrigin.revision=std::to_string(origin.revision);
                options.backgroundOrigin.session=(m_backgroundSession + QLatin1Char('/') +
                    QString::number(request.generation)).toStdString();
                options.worksheetNumericPreviews=true;
                if (restored) options.movieView=origin.movieView;
                options.acceptWorksheetExports=[&](const language::AnalysisResult&) {
                    return approveWorksheetOperation(request.id,origin,request.cancellation);
                };
                options.encodeWorksheetJpeg=[](int width,int height,int dpi,const std::vector<unsigned char>& rgb) {
                    return encodeWorksheetImage(width,height,dpi,rgb,"JPEG");
                };
                options.encodeWorksheetPlotPreview=[](int width,int height,int dpi,const std::vector<unsigned char>& rgb) {
                    return encodeWorksheetImage(width,height,dpi,rgb,"PNG");
                };
                result.file.execution=selected->interactiveInput(event,options);
                result.file.analysis=result.file.execution->analysis;
                result.cancelled=result.file.execution->status==runtime::ExecutionStatus::Cancelled;
            } else if (!restored && event.kind!=runtime::UiInputKind::Close) result.cancelled=true;
        } catch (const std::exception& error) {
            result.error=QString::fromUtf8(error.what());
        }
    } else result.cancelled=true;
    {
        std::lock_guard lock(m_mutex);
        m_activeCancellation.reset();
        m_activeWorksheet.clear();
        m_activeInteraction=0;
        m_activeInteractionOwner.clear();
    }
    QMetaObject::invokeMethod(this,[this,result=std::move(result),
                                   discard=std::move(request.discardLiveResult)]() mutable {
        {
            std::lock_guard lock(m_mutex);
            result.pending=m_activeInteraction==result.panel ||
                std::ranges::any_of(m_interactions,[&result](const auto& pending) {
                    return pending.interactive->panel==result.panel;
                });
            result.superseded=discard && discard->load();
        }
        emit interactiveFinished(result);
    },Qt::QueuedConnection);
}
