#include "extension_protocol.hpp"

#include "algebra/universal_internal.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <span>
#include <type_traits>

namespace penta::native_extensions::detail {
namespace fs = std::filesystem;
namespace {
constexpr std::uint64_t requestMagic = 0x3151455232584e50ULL;
constexpr std::uint64_t responseMagic = 0x3150535232584e50ULL;
constexpr std::uint64_t maxWireBytes = maxCallDoubles * sizeof(double) + 65536;
constexpr std::uint64_t maxBinaryBytes = 64 * 1024 * 1024;
constexpr std::size_t maxPathBytes = 32768;

bool validText(std::string_view text, std::size_t limit, bool emptyAllowed = false) {
    return text.size() <= limit && (emptyAllowed || !text.empty()) &&
        text.find('\0') == std::string_view::npos;
}

bool validHash(std::string_view hash) {
    return hash.size() == 64 && std::all_of(hash.begin(), hash.end(), [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    });
}

std::uint64_t entryWidth(Kind kind) {
    switch (kind) {
    case Kind::Real:
    case Kind::RealMatrix: return 1;
    case Kind::Pentarnion:
    case Kind::PentarnionMatrix: return 5;
    }
    throw ExtensionError("Unknown native extension value kind.");
}

bool matrixKind(Kind kind) {
    return kind == Kind::RealMatrix || kind == Kind::PentarnionMatrix;
}

bool finiteValues(std::span<const double> values) {
    return std::all_of(values.begin(), values.end(), [](double value) { return std::isfinite(value); });
}

void charge(std::uint64_t count, std::uint64_t& total) {
    if (count > maxCallDoubles - total)
        throw ExtensionError("Native extension call exceeds the total data limit.");
    total += count;
}

std::uint64_t boundedFileSize(const fs::path& path, std::uint64_t limit) {
    std::error_code error;
    const auto status = fs::symlink_status(path, error);
    if (error || !fs::is_regular_file(status))
        throw ExtensionError("Native extension file is unavailable or is not a regular file.");
    const auto size = fs::file_size(path, error);
    if (error || size > limit) throw ExtensionError("Native extension file exceeds its size limit.");
    return size;
}

class Output {
public:
    explicit Output(const fs::path& path) : stream_(path, std::ios::binary | std::ios::trunc) {
        if (!stream_) throw ExtensionError("Cannot create the native extension exchange file.");
    }

    template<class T> void number(T value) {
        static_assert(std::is_arithmetic_v<T>);
        bytes(reinterpret_cast<const char*>(&value), sizeof(value));
    }

    void text(std::string_view data) {
        number<std::uint64_t>(data.size());
        bytes(data.data(), data.size());
    }

    void value(const Value& value) {
        number(static_cast<std::uint32_t>(value.kind));
        number(value.rows);
        number(value.columns);
        number<std::uint64_t>(value.values.size());
        bytes(reinterpret_cast<const char*>(value.values.data()), value.values.size() * sizeof(double));
    }

    void finish() {
        stream_.close();
        if (!stream_) throw ExtensionError("Cannot finish writing the native extension exchange.");
    }

private:
    void bytes(const char* data, std::size_t length) {
        if (length) stream_.write(data, static_cast<std::streamsize>(length));
        if (!stream_) throw ExtensionError("Cannot write the native extension exchange.");
    }

    std::ofstream stream_;
};

class Input {
public:
    explicit Input(const fs::path& path)
        : remaining_(boundedFileSize(path, maxWireBytes)), stream_(path, std::ios::binary) {
        if (!stream_) throw ExtensionError("Cannot open the native extension exchange.");
    }

    template<class T> T number() {
        static_assert(std::is_arithmetic_v<T>);
        T value{};
        bytes(reinterpret_cast<char*>(&value), sizeof(value));
        return value;
    }

    std::string text(std::size_t limit) {
        const auto length = number<std::uint64_t>();
        if (length > limit || length > remaining_)
            throw ExtensionError("Native extension exchange contains an invalid string length.");
        std::string result(static_cast<std::size_t>(length), '\0');
        bytes(result.data(), result.size());
        return result;
    }

    std::uint32_t argumentCount() {
        const auto count = number<std::uint32_t>();
        if (count > maxArguments) throw ExtensionError("Native extension exchange contains too many values.");
        return count;
    }

    Value value(std::uint64_t& total) {
        Value result;
        result.kind = static_cast<Kind>(number<std::uint32_t>());
        result.rows = number<std::uint64_t>();
        result.columns = number<std::uint64_t>();
        const auto count = number<std::uint64_t>();
        if (count != valueCount(result.kind, result.rows, result.columns) ||
            count * sizeof(double) > remaining_)
            throw ExtensionError("Native extension exchange contains an invalid value shape.");
        charge(count, total);
        result.values.resize(static_cast<std::size_t>(count));
        bytes(reinterpret_cast<char*>(result.values.data()), result.values.size() * sizeof(double));
        if (!finiteValues(result.values)) throw ExtensionError("Native extension values must be finite.");
        return result;
    }

