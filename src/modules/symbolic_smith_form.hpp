#pragma once

#include "symbolic_integer_matrix.hpp"

#include <algorithm>
#include <optional>

namespace penta::symbolic::core::smith {
using integer_matrix::Integer;
using integer_matrix::IntegerMatrix;
using integer_matrix::Json;

inline constexpr std::string_view operation = "Smith normal form";

enum class Axis { Row, Column };

inline IntegerMatrix identity(std::size_t dimension) {
    IntegerMatrix result(dimension, std::vector<Integer>(dimension));
    for (std::size_t i = 0; i < dimension; ++i) result[i][i] = 1;
    return result;
}

inline void swapAxis(IntegerMatrix& matrix, Axis axis, std::size_t first, std::size_t second) {
    if (first == second) return;
    if (axis == Axis::Row) {
        std::swap(matrix[first], matrix[second]);
    } else {
        for (auto& row : matrix) std::swap(row[first], row[second]);
    }
}

inline void addMultiple(ScalarContext& context, IntegerMatrix& matrix, Axis axis,
                        std::size_t target, std::size_t source, const Integer& multiple) {
    if (axis == Axis::Row) {
        integer_matrix::addRowMultiple(context, matrix, target, source, multiple, operation);
    } else {
        if (multiple == 0) return;
        for (auto& row : matrix) {
            context.tick();
            row[target] += multiple * row[source];
            integer_matrix::requireBitLimit(row[target], integer_matrix::formBits, operation);
        }
    }
}

struct Form {
    IntegerMatrix value;
    IntegerMatrix left;
    IntegerMatrix right;
    std::size_t rank = 0;
};

inline bool reduceAxis(ScalarContext& context, Form& form, Axis axis, std::size_t pivot) {
    auto& matrix = form.value;
    auto& transform = axis == Axis::Row ? form.left : form.right;
    const auto dimension = axis == Axis::Row ? matrix.size() : matrix.front().size();
    const auto& divisor = matrix[pivot][pivot];
    for (std::size_t target = pivot + 1; target < dimension; ++target) {
        context.tick();
        const auto& value = axis == Axis::Row ? matrix[target][pivot] : matrix[pivot][target];
        if (value == 0) continue;

        Integer quotient = value / divisor;
        const Integer remainder = value % divisor;
        if (2 * boost::multiprecision::abs(remainder) > boost::multiprecision::abs(divisor))
            quotient += (remainder > 0) == (divisor > 0) ? 1 : -1;
        const Integer multiple = -quotient;
        addMultiple(context, matrix, axis, target, pivot, multiple);
        addMultiple(context, transform, axis, target, pivot, multiple);
        if (value != 0) {
            // The Euclidean remainder is strictly smaller than the old pivot.
            swapAxis(matrix, axis, target, pivot);
            swapAxis(transform, axis, target, pivot);
            return false;
        }
    }
    return true;
}

inline Form reduce(ScalarContext& context, const IntegerMatrix& original) {
    const auto rows = original.size();
    const auto columns = original.front().size();
    Form form{original, identity(rows), identity(columns)};
    auto& D = form.value;

    for (std::size_t pivot = 0; pivot < std::min(rows, columns); ++pivot) {
        std::optional<std::pair<std::size_t, std::size_t>> selected;
        for (std::size_t r = pivot; r < rows; ++r) {
            for (std::size_t c = pivot; c < columns; ++c) {
                context.tick();
                if (D[r][c] != 0 && (!selected ||
                    boost::multiprecision::abs(D[r][c]) <
                    boost::multiprecision::abs(D[selected->first][selected->second])))
                    selected.emplace(r, c);
            }
        }
        if (!selected) break;
        swapAxis(D, Axis::Row, pivot, selected->first);
        swapAxis(form.left, Axis::Row, pivot, selected->first);
        swapAxis(D, Axis::Column, pivot, selected->second);
        swapAxis(form.right, Axis::Column, pivot, selected->second);

        for (;;) {
            if (!reduceAxis(context, form, Axis::Row, pivot)) continue;
            if (!reduceAxis(context, form, Axis::Column, pivot)) continue;

            const auto& divisor = D[pivot][pivot];
            std::optional<std::size_t> nondivisible;
            for (std::size_t r = pivot + 1; r < rows && !nondivisible; ++r) {
                for (std::size_t c = pivot + 1; c < columns; ++c) {
                    context.tick();
                    if (D[r][c] % divisor != 0) {
                        nondivisible = r;
                        break;
                    }
                }
            }
            if (!nondivisible) break;
            // Introduce a nonmultiple in the pivot row so the next column
            // division strictly reduces the pivot. Earlier pivots stay fixed.
            addMultiple(context, D, Axis::Row, pivot, *nondivisible, 1);
            addMultiple(context, form.left, Axis::Row, pivot, *nondivisible, 1);
        }

        if (D[pivot][pivot] < 0) {
            for (auto& value : D[pivot]) value = -value;
            for (auto& value : form.left[pivot]) value = -value;
        }
        ++form.rank;
    }
    return form;
}

inline IntegerMatrix product(ScalarContext& context, const IntegerMatrix& left,
                             const IntegerMatrix& right) {
    IntegerMatrix result(left.size(), std::vector<Integer>(right.front().size()));
    for (std::size_t r = 0; r < result.size(); ++r) {
        for (std::size_t c = 0; c < result[r].size(); ++c) {
            for (std::size_t k = 0; k < right.size(); ++k) {
                context.tick();
                result[r][c] += left[r][k] * right[k][c];
            }
            integer_matrix::requireBitLimit(result[r][c], integer_matrix::verificationBits, operation);
        }
    }
    return result;
}

inline std::pair<int, int> verify(ScalarContext& context, const IntegerMatrix& original,
                                  const Form& form) {
    for (std::size_t r = 0; r < form.value.size(); ++r) {
        for (std::size_t c = 0; c < form.value[r].size(); ++c) {
            context.tick();
            const auto& value = form.value[r][c];
            if (r != c || r >= form.rank) {
                if (value != 0) throw Error(4, "Smith verification found a nonzero entry beyond the invariant factors.");
            } else if (value <= 0 || (r > 0 && value % form.value[r-1][r-1] != 0)) {
                throw Error(4, "Smith verification found an invalid invariant factor.");
            }
        }
    }

    if (product(context, product(context, form.left, original), form.right) != form.value)
        throw Error(4, "Smith verification failed to reconstruct the diagonal form.");
    const auto left = integer_matrix::determinant(context, form.left, operation);
    const auto right = integer_matrix::determinant(context, form.right, operation);
    if ((left != 1 && left != -1) || (right != 1 && right != -1))
        throw Error(4, "Smith verification found a nonunimodular transformation.");
    return {left == 1 ? 1 : -1, right == 1 ? 1 : -1};
}

inline Json execute(ScalarContext& context, const Json& request) {
    const auto rows = request.at("matrix_rows").get<std::size_t>();
    const auto columns = request.at("matrix_columns").get<std::size_t>();
    const auto limit = integer_matrix::maximumDimension;
    if (!rows || rows > limit || !columns || columns > limit)
        throw Error(1, "Smith normal form supports 1 to 16 rows and 1 to 16 columns.");
    const auto original = integer_matrix::readMatrix(context, request.at("entries"), rows, columns, operation);
    const auto form = reduce(context, original);
    const auto [leftDeterminant, rightDeterminant] = verify(context, original, form);
    Json factors = Json::array();
    for (std::size_t i = 0; i < form.rank; ++i) factors.push_back(form.value[i][i].str());

    using integer_matrix::flatten;
    return {{"entries", flatten(form.value)}, {"rows", rows}, {"columns", columns},
            {"left_transform", {{"entries", flatten(form.left)}, {"rows", rows}, {"columns", rows}}},
            {"right_transform", {{"entries", flatten(form.right)}, {"rows", columns}, {"columns", columns}}},
            {"invariant_factors", {{"entries", std::move(factors)}, {"rows", form.rank}, {"columns", 1}}},
            {"rank", form.rank}, {"left_transform_determinant", leftDeterminant},
            {"right_transform_determinant", rightDeterminant}, {"coefficient_domain", "Z"},
            {"execution", "completed"}, {"coverage", "complete_for_declared_scope"},
            {"verification", "exact_identity_checked"}, {"evidence", "exact_identity_checked"},
            {"representation", "smith_normal_form"}, {"smith_format_version", 1}};
}
}
