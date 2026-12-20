#include "offscreen_test_bootstrap.hpp"
#include "ide/desktop/desktop_shell.hpp"
#include "ide/desktop/location_bar.hpp"
#include "ide/desktop/toolstrip.hpp"
#include "ide/desktop/collapsible_dock.hpp"
#include "ide/desktop/pane_hover.hpp"
#include "ide/desktop/project_file_icons.hpp"
#include "ide/desktop/about_dialog.hpp"
#include "runtime/module_inventory.hpp"
#include "runtime/interpreter.hpp"
#include "ide/desktop/figure_group_host.hpp"
#include "ide/desktop/figure_docking.hpp"
#include "ide/figure_manager.hpp"
#include "ide/main_window.hpp"
#include "ide/command_window.hpp"
#include "ide/editor_widget.hpp"
#include "ide/worksheet_editor.hpp"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QDockWidget>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QDir>
#include <QLineEdit>
#include <QFileInfo>
#include <QFile>
#include <QFontDatabase>
#include <QFontDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLayout>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QPlainTextEdit>
#include <QPointer>
#include <QScrollBar>
#include <QScreen>
#include <QSet>
#include <QSettings>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QWindow>
#include <QTemporaryDir>
#include <QTextDocument>
#include <QTest>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>

using namespace penta::desktop;

class DesktopShellTests final:public QObject {
    Q_OBJECT
private slots:
    void modesShareActionsAndKeepSource();
    void ribbonViewExposesClassicAndLocation();
    void ribbonGroupsReflowWithoutScrolling();
    void dataCommandsLiveInFileAndHome();
    void sourceExportSharesOneAction();
    void editorFontIsSharedAndPersisted();
    void preferencesRestorePresentationWithoutExecutingCommands();
    void preferencesRestoreCollapsedAndHiddenDockControllers();
    void defaultLayoutRetainsDocumentsAndInterface();
    void paneStylingPreservesContentPalette();
    void compactAboutPreservesAttributionAndLocalNotices();
    void aboutInspectsCadToolsWithoutLoadingThem();
    void featureInventoryIsAvailableFromAbout();
    void semanticFileIconsUsePentarnionTypes();
    void figureGroupsRetainViewsAcrossSplitsTabsAndFloats();
    void figureGroupLayoutRestorePreservesViews();
    void queuedCloseDoesNotCloseAReplacementFigure();
    void normalFigureArrangementsRetainFloatingFrames();
    void independentFigureControllerReturnsTheOriginalView();
    void websiteLinkImmediatelyPrecedesParallelWorkerIndicator();
};

void DesktopShellTests::ribbonGroupsReflowWithoutScrolling() {
    Toolstrip ribbon;
    const int home = ribbon.addPage(QStringLiteral("Home"));
    const int compute = ribbon.addPage(QStringLiteral("Compute"));
    QList<QAction*> commands;
    QList<QToolButton*> originals;
    for (const auto& title : {QStringLiteral("Project"), QStringLiteral("Documents"),
             QStringLiteral("Snapshot"), QStringLiteral("Editing"), QStringLiteral("Export")}) {
        auto* first = new QAction(QStringLiteral("Create %1").arg(title), &ribbon);
        first->setCheckable(true);
        auto* submenu = new QMenu(QStringLiteral("%1 options").arg(title), &ribbon);
        commands.append(submenu->addAction(QStringLiteral("Configure %1").arg(title)));
        for (auto* action : {first, new QAction(QStringLiteral("Open %1").arg(title), &ribbon),
                 submenu->menuAction()}) {
            commands.append(action);
            auto* button = ribbon.addAction(home, title, action, true);
            QVERIFY(button);
            originals.append(button);
        }
    }
    auto* solve = new QAction(QStringLiteral("Solve"), &ribbon);
    auto* solveButton = ribbon.addAction(compute, QStringLiteral("Solvers"), solve, true);
    QVERIFY(solveButton);

    ribbon.resize(1600, 120);
    ribbon.show();
    ribbon.setCurrentPage(home);
    auto* body = ribbon.findChild<QStackedWidget*>(QStringLiteral("toolstripBody"));
    QVERIFY(body);
    auto* page = body->currentWidget();
    QVERIFY(page);
    QCOMPARE(page->objectName(), QStringLiteral("toolstripPage"));
    const auto groupButtons = page->findChildren<QToolButton*>(QStringLiteral("toolstripGroupButton"));
    const auto overflowButtons = page->findChildren<QToolButton*>(QStringLiteral("toolstripOverflowButton"));
    QCOMPARE(groupButtons.size(), 5);
    QCOMPARE(overflowButtons.size(), 1);
    auto* overflow = overflowButtons.first();
    auto* overflowMenu = overflow->menu();
    QVERIFY(overflowMenu);
    QCOMPARE(overflowMenu->objectName(), QStringLiteral("toolstripOverflowMenu"));

    const auto visibleGroups = [&] {
        QList<QToolButton*> visible;
        for (auto* button : groupButtons)
            if (button->isVisible()) visible.append(button);
        return visible;
    };
    const auto reachable = [&] {
        QSet<QAction*> actions;
        const auto collect = [&](auto&& self, QAction* action) -> void {
            if (!action || actions.contains(action)) return;
            actions.insert(action);
            if (auto* menu = action->menu())
                for (auto* entry : menu->actions()) self(self, entry);
        };
        for (auto* button : page->findChildren<QToolButton*>()) {
            if (!button->isVisible()) continue;
            collect(collect, button->defaultAction());
            if (auto* menu = button->menu())
                for (auto* entry : menu->actions()) collect(collect, entry);
        }
        return actions;
    };
    const auto verifyNoOverflowClipping = [&] {
        for (const auto* scroll : ribbon.findChildren<QScrollBar*>())
            QVERIFY(scroll->orientation() != Qt::Horizontal || !scroll->isVisible());
        for (const auto* button : page->findChildren<QToolButton*>()) {
            if (!button->isVisible()) continue;
            const int left = button->mapTo(page, QPoint()).x();
            QVERIFY2(left >= 0 && left + button->width() <= page->width(), qPrintable(button->text()));
        }
        const auto actions = reachable();
        for (auto* action : commands) QVERIFY2(actions.contains(action), qPrintable(action->text()));
    };

    QTRY_VERIFY(originals.last()->isVisible());
    QVERIFY(visibleGroups().isEmpty());
    QVERIFY(!overflow->isVisible());
    verifyNoOverflowClipping();

    // Use the actual expanded row width so this step collapses a trailing
    // group even when the platform uses wider default fonts.
    const int expandedWidth = page->layout()->sizeHint().width();
    ribbon.resize(expandedWidth - 1, 120);
    QTRY_VERIFY(!visibleGroups().isEmpty());
    QVERIFY(originals.first()->isVisible());
    QVERIFY(!overflow->isVisible());
    verifyNoOverflowClipping();
    auto* compact = visibleGroups().first();
    auto* compactMenu = compact->menu();
    QVERIFY(compactMenu);
    QCOMPARE(compactMenu->objectName(), QStringLiteral("toolstripGroupMenu"));
    QVERIFY(!compactMenu->actions().isEmpty());
    auto* firstCommand = compactMenu->actions().first();
    QVERIFY(commands.contains(firstCommand));
    QVERIFY(firstCommand->isCheckable());
    firstCommand->setEnabled(false);
    QVERIFY(!compactMenu->actions().first()->isEnabled());
    firstCommand->setEnabled(true);
    int triggered = 0;
    connect(firstCommand, &QAction::triggered, &ribbon, [&] { ++triggered; });
    bool compactOpened = false;
    QTimer::singleShot(100, &ribbon, [&] {
        compactOpened = compactMenu->isVisible();
        if (compactOpened) {
            compactMenu->setActiveAction(firstCommand);
            QTest::keyClick(compactMenu, Qt::Key_Return);
        }
        compactMenu->close();
    });
    QTest::mouseClick(compact, Qt::LeftButton);
    QTRY_COMPARE(triggered, 1);
    QVERIFY(compactOpened);
    QVERIFY(firstCommand->isChecked());

    ribbon.resize(146, 120);
    QTRY_VERIFY(overflow->isVisible());
    QVERIFY(ribbon.width() < 260);
    QVERIFY(!overflowMenu->actions().isEmpty());
    for (auto* group : overflowMenu->actions())
        QVERIFY(group->menu());
    verifyNoOverflowClipping();

    ribbon.setCurrentPage(compute);
    QTRY_VERIFY(solveButton->isVisible());
    QVERIFY(!overflow->isVisible());
    ribbon.setCurrentPage(home);
    QTRY_VERIFY(overflow->isVisible());
    ribbon.setPinned(false);
    QVERIFY(!body->isVisible());
    ribbon.setPopupVisible(true);
    QTRY_VERIFY(ribbon.popupVisible());
    QTRY_VERIFY(overflow->isVisible());
    verifyNoOverflowClipping();
    bool overflowOpened = false;
    QTimer::singleShot(100, &ribbon, [&] {
        overflowOpened = overflowMenu->isVisible();
        if (overflowOpened) QTest::keyClick(overflowMenu, Qt::Key_Escape);
        overflowMenu->close();
    });
    QTest::mouseClick(overflow, Qt::LeftButton);
    QTRY_VERIFY(overflowOpened);
    QVERIFY(ribbon.popupVisible());
    QTest::keyClick(page, Qt::Key_Escape);
    QTRY_VERIFY(!ribbon.popupVisible());
    QCOMPARE(ribbon.currentPage(), home);

    ribbon.setPinned(true);
    ribbon.resize(expandedWidth + 2 * page->layout()->spacing(), 120);
    QTRY_VERIFY2(originals.last()->isVisible(),
                 qPrintable(QStringLiteral("ribbon=%1 body=%2 page=%3 expanded row=%4 body visible=%5 pinned=%6 popup=%7 compact=%8 overflow=%9")
                     .arg(ribbon.width()).arg(body->width()).arg(page->width()).arg(expandedWidth)
                     .arg(body->isVisible()).arg(ribbon.isPinned()).arg(ribbon.popupVisible())
                     .arg(visibleGroups().size()).arg(overflow->isVisible())));
    QVERIFY(visibleGroups().isEmpty());
    QVERIFY(!overflow->isVisible());
    for (auto* button : originals) QVERIFY(button->isVisible());
    QVERIFY(firstCommand->isChecked());
    verifyNoOverflowClipping();
}

