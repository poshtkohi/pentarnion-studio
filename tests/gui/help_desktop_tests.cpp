#include "offscreen_test_bootstrap.hpp"
#include "ide/assistant/offline_help.hpp"
#include "ide/assistant/copilot_knowledge.hpp"
#include "ide/assistant/help_article_browser.hpp"
#include "ide/desktop/about_dialog.hpp"
#include "ide/compact_scrollbar.hpp"
#include "ide/editor_widget.hpp"
#include "ide/main_window.hpp"
#include "ide/worksheet_editor.hpp"
#include "ide/worksheet_format.hpp"
#include "ide/document.hpp"
#include "ide/syntax_highlighter.hpp"
#include "ide/find_replace_bar.hpp"
#include "ide/find_replace_dialog.hpp"
#include "language/frontend.hpp"
#include <QAction>
#include <QComboBox>
#include <QFile>
#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QMainWindow>
#include <QScrollBar>
#include <QSet>
#include <QSignalSpy>
#include <QRegularExpression>
#include <QTextEdit>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QTextDocument>
#include <QAbstractTextDocumentLayout>
#include <QPainter>
#include <QTextBlock>
#include <QTextFragment>
#include <QTextImageFormat>
#include <QTextLayout>
#include <QtMath>
#include <QTextList>
#include <QTextTable>
#include <QPlainTextDocumentLayout>
#include <QPlainTextEdit>
#include <QWheelEvent>
#include <QTextCursor>
#include <QVariant>
#include <algorithm>
#include <array>
#include <utility>

using namespace penta;
using namespace penta::assistant;
namespace {
void write(const QString& path,const QByteArray& bytes){QFile file(path);if(file.open(QIODevice::WriteOnly))file.write(bytes);}
}
class HelpDesktopTests final:public QObject {
    Q_OBJECT
private slots:
    void toolboxesAndResearchAreBrowsableFromHome();
    void toolboxArticlesAreNestedAndSearchable();
    void articleMarkdownFormatsSafeLinksStepsAndTables();
    void inlineMathSharesTheProseBaseline();
    void helpRendersInlineAndDisplayEquationSyntax();
    void bundledHelpRendersEveryEquation();
    void markdownGuidesStayDiscoverableWithManyExamples();
    void commandReferenceHasCurrentSyntaxAndExamples();
    void coreProgrammingAndCollectionsUseGroupedExamples();
    void objectProgrammingHelpCopilotAndF1();
    void errorAndFilesystemHelpAndCopilot();
    void textAndRegexHelpAndCopilot();
    void serializationAndOptimisationHelp();
    void modernProgrammingSyntaxHighlighting();
    void nativeWorkflowHelpAndCopilot();
    void languageContentsAndLinkedArticlesAreFormatted();
    void examplesRetainCheckedLanguageSyntax();
    void symbolicLessonsAndWorksheetExamplesAreSearchable();
    void interactiveToolboxLookupAndCopilotContext();
    void consoleInputLookupAndCopilotContext();
    void worksheetF1UsesActiveCommand();
    void arbitraryHtmlAndExternalLinksRemainData();
    void findWindowRemainsModelessAndTracksTheEditor();
    void thinScrollbarsKeepLongLinesReachable();
    void editorPresentationPreservesSourceModificationAndUndo();
    void fontAndWheelZoomPreserveSource();
    void aboutStartsWithAuthorsAndKeepsLicencesTogether();
    void aboutUsesThinScrollbarsOnEveryTab();
    void aboutContactsAreReadableBlueMailLinks();
    void aboutArtworkFitsNormalAndNarrowBannerAreas();
};

