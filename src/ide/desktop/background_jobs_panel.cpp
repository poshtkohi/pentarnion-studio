#include "ide/desktop/background_jobs_panel.hpp"

#include <QApplication>
#include <QClipboard>
#include <QFileInfo>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <limits>

namespace penta::desktop {
namespace {

bool active(const runtime::BackgroundJobSnapshot& job) {
    return job.state != "completed" && job.state != "succeeded" && job.state != "failed" &&
           job.state != "cancelled" && job.state != "interrupted";
}

QString sourceName(const runtime::BackgroundJobSnapshot& job) {
    if (job.origin.document == "command")
        return QObject::tr("Command Window");
    auto name = QString::fromStdString(job.sourceIdentity);
    if (name.isEmpty()) return QObject::tr("Untitled");
    if (!job.origin.cell.empty()) name = name.section(QStringLiteral("#cell="), 0, 0);
    return QFileInfo(name).fileName();
}

QString elapsed(const runtime::BackgroundJobSnapshot& job) {
    return QObject::tr("%1 s").arg(QLocale().toString(job.elapsedSeconds, 'f', 1));
}

QString progressLabel(const runtime::BackgroundJobSnapshot& job) {
    const auto& progress=job.telemetry;
    const QLocale locale;
    if(progress.workItemsTotal) {
        const auto finished=progress.workItemsSucceeded+progress.workItemsFailed+progress.workItemsCancelled;
        return QObject::tr("%1 / %2 items").arg(locale.toString(finished),locale.toString(progress.workItemsTotal));
    }
    if(progress.operations)
        return QObject::tr("%1 ops").arg(locale.toString(progress.operations));
    return QStringLiteral("—");
}

QString memorySize(std::uint64_t bytes) {
    const auto maximum=static_cast<std::uint64_t>(std::numeric_limits<qint64>::max());
    return QLocale().formattedDataSize(static_cast<qint64>(std::min(bytes,maximum)),1,QLocale::DataSizeIecFormat);
}

QString stateLabel(const runtime::BackgroundJobSnapshot& job) {
    if (job.state == "queued") return QObject::tr("Queued");
    if (job.state == "running") return QObject::tr("Running");
    if (job.state == "waiting" || job.state == "suspended") return QObject::tr("Waiting");
    if (job.state == "completed" || job.state == "succeeded") return QObject::tr("Completed");
    if (job.state == "failed") return QObject::tr("Failed");
    if (job.state == "cancelled") return QObject::tr("Cancelled");
    if (job.state == "cancellation_pending" || job.state == "cancelling")
        return QObject::tr("Cancellation pending");
    if (job.state == "interrupted") return QObject::tr("Interrupted");
    return QString::fromStdString(job.state);
}

} // namespace

BackgroundJobsPanel::BackgroundJobsPanel(Actions actions, QWidget* parent)
    : QWidget(parent), m_actions(std::move(actions)), m_table(new QTreeWidget(this)),
      m_summary(new QLabel(this)), m_details(new QPlainTextEdit(this)),
      m_stop(new QPushButton(tr("Stop Job"), this)), m_stopAll(new QPushButton(tr("Stop All"), this)),
      m_source(new QPushButton(tr("Go to Source"), this)), m_copy(new QPushButton(tr("Copy Result"), this)),
      m_restore(new QPushButton(tr("Restore Result"),this)),m_timer(new QTimer(this)) {
    setObjectName(QStringLiteral("backgroundJobsPanel"));
    m_table->setObjectName(QStringLiteral("backgroundJobTable"));
    m_summary->setObjectName(QStringLiteral("backgroundJobSummary"));
    m_details->setObjectName(QStringLiteral("backgroundJobDetails"));
    m_stop->setObjectName(QStringLiteral("backgroundStopJob"));
    m_stopAll->setObjectName(QStringLiteral("backgroundStopAll"));
    m_source->setObjectName(QStringLiteral("backgroundJobSource"));
    m_copy->setObjectName(QStringLiteral("backgroundCopyResult"));
    m_restore->setObjectName(QStringLiteral("backgroundRestoreResult"));
    m_restore->setToolTip(tr("Restore the typed result as a variable in the current worksheet session."));
    m_table->setHeaderLabels({tr("Job"), tr("State"), tr("Source"), tr("Workers"), tr("Elapsed"),
        tr("Progress"), tr("Peak payload")});
    m_table->setRootIsDecorated(false);
    m_table->setUniformRowHeights(true);
    m_table->setAlternatingRowColors(true);
    m_table->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->header()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_table->setMinimumHeight(65);
    m_details->setReadOnly(true);
    m_details->setMaximumBlockCount(4096);
    m_details->setPlaceholderText(tr("Select a job to inspect its result, errors and source revision."));
    m_details->setMinimumHeight(56);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    auto* commands = new QHBoxLayout;
    commands->addWidget(m_summary, 1);
    for (auto* button : {m_source, m_copy, m_restore, m_stop, m_stopAll})
        commands->addWidget(button);
    layout->addLayout(commands);
    auto* content = new QHBoxLayout;
    content->addWidget(m_table, 3);
    content->addWidget(m_details, 2);
    layout->addLayout(content, 1);

    connect(m_table, &QTreeWidget::currentItemChanged, this, [this] { updateSelection(); });
    connect(m_stop, &QPushButton::clicked, this, [this] {
        if (const auto* job = selected(); job && job->worksheet.isEmpty() && m_actions.cancel)
            m_actions.cancel(job->id);
        refresh();
    });
    connect(m_stopAll, &QPushButton::clicked, this, [this] {
        if (m_actions.cancelAll) m_actions.cancelAll();
        refresh();
    });
    connect(m_source, &QPushButton::clicked, this, [this] {
        if (const auto* job = selected()) {
            if (!job->worksheet.isEmpty() && m_actions.openArchivedSource) m_actions.openArchivedSource(*job);
            else if (job->worksheet.isEmpty() && m_actions.openSource) m_actions.openSource(*job);
        }
    });
    connect(m_copy, &QPushButton::clicked, this, [this] {
        if (const auto* job = selected(); job && !job->result.empty())
            QApplication::clipboard()->setText(QString::fromStdString(job->result));
    });
    connect(m_restore,&QPushButton::clicked,this,[this] {
        if(const auto* job=selected();job&&job->typedResult&&m_actions.restoreResult&&
           (!m_actions.canRestoreResult||m_actions.canRestoreResult(*job)))
            m_actions.restoreResult(*job);
    });
    m_timer->setInterval(250);
    connect(m_timer, &QTimer::timeout, this, [this] { refresh(); });
    refresh();
}

void BackgroundJobsPanel::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    refresh();
}

