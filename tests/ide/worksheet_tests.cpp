#include "../gui/offscreen_test_bootstrap.hpp"
#include "../native_document_cache_test.hpp"
#include "ide/main_window.hpp"
#include "ide/command_window.hpp"
#include "ide/execution_coordinator.hpp"
#include "ide/math_results_view.hpp"
#include "ide/worksheet_editor.hpp"
#include "ide/figure_manager.hpp"
#include "ide/interactive_panel_widget.hpp"
#include "runtime/interactive_toolbox.hpp"
#include "ide/worksheet_equation_edit.hpp"
#include "ide/worksheet_format.hpp"
#include "ide/worksheet_symbol_panel.hpp"
#include "ide/syntax_highlighter.hpp"
#include "language/frontend.hpp"

#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QToolButton>
#include <QPushButton>
#include <QTextEdit>
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCompleter>
#include <QCryptographicHash>
#include <QContextMenuEvent>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QTimer>
#include <QTextDocument>
#include <QTextBlock>
#include <QTextImageFormat>
#include <QTextLayout>
#include <QWheelEvent>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QScrollArea>
#include <QScrollBar>
#include <QSlider>
#include <QTemporaryDir>
#include <QTreeWidget>

#include <algorithm>
#include <cstdlib>

using namespace penta;

namespace {
bool writeSheet(const QString& path, const worksheet::Worksheet& sheet) {
    QFile file(path);
    const auto bytes = QByteArray::fromStdString(worksheet::encode(sheet));
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}
}

class WorksheetTests final : public QObject {
    Q_OBJECT
private slots:
    void interactiveSettingsStayInert();
    void interactiveInputModes();
    void interactiveQueuePreservesOtherWorksheetAndRunOrder();
    void interactiveControlsRunFromScriptAndWorksheet();
    void savedInteractiveWorksheetReopensReady();
    void interactiveWorksheetCallbackPreservesViewport();
    void lifecycle();
    void highlightsCodeThroughWorksheetBoundaries();
    void editorFontZoomPreservesWorksheetAndCommandInput();
    void runThroughCursorOnSinglePage();
    void reusesOneNativeLibraryAcrossCodeGroups();
    void untitledWorksheetRunsWithoutSave();
    void rendersFullSystemInline();
    void keepsWideEquationsTypeset();
    void insertsCodeAfterWideResultOnFirstClick();
    void keepsRadicalsTypesetInWideMatrices();
    void groupsCompoundGraphicalOperands();
    void editsGraphicalGrids();
    void copiesNestedGraphicalExpressions();
    void evaluatesGraphicalDerivativeWithDeclaredVariable();
    void enterAfterGraphicalDeclaration_data();
    void enterAfterGraphicalDeclaration();
    void preservesLegacyGreekWorksheetNames();
    void graphicalGridsSurviveWorksheetEdits();
    void settingsAndSchema();
    void skipsMalformedRecordedOutput();
    void recordsHistoricalPlotsWithoutReplayingExports();
    void editsAndRunsGraphicalMath();
    void insertsSymbolsAndTemplatesInOneEquation();
    void scrollsOverflowingMathSymbolColumns();
    void printsTypesetMathInCommandWindow();
    void projectsDecimalInputAndMigratesExactWorksheetSource();
    void evaluatesGraphicalDecimalsAndRevealsExactApproximation();
    void autosavesWorksheetAndProtectsDiskEdits();
    void restoresWorksheetViewAndOutputsAfterClosingStudio();
    void restoresWorksheetTabsForProjectAndStartup();
    void recordsBackgroundJobsAsInertWorksheetData();
    void restoresTypedBackgroundJobThroughStudio();
    void worksheetClcAndCloseApplyDuringGroup();
    void liveWorksheetPlotsValidateSourcePrefixAndKeepCancelledPartial();
};

void WorksheetTests::highlightsCodeThroughWorksheetBoundaries() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const auto path = temporary.filePath(QStringLiteral("syntax-colors.pw"));
    const worksheet::Worksheet sheet{"syntax-colors", "0.2", "A_gamma_v1", 1.0, {
        {"classes", R"P(abstract class Model
{
    protected real gain;
    constructor(real value) : gain(value) {}
    public virtual real energy() { return this.gain; }
}
record samples = sequence("list", 0);
samples = seq_push(samples, 1);
)P", worksheet::CellKind::Code, {}},
        {"editing", "class Pending {\n%{\nseq_peek(samples);", worksheet::CellKind::Code, {}},
        {"notes", "class Narrative { public real field; }\nsequence(\"Narrative\");",
            worksheet::CellKind::Narrative, {}},
        {"later", "integer class = 5;\nrecord result = table_create(options());\n"
                  "display(\"virtual seq_push\", result.public);",
            worksheet::CellKind::Code, {}}
    }};
    QVERIFY(writeSheet(path, sheet));
    WorksheetEditor editor(false);
    QString error;
    QVERIFY2(editor.open(path, &error), qPrintable(error));
    auto* page = editor.activeEditor();
    QVERIFY(page);
    auto* document = page->document();
    auto* highlighter = document->findChild<QSyntaxHighlighter*>();
    QVERIFY(highlighter);
    highlighter->rehighlight();

    const auto check = [&](QStringView phrase, QStringView word, int expected) {
        const auto cursor = document->find(phrase.toString());
        const auto within = phrase.indexOf(word);
        QVERIFY2(!cursor.isNull() && within >= 0, qPrintable(phrase.toString()));
        const int offset = cursor.selectionStart() + int(within);
        const auto block = document->findBlock(offset);
        const int column = offset - block.position();
        int actual = 0;
        for (const auto& span : block.layout()->formats()) {
            if (span.start <= column && column < span.start + span.length) {
                actual = span.format.intProperty(SyntaxHighlighter::styleProperty);
                break;
            }
        }
        QCOMPARE(actual, expected);
    };
    const int keyword = int(SyntaxStyle::Keyword);
    const int builtin = int(SyntaxStyle::Builtin);
    check(u"abstract class Model", u"class", keyword);
    check(u"protected real gain", u"protected", keyword);
    check(u"public virtual real energy", u"virtual", keyword);
    check(u"this.gain", u"this", keyword);
    check(u"sequence(\"list\"", u"sequence", builtin);
    check(u"seq_push(samples, 1)", u"seq_push", builtin);
    check(u"seq_peek(samples)", u"seq_peek", int(SyntaxStyle::Comment));
    check(u"class Narrative", u"class", 0);
    check(u"sequence(\"Narrative\"", u"sequence", 0);
    check(u"integer class = 5", u"class", 0);
    check(u"table_create(options()", u"table_create", builtin);
    check(u"virtual seq_push", u"seq_push", int(SyntaxStyle::String));
    check(u"result.public", u"public", 0);
}

void WorksheetTests::recordsBackgroundJobsAsInertWorksheetData() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const auto path=temporary.filePath(QStringLiteral("job-records.pw"));
    worksheet::Worksheet original;
    original.id="worksheet-owner";
    original.cells.push_back({"cell-one","real value=1;",worksheet::CellKind::Code,{}});
    QVERIFY(writeSheet(path,original));
    WorksheetEditor editor(false);
    QString error;
    QVERIFY2(editor.open(path,&error),qPrintable(error));
    runtime::BackgroundJobSnapshot complete;
    complete.id=42;
    complete.origin={"studio/0",editor.session().toStdString(),"cell-one",
        std::to_string(editor.sourceRevision())};
    complete.state="succeeded";
    complete.sourceIdentity=path.toStdString()+"#cell=cell-one";
    complete.sourceHash=QCryptographicHash::hash("real value=1;",QCryptographicHash::Sha256).toHex().toStdString();
    complete.result="precise saved summary";
    const std::string typed=R"({"format":"PentarnionWorkspace","version":1,"algebra":"A_gamma_v1","gamma":1,"variables":{"job_result":{"type":"integer","value":9007199254740993}}})";
    complete.typedResult=std::make_shared<const std::string>(typed);
    complete.telemetry.operations=543;
    complete.telemetry.workItemsTotal=8;
    complete.telemetry.workItemsSucceeded=6;
    complete.telemetry.workItemsFailed=1;
    complete.telemetry.workItemsCancelled=1;
    complete.telemetry.resultQueueHighWater=3;
    complete.telemetry.workersRequested=3;
    complete.telemetry.workersGranted=2;
    complete.telemetry.workersPeak=2;
    complete.telemetry.nativeOperations=400;
    complete.telemetry.compilationSeconds=0.25;
    complete.telemetry.taskWaitSeconds=0.125;
    complete.telemetry.resultQueueWaitSeconds=0.75;
    complete.telemetry.peakRetainedBytes=4096;
    auto pending=complete;
    pending.id=43;
    pending.state="waiting";
    pending.result.clear();
    auto unrelated=complete;
    unrelated.id=44;
    unrelated.origin.document="different-session";
    editor.recordBackgroundJobs({complete,pending,unrelated});
    QCOMPARE(editor.recordedBackgroundJobs().size(),std::size_t(2));
    QCOMPARE(editor.recordedBackgroundJobs().back().state,std::string("interrupted"));
    QVERIFY(editor.hasUnsavedState());
    QVERIFY2(editor.save(path,true,&error),qPrintable(error));

    WorksheetEditor reopened(false);
    QVERIFY2(reopened.open(path,&error),qPrintable(error));
    const auto restored=reopened.recordedBackgroundJobs();
    QCOMPARE(restored.size(),std::size_t(2));
    QCOMPARE(restored[0].result,std::string("precise saved summary"));
    QCOMPARE(restored[0].state,std::string("completed"));
    QVERIFY(restored[0].typedResult);
    QCOMPARE(*restored[0].typedResult,typed);
    QVERIFY(restored[0].telemetry);
    QCOMPARE(restored[0].telemetry->peakRetainedBytes,std::uint64_t(4096));
    QCOMPARE(restored[0].telemetry->workItemsSucceeded,std::uint64_t(6));
    QCOMPARE(restored[0].telemetry->workItemsFailed,std::uint64_t(1));
    QCOMPARE(restored[0].telemetry->workItemsCancelled,std::uint64_t(1));
    QCOMPARE(restored[0].telemetry->resultQueueHighWater,std::uint64_t(3));
    QCOMPARE(restored[0].telemetry->workersRequested,std::uint64_t(3));
    QCOMPARE(restored[0].telemetry->workersGranted,std::uint64_t(2));
    QCOMPARE(restored[0].telemetry->workersPeak,std::uint64_t(2));
    QCOMPARE(restored[0].telemetry->nativeOperations,std::uint64_t(400));
    QCOMPARE(restored[0].telemetry->compilationSeconds,0.25);
    QCOMPARE(restored[0].telemetry->taskWaitSeconds,0.125);
    QCOMPARE(restored[0].telemetry->resultQueueWaitSeconds,0.75);
    QCOMPARE(restored[1].state,std::string("interrupted"));
    QVERIFY(!restored[1].typedResult);
    QVERIFY(!restored[1].telemetry);
    QVERIFY(restored[1].result.empty());
    QVERIFY(reopened.isRecordedBackgroundJobCurrent(restored[0]));
    QCOMPARE(reopened.session()==editor.session(),false);

    QFile raw(path);
    QVERIFY(raw.open(QIODevice::ReadOnly));
    auto changed=worksheet::decode(raw.readAll().toStdString());
    raw.close();
    changed.cells.front().source="real value=2;";
    QVERIFY(writeSheet(path,changed));
    QVERIFY2(reopened.open(path,&error),qPrintable(error));
    QVERIFY(!reopened.isRecordedBackgroundJobCurrent(restored[0]));
    QCOMPARE(reopened.recordedBackgroundJobs().size(),std::size_t(2));

    QVERIFY(raw.open(QIODevice::ReadOnly));
    auto json=QJsonDocument::fromJson(raw.readAll()).object();
    auto wrapper=json.value(QStringLiteral("background_jobs")).toObject();
    auto jobs=wrapper.value(QStringLiteral("entries")).toArray();
    auto invalid=jobs.at(0).toObject();
    auto invalidPayload=invalid;
    invalidPayload.insert(QStringLiteral("typed_result"),QStringLiteral("{broken"));
    jobs[0]=invalidPayload;
    wrapper.insert(QStringLiteral("entries"),jobs);
    json.insert(QStringLiteral("background_jobs"),wrapper);
    const auto malformed=worksheet::decode(QJsonDocument(json).toJson().toStdString());
    QCOMPARE(malformed.backgroundJobs.size(),std::size_t(2));
    QVERIFY(!malformed.backgroundJobs.front().typedResult);
    QCOMPARE(malformed.backgroundJobs.front().result,std::string("precise saved summary"));

    invalid.insert(QStringLiteral("worksheet_id"),QStringLiteral("other-owner"));
    jobs[0]=invalid;
    wrapper.insert(QStringLiteral("entries"),jobs);
    json.insert(QStringLiteral("background_jobs"),wrapper);
    const auto safe=worksheet::decode(QJsonDocument(json).toJson().toStdString());
    QCOMPARE(safe.cells.front().source,std::string("real value=2;"));
    QCOMPARE(safe.backgroundJobs.size(),std::size_t(1));
    QCOMPARE(safe.backgroundJobs.front().state,std::string("interrupted"));
}

