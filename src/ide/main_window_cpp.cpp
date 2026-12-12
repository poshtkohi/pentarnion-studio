#include "ide/main_window.hpp"

#include "ide/document.hpp"
#include "language/extension_manifest.hpp"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTabWidget>
#include <QTemporaryFile>
#include <QTimer>
#include <QTreeWidget>

#include <algorithm>

namespace penta {
namespace {

constexpr qsizetype MaximumOutput = 256 * 1024;
constexpr qint64 MaximumLibrary = 64 * 1024 * 1024;
constexpr qint64 MaximumSource = 8 * 1024 * 1024;

bool fail(QString* error, const QString& message) {
    if (error) *error = message;
    return false;
}

struct CppBuild {
    QString directory;
    QString outputPath;
    QString manifestPath;
    QByteArray manifestBytes;
    QByteArray expectedHash;
    QByteArray checkInput;
    QByteArray log;
    std::shared_ptr<QTemporaryFile> temporary;
    bool timedOut = false;
};

QString sdkIncludes() {
    const QDir executable(QCoreApplication::applicationDirPath());
    const auto installed = executable.filePath(QStringLiteral("sdk/native-extensions/include"));
    const auto hasHeader = [](const QString& path) {
        return QFileInfo::exists(QDir(path).filePath(QStringLiteral("penta_native_extension.h")));
    };
    if (hasHeader(installed)) return installed;
#ifndef PENTA_DISTRIBUTION_BUILD
    const auto source = QString::fromUtf8(PENTA_CPP_SDK_DIR);
    if (hasHeader(source)) return source;
#endif
    return {};
}

QByteArray fileContents(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > MaximumSource) return {};
    return file.read(MaximumSource + 1);
}

std::size_t sourceOffset(const QByteArray& bytes, int line, int column) {
    qsizetype start = 0;
    for (int current = 1; current < line; ++current) {
        const auto newline = bytes.indexOf('\n', start);
        if (newline < 0) return std::size_t(bytes.size());
        start = newline + 1;
    }
    const auto newline = bytes.indexOf('\n', start);
    const auto end = newline < 0 ? bytes.size() : newline;
    return std::size_t(std::min(start + std::max(0, column - 1), end));
}

QString publishLibrary(const CppBuild& build) {
    if (fileContents(build.manifestPath) != build.manifestBytes)
        return QObject::tr("The extension manifest changed during the build. Build again.");
    if (QFileInfo(build.outputPath).isSymLink())
        return QObject::tr("The extension library destination is a symbolic link.");
    QFile compiled(build.temporary->fileName());
    if (!compiled.open(QIODevice::ReadOnly) || compiled.size() <= 0 || compiled.size() > MaximumLibrary)
        return QObject::tr("The compiler did not produce a valid library within the size limit.");
    const auto bytes = compiled.read(MaximumLibrary + 1);
    if (compiled.error() != QFile::NoError || bytes.size() != compiled.size() || bytes.size() > MaximumLibrary)
        return QObject::tr("Could not read the complete compiled library.");
    if (!build.expectedHash.isEmpty() && QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex() != build.expectedHash)
        return QObject::tr("The compiled library does not match the SHA-256 pinned in the extension manifest.");
    QSaveFile destination(build.outputPath);
    if (!destination.open(QIODevice::WriteOnly) || destination.write(bytes) != bytes.size() || !destination.commit())
        return QObject::tr("Could not save the extension library. %1").arg(destination.errorString());
    return {};
}

} // namespace

