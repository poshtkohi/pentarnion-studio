WorksheetEditor* MainWindow::interactiveWorksheet(const QString& session) const {
    if (session.isEmpty()) return nullptr;
    for (int index=0; index<m_workspaceTabs->count(); ++index) {
        auto* candidate=qobject_cast<WorksheetEditor*>(m_workspaceTabs->widget(index));
        if (candidate && candidate->session()==session) return candidate;
    }
    return nullptr;
}

bool MainWindow::interactiveSourceCurrent(const SourceSnapshot& origin) const {
    if (!importSnapshotsAreCurrent(origin)) return false;
    if (!origin.worksheetSession.isEmpty()) {
        const auto* sheet=interactiveWorksheet(origin.worksheetSession);
        return sheet && sheet->accepts(origin);
    }
    return origin.command || snapshotIsCurrent(origin);
}

void MainWindow::removeInteractivePanel(std::uint64_t id, bool retire) {
    const auto it=m_interactivePanels.find(id);
    if (it==m_interactivePanels.end()) return;
    const auto view=it->second;
    m_interactivePanels.erase(it);
    if (m_execution) m_execution->cancelInteractive(id);
    if (retire && m_execution && !m_closing) {
        runtime::UiInput close{};
        close.panel=id;
        close.kind=runtime::UiInputKind::Close;
        if (view.savedKey.empty()) m_execution->submitInteractive(view.source,close);
        else m_execution->submitRestoredInteractive({view.source},view.savedKey,close);
    }
    if (view.widget) {
        view.widget->hide();
        view.widget->deleteLater();
    }
}

void MainWindow::retireInteractivePanels(const QString& worksheet, quint64 documentId) {
    std::vector<std::uint64_t> removed;
    for (const auto& [id,view]:m_interactivePanels) {
        if ((!worksheet.isEmpty() && view.source.worksheetSession==worksheet) ||
            (documentId && view.source.documentId==documentId) ||
            (worksheet.isEmpty() && documentId==0 && view.source.worksheetSession.isEmpty()))
            removed.push_back(id);
    }
    for (auto id:removed) removeInteractivePanel(id, worksheet.isEmpty() && !documentId);
}

void MainWindow::pruneInteractivePanels() {
    std::vector<std::uint64_t> removed;
    for (const auto& [id,view]:m_interactivePanels)
        if (!view.widget || !interactiveSourceCurrent(view.source)) removed.push_back(id);
    for (auto id:removed) removeInteractivePanel(id,true);
}

InteractivePanelWidget* MainWindow::createInteractivePanel(const runtime::UiPanelSnapshot& panel,
    const SourceSnapshot& origin, WorksheetEditor* sheet, QWidget* host, bool resumeOnInput) {
    const QPointer<WorksheetEditor> owner(sheet);
    auto submit=[this,owner,origin](const auto& input) {
        const auto entry=m_interactivePanels.find(input.panel);
        if (!m_execution || entry==m_interactivePanels.end() || !interactiveSourceCurrent(origin)) return false;
        if (entry->second.savedKey.empty()) return m_execution->submitInteractive(origin,input);
        if (!owner) return false;
        auto prefix=owner->savedInteractivePrefix(origin.worksheetCell);
        return !prefix.isEmpty() && m_execution->submitRestoredInteractive(std::move(prefix),entry->second.savedKey,input);
    };
    auto persist=[owner](const auto& snapshot) {
        if (owner) owner->rememberInteractivePanel(snapshot);
    };
    auto stop=[this,origin] {
        if (!m_execution) return;
        m_execution->stopInteractiveOwner(origin);
        for (const auto& [id,view]:m_interactivePanels) {
            (void)id;
            const auto& source=view.source;
            const bool sameOwner=!origin.worksheetSession.isEmpty()
                ? source.worksheetSession==origin.worksheetSession
                : source.worksheetSession.isEmpty() && source.documentId==origin.documentId &&
                  source.command==origin.command && source.path==origin.path;
            if (sameOwner && view.widget)
                static_cast<InteractivePanelWidget*>(view.widget.data())->stopPendingInputs();
        }
    };
    return new InteractivePanelWidget(panel,true,std::move(submit),std::move(persist),std::move(stop),host,resumeOnInput);
}

QWidget* MainWindow::createSavedInteractivePanel(WorksheetEditor* sheet, const runtime::UiPanelSnapshot& saved) {
    if (!saved.inlinePlacement || !saved.persist || !interactiveToolboxAvailable()) return nullptr;
    const auto prefix=sheet->savedInteractivePrefix(QString::fromStdString(saved.cell));
    if (prefix.isEmpty()) return nullptr;
    auto panel=saved;
    panel.id=m_nextSavedPanel++;
    const auto& origin=prefix.back();
    auto* widget=createInteractivePanel(panel,origin,sheet,nullptr,true);
    m_interactivePanels.emplace(panel.id,InteractiveView{widget,origin,saved.key});
    return widget;
}

