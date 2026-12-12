#include "offscreen_test_bootstrap.hpp"
#include "command_window.hpp"
#include "main_window.hpp"
#include "editor_widget.hpp"
#include "document.hpp"
#include "runtime/interpreter.hpp"
#include <QApplication>
#include <QClipboard>
#include <QFile>
#include <QFileDialog>
#include <QMenu>
#include <QScrollBar>
#include <QTextImageFormat>
#include <QUrl>
#include <algorithm>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimer>
#include <QTextBlock>
#include <QTest>
using namespace penta;
namespace {
QTextCharFormat at(QTextDocument* document,int offset){QTextCursor cursor(document);cursor.setPosition(offset);cursor.movePosition(QTextCursor::NextCharacter,QTextCursor::KeepAnchor);return cursor.charFormat();}
}
class CommandTests final:public QObject {
    Q_OBJECT
private slots:
    void controlCAbandonsInputButSelectionCopies();
    void controlCRequestsBusyCancellation();
    void scriptInputAcceptsOnlyRepliesAndPreservesHistory();
    void scriptInputCanBeCancelled();
    void diagnosticsStayRedAndOrdinaryTextStaysBlack();
    void matlabStyleRunSavesAndPublishesWorkspace();
    void warningsUseMetadataAndHelpIsSearchable();
    void mathematicalResultsAreInlineAndCopyable();
    void commandScrollBarsAreCompactAndKeepTheArrow();
};
void CommandTests::controlCAbandonsInputButSelectionCopies(){
    CommandWindow console;console.show();console.setFocus();console.setInputText(QStringLiteral("real unfinished ="));
    QSignalSpy interrupts(&console,&CommandWindow::interruptRequested);
    QTest::keyClick(&console,Qt::Key_C,Qt::ControlModifier);
    QCOMPARE(console.inputText(),QString());QCOMPARE(console.document()->lastBlock().text(),QStringLiteral(">> "));
    QVERIFY(console.transcriptText().contains(QStringLiteral("real unfinished =^C")));QCOMPARE(interrupts.size(),1);QVERIFY(console.history().isEmpty());
    console.setInputText(QStringLiteral("keep this"));auto cursor=console.textCursor();cursor.setPosition(console.inputStart());cursor.movePosition(QTextCursor::End,QTextCursor::KeepAnchor);console.setTextCursor(cursor);
    QApplication::clipboard()->setText(QStringLiteral("before"));QTest::keyClick(&console,Qt::Key_C,Qt::ControlModifier);
    QTRY_COMPARE(QApplication::clipboard()->text(),QStringLiteral("keep this"));QCOMPARE(console.inputText(),QStringLiteral("keep this"));QCOMPARE(interrupts.size(),1);
}
void CommandTests::controlCRequestsBusyCancellation(){
    CommandWindow console;console.show();console.setBusy(true);QSignalSpy interrupts(&console,&CommandWindow::interruptRequested);
    QTest::keyClick(&console,Qt::Key_C,Qt::ControlModifier);QCOMPARE(interrupts.size(),1);QVERIFY(console.isBusy());QCOMPARE(console.inputText(),QString());
}
void CommandTests::scriptInputAcceptsOnlyRepliesAndPreservesHistory() {
    CommandWindow console;
    console.show();
    console.setHistory({QStringLiteral("display(7)")});
    console.setInputText(QStringLiteral("ordinary draft"));
    console.setBusy(true);
    QSignalSpy commands(&console, &CommandWindow::commandSubmitted);
    QSignalSpy replies(&console, &CommandWindow::scriptInputSubmitted);
    QVERIFY(console.isReadOnly());

    console.requestScriptInput(QStringLiteral("Enter text: "));
    QVERIFY(console.isBusy() && console.isAwaitingScriptInput());
    QVERIFY(!console.isReadOnly());
    QCOMPARE(console.document()->lastBlock().text(), QStringLiteral("Enter text: "));
    QTest::keyClick(&console, Qt::Key_Up);
    QCOMPARE(console.inputText(), QString());
    const auto oversized = QString(static_cast<qsizetype>(runtime::maximumConsoleInputBytes / 2 + 1), QChar(0x03b1));
    QApplication::clipboard()->setText(oversized);
    QTest::keyClick(&console, Qt::Key_V, Qt::ControlModifier);
    QVERIFY(console.inputText().isEmpty());
    QTest::keyClicks(&console, QStringLiteral("  two words  "));
    console.appendOutput(QStringLiteral("Earlier work"));
    QCOMPARE(console.inputText(), QStringLiteral("  two words  "));
    QTest::keyClick(&console, Qt::Key_Return);
    QCOMPARE(replies.size(), 1);
    QCOMPARE(replies.at(0).at(0).toString(), QStringLiteral("  two words  "));
    QCOMPARE(commands.size(), 0);
    QVERIFY(console.isBusy() && console.isReadOnly());
    QVERIFY(!console.isAwaitingScriptInput());
    QCOMPARE(console.transcriptText(), QStringLiteral("Earlier work\nEnter text:   two words  "));

    console.requestScriptInput(QString());
    QTest::keyClick(&console, Qt::Key_Return);
    QCOMPARE(replies.size(), 2);
    QVERIFY(replies.at(1).at(0).toString().isEmpty());
    console.setBusy(false);
    QCOMPARE(console.inputText(), QStringLiteral("ordinary draft"));
    QCOMPARE(console.history(), QStringList{QStringLiteral("display(7)")});
    QCOMPARE(commands.size(), 0);
}