void DesktopShellTests::dataCommandsLiveInFileAndHome() {
    penta::MainWindow window(false, nullptr, false);
    auto* shell = window.desktopShell();
    shell->setRibbonMode(false);

    auto* file = window.findChild<QMenu*>(QStringLiteral("studioFileMenu"));
    auto* data = window.findChild<QMenu*>(QStringLiteral("studioDataMenu"));
    auto* open = window.findChild<QAction*>(QStringLiteral("dataOpenWorkbook"));
    auto* create = window.findChild<QAction*>(QStringLiteral("dataNewWorkbook"));
    QVERIFY(file && data && open && create);
    QVERIFY(file->actions().contains(data->menuAction()));
    const auto* classicMenu = qobject_cast<QMenuBar*>(file->parent());
    QVERIFY(classicMenu);
    QVERIFY(!classicMenu->actions().contains(data->menuAction()));
    QVERIFY(data->actions().contains(open));
    QVERIFY(data->actions().contains(create));
    QCOMPARE(open->shortcut(), QKeySequence(QStringLiteral("Ctrl+Shift+D")));

    shell->setRibbonMode(true);
    auto* ribbon = shell->toolstrip();
    QCOMPARE(ribbon->tabBar()->tabText(0), QStringLiteral("Home"));
    ribbon->setCurrentPage(0);
    const auto* pages = ribbon->findChild<QStackedWidget*>(QStringLiteral("toolstripBody"));
    QVERIFY(pages);
    auto* home = pages->currentWidget();
    QVERIFY(home);
    const auto buttons = home->findChildren<QToolButton*>();
    QList<QAction*> homeActions;
    for (const auto* button : buttons)
        homeActions.append(button->defaultAction());
    for (auto* workbookAction : {open, create}) {
        QCOMPARE(homeActions.count(workbookAction), 1);
        QCOMPARE(window.actions().count(workbookAction), 1);
        auto* button = buttons.at(homeActions.indexOf(workbookAction));
        const auto* caption = button->parentWidget()->findChild<QLabel*>(QStringLiteral("toolstripGroupLabel"));
        QVERIFY(caption);
        QCOMPARE(caption->text(), QStringLiteral("Data"));
    }
    for (const auto* name : {"fileSave", "fileSaveAs", "editUndo", "editRedo", "editCopy", "editPaste"}) {
        auto* action = window.findChild<QAction*>(QString::fromLatin1(name));
        QVERIFY(action);
        QCOMPARE(homeActions.count(action), 1);
    }
}

void DesktopShellTests::sourceExportSharesOneAction() {
    penta::MainWindow window(false, nullptr, false);
    auto* file = window.findChild<QMenu*>(QStringLiteral("studioFileMenu"));
    auto* action = window.findChild<QAction*>(QStringLiteral("fileExportCode"));
    QVERIFY(file && action);
    QCOMPARE(file->actions().count(action), 1);
    QVERIFY(!action->isEnabled());

    auto* shell = window.desktopShell();
    shell->setRibbonMode(true);
    auto* ribbon = shell->toolstrip();
    ribbon->setCurrentPage(0);
    const auto* pages = ribbon->findChild<QStackedWidget*>(QStringLiteral("toolstripBody"));
    QVERIFY(pages && pages->currentWidget());
    QList<QToolButton*> exports;
    for(auto* button : pages->currentWidget()->findChildren<QToolButton*>())
        if(button->defaultAction()==action)exports.append(button);
    QCOMPARE(exports.size(), 1);
    QCOMPARE(exports.front()->text(), QStringLiteral("Export"));
    QVERIFY(exports.front()->menu()==nullptr);
}

void DesktopShellTests::ribbonViewExposesClassicAndLocation() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QVERIFY(QDir(directory.path()).mkdir(QStringLiteral("models")));
    const auto models=directory.filePath(QStringLiteral("models"));
    QFile script(QDir(models).filePath(QStringLiteral("location-example.p")));
    QVERIFY(script.open(QIODevice::WriteOnly));
    QVERIFY(script.write("display(123456);\n")>0);
    script.close();
    QFile data(QDir(models).filePath(QStringLiteral("observations.csv")));
    QVERIFY(data.open(QIODevice::WriteOnly));
    QVERIFY(data.write("12,34\n")>0);
    data.close();

    penta::MainWindow window(false,nullptr,false);
    QString error;
    QVERIFY2(window.createProjectAt(directory.path(),QStringLiteral("Fixture"),&error),qPrintable(error));
    const auto manifest=window.activeProject()->manifestPath;
    const auto processDirectory=QDir::currentPath();
    window.resize(1150,700);
    window.show();

    auto* shell=window.desktopShell();
    auto* tools=window.findChild<QToolBar*>(QStringLiteral("locationToolbar"));
    auto* location=tools?static_cast<LocationBar*>(tools->findChild<QWidget*>(QStringLiteral("locationBar"))):nullptr;
    auto* showLocation=window.findChild<QAction*>(QStringLiteral("viewLocationBar"));
    auto* editLocation=window.findChild<QAction*>(QStringLiteral("viewEditLocation"));
    QVERIFY(location&&showLocation&&editLocation);
    QTRY_VERIFY(tools->isVisible());
    QVERIFY(QDir(location->location())==QFileInfo(manifest).dir());

    shell->setRibbonMode(true);
    auto* ribbon=shell->toolstrip();
    auto* tabs=ribbon->tabBar();
    const QStringList expectedTabs{QStringLiteral("Home"),QStringLiteral("Compute"),QStringLiteral("Modelling"),
                                   QStringLiteral("Figures"),QStringLiteral("View"),QStringLiteral("Help")};
    QStringList actualTabs;
    for(int i=0;i<tabs->count();++i)actualTabs.append(tabs->tabText(i));
    QCOMPARE(actualTabs,expectedTabs);
    ribbon->setCurrentPage(expectedTabs.indexOf(QStringLiteral("View")));
    QToolButton* classicButton=nullptr;
    for(auto* button:ribbon->findChildren<QToolButton*>())
        if(button->defaultAction()==shell->classicAction())classicButton=button;
    QVERIFY(classicButton);
    QTRY_VERIFY(classicButton->isVisible());
    QVERIFY(tools->isVisible());
    classicButton->click();
    QVERIFY(!shell->ribbonMode());
    QVERIFY(tools->isVisible());

    showLocation->trigger();
    QVERIFY(!tools->isVisible());
    editLocation->trigger();
    QVERIFY(tools->isVisible());
    QVERIFY(location->pathEditor()->isVisible());
    QVERIFY(location->navigate(models));
    QVERIFY(QDir(location->location())==QDir(models));
    QCOMPARE(window.activeProject()->manifestPath,manifest);
    QVERIFY(location->back());
    QVERIFY(QDir(location->location())==QFileInfo(manifest).dir());
    QVERIFY(location->forward());
    QVERIFY(!location->navigate(QDir(models).filePath(QStringLiteral("missing"))));
    QVERIFY(QDir(location->location())==QDir(models));
    QCOMPARE(QDir::currentPath(),processDirectory);
    QTRY_VERIFY(!window.isWorking());
    QVERIFY2(window.submitCommand(QStringLiteral("run location-example.p"),&error),qPrintable(error));
    QTRY_VERIFY(!window.isWorking());
    QVERIFY(window.resultsText().contains(QStringLiteral("123456")));
    QVERIFY2(window.submitCommand(QStringLiteral("matrix y=readmatrix(\"observations.csv\"); assert(y(2)==34);"),&error),qPrintable(error));
    QTRY_VERIFY(!window.isWorking());
    QCOMPARE(window.problemCount(),0);
}

