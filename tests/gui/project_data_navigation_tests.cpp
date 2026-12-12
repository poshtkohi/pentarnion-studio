#include "offscreen_test_bootstrap.hpp"
#include "ide/main_window.hpp"
#include "ide/document.hpp"
#include "ide/editor_widget.hpp"
#include "ide/project_zip.hpp"
#include "ide/syntax_highlighter.hpp"
#include "ide/worksheet_editor.hpp"
#include "ide/worksheet_format.hpp"
#include "ide/workbook/workbook_document.hpp"
#include "ide/desktop/project_file_icons.hpp"

#include <QAction>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QImage>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QMessageBox>
#include <QPointer>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextLayout>
#include <QTimer>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QUrl>
#include <QtTest>
#include <minizip/unzip.h>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <minizip/iowin32.h>
#endif
#include <atomic>
#include <filesystem>
#include <memory>

using namespace penta;
namespace {
bool writeBytes(const QString& path,const QByteArray& bytes){
    QFile file(path);
    return file.open(QIODevice::WriteOnly)&&file.write(bytes)==bytes.size();
}
QByteArray readBytes(const QString& path){
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly))return {};
    return file.readAll();
}
QTreeWidgetItem* itemAt(QTreeWidget* tree,const QString& relative){
    for(QTreeWidgetItemIterator it(tree);*it;++it)
        if((*it)->data(0,Qt::UserRole).toString()==relative)return *it;
    return nullptr;
}
QAction* action(MainWindow& window,const QString& name){return window.findChild<QAction*>(name);}

QTextCharFormat highlightedFormat(const QTextDocument& document, const QString& token) {
    const auto cursor = document.find(token, 0, QTextDocument::FindCaseSensitively);
    if (cursor.isNull()) return {};
    const auto block = document.findBlock(cursor.selectionStart());
    const auto offset = cursor.selectionStart() - block.position();
    for (const auto& range : block.layout()->formats())
        if (offset >= range.start && offset < range.start + range.length)
            return range.format;
    return {};
}

struct ZipEntry {
    QByteArray contents;
    bool utf8 = false;
};

QHash<QString, ZipEntry> readZip(const QString& path) {
#ifdef Q_OS_WIN
    zlib_filefunc64_def functions{};
    fill_win32_filefunc64W(&functions);
    const auto native = QDir::toNativeSeparators(path).toStdWString();
    const auto input = unzOpen2_64(native.c_str(), &functions);
#else
    const auto input = unzOpen64(QFile::encodeName(path).constData());
#endif
    const std::unique_ptr<void, decltype(&unzClose)> archive(input, unzClose);
    if (!archive) return {};
    QHash<QString, ZipEntry> entries;
    int entry = unzGoToFirstFile(archive.get());
    for (; entry == UNZ_OK; entry = unzGoToNextFile(archive.get())) {
        unz_file_info64 info{};
        if (unzGetCurrentFileInfo64(archive.get(), &info, nullptr, 0, nullptr, 0, nullptr, 0) != UNZ_OK ||
            info.size_filename > 4096 || info.uncompressed_size > 1'048'576) return {};
        QByteArray name(static_cast<qsizetype>(info.size_filename + 1), '\0');
        if (unzGetCurrentFileInfo64(archive.get(), &info, name.data(), static_cast<uLong>(name.size()),
                                   nullptr, 0, nullptr, 0) != UNZ_OK ||
            unzOpenCurrentFile(archive.get()) != UNZ_OK) return {};
        QByteArray contents;
        char buffer[4096];
        int count;
        while ((count = unzReadCurrentFile(archive.get(), buffer, sizeof buffer)) > 0)
            contents.append(buffer, count);
        const int closeStatus = unzCloseCurrentFile(archive.get());
        if (count < 0 || closeStatus != UNZ_OK ||
            contents.size() != static_cast<qsizetype>(info.uncompressed_size)) return {};
        name.chop(1);
        const QString decoded = QString::fromUtf8(name);
        if (entries.contains(decoded)) return {};
        entries.insert(decoded, {contents, (info.flag & (1U << 11)) != 0});
    }
    return entry == UNZ_END_OF_LIST_OF_FILE ? entries : QHash<QString, ZipEntry>{};
}

bool setProjectSources(const Project& project, const QJsonArray& sources) {
    auto manifest = QJsonDocument::fromJson(readBytes(project.manifestPath)).object();
    manifest.insert(QStringLiteral("sources"), sources);
    return writeBytes(project.manifestPath, QJsonDocument(manifest).toJson());
}

QByteArray sampleWorksheet() {
    worksheet::Worksheet sheet;
    sheet.id = "project-sheet";
    sheet.gamma = 0.25;
    sheet.cells.push_back({"intro", "## About this worksheet", worksheet::CellKind::Narrative, {}});
    sheet.cells.push_back({"seed", "real shared_seed = 2;\ndisplay(\"worksheet executed\");", worksheet::CellKind::Code, {}});
    sheet.cells.push_back({"result", "real answer = shared_seed + 3;", worksheet::CellKind::Code, {}});
    return QByteArray::fromStdString(worksheet::encode(sheet));
}

class DesktopFileUrlCapture final : public QObject {
    Q_OBJECT
public:
    DesktopFileUrlCapture() {
        QDesktopServices::setUrlHandler(QStringLiteral("file"), this, "capture");
    }
    ~DesktopFileUrlCapture() override {
        QDesktopServices::unsetUrlHandler(QStringLiteral("file"));
    }

    QList<QUrl> urls;

public slots:
    void capture(const QUrl& url) { urls.append(url); }
};
}

class ProjectDataNavigationTests final:public QObject {
    Q_OBJECT
private slots:
    void projectShowsSourcesAndVisibleFilesAndFolders();
    void doubleClickCsvOpensDataWithoutChangingSource();
    void doubleClickMediaOpensInDefaultViewer();
    void folderAndSelectionStateSurviveRefresh();
    void externalProjectTreeChangesFollowFilesystemNotifications();
    void deletedClosedSourceIsMarkedMissingUntilRestored();
    void unregisteredSourcesCannotUseSourceActions();
    void projectContextCreatesTypedDocuments();
    void projectMenuActionsHaveDistinctIcons();
    void projectDiskActionsZipRegularFilesAndFolders();
    void projectDiskActionsTrashOnlySelection();
    void directoryLinksAreNotTraversed();
    void mixedProjectOpensWorksheetAndChecksWithoutExecution();
    void worksheetOnlyProjectKeepsValidStateOnBadDestination();
    void cppSourceAndHeaderUseCppColours();
    void cppBufferCheckNavigatesAndRunBuildsExtension();
};

