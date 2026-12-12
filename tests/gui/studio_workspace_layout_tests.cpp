#include "offscreen_test_bootstrap.hpp"
#include "ide/desktop/collapsible_dock.hpp"
#include "ide/desktop/studio_workspace_layout.hpp"
#include "ide/main_window.hpp"
#include "ide/worksheet_editor.hpp"
#include <QDockWidget>
#include <QLabel>
#include <QLayout>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPointer>
#include <QSignalSpy>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QToolBar>
#include <QToolButton>
#include <QWindow>

using penta::desktop::StudioWorkspaceLayout;
namespace {
QDockWidget* pane(QMainWindow& host,const char* name,Qt::DockWidgetArea area){
    auto* dock=new QDockWidget(QString::fromLatin1(name),&host);
    dock->setObjectName(QString::fromLatin1(name));dock->setWidget(new QLabel(QString::fromLatin1(name),dock));
    dock->setMinimumSize(70,40);host.addDockWidget(area,dock);dock->show();return dock;
}
QRect bounds(QWidget* widget,QWidget* host){return {widget->mapTo(host,QPoint()),widget->size()};}
QString geometryDescription(QWidget* widget,QWidget* host){
    const auto rect=bounds(widget,host);
    return QStringLiteral("%1: visible=%2 hidden=%3 bounds=(%4,%5 %6x%7) window=%8 flags=%9")
        .arg(widget->objectName()).arg(widget->isVisible()).arg(widget->isHidden())
        .arg(rect.x()).arg(rect.y()).arg(rect.width()).arg(rect.height()).arg(widget->isWindow()).arg(quint64(widget->windowFlags()));
}
void dragSeparator(QWidget* host,const QPoint& from,const QPoint& to){
    const auto send=[&](QEvent::Type type,const QPoint& position,Qt::MouseButton button,Qt::MouseButtons buttons){
        QMouseEvent event(type,QPointF(position),QPointF(host->mapToGlobal(position)),button,buttons,Qt::NoModifier);
        QApplication::sendEvent(host,&event);
        QApplication::processEvents();
    };
    send(QEvent::MouseButtonPress,from,Qt::LeftButton,Qt::LeftButton);
    send(QEvent::MouseMove,to,Qt::NoButton,Qt::LeftButton);
    send(QEvent::MouseButtonRelease,to,Qt::LeftButton,Qt::NoButton);
}
}
class StudioWorkspaceLayoutTests final:public QObject {
    Q_OBJECT
private slots:
    void ownsOnlyTheExistingWorkingWidgets();
    void nativeQtHiddenTabSaveControl();
    void copilotIsAFullHeightIndependentColumn();
    void figureSeparatorResizesOnlyEditorAndFigures();
    void figureSeparatorWorksWithWorksheetOpen();
    void legacyStateRestoresFiguresAndProjectIntoSeparateHosts();
    void stateRoundTripAndInvalidStateRetainViews();
    void explicitMigrationRehomesOnlyTheWorkingPane();
    void mismatchedSourceIsNotDisposed();
    void lazyWorkingPaneUsesItsOwnHostAndSavedPlaceholder();
    void outerStateNeverBindsNestedWorkingDocksOrToolbars();
};
void StudioWorkspaceLayoutTests::ownsOnlyTheExistingWorkingWidgets(){
    QMainWindow outer;auto* source=new QPlainTextEdit;source->setPlainText(QStringLiteral("Original unsaved source"));outer.setCentralWidget(source);
    outer.setDockOptions(QMainWindow::AllowNestedDocks|QMainWindow::AllowTabbedDocks);
    auto* project=pane(outer,"projectDock",Qt::LeftDockWidgetArea);auto* command=pane(outer,"resultsDock",Qt::BottomDockWidgetArea);
    auto* problems=pane(outer,"problemsDock",Qt::BottomDockWidgetArea);auto* figures=pane(outer,"figuresDock",Qt::RightDockWidgetArea);auto* copilot=pane(outer,"copilotDock",Qt::RightDockWidgetArea);
    outer.resize(1000,650);outer.show();QApplication::processEvents();
    outer.tabifyDockWidget(command,problems);QApplication::processEvents();
    problems->hide();copilot->hide();
    QVERIFY2(outer.tabifiedDockWidgets(command).contains(problems),"Fixture must start with a tabified Command/Problems group");
    QPointer<QWidget> sourceIdentity=source,plotIdentity=figures->widget();
    auto* layout=new StudioWorkspaceLayout(&outer,source,{project,command,problems,figures},copilot);
    QVERIFY(layout->isInstalled());QVERIFY(!layout->workingHost()->isWindow());QCOMPARE(outer.centralWidget(),layout->workingHost());
    auto* editor=layout->hostForDock(figures);QVERIFY(editor!=layout->workingHost());QVERIFY(!editor->isWindow());
    QCOMPARE(layout->workingHost()->centralWidget(),editor);QCOMPARE(editor->centralWidget(),source);
    QCOMPARE(layout->workingDocks().size(),4);QCOMPARE(outer.findChildren<QDockWidget*>(QString(),Qt::FindDirectChildrenOnly).size(),1);
    QCOMPARE(figures->parentWidget(),editor);QCOMPARE(layout->hostForDock(project),layout->workingHost());QCOMPARE(layout->hostForDock(copilot),&outer);
    QCOMPARE(sourceIdentity.data(),source);QCOMPARE(plotIdentity.data(),figures->widget());QCOMPARE(source->toPlainText(),QStringLiteral("Original unsaved source"));
    QVERIFY(problems->isHidden());QVERIFY(copilot->isHidden());
    // Qt 6.12 omits hidden members from tabifiedDockWidgets after saveState;
    // validate retained placement when the user actually reveals the pane.
    problems->show();QApplication::processEvents();
    QVERIFY(layout->workingHost()->tabifiedDockWidgets(command).contains(problems));
}
void StudioWorkspaceLayoutTests::nativeQtHiddenTabSaveControl(){
    QMainWindow host;host.setDockOptions(QMainWindow::AllowNestedDocks|QMainWindow::AllowTabbedDocks);
    host.setCentralWidget(new QLabel(QStringLiteral("Native Qt control")));
    auto* command=pane(host,"controlCommand",Qt::BottomDockWidgetArea);auto* problems=pane(host,"controlProblems",Qt::BottomDockWidgetArea);
    host.resize(500,320);host.show();QApplication::processEvents();host.tabifyDockWidget(command,problems);problems->hide();
    const auto saved=host.saveState(2);QVERIFY(!saved.isEmpty());
    problems->show();QApplication::processEvents();
    QVERIFY2(host.tabifiedDockWidgets(command).contains(problems),"Native Qt must restore the hidden tab group when Problems is shown");
    problems->hide();QVERIFY(host.restoreState(saved,2));problems->show();QApplication::processEvents();
    QVERIFY2(host.tabifiedDockWidgets(command).contains(problems),"Native Qt saved state must retain hidden-tab grouping");
}
void StudioWorkspaceLayoutTests::copilotIsAFullHeightIndependentColumn(){
    QMainWindow outer;auto* source=new QPlainTextEdit;source->setMinimumSize(80,60);outer.setCentralWidget(source);
    auto* command=pane(outer,"resultsDock",Qt::BottomDockWidgetArea);auto* figures=pane(outer,"figuresDock",Qt::RightDockWidgetArea);auto* copilot=pane(outer,"copilotDock",Qt::RightDockWidgetArea);
    auto* layout=new StudioWorkspaceLayout(&outer,source,{command,figures},copilot);
    outer.resize(1000,650);outer.show();
    QVERIFY(!layout->workingHost()->isWindow());
    QTRY_VERIFY2_WITH_TIMEOUT(command->isVisible()&&figures->isVisible()&&copilot->isVisible(),
        qPrintable(geometryDescription(command,&outer)+QLatin1Char(';')+geometryDescription(figures,&outer)+QLatin1Char(';')+geometryDescription(copilot,&outer)+QLatin1Char(';')+geometryDescription(layout->workingHost(),&outer)),1000);
    const auto editor=layout->hostForDock(figures);
    outer.resizeDocks({copilot},{260},Qt::Horizontal);layout->workingHost()->resizeDocks({command},{160},Qt::Vertical);editor->resizeDocks({figures},{230},Qt::Horizontal);QApplication::processEvents();
    // Nested QMainWindow layouts may post a second LayoutRequest. Check the
    // settled geometry, not an intermediate rectangle from the initial show.
    QTRY_VERIFY2_WITH_TIMEOUT(bounds(command,&outer).right()<bounds(copilot,&outer).left(),
        qPrintable(geometryDescription(command,&outer)+QLatin1Char(';')+geometryDescription(copilot,&outer)+QLatin1Char(';')+geometryDescription(layout->workingHost(),&outer)),1000);
    const auto chat=bounds(copilot,&outer),console=bounds(command,&outer),workspace=bounds(layout->workingHost(),&outer);
    QCOMPARE(outer.corner(Qt::BottomRightCorner),Qt::RightDockWidgetArea);QCOMPARE(outer.corner(Qt::TopRightCorner),Qt::RightDockWidgetArea);
    QVERIFY(console.right()<chat.left());QVERIFY(chat.top()<=console.top());QVERIFY(chat.bottom()>=console.bottom());QCOMPARE(chat.height(),workspace.height());
    const int chatWidth=copilot->width();const auto owner=figures->parentWidget();
    editor->resizeDocks({figures},{300},Qt::Horizontal);QApplication::processEvents();
    QTRY_COMPARE_WITH_TIMEOUT(copilot->width(),chatWidth,1000);QCOMPARE(figures->parentWidget(),owner);QVERIFY(bounds(command,&outer).right()<bounds(copilot,&outer).left());
}
void StudioWorkspaceLayoutTests::figureSeparatorResizesOnlyEditorAndFigures(){
    QMainWindow outer;
    auto* source=new QPlainTextEdit;
    source->setMinimumWidth(240);
    outer.setCentralWidget(source);
    auto* project=pane(outer,"projectDock",Qt::LeftDockWidgetArea);
    auto* command=pane(outer,"resultsDock",Qt::BottomDockWidgetArea);
    auto* figures=pane(outer,"figuresDock",Qt::RightDockWidgetArea);
    auto* copilot=pane(outer,"copilotDock",Qt::RightDockWidgetArea);
    auto* layout=new StudioWorkspaceLayout(&outer,source,{project,command,figures},copilot);
    auto* editor=layout->hostForDock(figures);
    outer.resize(1150,700);
    outer.show();
    QTRY_VERIFY_WITH_TIMEOUT(figures->isVisible()&&copilot->isVisible()&&project->isVisible(),1000);
    outer.resizeDocks({copilot},{220},Qt::Horizontal);
    QTRY_COMPARE_WITH_TIMEOUT(copilot->width(),220,1000);
    layout->workingHost()->resizeDocks({project},{175},Qt::Horizontal);
    QTRY_COMPARE_WITH_TIMEOUT(project->width(),175,1000);
    editor->resizeDocks({figures},{230},Qt::Horizontal);
    QTRY_COMPARE_WITH_TIMEOUT(figures->width(),230,1000);
    QTRY_VERIFY_WITH_TIMEOUT(source->width()>300,1000);
    const auto projectBounds=bounds(project,&outer);
    const auto copilotBounds=bounds(copilot,&outer);
    const auto commandBounds=bounds(command,&outer);
    const auto originalWidth=figures->width();
    const QPoint separator((source->geometry().right()+figures->geometry().left())/2,figures->geometry().center().y());
    dragSeparator(editor,separator,separator-QPoint(150,0));
    QTRY_VERIFY_WITH_TIMEOUT(figures->width()>originalWidth,1000);
    QCOMPARE(bounds(project,&outer),projectBounds);
    QCOMPARE(bounds(copilot,&outer),copilotBounds);
    QCOMPARE(bounds(command,&outer),commandBounds);
    QVERIFY(source->width()>=source->minimumWidth());
    const auto wider=figures->width();
    const QPoint movedSeparator((source->geometry().right()+figures->geometry().left())/2,figures->geometry().center().y());
    dragSeparator(editor,movedSeparator,movedSeparator+QPoint(75,0));
    QTRY_VERIFY_WITH_TIMEOUT(figures->width()<wider,1000);
    QCOMPARE(bounds(project,&outer),projectBounds);
    QCOMPARE(bounds(copilot,&outer),copilotBounds);
    QCOMPARE(bounds(command,&outer),commandBounds);
}
void StudioWorkspaceLayoutTests::figureSeparatorWorksWithWorksheetOpen() {
    if (!penta::worksheet::enabled) QSKIP("Worksheet support is disabled.");
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    QString error;
    penta::MainWindow window(false,nullptr,false);
    QVERIFY2(window.createProjectAt(temporary.path(),QStringLiteral("Figure divider"),&error),qPrintable(error));
    const QString worksheetPath=temporary.filePath(QStringLiteral("notes.pw"));
    {
        penta::WorksheetEditor worksheet(false);
        QVERIFY2(worksheet.save(worksheetPath,false,&error),qPrintable(error));
    }
    auto* tabs=window.findChild<QTabWidget*>(QStringLiteral("workspaceTabs"));
    QVERIFY(tabs);
    auto* scripts=tabs->currentWidget();
    QVERIFY2(window.openWorksheet(worksheetPath,&error),qPrintable(error));
    QCOMPARE(tabs->count(),2);
    auto* worksheetPage=tabs->currentWidget();
    QVERIFY(worksheetPage!=scripts);
    tabs->setCurrentWidget(scripts);

    auto* layout=window.findChild<StudioWorkspaceLayout*>();
    auto* figures=window.findChild<QDockWidget*>(QStringLiteral("figuresDock"));
    auto* project=window.findChild<QDockWidget*>(QStringLiteral("projectDock"));
    auto* command=window.findChild<QDockWidget*>(QStringLiteral("resultsDock"));
    auto* copilot=window.findChild<QDockWidget*>(QStringLiteral("copilotDock"));
    auto* copilotPanel=dynamic_cast<penta::desktop::CollapsibleDockController*>(
        window.findChild<QObject*>(QStringLiteral("copilotDockController")));
    QVERIFY(layout&&figures&&project&&command&&copilot&&copilotPanel);
    auto* editorHost=layout->hostForDock(figures);
    QCOMPARE(editorHost->centralWidget(),tabs);
    window.resize(1500,720);
    window.show();
    copilotPanel->setAutoHide(false);
    copilotPanel->setPanelVisible(true);
    figures->show();
    QTRY_VERIFY(project->isVisible()&&command->isVisible()&&copilot->isVisible()&&figures->isVisible());
    editorHost->resizeDocks({figures},{editorHost->width()-620},Qt::Horizontal);
    QApplication::processEvents();

    const auto projectBounds=bounds(project,&window);
    const auto commandBounds=bounds(command,&window);
    const auto copilotBounds=bounds(copilot,&window);
    QWindow* surface=window.windowHandle();
    QVERIFY(surface);
    const auto drag=[&](int delta) {
        const auto source=bounds(tabs,&window);
        const auto plotting=bounds(figures,&window);
        const QPoint divider((source.right()+plotting.left())/2,plotting.center().y());
        const QPoint target=divider+QPoint(delta,0);
        QTest::mouseMove(surface,divider);
        QTest::mousePress(surface,Qt::LeftButton,Qt::NoModifier,divider);
        QTest::mouseMove(surface,target);
        QTest::mouseRelease(surface,Qt::LeftButton,Qt::NoModifier,target);
        QApplication::processEvents();
    };

    const int originalFigureWidth=figures->width();
    drag(-180);
    QVERIFY2(figures->width()>=originalFigureWidth+150,
        qPrintable(QStringLiteral("Figures width %1 → %2; workspace width %3, minimum hint %4")
            .arg(originalFigureWidth).arg(figures->width()).arg(tabs->width()).arg(tabs->minimumSizeHint().width())));
    QVERIFY(tabs->width()<500);
    const int enlarged=figures->width();
    drag(75);
    QVERIFY(figures->width()<=enlarged-60);

    tabs->setCurrentWidget(worksheetPage);
    QApplication::processEvents();
    drag(360-tabs->width());
    QVERIFY(tabs->width()<=375);
    const auto* toolbar=worksheetPage->findChild<QToolBar*>(QStringLiteral("worksheetToolbar"));
    QVERIFY(toolbar);
    const auto* overflow=toolbar->findChild<QToolButton*>(QStringLiteral("qt_toolbar_ext_button"));
    QVERIFY(overflow&&overflow->isVisible());

    QCOMPARE(bounds(project,&window),projectBounds);
    QCOMPARE(bounds(command,&window),commandBounds);
    QCOMPARE(bounds(copilot,&window),copilotBounds);
}