void DesktopShellTests::editorFontIsSharedAndPersisted() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QSettings defaultSettings(QSettings::IniFormat,QSettings::UserScope,
                                    QStringLiteral("Pentarnion"),QStringLiteral("Workbench"));
    struct RestoreSettingsPath {
        QString previous;
        ~RestoreSettingsPath() { QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,previous); }
    } restore{QFileInfo(defaultSettings.fileName()).dir().absoluteFilePath(QStringLiteral(".."))};
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,directory.filePath(QStringLiteral("settings")));
    QSettings preferences(QSettings::IniFormat,QSettings::UserScope,
                          QStringLiteral("Pentarnion"),QStringLiteral("Workbench"));
    preferences.setValue(QStringLiteral("editor/fontSize"),16);
    preferences.sync();

    // A system font may retain a named regular style after setBold().
    // Choose an actual installed face that the dialog can select.
    const auto selected = [] {
        for (const auto& family : QFontDatabase::families(QFontDatabase::Latin)) {
            for (const auto& style : QFontDatabase::styles(family)) {
                if (!QFontDatabase::isSmoothlyScalable(family, style)) continue;
                const auto face = QFontDatabase::font(family, style, 19);
                if (face.bold()) return face;
            }
        }
        return QFont();
    }();
    QVERIFY2(selected.bold(), "The test requires an installed scalable bold font.");
    {
        penta::MainWindow window(true,nullptr,false);
        QVERIFY2(window.createProjectAt(directory.path(),QStringLiteral("FontFixture")), "Could not open a source fixture.");
        window.show();
        auto* editor=window.currentEditor();
        QVERIFY(editor);
        QCOMPARE(editor->font().pointSize(),16);
        QCOMPARE(window.commandWindow()->font().pointSize(),16);

        auto* choice=window.findChild<QAction*>(QStringLiteral("viewFontSize"));
        auto* view=window.findChild<QMenu*>(QStringLiteral("studioViewMenu"));
        QVERIFY(choice && view && view->actions().contains(choice));
        window.desktopShell()->setRibbonMode(true);
        auto* ribbon=window.desktopShell()->toolstrip();
        ribbon->setCurrentPage(4);
        bool present=false;
        for (auto* button : ribbon->findChildren<QToolButton*>())
            present=present||button->defaultAction()==choice;
        QVERIFY(present);

        if (penta::worksheet::enabled) {
            auto* newSheet=window.findChild<QAction*>(QStringLiteral("fileNewWorksheet"));
            QVERIFY(newSheet);
            newSheet->trigger();
            auto* sheet=window.currentWorksheet();
            QVERIFY(sheet);
            QCOMPARE(sheet->activeEditor()->document()->defaultFont().pointSize(),16);
        }
        bool opened=false;
        QTimer::singleShot(0,&window,[&] {
            if (auto* dialog=window.findChild<QFontDialog*>()) {
                opened=true;
                dialog->setCurrentFont(selected);
                dialog->accept();
            }
        });
        choice->trigger();
        QVERIFY(opened);
        QCOMPARE(editor->font().pointSize(),19);
        QVERIFY(editor->font().bold());
        QCOMPARE(window.commandWindow()->font().pointSize(),19);
        QVERIFY(window.commandWindow()->font().bold());
        if (auto* sheet=window.currentWorksheet()) {
            const auto font=sheet->activeEditor()->document()->defaultFont();
            QCOMPARE(font.pointSize(),19);
            QVERIFY(font.bold());
        }
        preferences.sync();
        const auto saved=preferences.value(QStringLiteral("editor/font")).value<QFont>();
        QCOMPARE(saved.pointSize(),19);
        QVERIFY(saved.bold());
    }
    penta::MainWindow reopened(true,nullptr,false);
    QCOMPARE(reopened.commandWindow()->font().pointSize(),19);
    QVERIFY(reopened.commandWindow()->font().bold());
    auto* reset=reopened.findChild<QAction*>(QStringLiteral("viewResetFont"));
    QVERIFY(reset);
    reset->trigger();
    QCOMPARE(reopened.commandWindow()->font().pointSize(),11);
}

void DesktopShellTests::modesShareActionsAndKeepSource() {
    QMainWindow window;auto* source=new QPlainTextEdit(&window);
    source->setPlainText(QStringLiteral("pentarnion p = 1 + i;"));window.setCentralWidget(source);
    auto* menu=window.menuBar()->addMenu(QStringLiteral("File"));
    auto* run=menu->addAction(QStringLiteral("Run File"));run->setShortcut(Qt::Key_F5);
    auto* tools=window.addToolBar(QStringLiteral("Run"));tools->setObjectName(QStringLiteral("runToolbar"));tools->addAction(run);
    int runs=0;QObject::connect(run,&QAction::triggered,&window,[&]{++runs;});
    QPointer<QPlainTextEdit> retained=source;QPointer<QMenuBar> originalMenu=window.menuBar();
    auto* shell=new DesktopShell(&window);shell->registerClassicToolbar(tools);
    auto* button=shell->addCommand(QStringLiteral("Home"),QStringLiteral("Execution"),run,true);
    QVERIFY(button);QCOMPARE(button->defaultAction(),run);shell->restorePreferences();
    window.resize(900,600);window.show();QCoreApplication::processEvents();
    shell->setRibbonMode(true);QVERIFY(shell->ribbonMode());QVERIFY(originalMenu->isHidden());QVERIFY(tools->isHidden());
    button->click();QCOMPARE(runs,1);QCOMPARE(window.actions().count(run),1);
    run->setEnabled(false);QVERIFY(!button->isEnabled());button->click();QCOMPARE(runs,1);
    run->setEnabled(true);shell->setRibbonMode(false);QVERIFY(!shell->ribbonMode());QVERIFY(!originalMenu->isHidden());QVERIFY(!tools->isHidden());
    QCOMPARE(originalMenu.data(),shell->classicMenuBar());QCOMPARE(retained.data(),source);
    QCOMPARE(source->toPlainText(),QStringLiteral("pentarnion p = 1 + i;"));
    QCOMPARE(run->shortcut(),QKeySequence(Qt::Key_F5));
    tools->hide();shell->setRibbonMode(true);shell->setRibbonMode(false);QVERIFY(tools->isHidden());
}