void ProjectDataNavigationTests::projectShowsSourcesAndVisibleFilesAndFolders(){
    QTemporaryDir temporary;QVERIFY(temporary.isValid());MainWindow window(false,nullptr,false);QString error;
    QVERIFY2(window.createProjectAt(temporary.path(),QStringLiteral("Data navigation"),&error),qPrintable(error));window.configureAutosave(false);
    const QDir project(window.activeProject()->rootPath);
    for(const auto& folder:{"results/nested","results/empty","analysis/models","docs","empty-user-folder","figures","movies",
                            ".user-data",".penta-cache/odes/generated/deeper",".penta-native/callbacks",".git/objects"})
        QVERIFY(project.mkpath(QString::fromLatin1(folder)));
    const QStringList supportFiles{QStringLiteral(".gitignore"),QStringLiteral("README.md"),QStringLiteral("README.txt"),
        QStringLiteral("run-search.ps1"),QStringLiteral("config.json"),QStringLiteral("cache.pprj"),
        QStringLiteral("analysis/options.json"),QStringLiteral("docs/notes.txt"),QStringLiteral("docs/report.pdf"),
        QStringLiteral("input.csv"),QStringLiteral("figures/trajectory.png"),QStringLiteral("movies/evolution.mp4"),
        QStringLiteral(".user-data/hidden.p"),QStringLiteral(".penta-cache/odes/generated/deeper/hidden.p"),
        QStringLiteral(".penta-native/callbacks/hidden.p"),QStringLiteral(".git/objects/hidden.p")};
    for(const auto& path:supportFiles)QVERIFY(writeBytes(project.filePath(path),"test fixture"));
    QVERIFY(writeBytes(project.filePath("results/input.csv"),"x,y\n1,2\n"));
    QVERIFY(writeBytes(project.filePath("results/nested/table.tsv"),"a\tb\n3\t4\n"));
    QVERIFY(writeBytes(project.filePath("results/nested/candidate-000001-validation.json"),"{}"));
    QVERIFY(writeBytes(project.filePath("results/nested/candidate-000001-trajectory-3d.png"),"plot fixture"));
    QVERIFY(writeBytes(project.filePath("analysis/models/check.p"),"display(1);\n"));
    if(worksheet::enabled)QVERIFY(writeBytes(project.filePath("analysis/study.pw"),sampleWorksheet()));
    workbook::WorkbookDocument book;QVERIFY2(book.saveAs(project.filePath("results/book.xlsx"),&error),qPrintable(error));
    QVERIFY2(window.addSource(QStringLiteral("refresh.p"),&error),qPrintable(error));
    auto* tree=window.findChild<QTreeWidget*>("projectTree");QVERIFY(tree);
    for(const auto& path:{"results","results/empty","results/input.csv","results/nested/table.tsv","results/book.xlsx",
                         "results/nested/candidate-000001-validation.json","results/nested/candidate-000001-trajectory-3d.png",
                         "analysis","analysis/models","analysis/models/check.p","main.p","refresh.p",
                         "README.md","README.txt","run-search.ps1","config.json","analysis/options.json","input.csv",
                         "docs","docs/notes.txt","docs/report.pdf","empty-user-folder",
                         "figures","figures/trajectory.png","movies","movies/evolution.mp4"})
        QVERIFY2(itemAt(tree,QString::fromLatin1(path)),path);
    QCOMPARE(tree->topLevelItem(0)->toolTip(0), QDir::toNativeSeparators(project.path()));
    const QString resultsFile = QStringLiteral("results/nested/table.tsv");
    QCOMPARE(itemAt(tree, resultsFile)->toolTip(0), QDir::toNativeSeparators(project.filePath(resultsFile)));
    QCOMPARE(itemAt(tree, resultsFile)->data(0, Qt::UserRole).toString(), resultsFile);
    if(worksheet::enabled)QVERIFY(itemAt(tree,QStringLiteral("analysis/study.pw")));
    for(const auto& path:{"project.pprj","cache.pprj",".gitignore",".user-data",".user-data/hidden.p",
                         ".penta-cache",".penta-cache/odes/generated/deeper/hidden.p",
                         ".penta-native",".penta-native/callbacks/hidden.p",".git",".git/objects/hidden.p"})
        QVERIFY2(!itemAt(tree,QString::fromLatin1(path)),path);
    QVERIFY(!itemAt(tree,"figures")->isExpanded());
    QVERIFY(!itemAt(tree,"movies")->isExpanded());
    QVERIFY(itemAt(tree,"results/empty")->data(0,Qt::UserRole+1).toBool());
    QVERIFY(!itemAt(tree,"results/input.csv")->flags().testFlag(Qt::ItemIsEditable));
    QVERIFY(itemAt(tree,"main.p")->flags().testFlag(Qt::ItemIsEditable));
    using desktop::ProjectIconKind;
    const auto rootIcon=tree->topLevelItem(0)->icon(0);
    QCOMPARE(rootIcon.cacheKey(),desktop::projectKindIcon(ProjectIconKind::ProjectRoot).cacheKey());
    const QSize treeIconSize(16,16);
    const auto rootImage=rootIcon.pixmap(treeIconSize).toImage();
    QVERIFY(!rootImage.isNull());
    for(const auto kind:{ProjectIconKind::Project,ProjectIconKind::Model,ProjectIconKind::File,ProjectIconKind::Folder})
        QVERIFY(rootImage!=desktop::projectKindIcon(kind).pixmap(treeIconSize).toImage());
    QCOMPARE(itemAt(tree,"main.p")->icon(0).cacheKey(),desktop::projectKindIcon(desktop::ProjectIconKind::Model).cacheKey());
    QCOMPARE(itemAt(tree,"results/input.csv")->icon(0).cacheKey(),desktop::projectKindIcon(desktop::ProjectIconKind::Csv).cacheKey());
    QCOMPARE(itemAt(tree,"results/book.xlsx")->icon(0).cacheKey(),desktop::projectKindIcon(desktop::ProjectIconKind::Spreadsheet).cacheKey());
    QVERIFY(!tree->property("pentarnionProjectTreeLimited").toBool());QVERIFY(window.close());
}

void ProjectDataNavigationTests::doubleClickCsvOpensDataWithoutChangingSource(){
    QTemporaryDir temporary;QVERIFY(temporary.isValid());MainWindow window(false,nullptr,false);QString error;
    QVERIFY2(window.createProjectAt(temporary.path(),QStringLiteral("Open scientific data"),&error),qPrintable(error));window.configureAutosave(false);
    const QDir project(window.activeProject()->rootPath);QVERIFY(project.mkpath("reference"));
    const auto csv=project.filePath("reference/input.csv");const QByteArray csvBytes("a,b\n11,22\n");QVERIFY(writeBytes(csv,csvBytes));
    QVERIFY2(window.addSource(QStringLiteral("refresh.p"),&error),qPrintable(error));
    QHash<QString,QByteArray> sources;for(const auto& relative:window.activeProject()->sources)sources.insert(relative,readBytes(project.filePath(relative)));
    const auto registered=window.activeProject()->sources;QPointer<Document> source=window.currentDocument();QVERIFY(source);const auto sourceText=source->text();const int sourceTabs=window.documentCount();
    auto* tree=window.findChild<QTreeWidget*>("projectTree");QVERIFY(tree);auto* item=itemAt(tree,"reference/input.csv");QVERIFY(item);tree->setCurrentItem(item);
    QVERIFY(action(window,"projectRunSource"));QVERIFY(action(window,"projectRenameSource"));
    QVERIFY(!action(window,"projectRunSource")->isEnabled());QVERIFY(!action(window,"projectRenameSource")->isEnabled());
    tree->itemDoubleClicked(item,0);
    auto* document=window.currentWorkbook();QVERIFY(document);QSignalSpy loaded(document,&workbook::WorkbookDocument::loadingFinished);
    QTRY_VERIFY_WITH_TIMEOUT(!document->isLoading(),5000);QVERIFY(document->statusText().contains("input.csv"));
    QCOMPARE(QFileInfo(document->path()).canonicalFilePath(),QFileInfo(csv).canonicalFilePath());QCOMPARE(document->cellText(1,0),QStringLiteral("11"));
    QVERIFY(window.currentDocument()==nullptr);QVERIFY(window.currentEditor()==nullptr);QCOMPARE(window.documentCount(),sourceTabs);
    QVERIFY(!action(window,"runFile")->isEnabled());QVERIFY(!action(window,"projectRunSource")->isEnabled());QVERIFY(!action(window,"projectRenameSource")->isEnabled());
    QVERIFY(source);QCOMPARE(source->text(),sourceText);QVERIFY(!source->isModified());QCOMPARE(window.activeProject()->sources,registered);
    for(auto it=sources.cbegin();it!=sources.cend();++it)QCOMPARE(readBytes(project.filePath(it.key())),it.value());
    QCOMPARE(readBytes(csv),csvBytes);QVERIFY(window.close());
}

