// Included in the exact polynomial kernel after the rational-function field.

namespace metric_geometry {
using Matrix = quadratic_field::CertifiedMatrix<RationalFunction>;

RationalFunction difference(ParameterField& field, const RationalFunction& a, const RationalFunction& b) {
    return field.add(a, field.negate(b));
}

RationalFunction derivative(ParameterField& field, const RationalFunction& value, std::size_t coordinate) {
    if (!value.fraction) return {};
    auto& ring = field.ring;
    const auto& [numerator, denominator] = *value.fraction;
    auto top = ring.multiply(ring.derivative(numerator, coordinate), denominator);
    ring.addScaled(top, ring.multiply(numerator, ring.derivative(denominator, coordinate)), {}, -1);
    if (top.empty()) return {};
    return field.fromFraction(canonicalRationalFunction(ring, {std::move(top), ring.multiply(denominator, denominator)}));
}

Matrix minorMatrix(const Matrix& matrix, std::size_t removedRow, std::size_t removedColumn) {
    Matrix result(matrix.rows - 1, matrix.columns - 1);
    for (std::size_t row = 0, targetRow = 0; row < matrix.rows; ++row) {
        if (row == removedRow) continue;
        for (std::size_t column = 0, targetColumn = 0; column < matrix.columns; ++column) {
            if (column != removedColumn) result(targetRow, targetColumn++) = matrix(row, column);
        }
        ++targetRow;
    }
    return result;
}

RationalFunction determinant(ParameterField& field, const Matrix& matrix) {
    if (matrix.rows == 0) return {1, {}};
    RationalFunction volume;
    for (std::size_t column = 0; column < matrix.columns; ++column) {
        const auto& entry = matrix(0, column);
        if (entry == RationalFunction{}) continue;
        const auto term = field.multiply(entry, determinant(field, minorMatrix(matrix, 0, column)));
        volume = field.add(volume, column % 2 == 0 ? term : field.negate(term));
    }
    return volume;
}

void verify(bool equals, const char* message) {
    if (!equals) throw Error(4, message);
}

#include "symbolic_metric_transport.inc"

Json compute(Ring& ring, const Json& request) {
    requireRationalFunctionParameters(ring, 6);
    const auto n = ring.ids.size();
    const auto& raw = request.at("entries");
    if (n < 1 || n > 6 || request.value("rows", std::size_t{}) != n ||
        request.value("columns", std::size_t{}) != n || !raw.is_array() || raw.size() != n*n)
        throw Error(1, "Exact metric geometry requires a square rational function matrix in 1..6 declared coordinates.");

    ParameterField field{ring};
    Matrix g(n, n), inverse(n, n);
    for (std::size_t entry = 0; entry < raw.size(); ++entry)
        g.entries[entry] = field.fromFraction(readRationalFunction(ring, raw.at(entry)));
    checkRationalFunctionExclusions(ring);
    if (ring.context.approximate())
        throw Error(1, "Exact metric geometry requires exact rational function coordinates.");
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (g(i,j) != g(j,i)) throw Error(1, "The supplied metric must be exactly symmetric.");
    const auto det = determinant(field, g);
    if (det == RationalFunction{}) throw Error(2, "The supplied metric determinant is identically zero.");
    const auto inverseDet = field.reciprocal(det);
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j) {
            const auto term = field.multiply(inverseDet, determinant(field, minorMatrix(g, j, i)));
            inverse(i,j) = (i + j) % 2 == 0 ? term : field.negate(term);
        }
    const auto identity = quadratic_field::exactIdentity<RationalFunction>(n);
    verify(quadratic_field::exactProduct(field, g, inverse) == identity &&
           quadratic_field::exactProduct(field, inverse, g) == identity,
           "The exact metric inverse identities did not verify.");

