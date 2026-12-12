// Adapted from GTG Cell Studio location_bar.cpp. See GTG_COMPONENT_PROVENANCE.txt.
#include "location_bar.hpp"

#include <QComboBox>
#include <QCompleter>
#include <QDir>
#include <QDirIterator>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStyle>
#include <QToolButton>

namespace penta::desktop {
namespace {
constexpr qsizetype maxHistory = 64;
constexpr qsizetype maxMenuFolders = 200;

QString parentFolder(const QString& path) {
    if (path.isEmpty()) return {};
    QDir folder(path);
    if (!folder.cdUp() || folder.absolutePath() == path) return {};
    return folder.absolutePath();
}
}

LocationBar::LocationBar(QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("locationBar"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(2, 0, 2, 0);
    row->setSpacing(2);
    const auto button = [&](const QString& name, const QString& description, QStyle::StandardPixmap icon) {
        auto* control = new QToolButton(this);
        control->setObjectName(name);
        control->setToolTip(description);
        control->setAccessibleName(description);
        control->setIcon(style()->standardIcon(icon));
        control->setIconSize({16, 16});
        control->setAutoRaise(true);
        row->addWidget(control);
        return control;
    };
    back_ = button(QStringLiteral("locationBack"), tr("Back"), QStyle::SP_ArrowBack);
    forward_ = button(QStringLiteral("locationForward"), tr("Forward"), QStyle::SP_ArrowForward);
    up_ = button(QStringLiteral("locationUp"), tr("Parent folder"), QStyle::SP_FileDialogToParent);
    auto* browse = button(QStringLiteral("locationBrowse"), tr("Choose folder"), QStyle::SP_DirOpenIcon);

    pages_ = new QStackedWidget(this);
    pages_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    pages_->setMinimumWidth(100);
    scroll_ = new QScrollArea(pages_);
    scroll_->setFrameShape(QFrame::NoFrame);
    scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_->setWidgetResizable(true);
    crumbs_ = new QWidget(scroll_);
    crumbLayout_ = new QHBoxLayout(crumbs_);
    crumbLayout_->setContentsMargins(3, 0, 3, 0);
    crumbLayout_->setSpacing(0);
    scroll_->setWidget(crumbs_);
    pages_->addWidget(scroll_);
    auto* scrollBar = scroll_->horizontalScrollBar();
    connect(scrollBar, &QScrollBar::rangeChanged, this, [scrollBar](int, int maximum) {
        scrollBar->setValue(maximum);
    });

    editor_ = new QComboBox(pages_);
    editor_->setObjectName(QStringLiteral("locationPath"));
    editor_->setAccessibleName(tr("Current folder"));
    editor_->setEditable(true);
    editor_->setCompleter(nullptr);
    editor_->setInsertPolicy(QComboBox::NoInsert);
    editor_->lineEdit()->setPlaceholderText(tr("Enter a folder path"));
    editor_->lineEdit()->installEventFilter(this);
    pages_->addWidget(editor_);
    pages_->setFixedHeight(qMax(editor_->sizeHint().height(), browse->sizeHint().height()));
    row->addWidget(pages_, 1);
    edit_ = button(QStringLiteral("locationEdit"), tr("Edit folder path (Ctrl+L)"), QStyle::SP_FileDialogDetailedView);

    connect(back_, &QToolButton::clicked, this, [this] { back(); });
    connect(forward_, &QToolButton::clicked, this, [this] { forward(); });
    connect(up_, &QToolButton::clicked, this, [this] { up(); });
    connect(edit_, &QToolButton::clicked, this, &LocationBar::editPath);
    connect(browse, &QToolButton::clicked, this, [this] {
        const auto folder = QFileDialog::getExistingDirectory(this, tr("Choose current folder"), path_);
        if (!folder.isEmpty()) navigate(folder);
    });
    connect(editor_->lineEdit(), &QLineEdit::returnPressed, this, [this] { navigate(editor_->currentText()); });
    connect(editor_, &QComboBox::textActivated, this, [this](const QString& text) { navigate(text); });
    rebuild();
}

bool LocationBar::setLocation(const QString& input) {
    auto folder = QDir::fromNativeSeparators(input.trimmed());
    if (!folder.isEmpty()) {
        if (folder == QStringLiteral("~")) folder = QDir::homePath();
        else if (folder.startsWith(QStringLiteral("~/"))) folder = QDir::home().filePath(folder.mid(2));
        else if (QDir::isRelativePath(folder))
            folder = QDir(path_.isEmpty() ? QDir::currentPath() : path_).filePath(folder);
    }
    const QFileInfo info(folder);
    if (folder.isEmpty() || !info.isDir()) {
        if (navigationError) navigationError(tr("Folder does not exist: %1").arg(input));
        return false;
    }

    folder = QDir::cleanPath(info.absoluteFilePath());
    if (folder != path_) {
        path_ = folder;
        while (history_.size() > historyIndex_ + 1) history_.removeLast();
        history_.append(path_);
        if (history_.size() > maxHistory) history_.removeFirst();
        historyIndex_ = history_.size() - 1;
    }
    rebuild();
    return true;
}

bool LocationBar::navigate(const QString& input) {
    const auto previous = path_;
    if (!setLocation(input)) return false;
    if (path_ != previous && pathChanged) pathChanged(path_);
    return true;
}

bool LocationBar::historyMove(int step) {
    for (auto index = historyIndex_ + step; index >= 0 && index < history_.size(); index += step) {
        if (!QFileInfo(history_.at(index)).isDir()) continue;
        historyIndex_ = index;
        path_ = history_.at(index);
        rebuild();
        if (pathChanged) pathChanged(path_);
        return true;
    }
    if (navigationError) navigationError(tr("The folder in the navigation history is unavailable."));
    return false;
}

bool LocationBar::back() {
    return historyIndex_ > 0 && historyMove(-1);
}

bool LocationBar::forward() {
    return historyIndex_ + 1 < history_.size() && historyMove(1);
}

bool LocationBar::up() {
    const auto parent = parentFolder(path_);
    return !parent.isEmpty() && navigate(parent);
}

void LocationBar::editPath() {
    if (!editor_->completer()) {
        auto* folders = new QFileSystemModel(editor_);
        folders->setFilter(QDir::AllDirs | QDir::NoDotAndDotDot);
        folders->setOption(QFileSystemModel::DontWatchForChanges);
        folders->setRootPath(QString());
        auto* completion = new QCompleter(folders, editor_);
        completion->setCompletionMode(QCompleter::PopupCompletion);
        editor_->setCompleter(completion);
    }
    pages_->setCurrentWidget(editor_);
    editor_->setEditText(QDir::toNativeSeparators(path_));
    editor_->setFocus();
    editor_->lineEdit()->selectAll();
}

bool LocationBar::eventFilter(QObject* watched, QEvent* event) {
    if (watched == editor_->lineEdit() && event->type() == QEvent::KeyPress &&
        static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
        displayBreadcrumbs();
        edit_->setFocus();
        return true;
    }
    return QWidget::eventFilter(watched, event);
}

void LocationBar::displayBreadcrumbs() {
    pages_->setCurrentWidget(scroll_);
    auto* bar = scroll_->horizontalScrollBar();
    bar->setValue(bar->maximum());
}

void LocationBar::rebuild() {
    back_->setEnabled(historyIndex_ > 0);
    forward_->setEnabled(historyIndex_ + 1 < history_.size());
    up_->setEnabled(!parentFolder(path_).isEmpty());
    {
        const QSignalBlocker blocked(editor_);
        editor_->clear();
        for (auto it = history_.crbegin(); it != history_.crend(); ++it) {
            const auto item = QDir::toNativeSeparators(*it);
            if (editor_->findText(item) < 0) editor_->addItem(item);
        }
        editor_->setEditText(QDir::toNativeSeparators(path_));
    }
    while (auto* item = crumbLayout_->takeAt(0)) {
        if (auto* widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }

    QStringList folders;
    for (auto current = path_; !current.isEmpty(); current = parentFolder(current)) folders.prepend(current);
    for (const auto& folder : folders) {
        auto* crumb = new QToolButton(crumbs_);
        const auto leaf = QFileInfo(folder).fileName();
        crumb->setObjectName(QStringLiteral("locationCrumb"));
        crumb->setAutoRaise(true);
        crumb->setText(leaf.isEmpty() ? QDir::toNativeSeparators(folder) : leaf);
        crumb->setToolTip(QDir::toNativeSeparators(folder));
        connect(crumb, &QToolButton::clicked, this, [this, folder] { navigate(folder); });
        crumbLayout_->addWidget(crumb);

        auto* arrow = new QToolButton(crumbs_);
        arrow->setObjectName(QStringLiteral("locationSubfolders"));
        arrow->setText(QString(QChar(0x203a)));
        arrow->setAccessibleName(tr("Subfolders of %1").arg(crumb->text()));
        arrow->setAutoRaise(true);
        arrow->setPopupMode(QToolButton::InstantPopup);
        auto* menu = new QMenu(arrow);
        connect(menu, &QMenu::aboutToShow, this, [this, folder, menu] {
            menu->clear();
            QStringList paths;
            QDirIterator entries(folder, QDir::Dirs | QDir::NoDotAndDotDot);
            while (paths.size() < maxMenuFolders && entries.hasNext()) {
                entries.next();
                paths.append(entries.fileName());
            }
            paths.sort(Qt::CaseInsensitive);
            for (const auto& name : paths) {
                auto* action = menu->addAction(QString(name).replace(QLatin1Char('&'), QStringLiteral("&&")));
                connect(action, &QAction::triggered, this, [this, folder, name] {
                    navigate(QDir(folder).filePath(name));
                });
            }
            if (paths.isEmpty()) menu->addAction(tr("No subfolders"))->setEnabled(false);
            else if (entries.hasNext()) menu->addAction(tr("More folders available in the folder chooser"))->setEnabled(false);
        });
        arrow->setMenu(menu);
        crumbLayout_->addWidget(arrow);
    }
    if (folders.isEmpty()) {
        auto* placeholder = new QToolButton(crumbs_);
        placeholder->setAutoRaise(true);
        placeholder->setText(tr("Choose a folder"));
        connect(placeholder, &QToolButton::clicked, this, &LocationBar::editPath);
        crumbLayout_->addWidget(placeholder);
    }
    crumbLayout_->addStretch(1);
    displayBreadcrumbs();
}

} // namespace penta::desktop