bool MainWindow::startCppWork(int index, bool buildLibrary, QString* error) {
    if (isWorking()) return fail(error, tr("Wait for current work to finish, or choose Stop."));
    const auto source = snapshotForDocument(index);
    if (source.path.isEmpty()) return fail(error, tr("Save the C++ document first."));
#ifdef PENTA_DISTRIBUTION_BUILD
    const auto compiler = qEnvironmentVariable("PENTA_NATIVE_COMPILER");
    if (!QFileInfo(compiler).isExecutable())
        return fail(error, tr("The bundled GCC C++ compiler is unavailable. Launch Pentarnion Studio from its installed shortcut."));
#else
    QString compiler = QString::fromUtf8(PENTA_CPP_COMPILER);
    if (!QFileInfo(compiler).isExecutable()) compiler = QStandardPaths::findExecutable(QStringLiteral("g++"));
    if (compiler.isEmpty()) return fail(error, tr("GCC C++ is unavailable. Put g++ on PATH."));
#endif

    auto state = std::make_shared<CppBuild>();
    state->directory = QFileInfo(source.path).absolutePath();
    QStringList arguments{QStringLiteral("-std=c++20"), QStringLiteral("-fdiagnostics-color=never"),
                          QStringLiteral("-fdiagnostics-column-unit=byte"), QStringLiteral("-fmessage-length=0"),
                          QStringLiteral("-fmax-errors=50")};
    const auto includes = sdkIncludes();
#ifdef PENTA_DISTRIBUTION_BUILD
    if (includes.isEmpty()) return fail(error, tr("The installed Native Extensions SDK headers are missing."));
#endif
    if (!includes.isEmpty()) arguments << QStringLiteral("-I") << includes;
    if (buildLibrary) {
        QStringList units;
        QStringList inputs;
        if (m_project && !source.projectPath.isEmpty()) {
            state->directory = m_project->rootPath;
            for (const auto& relative : m_project->sources) {
                if (ProjectService::documentKind(relative) != ProjectDocumentKind::NativeCpp) continue;
                QString path;
                if (!ProjectService::resolveSource(*m_project, relative, path, error)) return false;
                inputs << path;
                if (ProjectService::isCppTranslationUnit(path)) units << path;
            }
        } else if (ProjectService::isCppTranslationUnit(source.path)) {
            inputs << source.path;
            units << source.path;
        }
        if (units.isEmpty())
            return fail(error, tr("Add a C++ source file (.cpp, .cc, or .cxx) to the extension project."));

        const QDir folder(state->directory);
        const auto manifests = folder.entryList({QStringLiteral("*.pnx.json")}, QDir::Files | QDir::NoSymLinks);
        if (manifests.size() != 1)
            return fail(error, tr("A native extension build needs one .pnx.json manifest at the project root."));
        try {
            const auto manifest = native_extensions::readManifest(
                folder.filesystemAbsolutePath(), manifests.front().toStdString());
            state->manifestPath = folder.filePath(manifests.front());
            state->manifestBytes = QByteArray::fromStdString(*manifest.source);
            state->outputPath = QFileInfo(manifest.library).absoluteFilePath();
            state->expectedHash = QByteArray::fromStdString(manifest.sha256);
        } catch (const std::exception& exception) {
            return fail(error, QString::fromUtf8(exception.what()));
        }
        for (const auto& path : inputs) {
            const int open = indexOfPath(path);
            if (open < 0) continue;
            auto* document = m_documents[open].document;
            if (document->isModified() && !document->save(error)) return false;
        }
        const auto temporaryName = folder.filePath(QStringLiteral(".penta-cpp-XXXXXX.") +
                                                    QFileInfo(state->outputPath).suffix());
        state->temporary = std::make_shared<QTemporaryFile>(temporaryName);
        if (!state->temporary->open()) return fail(error, state->temporary->errorString());
        state->temporary->close();
        arguments << QStringLiteral("-O2") << QStringLiteral("-shared") << QStringLiteral("-DPENTA_NATIVE_EXTENSION_BUILD");
#ifndef Q_OS_WIN
        arguments << QStringLiteral("-fPIC") << QStringLiteral("-fvisibility=hidden");
#endif
#ifdef Q_OS_LINUX
        arguments << QStringLiteral("-Wl,--no-undefined");
#endif
        arguments << QStringLiteral("-I") << state->directory << QStringLiteral("-x") << QStringLiteral("c++")
                  << units << QStringLiteral("-o") << state->temporary->fileName();
    } else {
        auto file = QDir::fromNativeSeparators(source.path).toUtf8();
        file.replace("\\", "\\\\");
        file.replace("\"", "\\\"");
        state->checkInput = "#line 1 \"" + file + "\"\n" + source.source;
        if (state->checkInput.size() > MaximumSource)
            return fail(error, tr("The C++ buffer exceeds the syntax-check size limit."));
        const auto includeRoot = m_project && !source.projectPath.isEmpty() ? m_project->rootPath : state->directory;
        arguments << QStringLiteral("-iquote") << state->directory << QStringLiteral("-I") << includeRoot
                  << QStringLiteral("-fsyntax-only") << QStringLiteral("-x") << QStringLiteral("c++") << QStringLiteral("-");
        if (!ProjectService::isCppTranslationUnit(source.path))
            arguments << QStringLiteral("-Wno-pragma-once-outside-header");
    }

    auto* process = new QProcess(this);
    process->setWorkingDirectory(state->directory);
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    process->setProcessEnvironment(environment);
    process->setProcessChannelMode(QProcess::MergedChannels);
    const auto collect = [process, state] {
        const auto next = process->readAll();
        if (state->log.size() < MaximumOutput)
            state->log += next.left(MaximumOutput - state->log.size());
    };
    auto* timer = new QTimer(process);
    timer->setSingleShot(true);
    const auto finish = [this, process, state, source, collect, timer](bool success, QString failure) {
        if (m_cppCompiler != process) return;
        timer->stop();
        collect();
        m_cppCompiler = nullptr;
        m_workPending = false;
        if (m_closing) { process->deleteLater(); return; }
        if (process->property("pentaCppCancelled").toBool()) failure = tr("GCC work cancelled.");
        else if (state->timedOut) failure = tr("GCC exceeded the compiler time limit.");
        else {
            showCppDiagnostics(source, state->directory, state->log);
            if (success && state->temporary) failure = publishLibrary(*state);
        }
        if (!failure.isEmpty()) appendCommandOutput(failure);
        const auto message = !failure.isEmpty() ? failure :
            state->temporary ? tr("Built %1.").arg(QDir::toNativeSeparators(state->outputPath)) :
                               tr("GCC syntax check finished.");
        if (state->temporary && failure.isEmpty()) appendCommandOutput(message);
        statusBar()->showMessage(message, 10000);
        updateUi();
        emit workFinished(false, false);
        process->deleteLater();
    };
    connect(process, &QProcess::readyRead, this, collect);
    connect(process, &QProcess::started, this, [process, state] {
        if (!state->checkInput.isEmpty()) process->write(state->checkInput);
        process->closeWriteChannel();
    });
    connect(process, &QProcess::errorOccurred, this, [this, process, finish](QProcess::ProcessError code) {
        if (code == QProcess::FailedToStart) finish(false, tr("Could not start GCC. %1").arg(process->errorString()));
    });
    connect(process, &QProcess::finished, this, [this, finish](int code, QProcess::ExitStatus status) {
        const bool success = code == 0 && status == QProcess::NormalExit;
        finish(success, success ? QString{} : tr("GCC failed. See Problems and Command Window for details."));
    });
    connect(timer, &QTimer::timeout, this, [state, process] {
        state->timedOut = true;
        process->kill();
    });
    m_cppCompiler = process;
    m_problems->clear();
    m_workPending = true;
    m_latestRequest = 0;
    m_latestKind = WorkKind::CheckFile;
    statusBar()->showMessage(buildLibrary ? tr("Building native extension with GCC…") : tr("Checking C++ syntax with GCC…"));
    updateUi();
    process->start(compiler, arguments);
    timer->start(buildLibrary ? 300000 : 120000);
    return true;
}

