#include "runtime/filesystem_operations.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <limits>
#include <system_error>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/syscall.h>
#endif
#endif

namespace penta::runtime::filesystem_ops {
namespace {

namespace fs = std::filesystem;
constexpr std::size_t chunkSize = 64 * 1024;

bool validUtf8(std::string_view text) {
    for (std::size_t i = 0; i < text.size();) {
        const auto first = static_cast<unsigned char>(text[i++]);
        if (first < 0x80) continue;

        unsigned trailing = 0;
        unsigned scalarValue = 0;
        unsigned minimum = 0;
        if (first >= 0xC2 && first <= 0xDF) {
            trailing = 1;
            scalarValue = first & 0x1F;
            minimum = 0x80;
        } else if (first >= 0xE0 && first <= 0xEF) {
            trailing = 2;
            scalarValue = first & 0x0F;
            minimum = 0x800;
        } else if (first >= 0xF0 && first <= 0xF4) {
            trailing = 3;
            scalarValue = first & 0x07;
            minimum = 0x10000;
        } else {
            return false;
        }
        if (trailing > text.size() - i) return false;
        for (unsigned n = 0; n < trailing; ++n) {
            const auto next = static_cast<unsigned char>(text[i++]);
            if ((next & 0xC0) != 0x80) return false;
            scalarValue = (scalarValue << 6) | (next & 0x3F);
        }
        if (scalarValue < minimum || scalarValue > 0x10FFFF ||
            (scalarValue >= 0xD800 && scalarValue <= 0xDFFF)) return false;
    }
    return true;
}

[[noreturn]] void fail(std::string_view message, const fs::path& path, const std::error_code& error = {}) {
    std::string location;
    try {
        location = toUtf8(path);
    } catch (const Error&) {
        location = "<path cannot be displayed as UTF-8>";
    }
    throw Error(std::string(message) + " '" + location + "'" +
                (error ? " (" + error.message() + ")." : "."));
}

void check(const Context& context) {
    if (context.checkpoint) context.checkpoint();
}

std::size_t pathBytes(const fs::path& path, std::size_t remaining, const fs::path& root) {
    const auto size = path.native().size();
    if (size > remaining / sizeof(fs::path::value_type))
        fail("The retained path data limit was reached in", root);
    return size * sizeof(fs::path::value_type);
}

void requireLeaf(const fs::path& path) {
    const auto leaf = path.filename();
    if (leaf.empty() || leaf == "." || leaf == "..")
        fail("An explicit file or directory name is required at", path);
}

fs::path withoutTrailingSeparators(fs::path path) {
    while (path.has_relative_path() && path.filename().empty()) path = path.parent_path();
    return path;
}

std::error_code streamError() {
    return {errno, std::generic_category()};
}

#ifdef _WIN32
std::error_code windowsError() {
    return {static_cast<int>(GetLastError()), std::system_category()};
}

// Directory junctions may be classified as directories by std::filesystem.
// Windows name-surrogate reparse points can redirect traversal elsewhere.
bool redirectsPath(DWORD tag) {
    return (tag & 0x20000000u) != 0;
}
#endif

fs::file_status statusOf(const fs::path& path) {
    std::error_code error;
    auto status = fs::symlink_status(path, error);
    if (error == std::errc::no_such_file_or_directory || error == std::errc::not_a_directory)
        return fs::file_status(fs::file_type::not_found);
    if (error) fail("Cannot inspect", path, error);
#ifdef _WIN32
    if (fs::is_directory(status)) {
        const DWORD attributes = GetFileAttributesW(path.c_str());
        if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
            WIN32_FIND_DATAW data{};
            const HANDLE handle = FindFirstFileW(path.c_str(), &data);
            if (handle == INVALID_HANDLE_VALUE) fail("Cannot inspect the directory link at", path, windowsError());
            FindClose(handle);
            if (redirectsPath(data.dwReserved0)) status.type(fs::file_type::symlink);
        }
    }
#endif
    return status;
}

Kind kindOf(fs::file_status status) {
    if (!fs::exists(status)) return Kind::Missing;
    if (fs::is_symlink(status)) return Kind::Symlink;
    if (fs::is_regular_file(status)) return Kind::File;
    if (fs::is_directory(status)) return Kind::Directory;
    return Kind::Other;
}

Status describe(const fs::path& path, fs::file_status fileStatus) {
    Status result;
    result.kind = kindOf(fileStatus);
    std::error_code error;
    if (result.kind == Kind::File) {
        result.size = fs::file_size(path, error);
        if (error) fail("Cannot read the file size of", path, error);
    }
    if (result.kind == Kind::File || result.kind == Kind::Directory) {
        const auto modified = fs::last_write_time(path, error);
        if (error) fail("Cannot read the modification time of", path, error);
        result.modifiedUnixSeconds = std::chrono::floor<std::chrono::seconds>(
            std::chrono::file_clock::to_sys(modified)).time_since_epoch().count();
    }
    return result;
}

void checkTreeDirectory(const fs::path& root, fs::path directory) {
    // Stored entries may outlive a directory rename during the operation.
    // Recheck its parent entries before opening or removing such an entry.
    for (;;) {
        if (!fs::is_directory(statusOf(directory))) fail("The directory changed while traversing", directory);
        if (directory == root) return;
        auto parent = directory.parent_path();
        if (parent == directory) fail("The entry is outside the directory being traversed at", directory);
        directory = std::move(parent);
    }
}

template<class Visit>
void walk(const Context& context, const fs::path& root, bool recursive, Visit visit) {
    std::vector<fs::path> pending;
    auto pendingBytes = pathBytes(root, context.maxBytes, root);
    pending.push_back(root);
    std::size_t count = 0;
    while (!pending.empty()) {
        auto directory = std::move(pending.back());
        pending.pop_back();
        pendingBytes -= directory.native().size() * sizeof(fs::path::value_type);
        check(context);
        checkTreeDirectory(root, directory);
        std::error_code error;
        fs::directory_iterator iterator(directory, error);
        for (; !error && iterator != fs::directory_iterator(); iterator.increment(error)) {
            const auto& path = iterator->path();
            if (count == context.maxEntries) fail("The directory entry limit was reached in", root);
            ++count;
            check(context);
            checkTreeDirectory(root, directory);
            const auto status = statusOf(path);
            if (!fs::exists(status)) fail("The entry changed while traversing", path);
            visit(path, status);
            if (recursive && fs::is_directory(status)) {
                pendingBytes += pathBytes(path, context.maxBytes - pendingBytes, root);
                pending.push_back(path);
            }
        }
        if (error) fail("Cannot list the entries in", directory, error);
    }
}

class RegularStream {
public:
    enum class Mode { Read, Append };