void WorksheetTests::restoresTypedBackgroundJobThroughStudio() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const auto path=temporary.filePath(QStringLiteral("restore-job.pw"));
    const worksheet::Worksheet original{"restore-job","0.2","A_gamma_v1",1.0,{
        {"launch", "function integer precise_value(){return 9007199254740993;} "
                   "value_job=background(@precise_value);", worksheet::CellKind::Code,{}},
        {"consume","assert(job_result_42 == 9007199254740993); display(job_result_42);",worksheet::CellKind::Code,{}}
    }};
    QVERIFY(writeSheet(path,original));
    QString error;
    std::uint64_t jobId=0;
    {
        MainWindow studio(false,nullptr,false);
        QSignalSpy finished(&studio,&MainWindow::workFinished);
        QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
        auto* sheet=studio.currentWorksheet();
        QVERIFY(sheet);
        QVERIFY(sheet->navigateBackgroundCell(QStringLiteral("launch")));
        emit sheet->runRequested(false);
        QTRY_COMPARE(finished.size(),1);
        QTRY_VERIFY(!sheet->recordedBackgroundJobs().empty()&&sheet->recordedBackgroundJobs().front().typedResult);
        QCOMPARE(sheet->recordedBackgroundJobs().front().state,std::string("completed"));
        jobId=sheet->recordedBackgroundJobs().front().id;
        QVERIFY2(sheet->save(path,true,&error),qPrintable(error));
    }

    // The next group already names the intended restored binding. With a
    // fresh session the user explicitly restores the value before running it.
    QFile raw(path);
    QVERIFY(raw.open(QIODevice::ReadOnly));
    auto stored=worksheet::decode(raw.readAll().toStdString());
    raw.close();
    const auto name=std::string("job_result_")+std::to_string(jobId);
    stored.cells[1].source="assert("+name+" == 9007199254740993); display("+name+");";
    QVERIFY(writeSheet(path,stored));

    MainWindow studio(false,nullptr,false);
    QSignalSpy finished(&studio,&MainWindow::workFinished);
    QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
    auto* sheet=studio.currentWorksheet();
    QVERIFY(sheet);
    QVERIFY(!studio.isWorking());
    QCOMPARE(finished.size(),0);
    auto* dock=studio.findChild<QDockWidget*>(QStringLiteral("backgroundJobsDock"));
    QVERIFY(dock);
    dock->show();
    auto* table=dock->findChild<QTreeWidget*>(QStringLiteral("backgroundJobTable"));
    auto* restore=dock->findChild<QPushButton*>(QStringLiteral("backgroundRestoreResult"));
    QVERIFY(table&&restore);
    QTRY_COMPARE(table->topLevelItemCount(),1);
    table->setCurrentItem(table->topLevelItem(0));
    QVERIFY(restore->isEnabled());
    restore->click();
    QTRY_COMPARE(finished.size(),1);
    QVERIFY2(studio.calculationStatus().contains(QString::fromStdString("Restored "+name)),qPrintable(studio.calculationStatus()));

    QVERIFY(sheet->navigateBackgroundCell(QStringLiteral("consume")));
    emit sheet->runRequested(false);
    QTRY_COMPARE(finished.size(),2);
    QVERIFY2(studio.calculationStatus().contains(QStringLiteral("execution completed")),qPrintable(studio.calculationStatus()));
    QCOMPARE(studio.problemCount(),0);
}

void WorksheetTests::worksheetClcAndCloseApplyDuringGroup() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=directory.filePath(QStringLiteral("worksheet-reset.pw"));
    const worksheet::Worksheet model{"worksheet-reset","0.2","A_gamma_v1",1.0,{
        {"prior","display(\"Earlier worksheet group\");",worksheet::CellKind::Code,{}},
        {"reset",R"(
            figure(20);
            plot([0,1],[0,1]);
            assert(input("Continue to the reset: ")==1);
            display("Discarded output in current group");
            clc;
            close("all");
            event reset_gate=event();
            assert(event_wait(reset_gate,options(timeout=4))=="timeout");
            display("Output after worksheet reset");
        )",worksheet::CellKind::Code,{}}
    }};
    QVERIFY(writeSheet(path,model));
    MainWindow studio(false,nullptr,false);
    studio.show();
    QString error;
    QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
    auto* sheet=studio.currentWorksheet();
    auto* console=studio.commandWindow();
    QVERIFY(sheet && sheet->navigateBackgroundCell(QStringLiteral("prior")));
    emit sheet->runRequested(false);
    QTRY_VERIFY_WITH_TIMEOUT(!studio.isWorking(),5000);
    QCOMPARE(studio.problemCount(),0);

    const auto inlineOutput=[&] {
        QStringList lines;
        for (const auto* widget:sheet->findChildren<QWidget*>()) {
            if (const auto* results=dynamic_cast<const MathResultsView*>(widget))
                results->visitOutputs([&](const runtime::OutputEvent& event) {
                    lines.append(QString::fromStdString(event.text));
                });
        }
        return lines;
    };
    QVERIFY(inlineOutput().contains(QStringLiteral("Earlier worksheet group")));
    QVERIFY2(studio.submitCommand(QStringLiteral("figure(17); display(\"Command Window output before worksheet clc\");"),&error),qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!studio.isWorking(),5000);
    QVERIFY(studio.figureManager()->containsFigure(17));
    QVERIFY(studio.resultsText().contains(QStringLiteral("Command Window output before worksheet clc")));

    QVERIFY(sheet->navigateBackgroundCell(QStringLiteral("reset")));
    emit sheet->runRequested(false);
    const auto hasLivePlot=[&] {
        return sheet->findChild<QLabel*>(QStringLiteral("worksheetLivePlotLabel"))!=nullptr;
    };
    QTRY_VERIFY_WITH_TIMEOUT(console->isAwaitingScriptInput() && hasLivePlot(),5000);
    QTest::keyClicks(console,QStringLiteral("1"));
    QTest::keyClick(console,Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(studio.isWorking() && !hasLivePlot() &&
        !studio.resultsText().contains(QStringLiteral("Command Window output before worksheet clc")),3000);
    QVERIFY(studio.figureManager()->containsFigure(17));
    QVERIFY(inlineOutput().contains(QStringLiteral("Earlier worksheet group")));

    QTRY_VERIFY_WITH_TIMEOUT(!studio.isWorking(),7000);
    QCOMPARE(studio.problemCount(),0);
    QVERIFY(!hasLivePlot());
    const auto outputs=inlineOutput();
    QVERIFY(outputs.contains(QStringLiteral("Earlier worksheet group")));
    QVERIFY(outputs.contains(QStringLiteral("Output after worksheet reset")));
    QVERIFY(!outputs.contains(QStringLiteral("Discarded output in current group")));
    const auto buttons=sheet->findChildren<QToolButton*>();
    QVERIFY(std::ranges::none_of(buttons,[](const auto* button) {
        return button->text()==QStringLiteral("Show Plot");
    }));
}

void WorksheetTests::liveWorksheetPlotsValidateSourcePrefixAndKeepCancelledPartial() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=directory.filePath(QStringLiteral("live-plot.pw"));
    const worksheet::Worksheet model{"live-plot","0.2","A_gamma_v1",1.0,{
        {"plotter","figure(1); plot([0,1],[0,1]); pipe=channel(1,0); record outcome=receive(pipe, options(timeout=30));",
                   worksheet::CellKind::Code,{}},
        {"later","real untouched=17;",worksheet::CellKind::Code,{}}
    }};
    QVERIFY(writeSheet(path,model));
    MainWindow studio(false,nullptr,false);
    QSignalSpy finished(&studio,&MainWindow::workFinished);
    QString error;
    QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
    auto* sheet=studio.currentWorksheet();
    QVERIFY(sheet&&sheet->navigateBackgroundCell(QStringLiteral("plotter")));
    auto* editor=sheet->activeEditor();
    QVERIFY(editor);
    const auto session=sheet->session();

    emit sheet->runRequested(false);
    // Simulate a briefly busy GUI. Rendering must wait for its owner thread.
    QTest::qSleep(150);
    QTRY_VERIFY(sheet->findChild<QLabel*>(QStringLiteral("worksheetLivePlotLabel")));
    QVERIFY(studio.isWorking());
    QCOMPARE(finished.size(),0);
    auto later=editor->document()->find(QStringLiteral("untouched=17"));
    QVERIFY(!later.isNull());
    later.insertText(QStringLiteral("untouched=18"));
    QCOMPARE(sheet->session(),session);
    QVERIFY(sheet->findChild<QLabel*>(QStringLiteral("worksheetLivePlotLabel")));

    emit sheet->stopRequested();
    QTRY_COMPARE(finished.size(),1);
    QVERIFY(!studio.isWorking());
    QVERIFY(!sheet->findChild<QLabel*>(QStringLiteral("worksheetLivePlotLabel")));
    QVERIFY(sheet->findChild<QLabel*>(QStringLiteral("worksheetPartialPlotLabel")));

    QVERIFY(sheet->navigateBackgroundCell(QStringLiteral("plotter")));
    emit sheet->runRequested(false);
    QTRY_VERIFY(sheet->findChild<QLabel*>(QStringLiteral("worksheetLivePlotLabel")));
    auto original=editor->document()->find(QStringLiteral("plot([0,1]"));
    QVERIFY(!original.isNull());
    original.insertText(QStringLiteral("plot([0,2]"));
    QVERIFY(sheet->session()!=session);
    QVERIFY(!sheet->findChild<QLabel*>(QStringLiteral("worksheetLivePlotLabel")));
    QTRY_COMPARE(finished.size(),2);
    QVERIFY(finished.back()[1].toBool());

    QVERIFY2(sheet->save(path,true,&error),qPrintable(error));
    QVERIFY(sheet->navigateBackgroundCell(QStringLiteral("plotter")));
    emit sheet->runRequested(false);
    QTRY_VERIFY(sheet->findChild<QLabel*>(QStringLiteral("worksheetLivePlotLabel")));
    auto* tabs=studio.findChild<QTabWidget*>(QStringLiteral("workspaceTabs"));
    QVERIFY(tabs&&tabs->currentWidget()==sheet);
    emit tabs->tabCloseRequested(tabs->currentIndex());
    QTRY_COMPARE(finished.size(),3);
    QVERIFY(!studio.currentWorksheet());
    QVERIFY(!studio.isWorking());
}

void WorksheetTests::lifecycle() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath(QStringLiteral("experiment.pw"));
    const worksheet::Worksheet document{"document", "0.2", "A_gamma_v1", 1.0, {
        {"intro", "My notes", worksheet::CellKind::Narrative, {}},
        {"declare", "real cellValue = 21; display(cellValue);", worksheet::CellKind::Code, {}},
        {"use", "display(2 * cellValue);", worksheet::CellKind::Code, {}},
        {"broken", "display(no_such_worksheet_symbol);", worksheet::CellKind::Code, {}},
        {"later", "display(87);", worksheet::CellKind::Code, {}}
    }};
    QVERIFY(writeSheet(path, document));
    MainWindow studio(false, nullptr, false);
    QSignalSpy finished(&studio, &MainWindow::workFinished);
    QString error;
    QVERIFY2(studio.openSourcePath(path, &error), qPrintable(error));
    auto* sheet = studio.currentWorksheet();
    QVERIFY(sheet);
    QVERIFY(!sheet->isModified());
    QVERIFY(!studio.isWorking());
    auto* editor = sheet->activeEditor();
    QVERIFY(editor);
    QCOMPARE(editor->horizontalScrollBar()->cursor().shape(), Qt::ArrowCursor);
    QCOMPARE(editor->verticalScrollBar()->cursor().shape(), Qt::ArrowCursor);
    QVERIFY(editor->horizontalScrollBar()->sizeHint().height() <= 9);
    QVERIFY(editor->verticalScrollBar()->sizeHint().width() <= 9);
    const auto code = editor->document()->find(QStringLiteral("real cellValue"));
    QVERIFY(!code.isNull());
    QVERIFY(!editor->document()->find(QStringLiteral("no_such_worksheet_symbol")).isNull());
    QCOMPARE(sheet->findChildren<QWidget*>(QStringLiteral("mathematicalResults")).size(), 0);
    QVERIFY2(studio.runCurrentDocument(&error), qPrintable(error));
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished[0][1].toBool());
    QCOMPARE(studio.problemCount(), 1);
    QVERIFY(studio.calculationStatus().contains(QStringLiteral("first error")));
    const auto inlineResults=sheet->findChildren<QWidget*>(QStringLiteral("mathematicalResults"));
    QCOMPARE(inlineResults.size(),3);
    for(const auto* inlineResult:inlineResults) {
        QVERIFY(inlineResult->findChildren<QTreeWidget*>().isEmpty());
        QVERIFY(inlineResult->findChildren<QScrollArea*>().isEmpty());
    }
    QCOMPARE(sheet->findChildren<QTextEdit*>(QStringLiteral("worksheetPage")).size(),1);
    studio.navigateProblem(0);
    QCOMPARE(sheet->activeEditor()->textCursor().selectedText(), QStringLiteral("no_such_worksheet_symbol"));
    QVERIFY2(studio.saveCurrentDocument(&error), qPrintable(error));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto saved = worksheet::decode(file.readAll().toStdString());
    QCOMPARE(saved.cells[0].id, std::string("intro"));
    QCOMPARE(saved.cells[2].history.status, std::string("completed"));
    QCOMPARE(saved.cells[2].history.execution, std::size_t(2));
    QCOMPARE(saved.cells[3].history.status, std::string("failed"));
    QCOMPARE(saved.cells[4].history.execution, std::size_t(0));
    file.close();

    // Results and declarations do not leak into the ordinary command workspace.
    QVERIFY2(studio.submitCommand(QStringLiteral("display(cellValue)"), &error), qPrintable(error));
    QTRY_COMPARE(finished.size(), 2);
    QVERIFY(studio.problemCount() > 0);

    QVERIFY(studio.closeAllDocuments());
    QVERIFY2(studio.openSourcePath(path, &error), qPrintable(error));
    QVERIFY(!studio.isWorking());
    QCOMPARE(finished.size(),2);
    QCOMPARE(studio.currentWorksheet()->findChildren<QWidget*>(QStringLiteral("mathematicalResults")).size(),2);
    QFile external(path);
    QVERIFY(external.open(QIODevice::Append));
    QVERIFY(external.write(" ") == 1);
    external.close();
    QVERIFY(!studio.saveCurrentDocument(&error));
    QVERIFY(error.contains(QStringLiteral("changed on disk")));
}


