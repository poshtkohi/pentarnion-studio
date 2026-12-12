#pragma once

#include <QDir>
#include <QFile>
#include <QFileInfo>

#ifdef Q_OS_LINUX
namespace penta {

inline QString linuxExecutablePath() {
    return QFile::symLinkTarget(QStringLiteral("/proc/self/exe"));
}

inline void configureBundledFontconfig(const QString& executable) {
    if (executable.isEmpty() || qEnvironmentVariableIsSet("FONTCONFIG_FILE") ||
        qEnvironmentVariableIsSet("FONTCONFIG_PATH")) return;

    const auto bin = QFileInfo(executable).absoluteDir();
    const QFileInfo systemConfig(QStringLiteral("/etc/fonts/fonts.conf"));
    // SDK Fontconfig builds can encode their original SDK path.
    if (bin.exists(QStringLiteral("qt.conf")) &&
        bin.exists(QStringLiteral("libfontconfig.so.1")) && systemConfig.isReadable())
        qputenv("FONTCONFIG_FILE", QFile::encodeName(systemConfig.filePath()));
}

}
#endif
