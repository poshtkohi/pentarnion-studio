#pragma once

#include "extension_client.hpp"

#include <string_view>

namespace penta::native_extensions::detail {

inline constexpr char requestFile[] = "request.bin";
inline constexpr char responseFile[] = "response.bin";
inline constexpr char diagnosticFile[] = "diagnostic.txt";
inline constexpr std::size_t maxDescriptorText = 256;
inline constexpr std::size_t maxDiagnosticText = 4096;
inline constexpr std::size_t maxExports = 64;

[[nodiscard]] std::uint64_t valueCount(Kind, std::uint64_t rows, std::uint64_t columns);
[[nodiscard]] std::vector<std::uint64_t> outputCapacities(const std::vector<OutputSpec>&);
[[nodiscard]] std::string binaryHash(const std::filesystem::path&);
void validateInvocation(const Invocation&);
void validateResult(const Invocation&, const Result&);
void writeRequest(const std::filesystem::path&, const Invocation&);
[[nodiscard]] Invocation readRequest(const std::filesystem::path&);
void writeResult(const std::filesystem::path&, const Result&);
[[nodiscard]] Result readResult(const std::filesystem::path&);
void writeDiagnostic(const std::filesystem::path&, std::string_view);
[[nodiscard]] std::string readDiagnostic(const std::filesystem::path&);

} // namespace penta::native_extensions::detail
