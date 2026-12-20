#include "feature_browser.hpp"
#include "scan_about_inventory.hpp"
#include "language/language_version.hpp"
#include "runtime/module_inventory.hpp"
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <utility>

namespace penta {
namespace {
QString pathText(const std::filesystem::path& path){const auto text=path.u8string();return QString::fromUtf8(reinterpret_cast<const char*>(text.data()),static_cast<qsizetype>(text.size()));}
bool inside(const QString& root,const QString& path){const auto relative=QDir(root).relativeFilePath(path);return !relative.startsWith(QStringLiteral("../"))&&relative!=QStringLiteral("..")&&!QDir::isAbsolutePath(relative);}

struct RuleEntry {
    QString path;
    QString summary;
    QByteArray text;
};

struct RuleInventory {
    QString root;
    QByteArray languageHash;
    QList<RuleEntry> entries;
};

RuleInventory readRules(const QString& referenceRoot, const QPromise<RuleInventory>& scan) {
    RuleInventory result;
    if (referenceRoot.isEmpty())
        return result;
    result.root = QFileInfo(referenceRoot).canonicalFilePath();
    if (result.root.isEmpty())
        return result;

    const QDir root(result.root);
    const auto languagePath = root.filePath(QStringLiteral("language.txt"));
    QStringList paths{languagePath};
    QDirIterator files(root.filePath(QStringLiteral("specs")), {QStringLiteral("*.txt")},
                       QDir::Files, QDirIterator::Subdirectories);
    while (!scan.isCanceled() && paths.size() < 4096 && files.hasNext())
        paths.append(files.next());
    paths.sort(Qt::CaseInsensitive);

    qint64 remaining = 16 * 1024 * 1024;
    for (const auto& path : paths) {
        if (scan.isCanceled() || remaining == 0)
            break;
        const QFileInfo info(path);
        const auto canonical = info.canonicalFilePath();
        if (canonical.isEmpty() || !inside(result.root, canonical))
            continue;
        const auto limit = qMin<qint64>(512 * 1024, remaining);
        QFile file(canonical);
        if (!file.open(QIODevice::ReadOnly) || file.size() > limit)
            continue;
        auto bytes = file.read(limit + 1);
        if (file.error() != QFile::NoError || bytes.size() > limit)
            continue;
        remaining -= bytes.size();
        if (path == languagePath)
            result.languageHash = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
        const auto newline = bytes.indexOf('\n');
        const auto summary = QString::fromUtf8(bytes.first(newline < 0 ? bytes.size() : newline)).trimmed();
        result.entries.append({canonical, summary.isEmpty() ? info.fileName() : summary, std::move(bytes)});
    }
    return result;
}

bool externalTool(const QTreeWidgetItem* item) {
    if (!item) return false;
    const auto name = item->text(0);
    return name == QStringLiteral("opencascade") || name == QStringLiteral("gmsh") || name == QStringLiteral("lean");
}

struct ModuleInventory {
    std::vector<runtime::ModuleInfo> entries;
    QString error;
};
}
FeatureRulesPage::FeatureRulesPage(const QString& referenceRoot, QWidget* parent)
    : QWidget(parent), root_(referenceRoot) {
    setObjectName(QStringLiteral("aboutFeatureRules"));
    auto* layout = new QVBoxLayout(this);
    version_ = new QLabel(this);
    version_->setObjectName(QStringLiteral("loadedSpecificationInfo"));
    version_->setWordWrap(true);
    layout->addWidget(version_);

    auto* row = new QHBoxLayout;
    filter_ = new QLineEdit(this);
    filter_->setObjectName(QStringLiteral("featureRuleFilter"));
    filter_->setPlaceholderText(tr("Filter features, rules or filenames"));
    row->addWidget(filter_);
    reload_ = new QPushButton(tr("Reload References"), this);
    row->addWidget(reload_);
    layout->addLayout(row);

    auto* splitter = new QSplitter(Qt::Vertical, this);
    rules_ = new QTreeWidget(splitter);
    rules_->setObjectName(QStringLiteral("featureRulesTree"));
    rules_->setHeaderLabels({tr("Rule"), tr("Reference")});
    rules_->setRootIsDecorated(false);
    rules_->setAlternatingRowColors(true);
    rules_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    rules_->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    text_ = new QPlainTextEdit(splitter);
    text_->setObjectName(QStringLiteral("featureRuleText"));
    text_->setReadOnly(true);
    layout->addWidget(splitter);

    connect(rules_, &QTreeWidget::currentItemChanged, this, &FeatureRulesPage::showRule);
    connect(reload_, &QPushButton::clicked, this, &FeatureRulesPage::loadRules);
    connect(filter_, &QLineEdit::textChanged, this, &FeatureRulesPage::applyFilter);
}

NativeModulesPage::NativeModulesPage(std::function<bool()> busy, QWidget* parent)
    : QWidget(parent), busy_(std::move(busy)) {
    setObjectName(QStringLiteral("aboutNativeModules"));
    auto* layout = new QVBoxLayout(this);
    auto* explanation = new QLabel(tr("Inspecting this list does not load libraries or start external tools. Load Selected prepares a library for this session."), this);
    explanation->setWordWrap(true);
    layout->addWidget(explanation);

    modules_ = new QTreeWidget(this);
    modules_->setObjectName(QStringLiteral("nativeModulesTree"));
    modules_->setHeaderLabels({tr("Module"), tr("State"), tr("ABI"), tr("Path")});
    modules_->setRootIsDecorated(false);
    modules_->header()->setSectionResizeMode(3, QHeaderView::Stretch);
    layout->addWidget(modules_);

    auto* buttons = new QHBoxLayout;
    refresh_ = new QPushButton(tr("Refresh"), this);
    refresh_->setObjectName(QStringLiteral("refreshModules"));
    load_ = new QPushButton(tr("Load Selected"), this);
    load_->setObjectName(QStringLiteral("loadSelectedModule"));
    load_->setEnabled(false);
    buttons->addWidget(refresh_);
    buttons->addWidget(load_);
    buttons->addStretch();
    layout->addLayout(buttons);

    moduleStatus_ = new QLabel(this);
    moduleStatus_->setObjectName(QStringLiteral("moduleManagementStatus"));
    moduleStatus_->setWordWrap(true);
    layout->addWidget(moduleStatus_);
    auto* threading = new QLabel(tr("Numerical thread limits are chosen per call. A value of 0 selects the available CPUs automatically; nested native calls share Studio's CPU budget. Loaded libraries remain resident until Studio exits."), this);
    threading->setWordWrap(true);
    layout->addWidget(threading);

    connect(refresh_, &QPushButton::clicked, this, &NativeModulesPage::refreshModules);
    connect(load_, &QPushButton::clicked, this, &NativeModulesPage::loadSelectedModule);
    connect(modules_, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* item) {
        const bool tool = externalTool(item);
        load_->setEnabled(!refreshing_ && item && !tool);
        load_->setToolTip(tool ? tr("External tools cannot be loaded as libraries.") : QString());
        if (tool)
            moduleStatus_->setText(tr("Studio runs external tools on demand. Availability indicates a local file check only."));
        else if (!refreshing_)
            moduleStatus_->clear();
    });
}

