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
#include "language/cad_names.hpp"
#include "language/multiphysics_names.hpp"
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
    void specialFunctionsToolboxAndCopilotContext();
    void statisticsToolboxAndCopilotContext();
    void interpolationToolboxAndCopilotContext();
    void signalProcessingToolboxAndCopilotContext();
    void geometryMeshingToolboxAndCopilotContext();
    void multiphysicsModellingToolboxAndCopilotContext();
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
void HelpDesktopTests::specialFunctionsToolboxAndCopilotContext(){
    installDocumentationReferences({});
    HelpDialog dialog;
    dialog.search(QStringLiteral("Special Functions Toolbox"));
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-special-functions"));
    dialog.search(QStringLiteral("besselj"));
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-command-besselj"));
    const auto reference=copilot_knowledge::reference(QStringLiteral("PENTA-command-besselj"));
    QVERIFY(reference.text.contains(QStringLiteral("besselj")));
    const auto natural=copilot_knowledge::retrieve(
        QStringLiteral("How do I evaluate a Bessel function on a quaternion?"),{},3,7000);
    QVERIFY(!natural.isEmpty());
    QCOMPARE(natural.front().id,QStringLiteral("PENTA-special-functions"));
    QVERIFY(std::any_of(natural.cbegin(),natural.cend(),[](const auto& entry){
        return entry.id==QStringLiteral("PENTA-special-functions-algebra");
    }));
    const auto exact=copilot_knowledge::retrieve(QStringLiteral("besselj"),{},2,5500);
    QCOMPARE(exact.size(),2);
    QCOMPARE(exact.last().id,QStringLiteral("PENTA-command-besselj"));
}
void HelpDesktopTests::statisticsToolboxAndCopilotContext(){
    installDocumentationReferences({});
    HelpDialog dialog;
    auto* tree=dialog.findChild<QTreeWidget*>(QStringLiteral("helpContentsTree"));
    auto* article=dialog.findChild<QTextBrowser*>(QStringLiteral("helpArticle"));
    QVERIFY(tree&&article);
    dialog.search(QStringLiteral("Statistics Toolbox"));
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-statistics"));
    QTreeWidgetItem* statistics=nullptr;
    for(QTreeWidgetItemIterator it(tree);*it;++it)
        if ((*it)->data(0,Qt::UserRole).toString()==QStringLiteral("PENTA-statistics"))
            statistics=*it;
    QVERIFY(statistics);
    const QStringList expectedTopics{
        QStringLiteral("PENTA-statistics-descriptive"),QStringLiteral("PENTA-statistics-distributions"),
        QStringLiteral("PENTA-statistics-bootstrap"),QStringLiteral("PENTA-statistics-inference"),
        QStringLiteral("PENTA-statistics-bayesian"),QStringLiteral("PENTA-statistics-sensitivity")};
    QCOMPARE(statistics->childCount(),static_cast<int>(expectedTopics.size()));
    for(int i=0;i<statistics->childCount();++i){
        const auto id=statistics->child(i)->data(0,Qt::UserRole).toString();
        QCOMPARE(id,expectedTopics.at(i));
        QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/")+id));
    }
    dialog.search(QStringLiteral("distpdf"));
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-command-distpdf"));
    const auto summary=copilot_knowledge::reference(QStringLiteral("PENTA-statistics"));
    QVERIFY(summary.text.contains(QStringLiteral("Hypothesis")) ||
            summary.text.contains(QStringLiteral("hypothesis-test")));
    QVERIFY(summary.text.contains(QStringLiteral("ANOVA")));
    const auto distribution=copilot_knowledge::reference(QStringLiteral("PENTA-command-distinv"));
    QVERIFY(distribution.text.contains(QStringLiteral("inverse cumulative"), Qt::CaseInsensitive));
    const auto bootstrap=copilot_knowledge::reference(QStringLiteral("PENTA-command-bootstrap"));
    QVERIFY(bootstrap.text.contains(QStringLiteral("stationary")));
    const auto natural=copilot_knowledge::retrieve(
        QStringLiteral("How can I use a moving block bootstrap?"),{},3,7000);
    QVERIFY(!natural.isEmpty());
    QCOMPARE(natural.front().id,QStringLiteral("PENTA-statistics"));
    QVERIFY(std::any_of(natural.cbegin(),natural.cend(),[](const auto& entry) {
        return entry.id==QStringLiteral("PENTA-statistics-bootstrap");
    }));
    QVERIFY(!copilot_knowledge::suggestedFollowups(
        QStringLiteral("How can I use a moving block bootstrap?"),natural).isEmpty());
    const auto exact=copilot_knowledge::retrieve(QStringLiteral("distpdf"),{},2,5500);
    QCOMPARE(exact.size(),2);
    QCOMPARE(exact.front().id,QStringLiteral("PENTA-statistics"));
    QCOMPARE(exact.last().id,QStringLiteral("PENTA-command-distpdf"));
    const auto scope=copilot_knowledge::retrieve(
        QStringLiteral("Does Studio support t-tests or ANOVA?"),{},2,5500);
    QVERIFY(!scope.isEmpty());
    QCOMPARE(scope.front().id,QStringLiteral("PENTA-statistics"));
    const auto contextual=copilot_knowledge::retrieve(QStringLiteral("Explain this line"),
        QStringLiteral("record samples=distrand(\"normal\",1,20,options(seed=42));"),2,5500);
    QCOMPARE(contextual.size(),2);
    QCOMPARE(contextual.front().id,QStringLiteral("PENTA-statistics"));
    QCOMPARE(contextual.last().id,QStringLiteral("PENTA-command-distrand"));
}

void HelpDesktopTests::interpolationToolboxAndCopilotContext(){
    installDocumentationReferences({});
    HelpDialog dialog;
    auto* tree=dialog.findChild<QTreeWidget*>(QStringLiteral("helpContentsTree"));
    auto* article=dialog.findChild<QTextBrowser*>(QStringLiteral("helpArticle"));
    QVERIFY(tree&&article);
    dialog.search(QStringLiteral("Interpolation Toolbox"));
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-interpolation"));
    QTreeWidgetItem* interpolation=nullptr;
    for(QTreeWidgetItemIterator it(tree);*it;++it)
        if((*it)->data(0,Qt::UserRole).toString()==QStringLiteral("PENTA-interpolation"))
            interpolation=*it;
    QVERIFY(interpolation);
    const QStringList expectedTopics{
        QStringLiteral("PENTA-interpolation-one-dimensional"),QStringLiteral("PENTA-interpolation-grids"),
        QStringLiteral("PENTA-interpolation-scattered"),QStringLiteral("PENTA-interpolation-algebra")};
    QCOMPARE(interpolation->childCount(),static_cast<int>(expectedTopics.size()));
    for(int i=0;i<interpolation->childCount();++i){
        const auto id=interpolation->child(i)->data(0,Qt::UserRole).toString();
        QCOMPARE(id,expectedTopics.at(i));
        QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/")+id));
    }
    for(const auto* command:{"interp1","interp2","interp3","interpnd","scatteredinterp","deval"}){
        dialog.search(QString::fromLatin1(command));
        QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-command-")+QString::fromLatin1(command));
    }
    const auto periodic=copilot_knowledge::retrieve(
        QStringLiteral("How can I use a periodic cubic spline?"),{},3,7000);
    QVERIFY(!periodic.isEmpty());
    QCOMPARE(periodic.front().id,QStringLiteral("PENTA-interpolation"));
    QVERIFY(std::any_of(periodic.cbegin(),periodic.cend(),[](const auto& entry) {
        return entry.id==QStringLiteral("PENTA-interpolation-one-dimensional");
    }));
    const auto algebra=copilot_knowledge::retrieve(
        QStringLiteral("How can I do algebra-valued interpolation?"),{},2,7000);
    QCOMPARE(algebra.size(),2);
    QCOMPARE(algebra.last().id,QStringLiteral("PENTA-interpolation-algebra"));
    QVERIFY(algebra.last().text.contains(QStringLiteral("nonunital")));
    const auto exact=copilot_knowledge::retrieve(QStringLiteral("interp2"),{},2,5500);
    QCOMPARE(exact.size(),2);
    QCOMPARE(exact.front().id,QStringLiteral("PENTA-interpolation"));
    QCOMPARE(exact.last().id,QStringLiteral("PENTA-command-interp2"));
    const auto contextual=copilot_knowledge::retrieve(QStringLiteral("Explain this line"),
        QStringLiteral("matrix y=scatteredinterp(sites,values,queries,\"rbf\");"),2,5500);
    QCOMPARE(contextual.size(),2);
    QCOMPARE(contextual.front().id,QStringLiteral("PENTA-interpolation"));
    QCOMPARE(contextual.last().id,QStringLiteral("PENTA-command-scatteredinterp"));
    QVERIFY(contextual.last().text.contains(QStringLiteral("smoothing")));
    QVERIFY(!copilot_knowledge::suggestedFollowups(QStringLiteral("interp2"),exact).isEmpty());
}