void StudioWorkspaceLayoutTests::legacyStateRestoresFiguresAndProjectIntoSeparateHosts(){
    QMainWindow outer;
    auto* source=new QLabel(QStringLiteral("retained"));
    outer.setCentralWidget(source);
    auto* project=pane(outer,"projectDock",Qt::LeftDockWidgetArea);
    auto* command=pane(outer,"resultsDock",Qt::BottomDockWidgetArea);
    auto* figures=pane(outer,"figuresDock",Qt::RightDockWidgetArea);
    outer.resize(850,550);
    outer.show();
    QApplication::processEvents();
    figures->setFloating(true);
    figures->hide();
    project->hide();
    const auto saved=outer.saveState(2);
    figures->setFloating(false);
    figures->show();
    project->show();
    auto* layout=new StudioWorkspaceLayout(&outer,source,{project,command,figures});
    QVERIFY(layout->restoreWorkingState(saved));
    QCOMPARE(project->parentWidget(),layout->workingHost());
    QVERIFY(project->isHidden());
    QCOMPARE(figures->parentWidget(),layout->hostForDock(figures));
    QVERIFY(figures->isFloating());
    QVERIFY(figures->isHidden());
    QVERIFY(command->isVisible());
}
void StudioWorkspaceLayoutTests::stateRoundTripAndInvalidStateRetainViews(){
    QMainWindow outer;auto* source=new QLabel(QStringLiteral("source identity"));outer.setCentralWidget(source);
    auto* command=pane(outer,"resultsDock",Qt::BottomDockWidgetArea);auto* figures=pane(outer,"figuresDock",Qt::RightDockWidgetArea);auto* copilot=pane(outer,"copilotDock",Qt::RightDockWidgetArea);
    const auto legacyOuter=outer.saveState();
    auto* layout=new StudioWorkspaceLayout(&outer,source,{command,figures},copilot);auto* plot=figures->widget();const auto saved=layout->saveWorkingState();QVERIFY(!saved.isEmpty());
    auto* editor=layout->hostForDock(figures);
    editor->removeDockWidget(figures);editor->addDockWidget(Qt::LeftDockWidgetArea,figures);
    QVERIFY(layout->restoreWorkingState(saved));QCOMPARE(editor->dockWidgetArea(figures),Qt::RightDockWidgetArea);
    QVERIFY(!layout->restoreWorkingState(QByteArrayLiteral("invalid opaque state")));QVERIFY(!layout->restoreWorkingState(legacyOuter));QVERIFY(!layout->restoreWorkingState(QByteArray(1024*1024+1,'x')));
    QCOMPARE(editor->centralWidget(),source);QCOMPARE(figures->widget(),plot);QCOMPARE(layout->hostForDock(copilot),&outer);
    layout->captureDefaultLayout();editor->removeDockWidget(figures);editor->addDockWidget(Qt::LeftDockWidgetArea,figures);
    QVERIFY(layout->resetWorkingLayout());QCOMPARE(editor->dockWidgetArea(figures),Qt::RightDockWidgetArea);
}
void StudioWorkspaceLayoutTests::explicitMigrationRehomesOnlyTheWorkingPane(){
    QMainWindow outer;auto* source=new QLabel(QStringLiteral("retained"));outer.setCentralWidget(source);
    auto* figures=pane(outer,"figuresDock",Qt::RightDockWidgetArea);auto* copilot=pane(outer,"copilotDock",Qt::RightDockWidgetArea);
    auto* layout=new StudioWorkspaceLayout(&outer,source,{figures},copilot);auto* plot=figures->widget();
    auto* editor=layout->hostForDock(figures);
    editor->removeDockWidget(figures);figures->setParent(&outer);outer.addDockWidget(Qt::RightDockWidgetArea,figures);
    layout->ensureSeparatedLayout();
    QCOMPARE(figures->parentWidget(),editor);QCOMPARE(figures->widget(),plot);QCOMPARE(copilot->parentWidget(),&outer);QCOMPARE(editor->centralWidget(),source);
}
void StudioWorkspaceLayoutTests::mismatchedSourceIsNotDisposed(){
    QMainWindow outer;auto* actual=new QLabel(QStringLiteral("actual"));outer.setCentralWidget(actual);QLabel other(QStringLiteral("unrelated"));QPointer<QWidget> identity=actual;
    auto* layout=new StudioWorkspaceLayout(&outer,&other,{});QVERIFY(!layout->isInstalled());QCOMPARE(outer.centralWidget(),identity.data());QVERIFY(!identity.isNull());
}
void StudioWorkspaceLayoutTests::lazyWorkingPaneUsesItsOwnHostAndSavedPlaceholder(){
    QMainWindow outer;auto* source=new QLabel(QStringLiteral("source identity"));outer.setCentralWidget(source);
    auto* figures=pane(outer,"figuresDock",Qt::RightDockWidgetArea);auto* copilot=pane(outer,"copilotDock",Qt::RightDockWidgetArea);
    auto* layout=new StudioWorkspaceLayout(&outer,source,{figures},copilot);
    auto* late=new QDockWidget(QStringLiteral("Lazy inspector"),layout->workingHost());late->setObjectName(QStringLiteral("featureRulesDock"));late->setWidget(new QLabel(QStringLiteral("inspector data"),late));
    QCOMPARE(layout->hostForDock(late),layout->workingHost());QVERIFY(layout->registerWorkingDock(late,Qt::LeftDockWidgetArea));
    QCOMPARE(layout->workingHost()->dockWidgetArea(late),Qt::LeftDockWidgetArea);QVERIFY(layout->workingDocks().contains(late));
    const auto saved=layout->saveWorkingState();layout->workingHost()->removeDockWidget(late);delete late;
    QVERIFY(layout->restoreWorkingState(saved));
    auto* replacement=new QDockWidget(QStringLiteral("Lazy inspector"),layout->workingHost());replacement->setObjectName(QStringLiteral("featureRulesDock"));replacement->setWidget(new QLabel(QStringLiteral("retained lazy data"),replacement));
    QVERIFY(layout->registerWorkingDock(replacement,Qt::RightDockWidgetArea));
    QCOMPARE(layout->workingHost()->dockWidgetArea(replacement),Qt::LeftDockWidgetArea);QCOMPARE(outer.findChildren<QDockWidget*>(QString(),Qt::FindDirectChildrenOnly).size(),1);
    QCOMPARE(layout->hostForDock(figures)->centralWidget(),source);QCOMPARE(copilot->parentWidget(),&outer);
}
void StudioWorkspaceLayoutTests::outerStateNeverBindsNestedWorkingDocksOrToolbars(){
    QMainWindow outer;auto* source=new QPlainTextEdit;source->setPlainText(QStringLiteral("Retained unsaved text"));outer.setCentralWidget(source);
    auto* figures=pane(outer,"figuresDock",Qt::RightDockWidgetArea);auto* copilot=pane(outer,"copilotDock",Qt::RightDockWidgetArea);
    auto* tools=new QToolBar(QStringLiteral("Working controls"),&outer);tools->setObjectName(QStringLiteral("workingTools"));tools->addAction(QStringLiteral("Retained action"));
    outer.addToolBar(Qt::LeftToolBarArea,tools);outer.resize(740,480);outer.show();QApplication::processEvents();
    figures->setFloating(true);QApplication::processEvents();const auto legacy=outer.saveState(2);QVERIFY(!legacy.isEmpty());
    auto* layout=new StudioWorkspaceLayout(&outer,source,{figures},copilot);auto* working=layout->hostForDock(figures);
    figures->setFloating(false);working->removeDockWidget(figures);working->addDockWidget(Qt::LeftDockWidgetArea,figures);figures->show();
    outer.removeToolBar(tools);tools->setParent(working);working->addToolBar(Qt::TopToolBarArea,tools);tools->show();
    QApplication::processEvents();
    QPointer<QWidget> sourceIdentity=source,plotIdentity=figures->widget();QPointer<QWindow> windowIdentity=outer.windowHandle();const auto nativeIdentity=outer.winId();
    QVERIFY(!figures->isFloating());QCOMPARE(working->dockWidgetArea(figures),Qt::LeftDockWidgetArea);QCOMPARE(working->toolBarArea(tools),Qt::TopToolBarArea);
    QSignalSpy dockNames(figures,&QObject::objectNameChanged),toolNames(tools,&QObject::objectNameChanged),floating(figures,&QDockWidget::topLevelChanged);
    // A legacy outer snapshot contains these same object names. Qt searches
    // recursively and can otherwise bind inner-owned layout items into its
    // deferred restore snapshot, where the next inner restore frees them.
    QVERIFY(layout->restoreOuterState(legacy,2));
    QApplication::processEvents();
    QVERIFY(!figures->isFloating());QCOMPARE(figures->parentWidget(),working);QCOMPARE(working->dockWidgetArea(figures),Qt::LeftDockWidgetArea);
    QCOMPARE(tools->parentWidget(),working);QCOMPARE(working->toolBarArea(tools),Qt::TopToolBarArea);QCOMPARE(tools->orientation(),Qt::Horizontal);
    QCOMPARE(figures->objectName(),QStringLiteral("figuresDock"));QCOMPARE(tools->objectName(),QStringLiteral("workingTools"));
    QCOMPARE(dockNames.size(),0);QCOMPARE(toolNames.size(),0);QCOMPARE(floating.size(),0);
    for(int i=0;i<outer.layout()->count();++i){auto* widget=outer.layout()->itemAt(i)->widget();QVERIFY(widget!=figures&&widget!=tools);}
    QCOMPARE(outer.windowHandle(),windowIdentity.data());QCOMPARE(outer.winId(),nativeIdentity);QCOMPARE(working->centralWidget(),sourceIdentity.data());QCOMPARE(figures->widget(),plotIdentity.data());
    QCOMPARE(source->toPlainText(),QStringLiteral("Retained unsaved text"));
    QVERIFY(!layout->restoreOuterState(QByteArrayLiteral("invalid state"),2));QVERIFY(!layout->restoreOuterState(legacy,99));QVERIFY(!layout->restoreOuterState(QByteArray(1024*1024+1,'x'),2));
    QCOMPARE(figures->parentWidget(),working);QVERIFY(!figures->isFloating());QCOMPARE(tools->parentWidget(),working);
    QCOMPARE(figures->objectName(),QStringLiteral("figuresDock"));QCOMPARE(tools->objectName(),QStringLiteral("workingTools"));
    QCOMPARE(dockNames.size(),0);QCOMPARE(toolNames.size(),0);QCOMPARE(floating.size(),0);
}
PENTA_OFFSCREEN_TEST_MAIN(StudioWorkspaceLayoutTests)
#include "studio_workspace_layout_tests.moc"
