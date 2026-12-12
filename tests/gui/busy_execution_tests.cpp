#include "offscreen_test_bootstrap.hpp"
#include "command_window.hpp"
#include "document.hpp"
#include "editor_widget.hpp"
#include "figure_manager.hpp"
#include "main_window.hpp"
#include "worksheet_editor.hpp"
#include <QAction>

#include <QApplication>
#include <QClipboard>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>

using namespace penta;
namespace {
QString reaction() { return QStringLiteral("native function real cancel_reaction(real u,real t,real s){return -.1*u;}\n"); }
QString solve(bool longRun) {
    return QStringLiteral("record field=pdesolve(cancel_reaction,linspace(0,1,33),ones(1,33),"
        "options(diffusion=.01,boundary=\"neumann\",t1=%1,time_step=.001,sample_step=1));\n")
        .arg(longRun ? QStringLiteral("100") : QStringLiteral(".001"));
}
void replaceSource(MainWindow& window,const QString& source) {
    window.currentEditor()->setPlainText(source);
    window.currentEditor()->document()->setModified(true);
}
}

class BusyExecutionTests final : public QObject {
    Q_OBJECT
private slots:
    void readyPromptIsHiddenUntilWorkerFinishes();
    void busyControlCInterruptsEvenWithSelection();
    void resetCommandsApplyDuringTheRun();
    void scriptInputRetriesAndResumes();
    void scriptInputCancelsAndRestoresPrompt();
    void worksheetInputResumesCell();
    void controlCCancelsPdeAndRestoresReadyState_data();
    void controlCCancelsPdeAndRestoresReadyState();
};

void BusyExecutionTests::readyPromptIsHiddenUntilWorkerFinishes() {
    CommandWindow console;
    console.setInputText(QStringLiteral("pending draft"));
    console.appendOutput(QStringLiteral("earlier result"));
    console.setBusy(true);
    QVERIFY(console.isReadOnly());
    QVERIFY(console.document()->lastBlock().text().startsWith(QStringLiteral("Running")));
    QVERIFY(!console.document()->lastBlock().text().contains(QStringLiteral(">>")));
    QVERIFY(!console.toPlainText().contains(QStringLiteral("pending draft")));
    QTest::keyClicks(&console,QStringLiteral("blocked"));
    QCOMPARE(console.inputText(),QStringLiteral("pending draft"));
    console.appendOutput(QStringLiteral("later result"));
    QVERIFY(console.document()->lastBlock().text().startsWith(QStringLiteral("Running")));
    console.setStopping();
    QVERIFY(console.document()->lastBlock().text().startsWith(QStringLiteral("Stopping")));
    console.setBusy(true); // Repeated UI refresh must not undo a stopping state.
    QVERIFY(console.isStopping());
    console.setBusy(false);
    QVERIFY(!console.isReadOnly());
    QCOMPARE(console.document()->lastBlock().text(),QStringLiteral(">> pending draft"));
    QVERIFY(!console.isStopping());
}

void BusyExecutionTests::busyControlCInterruptsEvenWithSelection() {
    CommandWindow console;console.show();console.setFocus();
    console.appendOutput(QStringLiteral("copyable transcript"));console.setBusy(true);console.selectAll();
    QSignalSpy interrupts(&console,&CommandWindow::interruptRequested);
    QTest::keyClick(&console,Qt::Key_C,Qt::ControlModifier);
    QCOMPARE(interrupts.size(),1);QVERIFY(console.isBusy());QVERIFY(console.isStopping());
    QVERIFY(console.document()->lastBlock().text().startsWith(QStringLiteral("Stopping")));
    QVERIFY(console.transcriptText().endsWith(QStringLiteral("^C")));
    QTest::keyClick(&console,Qt::Key_C,Qt::ControlModifier);
    QCOMPARE(interrupts.size(),1);
    console.setBusy(false);console.setInputText(QStringLiteral("idle copy"));console.selectAll();
    QTest::keyClick(&console,Qt::Key_C,Qt::ControlModifier);
    QVERIFY(QApplication::clipboard()->text().contains(QStringLiteral("idle copy")));
    QCOMPARE(interrupts.size(),1);
}