void BackgroundJobsPanel::hideEvent(QHideEvent* event) {
    if (!activeCount()) m_timer->stop();
    QWidget::hideEvent(event);
}

void BackgroundJobsPanel::detachOwner() {
    m_timer->stop();
    m_actions = {};
    m_jobs.clear();
    updateSelection();
    m_stopAll->setEnabled(false);
}

QString BackgroundJobsPanel::rowKey(const Archived& job) {
    if (job.worksheet.isEmpty()) return QString::number(job.id);
    return job.worksheet + QLatin1Char('/') + QString::fromStdString(job.origin.session) +
           QLatin1Char('/') + QString::number(job.id);
}

bool BackgroundJobsPanel::isCurrent(const Archived& job) const {
    if (!job.worksheet.isEmpty()) return job.current;
    return !m_actions.isCurrent || m_actions.isCurrent(job);
}

const BackgroundJobsPanel::Archived* BackgroundJobsPanel::selected() const {
    if (const auto* row = m_table->currentItem()) {
        const auto index = m_table->indexOfTopLevelItem(const_cast<QTreeWidgetItem*>(row));
        if (index >= 0 && static_cast<std::size_t>(index) < m_jobs.size()) return &m_jobs[index];
    }
    return nullptr;
}

std::size_t BackgroundJobsPanel::activeCount(std::string_view document) const {
    return static_cast<std::size_t>(std::count_if(m_jobs.begin(), m_jobs.end(), [&](const auto& job) {
        return job.worksheet.isEmpty() && active(job) && (document.empty() || job.origin.document == document);
    }));
}