void DesktopShellTests::preferencesRestorePresentationWithoutExecutingCommands() {
    QTemporaryDir directory;QVERIFY(directory.isValid());
    QSettings preferences(directory.filePath(QStringLiteral("desktop.ini")),QSettings::IniFormat);
    {
        QMainWindow window;auto* view=window.menuBar()->addMenu(QStringLiteral("View"));
        auto* shell=new DesktopShell(&window,&preferences);shell->attachViewMenu(view);
        shell->addPage(QStringLiteral("Home"));shell->addPage(QStringLiteral("Figures"));shell->restorePreferences();
        shell->setRibbonMode(true);shell->toolstrip()->setCurrentPage(1);
        shell->toolstrip()->setDisplayMode(Toolstrip::RibbonDisplay::TabsOnly);shell->savePreferences();
    }
    preferences.sync();QCOMPARE(preferences.status(),QSettings::NoError);
    QMainWindow restored;auto* shell=new DesktopShell(&restored,&preferences);
    auto* run=new QAction(QStringLiteral("Run File"),&restored);int runs=0;
    QObject::connect(run,&QAction::triggered,&restored,[&]{++runs;});
    shell->addCommand(QStringLiteral("Home"),QStringLiteral("Execution"),run);
    shell->addPage(QStringLiteral("Figures"));shell->restorePreferences();
    QVERIFY(shell->ribbonMode());QCOMPARE(shell->toolstrip()->currentPage(),1);
    QCOMPARE(shell->toolstrip()->displayMode(),Toolstrip::RibbonDisplay::TabsOnly);QCOMPARE(runs,0);
    shell->setRibbonMode(false);QCOMPARE(preferences.value(QStringLiteral("interface/mode")).toString(),QStringLiteral("classic"));
    shell->toolstrip()->setDisplayMode(Toolstrip::RibbonDisplay::AutoHide);
    QCOMPARE(shell->toolstrip()->displayMode(),Toolstrip::RibbonDisplay::TabsOnly);

    preferences.setValue(QStringLiteral("interface/pageName"), QStringLiteral("Data"));
    preferences.setValue(QStringLiteral("interface/page"), 2);
    shell->restorePreferences();
    QCOMPARE(shell->toolstrip()->currentPage(), 0);
    QCOMPARE(runs, 0);
}

void DesktopShellTests::preferencesRestoreCollapsedAndHiddenDockControllers() {
    if(QGuiApplication::platformName()!=QStringLiteral("offscreen"))QSKIP("Dock persistence regression runs offscreen only.");
    QTemporaryDir directory;QVERIFY(directory.isValid());
    QSettings preferences(directory.filePath(QStringLiteral("docks.ini")),QSettings::IniFormat);
    QByteArray nativeState;
    {
        QMainWindow window;window.setCentralWidget(new QLabel(QStringLiteral("source"),&window));
        auto* project=new QDockWidget(QStringLiteral("Project"),&window);project->setObjectName(QStringLiteral("projectDock"));
        project->setWidget(new QLabel(QStringLiteral("retained project"),project));window.addDockWidget(Qt::LeftDockWidgetArea,project);
        auto* command=new QDockWidget(QStringLiteral("Command Window"),&window);command->setObjectName(QStringLiteral("commandDock"));
        command->setWidget(new QLabel(QStringLiteral("retained output"),command));window.addDockWidget(Qt::BottomDockWidgetArea,command);
        auto* shell=new DesktopShell(&window,&preferences);shell->addPage(QStringLiteral("Home"));
        auto* projectController=shell->registerDock(project,QStringLiteral("project"),false,false);
        auto* commandController=shell->registerDock(command,QStringLiteral("command"),false,false);
        shell->restorePreferences();window.resize(600,400);window.show();QCoreApplication::processEvents();
        projectController->collapse();commandController->setPanelVisible(false);
        nativeState=window.saveState();shell->savePreferences();
        QVERIFY(preferences.contains(QStringLiteral("interface/docks/projectDockController")));
        QVERIFY(preferences.contains(QStringLiteral("interface/docks/commandDockController")));
    }
    QMainWindow restored;restored.setCentralWidget(new QLabel(QStringLiteral("new source"),&restored));
    auto* project=new QDockWidget(QStringLiteral("Project"),&restored);project->setObjectName(QStringLiteral("projectDock"));
    auto* contents=new QLabel(QStringLiteral("retained project"),project);project->setWidget(contents);restored.addDockWidget(Qt::LeftDockWidgetArea,project);
    auto* command=new QDockWidget(QStringLiteral("Command Window"),&restored);command->setObjectName(QStringLiteral("commandDock"));
    command->setWidget(new QLabel(QStringLiteral("retained output"),command));restored.addDockWidget(Qt::BottomDockWidgetArea,command);
    auto* shell=new DesktopShell(&restored,&preferences);shell->addPage(QStringLiteral("Home"));
    auto* projectController=shell->registerDock(project,QStringLiteral("project"),false,false);
    auto* commandController=shell->registerDock(command,QStringLiteral("command"),false,false);
    QVERIFY(restored.restoreState(nativeState));shell->restorePreferences();
    QVERIFY(projectController->isCollapsed());QVERIFY(!projectController->rail()->isHidden());QVERIFY(project->isHidden());
    QVERIFY(!commandController->panelVisible());QVERIFY(command->isHidden());QVERIFY(commandController->rail()->isHidden());
    auto* restore=projectController->rail()->findChild<QToolButton*>(QStringLiteral("projectDockRestore"));QVERIFY(restore);restore->click();
    QVERIFY(!projectController->isCollapsed());QVERIFY(!project->isHidden());QCOMPARE(project->widget(),contents);
    QCOMPARE(contents->text(),QStringLiteral("retained project"));QVERIFY(!commandController->panelVisible());
}

void DesktopShellTests::defaultLayoutRetainsDocumentsAndInterface() {
    QMainWindow window;auto* source=new QPlainTextEdit(&window);source->setPlainText(QStringLiteral("unsaved source"));window.setCentralWidget(source);
    auto* project=new QDockWidget(QStringLiteral("Project"),&window);project->setObjectName(QStringLiteral("projectDock"));
    auto* contents=new QLabel(QStringLiteral("Original project tree"),project);project->setWidget(contents);window.addDockWidget(Qt::LeftDockWidgetArea,project);
    auto* shell=new DesktopShell(&window);shell->addPage(QStringLiteral("Home"));
    auto* controller=shell->registerDock(project,QStringLiteral("project"),false,false);QVERIFY(controller);
    shell->restorePreferences();window.resize(900,600);window.show();QCoreApplication::processEvents();
    shell->captureDefaultLayout();QPointer<QWidget> retained=project->widget();controller->collapse();QVERIFY(controller->isCollapsed());
    shell->setRibbonMode(true);source->appendPlainText(QStringLiteral("new draft"));
    QVERIFY(shell->restoreDefaultLayout());QVERIFY(shell->ribbonMode());QVERIFY(!controller->isCollapsed());
    QCOMPARE(project->widget(),retained.data());QCOMPARE(source->toPlainText(),QStringLiteral("unsaved source\nnew draft"));
    QVERIFY(!project->isHidden());
}

void DesktopShellTests::paneStylingPreservesContentPalette() {
    QMainWindow window;auto* dock=new QDockWidget(QStringLiteral("Command Window"),&window);dock->setObjectName(QStringLiteral("resultsDock"));
    auto* output=new QPlainTextEdit(dock);auto palette=output->palette();palette.setColor(QPalette::Text,Qt::black);palette.setColor(QPalette::Base,Qt::white);output->setPalette(palette);
    output->setPlainText(QStringLiteral(">> display(p);"));dock->setWidget(output);window.addDockWidget(Qt::BottomDockWidgetArea,dock);
    installStudioPaneHover(&window);window.show();QCoreApplication::processEvents();
    QEvent entering(QEvent::Enter);QApplication::sendEvent(output,&entering);QTest::qWait(100);
    QCOMPARE(output->palette().color(QPalette::Text),QColor(Qt::black));
    QCOMPARE(output->palette().color(QPalette::Base),QColor(Qt::white));
    QCOMPARE(output->toPlainText(),QStringLiteral(">> display(p);"));
}