void ProjectDataNavigationTests::doubleClickMediaOpensInDefaultViewer() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    MainWindow window(false, nullptr, false);
    QString error;
    QVERIFY2(window.createProjectAt(temporary.path(), QStringLiteral("Open output files"), &error),
             qPrintable(error));
    window.configureAutosave(false);
    const QDir project(window.activeProject()->rootPath);
    QVERIFY(project.mkdir(QStringLiteral("figures")));
    QVERIFY(project.mkdir(QStringLiteral("movies")));
    QVERIFY(project.mkdir(QStringLiteral("docs")));
    const QStringList relativePaths{QStringLiteral("figures/trajectory.png"),
                                    QStringLiteral("movies/evolution.mp4"),
                                    QStringLiteral("docs/report.pdf")};
    for (const auto& relative : relativePaths)
        QVERIFY(writeBytes(project.filePath(relative), QByteArrayLiteral("output fixture")));
    auto* tree = window.findChild<QTreeWidget*>(QStringLiteral("projectTree"));
    QVERIFY(tree);
    QPointer<Document> source = window.currentDocument();
    QVERIFY(source);
    DesktopFileUrlCapture desktop;
    QList<QUrl> expectedUrls;
    for (const auto& relative : relativePaths) {
        QTRY_VERIFY_WITH_TIMEOUT(itemAt(tree, relative), 5000);
        tree->itemDoubleClicked(itemAt(tree, relative), 0);
        expectedUrls.append(QUrl::fromLocalFile(project.filePath(relative)));
    }
    QCOMPARE(desktop.urls, expectedUrls);
    QCOMPARE(window.currentDocument(), source.data());
    QVERIFY(window.close());
}

void ProjectDataNavigationTests::folderAndSelectionStateSurviveRefresh(){
    QTemporaryDir temporary;QVERIFY(temporary.isValid());MainWindow window(false,nullptr,false);QString error;
    QVERIFY(window.createProjectAt(temporary.path(),QStringLiteral("Folder state"),&error));window.configureAutosave(false);const QDir project(window.activeProject()->rootPath);
    QVERIFY(project.mkpath("results/nested"));QVERIFY(project.mkpath("user-empty"));QVERIFY(project.mkpath(".penta-cache/odes"));QVERIFY(writeBytes(project.filePath("results/nested/input.csv"),"1,2\n"));QVERIFY(window.addSource("first.p",&error));
    auto* tree=window.findChild<QTreeWidget*>("projectTree");QVERIFY(tree);auto* data=itemAt(tree,"results");auto* nested=itemAt(tree,"results/nested");QVERIFY(data&&nested);QVERIFY(!data->isExpanded());QVERIFY(!nested->isExpanded());QVERIFY(itemAt(tree,"user-empty"));QVERIFY(!itemAt(tree,"user-empty")->isExpanded());
    data->setExpanded(true);nested->setExpanded(true);tree->setCurrentItem(itemAt(tree,"results/nested/input.csv"));
    QVERIFY2(window.addSource("second.p",&error),qPrintable(error));QVERIFY(itemAt(tree,"results")->isExpanded());QVERIFY(itemAt(tree,"results/nested")->isExpanded());QVERIFY(itemAt(tree,"user-empty"));QVERIFY(!itemAt(tree,".penta-cache"));
    QCOMPARE(tree->currentItem()->data(0,Qt::UserRole).toString(),QStringLiteral("results/nested/input.csv"));
    QVERIFY(window.createProjectAt(temporary.path(),QStringLiteral("Another project"),&error));QVERIFY(tree->topLevelItem(0)->isExpanded());QVERIFY(!itemAt(tree,"results"));QVERIFY(window.close());
}

void ProjectDataNavigationTests::externalProjectTreeChangesFollowFilesystemNotifications() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    int directoryNotifications = 0;
    MainWindow window(false, nullptr, false);
    window.configureAutosave(false);
    QString error;
    QVERIFY2(window.createProjectAt(temporary.path(), QStringLiteral("External tree changes"), &error), qPrintable(error));
    QDir project(window.activeProject()->rootPath);
    auto* tree = window.findChild<QTreeWidget*>(QStringLiteral("projectTree"));
    QVERIFY(tree);
    const auto watchers = window.findChildren<QFileSystemWatcher*>();
    QVERIFY(!watchers.isEmpty());
    for (auto* watcher : watchers)
        connect(watcher, &QFileSystemWatcher::directoryChanged, &window,
                [&directoryNotifications] { ++directoryNotifications; });

    auto* selected = itemAt(tree, QStringLiteral("main.p"));
    QVERIFY(selected);
    tree->setCurrentItem(selected);
    QVERIFY(project.mkpath(QStringLiteral("figures/round-one")));
    QTRY_VERIFY_WITH_TIMEOUT(itemAt(tree, QStringLiteral("figures/round-one")), 5000);
    QVERIFY(directoryNotifications > 0);
    auto* figures = itemAt(tree, QStringLiteral("figures"));
    QVERIFY(figures);
    QVERIFY(!figures->isExpanded());
    figures->setExpanded(true);
    QVERIFY(!itemAt(tree, QStringLiteral("figures/round-one"))->isExpanded());

    // There is no open tab in this collapsed directory. Its change must be
    // delivered even though the root's direct child list stays the same.
    const QString original = QStringLiteral("figures/round-one/trajectory.png");
    const QString renamed = QStringLiteral("figures/round-one/summary.png");
    QVERIFY(writeBytes(project.filePath(original), QByteArrayLiteral("figure fixture")));
    QTRY_VERIFY_WITH_TIMEOUT(itemAt(tree, original), 5000);
    QVERIFY(QFile::rename(project.filePath(original), project.filePath(renamed)));
    QTRY_VERIFY_WITH_TIMEOUT(!itemAt(tree, original) && itemAt(tree, renamed), 5000);
    QVERIFY(itemAt(tree, QStringLiteral("figures"))->isExpanded());
    QVERIFY(!itemAt(tree, QStringLiteral("figures/round-one"))->isExpanded());
    QCOMPARE(tree->currentItem(), itemAt(tree, QStringLiteral("main.p")));

    QVERIFY(project.rename(QStringLiteral("figures/round-one"), QStringLiteral("figures/round-two")));
    const QString moved = QStringLiteral("figures/round-two/summary.png");
    QTRY_VERIFY_WITH_TIMEOUT(!itemAt(tree, QStringLiteral("figures/round-one")) &&
                             !itemAt(tree, renamed) && itemAt(tree, moved), 5000);
    QVERIFY(QFile::remove(project.filePath(moved)));
    QTRY_VERIFY_WITH_TIMEOUT(!itemAt(tree, moved), 5000);
    QVERIFY(itemAt(tree, QStringLiteral("figures/round-two")));
    QVERIFY(project.rmdir(QStringLiteral("figures/round-two")));
    QTRY_VERIFY_WITH_TIMEOUT(!itemAt(tree, QStringLiteral("figures/round-two")), 5000);
    QVERIFY(project.rmdir(QStringLiteral("figures")));
    QTRY_VERIFY_WITH_TIMEOUT(!itemAt(tree, QStringLiteral("figures")), 5000);

    const auto modelFolder = QStringLiteral("models/inputs");
    const auto modelFolderDiskPath = project.filePath(modelFolder);
    QVERIFY(project.mkpath(modelFolder));
    const auto watchingModelFolder = [&] {
        for (auto* watcher : watchers)
            if (watcher->directories().contains(modelFolderDiskPath)) return true;
        return false;
    };
    QTRY_VERIFY_WITH_TIMEOUT(watchingModelFolder() && itemAt(tree, modelFolder), 5000);
    const auto source = modelFolder + QStringLiteral("/model.p");
    QVERIFY(writeBytes(project.filePath(source), "display(1);\n"));
    QTRY_VERIFY_WITH_TIMEOUT(itemAt(tree, source), 5000);
    QVERIFY(QFile::remove(project.filePath(source)));
    QTRY_VERIFY_WITH_TIMEOUT(!itemAt(tree, source), 5000);
    QVERIFY(itemAt(tree, modelFolder));
    QVERIFY(project.rmdir(modelFolder));
    QVERIFY(project.rmdir(QStringLiteral("models")));
    QTRY_VERIFY_WITH_TIMEOUT(!itemAt(tree, modelFolder) && !itemAt(tree, QStringLiteral("models")), 5000);
    QVERIFY(window.close());
}

