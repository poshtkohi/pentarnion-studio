#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>
#include <QVersionNumber>

#include <optional>

class QAction;
class QWidget;

namespace penta::desktop {

struct StudioRelease {
    QVersionNumber version;
    QUrl page;
    QUrl windowsX64Installer;
};

QVersionNumber stableStudioVersion(const QString& version);
std::optional<StudioRelease> studioReleaseFromGitHub(const QByteArray& json, const QString& repository);
void checkForStudioUpdates(QWidget& window, QAction& command, const QString& productVersion,
                           const QString& releaseVersion);

} // namespace penta::desktop
