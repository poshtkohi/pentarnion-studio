namespace planar_multipliers {

Polynomial primitive(Ring& ring, const Polynomial& polynomial, std::size_t coordinate) {
    auto integrated = ring.zero();
    Monomial step{};
    step[coordinate] = 1;
    for (const auto& [exponents, coefficient] : polynomial)
        ring.addTerm(integrated, productMonomial(exponents, step),
                     coefficient / (static_cast<unsigned>(exponents[coordinate]) + 1));
    return integrated;
}

Polynomial potential(Ring& ring, const Polynomial& weightedP, const Polynomial& weightedQ,
                     const std::vector<Polynomial>& field) {
    auto negativeQ = ring.zero();
    ring.addScaled(negativeQ, weightedQ, {}, -1);
    auto integrated = primitive(ring, negativeQ, 0);
    auto remaining = weightedP;
    ring.addScaled(remaining, ring.derivative(integrated, 1), {}, -1);
    if (!ring.derivative(remaining, 0).empty())
        throw Error(4, "Weighted planar form failed the exact mixed-partial check.");
    ring.addScaled(integrated, primitive(ring, remaining, 1), {}, 1);
    if (ring.derivative(integrated, 0) != negativeQ ||
        ring.derivative(integrated, 1) != weightedP ||
        !lieDerivative(ring, integrated, field).empty())
        throw Error(4, "Planar potential failed the independent exact checks.");
    return integrated;
}

Json compute(Ring& ring, const Json& request, bool inverse) {
    const auto limit = request.value("degree", 2u);
    if (ring.ids.size() != 2 || limit > 6 || ring.context.approximate() || ring.context.complex())
        throw Error(1, "Use two declared real coordinates and an exact planar search degree from zero through six.");
    const auto field = ring.polynomials(request.at("entries"), 2);
    if (field.size() != 2 || (field[0].empty() && field[1].empty()) ||
        !ring.context.conditions().empty())
        throw Error(1, "Supply an unconditional, nonzero exact planar polynomial field.");
    for (const auto& component : field)
        for (const auto& term : component)
            if (degree(term.first) > 12)
                throw Error(1, "Planar multiplier searches require a field of total degree at most twelve.");

    auto divergence = ring.derivative(field[0], 0);
    ring.addScaled(divergence, ring.derivative(field[1], 1), {}, 1);
    auto cofactor = ring.zero();
    ring.addScaled(cofactor, divergence, {}, inverse ? 1 : -1);
    const auto family = darbouxFamily(ring, field, cofactor, limit, true);
    auto report = result(ring, family, "exact_residual_verified",
                         "complete_for_declared_polynomial_degree");
    report["degree"] = limit;
    report["basis_count"] = family.size();
    report["divergence"] = ring.source(divergence);
    report["evidence"] = "exact_linear_kernel_and_weighted_form_checked";
    auto witnesses = Json::array();
    std::vector<Polynomial> primitives;
    for (std::size_t i = 0; i < family.size(); ++i) {
        const auto& factor = family[i];
        const auto written = ring.source(factor);
        Json witness = {{"index", i + 1},
                        {"nonzero", {{"relation", "nonzero"}, {"expression", written}}},
                        {"reciprocal", "1/(" + written + ")"}};
        if (inverse) {
            // Verify the numerator of div(F/V) directly by the quotient rule.
            auto numerator = ring.zero();
            for (std::size_t j = 0; j < 2; ++j) {
                ring.addScaled(numerator, ring.multiply(ring.derivative(field[j], j), factor), {}, 1);
                ring.addScaled(numerator, ring.multiply(field[j], ring.derivative(factor, j)), {}, -1);
            }
            if (!numerator.empty()) throw Error(4, "The reciprocal integrating factor failed the exact quotient-rule check.");
            const auto weightedP = ring.divide(field[0], {factor});
            const auto weightedQ = ring.divide(field[1], {factor});
            if (weightedP.remainder.empty() && weightedQ.remainder.empty()) {
                verifyCombination(ring, field[0], weightedP.remainder, {factor}, weightedP.quotients);
                verifyCombination(ring, field[1], weightedQ.remainder, {factor}, weightedQ.quotients);
                primitives.push_back(ring.constant(i + 1));
                primitives.push_back(potential(ring, weightedP.quotients.front(), weightedQ.quotients.front(), field));
            }
        } else {
            // Also check 1/mu as an inverse Jacobi multiplier, clearing mu^2.
            auto numerator = lieDerivative(ring, factor, field);
            ring.addScaled(numerator, ring.multiply(divergence, factor), {}, 1);
            if (!numerator.empty()) throw Error(4, "The reciprocal Jacobi multiplier failed the exact quotient-rule check.");
            primitives.push_back(ring.constant(i + 1));
            primitives.push_back(potential(ring, ring.multiply(field[0], factor), ring.multiply(field[1], factor), field));
        }
        witnesses.push_back(std::move(witness));
    }
    auto potentials = result(ring, primitives, "exact_residual_verified");
    potentials["rows"] = primitives.size() / 2;
    potentials["columns"] = 2;
    report["potential_count"] = primitives.size() / 2;
    report["potentials"] = std::move(potentials);
    report["witnesses"] = std::move(witnesses);
    if (family.empty()) report["text"] = "No nonzero polynomial multiplier exists within the declared degree bound.";
    return report;
}

} // namespace planar_multipliers