    RegularStream(const fs::path& path, Mode mode) : path_(path) {
        const bool read = mode == Mode::Read;
#ifdef _WIN32
        const HANDLE handle = CreateFileW(path.c_str(), read ? GENERIC_READ : FILE_APPEND_DATA,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, read ? OPEN_EXISTING : OPEN_ALWAYS,
            FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (handle == INVALID_HANDLE_VALUE) fail("Cannot open", path, windowsError());
        FILE_ATTRIBUTE_TAG_INFO info{};
        if (!GetFileInformationByHandleEx(handle, FileAttributeTagInfo, &info, sizeof(info))) {
            const auto error = windowsError();
            CloseHandle(handle);
            fail("Cannot identify the opened file at", path, error);
        }
        if (GetFileType(handle) != FILE_TYPE_DISK ||
            (info.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
            ((info.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && redirectsPath(info.ReparseTag))) {
            CloseHandle(handle);
            fail("A regular file without symbolic links is required at", path);
        }
        if (read) {
            LARGE_INTEGER size{};
            if (!GetFileSizeEx(handle, &size)) {
                const auto error = windowsError();
                CloseHandle(handle);
                fail("Cannot read the size of", path, error);
            }
            size_ = static_cast<std::uintmax_t>(size.QuadPart);
        }
        const int descriptor = _open_osfhandle(reinterpret_cast<std::intptr_t>(handle),
            _O_BINARY | (read ? _O_RDONLY : _O_WRONLY | _O_APPEND));
        if (descriptor < 0) {
            const auto error = streamError();
            CloseHandle(handle);
            fail("Cannot open a stream for", path, error);
        }
        stream_ = _fdopen(descriptor, read ? "rb" : "ab");
#else
        const int descriptor = ::open(path.c_str(), O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK |
            (read ? O_RDONLY : O_WRONLY | O_APPEND | O_CREAT), 0666);
        if (descriptor < 0) fail("Cannot open", path, streamError());
        struct ::stat info{};
        if (::fstat(descriptor, &info) != 0) {
            const auto error = streamError();
            ::close(descriptor);
            fail("Cannot identify the opened file at", path, error);
        }
        if (!S_ISREG(info.st_mode)) {
            ::close(descriptor);
            fail("A regular file is required at", path);
        }
        size_ = static_cast<std::uintmax_t>(info.st_size);
        stream_ = ::fdopen(descriptor, read ? "rb" : "ab");
#endif
        if (!stream_) {
            const auto error = streamError();
#ifdef _WIN32
            _close(descriptor);
#else
            ::close(descriptor);
#endif
            fail("Cannot open a stream for", path, error);
        }
    }

    ~RegularStream() {
        if (stream_) std::fclose(stream_);
    }

    RegularStream(const RegularStream&) = delete;
    RegularStream& operator=(const RegularStream&) = delete;

    [[nodiscard]] std::uintmax_t size() const { return size_; }

    void seek(std::uintmax_t offset) {
#ifdef _WIN32
        if (offset > static_cast<std::uintmax_t>(std::numeric_limits<std::int64_t>::max()) ||
            _fseeki64(stream_, static_cast<std::int64_t>(offset), SEEK_SET) != 0)
#else
        if (offset > static_cast<std::uintmax_t>(std::numeric_limits<off_t>::max()) ||
            ::fseeko(stream_, static_cast<off_t>(offset), SEEK_SET) != 0)
#endif
            fail("Cannot seek to the requested offset in", path_, streamError());
    }

    std::size_t read(char* buffer, std::size_t count) {
        const auto actual = std::fread(buffer, 1, count, stream_);
        if (std::ferror(stream_)) fail("Cannot read", path_, streamError());
        return actual;
    }

    void append(std::string_view bytes) {
        if (std::fwrite(bytes.data(), 1, bytes.size(), stream_) != bytes.size())
            fail("Cannot append to", path_, streamError());
    }

    void close() {
        if (std::fclose(std::exchange(stream_, nullptr)) != 0) fail("Cannot close", path_, streamError());
    }

private:
    fs::path path_;
    std::FILE* stream_ = nullptr;
    std::uintmax_t size_ = 0;
};

class StagingArea {
public:
    explicit StagingArea(const fs::path& destination) {
        static std::atomic_uint64_t sequence{0};
        for (unsigned attempt = 0; attempt < 64; ++attempt) {
            const auto tick = std::chrono::steady_clock::now().time_since_epoch().count();
            directory_ = destination.parent_path() /
                (".penta-fs-" + std::to_string(tick) + "-" + std::to_string(sequence.fetch_add(1)) + ".tmp");
#ifdef _WIN32
            if (CreateDirectoryW(directory_.c_str(), nullptr)) return;
            auto error = windowsError();
            if (error.value() == ERROR_ALREADY_EXISTS || error.value() == ERROR_FILE_EXISTS) continue;
#else
            if (::mkdir(directory_.c_str(), 0700) == 0) return;
            auto error = streamError();
            if (error == std::errc::file_exists) continue;
#endif
            fail("Cannot stage output beside", destination, error);
        }
        fail("Cannot allocate a temporary directory beside", destination);
    }

    ~StagingArea() {
        std::error_code error;
        fs::remove_all(directory_, error);
    }

    StagingArea(const StagingArea&) = delete;
    StagingArea& operator=(const StagingArea&) = delete;

    [[nodiscard]] fs::path item() const { return directory_ / "item"; }

private:
    fs::path directory_;
};

// Keep the existence check and a no-overwrite publication in one OS operation.
void renameItem(const fs::path& source, const fs::path& destination, bool overwrite) {
    std::error_code error;
#ifdef _WIN32
    const DWORD flags = MOVEFILE_WRITE_THROUGH | (overwrite ? MOVEFILE_REPLACE_EXISTING : 0);
    if (!MoveFileExW(source.c_str(), destination.c_str(), flags)) {
        error = windowsError();
        if (error.value() == ERROR_NOT_SAME_DEVICE)
            fail("Cannot move between volumes. Copy the data before removing the source. Destination", destination);
    }
#else
    if (overwrite) {
        fs::rename(source, destination, error);
    } else {
#if defined(__linux__) && defined(SYS_renameat2)
        constexpr unsigned noReplace = 1;
        if (::syscall(SYS_renameat2, AT_FDCWD, source.c_str(), AT_FDCWD, destination.c_str(), noReplace) != 0)
            error = streamError();
#else
        error = std::make_error_code(std::errc::operation_not_supported);
#endif
    }
    if (error == std::errc::cross_device_link)
        fail("Cannot move between volumes. Copy the data before removing the source. Destination", destination);
#endif
    if (error) fail("Cannot publish or move to", destination, error);
}

void validateDestination(const fs::path& destination, Kind sourceKind, bool overwrite) {
    requireLeaf(destination);
    const auto kind = kindOf(statusOf(destination));
    if (kind == Kind::Missing) return;
    if (!overwrite) fail("Destination already exists at", destination);
    if (kind != Kind::File || sourceKind == Kind::Directory)
        fail("Overwrite requires a regular destination file and a source other than a directory at", destination);
}

void checkCopyPaths(const fs::path& source, const fs::path& destination, Kind sourceKind) {
    std::error_code error;
    if (sourceKind == Kind::File && fs::is_regular_file(statusOf(destination))) {
        const bool same = fs::equivalent(source, destination, error);
        if (error) fail("Cannot compare the source and destination at", destination, error);
        if (same) fail("Source and destination describe the same file at", destination);
    }
    if (sourceKind != Kind::Directory) return;
    auto parent = fs::canonical(destination.parent_path(), error);
    if (error) fail("Cannot resolve the destination parent at", destination.parent_path(), error);
    while (!parent.empty()) {
        const auto same = fs::equivalent(source, parent, error);
        if (error) fail("Cannot compare the source and destination parent at", parent, error);
        if (same) fail("Cannot copy or move a directory into itself at", destination);
        if (parent == parent.root_path()) break;
        parent = parent.parent_path();
    }
}

std::ofstream openOutput(const fs::path& path) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream) fail("Cannot open staged output at", path, streamError());
    return stream;
}

void put(std::ofstream& stream, std::string_view bytes, const fs::path& destination) {
    stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!stream) fail("Cannot write all data to", destination, streamError());
}

void closeOutput(std::ofstream& stream, const fs::path& destination) {
    stream.close();
    if (!stream) fail("Cannot close the output for", destination, streamError());
}

void copyItem(const Context& context, const fs::path& source, const fs::path& destination,
              fs::file_status status) {
    std::error_code error;
    switch (kindOf(status)) {
    case Kind::Directory:
        fs::create_directory(destination, error);
        break;
    case Kind::Symlink:
        fs::copy_symlink(source, destination, error);
        break;
    case Kind::File: {
        RegularStream input(source, RegularStream::Mode::Read);
        auto output = openOutput(destination);
        std::array<char, chunkSize> buffer;
        for (;;) {
            check(context);
            const auto count = input.read(buffer.data(), buffer.size());
            if (count == 0) break;
            put(output, {buffer.data(), count}, destination);
        }
        closeOutput(output, destination);
#ifndef _WIN32
        constexpr auto specialPermissions = fs::perms::set_uid | fs::perms::set_gid | fs::perms::sticky_bit;
        fs::permissions(destination, status.permissions() & ~specialPermissions, fs::perm_options::replace, error);
#endif
        break;
    }
    default:
        fail("Only regular files, directories, and symlinks can be copied from", source);
    }
    if (error) fail("Cannot copy the entry at", source, error);
}

template<class Buffer>
Buffer readWhole(const Context& context, const fs::path& path) {
    check(context);
    RegularStream input(path, RegularStream::Mode::Read);
    if (input.size() > context.maxBytes) fail("The file exceeds the configured read limit at", path);
    Buffer result;
    result.reserve(static_cast<std::size_t>(input.size()));
    std::array<char, chunkSize> buffer;
    for (;;) {
        check(context);
        const auto count = input.read(buffer.data(), buffer.size());
        if (count == 0) return result;
        if (count > context.maxBytes - result.size()) fail("The file exceeds the configured read limit at", path);
        result.insert(result.end(), buffer.data(), buffer.data() + count);
    }
}

void writeContent(const Context& context, const fs::path& path, std::string_view bytes, bool overwrite, bool append) {
    check(context);
    requireLeaf(path);
    if (bytes.size() > context.maxBytes) fail("The data exceeds the configured write limit for", path);
    if (append) {
        RegularStream stream(path, RegularStream::Mode::Append);
        for (std::size_t start = 0; start < bytes.size();) {
            check(context);
            const auto count = std::min(chunkSize, bytes.size() - start);
            stream.append(bytes.substr(start, count));
            start += count;
        }
        stream.close();
        return;
    }

    validateDestination(path, Kind::File, overwrite);
    StagingArea staged(path);
    auto stream = openOutput(staged.item());
    for (std::size_t start = 0; start < bytes.size();) {
        check(context);
        const auto count = std::min(chunkSize, bytes.size() - start);
        put(stream, bytes.substr(start, count), path);
        start += count;
    }
    closeOutput(stream, path);
    check(context);
    validateDestination(path, Kind::File, overwrite);
    renameItem(staged.item(), path, overwrite);
}

} // namespace