void CommandTests::scriptInputCanBeCancelled() {
    CommandWindow console;
    console.show();
    console.setBusy(true);
    console.requestScriptInput(QStringLiteral("Enter a value: "));
    QSignalSpy interrupts(&console, &CommandWindow::interruptRequested);
    QSignalSpy replies(&console, &CommandWindow::scriptInputSubmitted);
    QTest::keyClicks(&console, QStringLiteral("12"));
    QTest::keyClick(&console, Qt::Key_C, Qt::ControlModifier);
    QCOMPARE(interrupts.size(), 1);
    QCOMPARE(replies.size(), 0);
    QVERIFY(console.isStopping() && console.isReadOnly());
    QVERIFY(!console.isAwaitingScriptInput());
    QVERIFY(console.transcriptText().contains(QStringLiteral("Enter a value: 12^C")));
    console.requestScriptInput(QStringLiteral("Late prompt"));
    QVERIFY(!console.isAwaitingScriptInput());
    console.setBusy(false);
    QCOMPARE(console.document()->lastBlock().text(), QStringLiteral(">> "));
}

void CommandTests::diagnosticsStayRedAndOrdinaryTextStaysBlack(){
    CommandWindow console;console.appendOutput(QStringLiteral("ordinary"));console.appendDiagnostic(QStringLiteral("main.p:4:1 Error E1: message"),19);
    auto cursor=console.textCursor();cursor.setPosition(10);console.setTextCursor(cursor); // Caret in the diagnostic before rebuild.
    console.appendOutput(QStringLiteral("normal after error"));console.setInputText(QStringLiteral("display(1)"));
    const auto text=console.toPlainText();const auto diagnostic=at(console.document(),text.indexOf(QStringLiteral("Error")));
    QVERIFY(diagnostic.foreground().color().red()>150);QCOMPARE(diagnostic.foreground().color().green(),0);QVERIFY(diagnostic.isAnchor());
    for(const auto word:{"ordinary","normal after error",">> ","display(1)"}){const auto format=at(console.document(),text.indexOf(QString::fromLatin1(word)));QCOMPARE(format.foreground().color(),QColor(Qt::black));QVERIFY(!format.isAnchor());QVERIFY(!format.fontUnderline());}
    console.appendError(QStringLiteral("Warning: example"));QVERIFY(at(console.document(),console.toPlainText().indexOf(QStringLiteral("Warning"))).foreground().color().red()>150);
    console.clearTranscript();console.appendOutput(QStringLiteral("fresh black"));QCOMPARE(at(console.document(),0).foreground().color(),QColor(Qt::black));QVERIFY(!at(console.document(),0).isAnchor());
}
void CommandTests::matlabStyleRunSavesAndPublishesWorkspace(){
    QTemporaryDir temp;MainWindow window(false,nullptr,false);window.configureAutosave(false);QString error;
    QVERIFY2(window.createProjectAt(temp.path(),QStringLiteral("ConsoleRun"),&error),qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),10000);
    window.currentEditor()->setPlainText(QStringLiteral("real answer=42;display(answer);"));window.currentEditor()->document()->setModified(true);QVERIFY(window.currentDocument()->isModified());
    QVERIFY2(window.submitCommand(QStringLiteral("run main.p"),&error),qPrintable(error));QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),10000);
    QVERIFY2(window.problemCount()==0,qPrintable(window.resultsText()));QVERIFY(!window.currentDocument()->isModified());QVERIFY(window.resultsText().contains(QStringLiteral("42")));
    QFile saved(window.currentDocument()->path());QVERIFY(saved.open(QIODevice::ReadOnly));QVERIFY(saved.readAll().contains("answer=42"));
    QVERIFY(window.submitCommand(QStringLiteral("display(answer+1)"),&error));QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),10000);QVERIFY(window.resultsText().contains(QStringLiteral("43")));
    QVERIFY(window.submitCommand(QStringLiteral("run \"main.p\";"),&error));QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),10000);QCOMPARE(window.problemCount(),0);
    QVERIFY(!window.submitCommand(QStringLiteral("run(\"main.p\",1)"),&error));QVERIFY(error.contains(QStringLiteral("literal")));
}
void CommandTests::warningsUseMetadataAndHelpIsSearchable(){
    MainWindow window(false,nullptr,false);QString error;
    QVERIFY(window.submitCommand(QStringLiteral("warning(\"actual warning\");display(\"Warning: ordinary output\");"),&error));QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),10000);
    auto* console=window.findChild<CommandWindow*>();QVERIFY(console);const auto text=console->toPlainText();
    QVERIFY(at(console->document(),text.indexOf(QStringLiteral("Warning: actual warning"))).foreground().color().red()>150);
    QCOMPARE(at(console->document(),text.indexOf(QStringLiteral("Warning: ordinary output"))).foreground().color(),QColor(Qt::black));
    for(const auto command:{"help plot","help odesolve","help if","help(\"root\")","lookfor sensitivity"}){
        QVERIFY(window.submitCommand(QString::fromLatin1(command),&error));QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),10000);QVERIFY2(window.problemCount()==0,qPrintable(window.resultsText()));
    }
    QVERIFY(window.resultsText().contains(QStringLiteral("Syntax:")));QVERIFY(window.resultsText().contains(QStringLiteral("LOOKFOR sensitivity")));QVERIFY(window.resultsText().contains(QStringLiteral("odeevents")));
}
void CommandTests::commandScrollBarsAreCompactAndKeepTheArrow() {
    CommandWindow console;
    console.resize(380,180);
    console.show();
    console.appendOutput((QString(200, QChar('A')) + QChar('\n')).repeated(50));
    auto* horizontal=console.horizontalScrollBar();
    auto* vertical=console.verticalScrollBar();
    QTRY_VERIFY(horizontal->isVisible() && vertical->isVisible());
    QCOMPARE(horizontal->cursor().shape(), Qt::ArrowCursor);
    QCOMPARE(vertical->cursor().shape(), Qt::ArrowCursor);
    QVERIFY(horizontal->height() <= 9);
    QVERIFY(vertical->width() <= 9);
    horizontal->setValue(horizontal->maximum());
    vertical->setValue(vertical->minimum());
    QVERIFY(horizontal->maximum()>0 && vertical->maximum()>0);
    QCOMPARE(horizontal->value(), horizontal->maximum());
    QCOMPARE(vertical->value(), vertical->minimum());
}