void BackgroundJobsPanel::refresh() {
    if (!m_actions.read && !m_actions.readArchived) return;
    const auto currentId = m_table->currentItem()
        ? m_table->currentItem()->data(0, Qt::UserRole).toString() : QString{};
    m_jobs.clear();
    const auto live = m_actions.read ? m_actions.read() : std::vector<Snapshot>{};
    for (const auto& job : live) m_jobs.push_back({job,{},false});
    std::sort(m_jobs.begin(), m_jobs.end(), [](const auto& left, const auto& right) { return left.id > right.id; });
    if (m_actions.readArchived) {
        auto archived = m_actions.readArchived();
        for (auto& job : archived)
            if (std::ranges::none_of(live,[&](const auto& pending) {
                return pending.id==job.id&&pending.origin.session==job.origin.session&&
                    pending.origin.document==job.origin.document;
            }))m_jobs.push_back(std::move(job));
    }

    const QSignalBlocker block(m_table);
    const auto rowCount = static_cast<int>(m_jobs.size());
    while (m_table->topLevelItemCount() > rowCount) delete m_table->takeTopLevelItem(rowCount);
    QTreeWidgetItem* selectedRow = nullptr;
    for (int i = 0; i < rowCount; ++i) {
        auto* row = m_table->topLevelItem(i);
        if (!row) row = new QTreeWidgetItem(m_table);
        const auto& job = m_jobs[i];
        const auto key=rowKey(job);
        row->setData(0, Qt::UserRole, key);
        row->setText(0, QString::number(job.id));
        auto state = stateLabel(job);
        if (!job.worksheet.isEmpty()) state += tr(" · Recorded");
        if (!isCurrent(job)) state += tr(" · Earlier source");
        row->setText(1, state);
        row->setText(2, sourceName(job));
        row->setToolTip(2, QString::fromStdString(job.sourceIdentity));
        if(const auto granted=job.telemetry.workersGranted)
            row->setText(3,job.worksheet.isEmpty()&&active(job)
                ? tr("%1 active / %2 granted").arg(job.telemetry.workersActive).arg(granted)
                : tr("%1 peak / %2 granted").arg(job.telemetry.workersPeak).arg(granted));
        else
            row->setText(3,job.workers ? tr("Up to %1").arg(job.workers) : tr("Auto"));
        row->setText(4, elapsed(job));
        row->setText(5,progressLabel(job));
        const auto peak=job.telemetry.peakRetainedBytes;
        row->setText(6,peak?memorySize(peak):QStringLiteral("—"));
        row->setToolTip(6,tr("Peak tracked retained payload. This is separate from total process memory."));
        if (key == currentId) selectedRow = row;
    }
    if (selectedRow != m_table->currentItem()) m_table->setCurrentItem(selectedRow);

    const auto running = activeCount();
    m_summary->setText(m_jobs.empty() ? tr("No background jobs.")
        : tr("%1 active · %2 retained").arg(running).arg(m_jobs.size()));
    m_stopAll->setEnabled(running != 0 && static_cast<bool>(m_actions.cancelAll));
    if (running || isVisible()) {
        if (!m_timer->isActive()) m_timer->start();
    } else {
        m_timer->stop();
    }
    updateSelection();
    if (m_actions.updated) m_actions.updated();
}

