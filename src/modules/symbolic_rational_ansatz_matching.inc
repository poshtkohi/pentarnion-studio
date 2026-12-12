namespace rational_ansatz_matching {

Json labels(const Json& request, std::size_t columns) {
    auto result = Json::array();
    if (!request.contains("word_labels")) return result;
    const auto source = request.at("word_labels").get<std::string>();
    std::size_t first = 0;
    for (;;) {
        const auto end = source.find('|', first);
        auto label = source.substr(first, end == std::string::npos ? end : end - first);
        if (label.empty() || label.size() > 128 || result.size() == columns)
            throw Error(1, "Supply one nonempty word label of up to 128 bytes per ansatz column.");
        result.push_back(std::move(label));
        if (end == std::string::npos) break;
        first = end + 1;
    }
    if (result.size() != columns) throw Error(1, "The number of word labels must equal the ansatz column count.");
    return result;
}

Polynomial checkedQuotient(Ring& ring, const Polynomial& numerator, const Polynomial& denominator) {
    const auto divided = ring.divide(numerator, {denominator});
    if (!divided.remainder.empty())
        throw Error(4, "The assembled common denominator failed exact divisibility.");
    verifyCombination(ring, numerator, divided.remainder, {denominator}, divided.quotients);
    return divided.quotients.front();
}

Json compute(Ring& ring, const Json& request) {
    const auto& entries = request.at("entries");
    const auto& target = request.at("target");
    const auto rows = request.value("rows", std::size_t{0});
    const auto columns = request.value("columns", std::size_t{0});
    if (ring.ids.empty() || ring.ids.size() > 4 || ring.context.approximate() || ring.context.complex() ||
        rows < 1 || rows > 8 || columns < 1 || columns > 16 || !entries.is_array() ||
        entries.size() != rows * columns || !target.is_array() || target.size() != rows)
        throw Error(1, "Use a real rational ansatz with 1..8 rows, 1..16 columns and 1..4 declared auxiliary variables.");

    const auto orderedLabels = labels(request, columns);
    auto relations = request.contains("relations") ?
        ring.polynomials(request.at("relations"), 6) : std::vector<Polynomial>{};
    std::erase_if(relations, [](const Polynomial& term) { return term.empty(); });
    auto guardProduct = ring.constant(1);
    const auto retainDenominator = [&](const Polynomial& denominator) {
        if (!relations.empty() && !constantPolynomial(denominator) &&
            !ring.divide(guardProduct, {denominator}).remainder.empty())
            guardProduct = ring.multiply(guardProduct, denominator);
    };
    std::vector<std::vector<Polynomial>> cleared;
    for (std::size_t row = 0; row < rows; ++row) {
        std::vector<Ring::Fraction> input;
        auto common = ring.constant(1);
        for (std::size_t j = 0; j <= columns; ++j) {
            auto ratio = ring.fraction(ring.graph(j == columns ? target.at(row) : entries.at(row * columns + j)));
            if (ratio.denominator.empty()) throw Error(1, "A rational ansatz entry has a zero denominator.");
            ring.context.condition("nonzero", ring.expression(ratio.denominator));
            retainDenominator(ratio.denominator);
            if (!ring.divide(common, {ratio.denominator}).remainder.empty())
                common = ring.multiply(common, ratio.denominator);
            input.push_back(std::move(ratio));
        }
        std::vector<Polynomial> equation;
        for (const auto& ratio : input)
            equation.push_back(ring.multiply(ratio.numerator, checkedQuotient(ring, common, ratio.denominator)));
        auto negativeTarget = ring.zero();
        ring.addScaled(negativeTarget, equation.back(), {}, -1);
        equation.back() = std::move(negativeTarget);
        cleared.push_back(std::move(equation));
    }

    auto domain = Json::array();
    for (const auto& condition : ring.context.conditions()) {
        if (condition.relation != "nonzero")
            throw Error(1, "Rational ansatz matching supports polynomial nonzero domain restrictions.");
        const auto guard = ring.fromGraph(expressionGraph(ring.context, condition.expression));
        retainDenominator(guard);
        domain.push_back({{"relation", "nonzero"}, {"expression", ring.source(guard)}});
    }
    std::unique_ptr<Ring> localized;
    if (!relations.empty() && !constantPolynomial(guardProduct)) {
        // Localize the relations before deciding if an identity holds. Only the
        // certificate uses the auxiliary variable. The coefficient result is rational.
        std::string fresh = "penta_ansatz_reciprocal";
        while (std::find(ring.ids.begin(), ring.ids.end(), fresh) != ring.ids.end()) fresh += "_";
        Monomial reciprocal{};
        reciprocal[ring.ids.size()] = 1;
        auto coordinates = ring.ids;
        coordinates.push_back(std::move(fresh));
        localized = std::make_unique<Ring>(ring.context, Json{{"variables", std::move(coordinates)},
            {"order", request.value("order", std::string("lex"))}});
        auto relation = ring.constant(-1);
        ring.addScaled(relation, guardProduct, reciprocal, 1);
        relations.push_back(std::move(relation));
    }

    auto& workingRing = localized ? *localized : ring;
    const auto basis = groebner(workingRing, relations).generators;
    if (std::any_of(basis.begin(), basis.end(), constantPolynomial))
        throw Error(1, "The declared relations and nonzero conditions have no common algebraic domain.");
    using RowMonomial = std::pair<std::size_t, Monomial>;
    std::map<RowMonomial, std::vector<Rational>> coefficients;
    for (std::size_t row = 0; row < rows; ++row)
        for (std::size_t j = 0; j <= columns; ++j) {
            const auto reduced = workingRing.divide(cleared[row][j], basis).remainder;
            for (const auto& [monomial, value] : reduced)
                addDeterminingCoefficient(ring, coefficients, RowMonomial{row, monomial}, j, columns + 1, value);
        }
    const auto equations = determiningRows(std::move(coefficients));
    const auto kernel = exactKernel(ring, equations, columns + 1);
    const bool consistent = !kernel.freeColumns.empty() && kernel.freeColumns.back() == columns;
    const auto directionCount = consistent ? kernel.basis.size() - 1 : 0;

    for (const auto& solution : kernel.basis)
        for (const auto& equation : cleared) {
            auto residual = ring.zero();
            for (std::size_t j = 0; j <= columns; ++j) ring.addScaled(residual, equation[j], {}, solution[j]);
            if (!workingRing.divide(std::move(residual), basis).remainder.empty())
                throw Error(4, "An ansatz coefficient vector failed exact substitution into the cleared identities.");
        }

    std::vector<Polynomial> values;
    if (consistent)
        for (std::size_t j = 0; j < columns; ++j) {
            values.push_back(ring.constant(kernel.basis.back()[j]));
            for (std::size_t k = 0; k < directionCount; ++k) values.push_back(ring.constant(kernel.basis[k][j]));
        }
    auto report = result(ring, values, consistent ? "exact_residual_verified" : "exact_inconsistency_verified",
                         "complete_for_declared_rational_ansatz");
    report["rows"] = consistent ? columns : 0;
    report["columns"] = consistent ? directionCount + 1 : 0;
    report["outcome"] = consistent ? directionCount ? "affine_family" : "unique_match" : "inconsistent";
    report["coefficient_count"] = columns;
    report["free_count"] = directionCount;
    report["rank"] = kernel.rank - (consistent ? 0 : 1);
    report["word_labels"] = orderedLabels;
    report["domain_conditions"] = std::move(domain);
    report["conditions"] = Json::array();
    report["evidence"] = "exact_augmented_kernel_and_substitution";
    report["text"] = consistent ? "Exact coefficient matching completed for the supplied rational ansatz."
                                : "No rational coefficient vector satisfies the declared ansatz identities.";
    return report;
}

} // namespace rational_ansatz_matching