std::filesystem::path fromUtf8(std::string_view text) {
    if (text.find('\0') != std::string_view::npos || !validUtf8(text))
        throw Error("A path must be UTF-8 text without NUL characters.");
    try {
        return fs::path(std::u8string(text.begin(), text.end()));
    } catch (const fs::filesystem_error&) {
        throw Error("The UTF-8 path cannot be represented on this filesystem.");
    }
}

std::string toUtf8(const std::filesystem::path& path) {
    try {
        auto display = path;
        const auto utf8 = display.make_preferred().u8string();
        const std::string result(utf8.begin(), utf8.end());
        if (!validUtf8(result)) throw Error("The filesystem path is not valid UTF-8.");
        return result;
    } catch (const fs::filesystem_error&) {
        throw Error("The filesystem path cannot be displayed as UTF-8.");
    }
}

std::filesystem::path absolute(const Context& context, const std::filesystem::path& path) {
    if (path.empty() || path.native().find(fs::path::value_type{}) != fs::path::string_type::npos)
        throw Error("A nonempty path without NUL characters is required.");
    if (path.is_absolute()) return withoutTrailingSeparators(path);
    if (path.has_root_name() || path.has_root_directory())
        throw Error("Use a fully qualified absolute path instead of a path relative to a drive.");
    std::error_code error;
    auto result = fs::absolute(context.base.empty() ? path : context.base / path, error);
    if (error) fail("Cannot make an absolute path from", path, error);
    return withoutTrailingSeparators(std::move(result));
}

