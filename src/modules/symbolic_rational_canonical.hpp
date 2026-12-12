#pragma once

#include "symbolic_quadratic_field.hpp"

namespace penta::symbolic::core::rational_canonical {
using quadratic_field::ExactMatrix;
using quadratic_field::Field;
using quadratic_field::Json;
using quadratic_field::Number;
using quadratic_field::Polynomial;

struct PolynomialSmithForm {
    using PolynomialMatrix = quadratic_field::CertifiedMatrix<Polynomial>;

    PolynomialMatrix diagonal;
    ExactMatrix generators;

    explicit PolynomialSmithForm(const ExactMatrix& matrix)
        : diagonal(matrix.rows, matrix.columns),
          generators(quadratic_field::exactIdentity(matrix.rows)) {}
};

inline std::vector<Number> evaluateAtMatrix(Field& field, const Polynomial& polynomial,
                            const ExactMatrix& matrix, const ExactMatrix& generators,
                            std::size_t column) {
    ExactMatrix vector(matrix.rows, 1), value(matrix.rows, 1);
    for (std::size_t row = 0; row < matrix.rows; ++row)
        vector(row, 0) = generators(row, column);
    for (auto it = polynomial.rbegin(); it != polynomial.rend(); ++it) {
        value = quadratic_field::exactProduct(field, matrix, value);
        for (std::size_t row = 0; row < matrix.rows; ++row)
            value(row, 0) = field.add(value(row, 0), field.multiply(*it, vector(row, 0)));
    }
    return std::move(value.entries);
}

enum class Axis { Row, Column };

inline void swapAxis(PolynomialSmithForm& form, Axis axis, std::size_t first, std::size_t second) {
    if (first == second) return;
    for (std::size_t i = 0; i < form.diagonal.rows; ++i) {
        if (axis == Axis::Row) {
            std::swap(form.diagonal(first, i), form.diagonal(second, i));
            std::swap(form.generators(i, first), form.generators(i, second));
        } else {
            std::swap(form.diagonal(i, first), form.diagonal(i, second));
        }
    }
}

inline void addMultiple(Field& field, PolynomialSmithForm& form, const ExactMatrix& matrix, Axis axis,
                        std::size_t target, std::size_t source, const Polynomial& multiplier) {
    if (multiplier.empty()) return;
    auto& diagonal = form.diagonal;
    for (std::size_t i = 0; i < matrix.rows; ++i) {
        auto& entry = axis == Axis::Row ? diagonal(target, i) : diagonal(i, target);
        const auto& other = axis == Axis::Row ? diagonal(source, i) : diagonal(i, source);
        entry = quadratic_field::add(field, std::move(entry), quadratic_field::multiply(field, multiplier, other));
    }
    if (axis == Axis::Row) {
        // In the presentation Q[x]^n / (xI-A)Q[x]^n, a row operation
        // changes the coordinates contravariantly. Evaluate the corresponding
        // inverse shear on the old generators using x acting as A.
        const auto delta = evaluateAtMatrix(field, multiplier, matrix, form.generators, target);
        for (std::size_t row = 0; row < matrix.rows; ++row)
            form.generators(row, source) = field.add(form.generators(row, source), field.negate(delta[row]));
    }
}

inline bool reduceAxis(Field& field, PolynomialSmithForm& form, const ExactMatrix& matrix, Axis axis,
                       std::size_t pivot) {
    auto& diagonal = form.diagonal;
    const auto& divisor = diagonal(pivot, pivot);
    for (std::size_t i = pivot + 1; i < matrix.rows; ++i) {
        const auto& entry = axis == Axis::Row ? diagonal(i, pivot) : diagonal(pivot, i);
        if (entry.empty()) continue;
        auto [quotient, remainder] = quadratic_field::dividePolynomial(field, entry, divisor);
        for (auto& coefficient : quotient) coefficient = field.negate(coefficient);
        addMultiple(field, form, matrix, axis, i, pivot, quotient);
        if (!remainder.empty()) {
            // A nonzero remainder has strictly lower degree than the pivot.
            swapAxis(form, axis, i, pivot);
            return false;
        }
    }
    return true;
}

inline PolynomialSmithForm reduce(Field& field, const ExactMatrix& matrix) {
    const auto n = matrix.rows;
    PolynomialSmithForm form(matrix);
    auto& diagonal = form.diagonal;
    for (std::size_t row = 0; row < n; ++row) {
        for (std::size_t col = 0; col < n; ++col)
            diagonal(row, col) = quadratic_field::constant(field.negate(matrix(row, col)));
        diagonal(row, row).resize(2);
        diagonal(row, row)[1] = Number{1};
    }

    for (std::size_t pivot = 0; pivot < n; ++pivot) {
        std::optional<std::pair<std::size_t, std::size_t>> selected;
        for (std::size_t row = pivot; row < n; ++row) {
            for (std::size_t col = pivot; col < n; ++col) {
                field.tick();
                const auto& current = diagonal(row, col);
                if (!current.empty() && (!selected ||
                    current.size() < diagonal(selected->first, selected->second).size()))
                    selected.emplace(row, col);
            }
        }
        if (!selected) throw Error(4, "The polynomial xI-A unexpectedly lost rank.");
        swapAxis(form, Axis::Row, pivot, selected->first);
        swapAxis(form, Axis::Column, pivot, selected->second);

        for (;;) {
            if (!reduceAxis(field, form, matrix, Axis::Row, pivot) ||
                !reduceAxis(field, form, matrix, Axis::Column, pivot))
                continue;
            std::optional<std::size_t> nondivisible;
            if (diagonal(pivot, pivot).size() > 1) {
                for (std::size_t row = pivot + 1; row < n && !nondivisible; ++row) {
                    for (std::size_t col = pivot + 1; col < n; ++col) {
                        if (!quadratic_field::dividePolynomial(field, diagonal(row, col),
                                                               diagonal(pivot, pivot)).second.empty()) {
                            nondivisible = row;
                            break;
                        }
                    }
                }
            }
            if (!nondivisible) break;
            // Use a nondivisible entry to force a smaller pivot next pass.
            addMultiple(field, form, matrix, Axis::Row, pivot, *nondivisible, {Number{1}});
        }

        auto& polynomial = diagonal(pivot, pivot);
        const auto leading = polynomial.back();
        const auto scale = field.reciprocal(leading);
        for (auto& coefficient : polynomial) coefficient = field.multiply(coefficient, scale);
        for (std::size_t row = 0; row < n; ++row)
            form.generators(row, pivot) = field.multiply(form.generators(row, pivot), leading);
    }
    return form;
}

inline ExactMatrix coefficientColumn(const Polynomial& polynomial) {
    ExactMatrix column(polynomial.size(), 1);
    column.entries = polynomial;
    return column;
}

inline Json execute(ScalarContext& context, const Json& request) {
    const auto n = request.at("matrix_rows").get<std::size_t>();
    if (n == 0 || n > 8 || request.at("matrix_columns").get<std::size_t>() != n)
        throw Error(1, "Rational canonical form requires a square matrix of order 1 to 8.");
    if (request.value("domain", std::string("real")) != "real" || request.value("approximate", false))
        throw Error(1, "Rational canonical form requires exact rational entries.");

    Field field(context);
    const auto original = quadratic_field::exactMatrixInput(
        quadratic_field::readInputs(context, field, request.at("entries"), {}, n*n), n, n);
    const auto conditions = quadratic_field::verifyConditions(context, field);
    const auto smith = reduce(field, original);
    ExactMatrix form(n, n), basis(n, n);
    Polynomial characteristic{Number{1}}, previous{Number{1}};
    std::vector<const Polynomial*> factors;
    std::size_t start = 0;
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t col = 0; col < n; ++col)
            if (i != col && !smith.diagonal(i, col).empty())
                throw Error(4, "The polynomial Smith reduction is not diagonal.");
        const auto& polynomial = smith.diagonal(i, i);
        if (polynomial.empty() || polynomial.back() != Number{1} ||
            !quadratic_field::dividePolynomial(field, polynomial, previous).second.empty())
            throw Error(4, "Rational invariant factors failed the monic divisibility check.");
        previous = polynomial;
        if (polynomial.size() == 1) continue;
        const auto degree = polynomial.size() - 1;
        if (start + degree > n)
            throw Error(4, "Rational invariant factors exceed the matrix order.");