void WorksheetTests::editorFontZoomPreservesWorksheetAndCommandInput() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath(QStringLiteral("font-zoom.pw"));
    const worksheet::MathNode fraction{"fraction", {}, {{"value", "1", {}}, {"value", "3", {}}}};
    const worksheet::Worksheet document{"font-test", "0.2", "A_gamma_v1", 1.0, {
        {"intro", "Notes", worksheet::CellKind::Narrative, {}},
        {"code", "real a = 21;", worksheet::CellKind::Code, {}},
        {"math", worksheet::mathSource(fraction), worksheet::CellKind::Code, {}, fraction}
    }};
    QVERIFY(writeSheet(path, document));
    WorksheetEditor sheet(false);
    QString error;
    QVERIFY2(sheet.open(path, &error), qPrintable(error));
    auto* surface = sheet.activeEditor();
    auto* equation = sheet.findChild<WorksheetEquationEdit*>();
    QVERIFY(surface);
    QVERIFY(equation);
    const auto content = surface->document()->toRawText();
    const auto originalMath = equation->input();

    const auto scroll = [](QWidget* receiver, int delta, Qt::KeyboardModifiers modifiers) {
        QWheelEvent event(QPointF(4, 5), QPointF(4, 5), {}, QPoint(0, delta), Qt::NoButton,
                          modifiers, Qt::NoScrollPhase, false);
        QApplication::sendEvent(receiver, &event);
    };

    auto chosen = surface->font();
    chosen.setPointSize(18);
    chosen.setBold(true);
    chosen.setItalic(true);
    sheet.setEditorFont(chosen);
    QCOMPARE(surface->document()->defaultFont().pointSize(), 18);
    QVERIFY(surface->document()->defaultFont().bold());
    QVERIFY(surface->document()->defaultFont().italic());
    QCOMPARE(equation->font().pointSize(), 18);

    MathResultsView results(surface->viewport(), true);
    runtime::OutputEvent formula;
    formula.kind = runtime::OutputEvent::Kind::Mathematics;
    formula.text = "1/3";
    formula.latex = "\\frac{1}{3}";
    results.append({formula});
    QLabel* typeset = nullptr;
    for (auto* label : results.findChildren<QLabel*>())
        if (label->property("typeset").toBool()) typeset = label;
    QVERIFY(typeset);
    const auto oldImageHeight = typeset->pixmap().height();

    scroll(surface->viewport(), 120, Qt::NoModifier);
    QCOMPARE(surface->font().pointSize(), 18);
    scroll(surface->viewport(), 120, Qt::ControlModifier);
    QCOMPARE(surface->font().pointSize(), 19);
    scroll(equation, 360, Qt::ControlModifier);
    QCOMPARE(surface->font().pointSize(), 22);
    QCOMPARE(equation->font().pointSize(), 22);
    QTRY_VERIFY(typeset->pixmap().height() > oldImageHeight);
    QCOMPARE(surface->document()->toRawText(), content);
    QVERIFY(equation->input() == originalMath);
    QVERIFY(!sheet.isModified());
    QVERIFY(!sheet.supportsUndo());

    CommandWindow command;
    command.setEditorFont(chosen);
    command.appendMathematics(QStringLiteral("1/3"), QStringLiteral("\\frac{1}{3}"));
    command.setInputText(QStringLiteral("display(a)"), true);
    const auto cursor = command.textCursor();
    const auto transcript = command.transcriptText();
    const auto imageWidth = [&] {
        for (auto block = command.document()->begin(); block.isValid(); block = block.next())
            for (auto fragment = block.begin(); !fragment.atEnd(); ++fragment)
                if (const auto format = fragment.fragment().charFormat(); format.isImageFormat())
                    return format.toImageFormat().width();
        return qreal(0);
    };
    const auto before = imageWidth();
    QVERIFY(before > 0);
    scroll(command.viewport(), 240, Qt::ControlModifier);
    QCOMPARE(command.document()->defaultFont().pointSize(), 20);
    QCOMPARE(command.inputText(), QStringLiteral("display(a)"));
    QCOMPARE(command.transcriptText(), transcript);
    QCOMPARE(command.textCursor().selectedText(), cursor.selectedText());
    QVERIFY(imageWidth() > before);
}


void WorksheetTests::runThroughCursorOnSinglePage() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=directory.filePath(QStringLiteral("prefix.pw"));
    const worksheet::Worksheet document{"prefix", "0.2", "A_gamma_v1", 1.0, {
        {"declare", "real modelValue = 21;", worksheet::CellKind::Code, {}},
        {"notes", "Evaluate from here.", worksheet::CellKind::Narrative, {}},
        {"result", "display(2*modelValue);", worksheet::CellKind::Code, {}},
        {"later", "display(undefinedLater);", worksheet::CellKind::Code, {}}
    }};
    QVERIFY(writeSheet(path,document));
    MainWindow studio(false,nullptr,false);
    QSignalSpy finished(&studio,&MainWindow::workFinished);
    QString error;
    QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
    auto* sheet=studio.currentWorksheet();
    QVERIFY(sheet);
    auto* editor=sheet->activeEditor();
    QVERIFY(editor);
    sheet->selectAll();
    QVERIFY(sheet->hasSelection());
    sheet->copy();
    const auto copied=QApplication::clipboard()->text();
    QVERIFY(copied.contains(QStringLiteral("real modelValue = 21;")));
    QVERIFY(copied.contains(QStringLiteral("Evaluate from here.")));
    QVERIFY(copied.contains(QStringLiteral("display(2*modelValue);")));
    QVERIFY(!copied.contains(QChar::ObjectReplacementCharacter));
    auto where=editor->document()->find(QStringLiteral("2*modelValue"));
    QVERIFY(!where.isNull());
    editor->setTextCursor(where);
    QCOMPARE(sheet->snapshotsThroughCursor().size(),2);
    QVERIFY(QMetaObject::invokeMethod(sheet,"runToCursorRequested"));
    QTRY_COMPARE(finished.size(),1);
    QCOMPARE(studio.problemCount(),0);
    QCOMPARE(sheet->activeEditor(),editor);

    const auto declaration=editor->document()->find(QStringLiteral("modelValue"));
    auto use=editor->document()->find(QStringLiteral("2*modelValue"));
    use.setPosition(use.selectionStart()+6);
    editor->setTextCursor(use);
    QTest::keyClick(editor,Qt::Key_F12);
    QCOMPARE(editor->textCursor().selectedText(),QStringLiteral("modelValue"));
    QCOMPARE(editor->textCursor().selectionStart(),declaration.selectionStart());
    editor->setTextCursor(use);
    QTest::keyClick(editor,Qt::Key_Space,Qt::ControlModifier);
    auto* completion=editor->findChild<QCompleter*>(QStringLiteral("worksheetCompletion"));
    QVERIFY(completion);
    QCOMPARE(completion->completionPrefix(),QStringLiteral("mode"));
    QVERIFY(completion->completionCount()>0);
    QTest::keyClick(editor,Qt::Key_Escape);

    // Running just this output group still uses the worksheet session after a prefix run.
    editor->setTextCursor(editor->document()->find(QStringLiteral("2*modelValue")));
    QVERIFY(QMetaObject::invokeMethod(sheet,"runRequested",Q_ARG(bool,false)));
    QTRY_COMPARE(finished.size(),2);
    QCOMPARE(studio.problemCount(),0);
    QCOMPARE(sheet->activeEditor(),editor);
    QVERIFY2(studio.saveCurrentDocument(&error),qPrintable(error));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto saved=worksheet::decode(file.readAll().toStdString());
    QCOMPARE(saved.cells.at(2).history.status,std::string("run individually"));
    QCOMPARE(saved.cells.at(3).history.execution,std::size_t(0));
}

void WorksheetTests::untitledWorksheetRunsWithoutSave() {
    MainWindow studio(false,nullptr,false);
    auto* create=studio.findChild<QAction*>(QStringLiteral("fileNewWorksheet"));
    QVERIFY(create);
    create->trigger();
    auto* sheet=studio.currentWorksheet();
    QVERIFY(sheet);
    auto* editor=sheet->activeEditor();
    QVERIFY(editor);
    QTest::keyClicks(editor,QStringLiteral("display(17);"));
    QSignalSpy finished(&studio,&MainWindow::workFinished);
    QString error;
    QVERIFY2(studio.runCurrentDocument(&error),qPrintable(error));
    QTRY_COMPARE(finished.size(),1);
    QVERIFY(sheet->path().isEmpty());
    QCOMPARE(studio.problemCount(),0);
}

void WorksheetTests::reusesOneNativeLibraryAcrossCodeGroups() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=directory.filePath(QStringLiteral("native-groups.pw"));
    const auto cache=std::filesystem::path(directory.filePath(QStringLiteral(".penta-cache")).toStdU16String());
    worksheet::Worksheet document{"native-groups", "0.2", "A_gamma_v1", 1.0, {
        {"declare", "ode decay(t,real x){x'=-x;} function real crossing(real t,real x){return x-.5;}",
            worksheet::CellKind::Code, {}},
        {"solve", "solution s=odesolve(decay,x=1.0,t0=0,t1=2,sample_step=.1,events=@crossing,event_direction=-1,event_terminal=1);"
                  "record events=odeevents(s);assert(abs(events.t(1)-log(2))<1e-5);display(s.x(end));",
            worksheet::CellKind::Code, {}},
        {"root", "native function real offset(real x){return x-3.0;}"
                 "record value=root(offset,[0.0,4.0]);assert(value.converged&&abs(value.x-3)<1e-9);display(value.x);",
            worksheet::CellKind::Code, {}}
    }};
    QVERIFY(writeSheet(path,document));
    test::NativeDocumentCache cold;
    {
        MainWindow studio(false,nullptr,false);
        QString error;
        QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
        auto* worker=studio.findChild<ExecutionCoordinator*>();
        QVERIFY(worker);
        std::size_t compilerAttempts=0;
        connect(worker,&ExecutionCoordinator::finished,&studio,[&](const WorkResult& result){
            for (const auto& file : result.files)
                if (file.execution) compilerAttempts+=file.execution->nativeCompilation.compilerAttempts;
        });
        QSignalSpy finished(&studio,&MainWindow::workFinished);
        QVERIFY2(studio.runCurrentDocument(&error),qPrintable(error));
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,30000);
        QCOMPARE(studio.problemCount(),0);
        cold=test::nativeDocumentCache(cache);
        QCOMPARE(cold.libraries.size(),std::size_t(1));
        QCOMPARE(cold.libraries.begin()->second.members.size(),std::size_t(3));
        QCOMPARE(cold.objects.size(),std::size_t(3));
        QVERIFY(cold.standaloneLibraries.empty());

        compilerAttempts=0;
        QVERIFY2(studio.runCurrentDocument(&error),qPrintable(error));
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(),2,15000);
        QCOMPARE(studio.problemCount(),0);
        QCOMPARE(compilerAttempts,std::size_t(0));
        const auto warm=test::nativeDocumentCache(cache);
        QVERIFY(warm.libraries==cold.libraries && warm.objects==cold.objects);
    }

    document.cells.pop_back();
    QVERIFY(writeSheet(path,document));
    MainWindow studio(false,nullptr,false);
    QSignalSpy finished(&studio,&MainWindow::workFinished);
    QString error;
    QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
    QVERIFY2(studio.runCurrentDocument(&error),qPrintable(error));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,15000);
    QCOMPARE(studio.problemCount(),0);
    const auto shortened=test::nativeDocumentCache(cache);
    QCOMPARE(shortened.libraries.size(),std::size_t(1));
    QVERIFY(shortened.libraries.begin()->first==cold.libraries.begin()->first);
    QCOMPARE(shortened.libraries.begin()->second.members.size(),std::size_t(2));
    QVERIFY(shortened.libraries.begin()->second.binary!=cold.libraries.begin()->second.binary);
    QVERIFY(shortened.standaloneLibraries.empty());
    QVERIFY(test::unchangedNativeObjects(cold,shortened)>=2);
}

void WorksheetTests::rendersFullSystemInline() {
    MathResultsView result(nullptr,true);
    result.resize(900,380);
    result.show();
    runtime::OutputEvent event;
    event.kind=runtime::OutputEvent::Kind::Mathematics;
    event.text="dr/dt = 2r\nd(th1)/dt = 0\nd(th2)/dt = 0\nd(th3)/dt = 0\nd(phi)/dt = 0";
    event.latex=R"(\begin{aligned}\frac{\mathrm{d}r}{\mathrm{d}t}&=2r\\\frac{\mathrm{d}\theta_1}{\mathrm{d}t}&=0\\\frac{\mathrm{d}\theta_2}{\mathrm{d}t}&=0\\\frac{\mathrm{d}\theta_3}{\mathrm{d}t}&=0\\\frac{\mathrm{d}\phi}{\mathrm{d}t}&=0\end{aligned})";
    event.views.push_back({"Domain conditions","r > 0","",R"(\begin{aligned}r&>0\\\sin(\theta_1)&\ne 0\end{aligned})"});
    result.append({event},{});
    const auto formulas=result.findChildren<QLabel*>(QStringLiteral("worksheetInlineFormula"));
    QCOMPARE(formulas.size(),2);
    QTRY_VERIFY(!formulas.front()->pixmap().isNull());
    QVERIFY(formulas.front()->pixmap().height()>50);
    QVERIFY(formulas.front()->alignment().testFlag(Qt::AlignHCenter));
    QVERIFY(!formulas.back()->pixmap().isNull());
    QVERIFY(result.findChildren<QScrollArea*>().isEmpty());
}

