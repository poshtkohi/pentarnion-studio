#pragma once

#include "penta_native_extension.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <string_view>

namespace penta::extension {

inline void require(bool ok, const char* message) {
    if (!ok) throw std::invalid_argument(message);
}

inline std::uint64_t coefficientCount(PentaNativeKind kind, std::uint64_t rows, std::uint64_t columns) {
    const bool isPentarnion = kind == PENTA_NATIVE_PENTARNION || kind == PENTA_NATIVE_PENTARNION_MATRIX;
    const bool isMatrix = kind == PENTA_NATIVE_REAL_MATRIX || kind == PENTA_NATIVE_PENTARNION_MATRIX;
    require(isPentarnion || isMatrix || kind == PENTA_NATIVE_REAL, "Unknown input or output kind.");
    require(isMatrix || (rows == 1 && columns == 1), "Scalar arguments require one row and column.");
    const std::uint64_t width = isPentarnion ? 5 : 1;
    const auto limit = std::numeric_limits<std::size_t>::max() / sizeof(double) / width;
    require(rows == 0 || columns <= limit / rows, "Array dimensions exceed the coefficient limit.");
    return rows * columns * width;
}

inline std::span<const double> input(const PentaNativeInput& value, PentaNativeKind expected) {
    require(value.kind == expected, "Unexpected input kind.");
    const auto count = coefficientCount(expected, value.rows, value.columns);
    require(value.count == count && (count == 0 || value.data), "Input buffer differs from its declared shape.");
    return {value.data, static_cast<std::size_t>(count)};
}

inline std::span<double> output(PentaNativeOutput& value, PentaNativeKind expected,
                                 std::uint64_t rows, std::uint64_t columns) {
    require(value.kind == expected, "Unexpected output kind.");
    require((value.rows == 0 || value.rows == rows) && (value.columns == 0 || value.columns == columns),
            "Output differs from the declared shape.");
    const auto count = coefficientCount(expected, rows, columns);
    require(count <= value.capacity && (count == 0 || value.data), "Output buffer is too small.");
    value.rows = rows;
    value.columns = columns;
    value.count = count;
    return {value.data, static_cast<std::size_t>(count)};
}

inline void diagnostic(PentaNativeCall& call, std::string_view message) noexcept {
    if (!call.diagnostic || call.diagnostic_capacity == 0) return;
    const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(message.size(), call.diagnostic_capacity - 1));
    std::copy_n(message.begin(), count, call.diagnostic);
    call.diagnostic[count] = '\0';
}

template<class Compute>
std::int32_t invoke(PentaNativeCall* call, std::uint32_t inputs, std::uint32_t outputs, Compute compute) noexcept {
    if (!call || call->struct_size < sizeof(PentaNativeCall) || call->abi_version != PENTA_NATIVE_EXTENSION_ABI_V1)
        return 1;
    try {
        require(call->input_count == inputs && (inputs == 0 || call->inputs) &&
                call->output_count == outputs && (outputs == 0 || call->outputs), "Unexpected input or output count.");
        compute(*call);
        return 0;
    } catch (const std::exception& error) {
        diagnostic(*call, error.what());
    } catch (...) {
        diagnostic(*call, "Extension calculation failed.");
    }
    return 1;
}

} // namespace penta::extension