    void magic(std::uint64_t expected) {
        if (number<std::uint64_t>() != expected)
            throw ExtensionError("Unrecognized native extension exchange version.");
    }

    void finish() {
        if (remaining_) throw ExtensionError("Unexpected data at end of the native extension exchange.");
    }

private:
    void bytes(char* destination, std::size_t length) {
        if (length > remaining_) throw ExtensionError("Truncated native extension exchange.");
        if (length) stream_.read(destination, static_cast<std::streamsize>(length));
        if (!stream_) throw ExtensionError("Cannot read the native extension exchange.");
        remaining_ -= length;
    }

    std::uint64_t remaining_;
    std::ifstream stream_;
};
}

std::uint64_t valueCount(Kind kind, std::uint64_t rows, std::uint64_t columns) {
    const auto width = entryWidth(kind);
    if ((!matrixKind(kind) && (rows != 1 || columns != 1)) || !rows || !columns ||
        rows > maxValueDoubles / width / columns)
        throw ExtensionError("Native extension value shape exceeds its limit.");
    return rows * columns * width;
}

std::vector<std::uint64_t> outputCapacities(const std::vector<OutputSpec>& specification) {
    if (specification.empty() || specification.size() > maxArguments)
        throw ExtensionError("A native export must declare between one and sixteen outputs.");

    std::uint64_t fixed = 0;
    std::uint64_t flexible = 0;
    std::vector<std::uint64_t> capacities;
    capacities.reserve(specification.size());
    for (const auto& output : specification) {
        const auto width = entryWidth(output.kind);
        if (matrixKind(output.kind) && (!output.rows || !output.columns)) {
            const auto minimum = std::max<std::uint64_t>({1, output.rows, output.columns});
            if (minimum > maxValueDoubles / width)
                throw ExtensionError("Native extension output dimension exceeds its limit.");
            capacities.push_back(0);
            ++flexible;
        } else {
            const auto count = valueCount(output.kind, output.rows, output.columns);
            charge(count, fixed);
            capacities.push_back(count);
        }
    }

    if (flexible) {
        const std::uint64_t share = std::min(maxValueDoubles, (maxCallDoubles - fixed) / flexible);
        for (std::size_t i = 0; i < capacities.size(); ++i) {
            if (capacities[i]) continue;
            const auto& output = specification[i];
            const auto minimum = std::max<std::uint64_t>({1, output.rows, output.columns});
            if (minimum > share / entryWidth(output.kind))
                throw ExtensionError("Native extension dynamic output cannot fit within the call budget.");
            capacities[i] = share;
        }
    }
    return capacities;
}

std::string binaryHash(const fs::path& library) {
    const auto size = boundedFileSize(library, maxBinaryBytes);
    if (!size) throw ExtensionError("The native extension library is empty.");
    std::ifstream source(library, std::ios::binary);
    std::string bytes(static_cast<std::size_t>(size), '\0');
    if (!source.read(bytes.data(), static_cast<std::streamsize>(size)) ||
        source.peek() != std::char_traits<char>::eof())
        throw ExtensionError("Cannot read the complete native extension library.");
    return algebra::universal::detail::sha256(bytes);
}

void validateInvocation(const Invocation& request) {
    const auto path = request.library.u8string();
    if (!request.library.is_absolute() || path.empty() || path.size() > maxPathBytes ||
        path.find(u8'\0') != std::u8string::npos)
        throw ExtensionError("Native extension libraries require a valid absolute local path.");
    if (!validText(request.packageId, maxDescriptorText) ||
        !validText(request.packageVersion, maxDescriptorText) ||
        !validText(request.exportName, maxDescriptorText))
        throw ExtensionError("Invalid native extension package, version or export name.");
    if (!request.sha256.empty() && !validHash(request.sha256))
        throw ExtensionError("Native extension SHA-256 pins use 64 lowercase hexadecimal digits.");
    if (!std::isfinite(request.gamma) || request.gamma < 0 || request.gamma > 1)
        throw ExtensionError("Native extension gamma is outside the supported [0, 1] range.");
    if (!request.timeoutMs || request.timeoutMs > maxTimeoutMs)
        throw ExtensionError("Native extension timeout is outside the supported range.");
    if (request.inputs.size() > maxArguments)
        throw ExtensionError("A native export supports at most sixteen inputs.");

    std::uint64_t total = 0;
    for (const auto& input : request.inputs) {
        const auto count = valueCount(input.kind, input.rows, input.columns);
        charge(count, total);
        if (input.values.size() != count || !finiteValues(input.values))
            throw ExtensionError("Native extension input has malformed or nonfinite data.");
    }
    (void)outputCapacities(request.outputs);
}

void validateResult(const Invocation& request, const Result& result) {
    if (!validHash(result.sha256) || (!request.sha256.empty() && request.sha256 != result.sha256))
        throw ExtensionError("Native extension result does not match the expected binary identity.");
    if (result.outputs.size() != request.outputs.size())
        throw ExtensionError("Native extension result has an unexpected output count.");

    std::uint64_t total = 0;
    for (std::size_t i = 0; i < result.outputs.size(); ++i) {
        const auto& spec = request.outputs[i];
        const auto& value = result.outputs[i];
        if (value.kind != spec.kind || (spec.rows && value.rows != spec.rows) ||
            (spec.columns && value.columns != spec.columns))
            throw ExtensionError("Native extension output differs from the declared type or shape.");
        const auto count = valueCount(value.kind, value.rows, value.columns);
        charge(count, total);
        if (count != value.values.size() || !finiteValues(value.values))
            throw ExtensionError("Native extension output has malformed or nonfinite data.");
    }
}

void writeRequest(const fs::path& path, const Invocation& request) {
    Output writer(path);
    writer.number(requestMagic);
    const auto library = request.library.u8string();
    writer.text({reinterpret_cast<const char*>(library.data()), library.size()});
    writer.text(request.packageId);
    writer.text(request.packageVersion);
    writer.text(request.exportName);
    writer.text(request.sha256);
    writer.number(request.gamma);
    writer.number(request.timeoutMs);
    writer.number(static_cast<std::uint32_t>(request.inputs.size()));
    for (const auto& value : request.inputs) writer.value(value);
    writer.number(static_cast<std::uint32_t>(request.outputs.size()));
    for (const auto& output : request.outputs) {
        writer.number(static_cast<std::uint32_t>(output.kind));
        writer.number(output.rows);
        writer.number(output.columns);
    }
    writer.finish();
}

Invocation readRequest(const fs::path& path) {
    Input reader(path);
    reader.magic(requestMagic);
    Invocation request;
    const auto library = reader.text(maxPathBytes);
    request.library = fs::path(std::u8string(library.begin(), library.end()));
    request.packageId = reader.text(maxDescriptorText);
    request.packageVersion = reader.text(maxDescriptorText);
    request.exportName = reader.text(maxDescriptorText);
    request.sha256 = reader.text(64);
    request.gamma = reader.number<double>();
    request.timeoutMs = reader.number<std::uint32_t>();
    std::uint64_t total = 0;
    const auto inputs = reader.argumentCount();
    for (std::uint32_t i = 0; i < inputs; ++i) request.inputs.push_back(reader.value(total));
    const auto outputs = reader.argumentCount();
    for (std::uint32_t i = 0; i < outputs; ++i) {
        const auto kind = static_cast<Kind>(reader.number<std::uint32_t>());
        const auto rows = reader.number<std::uint64_t>();
        const auto columns = reader.number<std::uint64_t>();
        request.outputs.push_back({kind, rows, columns});
    }
    reader.finish();
    validateInvocation(request);
    return request;
}

void writeResult(const fs::path& path, const Result& result) {
    Output writer(path);
    writer.number(responseMagic);
    writer.text(result.sha256);
    writer.number(static_cast<std::uint32_t>(result.outputs.size()));
    for (const auto& value : result.outputs) writer.value(value);
    writer.finish();
}

Result readResult(const fs::path& path) {
    Input reader(path);
    reader.magic(responseMagic);
    Result result;
    result.sha256 = reader.text(64);
    const auto outputs = reader.argumentCount();
    std::uint64_t total = 0;
    for (std::uint32_t i = 0; i < outputs; ++i) result.outputs.push_back(reader.value(total));
    reader.finish();
    return result;
}

void writeDiagnostic(const fs::path& path, std::string_view diagnostic) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    const auto length = std::min(diagnostic.size(), maxDiagnosticText);
    if (file && length) file.write(diagnostic.data(), static_cast<std::streamsize>(length));
}

std::string readDiagnostic(const fs::path& path) {
    std::error_code error;
    if (!fs::is_regular_file(fs::symlink_status(path, error))) return {};
    std::array<char, maxDiagnosticText> bytes{};
    std::ifstream file(path, std::ios::binary);
    if (!file) return {};
    file.read(bytes.data(), bytes.size());
    return {bytes.data(), static_cast<std::size_t>(file.gcount())};
}

} // namespace penta::native_extensions::detail