void WorksheetTests::keepsWideEquationsTypeset() {
    MathResultsView result(nullptr,true);
    result.setFixedWidth(275);
    result.show();
    runtime::OutputEvent event;
    event.kind=runtime::OutputEvent::Kind::Mathematics;
    event.text="Two equations";
    event.latex=R"(\begin{aligned}\frac{\mathrm{d}\theta_1}{\mathrm{d}t}&=\sqrt{2}\,\rho_1 + 3\sqrt{3}\,\rho_2 + 4\sqrt{5}\,\rho_3 + 5\sqrt{7}\,\rho_4 + 6\sqrt{11}\,\rho_5 + 7\sqrt{13}\,\rho_6 + 8\sqrt{17}\,\rho_7\\ A&=\begin{bmatrix}1&2\\3&4\end{bmatrix}\end{aligned})";
    result.append({event},{});
    const auto formulas=result.findChildren<QLabel*>(QStringLiteral("worksheetInlineFormula"));
    QCOMPARE(formulas.size(),1);
    const auto* label=formulas.front();
    QTRY_VERIFY(!label->pixmap().isNull()&&label->pixmap().width()<=label->width());
    QVERIFY(label->pixmap().height()>100);
}

void WorksheetTests::insertsCodeAfterWideResultOnFirstClick() {
    WorksheetEditor sheet(false);
    sheet.resize(680,285);
    sheet.show();
    auto* editor=sheet.activeEditor();
    QVERIFY(editor);
    QTest::keyClicks(editor,QStringLiteral("display(1);"));

    FileWorkResult file;
    file.snapshot=sheet.snapshots(false).front();
    file.analysis=language::analyse("display(1);");
    file.execution.emplace();
    file.execution->status=runtime::ExecutionStatus::Success;
    runtime::OutputEvent event;
    event.kind=runtime::OutputEvent::Kind::Mathematics;
    event.text="Multiprecision result";
    event.latex=std::string("0.")+std::string(200,'8');
    file.execution->outputEvents.assign(12,event);
    sheet.acceptResult(file);

    auto* card=sheet.findChild<QWidget*>(QStringLiteral("worksheetResultPanel"));
    QVERIFY(card);
    QTRY_VERIFY(card->isVisible()&&card->height()>editor->viewport()->height());
    auto* equationScroll=card->findChild<QScrollBar*>(QStringLiteral("worksheetEquationScroll"));
    QVERIFY(equationScroll);
    QTRY_VERIFY(equationScroll->maximum()>0);
    equationScroll->setValue(equationScroll->maximum());

    QToolButton* addCode=nullptr;
    for(auto* button:sheet.findChildren<QToolButton*>())
        if(button->text()==QStringLiteral("+ Code")) { addCode=button; break; }
    QVERIFY(addCode);

    const auto readyBelowResult=[&] {
        const auto cursor=editor->cursorRect();
        return editor->hasFocus()&&editor->viewport()->rect().contains(cursor.center())&&
               cursor.top()>card->geometry().bottom();
    };
    QTest::mouseClick(addCode,Qt::LeftButton);
    QCOMPARE(sheet.snapshots(true).size(),2);
    QTRY_VERIFY(readyBelowResult());
    QTest::keyClicks(editor,QStringLiteral("display(47);"));
    QCOMPARE(sheet.snapshots(true).back().source,QByteArray("display(47);"));

    // Insert between the same result and a following source group.
    editor->setTextCursor(editor->document()->find(QStringLiteral("display(1);")));
    QTest::mouseClick(addCode,Qt::LeftButton);
    QCOMPARE(sheet.snapshots(true).size(),3);
    QTRY_VERIFY(readyBelowResult());
    QTest::keyClicks(editor,QStringLiteral("display(31);"));
    const auto program=sheet.snapshots(true);
    QCOMPARE(program.at(0).source,QByteArray("display(1);"));
    QCOMPARE(program.at(1).source,QByteArray("display(31);"));
    QCOMPARE(program.at(2).source,QByteArray("display(47);"));
}

void WorksheetTests::keepsRadicalsTypesetInWideMatrices() {
    MathResultsView result(nullptr,true);
    result.resize(560,380);
    result.show();
    runtime::OutputEvent event;
    event.kind=runtime::OutputEvent::Kind::Mathematics;
    event.text="Wide Jacobian with radicals";
    const std::string term=R"(-3\sqrt{2}\,s^2 + \sqrt{2}\,x^2 + \sqrt{2}\,y^2 + 2\sqrt{2}\,z\,w)";
    event.latex=R"(\begin{bmatrix})"+term+"&"+term+"&"+term+"&"+term+"&"+term+
        R"(\\)"+term+"&"+term+"&"+term+"&"+term+"&"+term+R"(\end{bmatrix})";
    result.append({event},{});
    auto* formula=result.findChild<QLabel*>(QStringLiteral("worksheetInlineFormula"));
    QVERIFY(formula);
    QTRY_VERIFY(formula->property("typeset").toBool());
    QTRY_VERIFY(formula->pixmap().width()>formula->width());
    QTRY_VERIFY(formula->findChild<QScrollBar*>(QStringLiteral("worksheetEquationScroll")));
    auto* scroll=formula->findChild<QScrollBar*>(QStringLiteral("worksheetEquationScroll"));
    QTRY_VERIFY(scroll->isVisible() && scroll->maximum()>0);
    QCOMPARE(scroll->cursor().shape(), Qt::ArrowCursor);
    QVERIFY(scroll->height() <= 9);
    scroll->setValue(scroll->maximum());
    QVERIFY(scroll->value()>0);
    result.resize(formula->pixmap().width()+30,380);
    QTRY_VERIFY(!scroll->isVisible());
    QVERIFY(formula->property("typeset").toBool());
}

void WorksheetTests::editsAndRunsGraphicalMath() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath(QStringLiteral("graphical.pw"));
    const worksheet::MathNode fraction{"fraction", {}, {{"value", "1", {}}, {"value", "3", {}}}};
    const worksheet::Worksheet document{"graphical", "0.2", "A_gamma_v1", 1.0, {
        {"fraction", worksheet::mathSource(fraction), worksheet::CellKind::Code, {}, fraction}
    }};
    QVERIFY(writeSheet(path, document));
    MainWindow studio(false, nullptr, false);
    studio.resize(1000, 680);
    studio.show();
    QString error;
    QVERIFY2(studio.openSourcePath(path, &error), qPrintable(error));
    auto* sheet = studio.currentWorksheet();
    QVERIFY(sheet);
    auto* visual = sheet->findChild<QWidget*>(QStringLiteral("worksheetMathInput"));
    QVERIFY(visual);
    auto* equation = visual->findChild<WorksheetEquationEdit*>();
    QVERIFY(equation);
    QTRY_VERIFY(equation->isVisible());
    QVERIFY(visual->findChildren<QLineEdit*>().isEmpty());
    equation->setFocus();
    QTest::keyClick(equation, Qt::Key_Tab);
    QTest::keyClick(equation, Qt::Key_Right, Qt::ShiftModifier);
    QTest::keyClicks(equation, QStringLiteral("2"));
    QCOMPARE(sheet->snapshots(false).front().source, QByteArray("mathdisplay(symexact((1)/(2)));"));
    QApplication::clipboard()->setText(QStringLiteral("4\n5"));
    QTest::keyClick(equation, Qt::Key_V, Qt::ControlModifier);
    QCOMPARE(sheet->snapshots(false).front().source, QByteArray("mathdisplay(symexact((1)/(2)));"));
    sheet->selectAll();
    sheet->copy();
    QVERIFY(QApplication::clipboard()->text().contains(QStringLiteral("(1)/(2)")));
    QVERIFY(!QApplication::clipboard()->text().contains(QChar::ObjectReplacementCharacter));

    QSignalSpy finished(&studio, &MainWindow::workFinished);
    equation->setFocus();
    QTest::keyClick(equation, Qt::Key_Return);
    QTRY_COMPARE(finished.size(), 1);
    QCOMPARE(studio.problemCount(), 0);
    QTRY_VERIFY(sheet->findChild<QLabel*>(QStringLiteral("worksheetInlineFormula")));
    auto* card = sheet->findChild<QWidget*>(QStringLiteral("worksheetResultPanel"));
    auto* toolbar = sheet->findChild<QWidget*>(QStringLiteral("worksheetToolbar"));
    QVERIFY(card && toolbar);
    auto* viewport = sheet->activeEditor()->viewport();
    const auto checkCentered = [&] {
        return card->isVisible() && std::abs(2 * card->x() + card->width() - viewport->width()) <= 1;
    };
    QTRY_VERIFY(checkCentered());
    const auto panelColor = [](QWidget* panel) {
        const auto rendered = panel->grab().toImage();
        const auto scale = rendered.devicePixelRatio();
        return rendered.pixelColor(qRound(12 * scale), qRound(7 * scale));
    };
    const auto resultColor = panelColor(card);
    QVERIFY(resultColor != viewport->palette().color(QPalette::Base));
    QVERIFY(resultColor != panelColor(toolbar));
    studio.resize(840, 680);
    QTRY_VERIFY(checkCentered());
    QVERIFY2(studio.saveCurrentDocument(&error), qPrintable(error));
    QFile saved(path);
    QVERIFY(saved.open(QIODevice::ReadOnly));
    const auto read = worksheet::decode(saved.readAll().toStdString());
    QVERIFY(read.cells.front().math);
    QCOMPARE(read.cells.front().math->kind, std::string("fraction"));
    QCOMPARE(read.cells.front().math->children[1].text, std::string("2"));
    QVERIFY(worksheet::exportSource(read).find("(1)/(2)") != std::string::npos);
    saved.close();
    QVERIFY(studio.closeAllDocuments());
    QVERIFY2(studio.openSourcePath(path, &error), qPrintable(error));
    QTRY_VERIFY(studio.currentWorksheet()->findChild<QWidget*>(QStringLiteral("worksheetMathInput")));
    QTRY_VERIFY(studio.currentWorksheet()->findChild<QLabel*>(QStringLiteral("worksheetInlineFormula")));
    const auto* recording=studio.currentWorksheet()->findChild<QLabel*>(QStringLiteral("worksheetStaleOutput"));
    QVERIFY(recording && recording->text().contains(QStringLiteral("Recorded result")));
    QCOMPARE(finished.size(),1);
}

void WorksheetTests::scrollsOverflowingMathSymbolColumns() {
    QString inserted;
    WorksheetSymbolPanel panel({}, [&inserted](const QString& source) { inserted = source; });
    panel.setExpandedSections({QStringLiteral("expressions"), QStringLiteral("trigonometry")});
    panel.resize(panel.minimumWidth(), 175);
    auto* scroll = panel.findChild<QScrollArea*>(QStringLiteral("worksheetSymbolScrollArea"));
    auto* tangent = panel.findChild<QToolButton*>(QStringLiteral("worksheetMathSymbol_tan"));
    QVERIFY(scroll);
    QVERIFY(tangent);

    // A large UI font reproduces overflow regardless of the platform theme's font metrics.
    auto font = tangent->font();
    font.setPointSize(74);
    tangent->setFont(font);
    panel.show();
    QTRY_VERIFY(scroll->horizontalScrollBar()->maximum() > 0);
    QTRY_VERIFY(scroll->verticalScrollBar()->maximum() > 0);
    QCOMPARE(scroll->horizontalScrollBar()->cursor().shape(), Qt::ArrowCursor);

    scroll->ensureWidgetVisible(tangent, 0, 0);
    QTRY_VERIFY(scroll->horizontalScrollBar()->value() > 0);
    const auto center = tangent->mapTo(scroll->viewport(), tangent->rect().center());
    QVERIFY(scroll->viewport()->rect().contains(center));
    QTest::mouseClick(tangent, Qt::LeftButton);
    QCOMPARE(inserted, QStringLiteral("tan"));
}