void HelpDesktopTests::geometryMeshingToolboxAndCopilotContext(){
    installDocumentationReferences({});
    HelpDialog dialog;
    auto* tree=dialog.findChild<QTreeWidget*>(QStringLiteral("helpContentsTree"));
    auto* article=dialog.findChild<QTextBrowser*>(QStringLiteral("helpArticle"));
    QVERIFY(tree&&article);
    const auto toolbox=QStringLiteral("PENTA-geometry-and-meshing");
    for(const auto* term:{"Geometry and Meshing Toolbox","OpenCASCADE","Gmsh","CAD","CAD gallery","Geometry examples"}){
        dialog.search(QString::fromLatin1(term));
        QCOMPARE(dialog.currentTopicId(),toolbox);
    }
    QTreeWidgetItem* root=nullptr;
    for(QTreeWidgetItemIterator it(tree);*it;++it)
        if((*it)->data(0,Qt::UserRole).toString()==toolbox) root=*it;
    QVERIFY(root);
    const QStringList topics{QStringLiteral("PENTA-cad-primitives"),QStringLiteral("PENTA-cad-operations"),
        QStringLiteral("PENTA-cad-profiles"),QStringLiteral("PENTA-cad-meshing"),
        QStringLiteral("PENTA-cad-fem"),QStringLiteral("PENTA-cad-exchange"),
        QStringLiteral("PENTA-cad-cells"),QStringLiteral("PENTA-cad-design"),
        QStringLiteral("PENTA-cad-applications")};
    QCOMPARE(root->childCount(),static_cast<int>(topics.size()));
    for(int i=0;i<root->childCount();++i){
        QCOMPARE(root->child(i)->data(0,Qt::UserRole).toString(),topics.at(i));
        QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/")+topics.at(i)));
    }
    for(const auto& command:language::cadCommands){
        const auto name=QString::fromLatin1(command.name.data(),static_cast<qsizetype>(command.name.size()));
        dialog.search(name);
        QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-command-")+name);
        QVERIFY(tree->currentItem()&&tree->currentItem()->parent());
        QCOMPARE(tree->currentItem()->parent()->text(0),QStringLiteral("Geometry and Meshing"));
    }
    const QStringList questions{
        QStringLiteral("How can I create a cylinder?"),QStringLiteral("Drill a hole in this part"),
        QStringLiteral("How can I extrude this face?"),QStringLiteral("Show a tetrahedral mesh"),
        QStringLiteral("How can I inspect boundary tags?"),QStringLiteral("How can I import a STEP file?")};
    for(int i=0;i<questions.size();++i){
        const auto result=copilot_knowledge::retrieve(questions.at(i),{},2,7500);
        QCOMPARE(result.size(),2);
        QCOMPARE(result.front().id,toolbox);
        QCOMPARE(result.last().id,topics.at(i));
    }
    const auto gallery=copilot_knowledge::retrieve(QStringLiteral("Show the geometry and meshing examples."),{},4,16000);
    QCOMPARE(gallery.size(),4);
    QCOMPARE(gallery.first().id,toolbox);
    QVERIFY(gallery.first().text.contains(QStringLiteral("Native Modules")));
    const std::array projects{
        std::pair{"branched-cell","PENTA-cad-cells"},std::pair{"neuron-with-dendrites","PENTA-cad-cells"},
        std::pair{"cell-with-organelles","PENTA-cad-cells"},std::pair{"vascular-bifurcation","PENTA-cad-cells"},
        std::pair{"mechanical-gear","PENTA-cad-design"},std::pair{"turbine-blade","PENTA-cad-design"},
        std::pair{"heat-sink","PENTA-cad-design"},std::pair{"helical-coil","PENTA-cad-design"},
        std::pair{"microfluidic-mixer","PENTA-cad-applications"},std::pair{"electromagnetic-cavity","PENTA-cad-applications"},
        std::pair{"porous-material","PENTA-cad-applications"},std::pair{"multilayer-spherical-domain","PENTA-cad-applications"}
    };
    for(const auto& [folder,topic]:projects){
        const auto project=QString::fromLatin1(folder);
        const auto id=QString::fromLatin1(topic);
        dialog.search(project);
        QCOMPARE(dialog.currentTopicId(),id);
        auto words=project;
        words.replace(QLatin1Char('-'),QLatin1Char(' '));
        const auto found=copilot_knowledge::retrieve(QStringLiteral("Show mesh quality for the ")+words,{},2,7500);
        QCOMPARE(found.size(),2);
        QCOMPARE(found.first().id,toolbox);
        QCOMPARE(found.last().id,id);
        const auto path=QStringLiteral("examples/geometry-and-meshing/%1/%1.p").arg(project);
        QVERIFY2(found.last().text.contains(path),folder);
        QVERIFY2(std::any_of(gallery.cbegin(),gallery.cend(),[&](const auto& ref){
            return ref.id==id&&ref.text.contains(path);
        }),folder);
    }
    dialog.openTopic(QStringLiteral("PENTA-cad-cells"));
    const auto cells=article->toPlainText();
    QVERIFY(cells.contains(QStringLiteral("cadfragment(cell_body,nucleus)")));
    QVERIFY(cells.contains(QStringLiteral("caddifference(cell_body,cutter)")));
    QVERIFY(cells.contains(QStringLiteral("clf();")));
    const auto exact=copilot_knowledge::retrieve(QStringLiteral("cadmesh"),{},2,6500);
    QCOMPARE(exact.size(),2);
    QCOMPARE(exact.last().id,QStringLiteral("PENTA-command-cadmesh"));
    QVERIFY(exact.last().text.contains(QStringLiteral("refine_box")));
    const auto context=copilot_knowledge::retrieve(QStringLiteral("Explain this line"),
        QStringLiteral("record part=caddifference(block,cutter);"),2,6500);
    QCOMPARE(context.size(),2);
    QCOMPARE(context.front().id,toolbox);
    QCOMPARE(context.last().id,QStringLiteral("PENTA-command-caddifference"));
    QVERIFY(copilot_knowledge::suggestedFollowups(QStringLiteral("cadmesh"),exact).first()
            .contains(QStringLiteral("plate")));
    // A solver time step by itself should never be confused with CAD exchange.
    const auto ode=copilot_knowledge::retrieve(QStringLiteral("How do I choose a time step for an ODE?"),{},2,6500);
    QVERIFY(std::none_of(ode.cbegin(),ode.cend(),[&](const auto& entry){return entry.id==toolbox;}));
}