    Matrix dg(n*n, n), gamma(n*n, n);
    const RationalFunction half{Rational(1)/2, {}};
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j)
            for (std::size_t k = 0; k < n; ++k)
                dg(i*n+j,k) = derivative(field, g(i,j), k);
    const auto connection = [&](std::size_t i, std::size_t j, std::size_t k) -> RationalFunction& {
        return gamma(i*n+j,k);
    };
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j)
            for (std::size_t k = 0; k < n; ++k) {
                RationalFunction value;
                for (std::size_t m = 0; m < n; ++m) {
                    auto firstKind = difference(field, field.add(dg(m*n+k,j), dg(m*n+j,k)), dg(j*n+k,m));
                    value = field.add(value, field.multiply(inverse(i,m), firstKind));
                }
                connection(i,j,k) = field.multiply(half, value);
            }
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j)
            for (std::size_t k = 0; k < n; ++k) {
                verify(connection(i,j,k) == connection(i,k,j), "The connection has nonzero exact torsion.");
                auto residual = dg(i*n+j,k);
                for (std::size_t m = 0; m < n; ++m) {
                    residual = difference(field, residual, field.multiply(connection(m,k,i), g(m,j)));
                    residual = difference(field, residual, field.multiply(connection(m,k,j), g(i,m)));
                }
                verify(residual == RationalFunction{}, "The connection failed exact metric compatibility.");
            }

    Matrix dgamma(n*n*n, n), riemann(n*n,n*n);
    for (std::size_t i = 0; i < gamma.entries.size(); ++i)
        for (std::size_t k = 0; k < n; ++k)
            dgamma(i,k) = derivative(field, gamma.entries[i], k);
    const auto dconn = [&](std::size_t i, std::size_t j, std::size_t k, std::size_t coordinate) -> const RationalFunction& {
        return dgamma((i*n+j)*n+k,coordinate);
    };
    const auto curvature = [&](std::size_t i, std::size_t j, std::size_t k, std::size_t l) -> RationalFunction& {
        return riemann(i*n+j,k*n+l);
    };
    bool flat = true;
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j)
            for (std::size_t k = 0; k < n; ++k)
                for (std::size_t l = 0; l < n; ++l) {
                    auto value = difference(field, dconn(i,l,j,k), dconn(i,k,j,l));
                    for (std::size_t m = 0; m < n; ++m)
                        value = field.add(value, difference(field,
                            field.multiply(connection(i,k,m), connection(m,l,j)),
                            field.multiply(connection(i,l,m), connection(m,k,j))));
                    flat = flat && value == RationalFunction{};
                    curvature(i,j,k,l) = std::move(value);
                }
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j)
            for (std::size_t k = 0; k < n; ++k)
                for (std::size_t l = 0; l < n; ++l) {
                    verify(curvature(i,j,k,l) == field.negate(curvature(i,j,l,k)),
                           "Riemann curvature failed exact antisymmetry.");
                    const auto bianchi = field.add(curvature(i,j,k,l),
                        field.add(curvature(i,k,l,j), curvature(i,l,j,k)));
                    verify(bianchi == RationalFunction{}, "Riemann curvature failed the first Bianchi identity.");
                }

    Matrix ricci(n,n);
    RationalFunction scalar;
    for (std::size_t j = 0; j < n; ++j)
        for (std::size_t l = 0; l < n; ++l) {
            for (std::size_t i = 0; i < n; ++i) ricci(j,l) = field.add(ricci(j,l), curvature(i,j,i,l));
            scalar = field.add(scalar, field.multiply(inverse(j,l), ricci(j,l)));
        }
    for (std::size_t j = 0; j < n; ++j)
        for (std::size_t l = 0; l < j; ++l)
            verify(ricci(j,l) == ricci(l,j), "Ricci curvature failed exact symmetry.");

    auto report = status("exact_geometry_verified", "nondegenerate_domain");
    report.update(quadratic_field::exactMatrixRepresentation(ring.context, field, ricci));
    report["matrices"] = {{"inverse_metric", quadratic_field::exactMatrixRepresentation(ring.context, field, inverse)},
                          {"connection", quadratic_field::exactMatrixRepresentation(ring.context, field, gamma)},
                          {"riemann", quadratic_field::exactMatrixRepresentation(ring.context, field, riemann)}};
    report["determinant"] = field.source(det);
    report["scalar_curvature"] = field.source(scalar);
    report["coefficient_domain"] = "rational_function_field";
    report["evidence"] = "exact_identity_checked";
    report["dimension"] = n;
    report["flat"] = flat;
    report["conditions"] = Json::array();
    if (request.contains("path") || request.contains("chart")) report["conditions"] = conditionsFor(ring);
    else for (const auto& condition : ring.context.conditions())
        report["conditions"].push_back({{"relation", condition.relation},
                                        {"expression", ring.context.source(condition.expression)}});
    if (request.contains("path")) transport(field, g, gamma, request, report);
    if (request.contains("chart")) chartTransition(field, g, request, report);
    return report;
}
}