void WorksheetTests::insertsSymbolsAndTemplatesInOneEquation() {
    QTemporaryDir directory;
    const auto path = directory.filePath(QStringLiteral("symbols.pw"));
    const worksheet::Worksheet document{"symbols", "0.2", "A_gamma_v1", 1.0, {
        {"first", {}, worksheet::CellKind::Code, {}}
    }};
    QVERIFY(writeSheet(path, document));
    MainWindow studio(false, nullptr, false);
    studio.resize(1120, 680);
    studio.show();
    QString error;
    QVERIFY2(studio.openSourcePath(path, &error), qPrintable(error));
    auto* sheet = studio.currentWorksheet();
    QVERIFY(sheet);
    auto* newMath = sheet->findChild<QToolButton*>(QStringLiteral("worksheetInsertMath"));
    auto* panel = sheet->findChild<QWidget*>(QStringLiteral("worksheetSymbolPanel"));
    QVERIFY(newMath && panel);
    QTRY_VERIFY(panel->isVisible());
    QTest::mouseClick(newMath, Qt::LeftButton);
    auto* equation = sheet->findChild<WorksheetEquationEdit*>();
    QVERIFY(equation);
    QTRY_VERIFY(equation->hasFocus());
    QTest::keyClicks(equation, QStringLiteral("1"));
    auto* plus = panel->findChild<QToolButton*>(QStringLiteral("worksheetMathSymbol_sum"));
    auto* root = panel->findChild<QToolButton*>(QStringLiteral("worksheetMathSymbol_root"));
    QVERIFY(plus && root);
    QTest::mouseClick(plus, Qt::LeftButton);
    QTest::mouseClick(root, Qt::LeftButton);
    QTest::keyClicks(equation, QStringLiteral("4"));
    QTest::keyClick(equation, Qt::Key_Right);
    QTest::mouseClick(plus, Qt::LeftButton);
    QTest::keyClicks(equation, QStringLiteral("2"));
    auto* variables = panel->findChild<QToolButton*>(QStringLiteral("worksheetSymbolSection_variables"));
    QVERIFY(variables && variables->isVisible());
    QTest::mouseClick(variables, Qt::LeftButton);
    auto* pi = panel->findChild<QToolButton*>(QStringLiteral("worksheetMathSymbol_pi_constant"));
    QVERIFY(pi && pi->isVisible());
    QTest::keyClicks(equation, QStringLiteral("+"));
    QTest::mouseClick(pi, Qt::LeftButton);
    auto* trig = panel->findChild<QToolButton*>(QStringLiteral("worksheetSymbolSection_trigonometry"));
    auto* hyperbolic = panel->findChild<QToolButton*>(QStringLiteral("worksheetSymbolSection_hyperbolic"));
    auto* sine = panel->findChild<QToolButton*>(QStringLiteral("worksheetMathSymbol_sin"));
    auto* tanh = panel->findChild<QToolButton*>(QStringLiteral("worksheetMathSymbol_tanh"));
    QVERIFY(trig && hyperbolic && sine && tanh);
    QVERIFY(sine->isHidden() || !sine->isVisible());
    QTest::mouseClick(trig, Qt::LeftButton);
    QVERIFY(sine->isVisible());
    QTest::keyClicks(equation, QStringLiteral("+"));
    QTest::mouseClick(sine, Qt::LeftButton);
    QTest::keyClicks(equation, QStringLiteral("0"));
    QTest::keyClick(equation, Qt::Key_Right);
    QTest::mouseClick(hyperbolic, Qt::LeftButton);
    QVERIFY(sine->isVisible() && tanh->isVisible() && pi->isVisible());
    QTest::keyClicks(equation, QStringLiteral("+"));
    QTest::mouseClick(tanh, Qt::LeftButton);
    QTest::keyClicks(equation, QStringLiteral("0"));
    QTRY_VERIFY(equation->hasFocus());
    QCOMPARE(sheet->findChildren<WorksheetEquationEdit*>().size(), 1);
    const auto snapshots = sheet->snapshots(true);
    QCOMPARE(snapshots.size(), 1);
    QVERIFY(snapshots.front().source.contains("sqrt"));
    QVERIFY(snapshots.front().source.contains("2+pi"));
    QVERIFY(snapshots.front().source.contains("sin((0))"));
    QVERIFY(snapshots.front().source.contains("tanh((0))"));

    QSignalSpy finished(&studio, &MainWindow::workFinished);
    QTest::keyClick(equation, Qt::Key_Return);
    QTRY_COMPARE(finished.size(), 1);
    QCOMPARE(studio.problemCount(), 0);
    QVERIFY2(studio.saveCurrentDocument(&error), qPrintable(error));
    QFile saved(path);
    QVERIFY(saved.open(QIODevice::ReadOnly));
    const auto read = worksheet::decode(saved.readAll().toStdString());
    QCOMPARE(read.cells.size(), std::size_t(1));
    QVERIFY(read.cells.front().math);
    QCOMPARE(read.cells.front().math->kind, std::string("sequence"));
    QVERIFY(worksheet::encode(read).find("π") != std::string::npos);
}

void WorksheetTests::printsTypesetMathInCommandWindow() {
    MainWindow studio(false, nullptr, false);
    studio.resize(980, 660);
    studio.show();
    auto* console = studio.findChild<CommandWindow*>();
    auto* inspector = studio.findChild<QDockWidget*>(QStringLiteral("mathResultsDock"));
    QVERIFY(console && inspector);
    QSignalSpy finished(&studio, &MainWindow::workFinished);
    QString error;
    const auto command = QStringLiteral("display(\"plain before\"); mathdisplay(symexact(1/3));"
                                        "warning(\"middle warning\"); display(\"plain after\");");
    QVERIFY2(studio.submitCommand(command, &error), qPrintable(error));
    QTRY_COMPARE(finished.size(), 1);
    QCOMPARE(studio.problemCount(), 0);
    QVERIFY(inspector->isHidden());
    const auto raw = console->document()->toRawText();
    const int equationPosition = raw.indexOf(QChar::ObjectReplacementCharacter);
    const auto warningPosition = raw.indexOf(QStringLiteral("Warning: middle warning"));
    const auto beforePosition = raw.lastIndexOf(QStringLiteral("plain before"));
    const auto afterPosition = raw.lastIndexOf(QStringLiteral("plain after"));
    QVERIFY(equationPosition > beforePosition && warningPosition > equationPosition && afterPosition > warningPosition);
    QCOMPARE(raw.count(QChar::ObjectReplacementCharacter), 1);
    QTextCursor equation(console->document());
    equation.setPosition(equationPosition);
    equation.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
    QVERIFY(equation.charFormat().isImageFormat());
    QVERIFY(console->transcriptText().contains(QStringLiteral("1/3")));
    QVERIFY(!console->transcriptText().contains(QChar::ObjectReplacementCharacter));
    QTextCursor warning(console->document());
    warning.setPosition(warningPosition + 1);
    QCOMPARE(warning.charFormat().foreground().color(), QColor(190, 0, 0));
    console->setFocus();
    QTest::keyClicks(console, QStringLiteral("draft"));
    QCOMPARE(console->inputText(), QStringLiteral("draft"));

    QTemporaryDir directory;
    const auto path = directory.filePath(QStringLiteral("print-equation.p"));
    QFile script(path);
    QVERIFY(script.open(QIODevice::WriteOnly));
    const QByteArray source("clc; mathdisplay(symexact(sqrt(2)));");
    QCOMPARE(script.write(source), source.size());
    script.close();
    QVERIFY2(studio.runScript(path, &error), qPrintable(error));
    QTRY_COMPARE(finished.size(), 2);
    QCOMPARE(studio.problemCount(), 0);
    QVERIFY(inspector->isHidden());
    QCOMPARE(console->document()->toRawText().count(QChar::ObjectReplacementCharacter), 1);
    QVERIFY(console->transcriptText().contains(QStringLiteral("√")));
    QVERIFY(!console->transcriptText().contains(QStringLiteral("plain before")));
}

void WorksheetTests::autosavesWorksheetAndProtectsDiskEdits() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath(QStringLiteral("autosave.pw"));
    const worksheet::Worksheet document{"autosave", "0.2", "A_gamma_v1", 1.0, {
        {"code", "display(1);", worksheet::CellKind::Code, {}}
    }};
    QVERIFY(writeSheet(path, document));
    MainWindow studio(false, nullptr, false);
    studio.configureAutosave(true, 10000);
    QString error;
    QVERIFY2(studio.openSourcePath(path, &error), qPrintable(error));
    auto* sheet = studio.currentWorksheet();
    QVERIFY(sheet);
    auto* editor = sheet->activeEditor();
    auto where = editor->document()->find(QStringLiteral("1"));
    QVERIFY(!where.isNull());
    editor->setTextCursor(where);
    QTest::keyClick(editor, Qt::Key_2);
    QTRY_VERIFY(!sheet->isModified());
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto saved = worksheet::decode(file.readAll().toStdString());
    QCOMPARE(saved.cells.front().source, std::string("display(2);"));
    file.close();

    auto outside = saved;
    outside.cells.front().source = "display(99);";
    QVERIFY(writeSheet(path, outside));
    where = editor->document()->find(QStringLiteral("2"));
    QVERIFY(!where.isNull());
    editor->setTextCursor(where);
    QTest::keyClick(editor, Qt::Key_3);
    QTest::qWait(750);
    QVERIFY(sheet->isModified());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(worksheet::decode(file.readAll().toStdString()).cells.front().source, std::string("display(99);"));
    QVERIFY(editor->toPlainText().contains(QStringLiteral("display(3);")));
}

void WorksheetTests::settingsAndSchema() {
    worksheet::Worksheet item{"example", "0.2", "A_gamma_v1", 0.25, {
        {"one", "real x = 1;", worksheet::CellKind::Code, {}},
        {"two", "narrative", worksheet::CellKind::Narrative, {}},
        {"three", "display(x);", worksheet::CellKind::Code, {}}
    }};
    const auto bytes = worksheet::encode(item);
    QCOMPARE(worksheet::decode(bytes).cells[2].id, std::string("three"));
    auto unsupported = QByteArray::fromStdString(bytes);
    unsupported.replace("\"version\": 1", "\"version\": 2");
    QVERIFY_EXCEPTION_THROWN(worksheet::decode(unsupported.toStdString()), std::runtime_error);
    const auto program = worksheet::exportSource(item);
    QVERIFY(program.find("use_algebra(\"A_gamma\", gamma=0.25);") != std::string::npos);
    QVERIFY(program.find("Worksheet cell one") < program.find("Worksheet cell three"));
    QVERIFY(program.find("narrative") == std::string::npos);
    item.cells[1].id = "one";
    QVERIFY_EXCEPTION_THROWN(worksheet::encode(item), std::runtime_error);
}

void WorksheetTests::groupsCompoundGraphicalOperands() {
    using Node = worksheet::MathNode;
    const auto value = [](std::string text) { return Node{"value",std::move(text),{}}; };
    const auto power = [&value](std::string text) {
        return Node{"power",{}, {value(std::move(text)),value("2")}};
    };
    const auto powerWidth = [&power,&value](const std::string& text) {
        WorksheetEquationEdit operand(value(text));
        WorksheetEquationEdit expression(power(text));
        return expression.minimumSizeHint().width()-operand.minimumSizeHint().width();
    };
    const auto atom = "long_scalar_name";
    const auto expectedIncrement = powerWidth(atom);
    for (const auto* compound : {"long_scalar_name+x","long_scalar_name*x","-long_scalar_name",
                                 "long_scalar_name/x","long_scalar_name^2",
                                 "(long_scalar_name*x)*y","(long_scalar_name)x"}) {
        // A superscript and both visible fences add width. The old renderer
        // only allocated the superscript for a compound textual leaf.
        QVERIFY2(powerWidth(compound)>=expectedIncrement+16,compound);
    }
    QVERIFY(powerWidth("(long_scalar_name*x)")<=expectedIncrement+2);
    QVERIFY(powerWidth("2.34E-987654321")<=expectedIncrement+2);
    QCOMPARE(QString::fromStdString(worksheet::mathSource(power("x+y"))),
             QStringLiteral("mathdisplay(symexact((x+y)^(2)));"));
    QCOMPARE(QString::fromStdString(worksheet::mathSource(power("-x"))),
             QStringLiteral("mathdisplay(symexact((-x)^(2)));"));

    const Node left{"product",{}, {value("long_scalar_name*x"),value("y")}};
    const Node right{"product",{}, {value("long_scalar_name"),value("x*y")}};
    QCOMPARE(QString::fromStdString(worksheet::mathSource(left)),
             QStringLiteral("mathdisplay(symexact((long_scalar_name*x)*(y)));"));
    QCOMPARE(QString::fromStdString(worksheet::mathSource(right)),
             QStringLiteral("mathdisplay(symexact((long_scalar_name)*(x*y)));"));
    QVERIFY(worksheet::decodeMathInput(worksheet::encodeMathInput(left))==left);
    QVERIFY(worksheet::decodeMathInput(worksheet::encodeMathInput(right))==right);
    WorksheetEquationEdit first(left);
    WorksheetEquationEdit second(right);
    first.resize(first.sizeHint());
    second.resize(second.sizeHint());
    QVERIFY(!first.grab().isNull());
    QVERIFY(!second.grab().isNull());
    QVERIFY(first.grab().toImage()!=second.grab().toImage());
}

void WorksheetTests::editsGraphicalGrids() {
    using Node = worksheet::MathNode;
    const auto value = [](std::string text) { return Node{"value",std::move(text),{}}; };
    const Node column{"grid-5x1",{}, {value("1"),value("2"),value("3"),value("4"),value("5")}};
    Node matrix{"grid-5x5",{},{}};
    for (int i=1;i<=25;++i) matrix.children.push_back(value(std::to_string(i)));
    QCOMPARE(worksheet::mathSource(column),
             std::string("mathdisplay(symexact([1;2;3;4;5]));"));
    QCOMPARE(worksheet::mathSource(matrix),
             std::string("mathdisplay(symexact([1,2,3,4,5;6,7,8,9,10;11,12,13,14,15;16,17,18,19,20;21,22,23,24,25]));"));
    QVERIFY(worksheet::decodeMathInput(worksheet::encodeMathInput(matrix))==matrix);
    QVERIFY_THROWS_EXCEPTION(std::runtime_error, worksheet::decodeMathInput(R"(["grid-8x8"])"));
    QVERIFY_THROWS_EXCEPTION(std::runtime_error, worksheet::decodeMathInput(R"(["grid-5x5",["value","1"]])"));
    const Node legacy{"matrix",{}, {value("1"),value("2"),value("3"),value("4")}};
    QCOMPARE(worksheet::mathSource(legacy), std::string("mathdisplay(symexact([1,2;3,4]));"));

    WorksheetEquationEdit editor(column);
    const auto runGridAction = [&editor](const char* name) {
        bool chosen = false;
        QTimer::singleShot(0,&editor,[&] {
            auto* menu=editor.findChild<QMenu*>();
            if (!menu) return;
            for (auto* action:menu->actions()) {
                if (action->objectName()==QLatin1String(name) && action->isEnabled()) {
                    menu->setActiveAction(action);
                    chosen=true;
                    QTest::keyClick(menu,Qt::Key_Return);
                    return;
                }
            }
            QTest::keyClick(menu,Qt::Key_Escape);
        });
        const QPoint local(20,10);
        QContextMenuEvent event(QContextMenuEvent::Keyboard,local,editor.mapToGlobal(local));
        QApplication::sendEvent(&editor,&event);
        return chosen;
    };
    QVERIFY(runGridAction("worksheetInsertGridRow"));
    const Node insertedRow{"grid-6x1",{},
        {value("1"),value(""),value("2"),value("3"),value("4"),value("5")}};
    QVERIFY(editor.input()==insertedRow);
    QTest::keyClicks(&editor,"9");
    QCOMPARE(editor.input().children[1].text,std::string("9"));
    QVERIFY(runGridAction("worksheetRemoveGridRow"));
    QVERIFY(editor.input()==column);
    QVERIFY(!runGridAction("worksheetRemoveGridColumn"));
    QVERIFY(runGridAction("worksheetInsertGridColumn"));
    QCOMPARE(editor.input().kind,std::string("grid-5x2"));
    QCOMPARE(editor.input().children[2].text,std::string("2"));
    QTest::keyClicks(&editor,"8");
    QCOMPARE(editor.input().children[3].text,std::string("8"));
    QVERIFY(runGridAction("worksheetRemoveGridColumn"));
    QVERIFY(editor.input()==column);
}

