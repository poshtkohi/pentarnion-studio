
Polynomial affinePullback(Ring& ring, const Polynomial& source, std::vector<std::map<unsigned, Polynomial>>& powers) {
    auto out = ring.zero();
    for (const auto& [exponents, coefficient] : source) {
        // Nonstate indeterminates are common parameters and remain unchanged.
        auto parameterMonomial = exponents;
        std::fill_n(parameterMonomial.begin(), powers.size(), std::uint8_t{0});
        auto term = ring.zero();
        ring.addTerm(term, parameterMonomial, coefficient);
        for (std::size_t state = 0; state < powers.size(); ++state) {
            const auto exponent = exponents[state];
            if (!exponent) continue;
            auto& cache = powers[state];
            auto power = cache.find(exponent);
            if (power == cache.end())
                power = cache.emplace(exponent, ring.power(cache.at(1), exponent)).first;
            term = ring.multiply(term, power->second);
        }
        ring.addScaled(out, term, {}, 1);
    }
    return out;
}

Json verifyAffineFlow(Ring& ring, const Json& request) {
    const auto stateCount = request.value("state_count", ring.ids.size());
    if (!stateCount || stateCount > ring.ids.size())
        throw Error(1, "verify_affine_flow needs 1 through the declared number of indeterminates as state_count.");
    if (ring.context.complex())
        throw Error(1, "This affine-flow verifier requires real state and parameter symbols.");
    const auto fields = ring.polynomials(request.at("entries"));
    if (fields.size() != 2 * stateCount)
        throw Error(1, "Provide both field columns consecutively, with state_count entries per field.");
    const auto matrixSize = stateCount * stateCount;
    const auto transformSize = matrixSize + stateCount + 1;
    if (!request.contains("rhs")) throw Error(1, "Provide rhs=[row-major T;b;alpha] with exact rational coefficients.");
    const auto transform = ring.polynomials(request.at("rhs"), transformSize);
    if (transform.size() != transformSize || !std::all_of(transform.begin(), transform.end(), constantPolynomial))
        throw Error(1, "An affine transformation requires n*n entries for T, n entries for b and alpha, all exact rationals.");
    std::vector<Rational> affine;
    affine.reserve(transformSize);
    for (const auto& value : transform) affine.push_back(constantCoefficient(value));
    const auto& alpha = affine.back();
    if (alpha <= 0) throw Error(1, "The exact physical time ratio alpha must be strictly positive.");

    // This scope covers polynomial fields and common parameter-only guards.
    // A state guard would need separate provenance per field before transport.
    for (const auto& guard : ring.context.conditions()) {
        const auto free = ring.context.symbols(guard.expression);
        const auto firstParameter = ring.ids.begin() + stateCount;
        if (std::any_of(ring.ids.begin(), firstParameter, [&](const auto& state) { return free.contains(state); }))
            throw Error(1, "Affine flow verification with state-dependent domain conditions needs explicit per-field guard transport.");
    }

    Matrix determinantInput(stateCount);
    Json transformationMatrix = Json::array();
    Json translation = Json::array();
    std::vector<std::map<unsigned, Polynomial>> powers(stateCount);
    for (std::size_t i = 0; i < stateCount; ++i) {
        const auto& offset = affine[matrixSize + i];
        auto line = ring.constant(offset);
        translation.push_back(offset.str());
        Json transformRow = Json::array();
        for (std::size_t j = 0; j < stateCount; ++j) {
            const auto& coefficient = affine[i * stateCount + j];
            Monomial monomial{};
            monomial[j] = 1;
            ring.addTerm(line, monomial, coefficient);
            const auto representation = coefficient.str();
            determinantInput[i].push_back(ring.context.rational(representation));
            transformRow.push_back(representation);
        }
        powers[i].emplace(1, std::move(line));
        transformationMatrix.push_back(std::move(transformRow));
    }
    const auto determinant = ring.context.determinant(std::move(determinantInput));
    if (ring.context.isZero(determinant))
        throw Error(1, "The supplied affine state matrix T is exactly singular.");

    std::vector<Polynomial> residuals;
    for (std::size_t i = 0; i < stateCount; ++i) {
        auto residual = ring.zero();
        for (std::size_t j = 0; j < stateCount; ++j)
            ring.addScaled(residual, fields[stateCount + j], {}, affine[i * stateCount + j]);
        ring.addScaled(residual, affinePullback(ring, fields[i], powers), {}, -alpha);
        residuals.push_back(std::move(residual));
    }
    const bool verified = std::all_of(residuals.begin(), residuals.end(),
                                      [](const Polynomial& r) { return r.empty(); });
    auto answer = result(ring, residuals, "exact_coefficient_comparison");
    answer["verified"] = verified;
    answer["evidence"] = "exact_identity_checked";
    answer["text"] = verified ? "The supplied affine state change and positive time scaling give identical flows."
                               : "The supplied change does not match these flows. The residual column shows the difference.";
    answer["transform"] = {{"matrix", std::move(transformationMatrix)}, {"translation", std::move(translation)},
                           {"time_scale", alpha.str()}, {"determinant", ring.context.plain(determinant)}};
    answer["residual_definition"] = "T*G(y) - alpha*F(T*y+b), for x=T*y+b and t=alpha*tau.";
    answer["search_scope"] =
        "One supplied exact rational affine state transformation and positive rational time scaling, checked as polynomial identities over declared real states and common symbolic parameters.";
    answer["algebra_equivalence"] = "unchecked";
    return answer;
}