void BusyExecutionTests::resetCommandsApplyDuringTheRun() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    MainWindow window(false,nullptr,false);
    window.configureAutosave(false);
    window.show();
    QString error;
    QVERIFY2(window.createProjectAt(temporary.path(),QStringLiteral("Immediate reset commands"),&error),qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),5000);
    QVERIFY2(window.submitCommand(QStringLiteral("figure(41); display(\"Transcript before reset\");"),&error),qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),5000);
    auto* figures=window.figureManager();
    auto* console=window.commandWindow();
    QVERIFY(figures->containsFigure(41));
    QVERIFY(window.resultsText().contains(QStringLiteral("Transcript before reset")));

    replaceSource(window,QStringLiteral(
        "figure(42);\n"
        "real reset_value=17;\n"
        "clear;\n"
        "clc;\n"
        "close(\"all\");\n"
        "string reset_value=\"Workspace cleared in order\";\n"
        "event reset_gate=event();\n"
        "assert(event_wait(reset_gate,options(timeout=6))==\"timeout\");\n"
        "assert(input(\"Continue after reset: \")==1);\n"
        "figure(43);\n"
        "display(reset_value);\n"));
    QVERIFY2(window.runCurrentDocument(&error),qPrintable(error));

    // The timed gate lets us observe the effect before input can flush output
    // and before the worker posts the final result.
    QTRY_VERIFY_WITH_TIMEOUT(window.isWorking() && !console->isAwaitingScriptInput() &&
        figures->figureCount()==0 && !window.resultsText().contains(QStringLiteral("Transcript before reset")),5000);
    QTRY_VERIFY_WITH_TIMEOUT(console->isAwaitingScriptInput(),10000);
    QTest::keyClicks(console,QStringLiteral("1"));
    QTest::keyClick(console,Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),5000);
    QCOMPARE(window.problemCount(),0);
    QCOMPARE(figures->figureCount(),1);
    QVERIFY(figures->containsFigure(43));
    QVERIFY(!window.resultsText().contains(QStringLiteral("Transcript before reset")));
    QVERIFY2(window.resultsText().contains(QStringLiteral("Workspace cleared in order")),qPrintable(window.resultsText()));
}

void BusyExecutionTests::scriptInputRetriesAndResumes() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    MainWindow window(false,nullptr,false);
    window.configureAutosave(false);
    window.show();
    QString error;
    QVERIFY2(window.createProjectAt(temporary.path(),QStringLiteral("Script input"),&error),qPrintable(error));
    QTRY_VERIFY(!window.isWorking());
    replaceSource(window,QStringLiteral("display(\"before the prompt\");\n"
        "real gain=input(\"Enter gain: \");\n"
        "string label=input(\"Enter label: \",\"s\");\n"
        "display(\"Gain was\",gain*2);\n"
        "display(\"Label was\",label);\n"));
    QVERIFY2(window.runCurrentDocument(&error),qPrintable(error));
    auto* console=window.commandWindow();
    QTRY_VERIFY_WITH_TIMEOUT(console->isAwaitingScriptInput(),5000);
    QVERIFY(window.resultsText().contains(QStringLiteral("before the prompt")));
    QVERIFY(console->toPlainText().endsWith(QStringLiteral("Enter gain: ")));
    QVERIFY(window.isWorking() && !console->isReadOnly());
    const auto originalHistory=console->history();
    QTest::keyClicks(console,QStringLiteral("bad"));
    QTest::keyClick(console,Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(console->isAwaitingScriptInput() &&
        console->toPlainText().contains(QStringLiteral("finite real number")),5000);
    QVERIFY(console->toPlainText().contains(QStringLiteral("Enter gain: bad")));
    QTest::keyClicks(console,QStringLiteral("1.25e0"));
    QTest::keyClick(console,Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(console->isAwaitingScriptInput() &&
        console->toPlainText().endsWith(QStringLiteral("Enter label: ")),5000);
    QTest::keyClicks(console,QStringLiteral("display(99);"));
    QTest::keyClick(console,Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),5000);
    QCOMPARE(window.problemCount(),0);
    QCOMPARE(console->history(),originalHistory);
    QVERIFY(console->toPlainText().endsWith(QStringLiteral(">> ")));
    const auto transcript=window.resultsText();
    QCOMPARE(transcript.count(QStringLiteral("before the prompt")),1);
    QVERIFY2(transcript.contains(QStringLiteral("Gain was 2.5")),qPrintable(transcript));
    QVERIFY2(transcript.contains(QStringLiteral("Label was display(99);")),qPrintable(transcript));
}

void BusyExecutionTests::scriptInputCancelsAndRestoresPrompt() {
    MainWindow window(false,nullptr,false);
    window.show();
    auto* console=window.commandWindow();
    QString error;
    QVERIFY2(window.submitCommand(QStringLiteral("real n=input(\"cancel me: \");display(n);"),&error),qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(console->isAwaitingScriptInput(),5000);
    QTest::keyClicks(console,QStringLiteral("123"));
    QTest::keyClick(console,Qt::Key_C,Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),5000);
    QVERIFY(!console->isReadOnly() && !console->isAwaitingScriptInput());
    QVERIFY(window.resultsText().contains(QStringLiteral("Execution interrupted.")));
    QVERIFY2(window.submitCommand(QStringLiteral("string label=input(\"empty reply: \",\"s\");"
        "assert(label==\"\");display(\"received empty\");"),&error),qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(console->isAwaitingScriptInput(),5000);
    QTest::keyClick(console,Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),5000);
    QCOMPARE(window.problemCount(),0);
    QVERIFY(window.resultsText().contains(QStringLiteral("received empty")));
}