void ProjectDataNavigationTests::deletedClosedSourceIsMarkedMissingUntilRestored() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    MainWindow window(false, nullptr, false);
    window.configureAutosave(false);
    QString error;
    QVERIFY2(window.createProjectAt(temporary.path(), QStringLiteral("Missing closed source"), &error), qPrintable(error));
    const QString relative = QStringLiteral("models/candidate.p");
    QVERIFY2(window.addSource(relative, &error), qPrintable(error));
    QVERIFY(window.closeAllDocuments());
    const QDir project(window.activeProject()->rootPath);
    const QString path = project.filePath(relative);
    const QString manifest = window.activeProject()->manifestPath;
    const QByteArray sourceBytes = readBytes(path);
    const QByteArray manifestBytes = readBytes(manifest);
    const QStringList sources = window.activeProject()->sources;
    auto* tree = window.findChild<QTreeWidget*>(QStringLiteral("projectTree"));
    QVERIFY(tree && itemAt(tree, relative));
    QCOMPARE(itemAt(tree, relative)->text(0), QStringLiteral("candidate.p"));

    const auto missing = [&] {
        const auto* item = itemAt(tree, relative);
        return item && item->text(0).contains(QStringLiteral("(missing)"));
    };
    QVERIFY(QFile::remove(path));
    QTRY_VERIFY_WITH_TIMEOUT(missing(), 5000);
    tree->setCurrentItem(itemAt(tree, relative));
    QVERIFY(action(window, QStringLiteral("projectRemoveSource")));
    QVERIFY(action(window, QStringLiteral("projectRemoveSource"))->isEnabled());
    QVERIFY(project.rmdir(QStringLiteral("models")));
    QTRY_VERIFY_WITH_TIMEOUT(!itemAt(tree, QStringLiteral("models")) && missing(), 5000);
    QCOMPARE(itemAt(tree, relative)->parent(), tree->topLevelItem(0));

    // Watch a recreated parent before restoring its source, even when the
    // filter has no files to display in the parent yet.
    QVERIFY(project.mkdir(QStringLiteral("models")));
    const auto watchingRestoredParent = [&] {
        for (auto* watcher : window.findChildren<QFileSystemWatcher*>())
            if (watcher->directories().contains(project.filePath(QStringLiteral("models")))) return true;
        return false;
    };
    QTRY_VERIFY_WITH_TIMEOUT(watchingRestoredParent(), 5000);
    QVERIFY(writeBytes(path, sourceBytes));
    QTRY_VERIFY_WITH_TIMEOUT(itemAt(tree, relative) && !missing(), 5000);
    QCOMPARE(itemAt(tree, relative)->text(0), QStringLiteral("candidate.p"));
    QCOMPARE(itemAt(tree, relative)->parent(), itemAt(tree, QStringLiteral("models")));
    QCOMPARE(window.activeProject()->sources, sources);
    QCOMPARE(readBytes(manifest), manifestBytes);
    QVERIFY(window.close());
}

void ProjectDataNavigationTests::unregisteredSourcesCannotUseSourceActions(){
    QTemporaryDir temporary;QVERIFY(temporary.isValid());MainWindow window(false,nullptr,false);QString error;
    QVERIFY(window.createProjectAt(temporary.path(),QStringLiteral("Registered sources"),&error));window.configureAutosave(false);const QDir project(window.activeProject()->rootPath);QVERIFY(writeBytes(project.filePath("loose.p"),"display(99);\n"));QVERIFY(window.addSource("registered.p",&error));
    auto* tree=window.findChild<QTreeWidget*>("projectTree");QVERIFY(tree);
    auto* loose=itemAt(tree,QStringLiteral("loose.p"));QVERIFY(loose);tree->setCurrentItem(loose);
    QVERIFY(!action(window,"projectRunSource")->isEnabled());QVERIFY(!action(window,"projectRenameSource")->isEnabled());
    auto* zip=action(window,QStringLiteral("projectZipItem"));QVERIFY(zip&&zip->isEnabled());
    auto* remove=action(window,QStringLiteral("projectDeleteItem"));QVERIFY(remove&&remove->isEnabled());
    tree->setCurrentItem(itemAt(tree,"registered.p"));QVERIFY(action(window,"projectRunSource")->isEnabled());QVERIFY(action(window,"projectRenameSource")->isEnabled());QVERIFY(window.close());
}

void ProjectDataNavigationTests::projectContextCreatesTypedDocuments() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    MainWindow window(false, nullptr, false);
    window.configureAutosave(false);
    QString error;
    QVERIFY2(window.createProjectAt(temporary.path(), QStringLiteral("Create documents"), &error), qPrintable(error));
    QVERIFY2(window.addSource(QStringLiteral("models/seed.p"), &error), qPrintable(error));
    const QDir project(window.activeProject()->rootPath);
    auto* tree = window.findChild<QTreeWidget*>(QStringLiteral("projectTree"));
    QVERIFY(tree);
    auto* newSource = action(window, QStringLiteral("fileNewSource"));
    auto* newWorksheet = action(window, QStringLiteral("projectNewWorksheetFile"));
    QVERIFY(newSource);
    QCOMPARE(newWorksheet != nullptr, worksheet::enabled);

    window.show();
    tree->expandAll();
    QApplication::processEvents();
    const auto createFrom = [&](const QString& selection, QAction* command, const QString& name,
                                const QString& expectedTitle) {
        auto* item = itemAt(tree, selection);
        QVERIFY(item);
        const auto rect = tree->visualItemRect(item);
        QVERIFY(rect.isValid());
        bool menuHasActions = false;
        bool promptsForName = false;
        QTimer menuTimer;
        menuTimer.setSingleShot(true);
        connect(&menuTimer, &QTimer::timeout, &window, [&] {
            auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
            if (!menu) return;
            menuHasActions = menu->actions().contains(newSource)
                && newSource->text().contains(QStringLiteral("New Source File"))
                && (!newWorksheet || (menu->actions().contains(newWorksheet)
                    && newWorksheet->text().contains(QStringLiteral("New Worksheet File"))));
            menu->close();
            QTimer inputTimer;
            inputTimer.setSingleShot(true);
            connect(&inputTimer, &QTimer::timeout, &window, [&] {
                auto* dialog = qobject_cast<QInputDialog*>(QApplication::activeModalWidget());
                if (!dialog) return;
                promptsForName = dialog->windowTitle() == expectedTitle
                    && dialog->textValue() == QStringLiteral("untitled")
                    && !dialog->labelText().contains(QStringLiteral(".p"));
                dialog->setTextValue(name);
                dialog->accept();
            });
            inputTimer.start(0);
            command->trigger();
        });
        menuTimer.start(0);
        emit tree->customContextMenuRequested(rect.center());
        QVERIFY(menuHasActions);
        QVERIFY(promptsForName);
    };

    createFrom(QStringLiteral("models"), newSource, QStringLiteral("simulation"), QStringLiteral("New Source File"));
    const auto source = QStringLiteral("models/simulation.p");
    QVERIFY(window.activeProject()->sources.contains(source));
    QVERIFY(itemAt(tree, source));
    QVERIFY(QFileInfo::exists(project.filePath(source)));
    QVERIFY(window.currentDocument());
    QCOMPARE(window.currentDocument()->path(), QFileInfo(project.filePath(source)).canonicalFilePath());

    if (newWorksheet) {
        createFrom(source, newWorksheet, QStringLiteral("analysis"), QStringLiteral("New Worksheet File"));
        const auto worksheet = QStringLiteral("models/analysis.pw");
        QVERIFY(window.activeProject()->sources.contains(worksheet));
        QVERIFY(itemAt(tree, worksheet));
        QVERIFY(QFileInfo::exists(project.filePath(worksheet)));
        QVERIFY(window.currentWorksheet());
        QCOMPARE(window.currentWorksheet()->path(), QFileInfo(project.filePath(worksheet)).canonicalFilePath());

        createFrom(worksheet, newSource, QStringLiteral("second.pw"), QStringLiteral("New Source File"));
        QVERIFY(QFileInfo::exists(project.filePath(QStringLiteral("models/second.p"))));
        QVERIFY(!QFileInfo::exists(project.filePath(QStringLiteral("models/second.pw"))));
    }
    QVERIFY(window.close());
}