void WorksheetTests::graphicalGridsSurviveWorksheetEdits() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=directory.filePath(QStringLiteral("graphics.pw"));
    const worksheet::Worksheet original{"graphics","0.2","A_gamma_v1",1.0,{
        {"column",{},worksheet::CellKind::Code,{}},
        {"matrix",{},worksheet::CellKind::Code,{}}
    }};
    QVERIFY(writeSheet(path,original));
    MainWindow studio(false,nullptr,false);
    studio.resize(1070,680);
    studio.show();
    QString error;
    QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
    auto* sheet=studio.currentWorksheet();
    QVERIFY(sheet);
    auto* panel=sheet->findChild<QWidget*>(QStringLiteral("worksheetSymbolPanel"));
    QVERIFY(panel);
    auto* section=panel->findChild<QToolButton*>(QStringLiteral("worksheetSymbolSection_matrices"));
    auto* newMath=sheet->findChild<QToolButton*>(QStringLiteral("worksheetInsertMath"));
    QVERIFY(section&&newMath);
    QTRY_VERIFY(panel->isVisible());
    if(!section->isChecked())section->click();
    const auto enterGrid=[&](int index, const QString& paletteItem, int cells) -> WorksheetEquationEdit* {
        const auto snapshots=sheet->snapshots(true);
        if (index>=snapshots.size()) return nullptr;
        sheet->navigate(snapshots[index],{});
        newMath->click();
        QApplication::processEvents();
        auto* button=panel->findChild<QToolButton*>(paletteItem);
        if(!button||!button->isVisible())return nullptr;
        button->click();
        QApplication::processEvents();
        auto* equation=qobject_cast<WorksheetEquationEdit*>(QApplication::focusWidget());
        if(!equation||equation->input().kind!="sequence"||equation->input().children.size()!=3||
           equation->input().children[1].children.size()!=static_cast<std::size_t>(cells))return nullptr;
        for (int j=1;j<=cells;++j) {
            QTest::keyClicks(equation,QString::number(j));
            if (j!=cells) QTest::keyClick(equation,Qt::Key_Tab);
        }
        return equation;
    };
    auto* column=enterGrid(0,QStringLiteral("worksheetMathSymbol_column5"),5);
    QVERIFY(column);
    QCOMPARE(column->input().children[1].children.back().text,std::string("5"));
    auto* matrix=enterGrid(1,QStringLiteral("worksheetMathSymbol_matrix5"),25);
    QVERIFY(matrix);
    const auto full=matrix->input();
    QCOMPARE(full.children[1].children.back().text,std::string("25"));
    QTest::keyClick(matrix,Qt::Key_Z,Qt::ControlModifier);
    QVERIFY(matrix->input()!=full);
    QVERIFY(sheet->supportsRedo());
    sheet->redo();
    QVERIFY(matrix->input()==full);
    QTest::keyClick(matrix,Qt::Key_A,Qt::ControlModifier);
    QTest::keyClick(matrix,Qt::Key_C,Qt::ControlModifier);
    WorksheetEquationEdit clipboardAnalysis(worksheet::MathNode{});
    QTest::keyClick(&clipboardAnalysis,Qt::Key_V,Qt::ControlModifier);
    QVERIFY(clipboardAnalysis.input()==full);
    QSignalSpy finished(&studio,&MainWindow::workFinished);
    QVERIFY(QMetaObject::invokeMethod(sheet,"runRequested",Q_ARG(bool,true)));
    QTRY_COMPARE(finished.size(),1);
    QCOMPARE(studio.problemCount(),0);
    const auto expectedSource=sheet->snapshots(true);
    QCOMPARE(expectedSource.size(),2);
    QVERIFY2(studio.saveCurrentDocument(&error),qPrintable(error));
    QVERIFY(studio.closeAllDocuments());
    QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
    sheet=studio.currentWorksheet();
    const auto reloaded=sheet->snapshots(true);
    QCOMPARE(reloaded.size(),2);
    for (int j=0;j<2;++j) QCOMPARE(reloaded[j].source,expectedSource[j].source);
    QFile persisted(path);
    QVERIFY(persisted.open(QIODevice::ReadOnly));
    const auto decoded=worksheet::decode(persisted.readAll().toStdString());
    QVERIFY(decoded.cells[0].math);
    QCOMPARE(decoded.cells[0].math->children[1].kind,std::string("grid-5x1"));
    QVERIFY(decoded.cells[1].math==full);
}

void WorksheetTests::copiesNestedGraphicalExpressions() {
    const auto variable=worksheet::MathNode{"value","x",{}};
    const auto sine=worksheet::MathNode{"sin",{}, {variable}};
    const auto derivative=worksheet::MathNode{"diff",{}, {sine,variable}};
    WorksheetEquationEdit editor(derivative);
    editor.resize(editor.sizeHint());
    editor.show();
    editor.setFocus();
    QTest::keyClick(&editor,Qt::Key_Tab);
    QTest::keyClick(&editor,Qt::Key_Up,Qt::ShiftModifier|Qt::ControlModifier);
    QCOMPARE(editor.selectedText(),QStringLiteral("sin(x)"));

    // Find the function-name paint region independently of the platform font.
    // The differentiating symbol and editable argument never select the sine
    // subtree on a double click.
    QPoint name;
    bool found=false;
    for(int y=5; !found && y<editor.height()-3; y+=2)
        for(int x=6; x<editor.width()-3; ++x) {
            QTest::mouseDClick(&editor,Qt::LeftButton,Qt::NoModifier,QPoint(x,y));
            if(editor.selectedText()==QStringLiteral("sin(x)")) {
                name={x,y};
                found=true;
                break;
            }
        }
    QVERIFY(found);
    bool dragged=false;
    for(int x=name.x()+8; x<editor.width(); ++x) {
        const QPoint end(x,name.y());
        QTest::mousePress(&editor,Qt::LeftButton,Qt::NoModifier,name);
        QMouseEvent move(QEvent::MouseMove,end,editor.mapToGlobal(end),
                         Qt::NoButton,Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(&editor,&move);
        QTest::mouseRelease(&editor,Qt::LeftButton,Qt::NoModifier,end);
        if(editor.selectedText()==QStringLiteral("sin(x)")) {dragged=true;break;}
    }
    QVERIFY(dragged);
    QTest::keyClick(&editor,Qt::Key_C,Qt::ControlModifier);
    QCOMPARE(QApplication::clipboard()->text(),QStringLiteral("sin(x)"));
    QVERIFY(QApplication::clipboard()->mimeData()->hasFormat(
        QStringLiteral("application/x-pentarnion-worksheet-equation")));

    WorksheetEquationEdit fraction(worksheet::MathNode{"fraction",{},
        {worksheet::MathNode{"value","3",{}},worksheet::MathNode{}}});
    QTest::keyClick(&fraction,Qt::Key_Tab);
    QTest::keyClick(&fraction,Qt::Key_V,Qt::ControlModifier);
    QVERIFY(fraction.input().children[1]==sine);
    QTest::keyClick(&editor,Qt::Key_X,Qt::ControlModifier);
    QCOMPARE(QApplication::clipboard()->text(),QStringLiteral("sin(x)"));
    QCOMPARE(editor.input().children[0].kind,std::string("value"));
    QVERIFY(editor.input().children[0].text.empty());
    QVERIFY(editor.input().children[1]==variable);
}

void WorksheetTests::evaluatesGraphicalDerivativeWithDeclaredVariable() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=directory.filePath(QStringLiteral("derivative.pw"));
    const auto variable=worksheet::MathNode{"value","x",{}};
    const auto derivative=worksheet::MathNode{"diff",{}, {worksheet::MathNode{"sin",{}, {variable}}, variable}};
    worksheet::Worksheet document{"differentiate","0.2","A_gamma_v1",1.0,{
        {"symbols","syms x real;",worksheet::CellKind::Code,{}},
        {"derivative",worksheet::mathSource(derivative),worksheet::CellKind::Code,{}}
    }};
    document.cells[1].math=derivative;
    QVERIFY(writeSheet(path,document));
    MainWindow studio(false,nullptr,false);
    studio.resize(1120,680);
    studio.show();
    QString error;
    QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
    auto* worksheet=studio.currentWorksheet();
    QVERIFY(worksheet);
    QTRY_VERIFY(worksheet->findChild<WorksheetEquationEdit*>());
    auto* equation=worksheet->findChild<WorksheetEquationEdit*>();
    QTRY_VERIFY(equation->isVisible());
    studio.activateWindow();
    equation->setFocus();
    QTRY_VERIFY(equation->hasFocus());
    QTest::keyClick(equation,Qt::Key_Tab);
    QTest::keyClick(equation,Qt::Key_Up,Qt::ShiftModifier|Qt::ControlModifier);
    QCOMPARE(equation->selectedText(),QStringLiteral("sin(x)"));
    QVERIFY(worksheet->hasSelection());
    worksheet->copy();
    QCOMPARE(QApplication::clipboard()->text(),QStringLiteral("sin(x)"));
    QSignalSpy finished(&studio,&MainWindow::workFinished);
    QVERIFY(QMetaObject::invokeMethod(worksheet,"runToCursorRequested"));
    QTRY_COMPARE(finished.size(),1);
    QCOMPARE(studio.problemCount(),0);
    QVERIFY2(studio.saveCurrentDocument(&error),qPrintable(error));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto saved=worksheet::decode(file.readAll().toStdString());
    const auto& result=saved.cells[1].recorded;
    QVERIFY(result);
    QVERIFY(std::ranges::any_of(result->events,[](const auto& event) {
        return event.latex.find("\\cos")!=std::string::npos;
    }));
}

void WorksheetTests::enterAfterGraphicalDeclaration_data() {
    QTest::addColumn<bool>("existingDerivative");
    QTest::addColumn<QString>("symbol");
    QTest::newRow("before an existing derivative") << true << QStringLiteral("x");
    QTest::newRow("at the end of a blank graphical line") << false << QStringLiteral("x");
    QTest::newRow("Unicode declaration and derivative") << true << QStringLiteral("α");
}

void WorksheetTests::enterAfterGraphicalDeclaration() {
    QFETCH(bool, existingDerivative);
    QFETCH(QString, symbol);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath(QStringLiteral("grouped.pw"));
    const auto variable = worksheet::MathNode{"value",symbol.toStdString(),{}};
    const auto derivative = worksheet::MathNode{"diff",{}, {worksheet::MathNode{"sin",{}, {variable}}, variable}};
    const auto initialMath = existingDerivative ? derivative : worksheet::MathNode{};
    const auto line = QStringLiteral("syms %1 real;").arg(symbol);
    const auto declaration = worksheet::MathNode{"value",line.toStdString(),{}};
    auto grouped = worksheet::MathNode{"code-lines",{}, {declaration, initialMath}};
    worksheet::Worksheet document{"grouped","0.2","A_gamma_v1",1.0,{
        {"equation",worksheet::mathSource(initialMath),worksheet::CellKind::Code,{}}
    }};
    document.cells.front().math = initialMath;
    QVERIFY(writeSheet(path, document));

    MainWindow studio(false, nullptr, false);
    studio.resize(1120, 680);
    studio.show();
    QString error;
    QVERIFY2(studio.openSourcePath(path, &error), qPrintable(error));
    auto* sheet = studio.currentWorksheet();
    QVERIFY(sheet);
    QTRY_VERIFY(sheet->findChild<WorksheetEquationEdit*>());
    auto* equation = sheet->findChild<WorksheetEquationEdit*>();
    QTRY_VERIFY(equation->isVisible());
    studio.activateWindow();
    equation->setFocus();
    QTRY_VERIFY(equation->hasFocus());
    QTest::keyClick(equation, Qt::Key_Home);
    QApplication::clipboard()->setText(line);
    QTest::keyClick(equation, Qt::Key_V, Qt::ControlModifier);
    const auto before = equation->input();
    const auto singleLineHeight = equation->sizeHint().height();
    QVERIFY(before != initialMath);

    QSignalSpy finished(&studio, &MainWindow::workFinished);
    if (existingDerivative) QTest::keyClick(equation, Qt::Key_Return);
    else QTest::keyClick(equation, Qt::Key_Enter, Qt::KeypadModifier);
    const auto groups = sheet->snapshots(true);
    QCOMPARE(groups.size(), 1);
    QCOMPARE(groups.front().source, QByteArray::fromStdString(worksheet::mathSource(grouped)));
    QVERIFY(equation->hasFocus());
    QVERIFY(equation->input() == grouped);
    QVERIFY(equation->sizeHint().height() > singleLineHeight);
    QCOMPARE(finished.size(), 0);

    SyntaxHighlightState lexerState;
    const auto styles = SyntaxHighlighter::formatsForLine(line, lexerState);
    const auto keyword = SyntaxHighlighter::formatForStyle(SyntaxStyle::Keyword);
    const auto realStart = line.lastIndexOf(QStringLiteral("real"));
    QVERIFY(std::ranges::any_of(styles, [&](const auto& span) {
        return span.offset == realStart && span.length == 4 && span.format == keyword;
    }));
    const auto image = equation->grab().toImage();
    const auto ink = keyword.foreground().color();
    bool foundKeywordInk = false;
    for (int y = 0; y < image.height() / 2 && !foundKeywordInk; ++y) {
        for (int x = 0; x < image.width() && !foundKeywordInk; ++x) {
            const auto pixel = image.pixelColor(x, y);
            foundKeywordInk = std::abs(pixel.red() - ink.red()) < 48 &&
                std::abs(pixel.green() - ink.green()) < 48 &&
                std::abs(pixel.blue() - ink.blue()) < 48;
        }
    }
    QVERIFY(foundKeywordInk);

    sheet->undo();
    QCOMPARE(sheet->snapshots(true).size(), 1);
    QVERIFY(equation->input() == before);
    sheet->redo();
    QCOMPARE(sheet->snapshots(true).size(), 1);
    QVERIFY(equation->input() == grouped);

    equation->setFocus();
    QTest::keyClick(equation, Qt::Key_End, Qt::ControlModifier);
    QTest::keyClick(equation, Qt::Key_Home);
    QTest::keyClicks(equation, QStringLiteral("syms y real;"));
    QTest::keyClick(equation, Qt::Key_Return);
    grouped.children.insert(grouped.children.end() - 1, {"value","syms y real;",{}});
    QCOMPARE(sheet->snapshots(true).size(), 1);
    QVERIFY(equation->input() == grouped);

    if (existingDerivative) {
        // Plain Enter in the equation runs the whole group, including its declarations.
        QTest::keyClick(equation, Qt::Key_Return);
        QTRY_COMPARE(finished.size(), 1);
        QCOMPARE(studio.problemCount(), 0);
        QVERIFY(QMetaObject::invokeMethod(sheet, "runToCursorRequested"));
        QTRY_COMPARE(finished.size(), 2);
        QCOMPARE(studio.problemCount(), 0);
    }

    QVERIFY2(studio.saveCurrentDocument(&error), qPrintable(error));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto saved = worksheet::decode(file.readAll().toStdString());
    QCOMPARE(saved.cells.size(), std::size_t(1));
    QCOMPARE(saved.cells.front().id, std::string("equation"));
    QVERIFY(saved.cells.front().math && *saved.cells.front().math == grouped);
    if (existingDerivative) {
        QVERIFY(saved.cells.front().recorded);
        QVERIFY(std::ranges::any_of(saved.cells.front().recorded->events, [](const auto& event) {
            return event.latex.find("\\cos") != std::string::npos;
        }));
    }
}