void BusyExecutionTests::worksheetInputResumesCell() {
    if constexpr (!worksheet::enabled) QSKIP("Worksheet support is disabled in this build.");
    MainWindow window(false,nullptr,false);
    window.show();
    auto* newWorksheet=window.findChild<QAction*>(QStringLiteral("fileNewWorksheet"));
    QVERIFY(newWorksheet);
    newWorksheet->trigger();
    auto* sheet=window.currentWorksheet();
    QVERIFY(sheet && sheet->activeEditor());
    sheet->activeEditor()->insertPlainText(QStringLiteral("real gain=input(\"Worksheet gain: \");assert(gain==4);"));
    QString error;
    QVERIFY2(window.runCurrentDocument(&error),qPrintable(error));
    auto* console=window.commandWindow();
    QTRY_VERIFY_WITH_TIMEOUT(console->isAwaitingScriptInput(),5000);
    QVERIFY(console->toPlainText().endsWith(QStringLiteral("Worksheet gain: ")));
    QTest::keyClicks(console,QStringLiteral("4"));
    QTest::keyClick(console,Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),5000);
    QCOMPARE(window.problemCount(),0);
    QVERIFY(window.resultsText().contains(QStringLiteral("Worksheet gain: 4")));
}


void BusyExecutionTests::controlCCancelsPdeAndRestoresReadyState_data() {
    QTest::addColumn<int>("mode");
    QTest::newRow("F5-with-editor-selection") << 0;
    QTest::newRow("console-run-with-transcript-selection") << 1;
    QTest::newRow("direct-console-PDE") << 2;
}

void BusyExecutionTests::controlCCancelsPdeAndRestoresReadyState() {
    QFETCH(int,mode);
    QTemporaryDir temporary;QVERIFY(temporary.isValid());
    MainWindow window(false,nullptr,false);window.configureAutosave(false);QString error;
    QVERIFY2(window.createProjectAt(temporary.path(),QStringLiteral("BusyPDE"),&error),qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),10000);
    replaceSource(window,reaction()+QStringLiteral("real retained=7;\n")+solve(false));
    QVERIFY2(window.runCurrentDocument(&error),qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),20000);
    QVERIFY2(window.problemCount()==0,qPrintable(window.resultsText()));
    replaceSource(window,reaction()+QStringLiteral("real retained=999;\n")+solve(true)+QStringLiteral("display(\"must-not-complete\");\n"));
    QVERIFY(window.saveCurrentDocument(&error));
    window.resize(1000,700);window.show();
    if(mode==0) QVERIFY2(window.runCurrentDocument(&error),qPrintable(error));
    else if(mode==1) QVERIFY2(window.submitCommand(QStringLiteral("run main.p"),&error),qPrintable(error));
    else QVERIFY2(window.submitCommand(QStringLiteral("retained=999;\n")+
        solve(true).replace(QStringLiteral("record field="),QStringLiteral("record interrupted_field=")),&error),qPrintable(error));
    QTest::qWait(60); // Warm native body: allow actual RK4 work before interrupting.
    QVERIFY2(window.isWorking(),qPrintable(window.resultsText()));
    auto* console=window.commandWindow();
    QVERIFY(console->document()->lastBlock().text().startsWith(QStringLiteral("Running")));
    QVERIFY(!console->document()->lastBlock().text().contains(QStringLiteral(">>")));
    auto* dock=window.findChild<QDockWidget*>(QStringLiteral("resultsDock"));QVERIFY(dock);
    QVERIFY(dock->windowTitle().contains(QStringLiteral("Running")));
    QElapsedTimer cancellation;cancellation.start();
    if(mode==0){
        window.currentEditor()->setFocus();window.currentEditor()->selectAll();
        QTest::keyClick(window.currentEditor(),Qt::Key_C,Qt::ControlModifier);
    }else{
        console->setFocus();console->selectAll();
        QTest::keyClick(console,Qt::Key_C,Qt::ControlModifier);
    }
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),5000);
    QVERIFY(cancellation.elapsed()<5000);
    QVERIFY2(window.calculationStatus().contains(QStringLiteral("cancel"),Qt::CaseInsensitive),qPrintable(window.calculationStatus()));
    QVERIFY(window.resultsText().contains(QStringLiteral("Execution interrupted.")));
    QVERIFY(!window.resultsText().contains(QStringLiteral("R2100")));
    QVERIFY(!window.resultsText().contains(QStringLiteral("must-not-complete\n")));
    QCOMPARE(console->inputText(),QString());
    QCOMPARE(console->document()->lastBlock().text(),QStringLiteral(">> "));
    QCOMPARE(dock->windowTitle(),QStringLiteral("Command Window"));
    QVERIFY(!console->isReadOnly());
    QVERIFY(window.submitCommand(QStringLiteral("display(\"restored prior:\",retained);"),&error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),10000);
    QVERIFY2(window.resultsText().endsWith(QStringLiteral("restored prior: 7")),qPrintable(window.resultsText()));
    QVERIFY(window.close());
}

PENTA_OFFSCREEN_TEST_MAIN(BusyExecutionTests)
#include "busy_execution_tests.moc"