void MainWindow::acceptInteractivePanels(const FileWorkResult& file) {
    if (!file.execution || !file.execution->uiPanels || !interactiveSourceCurrent(file.snapshot)) return;
    const auto& panels=*file.execution->uiPanels;
    auto* sheet=interactiveWorksheet(file.snapshot.worksheetSession);
    std::vector<std::uint64_t> removed;
    for (const auto& [id,view]:m_interactivePanels) {
        if (view.savedKey.empty() && view.source.worksheetSession==file.snapshot.worksheetSession &&
            std::ranges::none_of(panels,[&](const auto& panel){return panel.id==id;}))
            removed.push_back(id);
    }
    for (auto id:removed) removeInteractivePanel(id,false);

    for (const auto& panel:panels) {
        if (auto prior=m_interactivePanels.find(panel.id);prior!=m_interactivePanels.end()) {
            if (prior->second.widget)
                static_cast<InteractivePanelWidget*>(prior->second.widget.data())->accept(panel);
            continue;
        }
        const auto cell=QString::fromStdString(panel.cell);
        if (sheet && cell!=file.snapshot.worksheetCell) continue;
        const auto id=panel.id;
        const auto origin=file.snapshot;
        QWidget* host=panel.inlinePlacement && sheet ? nullptr : m_figures->interactiveFigureHost(panel.figure);
        if (!host && !(sheet && panel.inlinePlacement)) continue;
        if (sheet) {
            const auto restored=std::ranges::find_if(m_interactivePanels,[&](const auto& entry) {
                const auto& view=entry.second;
                return view.savedKey==panel.key && view.source.worksheetSession==origin.worksheetSession &&
                       view.source.worksheetCell==cell;
            });
            if (restored!=m_interactivePanels.end()) removeInteractivePanel(restored->first,true);
        }
        auto* widget=createInteractivePanel(panel,origin,sheet,host);
        m_interactivePanels.insert_or_assign(id,InteractiveView{widget,origin,{}});
        if (sheet) {
            sheet->rememberInteractivePanel(panel);
            sheet->removeStoredPanelWidget(cell,QString::fromStdString(panel.key));
        }
        if (host) {
            host->layout()->addWidget(widget);
            connect(host,&QObject::destroyed,this,[this,id]{
                const auto it=m_interactivePanels.find(id);
                if (it==m_interactivePanels.end()) return;
                const auto origin=it->second.source;
                m_interactivePanels.erase(it);
                m_execution->cancelInteractive(id);
                runtime::UiInput close{};
                close.panel=id;
                close.kind=runtime::UiInputKind::Close;
                if (!m_closing) m_execution->submitInteractive(origin,close);
            });
        } else {
            sheet->mountInteractivePanel(cell,QString::fromStdString(panel.key),widget);
        }
        widget->show();
    }
}

void MainWindow::applyInteractiveResult(const InteractiveWorkResult& result) {
    auto it=m_interactivePanels.find(result.panel);
    if (it==m_interactivePanels.end() || !it->second.widget) return;
    if (!interactiveSourceCurrent(result.file.snapshot)) {
        removeInteractivePanel(result.panel,true);
        return;
    }
    if (result.superseded) return;
    if (!result.file.execution) {
        if (!result.error.isEmpty() || result.cancelled)
            static_cast<InteractivePanelWidget*>(it->second.widget.data())->finished(
                result.error,result.cancelled,result.pending);
        return;
    }
    const auto& execution=*result.file.execution;
    auto* sheet=interactiveWorksheet(result.file.snapshot.worksheetSession);
    auto* control=static_cast<InteractivePanelWidget*>(it->second.widget.data());
    const bool inlinePanel=control->spec().inlinePlacement;
    std::optional<runtime::UiPanelSnapshot> restored;
    if (result.restoredPanel && execution.uiPanels) {
        const auto panel=std::ranges::find_if(*execution.uiPanels,[&](const auto& snapshot) {
            return snapshot.id==result.restoredPanel && snapshot.key==it->second.savedKey;
        });
        if (panel!=execution.uiPanels->end()) {
            const bool compatible=std::ranges::equal(control->spec().controls,panel->controls,
                [](const auto& first,const auto& second) {
                    return first.key==second.key && first.kind==second.kind && first.label==second.label &&
                           first.update==second.update && first.runRole==second.runRole &&
                           first.min==second.min && first.max==second.max && first.step==second.step &&
                           std::ranges::equal(first.choices,second.choices,[](const auto& a,const auto& b) {
                               return a.key==b.key && a.label==b.label && a.value==b.value;
                           });
                });
            if (!compatible) {
                control->finished(tr("The control layout changed. Run to Cursor to refresh it."),false,result.pending);
                return;
            }
            restored=*panel;
            restored->id=result.panel;
        }
    }
    const auto failure=execution.runtimeDiagnostics.empty() ? QString() :
        QString::fromStdString(execution.runtimeDiagnostics.front().message);
    if (!execution.runtimeDiagnostics.empty())
        appendProblems(result.file.snapshot,execution.runtimeDiagnostics);
    if (execution.ok()) {
        if (sheet && inlinePanel) {
            if (it->second.savedKey.empty() || !execution.outputEvents.empty() || execution.worksheetFigureFrame ||
                !execution.figureActions.empty() || execution.clearConsole)
                sheet->acceptResult(result.file);
        } else if (!execution.figureActions.empty()) m_figures->apply(execution.figureActions);
    }
    if (!sheet || !inlinePanel) {
        if (execution.clearConsole) m_console->clearTranscript();
        for (const auto& line:execution.output) appendCommandOutput(QString::fromStdString(line));
        appendConsoleDiagnostics(result.file.snapshot,execution.runtimeDiagnostics);
    }
    if (it->second.savedKey.empty()) acceptInteractivePanels(result.file);
    else if (restored) control->accept(*restored);
    it=m_interactivePanels.find(result.panel);
    if (it!=m_interactivePanels.end() && it->second.widget) {
        auto* widget=static_cast<InteractivePanelWidget*>(it->second.widget.data());
        widget->finished(!execution.ok() && failure.isEmpty() ? tr("The callback could not be evaluated.") : failure,
                        result.cancelled,result.pending);
    }
}