void WorksheetTests::preservesLegacyGreekWorksheetNames() {
    const auto variable = worksheet::MathNode{"value","α",{}};
    const auto derivative = worksheet::MathNode{"diff",{}, {worksheet::MathNode{"sin",{}, {variable}}, variable}};
    worksheet::Worksheet document{"legacy-greek","0.2","A_gamma_v1",1.0,{
        {"declaration","syms alpha real;",worksheet::CellKind::Code,{}},
        {"derivative",worksheet::mathSource(derivative,true),worksheet::CellKind::Code,{}}
    }};
    document.cells[1].math = derivative;
    document.cells[1].legacyMathNames = true;
    auto object = QJsonDocument::fromJson(QByteArray::fromStdString(worksheet::encode(document))).object();
    auto cells = object.value(QStringLiteral("cells")).toArray();
    auto equation = cells.at(1).toObject();
    equation.remove(QStringLiteral("legacy_math_names")); // Simulate a worksheet saved before Unicode names.
    cells[1] = equation;
    object[QStringLiteral("cells")] = cells;
    const auto decode = [&] { return worksheet::decode(QJsonDocument(object).toJson().toStdString()); };
    const auto loaded = decode();
    QVERIFY(loaded.cells[1].legacyMathNames);
    QCOMPARE(loaded.cells[1].source, document.cells[1].source);
    QVERIFY(worksheet::decode(worksheet::encode(loaded)).cells[1].legacyMathNames);

    auto declaration = cells.at(0).toObject();
    declaration[QStringLiteral("source")] = QStringLiteral("syms alpha β real;");
    cells[0] = declaration;
    object[QStringLiteral("cells")] = cells;
    QVERIFY(decode().cells[1].legacyMathNames);

    declaration[QStringLiteral("source")] = QStringLiteral("syms α real;");
    cells[0] = declaration;
    object[QStringLiteral("cells")] = cells;
    const auto repaired = decode();
    QVERIFY(!repaired.cells[1].legacyMathNames);
    QCOMPARE(repaired.cells[1].source, worksheet::mathSource(derivative));
}

void WorksheetTests::skipsMalformedRecordedOutput() {
    const std::string hash(64,'a');
    worksheet::Worksheet doc{"cache","0.2","A_gamma_v1",1.0,{
        {"source","display(2);",worksheet::CellKind::Code,{}},
        {"following","display(3);",worksheet::CellKind::Code,{}}
    }};
    auto& cell=doc.cells.front();
    cell.history.sourceHash=hash;
    cell.history.algebra="A_gamma_v1";
    cell.history.gamma=1;
    cell.history.execution=1;
    cell.history.status="completed";
    cell.recorded=worksheet::RecordedOutput{hash,{{true,"x^2","symexact(x^2)","x^{2}","x",{}}},{}};
    const auto bytes=worksheet::encode(doc);
    QCOMPARE(worksheet::decode(bytes).cells.front().recorded->events[0].latex,std::string("x^{2}"));
    auto root=QJsonDocument::fromJson(QByteArray::fromStdString(bytes)).object();
    auto cells=root.value(QStringLiteral("cells")).toArray();
    auto first=cells.at(0).toObject();
    first[QStringLiteral("recorded_output")]=QStringLiteral("{ malformed");
    cells.replace(0,first);
    root[QStringLiteral("cells")]=cells;
    const auto recovered=worksheet::decode(QJsonDocument(root).toJson().toStdString());
    QCOMPARE(recovered.ignoredRecordings,std::size_t(1));
    QVERIFY(!recovered.cells.front().recorded);
    QCOMPARE(recovered.cells[1].source,std::string("display(3);"));
}

void WorksheetTests::recordsHistoricalPlotsWithoutReplayingExports() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=directory.filePath(QStringLiteral("historical-plots.pw"));
    const auto artifact=directory.filePath(QStringLiteral("recorded-export.png"));
    const auto writeModule=[&](int offset){
        QFile file(directory.filePath(QStringLiteral("local-model.p")));
        const auto text=QByteArray("function real sample(real x){return x+")+QByteArray::number(offset)+";}";
        return file.open(QIODevice::WriteOnly|QIODevice::Truncate)&&file.write(text)==text.size();
    };
    QVERIFY(writeModule(1));
    const worksheet::Worksheet doc{"plots","0.2","A_gamma_v1",1.0,{
        {"first","import \"local-model.p\" as model; real a=model.sample(1); figure(1); plot([0,1],[0,1]); title(\"First\"); hold(\"on\");",worksheet::CellKind::Code,{}},
        {"second","plot([0,1],[1,0]); title(\"Second\"); display(a);",worksheet::CellKind::Code,{}},
        {"write","exportgraphics(\"recorded-export.png\",options(width_cm=12,height_cm=8,dpi=110));",worksheet::CellKind::Code,{}}
    }};
    QVERIFY(writeSheet(path,doc));
    MainWindow studio(false,nullptr,false);
    QSignalSpy finished(&studio,&MainWindow::workFinished);
    QString error;
    QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
    QVERIFY2(studio.runCurrentDocument(&error),qPrintable(error));
    QTRY_COMPARE(finished.size(),1);
    QVERIFY(!finished[0][1].toBool());
    QCOMPARE(studio.problemCount(),0);
    QVERIFY(QFile::exists(artifact));
    auto* sheet=studio.currentWorksheet();
    const auto previews=sheet->findChildren<QLabel*>(QStringLiteral("worksheetPlotPreview"));
    QCOMPARE(previews.size(),2);
    for(const auto* preview:previews)QCOMPARE(preview->cursor().shape(),Qt::ArrowCursor);
    QCOMPARE(previews[0]->pixmap().size(),QSize(480,320));
    QCOMPARE(previews[1]->pixmap().size(),QSize(480,320));
    QVERIFY(previews[0]->pixmap().toImage()!=previews[1]->pixmap().toImage());
    // Remove the original once it has been observed. Display and persistence
    // paths would recreate it if they ever re-evaluated an export command.
    QVERIFY(QFile::remove(artifact));
    for(auto* button:sheet->findChildren<QToolButton*>()){
        if(button->text()!=QStringLiteral("Show Plot"))continue;
        button->click();
        if(button->text()==QStringLiteral("Hide Plot")) {
            QCOMPARE(button->cursor().shape(),Qt::ArrowCursor);
            const auto* interactive=sheet->findChild<QWidget*>(QStringLiteral("figureManager"));
            QVERIFY(interactive);
            QCOMPARE(interactive->cursor().shape(),Qt::ArrowCursor);
            button->click();
        }
    }
    QVERIFY(!QFile::exists(artifact));
    QVERIFY2(studio.saveCurrentDocument(&error),qPrintable(error));
    QVERIFY(studio.closeAllDocuments());
    QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
    sheet=studio.currentWorksheet();
    QCOMPARE(sheet->findChildren<QLabel*>(QStringLiteral("worksheetPlotPreview")).size(),2);
    QCOMPARE(finished.size(),1);
    QVERIFY(!studio.isWorking());
    QVERIFY(!QFile::exists(artifact));
    QFile persisted(path);
    QVERIFY(persisted.open(QIODevice::ReadOnly));
    const auto restored=worksheet::decode(persisted.readAll().toStdString());
    QVERIFY(restored.cells[0].recorded&&!restored.cells[0].recorded->plotPng.empty());
    QVERIFY(restored.cells[1].recorded&&!restored.cells[1].recorded->plotPng.empty());
    QVERIFY(!restored.cells[2].recorded);
    persisted.close();
    const auto staleCount=[](WorksheetEditor* sheet){
        int count=0;
        for(const auto* label:sheet->findChildren<QLabel*>(QStringLiteral("worksheetStaleOutput")))
            if(label->text().startsWith(QStringLiteral("Stale recorded")))++count;
        return count;
    };
    QCOMPARE(staleCount(sheet),0);
    QVERIFY(studio.closeAllDocuments());
    QVERIFY(writeModule(3));
    QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
    sheet=studio.currentWorksheet();
    QCOMPARE(staleCount(sheet),2);
    QCOMPARE(finished.size(),1);
    QVERIFY(!QFile::exists(artifact));
}

void WorksheetTests::projectsDecimalInputAndMigratesExactWorksheetSource() {
    const auto leaf=[](std::string source) { return worksheet::MathNode{"value",std::move(source),{}}; };
    QCOMPARE(worksheet::mathSource(leaf("tan(3/2)")),std::string("mathdisplay(symexact(tan(3/2)));"));
    QCOMPARE(worksheet::mathSource(leaf("tan(1.5)")),std::string("mathdisplay(symdecimal(tan(1.5)),\"decimal\");"));
    QCOMPARE(worksheet::mathSource(leaf("x+1.5")),std::string("mathdisplay(symdecimal(x+1.5),\"decimal\");"));
    QCOMPARE(worksheet::mathSource(leaf("-1e-3")),std::string("mathdisplay(symdecimal(-1e-3),\"decimal\");"));
    QCOMPARE(worksheet::mathSource(leaf("evalf(tan(5))")),std::string("mathdisplay(evalf(tan(5)));"));
    QCOMPARE(worksheet::mathSource(leaf("(evalf(3/2))")),std::string("mathdisplay((evalf(3/2)));"));
    QCOMPARE(worksheet::mathSource(leaf("evalf(1/3)+x")),std::string("mathdisplay(symexact(evalf(1/3)+x));"));
    QCOMPARE(worksheet::mathSource(leaf("symexact(1.5)")),std::string("mathdisplay(symexact(symexact(1.5)));"));
    QCOMPARE(worksheet::mathSource(leaf("symexact(\"2.5\")")),std::string("mathdisplay(symexact(symexact(\"2.5\")));"));
    QCOMPARE(worksheet::mathSource(leaf("x=1.5")),std::string("mathdisplay(symeq(symexact(x),symdecimal(1.5)));"));
    const worksheet::MathNode exact{"fraction",{}, {leaf("3"),leaf("2")}};
    QCOMPARE(worksheet::mathSource(exact),std::string("mathdisplay(symexact((3)/(2)));"));
    const worksheet::MathNode templateNode{"tan",{}, {leaf("1.5")}};
    QCOMPARE(worksheet::mathSource(templateNode),std::string("mathdisplay(symdecimal(tan((1.5))),\"decimal\");"));

    const std::string old=R"JSON({
      "format":"PentarnionStudioWorksheet","version":1,"id":"decimal-preview","language":"0.2",
      "settings":{"algebra":"A_gamma_v1","gamma":1},
      "cells":[
        {"id":"graphical","kind":"code","source":"mathdisplay(symexact(tan((1.5))));",
         "math":["tan",["value","1.5"]],"history":{"sourceHash":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
         "status":"completed","algebra":"A_gamma_v1","gamma":1,"execution":1,"dependencies":[]}},
        {"id":"explicit","kind":"code","source":"mathdisplay(symexact(tan(1.5)));"}
      ]
    })JSON";
    const auto restored=worksheet::decode(old);
    QCOMPARE(restored.cells[0].source,worksheet::mathSource(templateNode));
    QCOMPARE(restored.cells[0].history.status,std::string("stale"));
    QCOMPARE(restored.cells[1].source,std::string("mathdisplay(symexact(tan(1.5)));"));
    QCOMPARE(worksheet::decode(worksheet::encode(restored)).cells[0].source,restored.cells[0].source);
}