int FeatureRulesPage::ruleCount()const{return rules_->topLevelItemCount();}
void FeatureRulesPage::ensureRulesLoaded() {
    if (!rulesRequested_)
        loadRules();
}

void FeatureRulesPage::loadRules() {
    rulesRequested_ = true;
    reload_->setEnabled(false);
    version_->setText(tr("Loading feature references…"));
    scanAboutInventory<RuleInventory>(this,
        [root = root_](const auto& scan) { return readRules(root, scan); },
        [this](const RuleInventory& result) {
            rules_->clear();
            text_->clear();
            const QDir root(result.root);
            QList<QTreeWidgetItem*> items;
            for (const auto& entry : result.entries) {
                auto* item = new QTreeWidgetItem({entry.summary, root.relativeFilePath(entry.path)});
                item->setData(0, Qt::UserRole + 1, entry.text);
                item->setToolTip(1, entry.path);
                items.append(item);
            }
            rules_->addTopLevelItems(items);
            applyFilter();
            for (auto* item : items) {
                if (!item->isHidden()) {
                    rules_->setCurrentItem(item);
                    break;
                }
            }
            const auto version = language::version();
            version_->setText(tr("Language engine: %1\nReference root: %2\nlanguage.txt SHA256: %3\n%4 reference files. These text files document the compiled language rules.")
                .arg(QString::fromUtf8(version.data(), static_cast<int>(version.size())),
                     result.root.isEmpty() ? tr("References unavailable") : result.root,
                     result.languageHash.isEmpty() ? tr("Unavailable") : QString::fromLatin1(result.languageHash))
                .arg(ruleCount()));
            reload_->setEnabled(true);
        });
}