std::filesystem::path canonical(const Context& context, const std::filesystem::path& path) {
    check(context);
    const auto resolved = absolute(context, path);
    std::error_code error;
    auto result = fs::canonical(resolved, error);
    if (error) fail("Cannot resolve", resolved, error);
    return result;
}

std::string_view kindName(Kind kind) {
    switch (kind) {
    case Kind::Missing: return "missing";
    case Kind::File: return "file";
    case Kind::Directory: return "directory";
    case Kind::Symlink: return "symlink";
    case Kind::Other: return "other";
    }
    return "other";
}

Status stat(const Context& context, const std::filesystem::path& path) {
    check(context);
    const auto resolved = absolute(context, path);
    return describe(resolved, statusOf(resolved));
}

std::vector<Entry> list(const Context& context, const std::filesystem::path& path, bool recursive) {
    const auto resolved = absolute(context, path);
    std::vector<Entry> result;
    std::size_t retainedBytes = 0;
    walk(context, resolved, recursive, [&](const fs::path& entry, fs::file_status status) {
        retainedBytes += pathBytes(entry, context.maxBytes - retainedBytes, resolved);
        auto name = entry.filename();
        retainedBytes += pathBytes(name, context.maxBytes - retainedBytes, resolved);
        result.push_back({std::move(name), entry, describe(entry, status)});
    });
    std::sort(result.begin(), result.end(), [](const Entry& lhs, const Entry& rhs) {
        return lhs.path.native() < rhs.path.native();
    });
    return result;
}

