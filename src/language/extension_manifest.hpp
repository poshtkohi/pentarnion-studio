#pragma once

#include "native_extensions/extension_client.hpp"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace penta::native_extensions {

struct Port {
    std::string name;
    OutputSpec type;
};

struct Export {
    std::string name;
    std::string summary;
    std::string role;
    std::vector<Port> parameters;
    std::vector<Port> returns;
};

struct Manifest {
    std::filesystem::path manifestFile, library;
    std::shared_ptr<const std::string> source;
    std::string id, release, algebra, sha256;
    double minimumGamma = 0.0;
    double maximumGamma = 1.0;
    std::uint32_t timeoutMs = 10000;
    std::vector<Export> exports;
};

struct ExportBinding {
    std::shared_ptr<const Manifest> manifest;
    // Metadata is a Studio-owned export following all binary exports.
    std::size_t index = 0;
};

// This parses a bounded inert manifest. It never opens or loads the library.
// A snapshot resolver supplies the exact permitted contents when a review
// checks a changed source against the dependencies of the original source.
using ManifestSnapshot = std::function<std::optional<std::string>(const std::filesystem::path&)>;
Manifest readManifest(const std::filesystem::path& sourceDirectory, std::string_view requested,
                      const ManifestSnapshot& snapshot = {});

// Called only from an explicit foreground invocation. Resolves the actual file
// and ensures it remains a regular file inside the checked package directory.
std::filesystem::path resolveLibrary(const Manifest& manifest);

} // namespace penta::native_extensions
