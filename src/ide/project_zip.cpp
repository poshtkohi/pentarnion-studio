#include "ide/project_zip.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryFile>
#include <algorithm>
#include <array>
#include <filesystem>
#include <limits>
#include <utility>
#include <minizip/zip.h>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace penta {
namespace {

constexpr auto utf8NameFlag = 1UL << 11;
#ifdef Q_OS_WIN
constexpr auto pathSensitivity = Qt::CaseInsensitive;
#else
constexpr auto pathSensitivity = Qt::CaseSensitive;
#endif

QString message(const char* text) {
    return QCoreApplication::translate("ProjectZip", text);
}

struct ArchiveError {
    QString text;
};

[[noreturn]] void fail(QString text) {
    throw ArchiveError{std::move(text)};
}

void checkCancelled(const std::atomic_bool* cancelled) {
    if (cancelled && cancelled->load(std::memory_order_relaxed))
        fail(message("ZIP creation was cancelled."));
}

bool isLink(const QFileInfo& info) {
    return info.isSymbolicLink() || info.isJunction();
}

void requireOrdinaryPath(const QFileInfo& info) {
    const auto path = info.absoluteFilePath();
    if (isLink(info) || (!info.isDir() && !info.isFile()) ||
        info.canonicalFilePath().compare(path, pathSensitivity) != 0)
        fail(message("Cannot archive %1. Select a regular file or folder without linked paths.").arg(QDir::toNativeSeparators(path)));
}

void requireOrdinaryAncestors(QFileInfo info) {
    while (!info.isRoot()) {
        requireOrdinaryPath(info);
        const auto parent = info.absolutePath();
        if (parent == info.absoluteFilePath()) break;
        info.setFile(parent);
    }
}

bool destinationExists(const QFileInfo& info) {
    return info.exists() || isLink(info);
}

struct ArchiveStream {
    QTemporaryFile& file;
    bool failed = false;

    static voidpf ZCALLBACK open(voidpf opaque, const void*, int mode) {
        return (mode & ZLIB_FILEFUNC_MODE_CREATE) ? opaque : nullptr;
    }

    static uLong ZCALLBACK read(voidpf, voidpf stream, void* buffer, uLong size) {
        auto& target = *static_cast<ArchiveStream*>(stream);
        const auto bytes = target.file.read(static_cast<char*>(buffer), size);
        if (bytes >= 0) return static_cast<uLong>(bytes);
        target.failed = true;
        return 0;
    }

    static uLong ZCALLBACK write(voidpf, voidpf stream, const void* buffer, uLong size) {
        auto& target = *static_cast<ArchiveStream*>(stream);
        const auto bytes = target.file.write(static_cast<const char*>(buffer), size);
        if (bytes == static_cast<qint64>(size)) return size;
        target.failed = true;
        return 0;
    }

    static ZPOS64_T ZCALLBACK tell(voidpf, voidpf stream) {
        auto& target = *static_cast<ArchiveStream*>(stream);
        const auto position = target.file.pos();
        if (position < 0) target.failed = true;
        return static_cast<ZPOS64_T>(position);
    }

    static long ZCALLBACK seek(voidpf, voidpf stream, ZPOS64_T offset, int origin) {
        auto& target = *static_cast<ArchiveStream*>(stream);
        qint64 base = 0;
        if (origin == ZLIB_FILEFUNC_SEEK_CUR) base = target.file.pos();
        else if (origin == ZLIB_FILEFUNC_SEEK_END) base = target.file.size();
        constexpr auto maximum = std::numeric_limits<qint64>::max();
        if (base >= 0 && offset <= static_cast<ZPOS64_T>(maximum - base) &&
            target.file.seek(base + static_cast<qint64>(offset))) return 0;
        target.failed = true;
        return -1;
    }

    static int ZCALLBACK close(voidpf, voidpf) { return 0; }

    static int ZCALLBACK error(voidpf, voidpf stream) {
        return static_cast<ArchiveStream*>(stream)->failed ? 1 : 0;
    }
};

class Archive {
public:
    explicit Archive(ArchiveStream& stream) {
        zlib_filefunc64_def functions{
            ArchiveStream::open, ArchiveStream::read, ArchiveStream::write, ArchiveStream::tell,
            ArchiveStream::seek, ArchiveStream::close, ArchiveStream::error, &stream};
        handle_ = zipOpen2_64("project-archive", APPEND_STATUS_CREATE, nullptr, &functions);
        if (!handle_) fail(message("Cannot start writing the ZIP archive."));
    }

    ~Archive() { if (handle_) zipClose(handle_, nullptr); }
    Archive(const Archive&) = delete;
    Archive& operator=(const Archive&) = delete;

    zipFile handle() const { return handle_; }