void createDirectory(const Context& context, const std::filesystem::path& path, bool parents) {
    check(context);
    const auto resolved = absolute(context, path);
    const auto kind = kindOf(statusOf(resolved));
    if (kind == Kind::Directory) return;
    if (kind != Kind::Missing) fail("Cannot create a directory over an existing entry at", resolved);
    std::error_code error;
    if (parents) fs::create_directories(resolved, error);
    else fs::create_directory(resolved, error);
    if (error) fail("Cannot create the directory at", resolved, error);
    if (!fs::is_directory(statusOf(resolved))) fail("Cannot create the directory at", resolved);
}

void copy(const Context& context, const std::filesystem::path& source,
          const std::filesystem::path& destination, bool recursive, bool overwrite) {
    check(context);
    const auto input = absolute(context, source);
    const auto output = absolute(context, destination);
    requireLeaf(input);
    const auto status = statusOf(input);
    const auto kind = kindOf(status);
    if (kind == Kind::Missing) fail("Source does not exist at", input);
    if (kind == Kind::Directory && !recursive) fail("Copying a directory requires recursive=true for", input);
    validateDestination(output, kind, overwrite);
    checkCopyPaths(input, output, kind);
    StagingArea staged(output);
    const auto stagedRoot = staged.item();
    copyItem(context, input, stagedRoot, status);
    if (kind == Kind::Directory) {
        walk(context, input, true, [&](const fs::path& entry, fs::file_status entryStatus) {
            copyItem(context, entry, stagedRoot / entry.lexically_relative(input), entryStatus);
        });
    }
    check(context);
    validateDestination(output, kind, overwrite);
    renameItem(stagedRoot, output, overwrite);
}