void HelpDesktopTests::inlineMathSharesTheProseBaseline() {
    const CopilotReference reference{QStringLiteral("math-fixture"), QStringLiteral("Equation alignment"),
        QStringLiteral("Fixture"), QStringLiteral(R"HELP(H \(H\) H

Next \(\frac{1}{x_g}\), then text.
)HELP")};
    HelpArticleBrowser browser;
    browser.resize(640, 360);
    browser.show();
    browser.showReference(reference, {reference});
    QCOMPARE(browser.property("helpMathImageCount").toInt(), 2);

    auto* document = browser.document();
    QImage rendered(document->size().toSize(), QImage::Format_ARGB32_Premultiplied);
    rendered.fill(Qt::transparent);
    QPainter painter(&rendered);
    document->drawContents(&painter);
    painter.end();

    const auto match = document->find(QStringLiteral("H "));
    QVERIFY(!match.isNull());
    const auto block = match.block();
    const auto line = block.layout()->lineAt(0);
    QVERIFY(line.isValid());
    QCOMPARE(block.text().size(), 5);
    const auto rect = document->documentLayout()->blockBoundingRect(block);
    const auto bottomInk = [&](int start, int end) {
        const int x0 = qFloor(rect.left() + line.cursorToX(start));
        const int x1 = qCeil(rect.left() + line.cursorToX(end));
        for (int y = qMin(rendered.height() - 1, qCeil(rect.bottom()) - 1); y >= qFloor(rect.top()); --y)
            for (int x = x0; x < x1; ++x)
                if (qAlpha(rendered.pixel(x, y)) > 64) return y;
        return -1;
    };
    const int ordinary = bottomInk(0, 1);
    const int math = bottomInk(2, 3);
    QVERIFY(ordinary >= 0 && math >= 0);
    QVERIFY2(qAbs(ordinary - math) <= 2, "The math glyph must rest on the prose baseline.");
    for (auto row = document->begin(); row.isValid(); row = row.next()) {
        for (auto it = row.begin(); !it.atEnd(); ++it) {
            const auto fragment = it.fragment();
            if (fragment.charFormat().isImageFormat())
                QCOMPARE(fragment.charFormat().verticalAlignment(), QTextCharFormat::AlignBaseline);
        }
    }
}

void HelpDesktopTests::helpRendersInlineAndDisplayEquationSyntax() {
    const CopilotReference reference{QStringLiteral("math-syntax"), QStringLiteral("Equation syntax"),
        QStringLiteral("Fixture"), QStringLiteral(R"HELP(Use $a_i$ and \(b^2\) inline. Costs are $12 and $24.

$$
\frac{1}{2}
$$

\[
\dot q=1
\]

| Formula | Meaning |
| --- | --- |
| $|x|$ | Magnitude |

```p
display("$not_math$");
```
)HELP")};
    HelpArticleBrowser browser;
    browser.resize(640, 440);
    browser.show();
    browser.showReference(reference, {reference});
    QCOMPARE(browser.property("helpMathImageCount").toInt(), 5);
    const auto plain = browser.toPlainText();
    QVERIFY(plain.contains(QStringLiteral("Costs are $12 and $24.")));
    QVERIFY(plain.contains(QStringLiteral("$not_math$")));
    QVERIFY(plain.contains(QStringLiteral("Magnitude")));
    int centered = 0;
    for (auto row = browser.document()->begin(); row.isValid(); row = row.next()) {
        for (auto it = row.begin(); !it.atEnd(); ++it) {
            const auto format = it.fragment().charFormat();
            if (format.isImageFormat() && format.toImageFormat().name().contains(QStringLiteral("/display/"))) {
                QVERIFY(row.blockFormat().alignment().testFlag(Qt::AlignHCenter));
                ++centered;
            }
        }
    }
    QCOMPARE(centered, 2);
}

void HelpDesktopTests::bundledHelpRendersEveryEquation() {
    installDocumentationReferences({});
    const auto references = HelpDialog::allReferences();
    const QRegularExpression math(QStringLiteral(R"((\\\((.*?)\\\)|\\\[(.*?)\\\]))"));
    HelpArticleBrowser browser;
    browser.resize(800, 600);
    int checked = 0;
    for (const auto& ref : references) {
        if (ref.id.startsWith(QStringLiteral("PENTA-command-"))) continue;
        QSet<QString> expected;
        auto matches = math.globalMatch(ref.text);
        while (matches.hasNext()) {
            const auto markup = matches.next().captured();
            expected.insert(markup.mid(2, markup.size() - 4));
        }
        if (expected.isEmpty()) continue;
        browser.showReference(ref, references);
        QSet<QString> rendered;
        for (auto row = browser.document()->begin(); row.isValid(); row = row.next()) {
            for (auto it = row.begin(); !it.atEnd(); ++it) {
                const auto format = it.fragment().charFormat();
                if (format.isImageFormat())
                    rendered.insert(format.stringProperty(QTextFormat::ImageAltText));
            }
        }
        for (const auto& source : expected)
            QVERIFY2(rendered.contains(source), qPrintable(ref.id + QStringLiteral(" did not render ") + source));
        checked += expected.size();
    }
    QVERIFY(checked >= 100);
}
void HelpDesktopTests::interactiveToolboxLookupAndCopilotContext(){
    installDocumentationReferences({});
    HelpDialog dialog;
    dialog.search(QStringLiteral("movieexport"));
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-command-movieexport"));
    dialog.search(QStringLiteral("uislider"));
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-command-uislider"));
    const auto retrieved=copilot_knowledge::retrieve(
        QStringLiteral("Restore slider values when I reopen this worksheet."),{},2,3500);
    QVERIFY(!retrieved.isEmpty());
    QCOMPARE(retrieved.front().id,QStringLiteral("PENTA-interactive-controls-animation"));
    QVERIFY(retrieved.front().text.contains(QStringLiteral("octonion-controls.pw")));
    const auto themed=copilot_knowledge::retrieve(
        QStringLiteral("Give my interactive worksheet a Paper theme and a teal accent."),{},2,3500);
    QVERIFY(!themed.isEmpty());
    QCOMPARE(themed.front().id,QStringLiteral("PENTA-interactive-controls-animation"));
    QVERIFY(themed.front().text.contains(QStringLiteral("accent=\"#147D75\"")));
    QVERIFY(themed.front().text.contains(QStringLiteral("theme=\"graphite\"")));
    const auto exact=copilot_knowledge::retrieve(QStringLiteral("movieexport"),{},2,5500);
    QCOMPARE(exact.size(),2);
    QCOMPARE(exact.last().id,QStringLiteral("PENTA-command-movieexport"));
}
void HelpDesktopTests::consoleInputLookupAndCopilotContext(){
    installDocumentationReferences({});
    HelpDialog dialog;
    dialog.search(QStringLiteral("input"));
    const auto inputId=QStringLiteral("PENTA-command-input");
    QCOMPARE(dialog.currentTopicId(),inputId);
    const auto command=copilot_knowledge::reference(inputId);
    QVERIFY(command.text.contains(QStringLiteral("input(prompt, \"s\")")));
    QVERIFY(command.text.contains(QStringLiteral("Ctrl+C")));
    QVERIFY(command.text.contains(QStringLiteral("examples/core-programming/command-window-input")));

    for(const auto& question:{QStringLiteral("input"),
                             QStringLiteral("Can I type a number into the Command Window while the script is running?"),
                             QStringLiteral("How can a worksheet prompt for a label and wait for a reply?")}){
        const auto result=copilot_knowledge::retrieve(question,{},2,3500);
        QVERIFY(!result.isEmpty());
        QCOMPARE(result.front().id,inputId);
        QVERIFY(!copilot_knowledge::suggestedFollowups(question,result).isEmpty());
    }
    const auto context=copilot_knowledge::retrieve(QStringLiteral("Explain this line"),
        QStringLiteral("real amplitude=input(\"Enter an amplitude: \");"),2,3500);
    QVERIFY(!context.isEmpty());
    QCOMPARE(context.front().id,inputId);
}

void HelpDesktopTests::toolboxArticlesAreNestedAndSearchable() {
    installDocumentationReferences({});
    HelpDialog dialog;
    auto* article = dialog.findChild<QTextBrowser*>(QStringLiteral("helpArticle"));
    auto* tree = dialog.findChild<QTreeWidget*>(QStringLiteral("helpContentsTree"));
    QVERIFY(article && tree);

    const auto treeItem = [&](const QString& id) -> QTreeWidgetItem* {
        for (QTreeWidgetItemIterator it(tree); *it; ++it)
            if ((*it)->data(0, Qt::UserRole).toString() == id) return *it;
        return nullptr;
    };
    const std::array groups = {
        std::pair{"PENTA-ode", "PENTA-ode-methods"},
        std::pair{"PENTA-pde", "PENTA-pde-flux"},
        std::pair{"PENTA-optimisation", "PENTA-optimisation-fitting"},
        std::pair{"PENTA-parallel", "PENTA-parallel-checkpoint"}
    };
    for (const auto& [parent, child] : groups) {
        const auto parentId = QString::fromLatin1(parent);
        const auto childId = QString::fromLatin1(child);
        auto* section = treeItem(parentId);
        auto* topic = treeItem(childId);
        QVERIFY2(section && topic, child);
        QCOMPARE(topic->parent(), section);
        QVERIFY(!section->isExpanded());
        QVERIFY(!topic->text(0).isEmpty());

        dialog.openTopic(parentId);
        const auto href = QStringLiteral("penta-help://topic/") + childId;
        QVERIFY2(article->toHtml().contains(QStringLiteral("href=\"") + href + QLatin1Char('"')), child);
        const QUrl url(href);
        QVERIFY(QMetaObject::invokeMethod(article, "anchorClicked", Qt::DirectConnection, Q_ARG(QUrl, url)));
        QCOMPARE(dialog.currentTopicId(), childId);
        QVERIFY(section->isExpanded());
        QCOMPARE(tree->currentItem(), topic);
        const auto results = HelpDialog::searchReferences(topic->text(0));
        QVERIFY(std::any_of(results.cbegin(), results.cend(), [&](const auto& match) {
            return match.reference.id == childId;
        }));
    }
    dialog.search(QStringLiteral("odesolve"));
    QCOMPARE(dialog.currentTopicId(), QStringLiteral("PENTA-command-odesolve"));
    QVERIFY(article->toPlainText().contains(QStringLiteral("starts at 1 and ends near 0.367879")));
    dialog.openTopic(QStringLiteral("PENTA-pde"));
    for (const auto* title : {"Heat Equations and Sampled Fields",
                              "Conservative Fluxes and Cell Averages",
                              "Finite Elements and Mesh Refinement"}) {
        const auto found = tree->findItems(QString::fromLatin1(title),
            Qt::MatchExactly | Qt::MatchCaseSensitive | Qt::MatchRecursive);
        QCOMPARE(found.size(), 1);
        QVERIFY(article->toPlainText().contains(QString::fromLatin1(title)));
    }
    dialog.search(QStringLiteral("ODE Toolbox"));
    QCOMPARE(dialog.currentTopicId(), QStringLiteral("PENTA-ode"));
    dialog.search(QStringLiteral("PDE Toolbox"));
    QCOMPARE(dialog.currentTopicId(), QStringLiteral("PENTA-pde"));
}

void HelpDesktopTests::articleMarkdownFormatsSafeLinksStepsAndTables() {
    const CopilotReference target{QStringLiteral("PENTA-test-target"), QStringLiteral("Target"),
        QStringLiteral("Local fixture"), QStringLiteral("Chapter contents")};
    const CopilotReference source{QStringLiteral("PENTA-test-source"), QStringLiteral("Article"),
        QStringLiteral("Local fixture"), QStringLiteral(R"HELP(
1. Read [Solver <guide>](penta-help://topic/PENTA-test-target).
2. Open the result.

| Setting | Meaning |
| --- | ---: |
| A \| B | `x|y` |

[Missing](penta-help://topic/PENTA-missing)
[External](https://example.test/)
)HELP")};
    HelpArticleBrowser browser;
    browser.showReference(source, {source, target});
    const auto html = browser.toHtml();
    QVERIFY(html.contains(QStringLiteral("href=\"penta-help://topic/PENTA-test-target\"")));
    QVERIFY(html.contains(QStringLiteral("Solver &lt;guide&gt;")));
    QVERIFY(!html.contains(QStringLiteral("href=\"penta-help://topic/PENTA-missing\"")));
    QVERIFY(!html.contains(QStringLiteral("href=\"https://example.test/\"")));
    QVERIFY(browser.toPlainText().contains(QStringLiteral("A | B")));
    QVERIFY(browser.toPlainText().contains(QStringLiteral("x|y")));

    int numberedSteps = 0;
    for (auto block = browser.document()->begin(); block.isValid(); block = block.next()) {
        if (const auto* list = block.textList(); list && list->format().style() == QTextListFormat::ListDecimal)
            ++numberedSteps;
    }
    QCOMPARE(numberedSteps, 2);
    const auto frames = browser.document()->rootFrame()->childFrames();
    QCOMPARE(frames.size(), 1);
    const auto* table = qobject_cast<QTextTable*>(frames.front());
    QVERIFY(table);
    QCOMPARE(table->rows(), 2);
    QCOMPARE(table->columns(), 2);
}

void HelpDesktopTests::toolboxesAndResearchAreBrowsableFromHome(){
    installDocumentationReferences({});
    HelpDialog dialog;
    auto* article=dialog.findChild<QTextBrowser*>(QStringLiteral("helpArticle"));
    auto* tabs=dialog.findChild<QTabWidget*>(QStringLiteral("helpSidebarTabs"));
    auto* contents=dialog.findChild<QTreeWidget*>(QStringLiteral("helpContentsTree"));
    auto* results=dialog.findChild<QListWidget*>(QStringLiteral("helpTopicList"));
    auto* query=dialog.findChild<QLineEdit*>(QStringLiteral("helpTopicSearch"));
    QVERIFY(article&&tabs&&contents&&results&&query);
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-home"));
    const auto shows=[tabs](QWidget* child){
        auto* tab=tabs->currentWidget();
        return tab&&(tab==child||tab->isAncestorOf(child));
    };
    QVERIFY(shows(contents));
    for (QTreeWidgetItemIterator item(contents); *item; ++item)
        QVERIFY2(!(*item)->isExpanded(), qPrintable((*item)->text(0)));

    const QStringList categoryNames{
        QStringLiteral("Getting Started"),QStringLiteral("Core Programming"),
        QStringLiteral("Toolboxes"),QStringLiteral("Advanced Research"),QStringLiteral("Studio Tools")
    };
    const auto toolboxItems = contents->findItems(QStringLiteral("Toolboxes"), Qt::MatchStartsWith);
    QCOMPARE(toolboxItems.size(), 1);
    auto* toolbox = toolboxItems.front();
    QSet<QString> toolboxNames;
    for (int i = 0; i < toolbox->childCount(); ++i) toolboxNames.insert(toolbox->child(i)->text(0));
    QVERIFY(toolboxNames.contains(QStringLiteral("Optimisation")));
    QVERIFY(toolboxNames.contains(QStringLiteral("Differentiable Algebra Models")));
    QVERIFY(toolboxNames.contains(QStringLiteral("Interactive Controls and Animation")));
    QVERIFY(toolboxNames.contains(QStringLiteral("Symbolic Computing")));
    QVERIFY(toolboxNames.contains(QStringLiteral("Ordinary Differential Equations")));
    QVERIFY(toolboxNames.contains(QStringLiteral("Partial Differential Equations")));
    for(const auto& category:categoryNames)
        QVERIFY2(!contents->findItems(category,Qt::MatchStartsWith).isEmpty(),qPrintable(category));

    const QStringList topicIds{
        QStringLiteral("PENTA-ml"),QStringLiteral("PENTA-ml-algebra"),QStringLiteral("PENTA-parallel"),
        QStringLiteral("PENTA-symbolic"),QStringLiteral("PENTA-optimisation"),
        QStringLiteral("PENTA-ode"),QStringLiteral("PENTA-pde"),
        QStringLiteral("PENTA-stage-a"),QStringLiteral("PENTA-stage-b"),QStringLiteral("PENTA-stage-c"),
        QStringLiteral("PENTA-stage-d"),QStringLiteral("PENTA-stage-e"),QStringLiteral("PENTA-stage-f")
    };
    QVERIFY(contents->findItems(QStringLiteral("Scientific Computing"), Qt::MatchExactly).isEmpty());
    const auto figureTopics = contents->findItems(QStringLiteral("Figures and subplots"),
                                                 Qt::MatchExactly | Qt::MatchRecursive);
    QCOMPARE(figureTopics.size(), 1);
    auto* figuresParent = figureTopics.front()->parent();
    QVERIFY(figuresParent);
    QCOMPARE(figuresParent->data(0, Qt::UserRole).toString(), QStringLiteral("PENTA-core-programming"));
    const auto home=article->toHtml();
    QVERIFY(!article->toPlainText().contains(QStringLiteral("Scientific Computing")));
    for(const auto& id:topicIds)
        QVERIFY2(home.contains(QStringLiteral("penta-help://topic/")+id),qPrintable(id));

    QTreeWidgetItem* parallel=nullptr;
    QTreeWidgetItem* machineLearning=nullptr;
    QTreeWidgetItem* differentiableAlgebra=nullptr;
    for(QTreeWidgetItemIterator item(contents);*item;++item){
        const auto id=(*item)->data(0,Qt::UserRole).toString();
        if(id==QStringLiteral("PENTA-parallel"))parallel=*item;
        if(id==QStringLiteral("PENTA-ml"))machineLearning=*item;
        if(id==QStringLiteral("PENTA-ml-algebra"))differentiableAlgebra=*item;
    }
    QSet<QString> commandIds;
    for(QTreeWidgetItemIterator item(contents);*item;++item){
        const auto id=(*item)->data(0,Qt::UserRole).toString();
        if(!id.startsWith(QStringLiteral("PENTA-command-")))continue;
        QVERIFY((*item)->parent()&&(*item)->parent()->parent());
        QCOMPARE((*item)->parent()->parent()->text(0),QStringLiteral("Command Reference"));
        QVERIFY2(!commandIds.contains(id),qPrintable(id));
        commandIds.insert(id);
    }
    for(const auto& reference:HelpDialog::allReferences())
        if(reference.id.startsWith(QStringLiteral("PENTA-command-")))
            QVERIFY2(commandIds.contains(reference.id),qPrintable(reference.id));
    QVERIFY(parallel&&machineLearning&&differentiableAlgebra);
    QCOMPARE(differentiableAlgebra->parent(),machineLearning->parent());
    dialog.openTopic(QStringLiteral("PENTA-parallel"));
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-parallel"));
    QCOMPARE(contents->currentItem(), parallel);
    QVERIFY(parallel->parent()->isExpanded());
    QVERIFY(article->toPlainText().contains(QStringLiteral("parmap")));
    contents->setCurrentItem(machineLearning);
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-ml"));
    QVERIFY(article->toPlainText().contains(QStringLiteral("mltensor")));

    auto* back=dialog.findChild<QAction*>(QStringLiteral("helpBack"));
    QVERIFY(back&&back->isEnabled());
    back->trigger();
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-parallel"));

    contents->setCurrentItem(differentiableAlgebra);
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-ml-algebra"));
    QVERIFY(article->toPlainText().contains(QStringLiteral("coordinate_mse")));
    dialog.search(QStringLiteral("mlalgmul"));
    QVERIFY(shows(results));
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-command-mlalgmul"));

    dialog.search(QStringLiteral("parmap_async"));
    QVERIFY(shows(results));
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-command-parmap_async"));

    query->setFocus();
    QTest::keyClick(query,Qt::Key_A,Qt::ControlModifier);
    QTest::keyClick(query,Qt::Key_Backspace);
    QTRY_VERIFY(shows(contents));
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-home"));

    const QUrl stage(QStringLiteral("penta-help://topic/PENTA-stage-f"));
    QVERIFY(QMetaObject::invokeMethod(article,"anchorClicked",Qt::DirectConnection,Q_ARG(QUrl,stage)));
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-stage-f"));
    QVERIFY(back->isEnabled());
    back->trigger();
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-home"));
    QVERIFY(parallel->parent()->isExpanded());
    QVERIFY(dialog.close());
    dialog.openTopic(QStringLiteral("PENTA-home"));
    for (QTreeWidgetItemIterator item(contents); *item; ++item)
        QVERIFY2(!(*item)->isExpanded(), qPrintable((*item)->text(0)));
}

void HelpDesktopTests::markdownGuidesStayDiscoverableWithManyExamples(){
    QTemporaryDir directory;
    QVERIFY(directory.isValid());

    QVERIFY(QDir().mkpath(directory.filePath(QStringLiteral("docs"))));
    QVERIFY(QDir().mkpath(directory.filePath(QStringLiteral("examples/many"))));
    const auto guide=QStringLiteral("docs/ml-tensors.md");
    write(directory.filePath(guide),"# Optional ML tensors\n\nGPU_GUIDE_SENTINEL is indexed as local documentation.\n");
    const auto algebraGuide=QStringLiteral("docs/ml-differentiable-algebra.md");
    write(directory.filePath(algebraGuide),"# Differentiable algebra models\n\nALGEBRA_GUIDE_SENTINEL explains ordered ML products.\n");
    QVERIFY(QDir().mkpath(directory.filePath(QStringLiteral("examples/machine-learning/ml-differentiable-algebra"))));
    const auto algebraExample=QStringLiteral("examples/machine-learning/ml-differentiable-algebra/bracket-field-fit.p");
    write(directory.filePath(algebraExample),"% BRACKET_EXAMPLE_SENTINEL\ndisplay(1);\n");
    const auto quadraticGuide=QStringLiteral("docs/exact-quadratic-algebra.md");
    write(directory.filePath(quadraticGuide),"# Exact quadratic algebra\n\nQUADRATIC_GUIDE_SENTINEL describes the positive real embedding.\n");
    QVERIFY(QDir().mkpath(directory.filePath(QStringLiteral("examples/algebra-and-identities/exact-quadratic-algebra"))));
    const auto quadraticExample=QStringLiteral("examples/algebra-and-identities/exact-quadratic-algebra/exact-quadratic-algebra.p");
    write(directory.filePath(quadraticExample),"% QUADRATIC_EXAMPLE_SENTINEL\ndisplay(1);\n");
    for(int index=0;index<780;++index){
        const auto example=QStringLiteral("examples/many/example-%1.p").arg(index,4,10,QLatin1Char('0'));
        write(directory.filePath(example),"display(1);\n");
    }
    const auto indexed=loadDocumentationReferences(directory.path());
    auto found=false;
    for(const auto& reference:indexed){
        if(!reference.location.startsWith(guide+QLatin1Char(':')))continue;
        QVERIFY(reference.text.contains(QStringLiteral("GPU_GUIDE_SENTINEL")));
        found=true;
    }
    QVERIFY(found);
    installDocumentationReferences(indexed);
    const auto matches=HelpDialog::searchReferences(QStringLiteral("GPU_GUIDE_SENTINEL"));
    const auto orderedDocs=copilot_knowledge::retrieve(QStringLiteral("ALGEBRA_GUIDE_SENTINEL"));
    const auto orderedExample=copilot_knowledge::retrieve(QStringLiteral("BRACKET_EXAMPLE_SENTINEL"));
    const auto quadraticDocs=copilot_knowledge::retrieve(QStringLiteral("QUADRATIC_GUIDE_SENTINEL"));
    HelpDialog help;
    help.search(QStringLiteral("QUADRATIC_EXAMPLE_SENTINEL"));
    auto* category=help.findChild<QComboBox*>(QStringLiteral("helpCategory"));
    auto* listing=help.findChild<QListWidget*>(QStringLiteral("helpTopicList"));
    if(category)category->setCurrentIndex(3);
    const auto sampleTitle=QStringLiteral("Example: ")+quadraticExample;
    const bool sampleListed=listing&&!listing->findItems(sampleTitle,Qt::MatchContains).isEmpty();
    installDocumentationReferences({});
    QVERIFY(category);
    QCOMPARE(category->currentText(),QStringLiteral("Examples"));
    QVERIFY(sampleListed);
    QVERIFY(std::any_of(quadraticDocs.begin(),quadraticDocs.end(),[&](const auto& entry){
        return entry.location.startsWith(quadraticGuide+QLatin1Char(':'));
    }));
    QVERIFY(std::any_of(orderedDocs.begin(),orderedDocs.end(),[&](const auto& entry){
        return entry.location.startsWith(algebraGuide+QLatin1Char(':'));
    }));
    QVERIFY(std::any_of(orderedExample.begin(),orderedExample.end(),[&](const auto& entry){
        return entry.location.startsWith(algebraExample);
    }));
    QVERIFY(!matches.isEmpty());
    QVERIFY(matches.front().reference.location.startsWith(guide+QLatin1Char(':')));
}

void HelpDesktopTests::commandReferenceHasCurrentSyntaxAndExamples(){
    installDocumentationReferences({});const auto matches=HelpDialog::searchReferences(QStringLiteral("sin"));QVERIFY(!matches.isEmpty());QCOMPARE(matches.front().reference.title,QStringLiteral("sin"));
    QVERIFY(matches.front().reference.text.contains(QStringLiteral("Syntax\n```p")));QVERIFY(matches.front().reference.text.contains(QStringLiteral("Example\n```p")));
    HelpDialog dialog;dialog.search(QStringLiteral("sin"));QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-command-sin"));
    auto* article=dialog.findChild<QTextBrowser*>(QStringLiteral("helpArticle"));QVERIFY(article);QVERIFY(article->property("helpFormatted").toBool());
    QVERIFY(article->toPlainText().contains(QStringLiteral("one-element calculus")));QVERIFY(article->toPlainText().contains(QStringLiteral("exp(p)")));QVERIFY(article->toHtml().contains(QStringLiteral("<table")));
    dialog.search(QStringLiteral("algebra_check_gamma1"));
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-command-algebra_check_gamma1"));
    QVERIFY(article->toPlainText().contains(QStringLiteral("25 ordered basis products")));
}
void HelpDesktopTests::coreProgrammingAndCollectionsUseGroupedExamples(){
    installDocumentationReferences({});
    HelpDialog dialog;
    auto* content=dialog.findChild<QTreeWidget*>(QStringLiteral("helpContentsTree"));
    auto* article=dialog.findChild<QTextBrowser*>(QStringLiteral("helpArticle"));
    QVERIFY(content&&article);
    QVERIFY(article->toPlainText().contains(QStringLiteral("Core Programming")));
    dialog.openTopic(QStringLiteral("PENTA-core-programming"));
    QVERIFY(article->toPlainText().contains(QStringLiteral("Conditions and loops")));
    QVERIFY(article->toPlainText().contains(QStringLiteral("Choosing a data structure")));
    const QUrl collections(QStringLiteral("penta-help://topic/PENTA-core-collections"));
    QVERIFY(QMetaObject::invokeMethod(article,"anchorClicked",Qt::DirectConnection,Q_ARG(QUrl,collections)));
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-core-collections"));

    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QString exampleBase=QStringLiteral("examples/core-programming/data-structures");
    const QString sourcePath=exampleBase+QStringLiteral("/queue-fixture.p");
    const QString worksheetPath=exampleBase+QStringLiteral("/queue-fixture.pw");
    QVERIFY(QDir(temporary.path()).mkpath(exampleBase));
    write(temporary.filePath(QStringLiteral("examples/categories.json")),
        R"({"categories":{"core-programming":"Core Programming Examples"}})");
    write(temporary.filePath(sourcePath),"record q=sequence(\"queue\",0);\n");
    const worksheet::Worksheet fixture{"collections","0.2","A_gamma_v1",1,{
        {"code","record q=sequence(\"queue\",0);",worksheet::CellKind::Code,{}}
    }};
    write(temporary.filePath(worksheetPath),QByteArray::fromStdString(worksheet::encode(fixture)));
    installDocumentationReferences(loadDocumentationReferences(temporary.path()));
    dialog.refreshIndex();

    const auto findExample=[&](const QString& filename){
        for(QTreeWidgetItemIterator it(content);*it;++it){
            const auto* item=*it;
            if(item->text(0)==filename)return item;
        }
        return static_cast<const QTreeWidgetItem*>(nullptr);
    };
    const auto* source=findExample(QStringLiteral("queue-fixture.p"));
    QVERIFY(source&&source->parent()&&source->parent()->parent());
    QCOMPARE(source->parent()->text(0),QStringLiteral("Data Structures"));
    QCOMPARE(source->parent()->parent()->text(0),QStringLiteral("Core Programming Examples"));
    QCOMPARE(source->toolTip(0),sourcePath);
    const auto* worksheetItem=findExample(QStringLiteral("queue-fixture.pw"));
    QVERIFY(worksheetItem&&worksheetItem->parent()==source->parent());
    if(worksheet::enabled){
        dialog.openTopic(worksheetItem->data(0,Qt::UserRole).toString());
        QVERIFY(article->toPlainText().contains(QStringLiteral("Open example worksheet")));
        QSignalSpy opened(&dialog,&HelpDialog::worksheetExampleRequested);
        const QUrl target(QStringLiteral("penta-help://worksheet/")+worksheetPath);
        QVERIFY(QMetaObject::invokeMethod(article,"anchorClicked",Qt::DirectConnection,Q_ARG(QUrl,target)));
        QCOMPARE(opened.count(),1);
        QCOMPARE(opened.first().first().toString(),worksheetPath);
    }

    dialog.search(QStringLiteral("seq_push"));
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-command-seq_push"));
    const auto flow=copilot_knowledge::retrieve(QStringLiteral("How do I write a while loop?"),{},2,4500);
    QVERIFY(!flow.isEmpty());
    QCOMPARE(flow.front().id,QStringLiteral("PENTA-core-control-flow"));
    const auto guidance=copilot_knowledge::retrieve(QStringLiteral("Add an item to the queue."),
        QStringLiteral("q=seq_push(q,17);"),2,5000);
    QCOMPARE(guidance.size(),2);
    QCOMPARE(guidance.front().id,QStringLiteral("PENTA-core-collections"));
    QCOMPARE(guidance.back().id,QStringLiteral("PENTA-command-seq_push"));
    const auto natural=copilot_knowledge::retrieve(QStringLiteral("How do I use a priority queue?"),{},2,5000);
    QCOMPARE(natural.size(),2);
    QCOMPARE(natural.back().id,QStringLiteral("PENTA-core-sequences"));

    const QRegularExpression block(QStringLiteral("(?s)```p\\n(.*?)```"));
    int checked=0;
    for(const auto& reference:HelpDialog::allReferences()){
        if(!reference.id.startsWith(QStringLiteral("PENTA-core-")))continue;
        auto matches=block.globalMatch(reference.text);
        while(matches.hasNext()){
            const auto code=matches.next().captured(1).toUtf8();
            QVERIFY2(language::analyse(std::string_view(code.constData(),code.size())).ok(),qPrintable(reference.id));
            ++checked;
        }
    }
    QCOMPARE(checked,14);
    installDocumentationReferences({});
    dialog.refreshIndex();
    QVERIFY(!findExample(QStringLiteral("queue-fixture.pw")));
}

void HelpDesktopTests::serializationAndOptimisationHelp() {
    const auto serialId = QStringLiteral("PENTA-core-serialization");
    const auto optId = QStringLiteral("PENTA-optimisation");
    const auto serial = copilot_knowledge::retrieve(
        QStringLiteral("How do I serialize a class to JSON and binary?"), {}, 2, 5500);
    const auto opt = copilot_knowledge::retrieve(
        QStringLiteral("Show me the Optimisation toolbox."), {}, 2, 5500);
    QVERIFY(!serial.isEmpty() && !opt.isEmpty());
    QCOMPARE(serial.front().id, serialId);
    QCOMPARE(opt.front().id, optId);
    QVERIFY(serial.front().text.contains(QStringLiteral("prototype")));
    QVERIFY(opt.front().text.contains(QStringLiteral("penta-help://topic/PENTA-optimisation-fitting")));
    const auto references = HelpDialog::allReferences();
    const auto workedExample = [&](const QString& id) -> QString {
        const auto match = std::find_if(references.cbegin(), references.cend(),
            [&](const auto& reference) { return reference.id == id; });
        return match == references.cend() ? QString() : match->text;
    };
    const QRegularExpression block(QStringLiteral("(?s)```p\\n(.*?)```"));
    const auto example = block.match(workedExample(QStringLiteral("PENTA-optimisation-local-and-constrained")));
    QVERIFY(example.hasMatch());
    const auto code = example.captured(1).toUtf8();
    QVERIFY(language::analyse(std::string_view(code.constData(), code.size())).ok());
    const auto pdeId = QStringLiteral("PENTA-pde");
    const auto pde = copilot_knowledge::retrieve(
        QStringLiteral("Which solvers are in the PDE Toolbox?"), {}, 2, 5500);
    const auto ode = copilot_knowledge::retrieve(
        QStringLiteral("Which solvers are in the ODE Toolbox?"), {}, 2, 5500);
    QVERIFY(!pde.isEmpty() && !ode.isEmpty());
    QCOMPARE(pde.front().id, pdeId);
    QCOMPARE(ode.front().id, QStringLiteral("PENTA-ode"));
    const auto pdeExample = block.match(workedExample(QStringLiteral("PENTA-pde-diffusion")));
    QVERIFY(pdeExample.hasMatch());
    const auto pdeCode = pdeExample.captured(1).toUtf8();
    QVERIFY(language::analyse(std::string_view(pdeCode.constData(), pdeCode.size())).ok());
}

void HelpDesktopTests::modernProgrammingSyntaxHighlighting() {
    SyntaxHighlightState state;
    const auto styleAt = [&](const QString& line, const QString& word) {
        const auto at = line.indexOf(word);
        const auto spans = SyntaxHighlighter::formatsForLine(line, state);
        for (const auto& span : spans) {
            if (span.offset <= at && at < span.offset + span.length)
                return span.format.property(SyntaxHighlighter::styleProperty).toInt();
        }
        return -1;
    };
    const int keyword = static_cast<int>(SyntaxStyle::Keyword);
    const int builtin = static_cast<int>(SyntaxStyle::Builtin);
    QCOMPARE(styleAt(QStringLiteral("try {"), QStringLiteral("try")), keyword);
    QCOMPARE(styleAt(QStringLiteral("    throw error(\"Range\", \"outside range\");"),
                     QStringLiteral("throw")), keyword);
    QCOMPARE(styleAt(QStringLiteral("} catch (error issue) {"), QStringLiteral("catch")), keyword);
    QCOMPARE(styleAt(QStringLiteral("} catch (error issue) {"), QStringLiteral("error")), keyword);
    QCOMPARE(styleAt(QStringLiteral("    throw;"), QStringLiteral("throw")), keyword);
    QCOMPARE(styleAt(QStringLiteral("path output = fs.path(\"result\");"), QStringLiteral("path")), keyword);
    QCOMPARE(styleAt(QStringLiteral("fs."), QStringLiteral("fs")), builtin);
    QCOMPARE(styleAt(QStringLiteral("read_text(output);"), QStringLiteral("read_text")), builtin);
    QCOMPARE(styleAt(QStringLiteral("text.normalize(\"a\");"), QStringLiteral("normalize")), builtin);
    QCOMPARE(styleAt(QStringLiteral("regex.match(\"a\",\".\");"), QStringLiteral("match")), builtin);
    QCOMPARE(styleAt(QStringLiteral("serialize.to_json(1);"), QStringLiteral("to_json")), builtin);
    QCOMPARE(styleAt(QStringLiteral("integer try = 2;"), QStringLiteral("try")), -1);
    QCOMPARE(styleAt(QStringLiteral("record info = options(path=\"a\");"), QStringLiteral("path")), -1);
    QCOMPARE(styleAt(QStringLiteral("class Offset {"), QStringLiteral("class")), keyword);
    QCOMPARE(styleAt(QStringLiteral("    public Offset operator+(Offset own) { return own; }"),
                     QStringLiteral("operator")), keyword);
    QCOMPARE(styleAt(QStringLiteral("    public real operator() { return 0.0; }"),
                     QStringLiteral("operator")), -1);
    QCOMPARE(styleAt(QStringLiteral("    % throw"), QStringLiteral("throw")),
             static_cast<int>(SyntaxStyle::Comment));
    QCOMPARE(styleAt(QStringLiteral("    \"catch\""), QStringLiteral("catch")),
             static_cast<int>(SyntaxStyle::String));
}

void HelpDesktopTests::textAndRegexHelpAndCopilot() {
    const auto textTopic = QStringLiteral("PENTA-core-text");
    const auto regexTopic = QStringLiteral("PENTA-core-regex");
    const auto text = copilot_knowledge::retrieve(
        QStringLiteral("How do I slice a Unicode string with text.slice?"), {}, 2, 5500);
    const auto regex = copilot_knowledge::retrieve(
        QStringLiteral("How do I parse capture groups with regular expressions?"), {}, 2, 5500);
    QVERIFY(!text.isEmpty() && !regex.isEmpty());
    QCOMPARE(text.front().id, textTopic);
    QCOMPARE(regex.front().id, regexTopic);
    QVERIFY(copilot_knowledge::reference(textTopic).text.contains(QStringLiteral("text.parse_real")));
    QVERIFY(copilot_knowledge::reference(regexTopic).text.contains(QStringLiteral("regex.find_all")));
}

void HelpDesktopTests::errorAndFilesystemHelpAndCopilot() {
    const auto exceptionTopic = QStringLiteral("PENTA-core-exceptions");
    const auto filesystemTopic = QStringLiteral("PENTA-core-filesystem");
    const auto errors = copilot_knowledge::retrieve(
        QStringLiteral("How do I write try/catch and rethrow an error?"), {}, 2, 5000);
    const auto files = copilot_knowledge::retrieve(
        QStringLiteral("How do I create a directory and call fs.write_text?"), {}, 2, 5000);
    QVERIFY(!errors.isEmpty() && !files.isEmpty());
    QCOMPARE(errors.front().id, exceptionTopic);
    QCOMPARE(files.front().id, filesystemTopic);
    const auto errorReference = copilot_knowledge::reference(exceptionTopic);
    const auto fileReference = copilot_knowledge::reference(filesystemTopic);
    QVERIFY(errorReference.text.contains(QStringLiteral("catch (error problem)")));
    QVERIFY(fileReference.text.contains(QStringLiteral("fs.read_bytes(p,offset,count)")));
}

void HelpDesktopTests::objectProgrammingHelpCopilotAndF1(){
    const auto classId=QStringLiteral("PENTA-core-oop");
    const auto inheritanceId=QStringLiteral("PENTA-core-oop-inheritance");
    const auto interfaceId=QStringLiteral("PENTA-core-oop-interfaces");

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=directory.filePath(QStringLiteral("interfaces.p"));
    write(path,"interface HasEnergy { real energy(); }\n");
    MainWindow studio(false,nullptr,false);
    QString error;
    QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
    auto* editor=studio.currentEditor();
    QVERIFY(editor);
    auto token=editor->document()->find(QStringLiteral("interface"));
    QVERIFY(!token.isNull());
    token.setPosition(token.selectionStart()+2);
    editor->setTextCursor(token);
    auto* action=studio.findChild<QAction*>(QStringLiteral("helpContext"));
    QVERIFY(action);
    action->trigger();
    auto* dialog=studio.findChild<HelpDialog*>(QStringLiteral("pentarnionHelpDialog"));
    QVERIFY(dialog);
    QCOMPARE(dialog->currentTopicId(),interfaceId);

    auto* article=dialog->findChild<QTextBrowser*>(QStringLiteral("helpArticle"));
    QVERIFY(article);
    dialog->openTopic(QStringLiteral("PENTA-core-programming"));
    QVERIFY(article->toPlainText().contains(QStringLiteral("Object-Oriented Programming")));
    const QUrl inheritanceLink(QStringLiteral("penta-help://topic/")+inheritanceId);
    QVERIFY(QMetaObject::invokeMethod(article,"anchorClicked",Qt::DirectConnection,Q_ARG(QUrl,inheritanceLink)));
    QCOMPARE(dialog->currentTopicId(),inheritanceId);
    QVERIFY(article->toPlainText().contains(QStringLiteral("super.energy()")));

    const auto virtualMethods=copilot_knowledge::retrieve(QStringLiteral("How do I override a virtual method?"),{},2,5000);
    QCOMPARE(virtualMethods.size(),2);
    QCOMPARE(virtualMethods.front().id,inheritanceId);
    QCOMPARE(virtualMethods.back().id,classId);
    const auto interfaceContext=copilot_knowledge::retrieve(QStringLiteral("Explain the selected code."),
        QStringLiteral("class Spring implements HasEnergy, HasSlope {"),2,5000);
    QCOMPARE(interfaceContext.size(),2);
    QCOMPARE(interfaceContext.front().id,interfaceId);
    QVERIFY(interfaceContext.front().text.contains(QStringLiteral("function real measure(HasEnergy source)")));
    QVERIFY(!copilot_knowledge::suggestedFollowups(QString(),interfaceContext).isEmpty());
}

void HelpDesktopTests::nativeWorkflowHelpAndCopilot(){
    const auto extensionId = QStringLiteral("PENTA-native-extensions");
    const auto sdkId = QStringLiteral("PENTA-native-extension-sdk");
    const auto nativeId = QStringLiteral("PENTA-native-functions");

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath(QStringLiteral("native.p"));
    write(path, "import extension \"./ordered-fields.pnx.json\" as fields;\n");
    MainWindow studio(false,nullptr,false);
    QString error;
    QVERIFY2(studio.openSourcePath(path, &error), qPrintable(error));
    auto* editor = studio.currentEditor();
    QVERIFY(editor);
    auto token = editor->document()->find(QStringLiteral("extension"));
    QVERIFY(!token.isNull());
    token.setPosition(token.selectionStart() + 2);
    editor->setTextCursor(token);
    auto* action = studio.findChild<QAction*>(QStringLiteral("helpContext"));
    QVERIFY(action);
    action->trigger();
    auto* dialog = studio.findChild<HelpDialog*>(QStringLiteral("pentarnionHelpDialog"));
    QVERIFY(dialog);
    QCOMPARE(dialog->currentTopicId(), extensionId);

    const auto extension = copilot_knowledge::retrieve(QStringLiteral("Build a MEX-like extension with the Windows SDK."), {}, 2, 6400);
    QCOMPARE(extension.size(), 2);
    QCOMPARE(extension.front().id, extensionId);
    QCOMPARE(extension.back().id, sdkId);
    QVERIFY(extension.front().text.contains(QStringLiteral("fields.info()")));
    QVERIFY(extension.back().text.contains(QStringLiteral("penta_native_extension_query_v1")));

    const auto cpp = copilot_knowledge::retrieve(QStringLiteral("How do I build .cpp and .h files in Studio?"), {}, 2, 7000);
    QCOMPARE(cpp.size(), 2);
    QCOMPARE(cpp.back().id, sdkId);
    QVERIFY(cpp.back().text.contains(QStringLiteral("Press F7")));
    QVERIFY(cpp.back().text.contains(QStringLiteral("Press F5")));

    const auto selected = copilot_knowledge::retrieve(QStringLiteral("Explain this code"),
        QStringLiteral("import extension \"./ordered-fields.pnx.json\" as fields;"), 1, 3500);
    QCOMPARE(selected.size(), 1);
    QCOMPARE(selected.front().id, extensionId);

    const auto compiled = copilot_knowledge::retrieve(QStringLiteral("Can a native function contain a serial loop?"), {}, 1, 3500);
    QCOMPARE(compiled.size(), 1);
    QCOMPARE(compiled.front().id, nativeId);
    QVERIFY(compiled.front().text.contains(QStringLiteral("for (iteration=1:4)")));
}

void HelpDesktopTests::languageContentsAndLinkedArticlesAreFormatted(){
    QTemporaryDir temporary;QVERIFY(temporary.isValid());write(temporary.filePath(QStringLiteral("language.txt")),"L01. SOURCE STRUCTURE\nStatements terminate with semicolons.\nL02. VALUES\nTyped values retain their algebra context.\n");
    installDocumentationReferences(loadDocumentationReferences(temporary.path()));HelpDialog dialog;dialog.openLanguageReference();
    auto* article=dialog.findChild<QTextBrowser*>(QStringLiteral("helpArticle"));QVERIFY(article);QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-language"));
    QVERIFY(article->toPlainText().contains(QStringLiteral("SOURCE STRUCTURE")));QVERIFY(article->toPlainText().contains(QStringLiteral("Command reference")));QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/")));
    const QUrl target(QStringLiteral("penta-help://topic/PENTA-command-display"));QVERIFY(QMetaObject::invokeMethod(article,"anchorClicked",Qt::DirectConnection,Q_ARG(QUrl,target)));
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-command-display"));QVERIFY(article->toPlainText().contains(QStringLiteral("[1,100]")));
    auto* back=dialog.findChild<QAction*>(QStringLiteral("helpBack"));QVERIFY(back&&back->isEnabled());back->trigger();QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-language"));
    dialog.search(QStringLiteral("language-reference"));QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-language"));installDocumentationReferences({});
}
void HelpDesktopTests::examplesRetainCheckedLanguageSyntax(){
    int checked=0;for(const auto& reference:HelpDialog::allReferences()){
        if(!reference.id.startsWith(QStringLiteral("PENTA-command-")))continue;
        const auto marker=QStringLiteral("Example\n```p\n");const int first=reference.text.indexOf(marker);if(first<0)continue;
        const int start=first+marker.size(),end=reference.text.indexOf(QStringLiteral("```"),start);QVERIFY(end>=start);
        const auto source=reference.text.mid(start,end-start).toUtf8();language::AnalysisOptions options;options.languageVersion="0.2";
        const auto analysis=language::analyse(std::string_view(source.constData(),static_cast<std::size_t>(source.size())),options);
        QVERIFY2(analysis.ok(),qPrintable(reference.id+QStringLiteral(" has an invalid displayed example")));++checked;
    }QVERIFY(checked>=10);
}
void HelpDesktopTests::symbolicLessonsAndWorksheetExamplesAreSearchable(){
    QTemporaryDir directory;QVERIFY(directory.isValid());
    const auto examples=directory.filePath(QStringLiteral("examples"));
    QVERIFY(QDir().mkpath(examples));
    const worksheet::Worksheet fixture{"beginner","0.2","A_gamma_v1",1,{
        {"narrative","PRIVATE_FIXTURE_DATA",worksheet::CellKind::Narrative,{}},
        {"code","real t;\nreal x;\nM = symode(-2*x,[x],t);",worksheet::CellKind::Code,{}}
    }};
    write(directory.filePath(QStringLiteral("examples/beginner.pw")),
          QByteArray::fromStdString(worksheet::encode(fixture)));
    installDocumentationReferences(loadDocumentationReferences(directory.path()));
    const auto symbolic=HelpDialog::searchReferences(QStringLiteral("symbolic computing"));
    QVERIFY(!symbolic.isEmpty());
    QCOMPARE(symbolic.front().reference.id,QStringLiteral("PENTA-symbolic"));
    const auto indexed=HelpDialog::searchReferences(QStringLiteral("beginner"));
    QVERIFY(!indexed.isEmpty());
    QVERIFY(indexed.front().reference.text.contains(QStringLiteral("symode")));
    QVERIFY(!indexed.front().reference.text.contains(QStringLiteral("PRIVATE_FIXTURE_DATA")));
    const QString fence(3,QLatin1Char(0x60));
    const QRegularExpression example(QStringLiteral("(?s)")+fence+QStringLiteral("p\\n(.*?)")+fence);
    int checked=0;
    int snippets=0;
    for(const auto& reference:HelpDialog::allReferences()){
        if(!reference.id.startsWith(QStringLiteral("PENTA-symbolic")))continue;
        auto matches=example.globalMatch(reference.text);
        QVERIFY2(matches.hasNext(),qPrintable(reference.id));
        while(matches.hasNext()){
            const auto source=matches.next().captured(1).toUtf8();
            QVERIFY2(language::analyse(std::string_view(source.constData(),source.size())).ok(),
                     qPrintable(reference.id));
            ++snippets;
        }
        ++checked;
    }
    QCOMPARE(checked,5);
    QCOMPARE(snippets,9);
    const auto references=copilot_knowledge::retrieve(QStringLiteral("How do I inspect sympoly results?"),{},5,10000);
    bool hasAdvancedLesson=false;
    for(const auto& reference:references)
        if(reference.id==QStringLiteral("PENTA-symbolic-advanced"))hasAdvancedLesson=true;
    QVERIFY(hasAdvancedLesson);
    HelpDialog dialog;dialog.openTopic(QStringLiteral("PENTA-symbolic"));
    auto* article=dialog.findChild<QTextBrowser*>(QStringLiteral("helpArticle"));QVERIFY(article);
    QVERIFY(article->toPlainText().contains(QStringLiteral("Symbolic ODEs and Jacobians")));
    QVERIFY(article->toPlainText().contains(QStringLiteral("Advanced Symbolic Computation and Evidence")));
    const QUrl lesson(QStringLiteral("penta-help://topic/PENTA-symbolic-odes"));
    QVERIFY(QMetaObject::invokeMethod(article,"anchorClicked",Qt::DirectConnection,Q_ARG(QUrl,lesson)));
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-symbolic-odes"));
    QVERIFY(article->toPlainText().contains(QStringLiteral("symode")));
    if(worksheet::enabled){
        dialog.openTopic(indexed.front().reference.id);
        QVERIFY(article->toPlainText().contains(QStringLiteral("Open example worksheet")));
        QSignalSpy opened(&dialog,&HelpDialog::worksheetExampleRequested);
        const QUrl sample(QStringLiteral("penta-help://worksheet/examples/beginner.pw"));
        QVERIFY(QMetaObject::invokeMethod(article,"anchorClicked",Qt::DirectConnection,Q_ARG(QUrl,sample)));
        QCOMPARE(opened.count(),1);
        QCOMPARE(opened.first().first().toString(),QStringLiteral("examples/beginner.pw"));
        const QUrl unrelated(QStringLiteral("penta-help://worksheet/private.pw"));
        QVERIFY(QMetaObject::invokeMethod(article,"anchorClicked",Qt::DirectConnection,Q_ARG(QUrl,unrelated)));
        QCOMPARE(opened.count(),1);
    }
    installDocumentationReferences({});
}
void HelpDesktopTests::worksheetF1UsesActiveCommand(){
    if(!worksheet::enabled)QSKIP("Worksheet support disabled in this build");
    QTemporaryDir directory;QVERIFY(directory.isValid());
    const auto path=directory.filePath(QStringLiteral("sample.pw"));
    const worksheet::Worksheet fixture{"f1","0.2","A_gamma_v1",1,{
        {"group","real t;\nreal x;\nM = symode(-2*x,[x],t);",worksheet::CellKind::Code,{}}
    }};
    write(path,QByteArray::fromStdString(worksheet::encode(fixture)));
    MainWindow studio(false,nullptr,false);QString error;
    QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
    auto* editor=studio.currentWorksheet()->activeEditor();
    auto token=editor->document()->find(QStringLiteral("symode"));
    QVERIFY(!token.isNull());
    token.setPosition(token.selectionStart()+2);
    editor->setTextCursor(token);
    auto* action=studio.findChild<QAction*>(QStringLiteral("helpContext"));QVERIFY(action);
    QCOMPARE(action->shortcut(),QKeySequence(Qt::Key_F1));
    action->trigger();
    auto* dialog=studio.findChild<HelpDialog*>(QStringLiteral("pentarnionHelpDialog"));QVERIFY(dialog);
    QCOMPARE(dialog->currentTopicId(),QStringLiteral("PENTA-command-symode"));
}
void HelpDesktopTests::arbitraryHtmlAndExternalLinksRemainData(){
    HelpArticleBrowser article;article.resize(480,300);const CopilotReference input{QStringLiteral("fixture"),QStringLiteral("Safe local article"),QStringLiteral("fixture.txt"),QStringLiteral("<img src='file:///private.png'><script>unsafe()</script>\n\nSyntax\n```p\ndisplay(1);\n```\n")};
    article.showReference(input,{input});QVERIFY(article.toPlainText().contains(QStringLiteral("<script>unsafe()</script>")));QVERIFY(!article.openExternalLinks());QVERIFY(!article.openLinks());
    const auto before=article.toPlainText();article.document()->resource(QTextDocument::ImageResource,QUrl(QStringLiteral("https://invalid.example/resource.png")));QCOMPARE(article.toPlainText(),before);
    HelpDialog dialog;dialog.openTopic(QStringLiteral("PENTA-order"));auto* browser=dialog.findChild<QTextBrowser*>(QStringLiteral("helpArticle"));QVERIFY(browser);const auto current=dialog.currentTopicId();
    const QUrl target(QStringLiteral("https://invalid.example/"));QVERIFY(QMetaObject::invokeMethod(browser,"anchorClicked",Qt::DirectConnection,Q_ARG(QUrl,target)));QCOMPARE(dialog.currentTopicId(),current);
}
void HelpDesktopTests::findWindowRemainsModelessAndTracksTheEditor(){
    QMainWindow host;auto* editor=new EditorWidget(&host);host.setCentralWidget(editor);editor->setPlainText(QStringLiteral("alpha alpha beta"));host.resize(650,420);host.show();QApplication::processEvents();const auto height=editor->height();
    FindReplaceDialog dialog(&host);dialog.showFind(editor,QStringLiteral("main.p"),true);QApplication::processEvents();
    QVERIFY(dialog.isWindow());QVERIFY(!dialog.isModal());QCOMPARE(dialog.windowModality(),Qt::NonModal);QVERIFY(QApplication::activeModalWidget()==nullptr);QCOMPARE(editor->height(),height);QVERIFY(!editor->isReadOnly());
    auto* query=dialog.bar()->findChild<QLineEdit*>(QStringLiteral("findText"));QVERIFY(query);query->setText(QStringLiteral("alpha"));QCOMPARE(dialog.bar()->matchCount(),2);
    editor->moveCursor(QTextCursor::End);editor->insertPlainText(QStringLiteral(" alpha"));QTRY_COMPARE(dialog.bar()->matchCount(),3);
    EditorWidget next;next.setPlainText(QStringLiteral("alpha"));dialog.followEditor(&next,QStringLiteral("next.p"));QCOMPARE(dialog.bar()->matchCount(),1);QCOMPARE(editor->extraSelections().size(),1);QVERIFY(dialog.bar()->findChild<QLabel*>(QStringLiteral("findSourceName"))->text().contains(QStringLiteral("next.p")));
    dialog.reject();QVERIFY(!dialog.isVisible());QCOMPARE(next.extraSelections().size(),1);
}
void HelpDesktopTests::thinScrollbarsKeepLongLinesReachable(){
    EditorWidget editor;const auto source=QString(240,'x')+QStringLiteral("\n")+QStringLiteral("short line\n").repeated(70);editor.setPlainText(source);editor.resize(440,260);editor.show();QApplication::processEvents();
    QVERIFY(editor.verticalScrollBar()->width()<=10);QVERIFY(editor.horizontalScrollBar()->height()<=10);QTRY_VERIFY(editor.horizontalScrollBar()->maximum()>0);QVERIFY(editor.verticalScrollBar()->maximum()>0);
    editor.resize(300,240);QApplication::processEvents();editor.resize(520,280);QApplication::processEvents();QTRY_VERIFY(editor.horizontalScrollBar()->maximum()>0);editor.horizontalScrollBar()->setValue(editor.horizontalScrollBar()->maximum());QCOMPARE(editor.toPlainText(),source);
}
void HelpDesktopTests::editorPresentationPreservesSourceModificationAndUndo(){
    QTemporaryDir temporary;QVERIFY(temporary.isValid());const auto path=temporary.filePath(QStringLiteral("presentation.p"));
    const QString source=QStringLiteral("real alpha = 1;\n% an unchanged source\ndisplay(alpha);\n");write(path,source.toUtf8());
    Document model;QString error;QVERIFY2(model.load(path,&error),qPrintable(error));const auto revision=model.revision();
    QVERIFY(!model.isModified());QVERIFY(!model.textDocument()->isUndoAvailable());
    EditorWidget editor;editor.setDocument(model.textDocument());
    // Attaching a source and deferred style/layout work are presentation only.
    QVERIFY(!model.isModified());editor.resize(440,260);editor.ensurePolished();editor.show();QApplication::processEvents();
    editor.resize(460,280);editor.setFontPointSize(13);editor.syntaxHighlighter()->rehighlight();QApplication::processEvents();
    QCOMPARE(model.text(),source);QCOMPARE(model.revision(),revision);QVERIFY(!model.isModified());QVERIFY(!model.textDocument()->isUndoAvailable());
    // A genuine edit must survive presentation work, and its undo must return
    // directly to the saved source without a hidden margin-format undo step.
    editor.moveCursor(QTextCursor::End);editor.insertPlainText(QStringLiteral("% edited\n"));QVERIFY(model.isModified());
    const auto editedRevision=model.revision();editor.hide();editor.setFontPointSize(12);editor.show();editor.syntaxHighlighter()->rehighlight();QApplication::processEvents();
    QVERIFY(model.isModified());QCOMPARE(model.revision(),editedRevision);QVERIFY(model.text().endsWith(QStringLiteral("% edited\n")));
    editor.undo();QCOMPARE(model.text(),source);QVERIFY(!model.isModified());QVERIFY(!model.textDocument()->isUndoAvailable());
}
void HelpDesktopTests::fontAndWheelZoomPreserveSource() {
    QTextDocument document;
    document.setDocumentLayout(new QPlainTextDocumentLayout(&document));
    document.setPlainText(QStringLiteral("real a = 21;"));
    document.setModified(false);
    EditorWidget editor;
    editor.setDocument(&document);
    auto chosen = editor.font();
    chosen.setPointSize(16);
    chosen.setBold(true);
    editor.setEditorFont(chosen);
    QCOMPARE(document.defaultFont().pointSize(), 16);
    QVERIFY(document.defaultFont().bold());
    auto wheel = [&](int angle, Qt::KeyboardModifiers modifiers) {
        QWheelEvent event(QPointF(5, 5), QPointF(5, 5), {}, QPoint(0, angle), Qt::NoButton,
                          modifiers, Qt::NoScrollPhase, false);
        QApplication::sendEvent(editor.viewport(), &event);
    };
    wheel(120, Qt::NoModifier);
    QCOMPARE(editor.font().pointSize(), 16);
    wheel(60, Qt::ControlModifier);
    QCOMPARE(editor.font().pointSize(), 16);
    wheel(60, Qt::ControlModifier);
    QCOMPARE(document.defaultFont().pointSize(), 17);
    wheel(-120, Qt::ControlModifier);
    QCOMPARE(document.defaultFont().pointSize(), 16);
    QCOMPARE(document.toPlainText(), QStringLiteral("real a = 21;"));
    QVERIFY(!document.isModified());
    QVERIFY(!document.isUndoAvailable());
}


void HelpDesktopTests::aboutStartsWithAuthorsAndKeepsLicencesTogether(){
    desktop::AboutDialog dialog;auto* tabs=dialog.findChild<QTabWidget*>(QStringLiteral("aboutTabs"));QVERIFY(tabs);QCOMPARE(tabs->tabText(0),QStringLiteral("Authors"));
    QCOMPARE(dialog.findChild<QLabel*>(QStringLiteral("aboutCopyright"))->text(),desktop::studioCopyrightText());QCOMPARE(desktop::studioCopyrightText(2026),QString::fromUtf8("© 2026 Alireza Poshtkohi and Susanne Pumplün"));
    auto* notice=dialog.findChild<QLabel*>(QStringLiteral("aboutQtNotice"));QVERIFY(notice);bool contained=false;for(int i=0;i<tabs->count();++i)if(tabs->tabText(i)==QStringLiteral("Licences"))contained=tabs->widget(i)->isAncestorOf(notice);QVERIFY(contained);
    auto* banner=dialog.findChild<QWidget*>(QStringLiteral("aboutBanner"));QVERIFY(banner);QVERIFY(banner->height()>=160);
}
void HelpDesktopTests::aboutUsesThinScrollbarsOnEveryTab(){
    desktop::AboutDialog dialog;
    auto* tabs=dialog.findChild<QTabWidget*>(QStringLiteral("aboutTabs"));
    auto* licence=dialog.findChild<QPlainTextEdit*>(QStringLiteral("aboutLicenseText"));
    QVERIFY(tabs && licence);
    dialog.show();
    for (int index=0;index<tabs->count();++index) {
        auto* page=tabs->widget(index);
        auto areas=page->findChildren<QAbstractScrollArea*>();
        if (auto* area=qobject_cast<QAbstractScrollArea*>(page)) areas.append(area);
        QVERIFY(!areas.isEmpty());
        for (auto* area:areas) {
            auto* vertical=area->verticalScrollBar();
            auto* horizontal=area->horizontalScrollBar();
            vertical->ensurePolished();
            horizontal->ensurePolished();
            QCOMPARE(vertical->sizeHint().width(),compactScrollBarExtent);
            QCOMPARE(horizontal->sizeHint().height(),compactScrollBarExtent);
            QCOMPARE(vertical->cursor().shape(),Qt::ArrowCursor);
            QCOMPARE(horizontal->cursor().shape(),Qt::ArrowCursor);
        }
        if (page->isAncestorOf(licence)) tabs->setCurrentIndex(index);
    }
    licence->setLineWrapMode(QPlainTextEdit::NoWrap);
    licence->setPlainText((QString(250,QLatin1Char('x'))+QLatin1Char('\n')).repeated(80));
    auto* vertical=licence->verticalScrollBar();
    auto* horizontal=licence->horizontalScrollBar();
    QTRY_VERIFY(vertical->isVisible() && vertical->maximum()>0);
    QTRY_VERIFY(horizontal->isVisible() && horizontal->maximum()>0);
    QCOMPARE(vertical->width(),compactScrollBarExtent);
    QCOMPARE(horizontal->height(),compactScrollBarExtent);
    vertical->setValue(vertical->maximum());
    horizontal->setValue(horizontal->maximum());
    QCOMPARE(vertical->value(),vertical->maximum());
    QCOMPARE(horizontal->value(),horizontal->maximum());
}

void HelpDesktopTests::aboutContactsAreReadableBlueMailLinks(){
    desktop::AboutDialog dialog;
    QCOMPARE(dialog.findChild<QLabel*>(QStringLiteral("aboutAuthor1Name"))->text(),QStringLiteral("Dr Alireza Poshtkohi"));
    QCOMPARE(dialog.findChild<QLabel*>(QStringLiteral("aboutAuthor2Name"))->text(),QString::fromUtf8("Dr Susanne Pumplün"));
    const std::array<std::pair<const char*,QString>,2> contacts{{
        {"aboutAuthor1Email",QStringLiteral("a.poshtkohi@herts.ac.uk")},
        {"aboutAuthor2Email",QStringLiteral("Susanne.Pumpluen@nottingham.ac.uk")}
    }};
    for(const auto& [name,address]:contacts){
        auto* label=dialog.findChild<QLabel*>(QString::fromLatin1(name));QVERIFY(label);QCOMPARE(label->textFormat(),Qt::RichText);
        QVERIFY(label->openExternalLinks());QVERIFY(label->textInteractionFlags().testFlag(Qt::LinksAccessibleByMouse));QVERIFY(label->textInteractionFlags().testFlag(Qt::LinksAccessibleByKeyboard));
        QTextDocument text;text.setHtml(label->text());QCOMPARE(text.toPlainText(),address);QTextCursor cursor(&text);cursor.setPosition(1);
        const auto format=cursor.charFormat();QVERIFY(format.isAnchor());QCOMPARE(format.anchorHref(),QStringLiteral("mailto:")+address);
        QCOMPARE(format.foreground().color(),QColor(QStringLiteral("#0067b8")));QVERIFY(format.fontUnderline());
    }
}
void HelpDesktopTests::aboutArtworkFitsNormalAndNarrowBannerAreas(){
    desktop::AboutDialog dialog;dialog.resize(720,555);dialog.show();QApplication::processEvents();
    auto* banner=dialog.findChild<QWidget*>(QStringLiteral("aboutBanner"));auto* artwork=dialog.findChild<QWidget*>(QStringLiteral("aboutAlgebraArtwork"));QVERIFY(banner&&artwork);QCOMPARE(banner->height(),170);
    for(const int width:{180,96,48}){
        // Exercise the real view's fitting transform at a normal artwork width
        // and two narrow allocations; the document/scientific engine is idle.
        artwork->setFixedWidth(width);QApplication::processEvents();QCOMPARE(artwork->width(),width);
        const auto available=artwork->property("artworkAvailableRect").toRectF();const auto bounds=artwork->property("artworkPaintBounds").toRectF();
        QVERIFY(!available.isEmpty());QVERIFY(!bounds.isEmpty());QVERIFY(QRectF(artwork->rect()).contains(available));QVERIFY(available.adjusted(-.01,-.01,.01,.01).contains(bounds));
        QVERIFY(banner->rect().contains(artwork->geometry()));const auto labels=artwork->property("artworkLabelBounds").toList();QCOMPARE(labels.size(),5);
        for(const auto& label:labels){QVERIFY(!label.toRectF().isEmpty());QVERIFY(available.adjusted(-.01,-.01,.01,.01).contains(label.toRectF()));}
    }
}
PENTA_OFFSCREEN_TEST_MAIN(HelpDesktopTests)
#include "help_desktop_tests.moc"
