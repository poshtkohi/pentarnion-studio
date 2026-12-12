#include "offscreen_test_bootstrap.hpp"
#include "ide/desktop/background_jobs_panel.hpp"

#include <QClipboard>
#include <QLabel>
#include <QLocale>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTreeWidget>

using Panel=penta::desktop::BackgroundJobsPanel;

class BackgroundJobsPanelTests final : public QObject {
    Q_OBJECT
private slots:
    void keepTerminalRecordsAndRouteIndependentControls();
    void recordedRowsCannotCancelOrMaskAnUnrelatedLiveJob();
};

void BackgroundJobsPanelTests::keepTerminalRecordsAndRouteIndependentControls() {
    std::vector<Panel::Snapshot> snapshots;
    std::uint64_t stopped = 0, navigated = 0;
    unsigned stopAll = 0;
    Panel::Actions actions;
    actions.read = [&] { return snapshots; };
    actions.cancel = [&](std::uint64_t id) { stopped = id; return true; };
    actions.cancelAll = [&] { ++stopAll; };
    actions.isCurrent = [](const auto& job) { return job.origin.revision == "2"; };
    actions.openSource = [&](const auto& job) { navigated = job.id; };
    Panel panel(std::move(actions));
    panel.show();

    auto* table=panel.findChild<QTreeWidget*>(QStringLiteral("backgroundJobTable"));
    auto* details=panel.findChild<QPlainTextEdit*>(QStringLiteral("backgroundJobDetails"));
    auto* stop=panel.findChild<QPushButton*>(QStringLiteral("backgroundStopJob"));
    auto* all=panel.findChild<QPushButton*>(QStringLiteral("backgroundStopAll"));
    auto* source=panel.findChild<QPushButton*>(QStringLiteral("backgroundJobSource"));
    auto* copy=panel.findChild<QPushButton*>(QStringLiteral("backgroundCopyResult"));
    QVERIFY(table&&details&&stop&&all&&source&&copy);
    QCOMPARE(table->topLevelItemCount(),0);
    QVERIFY(!stop->isEnabled()&&!all->isEnabled());

    Panel::Snapshot first;
    first.id=7;
    first.origin={"session","worksheet","cell","1"};
    first.sourceIdentity="example.pw#cell=cell";
    first.sourceHash="recorded-hash";
    first.state="running";
    first.workers=2;
    first.elapsedSeconds=0.9;
    first.telemetry.operations=100;
    first.telemetry.workItemsTotal=8;
    first.telemetry.workItemsSucceeded=2;
    first.telemetry.workItemsFailed=1;
    first.telemetry.workItemsCancelled=1;
    first.telemetry.resultQueueDepth=2;
    first.telemetry.resultQueueHighWater=4;
    first.telemetry.workersGranted=4;
    first.telemetry.workersActive=2;
    first.telemetry.workersPeak=3;
    first.telemetry.taskWaitSeconds=0.125;
    first.telemetry.resultQueueWaitSeconds=0.75;
    first.telemetry.peakRetainedBytes=4096;
    first.telemetry.retainedBytes=1024;
    snapshots.push_back(first);
    Panel::Snapshot second;
    second.id=11;
    second.origin={"session","command",{},"2"};
    second.state="waiting";
    snapshots.push_back(second);
    panel.refresh();
    QCOMPARE(panel.activeCount(),std::size_t(2));
    QCOMPARE(panel.activeCount("worksheet"),std::size_t(1));
    QCOMPARE(table->topLevelItemCount(),2);
    table->setCurrentItem(table->topLevelItem(1));
    QVERIFY(stop->isEnabled()&&all->isEnabled()&&source->isEnabled());
    QVERIFY(details->toPlainText().contains(QStringLiteral("earlier")));
    QCOMPARE(table->currentItem()->text(5),QStringLiteral("4 / 8 items"));
    QVERIFY(details->toPlainText().contains(QStringLiteral("8 planned · 2 succeeded · 1 failed · 1 cancelled")));
    QVERIFY(details->toPlainText().contains(QStringLiteral("Unread results across streams 2")));
    QVERIFY(details->toPlainText().contains(QStringLiteral("Peak unread results in one stream 4")));
    QCOMPARE(table->currentItem()->text(3),QStringLiteral("2 active / 4 granted"));
    QVERIFY(details->toPlainText().contains(QStringLiteral("Auto requested · 4 granted")));
    QVERIFY(details->toPlainText().contains(QStringLiteral("2 active · 3 peak")));
    QVERIFY(details->toPlainText().contains(QStringLiteral("Wait for child task scopes %1 s")
        .arg(QLocale().toString(0.125,'f',3))));
    QVERIFY(details->toPlainText().contains(QStringLiteral("Producer wait for queue capacity %1 s")
        .arg(QLocale().toString(0.75,'f',3))));
    QVERIFY(details->toPlainText().contains(QStringLiteral("Wait times are summed across tasks and can overlap.")));
    QVERIFY(details->toPlainText().contains(QStringLiteral("Peak retained payload")));
    QVERIFY(details->toPlainText().contains(QStringLiteral("Current retained payload")));
    stop->click();
    QCOMPARE(stopped,std::uint64_t(7));
    all->click();
    QCOMPARE(stopAll,1u);
    source->click();
    QCOMPARE(navigated,std::uint64_t(7));

    snapshots[0].state="succeeded";
    snapshots[0].result="exact 1/3";
    snapshots[1].state="failed";
    snapshots[1].error="documented failure";
    QTRY_COMPARE_WITH_TIMEOUT(panel.activeCount(),std::size_t(0),1500);
    QCOMPARE(table->topLevelItemCount(),2);
    QVERIFY(!stop->isEnabled()&&!all->isEnabled());
    QVERIFY(details->toPlainText().contains(QStringLiteral("exact 1/3")));
    QVERIFY(copy->isEnabled());
    copy->click();
    QCOMPARE(QApplication::clipboard()->text(),QStringLiteral("exact 1/3"));
    table->setCurrentItem(table->topLevelItem(0));
    QVERIFY(details->toPlainText().contains(QStringLiteral("documented failure")));
    QVERIFY(!source->isEnabled());
}

