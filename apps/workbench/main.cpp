#include "ide/compact_scrollbar.hpp"
#include "ide/linux_qt_runtime.hpp"
#include "main_window.hpp"
#include "penta_studio_product_version.hpp"
#include "studio_branding.hpp"
#include "distribution_paths.hpp"
#include "../distribution_activity.hpp"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QLockFile>
#include <QMessageBox>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>

#include <memory>

#ifdef _WIN32
#include "pentarnion-studio-resource.h"

#include <QFileInfo>
#include <windows.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <propsys.h>
#include <initguid.h>
#include <propkey.h>

namespace {

constexpr wchar_t studioAppId[] = L"Pentarnion.Studio";

QString studioRelaunchExecutable(const QFileInfo& module) {
    const QString installRoot = qEnvironmentVariable("PENTA_INSTALL_ROOT");
    if (!installRoot.isEmpty()) {
        const QDir root(installRoot);
        const QFileInfo managedModule(root.filePath(QStringLiteral("bin/") + module.fileName()));
        const QFileInfo launcher(root.filePath(module.fileName()));
        if (launcher.isFile() && managedModule.canonicalFilePath().compare(
                module.canonicalFilePath(), Qt::CaseInsensitive) == 0) {
            return launcher.absoluteFilePath();
        }
    }
    return module.absoluteFilePath();
}

HRESULT setTaskbarText(IPropertyStore& store, const PROPERTYKEY& key, const QString& text) {
    auto wideText = text.toStdWString();
    PROPVARIANT value{};
    value.vt = VT_LPWSTR;
    value.pwszVal = wideText.data();
    return store.SetValue(key, value);
}

void setMainWindowTaskbarIdentity(QWidget& window) {
    if (QGuiApplication::platformName() != QStringLiteral("windows")) return;

    IPropertyStore* properties = nullptr;
    const auto handle = reinterpret_cast<HWND>(window.winId());
    if (FAILED(SHGetPropertyStoreForWindow(handle, IID_PPV_ARGS(&properties)))) return;

    const QFileInfo module(QCoreApplication::applicationFilePath());
    const QString executable = QDir::toNativeSeparators(studioRelaunchExecutable(module));
    const QString resourcePath = QDir::toNativeSeparators(module.absoluteFilePath());
    const QString command = QStringLiteral("\"%1\"").arg(executable);
    const QString name = QStringLiteral("@%1,-%2").arg(resourcePath).arg(IDS_STUDIO_DISPLAY_NAME);
    const QString icon = QStringLiteral("%1,0").arg(executable);
    // Explorer reads the relaunch properties when the window's AppID is set.
    if (SUCCEEDED(setTaskbarText(*properties, PKEY_AppUserModel_RelaunchCommand, command)) &&
        SUCCEEDED(setTaskbarText(*properties, PKEY_AppUserModel_RelaunchDisplayNameResource, name)) &&
        SUCCEEDED(setTaskbarText(*properties, PKEY_AppUserModel_RelaunchIconResource, icon))) {
        setTaskbarText(*properties, PKEY_AppUserModel_ID, QString::fromWCharArray(studioAppId));
    }
    properties->Release();
}

} // namespace
#endif

int main(int argc, char* argv[]) {
#ifdef Q_OS_LINUX
    penta::configureBundledFontconfig(penta::linuxExecutablePath());
#endif
    QApplication application(argc, argv);
    penta::installStudioScrollBarStyle(application);
    penta::DistributionActivity activity;
    if(!activity.valid()){
        QMessageBox::warning(nullptr,QObject::tr("Application unavailable"),QObject::tr("Studio could not register its running state for safe installation updates."));
        return 2;
    }
    application.setWindowIcon(penta::studioApplicationIcon());
    QCoreApplication::setApplicationName(QStringLiteral("Pentarnion Studio"));
    QCoreApplication::setOrganizationName(QStringLiteral("Pentarnion"));
    QCoreApplication::setApplicationVersion(QStringLiteral(PENTA_STUDIO_PRODUCT_VERSION));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral(
        "Pentarnion Studio: cross-platform mathematical editor, source checker and bounded interpreter. "
        "Choose Run File explicitly for calculations; opening and saving never execute source."));
    parser.addHelpOption(); parser.addVersionOption();
    QCommandLineOption projectOption({QStringLiteral("p"), QStringLiteral("project")},
                                    QStringLiteral("Open a .pprj project."), QStringLiteral("path"));
    QCommandLineOption noSessionOption(QStringLiteral("no-session"),
                                      QStringLiteral("Skip optional previous-session restoration."));
    QCommandLineOption smokeOption(QStringLiteral("smoke-test"),
                                  QStringLiteral("Show the application briefly without changing saved settings."));
    parser.addOption(projectOption); parser.addOption(noSessionOption); parser.addOption(smokeOption);
    parser.process(application);
    const bool smokeTest = parser.isSet(smokeOption);
