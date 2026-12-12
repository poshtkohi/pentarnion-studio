#include "main_window.hpp"

#include "document.hpp"
#include "project_zip.hpp"
#include "workbook/workbook_document.hpp"
#include "worksheet_editor.hpp"

#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QLabel>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QStatusBar>
#include <QTabWidget>
#include <QThread>
#include <QUrl>
#include <QVBoxLayout>

#include <atomic>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#endif

namespace penta {
namespace {
bool fail(QString* error, const QString& message) {
    if (error) *error = message;
    return false;
}

QString pagePath(QWidget* page) {
    if (auto* worksheet = qobject_cast<WorksheetEditor*>(page)) return worksheet->path();
    if (auto* workbook = qobject_cast<workbook::WorkbookDocument*>(page)) return workbook->path();
    return {};
}

bool containsDocumentPath(const ProjectDiskItem& item, const QString& path) {
    if (path.isEmpty()) return false;
#ifdef Q_OS_WIN
    constexpr auto sensitivity = Qt::CaseInsensitive;
#else
    constexpr auto sensitivity = Qt::CaseSensitive;
#endif
    const QString prefix = item.absolutePath + '/';
    const auto contains = [&](const QString& checked) {
        return checked.compare(item.absolutePath, sensitivity) == 0 ||
            (item.isDirectory && checked.startsWith(prefix, sensitivity));
    };
    const QFileInfo file(path);
    return contains(file.absoluteFilePath()) || contains(file.canonicalFilePath());
}

#ifdef Q_OS_WIN
bool selectInExplorer(const QString& path) {
    const auto init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(init) && init != RPC_E_CHANGED_MODE) return false;
    const auto native = QDir::toNativeSeparators(path).toStdWString();
    auto* id = ILCreateFromPathW(native.c_str());
    const bool opened = id && SUCCEEDED(SHOpenFolderAndSelectItems(id, 0, nullptr, 0));
    if (id) CoTaskMemFree(id);
    if (SUCCEEDED(init)) CoUninitialize();
    return opened;
}
#endif
}

bool MainWindow::canDeleteProjectItems() const {
    if (!m_workPending) return true;
    return m_latestKind != WorkKind::RunFile && m_latestKind != WorkKind::RunCommand &&
        m_latestKind != WorkKind::RunWorksheetAll && m_latestKind != WorkKind::RunWorksheetCell;
}

bool MainWindow::deleteProjectItem(const QString& relative, QString* error) {
    if (error) error->clear();
    if (!m_project) return fail(error, tr("Open a project before deleting a project item."));
    if (!canDeleteProjectItems()) return fail(error, tr("Wait for the current calculation to finish before deleting project items."));
    const QString manifest = m_project->manifestPath;
    ProjectDiskItem item;
    if (!ProjectService::resolveDiskItem(*m_project, relative, item, error)) return false;

    QList<QPointer<Document>> documents;
    QList<QPointer<QWidget>> pages;
    for (const auto& tab : m_documents)
        if (containsDocumentPath(item, tab.document->path())) documents.append(tab.document);
    for (int index = 0; index < m_workspaceTabs->count(); ++index) {
        auto* page = m_workspaceTabs->widget(index);
        if (containsDocumentPath(item, pagePath(page))) pages.append(page);
    }
    // Confirm any edits before trashing. Keep all buffers until the disk
    // operation and any project membership change have succeeded.
    for (const auto& document : documents) {
        if (document && !prepareClose(document)) {
            snapshotRecovery();
            return false;
        }
    }
    for (const auto& page : pages) {
        bool ready = true;
        if (auto* worksheet = qobject_cast<WorksheetEditor*>(page.data())) ready = prepareCloseWorksheet(worksheet);
        else if (auto* workbook = qobject_cast<workbook::WorkbookDocument*>(page.data())) {
            m_workspaceTabs->setCurrentWidget(workbook);
            ready = prepareCloseWorkbook(workbook);
        }
        if (!ready) {
            snapshotRecovery();
            return false;
        }
    }
    if (!m_project || m_project->manifestPath != manifest || !canDeleteProjectItems())
        return fail(error, tr("The project changed while preparing to delete this item."));
    // A Save As during the prompts may have moved a document out of the selection.
    documents.removeIf([&](const auto& document) {
        return !document || !containsDocumentPath(item, document->path());
    });
    pages.removeIf([&](const auto& page) { return !page || !containsDocumentPath(item, pagePath(page)); });
    const bool moveLocation = item.isDirectory && containsDocumentPath(item, currentFolder());
    bool deleted;
    {
        // The system trash API can dispatch window messages. Avoid treating
        // this operation as an external deletion before its tabs are disposed.
        const QScopedValueRollback suppressWatcher(m_handlingExternal, true);
        struct SuspendedWatch {
            QPointer<QFileSystemWatcher> watcher;
            QStringList paths;
        };
        QList<SuspendedWatch> watches;
        // Native notification handles can prevent Windows from moving a
        // watched directory to the Recycle Bin. Drop only affected watches.
        for (auto* watcher : findChildren<QFileSystemWatcher*>()) {
            QStringList paths = watcher->files() + watcher->directories();
            paths.removeIf([&](const QString& path) { return !containsDocumentPath(item, path); });
            if (!paths.isEmpty()) {
                watcher->removePaths(paths);
                watches.append(SuspendedWatch{watcher, paths});
            }
        }
        deleted = ProjectService::trashDiskItem(*m_project, relative, error);
        if (deleted) {
            for (const auto& document : documents) {
                const int index = document ? indexOf(document) : -1;
                if (index >= 0) disposeTab(index, true);
            }
            for (const auto& page : pages) {
                if (!page) continue;
                if (auto* worksheet = qobject_cast<WorksheetEditor*>(page.data())) disposeWorksheet(worksheet);
                else {
                    m_workspaceTabs->removeTab(m_workspaceTabs->indexOf(page));
                    delete page.data();
                }
            }
            if (moveLocation) setCurrentFolder(QFileInfo(item.absolutePath).absolutePath());
            refreshTree();
            updateUi();
        } else {
            for (auto& watch : watches) {
                watch.paths.removeIf([](const QString& path) { return !QFileInfo::exists(path); });
                if (watch.watcher && !watch.paths.isEmpty()) watch.watcher->addPaths(watch.paths);
            }
        }
    }
    if (m_externalSourceCheckPending || m_projectTreeRefreshPending) scheduleExternalCheck();
    return deleted;
}