void BackgroundJobsPanel::updateSelection() {
    const auto* job = selected();
    m_stop->setEnabled(job && job->worksheet.isEmpty() && active(*job) && static_cast<bool>(m_actions.cancel));
    m_source->setEnabled(job && (!job->worksheet.isEmpty() ? static_cast<bool>(m_actions.openArchivedSource) :
                         job->origin.document != "command" &&
                         (!job->sourceIdentity.empty() || !job->origin.cell.empty() ||
                          job->origin.document.starts_with("source:")) &&
                         static_cast<bool>(m_actions.openSource)));
    m_copy->setEnabled(job && !job->result.empty());
    m_restore->setEnabled(job && job->typedResult && static_cast<bool>(m_actions.restoreResult) &&
        (!m_actions.canRestoreResult||m_actions.canRestoreResult(*job)));
    QString details;
    if (job) {
        details = tr("Job %1 · %2").arg(job->id).arg(stateLabel(*job));
        if (!job->worksheet.isEmpty())
            details += QLatin1Char('\n') + tr("Recorded worksheet result");
        const auto& progress=job->telemetry;
        if(progress.workersGranted) {
            const auto requested=progress.workersRequested ? QString::number(progress.workersRequested) : tr("Auto");
            details+=QLatin1Char('\n')+tr("Latest parallel operation · %1 requested · %2 granted")
                .arg(requested).arg(progress.workersGranted);
            if(job->worksheet.isEmpty()&&active(*job))
                details+=QLatin1Char('\n')+tr("Observed scheduler workers · %1 active · %2 peak")
                    .arg(progress.workersActive).arg(progress.workersPeak);
            else
                details+=QLatin1Char('\n')+tr("Observed scheduler workers · %1 peak").arg(progress.workersPeak);
        }
        if(progress.operations)
            details+=QLatin1Char('\n')+tr("Interpreted operations %1").arg(QLocale().toString(progress.operations));
        if(progress.nativeOperations)
            details+=QLatin1Char('\n')+tr("Tracked native operations %1").arg(QLocale().toString(progress.nativeOperations));
        if(progress.compilationSeconds>0)
            details+=QLatin1Char('\n')+tr("Compilation across tasks %1 s")
                .arg(QLocale().toString(progress.compilationSeconds,'f',3));
        if(progress.taskWaitSeconds>0)
            details+=QLatin1Char('\n')+tr("Wait for child task scopes %1 s")
                .arg(QLocale().toString(progress.taskWaitSeconds,'f',3));
        if(progress.resultQueueWaitSeconds>0)
            details+=QLatin1Char('\n')+tr("Producer wait for queue capacity %1 s")
                .arg(QLocale().toString(progress.resultQueueWaitSeconds,'f',3));
        if(progress.taskWaitSeconds>0||progress.resultQueueWaitSeconds>0)
            details+=QLatin1Char('\n')+tr("Wait times are summed across tasks and can overlap.");
        if(progress.workItemsTotal) {
            details+=QLatin1Char('\n')+tr("Indexed rows · %1 planned · %2 succeeded · %3 failed · %4 cancelled")
                .arg(progress.workItemsTotal).arg(progress.workItemsSucceeded)
                .arg(progress.workItemsFailed).arg(progress.workItemsCancelled);
        }
        if(progress.resultQueueHighWater||progress.resultQueueDepth) {
            if(job->worksheet.isEmpty())
                details+=QLatin1Char('\n')+tr("Unread results across streams %1").arg(progress.resultQueueDepth);
            details+=QLatin1Char('\n')+tr("Peak unread results in one stream %1").arg(progress.resultQueueHighWater);
        }
        if(progress.tasksSubmitted) {
            details+=QLatin1Char('\n')+tr("Tasks · %1 submitted · %2 queued · %3 running · %4 waiting")
                .arg(progress.tasksSubmitted).arg(progress.tasksQueued).arg(progress.tasksRunning).arg(progress.tasksWaiting);
            details+=QLatin1Char('\n')+tr("%1 succeeded · %2 failed · %3 cancelled")
                .arg(progress.tasksSucceeded).arg(progress.tasksFailed).arg(progress.tasksCancelled);
        }
        if(progress.peakRetainedBytes) {
            details+=QLatin1Char('\n')+tr("Peak retained payload %1").arg(memorySize(progress.peakRetainedBytes));
            if(job->worksheet.isEmpty())
                details+=QLatin1Char('\n')+tr("Current retained payload %1").arg(memorySize(progress.retainedBytes));
        }
        if (!isCurrent(*job))
            details += QLatin1Char('\n') + tr("This result belongs to an earlier or unavailable source revision.");
        if (!job->sourceIdentity.empty()) details += QLatin1Char('\n') + QString::fromStdString(job->sourceIdentity);
        if (!job->origin.revision.empty()) details += QLatin1Char('\n') + tr("Revision %1").arg(QString::fromStdString(job->origin.revision));
        if (!job->sourceHash.empty()) details += QLatin1Char('\n') + tr("Source hash %1").arg(QString::fromStdString(job->sourceHash));
        if (!job->result.empty()) details += QStringLiteral("\n\n") + QString::fromStdString(job->result);
        if (!job->error.empty()) details += QStringLiteral("\n\n") + QString::fromStdString(job->error);
    }
    if (m_details->toPlainText() != details) m_details->setPlainText(details);
}

} // namespace penta::desktop
