template<class Outer, class Inner>
Vector cochainAssociator(ScalarContext& context, const std::vector<Vector>& basis,
                         const Outer& outer, const Inner& inner) {
    const auto n = basis.size(), triples = n * n * n;
    Vector result(n * triples, context.integer(0));
    std::size_t column = 0;
    for (const auto& x : basis)
        for (const auto& y : basis)
            for (const auto& z : basis) {
                context.tick();
                const auto left = outer(inner(x, y), z);
                const auto right = outer(x, inner(y, z));
                for (std::size_t component = 0; component < n; ++component)
                    result[component * triples + column] = context.sub(left[component], right[component]);
                ++column;
            }
    return result;
}

template<class Product, class Direction>
Vector deformationDifferential(ScalarContext& context, const std::vector<Vector>& basis,
                               const Product& product, const Direction& direction) {
    auto first = cochainAssociator(context, basis, product, direction);
    const auto second = cochainAssociator(context, basis, direction, product);
    for (std::size_t index = 0; index < first.size(); ++index)
        first[index] = context.add(first[index], second[index]);
    return first;
}

auto bilinearDirection(ScalarContext& context, const Vector& coefficients, std::size_t dimension) {
    return [&context, &coefficients, dimension](const Vector& left, const Vector& right) {
        const auto pairCount = dimension * dimension;
        Vector result(dimension, context.integer(0));
        for (std::size_t a = 0; a < dimension; ++a) {
            if (context.isZero(left[a])) continue;
            for (std::size_t b = 0; b < dimension; ++b) {
                if (context.isZero(right[b])) continue;
                const auto scale = context.mul(left[a], right[b]);
                for (std::size_t out = 0; out < dimension; ++out) {
                    const auto& value = coefficients[out * pairCount + a * dimension + b];
                    if (!context.isZero(value)) result[out] = context.add(result[out], context.mul(scale, value));
                }
            }
        }
        return result;
    };
}

Json certifyAssociativeDeformation(ScalarContext& context, const Json& request) {
    const auto n = request.at("dimension").get<std::size_t>();
    if (n == 0 || n > 3)
        throw Error(7, "Associative deformation certificates support rational table dimensions 1 through 3.");
    const Table table(context, request);
    const auto pairs = n * n, triples = pairs * n, equationCount = n * triples;
    const auto& entries = request.at("point");
    if (!entries.is_array() || entries.size() != triples || context.approximate() ||
        context.complex() || !context.conditions().empty())
        throw Error(1, "Supply an unconditional exact rational n-by-n² matrix for the first-order direction.");
    Vector phi;
    for (const auto& value : entries) phi.push_back(readRational(context, value));
    std::vector<Vector> basis;
    for (std::size_t i = 0; i < n; ++i) basis.push_back(basisVector(context, n, i));
    const auto product = [&](const Vector& a, const Vector& b) { return table.multiply(a, b); };
    const auto map = bilinearDirection(context, phi, n);
    const auto matrix = [&](const Vector& values, const std::size_t columns) {
        return Json{{"rows", values.size() / columns}, {"columns", columns},
                    {"entries", expressionEntries(context, values)}};
    };
    const auto allZero = [&](const Vector& values) {
        return std::all_of(values.begin(), values.end(), [&](const auto& value) { return context.isZero(value); });
    };
    Json report{{"execution", "completed"}, {"representation", "formal_associative_deformation"},
                {"coverage", "associativity_through_second_order_for_supplied_direction"},
                {"evidence", "exact_rational_associator_coefficients"}, {"dimension", n},
                {"algebra_id", request.at("algebra_id")}, {"linear_rank", -1},
                {"has_correction", 0}, {"obstruction_verified", 0}};
    const auto base = cochainAssociator(context, basis, product, product);
    if (!allZero(base)) {
        report["outcome"] = "non_associative_base";
        report["verification"] = "exact_nonzero_associator";
        report["base_defect"] = matrix(base, triples);
        report["text"] = "The base product is not associative.";
        return report;
    }
    const auto first = deformationDifferential(context, basis, product, map);
    report["first_order_defect"] = matrix(first, triples);
    if (!allZero(first)) {
        report["outcome"] = "invalid_first_order_direction";
        report["verification"] = "exact_nonzero_first_order_defect";
        report["obstruction_verified"] = 1;
        report["text"] = "The supplied direction fails first-order associativity.";
        return report;
    }

    const auto second = cochainAssociator(context, basis, map, map);
    report["second_order_defect"] = matrix(second, triples);
    const auto exact = [&](const Expr& value) {
        return quadratic_field::Number{quadratic_field::rationalFromGraph(expressionGraph(context, value)), 0};
    };
    quadratic_field::ExactMatrix linear(equationCount, triples);
    const auto zero = context.integer(0), one = context.integer(1);
    Vector direction(triples, zero);
    for (std::size_t col = 0; col < triples; ++col) {
        direction[col] = one;
        const auto image = deformationDifferential(context, basis, product, bilinearDirection(context, direction, n));
        direction[col] = zero;
        for (std::size_t row = 0; row < equationCount; ++row)
            linear(row, col) = exact(image[row]);
    }
    std::optional<quadratic_field::ExactMatrix> rhs(std::in_place, equationCount, 1);
    for (std::size_t row = 0; row < equationCount; ++row)
        (*rhs)(row, 0) = exact(context.neg(second[row]));

    quadratic_field::Field field(context);
    const auto reduction = quadratic_field::exactReduce(field, linear);
    quadratic_field::checkReduction(field, linear, reduction);
    const auto solution = quadratic_field::exactSolve(field, linear, reduction, rhs);
    report["linear_rank"] = reduction.pivots.size();
    if (solution.kind == "inconsistent") {
        report["outcome"] = "second_order_obstructed";
        report["verification"] = "exact_linear_obstruction_verified";
        report["obstruction_verified"] = 1;
        report["left_witness"] = quadratic_field::exactMatrixRepresentation(context, field, solution.witness);
        report["witness_pairing"] = field.source(solution.witnessResidual);
        report["text"] = "An exact left-kernel witness obstructs a second-order correction.";
        return report;
    }
    Vector correction;
    for (const auto& value : solution.particular.entries)
        correction.push_back(context.rational(value.scalar.str()));
    auto corrected = deformationDifferential(context, basis, product, bilinearDirection(context, correction, n));
    for (std::size_t row = 0; row < equationCount; ++row)
        corrected[row] = context.add(corrected[row], second[row]);
    if (!allZero(corrected))
        throw Error(4, "The computed deformation correction fails the order-two associator check.");
    report.update(matrix(correction, pairs));
    report["outcome"] = "second_order_lifted";
    report["verification"] = "second_order_associativity_verified";
    report["has_correction"] = 1;
    report["text"] = "An exact second-order correction eliminates the associator through order two.";
    return report;
}