void WorksheetTests::evaluatesGraphicalDecimalsAndRevealsExactApproximation() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=directory.filePath(QStringLiteral("numeric.pw"));
    const auto leaf=[](std::string expression){return worksheet::MathNode{"value",std::move(expression),{}};};
    worksheet::Worksheet document{"numeric","0.2","A_gamma_v1",1.0,{}};
    for(const auto& [id,node]:std::vector<std::pair<std::string,worksheet::MathNode>>{
        {"fraction",{"fraction",{}, {leaf("17"),leaf("5")}}},
        {"decimal",{"tan",{}, {leaf("1.5")}}},
        {"explicit",{"evalf",{}, {leaf("tan(5)")}}}
    })
        document.cells.push_back({id,worksheet::mathSource(node),worksheet::CellKind::Code,{},node});
    QVERIFY(writeSheet(path,document));

    MainWindow studio(false,nullptr,false);
    studio.resize(900,640);
    studio.show();
    QString error;
    QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
    auto* sheet=studio.currentWorksheet();
    QVERIFY(sheet);
    QSignalSpy finished(&studio,&MainWindow::workFinished);
    QVERIFY(QMetaObject::invokeMethod(sheet,"runRequested",Q_ARG(bool,true)));
    QTRY_COMPARE(finished.size(),1);
    QCOMPARE(studio.problemCount(),0);
    const auto formulas=sheet->findChildren<QLabel*>(QStringLiteral("worksheetInlineFormula"));
    QCOMPARE(formulas.size(),3);
    QVERIFY(formulas[1]->accessibleDescription().contains(QStringLiteral("14.1014199471717")));
    QVERIFY(formulas[2]->accessibleDescription().contains(QStringLiteral("-3.38051500624659")));
    QVERIFY(sheet->findChildren<QLabel*>(QStringLiteral("worksheetInlineApproximation")).isEmpty());

    auto* exact=formulas.front();
    const auto invokeMenu=[exact](bool reveal) {
        bool available=false;
        QTimer::singleShot(0,exact,[&] {
            auto* menu=qobject_cast<QMenu*>(QApplication::activePopupWidget());
            if(!menu)return;
            for(auto* action:menu->actions()) {
                if(action->objectName()!=QStringLiteral("worksheetEvaluateNumerically"))continue;
                available=action->isEnabled();
                if(available&&reveal)action->trigger();
                break;
            }
            menu->close();
        });
        QMetaObject::invokeMethod(exact,"customContextMenuRequested",Qt::DirectConnection,
            Q_ARG(QPoint,exact->rect().center()));
        return available;
    };
    QVERIFY(invokeMenu(true));
    QTRY_COMPARE(sheet->findChildren<QLabel*>(QStringLiteral("worksheetInlineApproximation")).size(),1);
    const auto rows=exact->parentWidget()->findChildren<QLabel*>(QStringLiteral("worksheetInlineApproximation"));
    QCOMPARE(rows.size(),1);
    QVERIFY(rows.front()->accessibleDescription().endsWith(QStringLiteral("3.4")));
    QVERIFY(rows.front()->property("typeset").toBool());
    QTRY_VERIFY(rows.front()->geometry().top()>exact->geometry().top());
    QVERIFY(!invokeMenu(false));
    QCOMPARE(finished.size(),1);

    QVERIFY2(studio.saveCurrentDocument(&error),qPrintable(error));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto saved=worksheet::decode(file.readAll().toStdString());
    QVERIFY(saved.cells[0].recorded);
    const auto& result=saved.cells[0].recorded->events.front();
    QVERIFY(result.latex.find("\\frac{17}{5}")!=std::string::npos);
    QVERIFY(result.numericApproximationShown);
    QCOMPARE(result.numericApproximation,std::string("3.4"));
    file.close();

    QVERIFY(studio.closeAllDocuments());
    QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
    QCOMPARE(studio.currentWorksheet()->findChildren<QLabel*>(QStringLiteral("worksheetInlineApproximation")).size(),1);
    QCOMPARE(finished.size(),1);
}

void WorksheetTests::restoresWorksheetViewAndOutputsAfterClosingStudio() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=directory.filePath(QStringLiteral("view-state.pw"));
    std::string notes;
    for(int i=0;i<65;++i)notes+="Worksheet notes\n";
    const worksheet::Worksheet doc{"view-state","0.2","A_gamma_v1",1,{
        {"first","mathdisplay(symexact(17/5));",worksheet::CellKind::Code,{}},
        {"notes",notes,worksheet::CellKind::Narrative,{}},
        {"last","display(42); figure(1); plot([0,1],[0,1]);",worksheet::CellKind::Code,{}}
    }};
    QVERIFY(writeSheet(path,doc));
    const auto read=[&] {
        QFile file(path);
        if(!file.open(QIODevice::ReadOnly))return worksheet::Worksheet{};
        return worksheet::decode(file.readAll().toStdString());
    };
    int scroll=0;
    QString error;
    {
        MainWindow studio(false,nullptr,false);
        studio.configureAutosave(true,10000);
        studio.resize(940,650);
        studio.show();
        QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
        auto* sheet=studio.currentWorksheet();
        QVERIFY(sheet);
        QSignalSpy finished(&studio,&MainWindow::workFinished);
        QVERIFY(QMetaObject::invokeMethod(sheet,"runRequested",Q_ARG(bool,true)));
        QTRY_COMPARE(finished.size(),1);
        QCOMPARE(studio.problemCount(),0);
        QVERIFY(!sheet->isModified());
        QTRY_VERIFY(read().cells[0].recorded.has_value());

        // A fast exit must also persist state while the source autosave setting is off.
        studio.configureAutosave(false,10000);
        auto* toggle=sheet->findChild<QToolButton*>(QStringLiteral("worksheetShowSymbols"));
        auto* expressions=sheet->findChild<QToolButton*>(QStringLiteral("worksheetSymbolSection_expressions"));
        auto* trig=sheet->findChild<QToolButton*>(QStringLiteral("worksheetSymbolSection_trigonometry"));
        auto* matrices=sheet->findChild<QToolButton*>(QStringLiteral("worksheetSymbolSection_matrices"));
        QVERIFY(toggle&&expressions&&trig&&matrices);
        expressions->setChecked(false);
        trig->setChecked(true);
        matrices->setChecked(true);
        toggle->setChecked(false);
        sheet->navigate(sheet->snapshots(true).last(),{4,0});
        auto* bar=sheet->activeEditor()->verticalScrollBar();
        QTRY_VERIFY(bar->maximum()>80);
        bar->setValue(80);
        scroll=bar->value();
        QCOMPARE(sheet->assistantContext().groupId,QStringLiteral("last"));
        QVERIFY(!sheet->isModified());
        QVERIFY(studio.close());
    }
    const auto saved=read();
    QVERIFY(saved.viewState);
    QVERIFY(!saved.viewState->symbolsVisible);
    QCOMPARE(saved.viewState->expandedSymbols,(std::vector<std::string>{"trigonometry","matrices"}));
    QCOMPARE(saved.viewState->activeCell,std::string("last"));
    QCOMPARE(saved.viewState->cursorOffset,4);
    QCOMPARE(saved.viewState->verticalScroll,scroll);
    QVERIFY(saved.cells[0].recorded);
    QVERIFY(saved.cells[2].recorded);
    QCOMPARE(saved.cells[2].recorded->events.front().text,std::string("42"));
    QVERIFY(!saved.cells[2].recorded->plotPng.empty());

    MainWindow reopened(false,nullptr,false);
    reopened.resize(940,650);
    reopened.show();
    QSignalSpy ran(&reopened,&MainWindow::workFinished);
    QVERIFY2(reopened.openSourcePath(path,&error),qPrintable(error));
    auto* sheet=reopened.currentWorksheet();
    QVERIFY(sheet);
    QTRY_COMPARE(sheet->activeEditor()->verticalScrollBar()->value(),scroll);
    QCOMPARE(sheet->assistantContext().groupId,QStringLiteral("last"));
    auto* pane=sheet->findChild<QWidget*>(QStringLiteral("worksheetSymbolPanel"));
    QVERIFY(pane&&pane->isHidden());
    QVERIFY(!pane->findChild<QToolButton*>(QStringLiteral("worksheetSymbolSection_expressions"))->isChecked());
    QVERIFY(pane->findChild<QToolButton*>(QStringLiteral("worksheetSymbolSection_trigonometry"))->isChecked());
    QVERIFY(pane->findChild<QToolButton*>(QStringLiteral("worksheetSymbolSection_matrices"))->isChecked());
    auto* formula=sheet->findChild<QLabel*>(QStringLiteral("worksheetInlineFormula"));
    QVERIFY(formula);
    QVERIFY(formula->property("typeset").toBool());
    QVERIFY(sheet->findChild<QLabel*>(QStringLiteral("worksheetPlotPreview")));
    QCOMPARE(ran.size(),0);

    sheet->clearOutputs();
    QVERIFY(reopened.close());
    QVERIFY(!read().cells[0].recorded);
    QVERIFY(!read().cells[2].recorded);
}

void WorksheetTests::restoresWorksheetTabsForProjectAndStartup() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QSettings original(QSettings::IniFormat,QSettings::UserScope,QStringLiteral("Pentarnion"),QStringLiteral("Workbench"));
    struct RestoreTestSettings {
        QString root;
        bool pathTestMode;
        ~RestoreTestSettings() {
            QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,root);
            QStandardPaths::setTestModeEnabled(pathTestMode);
        }
    } cleanup{QFileInfo(QFileInfo(original.fileName()).absolutePath()).absolutePath(),QStandardPaths::isTestModeEnabled()};
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,directory.filePath(QStringLiteral("settings")));
    QStandardPaths::setTestModeEnabled(true);
    QSettings preferences(QSettings::IniFormat,QSettings::UserScope,QStringLiteral("Pentarnion"),QStringLiteral("Workbench"));
    preferences.setValue(QStringLiteral("session/restore"),true);
    preferences.sync();

    QString error;
    const auto standalone=directory.filePath(QStringLiteral("standalone.pw"));
    worksheet::Worksheet document{"standalone","0.2","A_gamma_v1",1.0,{}};
    document.cells.push_back({"work","display(2026);",worksheet::CellKind::Code,{}});
    QVERIFY(writeSheet(standalone,document));
    QString manifest;
    QString activePath;
    {
        MainWindow first(true,nullptr,false);
        QVERIFY2(first.createProjectAt(directory.path(),QStringLiteral("Worksheet project"),&error),qPrintable(error));
        QTRY_VERIFY(!first.isWorking());
        manifest=first.activeProject()->manifestPath;
        QVERIFY2(first.addSource(QStringLiteral("first.pw"),&error),qPrintable(error));
        QVERIFY2(first.addSource(QStringLiteral("active.pw"),&error),qPrintable(error));
        auto* active=first.currentWorksheet();
        QVERIFY(active);
        activePath=active->path();
        active->activeEditor()->insertPlainText(QStringLiteral("mathdisplay(symexact(47/9));"));
        auto* trig=active->findChild<QToolButton*>(QStringLiteral("worksheetSymbolSection_trigonometry"));
        QVERIFY(trig);
        trig->setChecked(true);
        QSignalSpy calculated(&first,&MainWindow::workFinished);
        QVERIFY(QMetaObject::invokeMethod(active,"runRequested",Q_ARG(bool,true)));
        QTRY_COMPARE(calculated.size(),1);
        QCOMPARE(first.problemCount(),0);
        QVERIFY2(first.openWorksheet(standalone,&error),qPrintable(error));
        QVERIFY2(first.openWorksheet(activePath,&error),qPrintable(error));
        QVERIFY(first.close());
    }
    {
        MainWindow reopened(true,nullptr,false);
        QSignalSpy finished(&reopened,&MainWindow::workFinished);
        QVERIFY2(reopened.openProjectPath(manifest,&error),qPrintable(error));
        QTRY_VERIFY(!reopened.isWorking());
        QVERIFY(reopened.currentWorksheet());
        QCOMPARE(reopened.currentWorksheet()->path(),activePath);
        auto* result=reopened.currentWorksheet()->findChild<QLabel*>(QStringLiteral("worksheetInlineFormula"));
        QVERIFY(result);
        QVERIFY(result->accessibleDescription().contains(QStringLiteral("47")));
        QVERIFY(reopened.currentWorksheet()->findChild<QToolButton*>(
            QStringLiteral("worksheetSymbolSection_trigonometry"))->isChecked());
        QCOMPARE(reopened.findChildren<WorksheetEditor*>().size(),2);
        QCOMPARE(reopened.documentCount(),1);
        for(const auto& signal:finished)QVERIFY(!signal[0].toBool());
    }
    {
        MainWindow startup(true,nullptr,false);
        QSignalSpy finished(&startup,&MainWindow::workFinished);
        startup.restoreStartupState();
        QTRY_VERIFY(!startup.isWorking());
        QVERIFY(startup.currentWorksheet());
        QCOMPARE(startup.currentWorksheet()->path(),activePath);
        QVERIFY(startup.currentWorksheet()->findChild<QLabel*>(QStringLiteral("worksheetInlineFormula")));
        QCOMPARE(startup.findChildren<WorksheetEditor*>().size(),3);
        QCOMPARE(startup.documentCount(),1);
        for(const auto& signal:finished)QVERIFY(!signal[0].toBool());
    }
    {
        MainWindow withoutSession(true,nullptr,false);
        QVERIFY2(withoutSession.openProjectPath(manifest,&error,false),qPrintable(error));
        QTRY_VERIFY(!withoutSession.isWorking());
        QVERIFY(withoutSession.currentDocument());
        QCOMPARE(withoutSession.findChildren<WorksheetEditor*>().size(),0);
    }
}

#include "interactive_worksheet_tests.inc"

PENTA_OFFSCREEN_TEST_MAIN(WorksheetTests)
#include "worksheet_tests.moc"