void FeatureRulesPage::applyFilter() {
    const auto query = filter_->text();
    for (int i = 0; i < rules_->topLevelItemCount(); ++i) {
        auto* item = rules_->topLevelItem(i);
        const auto matchText = item->text(0) + QLatin1Char(' ') + item->text(1);
        item->setHidden(!matchText.contains(query, Qt::CaseInsensitive));
    }
}

void FeatureRulesPage::showRule(){const auto* item=rules_->currentItem();text_->setPlainText(item?QString::fromUtf8(item->data(0,Qt::UserRole+1).toByteArray()):QString());}
void NativeModulesPage::refreshModules() {
    if (refreshing_)
        return;
    refreshing_ = true;
    refresh_->setText(tr("Refreshing…"));
    refresh_->setEnabled(false);
    load_->setEnabled(false);
    scanAboutInventory<ModuleInventory>(this,
        [](const auto&) {
            ModuleInventory result;
            try {
                result.entries = runtime::moduleInventory();
            } catch (const std::exception& error) {
                result.error = QString::fromUtf8(error.what());
            }
            return result;
        },
        [this](const ModuleInventory& result) {
            const auto selected = modules_->currentItem() ? modules_->currentItem()->text(0) : QString();
            modules_->clear();
            for (const auto& module : result.entries) {
                const auto path = pathText(module.path);
                const auto abi = module.abi ? QStringLiteral("%1.%2").arg(module.abi >> 16).arg(module.abi & 65535)
                                            : QStringLiteral("—");
                auto* item = new QTreeWidgetItem(modules_, {QString::fromStdString(module.name),
                    QString::fromStdString(module.status), abi, path});
                item->setToolTip(3, path);
                if (item->text(0) == selected)
                    modules_->setCurrentItem(item);
            }
            if (!modules_->currentItem() && modules_->topLevelItemCount())
                modules_->setCurrentItem(modules_->topLevelItem(0));
            if (!result.error.isEmpty())
                moduleStatus_->setText(result.error);
            refreshing_ = false;
            refresh_->setText(tr("Refresh"));
            refresh_->setEnabled(true);
            load_->setEnabled(modules_->currentItem() && !externalTool(modules_->currentItem()));
        });
}
void NativeModulesPage::loadSelectedModule(){
    if(busy_&&busy_()){moduleStatus_->setText(tr("Wait for the current calculation to finish before preparing a module."));return;}
    const auto* selected=modules_->currentItem();if(!selected || refreshing_ || externalTool(selected))return;
    try{const auto module=runtime::loadModule(selected->text(0).toStdString());moduleStatus_->setText(tr("%1 is loaded. Numerical calls validate their operation-specific API before use.").arg(QString::fromStdString(module.name)));refreshModules();}
    catch(const std::exception& error){moduleStatus_->setText(QString::fromUtf8(error.what()));}
}
}