void DesktopShellTests::aboutInspectsCadToolsWithoutLoadingThem() {
    AboutDialog dialog;
    auto* tabs = dialog.findChild<QTabWidget*>(QStringLiteral("aboutTabs"));
    auto* overview = dialog.findChild<QTreeWidget*>(QStringLiteral("aboutOverview"));
    auto* libraries = dialog.findChild<QTreeWidget*>(QStringLiteral("aboutLibraries"));
    auto* notices = dialog.findChild<QTreeWidget*>(QStringLiteral("aboutLicenseFiles"));
    auto* page = dialog.findChild<QWidget*>(QStringLiteral("aboutNativeModules"));
    auto* modules = dialog.findChild<QTreeWidget*>(QStringLiteral("nativeModulesTree"));
    auto* load = dialog.findChild<QPushButton*>(QStringLiteral("loadSelectedModule"));
    QVERIFY(tabs && overview && libraries && notices && page && modules && load);
    for (auto feature:{"Object-Oriented Programming","Parallel Computing","Symbolic Computing","Multiphysics Modelling",
                       "Special Functions","Machine Learning","Signal Processing","Statistics","Interpolation and Approximation"})
        QVERIFY2(!overview->findItems(QString::fromLatin1(feature),Qt::MatchExactly).isEmpty(),feature);
    QCOMPARE(notices->topLevelItemCount(), 0);
    QCOMPARE(modules->topLevelItemCount(), 0);
#if defined(PENTA_BUILD_CAD) && PENTA_BUILD_CAD
    constexpr bool enabled = true;
#else
    constexpr bool enabled = false;
#endif
    QCOMPARE(!overview->findItems(QStringLiteral("Geometry and Meshing"), Qt::MatchExactly).isEmpty(), enabled);
    tabs->setCurrentWidget(overview);
    dialog.show();
    QCoreApplication::processEvents();
    const int height=std::min(555,dialog.screen()->availableGeometry().height()-60);
    QCOMPARE(dialog.height(),height);
    QCOMPARE(dialog.minimumHeight(),dialog.maximumHeight());
    auto* scroll=overview->verticalScrollBar();
    QTRY_VERIFY(scroll->isVisible() && scroll->maximum()>0);
    QCOMPARE(overview->verticalScrollMode(),QAbstractItemView::ScrollPerPixel);
    const auto screenshots=qEnvironmentVariable("PENTA_BUILDER_SCREENSHOTS");
    if (!screenshots.isEmpty())
        QVERIFY(dialog.grab().save(QDir(screenshots).filePath("studio-overview.png")));
    auto* last=new QTreeWidgetItem(overview,{QStringLiteral("Future area"),QStringLiteral("Additional feature")});
    overview->scrollToItem(last,QAbstractItemView::PositionAtBottom);
    QTRY_VERIFY(scroll->value()>0 && overview->viewport()->rect().contains(overview->visualItemRect(last).center()));
    QCOMPARE(dialog.height(),height);
    delete last;
    overview->scrollToBottom();
    auto* end=overview->topLevelItem(overview->topLevelItemCount()-1);
    QTRY_VERIFY(overview->viewport()->rect().contains(overview->visualItemRect(end).center()));
    QCOMPARE(dialog.height(),height);
    if (!screenshots.isEmpty())
        QVERIFY(dialog.grab().save(QDir(screenshots).filePath("studio-overview-bottom.png")));
    for (const auto& label : {QStringLiteral("OpenCASCADE"), QStringLiteral("Gmsh")})
        QCOMPARE(!libraries->findItems(label, Qt::MatchStartsWith).isEmpty(), enabled);

    tabs->setCurrentWidget(page);
    QTRY_VERIFY(modules->topLevelItemCount() > 0);
    for (const auto& name : {QStringLiteral("opencascade"), QStringLiteral("gmsh")}) {
        const auto rows = modules->findItems(name, Qt::MatchExactly);
        QCOMPARE(rows.size(), 1);
        modules->setCurrentItem(rows.first());
        QVERIFY(!load->isEnabled());
        const auto info = penta::runtime::loadModule(name.toStdString());
        QCOMPARE(info.available, enabled);
        QVERIFY(!info.loaded && info.abi == 0);
        QCOMPARE(rows.first()->text(1), enabled ? QStringLiteral("available") : QStringLiteral("disabled"));
    }
    modules->setCurrentItem(modules->topLevelItem(0));
    QVERIFY(load->isEnabled());
    QVERIFY(penta::runtime::execute("record all=module_info();assert(all.opencascade.loaded==0);"
                                    "assert(all.gmsh.loaded==0);").ok());
    QCOMPARE(notices->topLevelItemCount(), 0);
#if defined(Q_OS_WIN) && defined(PENTA_BUILD_CAD) && PENTA_BUILD_CAD
#ifdef __MINGW32__
    QVERIFY(!libraries->findItems(QStringLiteral("oneTBB"), Qt::MatchExactly).isEmpty());
    QVERIFY(!libraries->findItems(QStringLiteral("MinGW-w64 / GCC"), Qt::MatchExactly).isEmpty());
#endif
    for (int i = 0; i < tabs->count(); ++i)
        if (tabs->widget(i)->isAncestorOf(notices))
            tabs->setCurrentIndex(i);
    QTRY_VERIFY(notices->topLevelItemCount() > 0);
    for (const auto& label : {QStringLiteral("OpenCASCADE / LICENSE_LGPL_21.txt"),
                              QStringLiteral("OpenCASCADE / OCCT_LGPL_EXCEPTION.txt"),
                              QStringLiteral("Gmsh / LICENSE.txt"),
                              QStringLiteral("Gmsh / licenses/hxt_LICENSE.txt")})
        QCOMPARE(notices->findItems(label, Qt::MatchExactly).size(), 1);
    const QDir staged(QCoreApplication::applicationDirPath()+"/licenses/cad-runtime");
    for (const auto& file : {QStringLiteral("oneTBB/LICENSE"), QStringLiteral("libwinpthread/COPYING"),
                             QStringLiteral("libgcc/COPYING.RUNTIME"), QStringLiteral("libstdc++/COPYING3")}) {
        if (staged.exists(file))
            QCOMPARE(notices->findItems("CAD runtime / "+file, Qt::MatchExactly).size(), 1);
    }
#endif
}

void DesktopShellTests::compactAboutPreservesAttributionAndLocalNotices() {
    QTemporaryDir directory;QVERIFY(directory.isValid());QFile notice(directory.filePath(QStringLiteral("LICENSE.txt")));
    QVERIFY(notice.open(QIODevice::WriteOnly));notice.write("Retained licence fixture.\n");notice.close();
    AboutOptions options;options.version=QStringLiteral("0.2-test");options.licenseRoots={directory.path()};
    AboutDialog dialog(nullptr,options);
    auto* tabs=dialog.findChild<QTabWidget*>(QStringLiteral("aboutTabs"));QVERIFY(tabs);QCOMPARE(tabs->count(),7);
    QCOMPARE(tabs->tabText(0),QStringLiteral("Authors"));
    QCOMPARE(dialog.findChild<QLabel*>(QStringLiteral("aboutAuthor1Name"))->text(),QStringLiteral("Dr Alireza Poshtkohi"));
    QTextDocument firstEmail;firstEmail.setHtml(dialog.findChild<QLabel*>(QStringLiteral("aboutAuthor1Email"))->text());QCOMPARE(firstEmail.toPlainText(),QStringLiteral("a.poshtkohi@herts.ac.uk"));
    QCOMPARE(dialog.findChild<QLabel*>(QStringLiteral("aboutAuthor2Name"))->text(),QString::fromUtf8("Dr Susanne Pumplün"));
    QTextDocument secondEmail;secondEmail.setHtml(dialog.findChild<QLabel*>(QStringLiteral("aboutAuthor2Email"))->text());QCOMPARE(secondEmail.toPlainText(),QStringLiteral("Susanne.Pumpluen@nottingham.ac.uk"));
    auto* tagline = dialog.findChild<QLabel*>(QStringLiteral("aboutTagline"));
    QVERIFY(tagline);
    QCOMPARE(tagline->text(), QStringLiteral("Algebra, scientific computing, visualisation and multiphysics modelling"));
    auto* overview=dialog.findChild<QTreeWidget*>(QStringLiteral("aboutOverview"));QVERIFY(overview);
    for(int i=0;i<overview->topLevelItemCount();++i)QVERIFY(overview->topLevelItem(i)->text(1).size()<100);
    auto* text=dialog.findChild<QPlainTextEdit*>(QStringLiteral("aboutLicenseText"));QVERIFY(text);QVERIFY(text->isReadOnly());
    QVERIFY(text->toPlainText().isEmpty());
    QCOMPARE(studioCopyrightText(2026),QString::fromUtf8("© 2026 Alireza Poshtkohi and Susanne Pumplün"));
    auto* qtNotice=dialog.findChild<QLabel*>(QStringLiteral("aboutQtNotice"));QVERIFY(qtNotice);
    int licencesIndex = -1;
    for (int index = 0; index < tabs->count(); ++index)
        if (tabs->widget(index)->isAncestorOf(qtNotice))
            licencesIndex = index;
    QVERIFY(licencesIndex >= 0);
    QCOMPARE(tabs->tabText(licencesIndex), QStringLiteral("Licences"));
    tabs->setCurrentIndex(licencesIndex);
    QTRY_COMPARE(text->toPlainText(),QStringLiteral("Retained licence fixture.\n"));
    QVERIFY(studioCopyrightText(2028).contains(QString::fromUtf8("2026–2028")));
    auto* website=dialog.findChild<QLabel*>(QStringLiteral("aboutWebsite"));QVERIFY(website);
    QTextDocument websiteText;websiteText.setHtml(website->text());QCOMPARE(websiteText.toPlainText(),QStringLiteral("pentarnion.com"));
    QVERIFY(website->text().contains(QStringLiteral("href=\"https://pentarnion.com\"")));QVERIFY(website->openExternalLinks());
    QVERIFY(website->textInteractionFlags().testFlag(Qt::LinksAccessibleByKeyboard));
    QCOMPARE(website->accessibleName(),QStringLiteral("Pentarnion website"));
}