void MainWindow::requestTrashProjectItem(const QString& relative) {
    if (!m_project || relative.isEmpty()) return;
    const QString manifest = m_project->manifestPath;
    QString error;
    ProjectDiskItem item;
    if (!ProjectService::resolveDiskItem(*m_project, relative, item, &error)) {
        showError(tr("Delete project item"), error);
        return;
    }
    const auto message = item.isDirectory
        ? tr("Move the folder %1 and all its contents to the Recycle Bin or Trash?").arg(QDir::toNativeSeparators(relative))
        : tr("Move %1 to the Recycle Bin or Trash?").arg(QDir::toNativeSeparators(relative));
    const auto membership = item.registeredSources.isEmpty()
        ? QString() : tr("\n\nRegistered sources in this selection will also be removed from the project.");
    if (QMessageBox::warning(this, tr("Delete project item?"), message + membership,
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
        return;
    if (!m_project || m_project->manifestPath != manifest) return;
    if (deleteProjectItem(relative, &error))
        statusBar()->showMessage(tr("Moved %1 to the Recycle Bin or Trash.").arg(QDir::toNativeSeparators(relative)), 7000);
    else if (!error.isEmpty()) showError(tr("Delete project item"), error);
}

void MainWindow::requestZipProjectItem(const QString& relative) {
    if (!m_project || relative.isEmpty()) return;
    QString error;
    ProjectDiskItem item;
    if (!ProjectService::resolveDiskItem(*m_project, relative, item, &error)) {
        showError(tr("Create ZIP"), error);
        return;
    }
    const auto extension = QStringLiteral(".zip");
    QString destination = item.absolutePath + extension;
    for (quint64 number = 2; ; ++number) {
        const QFileInfo existing(destination);
        if (!existing.exists() && !existing.isSymLink() && !existing.isJunction()) break;
        destination = item.absolutePath + '-' + QString::number(number) + extension;
    }

    QDialog dialog(this);
    dialog.setWindowTitle(tr("Create ZIP"));
    dialog.setWindowModality(Qt::WindowModal);
    QVBoxLayout layout(&dialog);
    QLabel label(tr("Compressing %1…").arg(QDir::toNativeSeparators(relative)), &dialog);
    label.setWordWrap(true);
    QProgressBar progress(&dialog);
    progress.setRange(0, 0);
    QDialogButtonBox buttons(QDialogButtonBox::Cancel, &dialog);
    layout.addWidget(&label);
    layout.addWidget(&progress);
    layout.addWidget(&buttons);
    std::atomic_bool cancelled{false};
    bool finished = false;
    auto worker = std::unique_ptr<QThread>(QThread::create([&] {
        finished = createProjectZip(item.absolutePath, destination, &error, &cancelled);
    }));
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, [&] {
        cancelled.store(true);
        buttons.button(QDialogButtonBox::Cancel)->setEnabled(false);
        label.setText(tr("Cancelling…"));
    });
    connect(worker.get(), &QThread::finished, &dialog, &QDialog::accept);
    worker->start();
    if (dialog.exec() == QDialog::Rejected) cancelled.store(true);
    worker->wait();
    if (finished) {
        refreshTree();
        updateUi();
        statusBar()->showMessage(tr("Created %1.").arg(QDir::toNativeSeparators(destination)), 9000);
    } else if (!cancelled.load()) showError(tr("Create ZIP"), error);
}

void MainWindow::revealProjectItem(const QString& relative) {
    if (!m_project) return;
    QString path = m_project->rootPath;
    if (!relative.isEmpty()) {
        ProjectDiskItem item;
        QString error;
        if (!ProjectService::resolveDiskItem(*m_project, relative, item, &error)) {
            showError(tr("Open file manager"), error);
            return;
        }
        path = item.absolutePath;
    }
#ifdef Q_OS_WIN
    if (!relative.isEmpty() && selectInExplorer(path)) return;
#endif
    const QFileInfo item(path);
    const auto folder = item.isDir() ? path : item.absolutePath();
    if (!QFileInfo(folder).isDir() || !QDesktopServices::openUrl(QUrl::fromLocalFile(folder)))
        showError(tr("Open file manager"), tr("Cannot open %1.").arg(QDir::toNativeSeparators(folder)));
}
} // namespace penta
