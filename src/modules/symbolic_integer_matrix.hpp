#pragma once

#include "symbolic_core.hpp"

#include <boost/multiprecision/cpp_int.hpp>
#include <nlohmann/json.hpp>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace penta::symbolic::core::integer_matrix {
using Integer = boost::multiprecision::cpp_int;
using IntegerMatrix = std::vector<std::vector<Integer>>;
using Json = nlohmann::json;

inline constexpr unsigned inputBits = 1024;
inline constexpr unsigned formBits = 4096;
inline constexpr unsigned verificationBits = 16384;
inline constexpr std::size_t maximumDimension = 16;

inline void requireBitLimit(const Integer& value, unsigned limit, std::string_view operation) {
    if (value != 0 && boost::multiprecision::msb(boost::multiprecision::abs(value)) >= limit)
        throw Error(7, std::string(operation) + " exceeded its exact coefficient budget.");
}

inline IntegerMatrix readMatrix(ScalarContext& context, const Json& entries,
                                std::size_t rows, std::size_t columns, std::string_view operation) {
    if (context.complex() || context.approximate() || !context.conditions().empty())
        throw Error(1, std::string(operation) + " requires unconditionally exact integers.");
    if (!entries.is_array() || entries.size() != rows * columns)
        throw Error(1, std::string(operation) + " received inconsistent matrix dimensions.");
    IntegerMatrix result(rows, std::vector<Integer>(columns));
    for (std::size_t row = 0; row < rows; ++row) {
        for (std::size_t column = 0; column < columns; ++column) {
            const auto& entry = entries.at(row * columns + column);
            if (!entry.is_string() && !entry.is_number_integer())
                throw Error(1, std::string(operation) + " requires an integer in every entry.");
            const auto value = entry.is_string() ? context.parse(entry.get_ref<const std::string&>())
                                                 : context.rational(entry.dump());
            const auto graph = expressionGraph(context, value);
            if (context.approximate() || !context.conditions().empty() ||
                graph.value("kind", std::string{}) != "rational" || graph.at("denominator") != "1")
                throw Error(1, std::string(operation) + " requires unconditionally exact integers.");
            auto& integer = result[row][column];
            integer = Integer(graph.at("numerator").get_ref<const std::string&>());
            requireBitLimit(integer, inputBits, operation);
        }
    }
    return result;
}

inline void addRowMultiple(ScalarContext& context, IntegerMatrix& matrix,
                           std::size_t target, std::size_t source, const Integer& multiple, std::string_view operation) {
    if (multiple == 0) return;
    for (std::size_t column = 0; column < matrix[target].size(); ++column) {
        context.tick();
        matrix[target][column] += multiple * matrix[source][column];
        requireBitLimit(matrix[target][column], formBits, operation);
    }
}

inline Integer determinant(ScalarContext& context, IntegerMatrix matrix, std::string_view operation) {
    // Fraction-free Bareiss elimination checks det(U) separately from the
    // elementary operations that constructed it.
    const auto dimension = matrix.size();
    Integer denominator = 1;
    int sign = 1;
    for (std::size_t column = 0; column + 1 < dimension; ++column) {
        std::size_t selected = column;
        while (selected < dimension && matrix[selected][column] == 0) ++selected;
        if (selected == dimension) return 0;
        if (selected != column) {
            std::swap(matrix[column], matrix[selected]);
            sign = -sign;
        }
        const Integer pivot = matrix[column][column];
        for (std::size_t row = column + 1; row < dimension; ++row) {
            for (std::size_t index = column + 1; index < dimension; ++index) {
                context.tick();
                const Integer numerator = pivot * matrix[row][index] -
                                          matrix[row][column] * matrix[column][index];
                if (numerator % denominator != 0)
                    throw Error(4, std::string(operation) + " transform determinant verification failed its exact division.");
                matrix[row][index] = numerator / denominator;
                requireBitLimit(matrix[row][index], verificationBits, operation);
            }
            matrix[row][column] = 0;
        }
        denominator = pivot;
    }
    return sign * matrix.back().back();
}

inline Json flatten(const IntegerMatrix& matrix) {
    auto result = Json::array();
    for (const auto& row : matrix)
        for (const auto& value : row)
            result.push_back(value.str());
    return result;
}

}
