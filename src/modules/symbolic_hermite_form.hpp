#pragma once

#include "symbolic_integer_matrix.hpp"

#include <algorithm>

namespace penta::symbolic::core::hermite {
using integer_matrix::Integer;
using integer_matrix::IntegerMatrix;
using integer_matrix::Json;
using integer_matrix::maximumDimension;
using integer_matrix::flatten;

inline constexpr std::string_view operation = "Hermite normal form";

struct Form {
    IntegerMatrix value;
    IntegerMatrix transform;
    std::vector<std::size_t> pivotColumns;
};

inline Form reduceRows(ScalarContext& context, const IntegerMatrix& original) {
    const auto rows = original.size();
    const auto columns = original.front().size();
    Form result{original, IntegerMatrix(rows, std::vector<Integer>(rows)), {}};
    auto& H = result.value;
    auto& U = result.transform;
    for (std::size_t row = 0; row < rows; ++row) U[row][row] = 1;
    for (std::size_t column = 0, pivot = 0; column < columns && pivot < rows; ++column) {
        context.tick();
        for (;;) {
            std::size_t selected = rows;
            for (std::size_t row = pivot; row < rows; ++row)
                if (H[row][column] != 0 && (selected == rows ||
                    boost::multiprecision::abs(H[row][column]) < boost::multiprecision::abs(H[selected][column])))
                    selected = row;
            if (selected == rows) break;
            std::swap(H[selected], H[pivot]);
            std::swap(U[selected], U[pivot]);

            // Reduce the entire remainder column by a smallest pivot before
            // repeating. Choosing nearest quotients bounds remainder sizes.
            bool hasRemainder = false;
            const auto& divisor = H[pivot][column];
            for (std::size_t row = pivot + 1; row < rows; ++row) {
                context.tick();
                if (H[row][column] == 0) continue;
                Integer quotient = H[row][column] / divisor;
                const Integer remainder = H[row][column] % divisor;
                if (2 * boost::multiprecision::abs(remainder) > boost::multiprecision::abs(divisor))
                    quotient += (remainder > 0) == (divisor > 0) ? 1 : -1;
                const Integer multiple = -quotient;
                integer_matrix::addRowMultiple(context, H, row, pivot, multiple, operation);
                integer_matrix::addRowMultiple(context, U, row, pivot, multiple, operation);
                hasRemainder |= H[row][column] != 0;
            }
            if (!hasRemainder) break;
        }
        if (H[pivot][column] == 0) continue;
        if (H[pivot][column] < 0) {
            for (auto& entry : H[pivot]) entry = -entry;
            for (auto& entry : U[pivot]) entry = -entry;
        }
        const auto& divisor = H[pivot][column];
        for (std::size_t row = 0; row < pivot; ++row) {
            context.tick();
            Integer quotient = H[row][column] / divisor;
            if (H[row][column] % divisor < 0) --quotient;
            const Integer multiple = -quotient;
            integer_matrix::addRowMultiple(context, H, row, pivot, multiple, operation);
            integer_matrix::addRowMultiple(context, U, row, pivot, multiple, operation);
        }
        result.pivotColumns.push_back(column + 1);
        ++pivot;
    }
    return result;
}

inline int verifyForm(ScalarContext& context, const IntegerMatrix& original, const Form& form) {
    const auto rows = original.size();
    const auto columns = original.front().size();
    const auto& pivots = form.pivotColumns;
    for (std::size_t row = 0; row < rows; ++row) {
        const auto& values = form.value[row];
        const auto first = std::find_if(values.begin(), values.end(), [](const Integer& value) { return value != 0; });
        if (row >= pivots.size()) {
            if (first != values.end()) throw Error(4, "Hermite normal form verification found a nonzero trailing row.");
        } else {
            const auto column = pivots[row] - 1;
            if ((row && pivots[row] <= pivots[row - 1]) || first != values.begin() + column || *first <= 0)
                throw Error(4, "Hermite normal form verification found an invalid pivot.");
            for (std::size_t above = 0; above < row; ++above) {
                if (form.value[above][column] < 0 || form.value[above][column] >= *first)
                    throw Error(4, "Hermite normal form verification found an unreduced pivot column.");
            }
        }

        for (std::size_t column = 0; column < columns; ++column) {
            Integer product = 0;
            for (std::size_t k = 0; k < rows; ++k) {
                context.tick();
                product += form.transform[row][k] * original[k][column];
            }
            if (product != values[column])
                throw Error(4, "Hermite normal form verification failed to reconstruct a matrix entry.");
        }
    }
    const auto det = integer_matrix::determinant(context, form.transform, operation);
    if (det != -1 && det != 1)
        throw Error(4, "Hermite normal form verification found a nonunimodular transform.");
    return det == 1 ? 1 : -1;
}

inline Json execute(ScalarContext& context, const Json& request) {
    const auto rows = request.at("matrix_rows").get<std::size_t>();
    const auto columns = request.at("matrix_columns").get<std::size_t>();
    if (!rows || rows > maximumDimension || !columns || columns > maximumDimension)
        throw Error(1, "Hermite normal form supports 1 to 16 rows and 1 to 16 columns.");
    const auto original = integer_matrix::readMatrix(context, request.at("entries"), rows, columns, operation);
    const auto form = reduceRows(context, original);
    const auto transformDeterminant = verifyForm(context, original, form);
    return {{"entries", flatten(form.value)}, {"rows", rows}, {"columns", columns},
            {"transform", {{"entries", flatten(form.transform)}, {"rows", rows}, {"columns", rows}}},
            {"rank", form.pivotColumns.size()}, {"pivot_columns", form.pivotColumns},
            {"transform_determinant", transformDeterminant}, {"coefficient_domain", "Z"},
            {"execution", "completed"}, {"coverage", "complete_for_declared_scope"},
            {"verification", "exact_identity_checked"}, {"evidence", "exact_identity_checked"},
            {"representation", "row_hermite_normal_form"}, {"hermite_format_version", 1}};
}
}