void ProjectDataNavigationTests::projectMenuActionsHaveDistinctIcons() {
    MainWindow window(false, nullptr, false);
    QList<QImage> icons;
    for (const auto* name : {"projectRenameSource", "projectRemoveSource", "projectDeleteItem",
                             "projectZipItem", "projectShowInExplorer", "projectRefresh"}) {
        const auto* command = action(window, QString::fromLatin1(name));
        QVERIFY2(command, name);
        const auto icon = command->icon().pixmap(QSize(16, 16)).toImage();
        QVERIFY2(!icon.isNull(), name);
        for (const auto& earlier : icons) QVERIFY2(icon != earlier, name);
        icons.append(icon);
    }
    QVERIFY(window.close());
}

void ProjectDataNavigationTests::projectDiskActionsZipRegularFilesAndFolders() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    MainWindow window(false, nullptr, false);
    QString error;
    QVERIFY2(window.createProjectAt(temporary.path(), QStringLiteral("Project ZIP"), &error), qPrintable(error));
    window.configureAutosave(false);
    const QDir project(window.activeProject()->rootPath);
    const QString relative = QStringLiteral("results/nested/α.bin");
    const QByteArray payload("binary\0data", 11);
    QVERIFY(project.mkpath(QStringLiteral("results/nested")));
    QVERIFY(project.mkpath(QStringLiteral("results/empty")));
    QVERIFY(writeBytes(project.filePath(relative), payload));
    const auto manifest = window.activeProject()->manifestPath;
    const auto metadata = readBytes(manifest);
    auto* tree = window.findChild<QTreeWidget*>(QStringLiteral("projectTree"));
    QVERIFY(tree);
    QTRY_VERIFY_WITH_TIMEOUT(itemAt(tree, relative), 5000);
    const auto select = [&](const QString& path) { tree->setCurrentItem(itemAt(tree, path)); };
    auto* zip = action(window, QStringLiteral("projectZipItem"));
    auto* remove = action(window, QStringLiteral("projectDeleteItem"));
    QVERIFY(zip && remove);
    tree->setCurrentItem(tree->topLevelItem(0));
    QVERIFY(!zip->isEnabled() && !remove->isEnabled());
    select(QStringLiteral("results"));
    QVERIFY(zip->isEnabled() && remove->isEnabled());
    select(relative);
    QVERIFY(zip->isEnabled() && remove->isEnabled());

    ProjectDiskItem resolved;
    QVERIFY(!ProjectService::resolveDiskItem(*window.activeProject(), QStringLiteral("../results"),
                                             resolved, &error));
    QVERIFY(!ProjectService::resolveDiskItem(*window.activeProject(), project.relativeFilePath(manifest),
                                             resolved, &error));
    QVERIFY(!ProjectService::resolveDiskItem(*window.activeProject(), QStringLiteral("missing.txt"),
                                             resolved, &error));
    const QString folder = project.filePath(QStringLiteral("results"));
    const QString inside = project.filePath(QStringLiteral("results/inside.zip"));
    QVERIFY(!createProjectZip(folder, inside, &error));
    QVERIFY(!QFileInfo::exists(inside));
    const QString interrupted = project.filePath(QStringLiteral("interrupted.zip"));
    const std::atomic_bool stop{true};
    QVERIFY(!createProjectZip(folder, interrupted, &error, &stop));
    QVERIFY(!QFileInfo::exists(interrupted));

    // Trigger the actual action. A folder picker would fail the test, but
    // reject one if it appears so an old implementation cannot hang.
    bool pickerShown = false;
    QString archiveError;
    QTimer dialogWatcher;
    dialogWatcher.setInterval(5);
    connect(&dialogWatcher, &QTimer::timeout, &window, [&] {
        for (auto* widget : QApplication::topLevelWidgets()) {
            if (!widget->isVisible()) continue;
            if (auto* picker = qobject_cast<QFileDialog*>(widget)) {
                pickerShown = true;
                picker->reject();
            } else if (auto* message = qobject_cast<QMessageBox*>(widget)) {
                archiveError = message->text();
                message->reject();
            }
        }
    });
    dialogWatcher.start();

    select(QStringLiteral("results"));
    zip->trigger();
    const QString destination = project.filePath(QStringLiteral("results.zip"));
    QVERIFY(!pickerShown);
    QVERIFY2(archiveError.isEmpty(), qPrintable(archiveError));
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(destination), 5000);
    const auto entries = readZip(destination);
    QVERIFY(entries.contains(QStringLiteral("results/empty/")));
    QVERIFY(entries.value(QStringLiteral("results/empty/")).contents.isEmpty());
    QVERIFY(entries.contains(relative));
    QCOMPARE(entries.value(relative).contents, payload);
    QVERIFY(entries.value(relative).utf8);
    QTRY_VERIFY_WITH_TIMEOUT(itemAt(tree, QStringLiteral("results.zip")), 5000);
    const auto archive = readBytes(destination);
    QVERIFY(!createProjectZip(folder, destination, &error));
    QCOMPARE(readBytes(destination), archive);
    select(QStringLiteral("results"));
    zip->trigger();
    const QString secondDirectoryArchive = project.filePath(QStringLiteral("results-2.zip"));
    QVERIFY(!pickerShown);
    QVERIFY2(archiveError.isEmpty(), qPrintable(archiveError));
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(secondDirectoryArchive), 5000);
    QCOMPARE(readZip(secondDirectoryArchive).value(relative).contents, payload);
    QCOMPARE(readBytes(destination), archive);

    select(relative);
    zip->trigger();
    const QString single = project.filePath(relative + QStringLiteral(".zip"));
    QVERIFY(!pickerShown);
    QVERIFY2(archiveError.isEmpty(), qPrintable(archiveError));
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(single), 5000);
    const auto singleEntries = readZip(single);
    QCOMPARE(singleEntries.size(), 1);
    QCOMPARE(singleEntries.value(QStringLiteral("α.bin")).contents, payload);
    const auto savedSingle = readBytes(single);
    select(relative);
    zip->trigger();
    const QString secondSingleArchive = project.filePath(QStringLiteral("results/nested/α.bin-2.zip"));
    QVERIFY(!pickerShown);
    QVERIFY2(archiveError.isEmpty(), qPrintable(archiveError));
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(secondSingleArchive), 5000);
    QCOMPARE(readZip(secondSingleArchive).value(QStringLiteral("α.bin")).contents, payload);
    QCOMPARE(readBytes(single), savedSingle);
    dialogWatcher.stop();
    QCOMPARE(readBytes(project.filePath(relative)), payload);
    QCOMPARE(readBytes(manifest), metadata);
    QVERIFY(window.close());
}

