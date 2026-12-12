#include "release_update.hpp"

#include <QAction>
#include <QDesktopServices>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QRegularExpression>
#include <QTimer>
#include <QWidget>

namespace penta::desktop {
namespace {

constexpr qint64 maximumResponseBytes = 1024 * 1024;

bool validRepository(const QString& repository)
{
    static const QRegularExpression pattern(
        QStringLiteral("\\A[A-Za-z0-9][A-Za-z0-9-]*/[A-Za-z0-9_][A-Za-z0-9_.-]*\\z"));
    return pattern.match(repository).hasMatch();
}

QUrl httpsUrl(const QString& host, const QString& path)
{
    QUrl url;
    url.setScheme(QStringLiteral("https"));
    url.setHost(host);
    url.setPath(path);
    return url;
}

QUrl verifiedReleaseUrl(const QString& reported, const QString& repository, const QString& suffix)
{
    const QUrl candidate(reported, QUrl::StrictMode);
    const QString prefix = QLatin1Char('/') + repository;
    const QString path = candidate.path(QUrl::FullyDecoded);
    if (!candidate.isValid() || candidate.scheme() != QStringLiteral("https")
        || candidate.authority() != QStringLiteral("github.com") || candidate.hasQuery()
        || candidate.hasFragment() || !path.startsWith(prefix, Qt::CaseInsensitive)
        || path.mid(prefix.size()) != suffix)
        return {};
    return httpsUrl(QStringLiteral("github.com"), prefix + suffix);
}

QUrl windowsInstaller(const QJsonArray& assets, const QString& repository, const QString& tag)
{
    static const QRegularExpression versionedName(
        QStringLiteral("\\APentarnion-Studio-[A-Za-z0-9._-]*Windows[A-Za-z0-9._-]*x64[A-Za-z0-9._-]*\\.exe\\z"));
    const QString standardName = QStringLiteral("Pentarnion Studio Installer.exe");
    QUrl versioned;
    for (const auto& value : assets) {
        const QJsonObject asset = value.toObject();
        const QString name = asset.value(QStringLiteral("name")).toString();
        if (asset.value(QStringLiteral("state")).toString() != QStringLiteral("uploaded")
            || (name != standardName && !versionedName.match(name).hasMatch()))
            continue;
        const QString path = QStringLiteral("/releases/download/") + tag + QLatin1Char('/') + name;
        const QUrl download = verifiedReleaseUrl(asset.value(QStringLiteral("browser_download_url")).toString(),
                                                 repository, path);
        if (!download.isEmpty()) {
            if (name == standardName)
                return download;
            if (versioned.isEmpty())
                versioned = download;
        }
    }
    return versioned;
}

} // namespace

QVersionNumber stableStudioVersion(const QString& version)
{
    static const QRegularExpression pattern(QStringLiteral(
        "\\Av?((?:0|[1-9][0-9]{0,8})\\.(?:0|[1-9][0-9]{0,8})(?:\\.(?:0|[1-9][0-9]{0,8}))?)"
        "(?:\\+[A-Za-z0-9-]+(?:\\.[A-Za-z0-9-]+)*)?\\z"));
    const auto match = pattern.match(version);
    return match.hasMatch() ? QVersionNumber::fromString(match.captured(1)) : QVersionNumber{};
}

std::optional<StudioRelease> studioReleaseFromGitHub(const QByteArray& json, const QString& repository)
{
    if (!validRepository(repository) || json.size() > maximumResponseBytes)
        return std::nullopt;

    const QJsonObject release = QJsonDocument::fromJson(json).object();
    const auto draft = release.value(QStringLiteral("draft"));
    const auto prerelease = release.value(QStringLiteral("prerelease"));
    if (!draft.isBool() || draft.toBool() || !prerelease.isBool() || prerelease.toBool())
        return std::nullopt;

    const QString tag = release.value(QStringLiteral("tag_name")).toString();
    const QVersionNumber version = stableStudioVersion(tag);
    const QUrl page = verifiedReleaseUrl(release.value(QStringLiteral("html_url")).toString(),
                                         repository, QStringLiteral("/releases/tag/") + tag);
    if (version.isNull() || page.isEmpty())
        return std::nullopt;

    return StudioRelease{version, page, windowsInstaller(release.value(QStringLiteral("assets")).toArray(),
                                                         repository, tag)};
}

void checkForStudioUpdates(QWidget& window, QAction& command, const QString& productVersion,
                           const QString& releaseVersion)
{
    const QString repository = QStringLiteral(PENTA_GITHUB_RELEASE_REPOSITORY);
    const QString title = QObject::tr("Check for Updates");
    if (!validRepository(repository)) {
        QMessageBox::information(&window, title,
            QObject::tr("The release address is not configured for this Studio build."));
        return;
    }
    if (!command.isEnabled())
        return;

    command.setEnabled(false);
    auto* manager = new QNetworkAccessManager(&window);
    QNetworkRequest request(httpsUrl(QStringLiteral("api.github.com"),
        QStringLiteral("/repos/") + repository + QStringLiteral("/releases/latest")));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setRawHeader("User-Agent", "PentarnionStudio/" + releaseVersion.toUtf8());
    auto* reply = manager->get(request);
    reply->setReadBufferSize(maximumResponseBytes + 1);
    QObject::connect(reply, &QNetworkReply::readyRead, reply, [reply] {
        if (reply->bytesAvailable() > maximumResponseBytes)
            reply->abort();
    });
    QTimer::singleShot(15000, reply, [reply] {
        if (reply->isRunning())
            reply->abort();
    });
    QObject::connect(reply, &QNetworkReply::finished, &window,
        [manager, reply, &window, &command, repository, productVersion, releaseVersion, title] {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool completed = reply->error() == QNetworkReply::NoError && status == 200;
        const auto release = completed ? studioReleaseFromGitHub(reply->read(maximumResponseBytes + 1), repository)
                                       : std::optional<StudioRelease>{};
        manager->deleteLater();
        command.setEnabled(true);

        const auto offerLink = [&window, &title](const QString& message, const QString& label,
                                                 const QUrl& destination) {
            QMessageBox prompt(QMessageBox::Information, title, message, QMessageBox::Cancel, &window);
            auto* open = prompt.addButton(label, QMessageBox::AcceptRole);
            prompt.exec();
            if (prompt.clickedButton() == open && !QDesktopServices::openUrl(destination))
                QMessageBox::warning(&window, title, QObject::tr("Studio couldn't open your web browser."));
        };
        const QString releaseLabel = QObject::tr("Open Release Page");
        if (status == 404) {
            offerLink(QObject::tr("There is no published stable release to download yet."), releaseLabel,
                httpsUrl(QStringLiteral("github.com"), QLatin1Char('/') + repository + QStringLiteral("/releases")));
            return;
        }
        if (!release) {
            QMessageBox::warning(&window, title,
                QObject::tr("Studio couldn't verify the latest GitHub release. Please try again later."));
            return;
        }
        const QVersionNumber installed = stableStudioVersion(releaseVersion);
        if (installed.isNull()) {
            QMessageBox::warning(&window, title, QObject::tr("Studio couldn't read the installed product version."));
            return;
        }
        if (release->version.normalized() <= installed.normalized()) {
            QMessageBox::information(&window, title,
                QObject::tr("Pentarnion Studio %1 is up to date.").arg(productVersion));
            return;
        }

        QUrl destination = release->page;
        QString label = releaseLabel;
#if defined(Q_OS_WIN) && defined(Q_PROCESSOR_X86_64)
        if (!release->windowsX64Installer.isEmpty()) {
            destination = release->windowsX64Installer;
            label = QObject::tr("Download Windows x64 Installer");
        }
#endif
        offerLink(QObject::tr("Pentarnion Studio %1 is available. You have %2.")
            .arg(release->version.toString(), productVersion), label, destination);
    });
}

} // namespace penta::desktop