void move(const Context& context, const std::filesystem::path& source,
          const std::filesystem::path& destination, bool overwrite) {
    check(context);
    const auto input = absolute(context, source);
    const auto output = absolute(context, destination);
    requireLeaf(input);
    const auto kind = kindOf(statusOf(input));
    if (kind == Kind::Missing) fail("Source does not exist at", input);
    validateDestination(output, kind, overwrite);
    checkCopyPaths(input, output, kind);
    renameItem(input, output, overwrite);
}

void remove(const Context& context, const std::filesystem::path& path, bool recursive) {
    check(context);
    const auto resolved = absolute(context, path);
    requireLeaf(resolved);
    const auto kind = kindOf(statusOf(resolved));
    if (kind == Kind::Missing) return;
    auto erase = [](const fs::path& target) {
        std::error_code error;
        fs::remove(target, error);
        if (error) fail("Cannot remove", target, error);
    };
    if (kind == Kind::Directory && recursive) {
        std::vector<fs::path> entries;
        std::size_t retainedBytes = 0;
        walk(context, resolved, true, [&](const fs::path& entry, fs::file_status) {
            retainedBytes += pathBytes(entry, context.maxBytes - retainedBytes, resolved);
            entries.push_back(entry);
        });
        for (auto it = entries.rbegin(); it != entries.rend(); ++it) {
            check(context);
            checkTreeDirectory(resolved, it->parent_path());
            erase(*it);
        }
    }
    check(context);
    erase(resolved);
}

std::string readText(const Context& context, const std::filesystem::path& path) {
    const auto resolved = absolute(context, path);
    auto text = readWhole<std::string>(context, resolved);
    if (!validUtf8(text)) fail("The contents are not valid UTF-8 at", resolved);
    return text;
}

std::vector<std::uint8_t> readBytes(const Context& context, const std::filesystem::path& path) {
    return readWhole<std::vector<std::uint8_t>>(context, absolute(context, path));
}

std::vector<std::uint8_t> readBytes(const Context& context, const std::filesystem::path& path,
                                   std::uintmax_t offset, std::size_t count) {
    check(context);
    const auto resolved = absolute(context, path);
    if (count > context.maxBytes) fail("The requested byte range exceeds the configured read limit for", resolved);
    RegularStream input(resolved, RegularStream::Mode::Read);
    if (!count || offset >= input.size()) return {};
    const auto length = static_cast<std::size_t>(std::min<std::uintmax_t>(count, input.size() - offset));
    input.seek(offset);
    std::vector<std::uint8_t> bytes(length);
    auto* destination = reinterpret_cast<char*>(bytes.data());
    std::size_t total = 0;
    while (total < length) {
        check(context);
        const auto actual = input.read(destination + total, std::min(chunkSize, length - total));
        if (actual == 0) break;
        total += actual;
    }
    bytes.resize(total);
    return bytes;
}

void writeText(const Context& context, const std::filesystem::path& path, std::string_view text,
               bool overwrite, bool append) {
    const auto resolved = absolute(context, path);
    if (!validUtf8(text)) fail("The data to write must be valid UTF-8 for", resolved);
    writeContent(context, resolved, text, overwrite, append);
}

void writeBytes(const Context& context, const std::filesystem::path& path,
                std::span<const std::uint8_t> bytes, bool overwrite, bool append) {
    const auto text = bytes.empty() ? std::string_view{} :
        std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    writeContent(context, absolute(context, path), text, overwrite, append);
}

} // namespace penta::runtime::filesystem_ops
