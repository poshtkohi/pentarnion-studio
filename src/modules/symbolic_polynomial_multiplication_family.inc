// Exact real parameter loci for supplied affine and quadratic multiplication families.
namespace polynomial_multiplication_family {

using Polynomial = Vector;

void trim(ScalarContext& context, Polynomial& polynomial) {
    while (!polynomial.empty() && context.isZero(polynomial.back())) polynomial.pop_back();
}

Polynomial remainder(ScalarContext& context, Polynomial dividend, const Polynomial& divisor) {
    while (dividend.size() >= divisor.size()) {
        const auto shift = dividend.size() - divisor.size();
        const auto factor = context.div(dividend.back(), divisor.back());
        for (std::size_t i = 0; i < divisor.size(); ++i)
            dividend[i+shift] = context.sub(dividend[i+shift], context.mul(factor, divisor[i]));
        trim(context, dividend);
    }
    return dividend;
}

Polynomial gcd(ScalarContext& context, Polynomial left, Polynomial right) {
    trim(context, left);
    trim(context, right);
    while (!right.empty()) {
        auto reduced = remainder(context, std::move(left), right);
        left = std::move(right);
        right = std::move(reduced);
    }
    if (!left.empty()) {
        const auto scale = left.back();
        for (auto& coefficient : left) coefficient = context.div(coefficient, scale);
    }
    return left;
}

Expr asExpression(ScalarContext& context, const Polynomial& polynomial, const Expr& parameter) {
    auto result = context.integer(0);
    for (auto term = polynomial.rbegin(); term != polynomial.rend(); ++term)
        result = context.add(context.mul(result, parameter), *term);
    return result;
}

Json classify(ScalarContext& context, const Polynomial& equations, const std::string& parameter,
              const Names& names) {
    if (equations.empty())
        return {{"status", "all_real"}, {"root_count", -1}, {"isolating_intervals", Json::array()}};
    const auto polynomial = asExpression(context, equations, context.variable(parameter));
    const auto source = context.source(polynomial);
    if (equations.size() == 1)
        return {{"status", "no_real"}, {"root_count", 0}, {"isolating_intervals", Json::array()},
                {"equation", source}};
    auto report = executePolynomials(context, {{"entries", {source}}, {"variables", {parameter}},
                                               {"names", names}, {"bits", 16}}, "polynomial_isolate_real");
    if (!report) throw Error(4, "Exact multiplication-family root isolation was unavailable.");
    const auto count = report->at("real_root_count").get<std::size_t>();
    return {{"status", count ? "isolated_real" : "no_real"}, {"root_count", count}, {"equation", source},
            {"isolating_intervals", std::move(report->at("root_intervals"))}};
}

void addPolynomial(ScalarContext& context, Polynomial& sum, const Polynomial& value, bool subtract) {
    for (std::size_t i = 0; i < value.size(); ++i)
        sum[i] = subtract ? context.sub(sum[i], value[i]) : context.add(sum[i], value[i]);
}

struct ProductTerm {
    std::size_t coordinate;
    Polynomial coefficients;
};

Json analyze(ScalarContext& context, const Json& request) {
    const auto n = request.at("dimension").get<std::size_t>();
    if (!n || n > 8) throw Error(7, "Polynomial multiplication families support dimensions 1 through 8.");
    if (context.complex() || context.approximate() || !context.conditions().empty())
        throw Error(1, "Supply unconditional rational multiplication directions.");
    const Table base(context, request);
    const auto parameter = request.at("parameter").get<std::string>();
    const auto parameterValue = context.variable(parameter);
    const auto names = request.value("names", Names{});
    const auto pairs = n*n;
    const auto& first = request.at("first_direction");
    const auto second = request.value("second_direction", Json::array());
    if (!first.is_array() || first.size() != n*pairs ||
        !second.is_array() || (!second.empty() && second.size() != n*pairs))
        throw Error(1, "Each multiplication direction needs n rows and n squared ordered product columns.");
    const auto degree = second.empty() ? 1u : 2u;
    auto unit = readIsomorphismUnit(context, request, n);
    const auto zero = context.integer(0);
    std::vector<std::vector<ProductTerm>> products(pairs);
    for (std::size_t a = 0; a < n; ++a) {
        for (std::size_t b = 0; b < n; ++b) {
            Vector constants(n, zero);
            for (const auto& entry : base.product(a,b)) constants[entry.output] = entry.value;
            for (std::size_t out = 0; out < n; ++out) {
                const auto index = out*pairs+a*n+b;
                Polynomial polynomial{constants[out], readRational(context, first[index])};
                if (!second.empty()) polynomial.push_back(readRational(context, second[index]));
                trim(context, polynomial);
                if (!polynomial.empty()) products[a*n+b].push_back({out, std::move(polynomial)});
            }
        }
    }

    Polynomial associativity, commutativity, unitCondition;
    int firstFailure = -1;
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < n; ++j) {
            if (i < j) {
                std::vector<Polynomial> defect(n, Polynomial(degree+1, zero));
                for (const auto& term : products[i*n+j])
                    addPolynomial(context, defect[term.coordinate], term.coefficients, false);
                for (const auto& term : products[j*n+i])
                    addPolynomial(context, defect[term.coordinate], term.coefficients, true);
                for (auto& row : defect) commutativity = gcd(context, std::move(commutativity), std::move(row));
            }
            for (std::size_t k = 0; k < n; ++k) {
                context.tick();
                std::vector<Polynomial> defect(n, Polynomial(2*degree+1, zero));
                const auto accumulate = [&](const ProductTerm& inner, const ProductTerm& outer, bool subtract) {
                    auto& row = defect[outer.coordinate];
                    for (std::size_t a = 0; a < inner.coefficients.size(); ++a)
                        for (std::size_t b = 0; b < outer.coefficients.size(); ++b) {
                            const auto product = context.mul(inner.coefficients[a], outer.coefficients[b]);
                            row[a+b] = subtract ? context.sub(row[a+b], product) : context.add(row[a+b], product);
                        }
                };
                for (const auto& inner : products[i*n+j])
                    for (const auto& outer : products[inner.coordinate*n+k]) accumulate(inner, outer, false);
                for (const auto& inner : products[j*n+k])
                    for (const auto& outer : products[i*n+inner.coordinate]) accumulate(inner, outer, true);
                for (auto& row : defect) {
                    const auto nonzero = std::find_if(row.begin(), row.end(),
                        [&](const Expr& value) { return !context.isZero(value); });
                    if (nonzero != row.end()) {
                        const auto order = static_cast<int>(nonzero-row.begin());
                        if (firstFailure < 0 || order < firstFailure) firstFailure = order;
                    }
                    associativity = gcd(context, std::move(associativity), std::move(row));
                }
            }
        }
        if (!unit.empty()) {
            for (const bool left : {true, false}) {
                std::vector<Polynomial> defect(n, Polynomial(degree+1, zero));
                defect[i][0] = context.integer(-1);
                for (std::size_t j = 0; j < n; ++j) {
                    if (context.isZero(unit[j])) continue;
                    for (const auto& term : products[left ? j*n+i : i*n+j])
                        for (std::size_t order = 0; order < term.coefficients.size(); ++order) {
                            auto& coefficient = defect[term.coordinate][order];
                            coefficient = context.add(coefficient, context.mul(unit[j], term.coefficients[order]));
                        }
                }
                for (auto& row : defect) unitCondition = gcd(context, std::move(unitCondition), std::move(row));
            }
        }
    }

    const auto combined = gcd(context, gcd(context, associativity, commutativity), unitCondition);
    const auto associativeLocus = classify(context, associativity, parameter, names);
    const auto commutativeLocus = classify(context, commutativity, parameter, names);
    const auto unitLocus = unit.empty() ? Json{{"status", "not_requested"}} :
                                         classify(context, unitCondition, parameter, names);
    const auto jointLocus = classify(context, combined, parameter, names);
    auto entries = Json::array();
    const std::array<const Polynomial*,4> equations{&associativity, &commutativity, &unitCondition, &combined};
    for (const auto* polynomial : equations)
        entries.push_back(context.source(asExpression(context, *polynomial, parameterValue)));
    return {{"execution", "completed"}, {"representation", "exact_polynomial_multiplication_family"},
        {"coverage", "all_real_parameters_for_supplied_family"}, {"verification", "exact_associator_and_sturm_counts"},
        {"evidence", "exact_common_polynomial_zero_sets"}, {"conditions", Json::array()}, {"entries", std::move(entries)},
        {"rows", 4}, {"columns", 1}, {"associative_locus", associativeLocus}, {"commutative_locus", commutativeLocus},
        {"unit_locus", unitLocus}, {"joint_locus", jointLocus}, {"dimension", n}, {"family_degree", degree},
        {"first_nonzero_associator_order", firstFailure}, {"associative_root_count", associativeLocus.at("root_count")},
        {"associativity_status", associativeLocus.at("status")}, {"commutativity_status", commutativeLocus.at("status")},
        {"unit_status", unitLocus.at("status")}, {"joint_status", jointLocus.at("status")},
        {"text", "Exact associativity, commutativity and fixed-unit loci of the supplied multiplication family."}};
}

} // namespace polynomial_multiplication_family