void DesktopShellTests::featureInventoryIsAvailableFromAbout() {
    penta::MainWindow window(false, nullptr, false);
    window.resize(1150, 700);
    window.show();

    auto* aboutAction = window.findChild<QAction*>(QStringLiteral("helpAbout"));
    auto* updateAction = window.findChild<QAction*>(QStringLiteral("helpCheckUpdates"));
    auto* copilotAction = window.findChild<QAction*>(QStringLiteral("viewCopilot"));
    auto* helpMenu = window.findChild<QMenu*>(QStringLiteral("studioHelpMenu"));
    auto* viewMenu = window.findChild<QMenu*>(QStringLiteral("studioViewMenu"));
    QVERIFY(aboutAction && updateAction && copilotAction && helpMenu && viewMenu);
    const QList<QAction*> documentationActions{
        window.findChild<QAction*>(QStringLiteral("helpContext")),
        window.findChild<QAction*>(QStringLiteral("helpSearch")),
        window.findChild<QAction*>(QStringLiteral("helpLanguageReference")),
        window.findChild<QAction*>(QStringLiteral("helpSymbolicComputing")),
    };
    QVERIFY(!documentationActions.contains(nullptr));
    const QList<QAction*> studioActions{updateAction, aboutAction};
    const auto expectedHelpActions = documentationActions + studioActions;
    auto listsFeatureInventory = [](const QList<QAction*>& actions) {
        for (const auto* action : actions) {
            const auto label = action->text().remove(QLatin1Char('&'));
            if (label.contains(QStringLiteral("Feature Rules"), Qt::CaseInsensitive) ||
                label.contains(QStringLiteral("Native Modules"), Qt::CaseInsensitive))
                return true;
        }
        return false;
    };

    auto* shell = window.desktopShell();
    shell->setRibbonMode(false);
    auto classicHelpActions = helpMenu->actions();
    classicHelpActions.removeIf([](const QAction* action) { return action->isSeparator(); });
    QCOMPARE(classicHelpActions, expectedHelpActions);
    QVERIFY(!helpMenu->actions().contains(copilotAction));
    QVERIFY(!listsFeatureInventory(helpMenu->actions()));
    QVERIFY(viewMenu->actions().contains(copilotAction));
    QVERIFY(!window.findChild<QDockWidget*>(QStringLiteral("featureRulesDock")));

    shell->setRibbonMode(true);
    auto* ribbon = shell->toolstrip();
    auto* ribbonTabs = ribbon->tabBar();
    auto* body = ribbon->findChild<QStackedWidget*>(QStringLiteral("toolstripBody"));
    QVERIFY(body);
    QStringList pages;
    for (int index = 0; index < ribbonTabs->count(); ++index)
        pages.append(ribbonTabs->tabText(index));
    const int helpIndex = pages.indexOf(QStringLiteral("Help"));
    const int viewIndex = pages.indexOf(QStringLiteral("View"));
    QVERIFY(helpIndex >= 0 && viewIndex >= 0);

    auto pageActions = [ribbon, body](int index) {
        ribbon->setCurrentPage(index);
        QList<QAction*> actions;
        for (const auto* button : body->currentWidget()->findChildren<QToolButton*>())
            if (auto* action = button->defaultAction())
                actions.append(action);
        return actions;
    };
    const auto helpActions = pageActions(helpIndex);
    QCOMPARE(helpActions, expectedHelpActions);
    const auto groups = body->currentWidget()->findChildren<QMenu*>(
        QStringLiteral("toolstripGroupMenu"), Qt::FindDirectChildrenOnly);
    QCOMPARE(groups.size(), 2);
    QCOMPARE(groups.at(0)->title(), QStringLiteral("Documentation"));
    QCOMPARE(groups.at(0)->actions(), documentationActions);
    QCOMPARE(groups.at(1)->title(), QStringLiteral("Studio"));
    QCOMPARE(groups.at(1)->actions(), studioActions);
    QVERIFY(!helpActions.contains(copilotAction));
    QVERIFY(!listsFeatureInventory(helpActions));
    QVERIFY(pageActions(viewIndex).contains(copilotAction));

    const auto aboutWindows=[] {
        QList<QDialog*> windows;
        for (auto* widget:QApplication::topLevelWidgets())
            if (auto* info=qobject_cast<QDialog*>(widget);info && info->isVisible() &&
                info->objectName()==QStringLiteral("aboutStudio")) windows.append(info);
        return windows;
    };
    ribbon->setDisplayMode(Toolstrip::RibbonDisplay::TabsOnly);
    QTest::mouseClick(ribbonTabs,Qt::LeftButton,Qt::NoModifier,ribbonTabs->tabRect(helpIndex).center());
    QTRY_VERIFY(ribbon->popupVisible());
    QToolButton* aboutButton=nullptr;
    for (auto* button:body->currentWidget()->findChildren<QToolButton*>())
        if (button->defaultAction()==aboutAction && button->isVisible()) aboutButton=button;
    QVERIFY(aboutButton);
    QTest::mouseClick(aboutButton,Qt::LeftButton);
    QTRY_COMPARE(aboutWindows().size(),1);
    const auto opened=aboutWindows();
    auto* dialog=opened.front();
    QVERIFY(!ribbon->popupVisible());
    QVERIFY(!QApplication::activePopupWidget());
    QCOMPARE(QApplication::activeModalWidget(),static_cast<QWidget*>(dialog));
    QCOMPARE(dialog->parentWidget(),static_cast<QWidget*>(&window));
    QCOMPARE(dialog->windowModality(),Qt::ApplicationModal);
    QCOMPARE(dialog->windowType(),Qt::Dialog);
    QVERIFY(dialog->windowHandle());
    QCOMPARE(dialog->windowHandle()->transientParent(),window.windowHandle());
    QVERIFY(!dialog->hasHeightForWidth());

    // Use the window-system entry points so the modal event routing applies.
    auto* command=window.commandWindow();
    const auto input=window.consoleInput();
    const auto commandPoint=command->viewport()->mapTo(&window,command->viewport()->rect().center());
    QTest::mouseClick(window.windowHandle(),Qt::LeftButton,Qt::NoModifier,commandPoint);
    QTest::keyClick(window.windowHandle(),Qt::Key_2);
    QCOMPARE(window.consoleInput(),input);
    aboutAction->trigger();
    QCoreApplication::processEvents();
    QCOMPARE(aboutWindows(),opened);
    const QSize initialSize = dialog->size();
    QCOMPARE(dialog->minimumSize(), initialSize);
    QCOMPARE(dialog->maximumSize(), initialSize);
    dialog->resize(initialSize + QSize(200, 200));
    QCOMPARE(dialog->size(), initialSize);
    dialog->resize(initialSize - QSize(100, 100));
    QCOMPARE(dialog->size(), initialSize);
    QVERIFY(dialog->windowFlags().testFlag(Qt::WindowCloseButtonHint));
    QVERIFY(!dialog->windowFlags().testFlag(Qt::WindowMaximizeButtonHint));
    QVERIFY(!dialog->windowFlags().testFlag(Qt::WindowMinimizeButtonHint));
    auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("aboutTabs"));
    auto* rulesPage = dialog->findChild<QWidget*>(QStringLiteral("aboutFeatureRules"));
    auto* modulesPage = dialog->findChild<QWidget*>(QStringLiteral("aboutNativeModules"));
    QVERIFY(tabs && rulesPage && modulesPage);
    QCOMPARE(tabs->tabText(tabs->indexOf(rulesPage)), QStringLiteral("Feature Rules"));
    QCOMPARE(tabs->tabText(tabs->indexOf(modulesPage)), QStringLiteral("Native Modules"));
    auto* rules = rulesPage->findChild<QTreeWidget*>(QStringLiteral("featureRulesTree"));
    auto* modules = modulesPage->findChild<QTreeWidget*>(QStringLiteral("nativeModulesTree"));
    QVERIFY(rules && modules);
    QCOMPARE(rules->topLevelItemCount(), 0);
    QCOMPARE(modules->topLevelItemCount(), 0);
    for(int index=0;index<tabs->count();++index) {
        const auto before=dialog->pos();
        tabs->setCurrentIndex(index);
        QCoreApplication::processEvents();
        QCOMPARE(dialog->size(),initialSize);
        QCOMPARE(dialog->pos(),before);
        QVERIFY(!dialog->hasHeightForWidth());
        const auto moved=before+(index%2==0 ? QPoint(17,11) : QPoint(-17,-11));
        dialog->move(moved);
        QTRY_COMPARE(dialog->pos(),moved);
        QCOMPARE(dialog->size(),initialSize);
        QVERIFY(!dialog->isMaximized());
    }
    dialog->showMaximized();
    QTRY_VERIFY(!dialog->isMaximized());
    QCOMPARE(dialog->size(),initialSize);
    tabs->setCurrentWidget(modulesPage);
    QVERIFY(modulesPage->isVisible());
    QVERIFY(dialog->rect().contains(tabs->geometry()));
    QCOMPARE(dialog->size(), initialSize);

    QTRY_VERIFY(rules->topLevelItemCount() > 0);
    QTRY_VERIFY(!modules->findItems(QStringLiteral("ml"), Qt::MatchExactly).isEmpty());
    QVERIFY(!modules->findItems(QStringLiteral("lean"), Qt::MatchExactly).isEmpty());
    const QPointer<QDialog> lifetime(dialog);
    auto* buttons=dialog->findChild<QDialogButtonBox*>(QStringLiteral("aboutButtons"));
    QVERIFY(buttons && buttons->button(QDialogButtonBox::Close));
    QTest::mouseClick(buttons->button(QDialogButtonBox::Close),Qt::LeftButton);
    QTRY_VERIFY(lifetime.isNull());
    QVERIFY(!QApplication::activeModalWidget());
    QTest::mouseClick(command->viewport(),Qt::LeftButton);
    QTest::keyClicks(command,QStringLiteral("2+3"));
    QCOMPARE(window.consoleInput(),input+QStringLiteral("2+3"));

    aboutAction->trigger();
    QTRY_COMPARE(aboutWindows().size(),1);
    const QPointer<QDialog> reopened(aboutWindows().front());
    QTest::keyClick(reopened.data(),Qt::Key_Escape);
    QTRY_VERIFY(reopened.isNull());
    QVERIFY(!QApplication::activeModalWidget());
    QVERIFY(window.close());
}