void ProjectDataNavigationTests::projectDiskActionsTrashOnlySelection() {
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    if (!QFile::supportsMoveToTrash()) QSKIP("This Qt platform has no trash support.");
#endif
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    MainWindow window(false, nullptr, false);
    QString error;
    QVERIFY2(window.createProjectAt(temporary.path(), QStringLiteral("Trash project item"), &error), qPrintable(error));
    window.configureAutosave(false);
    const QDir project(window.activeProject()->rootPath);
    const QString mainPath = project.filePath(QStringLiteral("main.p"));
    const auto mainBytes = readBytes(mainPath);
    const auto relative = QStringLiteral("results/nested/registered.p");
    QVERIFY2(window.addSource(relative, &error), qPrintable(error));
    QPointer<Document> inside = window.currentDocument();
    QVERIFY(inside);
    const QString unsavedInside = QStringLiteral("display(17);\n");
    inside->textDocument()->setPlainText(unsavedInside);
    inside->textDocument()->setModified(true);
    const auto sources = window.activeProject()->sources;
    const auto manifest = window.activeProject()->manifestPath;
    const auto metadata = readBytes(manifest);
    bool cancelled = false;
    QTimer::singleShot(0, &window, [&] {
        for (auto* widget : QApplication::topLevelWidgets()) {
            auto* prompt = qobject_cast<QMessageBox*>(widget);
            if (prompt && prompt->objectName() == QStringLiteral("dirtyClosePrompt")) {
                cancelled = true;
                prompt->done(QMessageBox::Cancel);
                break;
            }
        }
    });
    QVERIFY(!window.deleteProjectItem(QStringLiteral("results"), &error));
    QVERIFY(cancelled);
    QVERIFY(inside && inside->isModified());
    QCOMPARE(inside->text(), unsavedInside);
    QVERIFY(QFileInfo::exists(project.filePath(relative)));
    QCOMPARE(window.activeProject()->sources, sources);
    QCOMPARE(readBytes(manifest), metadata);
    QVERIFY2(inside->reload(&error), qPrintable(error));

    QVERIFY2(window.openSourcePath(mainPath, &error), qPrintable(error));
    QPointer<Document> unaffected = window.currentDocument();
    QVERIFY(unaffected && unaffected != inside);
    const QString unsavedOutside = QStringLiteral("display(23);\n");
    unaffected->textDocument()->setPlainText(unsavedOutside);
    unaffected->textDocument()->setModified(true);
    const QString dataFile = QStringLiteral("standalone.bin");
    QVERIFY(writeBytes(project.filePath(dataFile), QByteArrayLiteral("temporary data")));
    QVERIFY2(window.deleteProjectItem(dataFile, &error), qPrintable(error));
    QVERIFY(!QFileInfo::exists(project.filePath(dataFile)));
    QVERIFY2(window.deleteProjectItem(QStringLiteral("results"), &error), qPrintable(error));
    QVERIFY(!QFileInfo::exists(project.filePath(QStringLiteral("results"))));
    QVERIFY(!inside);
    QVERIFY(unaffected && unaffected->isModified());
    QCOMPARE(unaffected->text(), unsavedOutside);
    QCOMPARE(readBytes(mainPath), mainBytes);
    QCOMPARE(window.activeProject()->sources, QStringList{QStringLiteral("main.p")});
    Project reopened;
    QVERIFY2(ProjectService::load(manifest, reopened, &error), qPrintable(error));
    QCOMPARE(reopened.sources, window.activeProject()->sources);
    auto* tree = window.findChild<QTreeWidget*>(QStringLiteral("projectTree"));
    QVERIFY(tree && !itemAt(tree, QStringLiteral("results")));
    QVERIFY2(unaffected->reload(&error), qPrintable(error));
    QVERIFY(window.close());
}

void ProjectDataNavigationTests::directoryLinksAreNotTraversed(){
    QTemporaryDir temporary,outside;QVERIFY(temporary.isValid()&&outside.isValid());MainWindow window(false,nullptr,false);QString error;
    QVERIFY(window.createProjectAt(temporary.path(),QStringLiteral("No directory links"),&error));window.configureAutosave(false);QVERIFY(writeBytes(outside.filePath("outside.csv"),"1,2\n"));
    const auto linked=QDir(window.activeProject()->rootPath).filePath("linked-data");std::error_code result;
    std::filesystem::create_directory_symlink(std::filesystem::path(outside.path().toStdU16String()),std::filesystem::path(linked.toStdU16String()),result);
    if(result)QSKIP("Temporary directory links are unavailable on this platform/account.");
    ProjectDiskItem unsafe;
    QVERIFY(!ProjectService::resolveDiskItem(*window.activeProject(), QStringLiteral("linked-data"), unsafe, &error));
    QVERIFY(!ProjectService::resolveDiskItem(*window.activeProject(), QStringLiteral("linked-data/outside.csv"), unsafe, &error));
    const QDir project(window.activeProject()->rootPath);
    QVERIFY(project.mkdir(QStringLiteral("linked-study")));
    QVERIFY(writeBytes(project.filePath(QStringLiteral("linked-study/result.csv")), QByteArrayLiteral("2,3\n")));
    const auto nested = project.filePath(QStringLiteral("linked-study/nested-link"));
    std::filesystem::create_directory_symlink(std::filesystem::path(outside.path().toStdU16String()),
                                               std::filesystem::path(nested.toStdU16String()), result);
    QVERIFY(!result);
    const auto archive = project.filePath(QStringLiteral("linked-study.zip"));
    QVERIFY(!createProjectZip(project.filePath(QStringLiteral("linked-study")), archive, &error));
    QVERIFY(!QFileInfo::exists(archive));
    QVERIFY(window.addSource("refresh.p",&error));auto* tree=window.findChild<QTreeWidget*>("projectTree");QVERIFY(tree);QVERIFY(!itemAt(tree,"linked-data"));QVERIFY(!itemAt(tree,"linked-data/outside.csv"));QCOMPARE(readBytes(outside.filePath("outside.csv")),QByteArray("1,2\n"));QVERIFY(window.close());
}

