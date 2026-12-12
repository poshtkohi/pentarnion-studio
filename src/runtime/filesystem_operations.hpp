#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace penta::runtime::filesystem_ops {

// The interpreter supplies its own cancellation and operation accounting.
struct Context {
    std::filesystem::path base;
    std::function<void()> checkpoint;
    std::size_t maxBytes = 64 * 1024 * 1024;
    std::size_t maxEntries = 100000;
};

class Error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

enum class Kind { Missing, File, Directory, Symlink, Other };

struct Status {
    Kind kind = Kind::Missing;
    std::uintmax_t size = 0;
    std::int64_t modifiedUnixSeconds = 0;
};

struct Entry {
    std::filesystem::path name;
    std::filesystem::path path;
    Status status;
};

[[nodiscard]] std::filesystem::path fromUtf8(std::string_view text);
[[nodiscard]] std::string toUtf8(const std::filesystem::path& path);
[[nodiscard]] std::filesystem::path absolute(const Context& context, const std::filesystem::path& path);
[[nodiscard]] std::filesystem::path canonical(const Context& context, const std::filesystem::path& path);

[[nodiscard]] std::string_view kindName(Kind kind);
[[nodiscard]] Status stat(const Context& context, const std::filesystem::path& path);
[[nodiscard]] std::vector<Entry> list(const Context& context, const std::filesystem::path& path,
                                      bool recursive = false);

void createDirectory(const Context& context, const std::filesystem::path& path, bool parents);
void copy(const Context& context, const std::filesystem::path& source,
          const std::filesystem::path& destination, bool recursive, bool overwrite);
void move(const Context& context, const std::filesystem::path& source,
          const std::filesystem::path& destination, bool overwrite);
void remove(const Context& context, const std::filesystem::path& path, bool recursive);

[[nodiscard]] std::string readText(const Context& context, const std::filesystem::path& path);
[[nodiscard]] std::vector<std::uint8_t> readBytes(const Context& context, const std::filesystem::path& path);
[[nodiscard]] std::vector<std::uint8_t> readBytes(const Context& context, const std::filesystem::path& path,
                                                 std::uintmax_t offset, std::size_t count);
void writeText(const Context& context, const std::filesystem::path& path, std::string_view text,
               bool overwrite, bool append = false);
void writeBytes(const Context& context, const std::filesystem::path& path,
                std::span<const std::uint8_t> bytes, bool overwrite, bool append = false);

} // namespace penta::runtime::filesystem_ops