void HelpDesktopTests::multiphysicsModellingToolboxAndCopilotContext(){
    installDocumentationReferences({});
    HelpDialog dialog;
    auto* tree=dialog.findChild<QTreeWidget*>(QStringLiteral("helpContentsTree"));
    auto* article=dialog.findChild<QTextBrowser*>(QStringLiteral("helpArticle"));
    QVERIFY(tree&&article);
    const auto toolbox=QStringLiteral("PENTA-multiphysics-modelling");
    const auto title=QStringLiteral("Multiphysics Modelling");
    for(const auto* term:{"Multiphysics Modelling","multiphysics modeling toolbox",
                         "Multiphysics","Multiphysics examples"}){
        dialog.search(QString::fromLatin1(term));
        QCOMPARE(dialog.currentTopicId(),toolbox);
    }
    auto* root=tree->currentItem();
    QVERIFY(root&&root->parent());
    QCOMPARE(root->text(0),title);
    QCOMPARE(root->parent()->text(0),QStringLiteral("Toolboxes"));
    const auto home=article->toHtml();
    const std::array prompts{
        std::pair{"PENTA-mp-components","Can I create named selections from a cadmesh?"},
        std::pair{"PENTA-mp-materials","How do I set SI units for a multiphysics model?"},
        std::pair{"PENTA-mp-heat","Solve stationary heat conduction on a planar mesh."},
        std::pair{"PENTA-mp-electric","Show electrical potential in a conducting block."},
        std::pair{"PENTA-mp-results","How do I plot the temperature and check the flux balance?"},
        std::pair{"PENTA-mp-slab","How does thermal contact affect a multilayer slab?"},
        std::pair{"PENTA-mp-equations","How do I define nonlinear diffusion with mpequation?"},
        std::pair{"PENTA-mp-reactions","Check two fields in coupled reaction-diffusion."},
        std::pair{"PENTA-mp-joule","How do I transfer spatial Joule heating?"},
        std::pair{"PENTA-mp-feedback","Can I solve electrothermal feedback with temperature-dependent conductivity?"},
        std::pair{"PENTA-mp-transient-heat","How do I set the heat capacity for transient heat conduction?"},
        std::pair{"PENTA-mp-transient-reaction","How do I check a transient reaction with BDF2?"},
        std::pair{"PENTA-mp-exchange","How can I check mass conservation during membrane exchange?"},
        std::pair{"PENTA-mp-surface","How can I model tangential diffusion on a boundary field?"},
        std::pair{"PENTA-mp-domains","Can I restrict a field to one subdomain?"},
        std::pair{"PENTA-mp-transfers","How can I check two-sided transfer across an internal joint?"},
        std::pair{"PENTA-mp-internal","How can I model an internal membrane with storage?"},
        std::pair{"PENTA-mp-kinetics","How do I couple a distributed ODE and a local algebraic constraint?"},
        std::pair{"PENTA-mp-loads","How do I specify a time-dependent boundary condition?"},
        std::pair{"PENTA-mp-probes","How do I compare interface traces and field averages?"},
        std::pair{"PENTA-mp-physics","Which physics interfaces can I set up with mpphysics?"},
        std::pair{"PENTA-mp-capacitor","What does electrostatics return for a plate capacitor?"},
        std::pair{"PENTA-mp-contact-power","How much Joule power comes from resistive contacts?"},
        std::pair{"PENTA-mp-species","How can I balance diluted species transport against electric drift?"},
        std::pair{"PENTA-mp-chemistry","How can I write a stoichiometric reaction with mpreaction?"},
        std::pair{"PENTA-mp-gating","How do I build a voltage-gated membrane?"},
        std::pair{"PENTA-mp-forms","Which sign does the flux use in a coefficient form PDE?"},
        std::pair{"PENTA-mp-algebra","How can a quaternion cross an internal interface?"},
        std::pair{"PENTA-mp-adaptive","How do I set output times for adaptive BDF with mpstudy?"},
        std::pair{"PENTA-mp-initialisation","How can I initialise algebraic fields in an electrothermal study?"},
        std::pair{"PENTA-mp-events","How can I use mpevent to switch off a heater at a temperature threshold?"},
        std::pair{"PENTA-mp-diagnostics","How do I plot the accepted time steps with mpplot?"},
        std::pair{"PENTA-mp-sequence","How do I start a transient study from equilibrium?"},
        std::pair{"PENTA-mp-sweep","Can I use mpsweep to compare conductivity values with continuation?"},
        std::pair{"PENTA-mp-restart","How do I resume a saved multiphysics study with mpresume?"},
        std::pair{"PENTA-mp-spatial","How do I check mesh convergence with mpconvergence?"},
        std::pair{"PENTA-mp-refinement","How does mark_fraction affect adaptive mesh refinement?"},
        std::pair{"PENTA-mp-indicators","How do I choose indicator_fields for Joule heating?"},
        std::pair{"PENTA-mp-replay","How do I check mesh convergence for a transient study?"},
        std::pair{"PENTA-mp-orders","How can I run a quadratic heat transfer simulation using mpstudy?"},
        std::pair{"PENTA-mp-curved","How does geometry_order affect a curved cylinder?"},
        std::pair{"PENTA-mp-mixed","How do I assign mixed orders to species in mpstudy?"},
        std::pair{"PENTA-mp-quadrature","How do I select quadrature for a multiphysics study?"},
        std::pair{"PENTA-mp-remesh","How do I use adapt_times to refine during a transient study?"},
        std::pair{"PENTA-mp-hp","How does hp refinement choose between h and p?"},
        std::pair{"PENTA-mp-goal","How do I request a goal-oriented error estimate for the mean?"},
        std::pair{"PENTA-mp-solid","How do I solve a cantilever beam in plane stress?"},
        std::pair{"PENTA-mp-solid-loads","How do I check the support reaction with mpforce?"},
        std::pair{"PENTA-mp-solid-materials","How do I specify orthotropic elastic constants?"},
        std::pair{"PENTA-mp-solid-mixed","How do I avoid volumetric locking in a nearly incompressible solid?"},
        std::pair{"PENTA-mp-solid-thermal","How do I connect Joule heating to thermal expansion?"},
        std::pair{"PENTA-mp-solid-swelling","How does chemical swelling change displacement?"},
        std::pair{"PENTA-mp-hyperelastic","How do I solve Neo-Hookean compression with load_steps?"},
        std::pair{"PENTA-mp-energy","How do I define a strain energy with mpenergy?"},
        std::pair{"PENTA-mp-solid-results","How do I inspect von Mises stress in a slice?"},
        std::pair{"PENTA-mp-solid-movie","How can I animate a deformation in a solid?"},
        std::pair{"PENTA-mp-flow","How do I solve Stokes flow in a narrow channel?"},
        std::pair{"PENTA-mp-flow-bc","How do I specify a velocity inlet and no-slip walls?"},
        std::pair{"PENTA-mp-flow-materials","How do I specify a non-Newtonian viscosity?"},
        std::pair{"PENTA-mp-flow-laminar","How do I initialise a Navier–Stokes cavity study?"},
        std::pair{"PENTA-mp-flow-force","How do I measure drag and lift on a cylinder?"},
        std::pair{"PENTA-mp-flow-time","How do I view transient flow with mpframe?"},
        std::pair{"PENTA-mp-flow-paths","How do I draw streamlines with mpstreamline?"},
        std::pair{"PENTA-mp-flow-transport","How do I connect a tracer to fluid_transport?"},
        std::pair{"PENTA-mp-flow-heat","How do I set buoyancy for natural convection?"},
        std::pair{"PENTA-mp-flow-solid","How do I transfer fluid_load to an elastic strip?"},
        std::pair{"PENTA-mp-moving-mesh","How do I use mpmotion to check geometric conservation?"},
        std::pair{"PENTA-mp-moving-transport","How do I use mpmovingtransport on a growing cell?"},
        std::pair{"PENTA-mp-dynamics","How do I compute viscoelastic relaxation with mpdynamics?"},
        std::pair{"PENTA-mp-vibration","How do I find membrane frequencies with modal analysis?"},
        std::pair{"PENTA-mp-ale","How do I set moving_wall on an oscillating cylinder?"},
        std::pair{"PENTA-mp-fsi","How do I use mpfsi for two-way fluid structure interaction?"},
        std::pair{"PENTA-mp-benchmark","How do I reproduce the Turek–Hron FSI1 benchmark?"},
        std::pair{"PENTA-mp-motion-results","How do I animate a moving mesh and plot interface work?"},
        std::pair{"PENTA-mp-weak","How do I specify a weak PDE with mpweak?"},
        std::pair{"PENTA-mp-global","How do I impose a global mean constraint?"},
        std::pair{"PENTA-mp-weak-surface","How can I couple bulk and surface weak forms?"},
        std::pair{"PENTA-mp-weak-dae","How do I model a membrane DAE?"},
        std::pair{"PENTA-mp-weak-links","How do I use mplink on nonmatching meshes?"},
        std::pair{"PENTA-mp-weak-materials","How do I use tabulated conductivity with mplaw?"},
        std::pair{"PENTA-mp-weak-solvers","How can I use matrix-free Newton with mpweaksolve?"},
        std::pair{"PENTA-mp-weak-continuation","How can I use load continuation in a weak study?"},
        std::pair{"PENTA-mp-weak-product","Can mpweakproduct preserve quaternion multiplication order?"},
        std::pair{"PENTA-mp-weak-verify","How do I estimate convergence order with mporder?"},
        std::pair{"PENTA-mp-builder","Where do I start with Model Builder?"},
        std::pair{"PENTA-mp-builder-geometry","How do I use the live geometry viewport before meshing?"},
        std::pair{"PENTA-mp-builder-gizmo","How do I move and snap a body with the 3D gizmo?"},
        std::pair{"PENTA-mp-builder-file","How do I reopen a .pmp file with saved results?"},
        std::pair{"PENTA-mp-builder-mesh","How do I pick a boundary in Model Builder?"},
        std::pair{"PENTA-mp-builder-physics","How can I assign materials in Model Builder?"},
        std::pair{"PENTA-mp-builder-source","Can I edit Model Builder source?"},
        std::pair{"PENTA-mp-builder-results","How do I compare two Model Builder results?"},
        std::pair{"PENTA-mp-ions","How do I compute a Nernst potential with mpions?"},
        std::pair{"PENTA-mp-pnp","How do I resolve a 3D Poisson–Nernst–Planck double layer?"},
        std::pair{"PENTA-mp-patches","How do I integrate membrane capacitance in mpmembrane?"},
        std::pair{"PENTA-mp-channels","Show a Hodgkin-Huxley spike and a Markov channel."},
        std::pair{"PENTA-mp-compartments","How can I model nuclear calcium exchange?"},
        std::pair{"PENTA-mp-cell-electric","How do I simulate a branched cell with extracellular electrodiffusion?"},
        std::pair{"PENTA-mp-cell-swelling","How do I model osmotic swelling of a cell?"},
        std::pair{"PENTA-mp-cell-host","How do I supply custom channel kinetics in a C++ host?"}
    };
    QCOMPARE(root->childCount(),static_cast<int>(prompts.size()));
    const QRegularExpression example(QStringLiteral("(?s)```p\\n(.*?)```"));
    int snippets=0;
    for(int i=0;i<root->childCount();++i){
        const auto& [lesson,question]=prompts.at(i);
        const auto id=QString::fromLatin1(lesson);
        QCOMPARE(root->child(i)->data(0,Qt::UserRole).toString(),id);
        QVERIFY(home.contains(QStringLiteral("penta-help://topic/")+id));
        const auto refs=copilot_knowledge::retrieve(QString::fromUtf8(question),{},2,7500);
        QCOMPARE(refs.size(),2);
        QCOMPARE(refs.first().id,toolbox);
        QCOMPARE(refs.last().id,id);
        auto matches=example.globalMatch(refs.last().text);
        while(matches.hasNext()){
            const auto code=matches.next().captured(1).toStdString();
            QVERIFY2(language::analyse(code).ok(),lesson);
            ++snippets;
        }
    }
    QCOMPARE(snippets,100);
    dialog.openTopic(QStringLiteral("PENTA-mp-builder"));
    QVERIFY(article->toPlainText().contains(QStringLiteral("Show Transformation History")));
    QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-builder-gizmo")));
    dialog.openTopic(QStringLiteral("PENTA-mp-builder-gizmo"));
    const auto bodyGuide=article->toPlainText();
    for(const auto* term:{"Dimensions","Position","Rotation","Scale","torus","3.75",
                          "Show Transformation History","degrees","radians","whole grouped object"})
        QVERIFY2(bodyGuide.contains(QString::fromLatin1(term)),term);
    for(const auto* question:{"Where is Show Transformation History?",
                              "How do I edit a torus in the compact geometry tree?",
                              "What does Position mean in Model Builder?",
                              "How do I delete one operation in the model tree?"}){
        const auto refs=copilot_knowledge::retrieve(QString::fromLatin1(question),{},2,7500);
        QCOMPARE(refs.size(),2);
        QCOMPARE(refs.first().id,toolbox);
        QCOMPARE(refs.last().id,QStringLiteral("PENTA-mp-builder-gizmo"));
        QVERIFY(refs.last().text.contains(QStringLiteral("Show Transformation History")));
        QVERIFY(refs.last().text.contains(QStringLiteral("cadrotate")));
        QVERIFY(refs.last().text.contains(QStringLiteral("whole grouped object")));
    }
    for(const auto& [project,id]:std::array{
        std::pair{"ion-equilibrium","PENTA-mp-ions"},
        std::pair{"ion-membrane-diffusion","PENTA-mp-ions"},
        std::pair{"ion-double-layer","PENTA-mp-pnp"},
        std::pair{"ion-electroosmosis","PENTA-mp-pnp"},
        std::pair{"membrane-passive","PENTA-mp-patches"},
        std::pair{"membrane-voltage-clamp","PENTA-mp-patches"},
        std::pair{"membrane-action-potential","PENTA-mp-channels"},
        std::pair{"membrane-markov","PENTA-mp-channels"},
        std::pair{"cell-nuclear-calcium","PENTA-mp-compartments"},
        std::pair{"cell-branched-kinetics","PENTA-mp-cell-electric"},
        std::pair{"cell-electrodiffusion","PENTA-mp-cell-electric"},
        std::pair{"cell-osmotic-swelling","PENTA-mp-cell-swelling"},
        std::pair{"builder-move","PENTA-mp-builder-gizmo"},
        std::pair{"builder-rotate","PENTA-mp-builder-gizmo"},
        std::pair{"builder-scale","PENTA-mp-builder-gizmo"},
        std::pair{"builder-sphere","PENTA-mp-builder-geometry"},
        std::pair{"builder-window","PENTA-mp-builder-geometry"},
        std::pair{"builder-assembly","PENTA-mp-builder-geometry"},
        std::pair{"builder-perforated-plate","PENTA-mp-builder-mesh"},
        std::pair{"builder-weak-equation","PENTA-mp-builder-source"},
        std::pair{"builder-joule-heating","PENTA-mp-builder-physics"},
        std::pair{"builder-pulse","PENTA-mp-builder-results"}}){
        const auto refs=copilot_knowledge::retrieve(QString::fromLatin1(project),{},2,7500);
        QCOMPARE(refs.size(),2);
        QCOMPARE(refs.last().id,QString::fromLatin1(id));
        QVERIFY(refs.last().text.contains(QString::fromLatin1(project)+QStringLiteral(".p")));
    }

    for(const auto& command:language::multiphysicsCommands){
        const auto name=QString::fromLatin1(command.name.data(),static_cast<qsizetype>(command.name.size()));
        dialog.search(name);
        const auto commandId=QStringLiteral("PENTA-command-")+name;
        QCOMPARE(dialog.currentTopicId(),commandId);
        QVERIFY(tree->currentItem()&&tree->currentItem()->parent());
        QCOMPARE(tree->currentItem()->parent()->text(0),title);
        QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/")+toolbox));
        if(name==QStringLiteral("mpmodel")){
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-builder")));
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-builder-source")));
        }
        if(name==QStringLiteral("mpphysics")){
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-physics")));
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-forms")));
        }
        if(name==QStringLiteral("mpstudy")){
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-adaptive")));
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-initialisation")));
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-sequence")));
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-orders")));
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-mixed")));
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-quadrature")));
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-remesh")));
        }
        if(name==QStringLiteral("mpplot"))
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-diagnostics")));
        if(name==QStringLiteral("mpstudy")||name==QStringLiteral("mpsolve")||name==QStringLiteral("mpplot"))
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-refinement")));
        if(name==QStringLiteral("mpconvergence")){
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-spatial")));
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-indicators")));
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-replay")));
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-hp")));
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-goal")));
        }
        if(name==QStringLiteral("mpevent"))
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-events")));
        if(name==QStringLiteral("mpsweep"))
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-sweep")));
        if(name==QStringLiteral("mpsave")||name==QStringLiteral("mpload")||name==QStringLiteral("mpresume"))
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-restart")));
        if(name==QStringLiteral("mpreaction"))
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-chemistry")));
        if(name==QStringLiteral("mpcouple"))
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-contact-power")));
        if(name==QStringLiteral("mptransfer")){
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-algebra")));
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-transfers")));
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-internal")));
        }
        if(name==QStringLiteral("mpenergy"))
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-energy")));
        if(name==QStringLiteral("mpcoupling")) {
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-solid-thermal")));
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-solid-swelling")));
        }
        if(name==QStringLiteral("mpforce"))
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-solid-loads")));
        if(name==QStringLiteral("mpslice"))
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-solid-results")));
        if(name==QStringLiteral("mpkinetics"))
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-kinetics")));
        if(name==QStringLiteral("mpprobe") || name==QStringLiteral("mpjump"))
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-probes")));
        if(name==QStringLiteral("mpexchange")){
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-exchange")));
            QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/PENTA-mp-surface")));
        }
        const auto refs=copilot_knowledge::retrieve(name,{},2,5000);
        QCOMPARE(refs.size(),2);
        QCOMPARE(refs.first().id,toolbox);
        QCOMPARE(refs.last().id,commandId);
    }
    const auto context=copilot_knowledge::retrieve(QStringLiteral("Explain this line"),
        QStringLiteral("record grid=cadmesh(part,0.5); m=mpcomponent(m,\"part\",grid);"),2,5000);
    QCOMPARE(context.size(),2);
    QCOMPARE(context.front().id,toolbox);
    QCOMPARE(context.last().id,QStringLiteral("PENTA-command-mpcomponent"));
    const auto local=copilot_knowledge::retrieve(QStringLiteral("Explain this line"),
        QStringLiteral("m=mpcouple(m,\"joule_heating\",\"V\",\"T\");"),3,8000);
    QCOMPARE(local.size(),3);
    QCOMPARE(local.at(1).id,QStringLiteral("PENTA-command-mpcouple"));
    QCOMPARE(local.last().id,QStringLiteral("PENTA-mp-joule"));
    QVERIFY(local.last().text.contains(QStringLiteral("temp.integral")));
    const auto fields=copilot_knowledge::retrieve(QStringLiteral("How do I use mpresult?"),{},2,7500);
    QCOMPARE(fields.size(),2);
    QCOMPARE(fields.last().id,QStringLiteral("PENTA-mp-results"));
    QVERIFY(fields.last().text.contains(QStringLiteral("mpresult(sol,\"T\")")));
    const auto feedback=copilot_knowledge::retrieve(QStringLiteral("Compare segregated and fully coupled studies."),{},2,7500);
    QCOMPARE(feedback.size(),2);
    QCOMPARE(feedback.last().id,QStringLiteral("PENTA-mp-feedback"));
    QVERIFY(feedback.last().text.contains(QStringLiteral("temperature_feedback")));
    QVERIFY(feedback.last().text.contains(QStringLiteral("absolute_tolerance")));
    const auto timeContext=copilot_knowledge::retrieve(QStringLiteral("Explain this line"),
        QStringLiteral("record st=mpstudy(m,\"u\",options(type=\"transient\",end_time=1,step=0.05,method=\"bdf2\"));"),3,8000);
    QCOMPARE(timeContext.size(),3);
    QCOMPARE(timeContext.at(1).id,QStringLiteral("PENTA-command-mpstudy"));
    QCOMPARE(timeContext.last().id,QStringLiteral("PENTA-mp-transient-reaction"));
    QVERIFY(timeContext.last().text.contains(QStringLiteral("sol.samples")));
    const auto exchange=copilot_knowledge::retrieve(QStringLiteral("Explain this line"),
        QStringLiteral("m=mpexchange(m,\"u\",\"s\",\"0.4*u-0.1*s\",\"mol/(m^2*s)\");"),3,8500);
    QCOMPARE(exchange.size(),3);
    QCOMPARE(exchange.at(1).id,QStringLiteral("PENTA-command-mpexchange"));
    QCOMPARE(exchange.last().id,QStringLiteral("PENTA-mp-exchange"));
    QVERIFY(exchange.last().text.contains(QStringLiteral("bulk.exchange+wall.exchange")));
    const auto saved=copilot_knowledge::retrieve(QStringLiteral("Which saved frame can I show in mpplot?"),{},2,7500);
    QCOMPARE(saved.size(),2);
    QCOMPARE(saved.last().id,QStringLiteral("PENTA-mp-transient-reaction"));
    const auto dissipation=copilot_knowledge::retrieve(QStringLiteral("Joule heating"),{},2,7500);
    QCOMPARE(dissipation.size(),2);
    QCOMPARE(dissipation.last().id,QStringLiteral("PENTA-mp-joule"));
    const auto transfer=copilot_knowledge::retrieve(QStringLiteral("Show Joule heating in a strip."),{},2,7500);
    QCOMPARE(transfer.size(),2);
    QCOMPARE(transfer.back().id,QStringLiteral("PENTA-mp-electric"));
    QVERIFY(transfer.back().text.contains(QStringLiteral("heat_source")));
    const auto cpp=copilot_knowledge::retrieve(QStringLiteral("Can a C++ host link penta::mp_fem?"),{},1,3500);
    QCOMPARE(cpp.size(),1);
    QCOMPARE(cpp.first().id,toolbox);
    QVERIFY(cpp.first().text.contains(QStringLiteral("zero-based")));
    // Use the same context budget as AssistantController and check every topic.
    const auto gallery=copilot_knowledge::retrieve(QStringLiteral("Show multiphysics examples."),{},4,18000);
    QCOMPARE(gallery.size(),4);
    QCOMPARE(gallery.first().id,toolbox);
    const QDir examples(QStringLiteral(PENTA_SOURCE_DIR "/examples/multiphysics"));
    const auto folders=QDir::Dirs|QDir::NoDotAndDotDot|QDir::NoSymLinks;
    int projectCount=0;
    for(const auto& topic:examples.entryList(folders)){
        const QDir group(examples.filePath(topic));
        QVERIFY2(group.exists(QStringLiteral("README.md")),qPrintable(topic));
        for(const auto& name:group.entryList(folders)){
            const auto path=QStringLiteral("examples/multiphysics/%1/%2/%2.p").arg(topic,name);
            QVERIFY2(group.exists(name+QStringLiteral("/project.pprj")),qPrintable(path));
            QVERIFY2(gallery.first().text.contains(path),qPrintable(path));
            ++projectCount;
        }
    }
    QCOMPARE(projectCount,138);
    QVERIFY(copilot_knowledge::suggestedFollowups(QStringLiteral("mpstudy"),gallery).first()
        .contains(QStringLiteral("slab")));
    // The multiprecision commands share the mp prefix but belong to other toolboxes.
    const auto odeStep=copilot_knowledge::retrieve(QStringLiteral("How do I choose a BDF2 time step for an ODE?"),{},2,5000);
    QCOMPARE(odeStep.size(),2);
    QCOMPARE(odeStep.last().id,QStringLiteral("PENTA-ode-methods"));
    const auto host=copilot_knowledge::retrieve(QStringLiteral("Link penta::mp_transient in C++"),{},1,3500);
    QCOMPARE(host.size(),1);
    QCOMPARE(host.front().id,toolbox);
    QVERIFY(host.front().text.contains(QStringLiteral("penta::mp_transient")));
    const auto nativeHost=copilot_knowledge::retrieve(QStringLiteral("Can a C++ host link penta::mp_interface?"),{},1,3500);
    QCOMPARE(nativeHost.size(),1);
    QCOMPARE(nativeHost.front().id,toolbox);
    QVERIFY(nativeHost.front().text.contains(QStringLiteral("penta::mp::solveDomains")));
    for(const auto* library:{"penta::mp_physics","penta::mp_assembly","penta::mp_time","penta::mp_events",
                             "penta::mp_idas","penta::mp_studies","penta::mp_checkpoint",
                             "penta::mp_refinement","penta::mp_transfer","penta::mp_estimation","penta::mp_convergence",
                             "penta::mp_basis","penta::mp_spaces","penta::mp_quadrature","penta::mp_geometry",
                             "penta::mp_projection","penta::mp_sampling","penta::mp_adaptation","penta::mp_goal",
                             "penta::mp_tensor","penta::mp_stress","penta::mp_hyperelasticity",
                             "penta::mp_thermomechanics","penta::mp_constitutive","penta::mp_mechanical_bc",
                             "penta::mp_block_solver","penta::mp_incompressibility","penta::mp_elasticity",
                             "penta::mp_deformation","penta::mp_field_sampling","penta::mp_flow_bc",
                             "penta::mp_flow","penta::mp_flow_transport","penta::mp_flow_coupled",
                             "penta::mp_flow_time","penta::mp_fluid_structure","penta::mp_streamlines",
                             "penta::mp_moving_mesh","penta::mp_moving_transport","penta::mp_dynamics","penta::mp_ale_flow","penta::mp_fsi","penta::mp_motion_view",
                             "penta::mp_nonlinear","penta::mp_weak","penta::mp_coupling_map","penta::mp_material_laws","penta::mp_weak_study","penta::mp_verification",
                             "penta::mp_builder","penta::mp_builder_catalog","penta::mp_scene","penta::mp_builder_study","penta::mp_preview",
                             "penta::mp_resolved_ions","penta::mp_electrodiffusion","penta::mp_membrane","penta::mp_cell_domain","penta::mp_cell_motion","penta::mp_cellular"}){
        const auto reference=copilot_knowledge::retrieve(QString::fromLatin1(library),{},1,3500);
        QCOMPARE(reference.size(),1);
        QCOMPARE(reference.front().id,toolbox);
        QVERIFY(reference.front().text.contains(QString::fromLatin1(library)));
    }
    const auto expectLesson=[&](const QString& line,const QString& command,const QString& lesson){
        const auto matches=copilot_knowledge::retrieve(QStringLiteral("Explain this line"),line,3,8500);
        QCOMPARE(matches.size(),3);
        QCOMPARE(matches.first().id,toolbox);
        QCOMPARE(matches.at(1).id,QStringLiteral("PENTA-command-")+command);
        QCOMPARE(matches.last().id,QStringLiteral("PENTA-mp-")+lesson);
        QVERIFY(matches.last().text.contains(QStringLiteral("```p")));
        QVERIFY(!matches.last().text.contains(QStringLiteral("[Reference excerpt]")));
    };
    dialog.search(QStringLiteral("cell-branched-kinetics"));
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-mp-cell-electric"));
    expectLesson(QStringLiteral(R"p(record sol=mpions(grid,"pnp");)p"),QStringLiteral("mpions"),QStringLiteral("pnp"));
    expectLesson(QStringLiteral(R"p(record sol=mpmembrane(grid,"markov");)p"),QStringLiteral("mpmembrane"),QStringLiteral("channels"));
    expectLesson(QStringLiteral(R"p(record sol=mpcell(grid,"swelling");)p"),QStringLiteral("mpcell"),QStringLiteral("cell-swelling"));
    expectLesson(QStringLiteral(R"p(record sol=mpcell(grid,"coupled");)p"),QStringLiteral("mpcell"),QStringLiteral("cell-electric"));
    expectLesson(QStringLiteral(R"p(record sol=mpweaksolve(m,options(method="newton_krylov"));)p"),
                 QStringLiteral("mpweaksolve"),QStringLiteral("weak-solvers"));
    expectLesson(QStringLiteral(R"p(m=mplink(m,"hot","cold",options(rate=2));)p"),
                 QStringLiteral("mplink"),QStringLiteral("weak-links"));
    expectLesson(QStringLiteral(R"p(m=mpphysics(m,"laminar_flow","flow");)p"),
                 QStringLiteral("mpphysics"),QStringLiteral("flow-laminar"));
    expectLesson(QStringLiteral(R"p(m=mpcoupling(m,"fluid_load","flow","u",options(solution=sol,from_boundary="lower",to_boundary="top"));)p"),
                 QStringLiteral("mpcoupling"),QStringLiteral("flow-solid"));
    expectLesson(QStringLiteral(R"p(record sol=mpfsi(water,wall,options(fluid_boundary="seal",solid_boundary="seal"));)p"),
                 QStringLiteral("mpfsi"),QStringLiteral("fsi"));
    expectLesson(QStringLiteral(R"p(record sol=mpfsibenchmark("FSI1");)p"),
                 QStringLiteral("mpfsibenchmark"),QStringLiteral("benchmark"));
    expectLesson(QStringLiteral(R"p(real rate=mpflowrate(sol,"outlet");)p"),
                 QStringLiteral("mpflowrate"),QStringLiteral("flow-force"));
    expectLesson(QStringLiteral("record final=mpframe(sol,5);"),
                 QStringLiteral("mpframe"),QStringLiteral("flow-time"));
    expectLesson(QStringLiteral("record paths=mpstreamline(sol,[0.2,0.3]);"),
                 QStringLiteral("mpstreamline"),QStringLiteral("flow-paths"));
    expectLesson(QStringLiteral("record paths=mppathline(sol,[0.2,0.3]);"),
                 QStringLiteral("mppathline"),QStringLiteral("flow-paths"));
    expectLesson(QStringLiteral(R"p(m=mpphysics(m,"solid_mechanics","u",options(mode="plane_stress"));)p"),
                 QStringLiteral("mpphysics"),QStringLiteral("solid"));
    expectLesson(QStringLiteral(R"p(m=mpphysics(m,"solid_mechanics","u",options(formulation="mixed"));)p"),
                 QStringLiteral("mpphysics"),QStringLiteral("solid-mixed"));
    expectLesson(QStringLiteral(R"p(m=mpphysics(m,"solid_mechanics","u",options(material_model="neo_hookean"));)p"),
                 QStringLiteral("mpphysics"),QStringLiteral("hyperelastic"));
    expectLesson(QStringLiteral(R"p(m=mpenergy(m,"u","mu/2*(I1bar-3)+K/2*(J-1)^2");)p"),
                 QStringLiteral("mpenergy"),QStringLiteral("energy"));
    expectLesson(QStringLiteral(R"p(m=mpcoupling(m,"chemical_swelling","c","u",options(beta=0.1,reference_concentration=2));)p"),
                 QStringLiteral("mpcoupling"),QStringLiteral("solid-swelling"));
    expectLesson(QStringLiteral(R"p(m=mpcoupling(m,"thermal_expansion","T","u",options(alpha=1e-5,reference_temperature=300));)p"),
                 QStringLiteral("mpcoupling"),QStringLiteral("solid-thermal"));
    expectLesson(QStringLiteral(R"p(matrix f=mpforce(sol,"clamp");)p"),
                 QStringLiteral("mpforce"),QStringLiteral("solid-loads"));
    expectLesson(QStringLiteral(R"p(mpslice(sol,options(quantity="stress_xx",plane="xy",position=0.5));)p"),
                 QStringLiteral("mpslice"),QStringLiteral("solid-results"));
    expectLesson(QStringLiteral(R"p(m=mpphysics(m,"electrostatics","V",options(permittivity=4e-11));)p"),
                 QStringLiteral("mpphysics"),QStringLiteral("capacitor"));
    expectLesson(QStringLiteral(R"p(m=mpphysics(m,"general_form_pde","u",options(diffusion=2,source_unit="1/s"));)p"),
                 QStringLiteral("mpphysics"),QStringLiteral("forms"));
    expectLesson(QStringLiteral(R"p(m=mpreaction(m,"A,B",[-1,1],"0.4*A","mol/(m^3*s)");)p"),
                 QStringLiteral("mpreaction"),QStringLiteral("chemistry"));
    expectLesson(QStringLiteral(R"p(m=mptransfer(m,"joint","q","r","q_1-r_1","m/s",options(coordinate=1));)p"),
                 QStringLiteral("mptransfer"),QStringLiteral("algebra"));
    expectLesson(QStringLiteral(R"p(m=mptransfer(m,"joint","Ta","Tb","Ta-Tb","W/m^2");)p"),
                 QStringLiteral("mptransfer"),QStringLiteral("transfers"));
    expectLesson(QStringLiteral(R"p(m=mpfield(m,"s","equation",options(location="interface",selection="joint"));)p"),
                 QStringLiteral("mpfield"),QStringLiteral("internal"));
    expectLesson(QStringLiteral(R"p(m=mpfield(m,"T","heat",options(selection="body"));)p"),
                 QStringLiteral("mpfield"),QStringLiteral("domains"));
    expectLesson(QStringLiteral(R"p(m=mpkinetics(m,"a","a-g*g",options(algebraic=1));)p"),
                 QStringLiteral("mpkinetics"),QStringLiteral("kinetics"));
    expectLesson(QStringLiteral(R"p(m=mpboundary(m,"T","hot","fixed",options(value="300+5*t",unit="K"));)p"),
                 QStringLiteral("mpboundary"),QStringLiteral("loads"));
    expectLesson(QStringLiteral(R"p(matrix values=mpjump(sol,"Ta","Tb","joint");)p"),
                 QStringLiteral("mpjump"),QStringLiteral("probes"));
    expectLesson(QStringLiteral(R"p(record st=mpstudy(m,"T",options(type="transient",method="bdf",end_time=1));)p"),
                 QStringLiteral("mpstudy"),QStringLiteral("adaptive"));
    expectLesson(QStringLiteral(R"p(mpplot(r,options(quantity="error"));)p"),
                 QStringLiteral("mpplot"),QStringLiteral("diagnostics"));
    expectLesson(QStringLiteral(R"p(record st=mpstudy(m,"T",options(type="transient",method="bdf",initial_solution=eq,end_time=1));)p"),
                 QStringLiteral("mpstudy"),QStringLiteral("sequence"));
    expectLesson(QStringLiteral(R"p(m=mpevent(m,"off",options(time=1,parameter="power",value=0));)p"),
                 QStringLiteral("mpevent"),QStringLiteral("events"));
    expectLesson(QStringLiteral(R"p(record cases=mpsweep(m,"sigma",[1,2,3],study);)p"),
                 QStringLiteral("mpsweep"),QStringLiteral("sweep"));
    expectLesson(QStringLiteral(R"p(mpsave(part,"cooling.mpstate");)p"),
                 QStringLiteral("mpsave"),QStringLiteral("restart"));
    expectLesson(QStringLiteral(R"p(record part=mpload("cooling.mpstate");)p"),
                 QStringLiteral("mpload"),QStringLiteral("restart"));
    expectLesson(QStringLiteral(R"p(record result=mpresume(part,options(end_time=2));)p"),
                 QStringLiteral("mpresume"),QStringLiteral("restart"));
    expectLesson(QStringLiteral(R"p(record r=mpconvergence(study,options(levels=3));)p"),
                 QStringLiteral("mpconvergence"),QStringLiteral("spatial"));
    expectLesson(QStringLiteral(R"p(record r=mpsolve(study,options(spatial_adaptive=true));)p"),
                 QStringLiteral("mpsolve"),QStringLiteral("refinement"));
    expectLesson(QStringLiteral(R"p(record r=mpconvergence(study,options(indicator="jump"));)p"),
                 QStringLiteral("mpconvergence"),QStringLiteral("indicators"));
    expectLesson(QStringLiteral(R"p(mpplot(r,options(quantity="spatial_error"));)p"),
                 QStringLiteral("mpplot"),QStringLiteral("refinement"));
    expectLesson(QStringLiteral(R"p(mpplot(r,options(quantity="convergence"));)p"),
                 QStringLiteral("mpplot"),QStringLiteral("spatial"));
    expectLesson(QStringLiteral(R"p(record r=mpconvergence(study,options(levels=3)); display(r.field_rms);)p"),
                 QStringLiteral("mpconvergence"),QStringLiteral("replay"));
    expectLesson(QStringLiteral(R"p(record st=mpstudy(m,"T",options(order=2));)p"),
                 QStringLiteral("mpstudy"),QStringLiteral("orders"));
    expectLesson(QStringLiteral(R"p(record st=mpstudy(m,"A,B",options(orders=[2,1]));)p"),
                 QStringLiteral("mpstudy"),QStringLiteral("mixed"));
    expectLesson(QStringLiteral(R"p(record st=mpstudy(m,"T",options(order=2,quadrature=6));)p"),
                 QStringLiteral("mpstudy"),QStringLiteral("quadrature"));
    expectLesson(QStringLiteral(R"p(record st=mpstudy(m,"T",options(type="transient",end_time=1,method="bdf",adapt_times=[0.5]));)p"),
                 QStringLiteral("mpstudy"),QStringLiteral("remesh"));
    expectLesson(QStringLiteral(R"p(record r=mpconvergence(study,options(refinement="hp"));)p"),
                 QStringLiteral("mpconvergence"),QStringLiteral("hp"));
    expectLesson(QStringLiteral(R"p(record r=mpconvergence(study,options(refinement="hp",indicator="goal",field="T",quantity="mean"));)p"),
                 QStringLiteral("mpconvergence"),QStringLiteral("goal"));
    const auto quaternion=copilot_knowledge::retrieve(QStringLiteral("What are quaternion coordinates?"),{},2,5000);
    QVERIFY(std::none_of(quaternion.cbegin(),quaternion.cend(),[&](const auto& entry){return entry.id==toolbox;}));
    const auto resistor=copilot_knowledge::retrieve(QStringLiteral("temperature-dependent-resistor"),{},2,7500);
    QCOMPARE(resistor.size(),2);
    QCOMPARE(resistor.last().id,QStringLiteral("PENTA-mp-feedback"));
    const auto surfaceVolume=copilot_knowledge::retrieve(QStringLiteral("How do I check surface–volume coupling?"),{},2,7500);
    QCOMPARE(surfaceVolume.size(),2);
    QCOMPARE(surfaceVolume.last().id,QStringLiteral("PENTA-mp-exchange"));
    QVERIFY(std::none_of(odeStep.cbegin(),odeStep.cend(),[&](const auto& r){return r.id==toolbox;}));
    const auto unrelated=copilot_knowledge::retrieve(QStringLiteral("How does mpodesolve work?"),{},2,5000);
    QVERIFY(std::none_of(unrelated.cbegin(),unrelated.cend(),[&](const auto& r){return r.id==toolbox;}));
}

