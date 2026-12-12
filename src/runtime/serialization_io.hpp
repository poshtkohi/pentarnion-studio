#pragma once

#include "runtime/filesystem_operations.hpp"

#include <nlohmann/json_fwd.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace penta::runtime::serialization_io {

struct Context {
    filesystem_ops::Context files;
    std::size_t maxBytes = 8 * 1024 * 1024;
    std::size_t maxNodes = 250000;
    std::size_t maxDepth = 128;
};

class Error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

[[nodiscard]] std::string toJson(const Context& context, const nlohmann::json& payload, bool pretty = false);
[[nodiscard]] nlohmann::json fromJson(const Context& context, std::string_view document);

[[nodiscard]] std::vector<std::uint8_t> toBinary(const Context& context, const nlohmann::json& payload);
[[nodiscard]] nlohmann::json fromBinary(const Context& context, std::span<const std::uint8_t> document);

void saveJson(const Context& context, const std::filesystem::path& path, const nlohmann::json& payload,
              bool overwrite = false);
[[nodiscard]] nlohmann::json loadJson(const Context& context, const std::filesystem::path& path);

void saveBinary(const Context& context, const std::filesystem::path& path, const nlohmann::json& payload,
                bool overwrite = false);
[[nodiscard]] nlohmann::json loadBinary(const Context& context, const std::filesystem::path& path);

} // namespace penta::runtime::serialization_io