void ProjectDataNavigationTests::mixedProjectOpensWorksheetAndChecksWithoutExecution() {
    if (!worksheet::enabled) QSKIP("Worksheet support is disabled.");
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    Project candidate;
    QString error;
    QVERIFY2(ProjectService::create(temporary.path(), QStringLiteral("Mixed documents"), candidate, &error), qPrintable(error));
    const QDir project(candidate.rootPath);
    const auto worksheetPath = project.filePath(QStringLiteral("study.pw"));
    QVERIFY(writeBytes(worksheetPath, sampleWorksheet()));
    QVERIFY(setProjectSources(candidate, {QStringLiteral("study.pw"), QStringLiteral("main.p")}));

    MainWindow window(false, nullptr, false);
    window.configureAutosave(false);
    QSignalSpy finished(&window, &MainWindow::workFinished);
    QVERIFY2(window.openProjectPath(candidate.manifestPath, &error), qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(), 5000);
    auto* sheet = window.currentWorksheet();
    QVERIFY(sheet);
    QVERIFY(window.currentDocument() == nullptr);
    QCOMPARE(sheet->path(), QFileInfo(worksheetPath).canonicalFilePath());
    QCOMPARE(window.activeProject()->sources, QStringList({QStringLiteral("study.pw"), QStringLiteral("main.p")}));
    auto* tree = window.findChild<QTreeWidget*>(QStringLiteral("projectTree"));
    QVERIFY(tree);
    int copies = 0;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if ((*it)->data(0, Qt::UserRole).toString() == QStringLiteral("study.pw")) ++copies;
    QCOMPARE(copies, 1);
    auto* sheetItem = itemAt(tree, QStringLiteral("study.pw"));
    QVERIFY(sheetItem);
    tree->setCurrentItem(sheetItem);
    QVERIFY(action(window, QStringLiteral("projectRunSource"))->isEnabled());

    const auto beforeCheck = finished.size();
    QVERIFY2(window.checkProject(&error), qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(), 5000);
    QCOMPARE(finished.size(), beforeCheck + 1);
    QVERIFY(!finished.last().at(1).toBool());
    QCOMPARE(window.problemCount(), 0);
    for (const auto& event : finished) QVERIFY(!event.front().toBool());
    QVERIFY(!window.resultsText().contains(QStringLiteral("worksheet executed")));

    QVERIFY(!window.renameProjectSource(QStringLiteral("study.pw"), QStringLiteral("different-kind.p"), &error));
    QVERIFY2(window.renameProjectSource(QStringLiteral("study.pw"), QStringLiteral("notes.pw"), &error), qPrintable(error));
    QCOMPARE(window.currentWorksheet(), sheet);
    QCOMPARE(sheet->path(), QFileInfo(project.filePath(QStringLiteral("notes.pw"))).canonicalFilePath());
    QVERIFY(itemAt(tree, QStringLiteral("notes.pw")));
    QVERIFY(!itemAt(tree, QStringLiteral("study.pw")));
    auto* scriptItem = itemAt(tree, QStringLiteral("main.p"));
    QVERIFY(scriptItem);
    tree->itemDoubleClicked(scriptItem, 0);
    QVERIFY(window.currentDocument());
    QVERIFY(window.closeAllDocuments());
    const auto beforeClosedCheck = finished.size();
    QVERIFY2(window.checkProject(&error), qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(), 5000);
    QCOMPARE(finished.size(), beforeClosedCheck + 1);
    QVERIFY(!finished.last().at(1).toBool());
    QCOMPARE(window.problemCount(), 0);
    QVERIFY(window.currentWorksheet() == nullptr);
    QVERIFY2(window.removeProjectSource(QStringLiteral("notes.pw"), true, &error), qPrintable(error));
    QVERIFY(!QFileInfo::exists(project.filePath(QStringLiteral("notes.pw"))));
    QVERIFY(window.close());
}

void ProjectDataNavigationTests::worksheetOnlyProjectKeepsValidStateOnBadDestination() {
    if (!worksheet::enabled) QSKIP("Worksheet support is disabled.");
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    Project candidate, malformed;
    QString error;
    QVERIFY2(ProjectService::create(temporary.path(), QStringLiteral("Worksheet only"), candidate, &error), qPrintable(error));
    const QDir project(candidate.rootPath);
    QVERIFY(writeBytes(project.filePath(QStringLiteral("only.pw")), sampleWorksheet()));
    QVERIFY(setProjectSources(candidate, {QStringLiteral("only.pw")}));

    MainWindow window(false, nullptr, false);
    QVERIFY2(window.openProjectPath(candidate.manifestPath, &error), qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(), 5000);
    QCOMPARE(window.activeProject()->sources, QStringList({QStringLiteral("only.pw")}));
    auto* original = window.currentWorksheet();
    QVERIFY(original);
    QVERIFY2(ProjectService::create(temporary.path(), QStringLiteral("Malformed replacement"), malformed, &error), qPrintable(error));
    QVERIFY(writeBytes(QDir(malformed.rootPath).filePath(QStringLiteral("bad.pw")), "{bad json"));
    QVERIFY(setProjectSources(malformed, {QStringLiteral("bad.pw")}));
    QVERIFY(!window.openProjectPath(malformed.manifestPath, &error));
    QVERIFY(!error.isEmpty());
    QCOMPARE(window.activeProject()->manifestPath, candidate.manifestPath);
    QCOMPARE(window.currentWorksheet(), original);
    QVERIFY(window.close());
}

void ProjectDataNavigationTests::cppSourceAndHeaderUseCppColours() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QDir folder(temporary.path());
    const QByteArray implementation = R"cpp(#include <vector>  // State history
#include "orbit.hpp"

namespace orbit {

std::vector<double> advance(const std::vector<double>& previous, double step) {
    auto samples = previous;
    for (auto& coordinate : samples) {
        coordinate += step;
    }
    return samples;
}

}  // namespace orbit
)cpp";
    const QByteArray declaration = R"cpp(#pragma once
#include <vector>  // State history

#define ORBIT_VERSION 2

namespace orbit {

struct OrbitState {
    std::vector<double> coordinates;
    double time = 0.0;
};

using History = std::vector<OrbitState>;
inline constexpr auto description = "Recorded orbit";

}  // namespace orbit
)cpp";
    const QString artifacts = qEnvironmentVariable("PENTA_QA_ARTIFACT_DIR");
    MainWindow window(false, nullptr, false);
    window.configureAutosave(false);
    if (!artifacts.isEmpty()) {
        QVERIFY(QDir().mkpath(artifacts));
        window.resize(1460, 780);
        window.show();
    }
    for (const auto name : {"orbit.cpp", "orbit.cc", "orbit.cxx", "orbit.h", "orbit.hpp", "orbit.hxx"}) {
        const auto filename = QString::fromLatin1(name);
        const auto path = folder.filePath(filename);
        const bool isHeader = QFileInfo(filename).suffix().startsWith(QLatin1Char('h'));
        QVERIFY(writeBytes(path, isHeader ? declaration : implementation));
        QString error;
        QVERIFY2(window.openSourcePath(path, &error), qPrintable(error));
        auto* editor = window.currentEditor();
        QVERIFY(editor && editor->isCppMode());
        editor->syntaxHighlighter()->rehighlight();
        const auto format = [&](const char* token) {
            return highlightedFormat(*editor->document(), QString::fromLatin1(token));
        };
        const auto style = [&](const char* token) {
            return format(token).property(SyntaxHighlighter::styleProperty).toInt();
        };
        QCOMPARE(style("#include"), static_cast<int>(SyntaxStyle::CppDirective));
        QCOMPARE(style("<vector>"), static_cast<int>(SyntaxStyle::CppHeader));
        QCOMPARE(style("// State"), static_cast<int>(SyntaxStyle::Comment));
        QCOMPARE(style("std::"), static_cast<int>(SyntaxStyle::CppLibrary));
        QCOMPARE(style("double"), static_cast<int>(SyntaxStyle::Keyword));
        QCOMPARE(format("double").fontWeight(), static_cast<int>(QFont::Bold));
        QVERIFY(format("#include").foreground().color() != format("double").foreground().color());
        QVERIFY(format("std::").foreground().color() != format("double").foreground().color());
        if (isHeader) {
            QCOMPARE(style("ORBIT_VERSION"), static_cast<int>(SyntaxStyle::CppMacro));
            QCOMPARE(style("OrbitState"), static_cast<int>(SyntaxStyle::CppType));
            QCOMPARE(style("Recorded orbit"), static_cast<int>(SyntaxStyle::String));
            QCOMPARE(style("0.0"), static_cast<int>(SyntaxStyle::Number));
            QVERIFY(format("Recorded orbit").foreground().color() != format("0.0").foreground().color());
        } else {
            QCOMPARE(style("\"orbit.hpp\""), static_cast<int>(SyntaxStyle::CppHeader));
            QCOMPARE(style("samples"), 0);
            QCOMPARE(style("+="), static_cast<int>(SyntaxStyle::Operator));
            QVERIFY(format("<vector>").foreground().color() != format("+=").foreground().color());
        }
        if (!artifacts.isEmpty() && (filename == QStringLiteral("orbit.cpp") || filename == QStringLiteral("orbit.hpp"))) {
            QCoreApplication::processEvents();
            const auto imageName = isHeader ? QStringLiteral("cpp-header-highlighting.png")
                                            : QStringLiteral("cpp-source-highlighting.png");
            QVERIFY(editor->grab().save(QDir(artifacts).filePath(imageName), "PNG"));
        }
    }
    QVERIFY(window.close());
}

