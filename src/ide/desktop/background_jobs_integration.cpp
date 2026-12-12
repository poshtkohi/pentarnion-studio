#include "ide/main_window.hpp"

#include "ide/desktop/background_jobs_panel.hpp"
#include "ide/desktop/collapsible_dock.hpp"
#include "ide/document.hpp"
#include "ide/editor_widget.hpp"
#include "ide/worksheet_editor.hpp"

#include <QDockWidget>
#include <QFileInfo>
#include <QStatusBar>
#include <QTabWidget>

#include <algorithm>

namespace penta {
namespace {

QString jobPath(const runtime::BackgroundJobSnapshot& job) {
    auto path = QString::fromStdString(job.sourceIdentity);
    if (!job.origin.cell.empty()) {
        const auto suffix = QStringLiteral("#cell=") + QString::fromStdString(job.origin.cell);
        if (path.endsWith(suffix)) path.chop(suffix.size());
    }
    return path;
}

} // namespace

void MainWindow::buildBackgroundJobsDock() {
    auto* dock = new QDockWidget(tr("Background Jobs"), this);
    dock->setObjectName(QStringLiteral("backgroundJobsDock"));
    dock->setAllowedAreas(Qt::BottomDockWidgetArea | Qt::RightDockWidgetArea);
    desktop::BackgroundJobsPanel::Actions actions;
    actions.read = [this] {
        auto jobs=m_execution ? m_execution->backgroundSnapshots() : std::vector<runtime::BackgroundJobSnapshot>{};
        if(m_workspaceTabs&&!m_closing)
            for(int i=0;i<m_workspaceTabs->count();++i)
                if(auto* sheet=qobject_cast<WorksheetEditor*>(m_workspaceTabs->widget(i)))
                    sheet->recordBackgroundJobs(jobs);
        return jobs;
    };
    actions.cancel = [this](std::uint64_t id) { return m_execution && m_execution->cancelBackground(id); };
    actions.cancelAll = [this] { if (m_execution) m_execution->cancelAllBackground(); };
    actions.isCurrent = [this](const auto& job) { return isBackgroundOriginCurrent(job); };
    actions.openSource = [this](const auto& job) { openBackgroundJobSource(job); };
    actions.updated = [this] { updateWorksheetBackgroundJobs(); };
    actions.readArchived = [this] {
        std::vector<desktop::BackgroundJobsPanel::Archived> rows;
        const auto* sheet=currentWorksheet();
        if(!sheet)return rows;
        const auto& records=sheet->recordedBackgroundJobs();
        rows.reserve(records.size());
        for(auto entry=records.rbegin();entry!=records.rend();++entry) {
            runtime::BackgroundJobSnapshot job;
            job.id=entry->id;
            job.origin={entry->session,entry->document,entry->cell,entry->revision,entry->worksheetInputHash};
            job.state=entry->state;
            job.sourceIdentity=entry->sourceIdentity;
            job.sourceHash=entry->sourceHash;
            job.result=entry->result;
            job.error=entry->error;
            job.elapsedSeconds=entry->elapsedSeconds;
            job.workers=entry->workers;
            job.typedResult=entry->typedResult;
            if(entry->telemetry) {
                job.telemetry.operations=entry->telemetry->operations;
                job.telemetry.workItemsTotal=entry->telemetry->workItemsTotal;
                job.telemetry.workItemsSucceeded=entry->telemetry->workItemsSucceeded;
                job.telemetry.workItemsFailed=entry->telemetry->workItemsFailed;
                job.telemetry.workItemsCancelled=entry->telemetry->workItemsCancelled;
                job.telemetry.resultQueueHighWater=entry->telemetry->resultQueueHighWater;
                job.telemetry.workersRequested=entry->telemetry->workersRequested;
                job.telemetry.workersGranted=entry->telemetry->workersGranted;
                job.telemetry.workersPeak=entry->telemetry->workersPeak;
                job.telemetry.nativeOperations=entry->telemetry->nativeOperations;
                job.telemetry.compilationSeconds=entry->telemetry->compilationSeconds;
                job.telemetry.taskWaitSeconds=entry->telemetry->taskWaitSeconds;
                job.telemetry.resultQueueWaitSeconds=entry->telemetry->resultQueueWaitSeconds;
                job.telemetry.peakRetainedBytes=entry->telemetry->peakRetainedBytes;
            }
            rows.push_back({std::move(job),sheet->session(),sheet->isRecordedBackgroundJobCurrent(*entry)});
        }
        return rows;
    };
    actions.openArchivedSource = [this](const auto& job) {
        if(auto* sheet=currentWorksheet();sheet&&sheet->session()==job.worksheet)
            if(sheet->navigateBackgroundCell(QString::fromStdString(job.origin.cell)))return;
        statusBar()->showMessage(tr("The recorded worksheet group is no longer available."),7000);
    };
    actions.canRestoreResult=[this](const auto& job) {
        const auto* sheet=currentWorksheet();
        if(m_workPending||!sheet||!job.typedResult||job.origin.cell.empty())return false;
        if(!job.worksheet.isEmpty())return job.worksheet==sheet->session();
        if(job.origin.document==sheet->session().toStdString())return true;
        return std::ranges::any_of(sheet->recordedBackgroundJobs(),[&](const auto& entry) {
            return entry.id==job.id&&entry.session==job.origin.session&&entry.document==job.origin.document;
        });
    };
    actions.restoreResult=[this](const auto& job) {
        auto* sheet=currentWorksheet();
        if(m_workPending||!sheet)return;
        const auto binding=QStringLiteral("job_result_%1").arg(job.id);
        m_latestKind=WorkKind::RestoreWorksheetJobResult;
        m_workPending=true;
        m_latestRequest=m_execution->restoreArchivedJob(sheet->archivedJobDestination(),job.typedResult,binding);
        setCalculationStatus(tr("Restoring worksheet result…"));
        statusBar()->showMessage(m_calculationStatus);
        updateUi();
    };
    m_backgroundJobsPanel = new desktop::BackgroundJobsPanel(std::move(actions), dock);
    connect(m_workspaceTabs,&QTabWidget::currentChanged,this,[this] {
        m_backgroundJobsPanel->refresh();
    });
    dock->setWidget(m_backgroundJobsPanel);
    addDockWidget(Qt::BottomDockWidgetArea, dock);
    dock->hide();
}

void MainWindow::applyArchivedJobRestore(const WorkResult& result) {
    if(result.requestId!=m_latestRequest) {
        emit workFinished(true,true);
        return;
    }
    m_workPending=false;
    bool current=false;
    for(int i=0;i<m_workspaceTabs->count();++i) {
        const auto* sheet=qobject_cast<WorksheetEditor*>(m_workspaceTabs->widget(i));
        if(sheet&&sheet->session()==result.worksheetSession) {
            current=result.files.isEmpty()||sheet->acceptsArchivedJobDestination(result.files.front().snapshot);
            break;
        }
    }
    if(!current)setCalculationStatus(tr("The worksheet changed before the result could be restored."));
    else if(result.cancelled)setCalculationStatus(tr("Worksheet result restoration cancelled."));
    else if(!result.internalError.isEmpty())setCalculationStatus(tr("Could not restore result. %1").arg(result.internalError));
    else setCalculationStatus(tr("Restored %1. Use it in Run Group.").arg(result.restoredBinding));
    statusBar()->showMessage(m_calculationStatus,10000);
    updateUi();
    emit workFinished(true,!current);
}

void MainWindow::showBackgroundJobs() {
    auto* dock = findChild<QDockWidget*>(QStringLiteral("backgroundJobsDock"));
    if (!dock) return;
    if (auto* controller = dynamic_cast<desktop::CollapsibleDockController*>(
            findChild<QObject*>(QStringLiteral("backgroundJobsDockDockController")))) {
        controller->setPanelVisible(true);
        if (controller->autoHide()) controller->peek();
        else controller->restore();
    } else {
        dock->show();
    }
    dock->raise();
}

void MainWindow::updateWorksheetBackgroundJobs() {
    if (!m_workspaceTabs || !m_backgroundJobsPanel || m_closing) return;
    for (int i = 0; i < m_workspaceTabs->count(); ++i)
        if (auto* sheet = qobject_cast<WorksheetEditor*>(m_workspaceTabs->widget(i)))
            sheet->setBackgroundJobCount(m_backgroundJobsPanel->activeCount(sheet->session().toStdString()));
}

bool MainWindow::isBackgroundOriginCurrent(const runtime::BackgroundJobSnapshot& job) const {
    if (!m_execution || job.origin.session != m_execution->backgroundSession().toStdString()) return false;
    const auto origin = QString::fromStdString(job.origin.document);
    const auto revision = QString::fromStdString(job.origin.revision).toULongLong();
    if (!job.origin.cell.empty()) {
        for (int i = 0; i < m_workspaceTabs->count(); ++i)
            if (const auto* sheet = qobject_cast<WorksheetEditor*>(m_workspaceTabs->widget(i));
                sheet && sheet->session() == origin)
                return sheet->isBackgroundJobSourceCurrent(job);
        return false;
    }
    if (origin == QStringLiteral("command")) return true;
    if (origin.startsWith(QStringLiteral("source:"))) {
        const auto id = origin.mid(7).toULongLong();
        for (const auto& tab : m_documents)
            if (tab.id == id) return tab.document->revision() == revision;
        return false;
    }
    const auto path = jobPath(job);
    const auto index = indexOfPath(path);
    if (index >= 0) return m_documents[index].document->revision() == revision;
    return QFileInfo(path).isFile() && revision == 0;
}

void MainWindow::openBackgroundJobSource(const runtime::BackgroundJobSnapshot& job) {
    const auto path = jobPath(job);
    const auto id = QString::fromStdString(job.origin.document);
    const auto cell = QString::fromStdString(job.origin.cell);
    QString error;
    if (!cell.isEmpty()) {
        for (int i = 0; i < m_workspaceTabs->count(); ++i)
            if (auto* sheet = qobject_cast<WorksheetEditor*>(m_workspaceTabs->widget(i));
                sheet && (sheet->session() == id || (!path.isEmpty() && sheet->path() == path))) {
                m_workspaceTabs->setCurrentWidget(sheet);
                if (sheet->navigateBackgroundCell(cell)) return;
                break;
            }
        if (QFileInfo(path).suffix().compare(QStringLiteral("pw"), Qt::CaseInsensitive) == 0 &&
            QFileInfo(path).isFile() && openWorksheet(path, &error)) {
            if (auto* sheet = currentWorksheet()) sheet->navigateBackgroundCell(cell);
            return;
        }
    } else if (id.startsWith(QStringLiteral("source:"))) {
        const auto tabId = id.mid(7).toULongLong();
        for (int i = 0; i < m_documents.size(); ++i)
            if (m_documents[i].id == tabId) {
                showSourceWorkspace();
                m_tabs->setCurrentIndex(i);
                m_documents[i].editor->setFocus();
                return;
            }
    }
    if (QFileInfo(path).isFile() && openSourcePath(path, &error)) return;
    statusBar()->showMessage(error.isEmpty() ? tr("The job’s source is no longer available.") : error, 7000);
}

} // namespace penta