void DesktopShellTests::semanticFileIconsUsePentarnionTypes() {
    QCOMPARE(projectIconKind(QFileInfo(QStringLiteral("example.p"))),ProjectIconKind::Model);
    QCOMPARE(projectIconKind(QFileInfo(QStringLiteral("project.pprj"))),ProjectIconKind::Project);
    QCOMPARE(projectIconKind(QFileInfo(QStringLiteral("measurements.xlsx"))),ProjectIconKind::Spreadsheet);
    const auto source=projectKindIcon(ProjectIconKind::Model);const auto sheet=projectKindIcon(ProjectIconKind::Spreadsheet);
    QVERIFY(!source.isNull());QVERIFY(!sheet.isNull());QVERIFY(source.cacheKey()!=sheet.cacheKey());
}

void DesktopShellTests::figureGroupsRetainViewsAcrossSplitsTabsAndFloats() {
    QMainWindow window;auto* host=new FigureGroupHost(&window);window.setCentralWidget(host);
    auto* first=new QPlainTextEdit;first->setPlainText(QStringLiteral("retained first scientific view"));
    auto* second=new QPlainTextEdit;second->setPlainText(QStringLiteral("retained second scientific view"));
    second->setProperty("sceneIdentity",QStringLiteral("immutable-figure-batch"));QPointer<QWidget> retained=second;
    QVERIFY(host->addFigure(1,QStringLiteral("Time series"),first));QVERIFY(host->addFigure(2,QStringLiteral("Trajectory"),second));
    QWidget rejected;QVERIFY(!host->addFigure(2,QStringLiteral("Duplicate"),&rejected));QVERIFY(rejected.parentWidget()==nullptr);
    window.resize(1000,650);window.show();QCoreApplication::processEvents();
    auto* firstDock=host->dockWidget(1);auto* secondDock=host->dockWidget(2);QVERIFY(firstDock);QVERIFY(secondDock);
    QVERIFY(host->splitFigure(1,2,Qt::Horizontal));QVERIFY(!host->tabifiedDockWidgets(firstDock).contains(secondDock));
    QVERIFY(host->tabifyFigures(1,2));QVERIFY(host->tabifiedDockWidgets(firstDock).contains(secondDock));
    QList<QPair<int,bool>> transitions;host->dockedChanged=[&](int id,bool docked){transitions.push_back({id,docked});};
    QVERIFY(host->floatFigure(2));QVERIFY(secondDock->isFloating());QVERIFY(transitions.contains({2,false}));
    QVERIFY(host->splitFigure(1,2,Qt::Vertical));QVERIFY(!secondDock->isFloating());QVERIFY(transitions.contains({2,true}));
    QCOMPARE(host->figureWidget(2),retained.data());QCOMPARE(second->toPlainText(),QStringLiteral("retained second scientific view"));
    QCOMPARE(second->property("sceneIdentity").toString(),QStringLiteral("immutable-figure-batch"));
    int closing=0;host->closeRequested=[&](int id){closing=id;};secondDock->close();
    QTRY_COMPARE(closing,2);QVERIFY(retained);QVERIFY(host->containsFigure(2));
    auto* removed=host->takeFigure(2);QCOMPARE(removed,retained.data());QVERIFY(removed->isHidden());QVERIFY(removed->parentWidget()==nullptr);
    QCOMPARE(host->count(),1);QVERIFY(host->containsFigure(1));QCOMPARE(first->toPlainText(),QStringLiteral("retained first scientific view"));
    delete removed;QVERIFY(retained.isNull());
}

void DesktopShellTests::figureGroupLayoutRestorePreservesViews() {
    FigureGroupHost host;auto* first=new QLabel(QStringLiteral("first"));auto* second=new QLabel(QStringLiteral("second"));auto* third=new QLabel(QStringLiteral("third"));
    QVERIFY(host.addFigure(1,QStringLiteral("One"),first));QVERIFY(host.addFigure(2,QStringLiteral("Two"),second));QVERIFY(host.addFigure(3,QStringLiteral("Three"),third));
    QVERIFY(host.splitFigure(1,2,Qt::Horizontal));QVERIFY(host.splitFigure(2,3,Qt::Vertical));
    const auto layout=host.saveState(7);QVERIFY(!layout.isEmpty());host.showTabs();
    QVERIFY(host.tabifiedDockWidgets(host.dockWidget(1)).contains(host.dockWidget(3)));
    QVERIFY(host.restoreState(layout,7));
    QVERIFY(!host.tabifiedDockWidgets(host.dockWidget(1)).contains(host.dockWidget(2)));
    QCOMPARE(host.figureWidget(1),first);QCOMPARE(host.figureWidget(2),second);QCOMPARE(host.figureWidget(3),third);
    QVERIFY(host.setCurrentFigure(3));
    int selected=0,selectionChanges=0;host.selected=[&](int id){selected=id;++selectionChanges;};
    QVERIFY(QMetaObject::invokeMethod(&host,"tabifiedDockWidgetActivated",Qt::DirectConnection,Q_ARG(QDockWidget*,host.dockWidget(1))));
    QCOMPARE(host.currentFigure(),1);QCOMPARE(selected,1);QCOMPARE(selectionChanges,1);
    QVERIFY(QMetaObject::invokeMethod(&host,"tabifiedDockWidgetActivated",Qt::DirectConnection,Q_ARG(QDockWidget*,host.dockWidget(1))));
    QCOMPARE(selectionChanges,1);
    QVERIFY(!host.restoreState(QByteArrayLiteral("invalid figure layout"),7));
    QCOMPARE(host.count(),3);QCOMPARE(first->text(),QStringLiteral("first"));QCOMPARE(second->text(),QStringLiteral("second"));
}