void HelpDesktopTests::signalProcessingToolboxAndCopilotContext(){
    installDocumentationReferences({});
    HelpDialog dialog;
    auto* tree=dialog.findChild<QTreeWidget*>(QStringLiteral("helpContentsTree"));
    auto* article=dialog.findChild<QTextBrowser*>(QStringLiteral("helpArticle"));
    QVERIFY(tree&&article);
    dialog.search(QStringLiteral("Signal Processing Toolbox"));
    QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-signal-processing"));
    QTreeWidgetItem* signal=nullptr;
    for(QTreeWidgetItemIterator it(tree);*it;++it)
        if((*it)->data(0,Qt::UserRole).toString()==QStringLiteral("PENTA-signal-processing"))
            signal=*it;
    QVERIFY(signal);
    const QStringList topics{
        QStringLiteral("PENTA-signal-fourier"),QStringLiteral("PENTA-signal-filtering"),
        QStringLiteral("PENTA-signal-resampling"),QStringLiteral("PENTA-signal-wavelets"),
        QStringLiteral("PENTA-signal-algebra")};
    QCOMPARE(signal->childCount(),static_cast<int>(topics.size()));
    for(int i=0;i<signal->childCount();++i){
        const auto id=signal->child(i)->data(0,Qt::UserRole).toString();
        QCOMPARE(id,topics.at(i));
        QVERIFY(article->toHtml().contains(QStringLiteral("penta-help://topic/")+id));
    }
    for(const auto* command:{"fft","ifft","fft2","ifft2","fftn","ifftn","pwelch","spectrogram","istft",
                             "cpsd","mscohere","autocorr","findpeaks","peakprops","fir1","butter",
                             "cheby1","cheby2","ellip","iirnotch","iirpeak","filter","filterstate",
                             "filtfilt","freqz","impz","resample","decimate","dwt","idwt","wavedec","waverec"}){
        dialog.search(QString::fromLatin1(command));
        QCOMPARE(dialog.currentTopicId(),QStringLiteral("PENTA-command-")+QString::fromLatin1(command));
    }
    const auto response=copilot_knowledge::retrieve(
        QStringLiteral("How can I inspect a digital filter frequency response?"),{},3,7500);
    QVERIFY(!response.isEmpty());
    QCOMPARE(response.front().id,QStringLiteral("PENTA-signal-processing"));
    QVERIFY(std::any_of(response.cbegin(),response.cend(),[](const auto& entry) {
        return entry.id==QStringLiteral("PENTA-signal-filtering");
    }));
    const auto algebra=copilot_knowledge::retrieve(
        QStringLiteral("How can I transform an algebra-valued signal?"),{},2,7000);
    QCOMPARE(algebra.size(),2);
    QCOMPARE(algebra.last().id,QStringLiteral("PENTA-signal-algebra"));
    QVERIFY(algebra.last().text.contains(QStringLiteral("nonunital")));
    const auto exact=copilot_knowledge::retrieve(QStringLiteral("freqz"),{},2,6500);
    QCOMPARE(exact.size(),2);
    QCOMPARE(exact.front().id,QStringLiteral("PENTA-signal-processing"));
    QCOMPARE(exact.last().id,QStringLiteral("PENTA-command-freqz"));
    const auto contextual=copilot_knowledge::retrieve(QStringLiteral("Explain this line"),
        QStringLiteral("matrix y=resample(x,3,2);"),2,6500);
    QCOMPARE(contextual.size(),2);
    QCOMPARE(contextual.front().id,QStringLiteral("PENTA-signal-processing"));
    QCOMPARE(contextual.last().id,QStringLiteral("PENTA-command-resample"));
    QVERIFY(contextual.last().text.contains(QStringLiteral("Anti-alias")));
    QVERIFY(!copilot_knowledge::suggestedFollowups(QStringLiteral("freqz"),exact).isEmpty());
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
        std::pair{"PENTA-parallel", "PENTA-parallel-checkpoint"},
        std::pair{"PENTA-special-functions", "PENTA-special-functions-algebra"},
        std::pair{"PENTA-statistics", "PENTA-statistics-descriptive"},
        std::pair{"PENTA-interpolation", "PENTA-interpolation-one-dimensional"},
        std::pair{"PENTA-signal-processing", "PENTA-signal-fourier"},
        std::pair{"PENTA-geometry-and-meshing", "PENTA-cad-meshing"},
        std::pair{"PENTA-multiphysics-modelling", "PENTA-mp-slab"}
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
[Geometry guide](docs/geometry-and-meshing.md)
[Unavailable example](examples/geometry-and-meshing/absent.p)
)HELP")};
    HelpArticleBrowser browser;
    const CopilotReference guide{QStringLiteral("PENTA-doc-guide"), QStringLiteral("Geometry guide"),
        QStringLiteral("docs/geometry-and-meshing.md:1"), QStringLiteral("Guide contents")};
    browser.showReference(source, {source, target, guide});
    const auto html = browser.toHtml();
    QVERIFY(html.contains(QStringLiteral("href=\"penta-help://topic/PENTA-test-target\"")));
    QVERIFY(html.contains(QStringLiteral("Solver &lt;guide&gt;")));
    QVERIFY(!html.contains(QStringLiteral("href=\"penta-help://topic/PENTA-missing\"")));
    QVERIFY(!html.contains(QStringLiteral("href=\"https://example.test/\"")));
    QVERIFY(html.contains(QStringLiteral("href=\"penta-help://topic/PENTA-doc-guide\"")));
    QVERIFY(browser.toPlainText().contains(QStringLiteral("Unavailable example")));
    QVERIFY(!html.contains(QStringLiteral("absent.p")));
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
    QVERIFY(toolboxNames.contains(QStringLiteral("Special Functions")));
    QVERIFY(toolboxNames.contains(QStringLiteral("Statistics")));
    QVERIFY(toolboxNames.contains(QStringLiteral("Signal Processing")));
    QVERIFY(toolboxNames.contains(QStringLiteral("Geometry and Meshing")));
    QVERIFY(toolboxNames.contains(QStringLiteral("Multiphysics Modelling")));
    QVERIFY(toolboxNames.contains(QStringLiteral("Ordinary Differential Equations")));
    QVERIFY(toolboxNames.contains(QStringLiteral("Partial Differential Equations")));
    for(const auto& category:categoryNames)
        QVERIFY2(!contents->findItems(category,Qt::MatchStartsWith).isEmpty(),qPrintable(category));

    const QStringList topicIds{
        QStringLiteral("PENTA-ml"),QStringLiteral("PENTA-ml-algebra"),QStringLiteral("PENTA-parallel"),
        QStringLiteral("PENTA-symbolic"),QStringLiteral("PENTA-optimisation"),
        QStringLiteral("PENTA-special-functions"),QStringLiteral("PENTA-statistics"),
        QStringLiteral("PENTA-interpolation"),QStringLiteral("PENTA-signal-processing"),
        QStringLiteral("PENTA-ode"),QStringLiteral("PENTA-pde"),QStringLiteral("PENTA-geometry-and-meshing"),
        QStringLiteral("PENTA-multiphysics-modelling"),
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
    const auto modellingGuide=QStringLiteral("docs/multiphysics-modelling.md");
    write(directory.filePath(modellingGuide),"# Multiphysics Modelling\n");
    QVERIFY(QDir().mkpath(directory.filePath(QStringLiteral("examples/multiphysics/heat-transfer/multilayer-slab"))));
    const auto slab=QStringLiteral("examples/multiphysics/heat-transfer/multilayer-slab/multilayer-slab.p");
    write(directory.filePath(slab),"record m=mpmodel(\"Slab\");\n");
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
    help.openTopic(QStringLiteral("PENTA-multiphysics-modelling"));
    auto* article=help.findChild<QTextBrowser*>(QStringLiteral("helpArticle"));
    QVERIFY(article);
    for(const auto& file:{modellingGuide,slab}){
        const auto target=std::find_if(indexed.cbegin(),indexed.cend(),[&](const auto& ref){
            return ref.location.startsWith(file+QLatin1Char(':'));
        });
        QVERIFY2(target!=indexed.cend(),qPrintable(file));
        QVERIFY2(article->toHtml().contains(QStringLiteral("penta-help://topic/")+target->id),qPrintable(file));
    }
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
