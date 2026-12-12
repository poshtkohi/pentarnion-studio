#include "ide/desktop/release_update.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <cstdlib>
#include <iostream>

namespace {

const auto repository = QStringLiteral("poshtkohi/pentarnion-studio");
const auto base = QStringLiteral("https://github.com/poshtkohi/pentarnion-studio/releases");

void check(bool value, const char* test)
{
    if (value)
        return;
    std::cerr << test << '\n';
    std::exit(EXIT_FAILURE);
}

QByteArray release(const QString& page, const QJsonArray& assets = {}, bool prerelease = false, bool draft = false)
{
    return QJsonDocument(QJsonObject{
        {QStringLiteral("tag_name"), QStringLiteral("v1.10.2")},
        {QStringLiteral("html_url"), page},
        {QStringLiteral("draft"), draft},
        {QStringLiteral("prerelease"), prerelease},
        {QStringLiteral("assets"), assets},
    }).toJson(QJsonDocument::Compact);
}

QJsonObject asset(const QString& name, const QString& url)
{
    return {{QStringLiteral("name"), name},
            {QStringLiteral("state"), QStringLiteral("uploaded")},
            {QStringLiteral("browser_download_url"), url}};
}

} // namespace

int main()
{
    using penta::desktop::stableStudioVersion;
    using penta::desktop::studioReleaseFromGitHub;
    check(stableStudioVersion(QStringLiteral("v1.10.2")) > stableStudioVersion(QStringLiteral("1.9.15")),
          "Compare release versions numerically");
    check(stableStudioVersion(QStringLiteral("1.0")).normalized() ==
          stableStudioVersion(QStringLiteral("v1.0.0+windows.x64")).normalized(),
          "Ignore trailing zero components and build identifiers");
    check(stableStudioVersion(QStringLiteral("v2.0.0-preview.1")).isNull(),
          "Reject prerelease tags on the stable channel");

    const QString page = base + QStringLiteral("/tag/v1.10.2");
    const QString standard = QStringLiteral("Pentarnion Studio Installer.exe");
    const QString versioned = QStringLiteral("Pentarnion-Studio-1.10.2-Windows-x64.exe");
    const QString downloads = base + QStringLiteral("/download/v1.10.2/");
    const auto valid = studioReleaseFromGitHub(release(page,
        {asset(versioned, downloads + versioned),
         asset(standard, downloads + QStringLiteral("Pentarnion%20Studio%20Installer.exe"))}), repository);
    check(valid && valid->version == QVersionNumber(1, 10, 2) && valid->page == QUrl(page)
          && valid->windowsX64Installer == QUrl(downloads + standard),
          "Prefer the standard installer in the same release");

    const auto fallback = studioReleaseFromGitHub(release(page,
        {asset(standard, downloads + QStringLiteral("other.exe")), asset(versioned, downloads + versioned)}), repository);
    check(fallback && fallback->windowsX64Installer == QUrl(downloads + versioned),
          "Skip a mismatched asset URL and accept a versioned x64 installer");
    const auto unrelated = studioReleaseFromGitHub(release(page,
        {asset(standard, QStringLiteral("https://github.com/other/studio/releases/download/v1.10.2/Pentarnion%20Studio%20Installer.exe"))}), repository);
    check(unrelated && unrelated->windowsX64Installer.isEmpty(), "Use the release page if no installer link verifies");

    check(!studioReleaseFromGitHub(release(page, {}, true), repository) &&
          !studioReleaseFromGitHub(release(page, {}, false, true), repository),
          "Reject drafts and prereleases");
    check(!studioReleaseFromGitHub(release(QStringLiteral("https://example.org") + QUrl(page).path()), repository) &&
          !studioReleaseFromGitHub(release(page + QStringLiteral("?extra")), repository) &&
          !studioReleaseFromGitHub(release(base + QStringLiteral("/tag/v2.0.0")), repository),
          "Reject unexpected hosts, URL components, and tag mismatches");
    check(!studioReleaseFromGitHub(release(page), QStringLiteral("poshtkohi/../other")) &&
          !studioReleaseFromGitHub(QByteArray(1024 * 1024 + 1, 'x'), repository),
          "Reject malformed repository configuration and oversized responses");
}