void BackgroundJobsPanelTests::recordedRowsCannotCancelOrMaskAnUnrelatedLiveJob() {
    Panel::Snapshot live;
    live.id=1;
    live.origin={"new-window/0","new-worksheet","code","3"};
    live.state="running";
    auto recorded=Panel::Archived{live,QStringLiteral("open-worksheet"),false};
    recorded.origin.session="old-window/0";
    recorded.state="interrupted";
    unsigned cancellations=0,navigations=0,reads=0,restorations=0;
    Panel::Actions actions;
    actions.read=[&] { ++reads; return std::vector<Panel::Snapshot>{live}; };
    actions.readArchived=[&] { return std::vector<Panel::Archived>{recorded}; };
    actions.cancel=[&](std::uint64_t) { ++cancellations; return true; };
    actions.openArchivedSource=[&](const auto&) { ++navigations; };
    actions.restoreResult=[&](const auto& entry) {
        QCOMPARE(entry.worksheet,QStringLiteral("open-worksheet"));
        ++restorations;
    };
    Panel panel(std::move(actions));
    auto* table=panel.findChild<QTreeWidget*>(QStringLiteral("backgroundJobTable"));
    auto* stop=panel.findChild<QPushButton*>(QStringLiteral("backgroundStopJob"));
    auto* source=panel.findChild<QPushButton*>(QStringLiteral("backgroundJobSource"));
    auto* restore=panel.findChild<QPushButton*>(QStringLiteral("backgroundRestoreResult"));
    QVERIFY(table&&stop&&source&&restore);
    QCOMPARE(table->topLevelItemCount(),2);
    QCOMPARE(panel.activeCount(),std::size_t(1));
    table->setCurrentItem(table->topLevelItem(1));
    QVERIFY(table->currentItem()->text(1).contains(QStringLiteral("Recorded")));
    QVERIFY(table->currentItem()->text(1).contains(QStringLiteral("Earlier source")));
    QVERIFY(!stop->isEnabled()&&source->isEnabled());
    source->click();
    QCOMPARE(navigations,1u);
    QCOMPARE(cancellations,0u);
    QVERIFY(!restore->isEnabled());
    recorded.state="completed";
    recorded.typedResult=std::make_shared<const std::string>("typed test value");
    panel.refresh();
    QVERIFY(restore->isEnabled());
    restore->click();
    QCOMPARE(restorations,1u);
    table->setCurrentItem(table->topLevelItem(0));
    QVERIFY(!restore->isEnabled());
    stop->click();
    QCOMPARE(cancellations,1u);
    const auto readsBeforeTeardown=reads;
    panel.detachOwner();
    panel.show();
    panel.refresh();
    QCOMPARE(reads,readsBeforeTeardown);
    QVERIFY(!stop->isEnabled()&&!source->isEnabled());
}

PENTA_OFFSCREEN_TEST_MAIN(BackgroundJobsPanelTests)
#include "background_jobs_panel_tests.moc"