void DesktopShellTests::queuedCloseDoesNotCloseAReplacementFigure() {
    if(QGuiApplication::platformName()!=QStringLiteral("offscreen"))QSKIP("Lifecycle regression runs offscreen only.");
    FigureGroupHost host;auto* original=new QLabel(QStringLiteral("original"));
    QVERIFY(host.addFigure(1,QStringLiteral("Original"),original));
    int closes=0;host.closeRequested=[&](int id){QCOMPARE(id,1);++closes;};
    QCloseEvent staleClose;QApplication::sendEvent(host.dockWidget(1),&staleClose);
    QCOMPARE(host.takeFigure(1),original);delete original;
    auto* replacement=new QLabel(QStringLiteral("replacement"));
    QVERIFY(host.addFigure(1,QStringLiteral("Replacement"),replacement));
    QCoreApplication::processEvents();QCOMPARE(closes,0);
    QCOMPARE(host.figureWidget(1),replacement);
    QCloseEvent currentClose;QApplication::sendEvent(host.dockWidget(1),&currentClose);
    QTRY_COMPARE(closes,1);QCOMPARE(host.figureWidget(1),replacement);
}

void DesktopShellTests::normalFigureArrangementsRetainFloatingFrames() {
    if(QGuiApplication::platformName()!=QStringLiteral("offscreen"))QSKIP("Arrangement regression runs offscreen only.");
    QTemporaryDir directory;QVERIFY(directory.isValid());penta::FigureManager figures(nullptr,false);
    penta::runtime::FigureAction one;one.kind=penta::runtime::FigureActionKind::Select;one.figure=1;
    auto two=one;two.figure=2;figures.apply({one,two});figures.showTabs();
    const auto path=directory.filePath(QStringLiteral("arrangement.json"));QString error;
    auto savedObject=[&]{QFile file(path);if(!file.open(QIODevice::ReadOnly))return QJsonObject{};return QJsonDocument::fromJson(file.readAll()).object();};
    auto writeObject=[&](const QJsonObject& object){QFile file(path);if(!file.open(QIODevice::WriteOnly|QIODevice::Truncate))return false;const auto bytes=QJsonDocument(object).toJson();return file.write(bytes)==bytes.size();};
    QVERIFY2(figures.saveFigureArrangement(path,&error),qPrintable(error));
    QVERIFY(!savedObject().value(QStringLiteral("tiled")).toBool());QVERIFY(!savedObject().contains(QStringLiteral("tiles")));
    QVERIFY2(figures.loadFigureArrangement(path,&error),qPrintable(error));
    QVERIFY(figures.undockFigure(2,&error));
    if(auto* frame=figures.findChild<QWidget*>(QStringLiteral("floatingFigure2")))frame->resize(320,240);
    QVERIFY2(figures.saveFigureArrangement(path,&error),qPrintable(error));const auto valid=savedObject();
    QCOMPARE(valid.value(QStringLiteral("dockedFigures")).toArray(),QJsonArray{1});
    QCOMPARE(valid.value(QStringLiteral("floatingFrames")).toArray().size(),1);
    QVERIFY(figures.dockFigure(2,&error));QVERIFY2(figures.loadFigureArrangement(path,&error),qPrintable(error));
    QVERIFY(figures.figureState(1)->docked);QVERIFY(!figures.figureState(2)->docked);
    auto invalid=valid;auto frames=invalid.value(QStringLiteral("floatingFrames")).toArray();
    auto frame=frames.at(0).toObject();frame.insert(QStringLiteral("id"),1);frames[0]=frame;
    invalid.insert(QStringLiteral("floatingFrames"),frames);QVERIFY(writeObject(invalid));
    QVERIFY(!figures.loadFigureArrangement(path,&error));QVERIFY(figures.figureState(1)->docked);QVERIFY(!figures.figureState(2)->docked);
    invalid=valid;frames=invalid.value(QStringLiteral("floatingFrames")).toArray();frame=frames.at(0).toObject();
    frame.insert(QStringLiteral("geometry"),QString::fromLatin1(QByteArrayLiteral("invalid Qt geometry").toBase64()));frames[0]=frame;
    invalid.insert(QStringLiteral("floatingFrames"),frames);QVERIFY(writeObject(invalid));
    QVERIFY(!figures.loadFigureArrangement(path,&error));QVERIFY(figures.figureState(1)->docked);QVERIFY(!figures.figureState(2)->docked);
    QVERIFY(figures.tileStudio(1,2,&error));QVERIFY(figures.undockFigure(2,&error));
    QVERIFY(figures.saveFigureArrangement(path,&error));const auto tiled=savedObject();
    const auto cells=tiled.value(QStringLiteral("tiles")).toObject().value(QStringLiteral("placements")).toArray();
    QCOMPARE(cells.size(),1);QCOMPARE(cells.at(0).toObject().value(QStringLiteral("id")).toInt(),1);
    figures.showTabs();QVERIFY(figures.dockFigure(2,&error));QVERIFY2(figures.loadFigureArrangement(path,&error),qPrintable(error));
    QVERIFY(figures.figureState(1)->docked);QVERIFY(!figures.figureState(2)->docked);
    QVERIFY(figures.undockFigure(1,&error));QVERIFY(figures.saveFigureArrangement(path,&error));
    QVERIFY(!savedObject().contains(QStringLiteral("tiles")));
    QVERIFY(figures.dockFigure(1,&error));QVERIFY(figures.dockFigure(2,&error));
    QVERIFY2(figures.loadFigureArrangement(path,&error),qPrintable(error));
    QVERIFY(!figures.figureState(1)->docked);QVERIFY(!figures.figureState(2)->docked);
}

void DesktopShellTests::independentFigureControllerReturnsTheOriginalView() {
    QTabWidget tabs;auto* view=new QPlainTextEdit;view->setPlainText(QStringLiteral("unchanged figure state"));
    tabs.addTab(view,QStringLiteral("Figure one"));FigureDockController controller(view,QStringLiteral("Figure one"),QStringLiteral("testDockToggle"));
    tabs.resize(500,400);tabs.show();QCoreApplication::processEvents();
    QVERIFY(controller.undock(false));QVERIFY(controller.isUndocked());QVERIFY(tabs.widget(0)!=view);
    QVERIFY(controller.dock());QVERIFY(!controller.isUndocked());QCOMPARE(tabs.widget(0),view);
    QCOMPARE(view->toPlainText(),QStringLiteral("unchanged figure state"));
}

void DesktopShellTests::websiteLinkImmediatelyPrecedesParallelWorkerIndicator() {
    penta::MainWindow window(false);auto* status=window.statusBar();
    auto* website=status->findChild<QLabel*>(QStringLiteral("studioWebsiteLink"));
    auto* workers=status->findChild<QWidget*>(QStringLiteral("parallelPoolIndicator"));QVERIFY(website&&workers);
    QTextDocument label;label.setHtml(website->text());QCOMPARE(label.toPlainText(),QStringLiteral("pentarnion.com"));
    QVERIFY(website->text().contains(QStringLiteral("href=\"https://pentarnion.com\"")));QVERIFY(website->openExternalLinks());
    QCOMPARE(website->textInteractionFlags(),Qt::TextInteractionFlags(Qt::LinksAccessibleByMouse|Qt::LinksAccessibleByKeyboard));
    QCOMPARE(website->accessibleName(),QStringLiteral("Pentarnion website"));QCOMPARE(website->toolTip(),QStringLiteral("Pentarnion website"));
    QList<QWidget*> orderedWidgets;
    const auto collect=[&](auto&& self,QLayout* layout)->void{if(!layout)return;for(int index=0;index<layout->count();++index){auto* item=layout->itemAt(index);if(auto* widget=item->widget())orderedWidgets.append(widget);else if(auto* nested=item->layout())self(self,nested);}};
    collect(collect,status->layout());const auto websiteIndex=orderedWidgets.indexOf(website);QVERIFY(websiteIndex>=0);QCOMPARE(orderedWidgets.indexOf(workers),websiteIndex+1);
}

PENTA_OFFSCREEN_TEST_MAIN(DesktopShellTests)
#include "desktop_shell_tests.moc"