    void finish() {
        if (zipClose(std::exchange(handle_, nullptr), nullptr) != ZIP_OK)
            fail(message("Cannot finish the ZIP archive."));
    }

private:
    zipFile handle_ = nullptr;
};

#ifdef Q_OS_WIN
QString extendedWindowsPath(const QString& path) {
    const auto native = QDir::toNativeSeparators(path);
    if (native.startsWith(QStringLiteral("\\\\?\\"))) return native;
    if (native.startsWith(QStringLiteral("\\\\")))
        return QStringLiteral("\\\\?\\UNC\\") + native.mid(2);
    return QStringLiteral("\\\\?\\") + native;
}
#endif

void openRegularFile(QFile& file, const QString& path) {
    int descriptor = -1;
#ifdef Q_OS_WIN
    const auto expectedPath = extendedWindowsPath(path).toStdWString();
    const HANDLE handle = CreateFileW(expectedPath.c_str(), GENERIC_READ, FILE_SHARE_READ,
        nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (handle != INVALID_HANDLE_VALUE) {
        BY_HANDLE_FILE_INFORMATION info{};
        const auto required = GetFinalPathNameByHandleW(handle, nullptr, 0, FILE_NAME_NORMALIZED);
        std::wstring actualPath(required, L'\0');
        const auto length = required
            ? GetFinalPathNameByHandleW(handle, actualPath.data(), required, FILE_NAME_NORMALIZED) : 0;
        if (GetFileType(handle) == FILE_TYPE_DISK && GetFileInformationByHandle(handle, &info) &&
            !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) &&
            length > 0 && length < required &&
            CompareStringOrdinal(actualPath.data(), static_cast<int>(length), expectedPath.c_str(), -1, TRUE) == CSTR_EQUAL)
            descriptor = _open_osfhandle(reinterpret_cast<intptr_t>(handle), _O_RDONLY | _O_BINARY);
        if (descriptor < 0) CloseHandle(handle);
    }
#else
    const auto native = QFile::encodeName(path);
    descriptor = ::open(native.constData(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (descriptor >= 0) {
        struct stat opened{}, current{};
        if (fstat(descriptor, &opened) != 0 || !S_ISREG(opened.st_mode) ||
            lstat(native.constData(), &current) != 0 || opened.st_dev != current.st_dev ||
            opened.st_ino != current.st_ino) {
            ::close(descriptor);
            descriptor = -1;
        }
    }
#endif
    if (descriptor >= 0 && file.open(descriptor, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle))
        return;
    if (descriptor >= 0) {
#ifdef Q_OS_WIN
        _close(descriptor);
#else
        ::close(descriptor);
#endif
    }
    fail(message("Cannot safely read %1. It may have moved or be in use.").arg(QDir::toNativeSeparators(path)));
}

zip_fileinfo entryMetadata(const QFileInfo& info, bool directory) {
    zip_fileinfo metadata{};
    const auto modified = info.lastModified();
    const auto date = modified.date();
    const auto time = modified.time();
    metadata.tmz_date = modified.isValid()
        ? tm_zip{time.second(), time.minute(), time.hour(), date.day(), date.month() - 1,
                 std::clamp(date.year(), 1980, 2044)}
        : tm_zip{0, 0, 0, 1, 0, 1980};
    if (directory) metadata.external_fa = 0x10;
    return metadata;
}

QString entryComponent(const QString& name) {
    if (name.isEmpty() || name == QStringLiteral(".") || name == QStringLiteral("..") ||
        name.contains(u'\\') || name.contains(u'/') || name.contains(u':') || name.contains(QChar::Null))
        fail(message("An item has a filename that cannot be stored safely in a ZIP archive."));
    return name;
}

void writeEntry(Archive& archive, const QFileInfo& info, const QString& entryName,
                const std::atomic_bool* cancelled) {
    const bool directory = info.isDir();
    const auto name = entryName.toUtf8();
    if (name.size() > 65535)
        fail(message("The ZIP entry name is too long for %1.").arg(QDir::toNativeSeparators(info.absoluteFilePath())));
    auto metadata = entryMetadata(info, directory);
    QFile source;
    const auto expectedBytes = directory ? 0 : info.size();
    const auto changed = [&] {
        fail(message("%1 changed while the ZIP was being created.").arg(QDir::toNativeSeparators(info.absoluteFilePath())));
    };
    if (!directory) {
        openRegularFile(source, info.absoluteFilePath());
        if (source.size() != expectedBytes) changed();
    }
    // Allow for DEFLATE overhead when the uncompressed size is close to 4 GiB.
    const bool zip64 = expectedBytes >= 0xff000000LL;
    if (zipOpenNewFileInZip4_64(archive.handle(), name.constData(), &metadata, nullptr, 0,
            nullptr, 0, nullptr, directory ? 0 : Z_DEFLATED, Z_DEFAULT_COMPRESSION, 0,
            -MAX_WBITS, DEF_MEM_LEVEL, Z_DEFAULT_STRATEGY, nullptr, 0, 0, utf8NameFlag, zip64) != ZIP_OK)
        fail(message("Cannot create the ZIP entry for %1.").arg(QDir::toNativeSeparators(info.absoluteFilePath())));
    if (!directory) {
        std::array<char, 64 * 1024> buffer;
        auto remaining = expectedBytes;
        while (remaining > 0) {
            checkCancelled(cancelled);
            const auto bytes = source.read(buffer.data(), std::min<qint64>(remaining, buffer.size()));
            if (bytes <= 0)
                fail(message("Cannot finish reading %1.").arg(QDir::toNativeSeparators(info.absoluteFilePath())));
            if (zipWriteInFileInZip(archive.handle(), buffer.data(), static_cast<unsigned>(bytes)) != ZIP_OK)
                fail(message("Cannot write the ZIP entry for %1.").arg(QDir::toNativeSeparators(info.absoluteFilePath())));
            remaining -= bytes;
        }
        const QFileInfo current(info.absoluteFilePath());
        requireOrdinaryPath(current);
        if (current.size() != expectedBytes || current.lastModified() != info.lastModified() ||
            current.metadataChangeTime() != info.metadataChangeTime()) changed();
    }
    if (zipCloseFileInZip(archive.handle()) != ZIP_OK)
        fail(message("Cannot finish the ZIP entry for %1.").arg(QDir::toNativeSeparators(info.absoluteFilePath())));
}

void archiveTree(Archive& archive, const QFileInfo& info, QString name, const std::atomic_bool* cancelled) {
    checkCancelled(cancelled);
    requireOrdinaryPath(info);
    if (info.isDir()) name += u'/';
    writeEntry(archive, info, name, cancelled);
    if (!info.isDir()) return;
    std::error_code error;
    std::filesystem::directory_iterator iterator(info.filesystemAbsoluteFilePath(), error), end;
    while (!error && iterator != end) {
        checkCancelled(cancelled);
        const QFileInfo child(iterator->path());
        archiveTree(archive, child, name + entryComponent(child.fileName()), cancelled);
        iterator.increment(error);
    }
    if (error) fail(message("Cannot list all files in %1 (%2).").arg(QDir::toNativeSeparators(info.absoluteFilePath()),
        QString::fromStdString(error.message())));
    const QFileInfo current(info.absoluteFilePath());
    requireOrdinaryPath(current);
    if (current.lastModified() != info.lastModified())
        fail(message("%1 changed while the ZIP was being created.").arg(QDir::toNativeSeparators(info.absoluteFilePath())));
}

} // namespace

bool createProjectZip(const QString& sourcePath, const QString& destinationPath,
                      QString* error, const std::atomic_bool* cancelled) {
    if (error) error->clear();
    try {
        checkCancelled(cancelled);
        const QFileInfo source(QDir::cleanPath(QFileInfo(sourcePath).absoluteFilePath()));
        const QFileInfo destination(QDir::cleanPath(QFileInfo(destinationPath).absoluteFilePath()));
        requireOrdinaryPath(source);
        requireOrdinaryAncestors(source);
        if (destinationExists(destination)) fail(message("An item already exists at the ZIP destination."));
        const QFileInfo destinationFolder(destination.absolutePath());
        if (!destinationFolder.isDir()) fail(message("Choose an existing folder for the ZIP archive."));
        requireOrdinaryAncestors(destinationFolder);
        const QString path = destination.absoluteFilePath();
        const QString sourcePrefix = source.absoluteFilePath() + u'/';
        if (source.isDir() && path.startsWith(sourcePrefix, pathSensitivity))
            fail(message("Save the ZIP outside the folder being archived."));

        QTemporaryFile temporary(QDir(destination.absolutePath()).filePath(QStringLiteral(".penta-zip-XXXXXX")));
        if (!temporary.open()) fail(message("Cannot create the ZIP in %1 (%2).")
            .arg(QDir::toNativeSeparators(destination.absolutePath()), temporary.errorString()));
        ArchiveStream stream{temporary};
        Archive archive(stream);
        archiveTree(archive, source, entryComponent(source.fileName()), cancelled);
        archive.finish();
        if (stream.failed || !temporary.flush())
            fail(message("Cannot finish writing the ZIP archive (%1).").arg(temporary.errorString()));
        checkCancelled(cancelled);
        requireOrdinaryAncestors(QFileInfo(destination.absolutePath()));
        if (destinationExists(QFileInfo(path))) fail(message("An item already exists at the ZIP destination."));
        if (!temporary.rename(path))
            fail(message("Cannot publish the ZIP archive at %1 (%2).").arg(QDir::toNativeSeparators(path), temporary.errorString()));
        temporary.setAutoRemove(false);
        return true;
    } catch (const ArchiveError& failure) {
        if (error) *error = failure.text;
    } catch (const std::exception& failure) {
        if (error) *error = message("Cannot create the ZIP archive (%1).")
            .arg(QString::fromLocal8Bit(failure.what()));
    }
    return false;
}

} // namespace penta