void ProjectDataNavigationTests::cppBufferCheckNavigatesAndRunBuildsExtension() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    Project project;
    QString error;
    QVERIFY2(ProjectService::create(temporary.path(), QStringLiteral("Embedded C++"), project, &error), qPrintable(error));
    const QDir root(project.rootPath);
    const QByteArray source = R"cpp(#include "penta_native_extension.h"
#include "kernel_math.hpp"
static int32_t answer(PentaNativeCall* call) {
    auto& output = call->outputs[0];
    output.data[0] = calculate();
    output.count = 1;
    return 0;
}
static const PentaNativeExport exports[] = {{"answer", 0, 1, answer}};
static const PentaNativeModule module = {sizeof(PentaNativeModule), PENTA_NATIVE_EXTENSION_ABI_V1,
    "studio.tests.cppworkflow", "1.0.0", 1, exports};
extern "C" PENTA_NATIVE_EXTENSION_EXPORT const PentaNativeModule* penta_native_extension_query_v1(uint32_t abi) {
    return abi == PENTA_NATIVE_EXTENSION_ABI_V1 ? &module : nullptr;
}
)cpp";
    QVERIFY2(ProjectService::addSource(project, QStringLiteral("kernel.cpp"), QString::fromUtf8(source), &error),
             qPrintable(error));
    const QString header = QStringLiteral("#pragma once\ninline double base() { return 21.0; }\ndouble calculate();\n");
    QVERIFY2(ProjectService::addSource(project, QStringLiteral("kernel_math.hpp"), header, &error), qPrintable(error));
    QVERIFY2(ProjectService::addSource(project, QStringLiteral("kernel_math.cc"),
        QStringLiteral("#include \"kernel_math.hpp\"\ndouble calculate() { return 2 * base(); }\n"), &error),
        qPrintable(error));
    QVERIFY(writeBytes(root.filePath(QStringLiteral("kernel.pnx.json")), R"json({
      "format":"PentarnionNativeExtension","version":1,"id":"studio.tests.cppworkflow","release":"1.0.0",
      "library":{"windows":"kernel.dll","linux":"libkernel.so"},
      "algebra":"A_gamma_v1",
      "functions":[{"name":"answer","parameters":[],"returns":[{"name":"value","type":"real"}]}]
    })json"));
    QVERIFY(writeBytes(root.filePath(QStringLiteral("main.p")), R"p(import extension "./kernel.pnx.json" as native_test;
real result = native_test.answer();
assert(result == 42);
display("Extension built from the C++ editor");
)p"));

    MainWindow window(false, nullptr, false);
    window.configureAutosave(false);
    QVERIFY2(window.openProjectPath(project.manifestPath, &error), qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(), 15000);
    auto* tree = window.findChild<QTreeWidget*>(QStringLiteral("projectTree"));
    QVERIFY(tree);
    auto* item = itemAt(tree, QStringLiteral("kernel.cpp"));
    QVERIFY(item);
    tree->itemDoubleClicked(item, 0);
    auto* editor = window.currentEditor();
    QVERIFY(editor);
    QVERIFY(editor->isCppMode());
    const QString cppPath = root.filePath(QStringLiteral("kernel.cpp"));
    QCOMPARE(window.currentDocument()->identity(), Document::canonicalIdentity(cppPath));

    QTextCursor edit(editor->document());
    edit.select(QTextCursor::Document);
    edit.insertText(QStringLiteral("int answer() {\n    return missing_name;\n}\n"));
    QVERIFY(window.currentDocument()->isModified());
    QVERIFY2(window.checkCurrentDocument(&error), qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(), 15000);
    QVERIFY2(window.problemCount() > 0, qPrintable(window.resultsText()));
    QVERIFY2(window.resultsText().contains(QStringLiteral("missing_name")), qPrintable(window.resultsText()));
    window.navigateProblem(0);
    QCOMPARE(editor->textCursor().blockNumber(), 1);
    QCOMPARE(readBytes(cppPath), source);
    QVERIFY(window.currentDocument()->isModified());

    editor->document()->undo();
    QCOMPARE(editor->toPlainText(), QString::fromUtf8(source));
    QVERIFY2(window.saveCurrentDocument(&error), qPrintable(error));
    QVERIFY2(window.runCurrentDocument(&error), qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(), 30000);
    QVERIFY2(window.problemCount() == 0, qPrintable(window.resultsText()));
#ifdef Q_OS_WIN
    const auto library = root.filePath(QStringLiteral("kernel.dll"));
#else
    const auto library = root.filePath(QStringLiteral("libkernel.so"));
#endif
    const auto successfulLibrary = readBytes(library);
    QVERIFY(!successfulLibrary.isEmpty());

    const auto headerPath = root.filePath(QStringLiteral("kernel_math.hpp"));
    QVERIFY2(window.openSourcePath(headerPath, &error), qPrintable(error));
    auto* headerEditor = window.currentEditor();
    QVERIFY(headerEditor && headerEditor->isCppMode());
    QTextCursor headerEdit(headerEditor->document());
    headerEdit.select(QTextCursor::Document);
    headerEdit.insertText(QStringLiteral("#pragma once\ninline double base() { return undefined_name; }\ndouble calculate();\n"));
    QVERIFY(window.currentDocument()->isModified());
    QVERIFY2(window.checkCurrentDocument(&error), qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(), 15000);
    QVERIFY2(window.problemCount() > 0, qPrintable(window.resultsText()));
    window.navigateProblem(0);
    QCOMPARE(headerEditor->textCursor().blockNumber(), 1);
    QCOMPARE(readBytes(headerPath), header.toUtf8());
    QVERIFY2(window.runCurrentDocument(&error), qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(), 30000);
    QVERIFY2(window.problemCount() > 0, qPrintable(window.resultsText()));
    window.navigateProblem(0);
    QCOMPARE(window.currentDocument()->identity(), Document::canonicalIdentity(headerPath));
    QCOMPARE(headerEditor->textCursor().blockNumber(), 1);
    QCOMPARE(readBytes(library), successfulLibrary);
    headerEditor->document()->undo();
    QCOMPARE(headerEditor->toPlainText(), header);
    QVERIFY2(window.saveCurrentDocument(&error), qPrintable(error));

    QVERIFY2(window.runScript(root.filePath(QStringLiteral("main.p")), &error), qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(), 15000);
    QVERIFY2(window.problemCount() == 0, qPrintable(window.resultsText()));
    QVERIFY(window.resultsText().contains(QStringLiteral("Extension built from the C++ editor")));
    QVERIFY(window.close());
}

PENTA_OFFSCREEN_TEST_MAIN(ProjectDataNavigationTests)
#include "project_data_navigation_tests.moc"