        factors.push_back(&polynomial);
        characteristic = quadratic_field::multiply(field, characteristic, polynomial);
        ExactMatrix vector(n, 1);
        for (std::size_t row = 0; row < n; ++row) vector(row, 0) = smith.generators(row, i);
        for (std::size_t offset = 0; offset < degree; ++offset) {
            for (std::size_t row = 0; row < n; ++row) basis(row, start + offset) = vector(row, 0);
            if (offset + 1 < degree) {
                form(start + offset + 1, start + offset) = Number{1};
                vector = quadratic_field::exactProduct(field, original, vector);
            }
            form(start + offset, start + degree - 1) = field.negate(polynomial[offset]);
        }
        start += degree;
    }
    if (start != n || factors.empty())
        throw Error(4, "Rational invariant factor degrees do not sum to the matrix order.");

    const auto reduction = quadratic_field::exactReduce(field, basis);
    const auto identity = quadratic_field::exactIdentity(n);
    // Constructing companion blocks with a monic divisibility chain and
    // checking the invertible similarity independently certifies the form.
    if (reduction.rref != identity ||
        quadratic_field::exactProduct(field, basis, reduction.transform) != identity ||
        quadratic_field::exactProduct(field, reduction.transform, basis) != identity ||
        quadratic_field::exactProduct(field, original, basis) !=
            quadratic_field::exactProduct(field, basis, form))
        throw Error(4, "Rational canonical form failed exact similarity verification.");

    ExactMatrix factorCoefficients(factors.size(), factors.back()->size());
    ExactMatrix degrees(factors.size(), 1);
    for (std::size_t row = 0; row < factors.size(); ++row) {
        const auto& polynomial = *factors[row];
        degrees(row, 0).scalar = polynomial.size() - 1;
        for (std::size_t i = 0; i < polynomial.size(); ++i) factorCoefficients(row, i) = polynomial[i];
    }

    auto result = quadratic_field::exactMatrixRepresentation(context, field, form);
    result["similarity"] = quadratic_field::exactMatrixRepresentation(context, field, basis);
    result["similarity_inverse"] = quadratic_field::exactMatrixRepresentation(context, field, reduction.transform);
    result["invariant_coefficients"] = quadratic_field::exactMatrixRepresentation(context, field, factorCoefficients);
    result["invariant_degrees"] = quadratic_field::exactMatrixRepresentation(context, field, degrees);
    result["characteristic_coefficients"] =
        quadratic_field::exactMatrixRepresentation(context, field, coefficientColumn(characteristic));
    result["minimal_coefficients"] =
        quadratic_field::exactMatrixRepresentation(context, field, coefficientColumn(*factors.back()));
    result["verified_input_conditions"] = conditions;
    result["block_count"] = factors.size();
    result["coefficient_domain"] = "Q";
    result["execution"] = "completed";
    result["coverage"] = "complete_for_declared_scope";
    result["verification"] = "exact_identity_checked";
    result["evidence"] = "exact_identity_checked";
    result["representation"] = "rational_canonical_form";
    return result;
}
}