void MainWindow::showCppDiagnostics(const SourceSnapshot& current, const QString& directory, const QByteArray& log) {
    if (log.isEmpty()) return;
    const auto plain = QString::fromUtf8(log);
    appendCommandOutput(plain.trimmed());
    static const QRegularExpression format(
        QStringLiteral(R"gcc(^(.+?):(\d+)(?::(\d+))?: (fatal error|error|warning|note): (.*)$)gcc"));
    QHash<QString, SourceSnapshot> sources;
    for (const auto& line : plain.split(QLatin1Char('\n'))) {
        const auto match = format.match(line.trimmed());
        if (!match.hasMatch()) continue;
        auto path = QDir::fromNativeSeparators(match.captured(1));
        if (!QDir::isAbsolutePath(path)) path = QDir(directory).absoluteFilePath(path);
        path = QDir::cleanPath(path);
        if (ProjectService::documentKind(path) != ProjectDocumentKind::NativeCpp) continue;
        if (!sources.contains(path)) {
            auto& snapshot = sources[path];
            snapshot.path = path;
            snapshot.retainedFrame = true;
            snapshot.source = Document::canonicalIdentity(path) == Document::canonicalIdentity(current.path)
                ? current.source : fileContents(path);
        }
        const auto& snapshot = sources[path];
        if (snapshot.source.isEmpty()) continue;
        const auto severity = match.captured(4);
        const auto offset = sourceOffset(snapshot.source, match.captured(2).toInt(), match.captured(3).toInt());
        appendProblems(snapshot, {{severity.endsWith(QStringLiteral("error")) ? language::Severity::Error
                                                                             : language::Severity::Warning,
                                   severity == QStringLiteral("note") ? "GCC note" : "GCC",
                                   match.captured(5).toStdString(), {offset, 1}}});
    }
    if (auto* dock = findChild<QDockWidget*>(problemCount() ? QStringLiteral("problemsDock")
                                                           : QStringLiteral("resultsDock"))) {
        dock->show();
        dock->raise();
    }
}

} // namespace penta
