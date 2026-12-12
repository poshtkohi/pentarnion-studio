#include "main_window.hpp"
#include "math_results_view.hpp"
#include "worksheet_editor.hpp"
#include "figure_manager.hpp"
#include "assistant/assistant_controller.hpp"

#include "desktop/project_file_icons.hpp"

#include <QApplication>
#include <QDir>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QSettings>
#include <QStatusBar>
#include <QTabWidget>
#include <QTimer>
#include <QTreeWidget>

#include <algorithm>

namespace penta {

WorksheetEditor* MainWindow::currentWorksheet() const {
    return qobject_cast<WorksheetEditor*>(m_workspaceTabs->currentWidget());
}

void MainWindow::attachWorksheet(WorksheetEditor* sheet) {
    sheet->setEditorFont(m_editorFont);
    sheet->setSavedPanelFactory([this,sheet](const auto& spec) { return createSavedInteractivePanel(sheet,spec); });
    auto refresh = [this, sheet] {
        const int at = m_workspaceTabs->indexOf(sheet);
        if (at < 0) return;
        const QString name = sheet->path().isEmpty() ? tr("Untitled worksheet") : QFileInfo(sheet->path()).fileName();
        m_workspaceTabs->setTabText(at, name + (sheet->isModified() ? QStringLiteral(" *") : QString()));
        m_workspaceTabs->setTabToolTip(at, QDir::toNativeSeparators(sheet->path()));
        updateUi();
    };
    connect(sheet, &WorksheetEditor::changed, this, refresh);
    const auto queueAutosave=[this,sheet] {
        if(m_autosaveEnabled&&m_autosaveDebounce&&!m_printDialogActive&&!sheet->path().isEmpty()&&
           (sheet->isModified()||sheet->hasUnsavedState()))
            m_autosaveDebounce->start();
    };
    connect(sheet,&WorksheetEditor::changed,this,queueAutosave);
    connect(sheet,&WorksheetEditor::worksheetStateChanged,this,queueAutosave);
    connect(sheet, &WorksheetEditor::sessionRetired, m_execution, &ExecutionCoordinator::releaseWorksheet);
    connect(sheet, &WorksheetEditor::sessionRetired, this, [this](const QString& id) {
        retireInteractivePanels(id);
    });
    connect(sheet, &WorksheetEditor::runRequested, this, [this, sheet](bool all) {
        QString error;
        if (!runWorksheet(sheet, all, &error) && !error.isEmpty()) showError(tr("Run worksheet"), error);
    });
    connect(sheet, &WorksheetEditor::runToCursorRequested, this, [this, sheet] {
        QString error;
        if (!runWorksheet(sheet, true, &error, true) && !error.isEmpty()) showError(tr("Run worksheet"), error);
    });
    connect(sheet, &WorksheetEditor::stopRequested, this, &MainWindow::stopExecution);
    connect(sheet, &WorksheetEditor::backgroundJobsRequested, this, &MainWindow::showBackgroundJobs);
    if (m_assistant)
        connect(sheet, &WorksheetEditor::explainMathRequested, m_assistant, &assistant::AssistantController::explainWorksheetResult);
    connect(sheet, &WorksheetEditor::statusMessage, this, [this](const QString& message) {
        statusBar()->showMessage(message, 10000);
    });
    connect(sheet, &WorksheetEditor::exportRequested, this, [this, sheet] {
        const auto base = sheet->path().isEmpty() ? QStringLiteral("worksheet.p")
            : QDir(QFileInfo(sheet->path()).absolutePath()).filePath(QFileInfo(sheet->path()).completeBaseName() + QStringLiteral(".p"));
        auto path = QFileDialog::getSaveFileName(this, tr("Export Worksheet Code"), base, tr("Pentarnion source (*.p)"));
        if (path.isEmpty()) return;
        if (QFileInfo(path).suffix().isEmpty()) path += QStringLiteral(".p");
        QString error;
        if (!sheet->exportCode(path, QFileInfo::exists(path), &error)) showError(tr("Export Worksheet Code"), error);
    });
    connect(sheet, &WorksheetEditor::externalSourceRequested, this,
            [this](const QString& path, const QByteArray& source, quint64 offset, quint64 length) {
        SourceSnapshot location;
        location.path = path;
        location.source = source;
        location.retainedFrame = true;
        navigateDiagnostic(location, {static_cast<std::size_t>(offset), static_cast<std::size_t>(length)});
    });
    m_workspaceTabs->addTab(sheet, desktop::projectKindIcon(desktop::ProjectIconKind::Spreadsheet), QString());
    m_workspaceTabs->setCurrentWidget(sheet);
    refresh();
}

bool MainWindow::openWorksheet(const QString& path, QString* error) {
    if (!worksheet::enabled) {
        if (error) *error = tr("Worksheet support is disabled in this build.");
        return false;
    }
    const QFileInfo file(path);
    if (file.suffix().compare(QStringLiteral("pw"), Qt::CaseInsensitive) != 0) {
        if (error) *error = tr("Select a .pw worksheet file.");
        return false;
    }
    const QString canonical = file.canonicalFilePath().isEmpty() ? file.absoluteFilePath() : file.canonicalFilePath();
    int count = 0;
    for (int i = 0; i < m_workspaceTabs->count(); ++i) {
        auto* sheet = qobject_cast<WorksheetEditor*>(m_workspaceTabs->widget(i));
        if (!sheet) continue;
        ++count;
        if (sheet->path() == canonical) {
            m_workspaceTabs->setCurrentWidget(sheet);
            return true;
        }
    }
    if (count >= 8) {
        if (error) *error = tr("At most eight worksheets may be open.");
        return false;
    }
    auto* sheet = new WorksheetEditor(m_figureRenderingEnabled, m_workspaceTabs);
    if (!sheet->open(canonical, error)) {
        delete sheet;
        return false;
    }
    attachWorksheet(sheet);
    rememberWorksheet(canonical);
    return true;
}

void MainWindow::requestNewWorksheet() {
    int count = 0;
    for (int i = 0; i < m_workspaceTabs->count(); ++i)
        if (qobject_cast<WorksheetEditor*>(m_workspaceTabs->widget(i))) ++count;
    if (count >= 8) {
        showError(tr("New Worksheet"), tr("At most eight worksheets may be open."));
        return;
    }
    attachWorksheet(new WorksheetEditor(m_figureRenderingEnabled, m_workspaceTabs));
}

void MainWindow::rememberWorksheet(const QString& path) {
    if (!m_settings || path.isEmpty()) return;
    QStringList recent = m_settings->value(QStringLiteral("recent/worksheets")).toStringList();
    recent.removeAll(path);
    recent.prepend(path);
    while (recent.size() > 10) recent.removeLast();
    m_settings->setValue(QStringLiteral("recent/worksheets"), recent);
    rebuildRecentMenu();
}

bool MainWindow::saveWorksheetInteractive(WorksheetEditor* sheet, bool saveAs) {
    QString path = sheet->path();
    const bool choose = saveAs || path.isEmpty();
    if (choose) {
        const QString initial = !path.isEmpty() ? path : m_project
            ? QDir(m_project->rootPath).filePath(QStringLiteral("worksheet.pw")) : QStringLiteral("worksheet.pw");
        path = QFileDialog::getSaveFileName(this, tr("Save Worksheet"), initial, tr("Pentarnion worksheet (*.pw)"));
        if (path.isEmpty()) return false;
        if (QFileInfo(path).suffix().isEmpty()) path += QStringLiteral(".pw");
    }
    for (int i = 0; i < m_workspaceTabs->count(); ++i) {
        const auto* other = qobject_cast<WorksheetEditor*>(m_workspaceTabs->widget(i));
        if (other && other != sheet && !other->path().isEmpty() && other->path() == QFileInfo(path).canonicalFilePath()) {
            showError(tr("Save Worksheet"), tr("The destination is already open in another worksheet tab."));
            return false;
        }
    }
    QString error;
    if (!sheet->save(path, choose && QFileInfo::exists(path), &error)) {
        showError(tr("Save Worksheet"), error);
        return false;
    }
    rememberWorksheet(sheet->path());
    if (choose) refreshTree();
    return true;
}

void MainWindow::autosaveWorksheets() {
    if (m_closing || !m_workspaceTabs) return;
    for (int index = 0; index < m_workspaceTabs->count(); ++index)
        tryAutosaveWorksheet(qobject_cast<WorksheetEditor*>(m_workspaceTabs->widget(index)));
}

void MainWindow::tryAutosaveWorksheet(WorksheetEditor* sheet) {
    if (!m_autosaveEnabled || m_printDialogActive || QApplication::activeModalWidget() ||
        !sheet || sheet->path().isEmpty() || (!sheet->isModified()&&!sheet->hasUnsavedState())) return;
    const QFileInfo file(sheet->path());
    QString error;
    if (!file.isFile() || !file.isReadable() || !file.isWritable()) {
        error = tr("The worksheet is missing or cannot be written.");
    } else if (sheet->save(sheet->path(), false, &error)) {
        statusBar()->showMessage(tr("Autosaved %1").arg(file.fileName()), 4000);
        return;
    }
    statusBar()->showMessage(tr("Autosave could not save %1. %2 Your worksheet is still open.")
        .arg(file.fileName(),error),10000);
}

bool MainWindow::prepareCloseWorksheet(WorksheetEditor* sheet) {
    tryAutosaveWorksheet(sheet);
    QString stateError;
    if(!sheet->isModified()) {
        if(!sheet->hasUnsavedState()||sheet->save(sheet->path(),false,&stateError))return true;
    }
    m_workspaceTabs->setCurrentWidget(sheet);
    const auto name=sheet->path().isEmpty()?tr("Untitled worksheet"):QFileInfo(sheet->path()).fileName();
    const auto message=stateError.isEmpty()?tr("Save edits to %1?").arg(name):
        tr("Could not save the worksheet state to %1. %2\nSave a copy before closing?").arg(name,stateError);
    const auto choice=QMessageBox::question(this,tr("Save worksheet changes?"),message,
        QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Save);
    return choice==QMessageBox::Discard||
        (choice==QMessageBox::Save&&saveWorksheetInteractive(sheet,!stateError.isEmpty()));
}

bool MainWindow::prepareCloseWorksheets() {
    for (int i = 0; i < m_workspaceTabs->count(); ++i)
        if (auto* sheet = qobject_cast<WorksheetEditor*>(m_workspaceTabs->widget(i)); sheet && !prepareCloseWorksheet(sheet))
            return false;
    return true;
}

void MainWindow::disposeWorksheet(WorksheetEditor* sheet) {
    if (m_workPending && (m_latestKind == WorkKind::RunWorksheetAll || m_latestKind == WorkKind::RunWorksheetCell) &&
        sheet->property("runningRequest").toULongLong() == m_latestRequest)
        stopExecution();
    retireInteractivePanels(sheet->session());
    m_execution->releaseWorksheet(sheet->session());
    m_workspaceTabs->removeTab(m_workspaceTabs->indexOf(sheet));
    delete sheet;
    updateUi();
}

bool MainWindow::runWorksheet(WorksheetEditor* sheet, bool all, QString* error, bool throughCursor) {
    if (m_workPending) {
        if (error) *error = tr("Wait for the current work to finish, or choose Stop.");
        return false;
    }
    const auto incomplete = sheet->incompleteMathGroup(all, throughCursor);
    if (!incomplete.isEmpty()) {
        if (error) *error = incomplete;
        return false;
    }
    auto snapshots = throughCursor ? sheet->snapshotsThroughCursor() : sheet->snapshots(all);
    if (snapshots.isEmpty()) {
        if (error) *error = throughCursor ? tr("There is no code up to the cursor.") :
            all ? tr("This worksheet has no code.") : tr("Place the cursor in a code group to run it.");
        return false;
    }
    const auto folder = currentFolder();
    SourceSnapshot projectContext;
    projectContext.path = snapshots.front().path;
    assignSnapshotContext(projectContext);
    for (auto& snapshot : snapshots) {
        snapshot.projectPath = projectContext.projectPath;
        snapshot.odeProjectManifestPath = projectContext.odeProjectManifestPath;
        if (snapshot.path.isEmpty()) snapshot.worksheetDirectory = folder;
    }
    m_problems->clear();
    sheet->beginRun(all,snapshots.back());
    m_latestKind = all ? WorkKind::RunWorksheetAll : WorkKind::RunWorksheetCell;
    m_workPending = true;
    m_latestRequest = m_execution->submit(m_latestKind, std::move(snapshots));
    sheet->setProperty("runningRequest", QVariant::fromValue(m_latestRequest));
    if (throughCursor) setCalculationStatus(tr("Running worksheet to the cursor…"));
    else setCalculationStatus(all ? tr("Running worksheet from a clean session…") : tr("Running worksheet group…"));
    statusBar()->showMessage(m_calculationStatus);
    updateUi();
    return true;
}

void MainWindow::applyWorksheetResult(const WorkResult& result) {
    WorksheetEditor* sheet = nullptr;
    for (int i = 0; i < m_workspaceTabs->count(); ++i) {
        auto* candidate = qobject_cast<WorksheetEditor*>(m_workspaceTabs->widget(i));
        if (candidate && candidate->property("runningRequest").toULongLong() == result.requestId)
            candidate->finishRun();
        if (candidate && candidate->session() == result.worksheetSession) {
            sheet = candidate;
            break;
        }
    }
    bool stale = !sheet;
    bool failed = !result.internalError.isEmpty();
    if (sheet) for (const auto& file : result.files) {
        if (!sheet->accepts(file.snapshot) || !importSnapshotsAreCurrent(file.snapshot)) {
            sheet->invalidateImports();
            stale = true;
            break;
        }
        sheet->acceptResult(file);
        if (file.execution && file.execution->ok() && file.execution->uiPanels) {
            const auto& panels=*file.execution->uiPanels;
            if (std::ranges::any_of(panels,[&](const auto& panel) {
                    return !panel.inlinePlacement && panel.cell==file.snapshot.worksheetCell.toStdString();
                })) {
                const auto& actions=file.execution->worksheetFigureFrame ?
                    file.execution->worksheetFigureFrame->actions : file.execution->figureActions;
                m_figures->apply(actions);
                if (auto* dock=findChild<QDockWidget*>(QStringLiteral("figuresDock"))) dock->show();
            }
            acceptInteractivePanels(file);
        }
        appendProblems(file.snapshot, file.analysis.diagnostics);
        if (file.execution) {
            appendProblems(file.snapshot, file.execution->runtimeDiagnostics);
            failed = failed || !file.execution->ok();
        }
    }
    if (stale) setCalculationStatus(tr("Discarded worksheet results from an earlier revision."));
    else if (result.cancelled) setCalculationStatus(tr("Worksheet execution stopped."));
    else if (!result.internalError.isEmpty()) setCalculationStatus(tr("Worksheet worker failed. %1").arg(result.internalError));
    else if (failed) setCalculationStatus(tr("Worksheet stopped at the first error. See the inline diagnostic or Problems."));
    else setCalculationStatus(tr("Worksheet execution completed."));
    statusBar()->showMessage(m_calculationStatus, 10000);
    updateUi();
    emit workFinished(true, stale);
}

void MainWindow::buildMathematicsDock(QDockWidget* commandDock) {
    auto* dock = new QDockWidget(tr("Mathematical Results"), this);
    dock->setObjectName(QStringLiteral("mathResultsDock"));
    dock->setAllowedAreas(Qt::BottomDockWidgetArea | Qt::RightDockWidgetArea);
    dock->setWidget(new MathResultsView(dock));
    addDockWidget(Qt::BottomDockWidgetArea, dock);
    tabifyDockWidget(commandDock, dock);
    dock->hide();
}

void MainWindow::appendMathematics(const FileWorkResult& file) {
    if (!file.execution) return;
    std::vector<runtime::OutputEvent> events;
    for (const auto& event : file.execution->outputEvents)
        if (event.kind == runtime::OutputEvent::Kind::Mathematics) events.push_back(event);
    if (events.empty()) return;
    auto* dock = findChild<QDockWidget*>(QStringLiteral("mathResultsDock"));
    if (!dock) return;
    auto* view = static_cast<MathResultsView*>(dock->widget());
    view->clear();
    auto origin = file.snapshot;
    origin.imports.clear();
    view->append(events, [this, origin = std::move(origin)](auto span) { navigateDiagnostic(origin, span); });
}

}