#ifdef _WIN32
    if (!smokeTest && QGuiApplication::platformName() == QStringLiteral("windows")) {
        SetCurrentProcessExplicitAppUserModelID(studioAppId);
    }
#endif

#ifdef PENTA_DISTRIBUTION_BUILD
    // A direct click on the internal GUI must use the installed launcher before
    // recovery ownership or preferences can touch another development profile.
    if (penta::distributionSettingsPath(QStringLiteral("Workbench.ini")).isEmpty()) {
        const QString launcher = QDir(QCoreApplication::applicationDirPath())
                                     .absoluteFilePath(QStringLiteral("../pentarnion-studio.exe"));
        QStringList forwarded = QCoreApplication::arguments().mid(1);
        for (int index = 0; index < forwarded.size(); ++index) {
            if ((forwarded[index] == QStringLiteral("--project") ||
                 forwarded[index] == QStringLiteral("-p")) && index + 1 < forwarded.size()) {
                ++index;
                forwarded[index] = QFileInfo(forwarded[index]).absoluteFilePath();
            } else if (forwarded[index].startsWith(QStringLiteral("--project="))) {
                forwarded[index] = QStringLiteral("--project=") +
                    QFileInfo(forwarded[index].mid(10)).absoluteFilePath();
            }
        }
        if (QFileInfo(launcher).isFile() && QProcess::startDetached(launcher, forwarded)) return 0;
        QMessageBox::warning(nullptr, QObject::tr("Installed launcher unavailable"),
            QObject::tr("Start Pentarnion Studio using pentarnion-studio.exe in the installation's main folder. "
                        "The internal executable requires that launcher to keep settings and recovery isolated."));
        return 2;
    }
#endif

    // A per-user lock keeps recovery ownership unambiguous. No service is started.
    std::unique_ptr<QLockFile> lock;
    if (!smokeTest) {
        const QString stateDir = penta::RecoveryStore::applicationDataDirectory();
        if (!QDir().mkpath(stateDir)) {
            QMessageBox::warning(nullptr, QObject::tr("Application data unavailable"),
                QObject::tr("The application data directory could not be created. Recovery cannot be safely enabled."));
            return 2;
        }
        lock = std::make_unique<QLockFile>(QDir(stateDir).filePath(QStringLiteral("workbench.lock")));
        if (!lock->tryLock(0)) {
            QMessageBox::information(nullptr, QObject::tr("Pentarnion Studio is already running"),
                QObject::tr("Another Pentarnion Studio instance owns this user's recovery files. Use its window, or close it before starting another instance."));
            return 2;
        }
    }

    penta::MainWindow window(!smokeTest);
    if (parser.isSet(projectOption)) {
        QString error;
        if (!window.openProjectPath(parser.value(projectOption), &error, !smokeTest && !parser.isSet(noSessionOption))) {
            if (smokeTest) return 3;
            QMessageBox::warning(&window, QObject::tr("Open project"), error);
        }
    }
#ifdef _WIN32
    if (!smokeTest) setMainWindowTaskbarIdentity(window);
#endif
    window.show();
    if (smokeTest) {
        QTimer::singleShot(1500, &window, &QWidget::close);
    } else {
        const bool restoreSession = !parser.isSet(noSessionOption) && !parser.isSet(projectOption);
        QTimer::singleShot(0, &window, [&window, restoreSession] { window.restoreStartupState(restoreSession); });
    }
    return application.exec();
}
