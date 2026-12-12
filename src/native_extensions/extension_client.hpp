#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace penta::native_extensions {

enum class Kind : std::uint32_t { Real = 1, RealMatrix = 2, Pentarnion = 3, PentarnionMatrix = 4 };

inline constexpr std::uint64_t maxValueDoubles = 1'048'576;
inline constexpr std::uint64_t maxCallDoubles = 4'194'304;
inline constexpr std::uint32_t maxArguments = 16;
inline constexpr std::uint32_t maxTimeoutMs = 300'000;

struct Value {
    Kind kind = Kind::Real;
    std::uint64_t rows = 1, columns = 1;
    std::vector<double> values;
};

struct OutputSpec {
    Kind kind = Kind::Real;
    std::uint64_t rows = 1, columns = 1; // Zero matches any positive matrix dimension.
};

struct Invocation {
    std::filesystem::path library, hostExecutable;
    std::string packageId, packageVersion, exportName, sha256;
    double gamma = 1.0;
    std::uint32_t timeoutMs = 10'000;
    std::vector<Value> inputs;
    std::vector<OutputSpec> outputs;
};

struct Result {
    std::vector<Value> outputs;
    std::string sha256;
};

class ExtensionError : public std::runtime_error {
public:
    explicit ExtensionError(const std::string& message, bool wasCancelled = false)
        : std::runtime_error(message), cancelled_(wasCancelled) {}
    [[nodiscard]] bool cancelled() const noexcept { return cancelled_; }
private:
    bool cancelled_;
};

// Blocking and serial. The calling thread can signal cancellation via the flag.
// An empty hostExecutable resolves penta-extension-host beside this executable.
[[nodiscard]] Result invoke(const Invocation&, const std::shared_ptr<std::atomic_bool>& cancellation = {});

} // namespace penta::native_extensions