void CommandTests::mathematicalResultsAreInlineAndCopyable() {
    CommandWindow console;
    console.resize(800, 400);
    console.show();
    console.setFocus();
    console.setInputText(QStringLiteral("draft"));

    const auto equation = QStringLiteral("cos(x) = ½");
    const auto latex = QStringLiteral(R"(\cos(x) = \frac{1}{2})");
    console.beginTranscriptBatch();
    console.appendOutput(QStringLiteral("Ordinary line"));
    console.appendMathematics(equation, latex);
    console.appendDiagnostic(QStringLiteral("main.p:3:1 Error"), 109);
    console.endTranscriptBatch();
    console.verticalScrollBar()->setValue(0);
    QApplication::processEvents();

    QCOMPARE(console.inputText(), QStringLiteral("draft"));
    QCOMPARE(console.transcriptText(), QStringLiteral("Ordinary line\ncos(x) = ½\nmain.p:3:1 Error"));
    const auto position = console.document()->toRawText().indexOf(QChar::ObjectReplacementCharacter);
    QVERIFY(position >= 0);
    QTextCursor imageCursor(console.document());
    imageCursor.setPosition(static_cast<int>(position));
    const auto cursorBounds = console.cursorRect(imageCursor);
    imageCursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
    QVERIFY(imageCursor.charFormat().isImageFormat());
    const auto image = imageCursor.charFormat().toImageFormat();
    QVERIFY(image.width() > 20);
    QVERIFY(image.height() > 16);
    QVERIFY(image.isAnchor());
    const auto resource = console.document()->resource(QTextDocument::ImageResource, QUrl(image.name()));
    QVERIFY(!resource.value<QImage>().isNull());

    const int x = cursorBounds.left() + qRound(image.width()) / 2;
    const int height = qRound(image.height());
    QPoint click;
    for (int y = std::max(0, cursorBounds.top() - height);
         y < std::min(console.viewport()->height(), cursorBounds.bottom() + height); ++y) {
        if (console.anchorAt(QPoint(x, y)) == image.anchorHref()) {
            click = QPoint(x, y);
            break;
        }
    }
    QVERIFY(!click.isNull());
    QTest::mouseClick(console.viewport(), Qt::LeftButton, Qt::NoModifier, click);
    QTRY_VERIFY(console.findChild<QMenu*>(QStringLiteral("commandEquationMenu")));
    auto* menu = console.findChild<QMenu*>(QStringLiteral("commandEquationMenu"));
    QVERIFY(menu->isVisible());
    auto* copyLatex = menu->findChild<QAction*>(QStringLiteral("commandCopyEquationLatex"));
    auto* saveLatex = menu->findChild<QAction*>(QStringLiteral("commandSaveEquationLatex"));
    QVERIFY(copyLatex);
    QVERIFY(saveLatex && saveLatex->isEnabled());
    copyLatex->trigger();
    QTRY_COMPARE(QApplication::clipboard()->text(), latex);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath(QStringLiteral("equation.tex"));
    QTimer::singleShot(0, &console, [&] {
        if (auto* dialog = console.findChild<QFileDialog*>()) {
            dialog->selectFile(path);
            QMetaObject::invokeMethod(dialog, "accept", Qt::QueuedConnection);
        }
    });
    saveLatex->trigger();
    QFile tex(path);
    QVERIFY(tex.open(QIODevice::ReadOnly));
    const auto document = tex.readAll();
    QVERIFY(document.contains("\\begin{document}"));
    QVERIFY(document.contains(latex.toUtf8()));
    if (auto* visibleMenu = console.findChild<QMenu*>(QStringLiteral("commandEquationMenu")))
        visibleMenu->close();
    QVERIFY(console.textCursor().position() >= console.inputStart());

    console.setTextCursor(imageCursor);
    console.copy();
    QCOMPARE(QApplication::clipboard()->text(), equation);
    QTest::keyClicks(&console, QStringLiteral("x"));
    QCOMPARE(console.inputText(), QStringLiteral("draftx"));

    console.appendMathematics(QStringLiteral("Fallback"), QStringLiteral(R"(\unsupportedForStudio{x})"));
    QVERIFY(console.toPlainText().contains(QStringLiteral("Fallback")));
    QVERIFY(at(console.document(), console.toPlainText().indexOf(QStringLiteral("Fallback"))).isAnchor());
    console.clearTranscript();
    QCOMPARE(console.toPlainText(), QStringLiteral(">> draftx"));
}
PENTA_OFFSCREEN_TEST_MAIN(CommandTests)

#include "command_tests.moc"
