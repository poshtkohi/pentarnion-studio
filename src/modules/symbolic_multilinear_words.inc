std::vector<std::string> orderedBracketings(ScalarContext& context, const std::vector<unsigned>& leaves,
                                            std::size_t first, std::size_t count) {
    context.tick();
    if (count == 1) return {"x" + std::to_string(leaves[first])};
    std::vector<std::string> words;
    for (auto leftCount = count - 1; leftCount != 0; --leftCount) {
        const auto left = orderedBracketings(context, leaves, first, leftCount);
        const auto right = orderedBracketings(context, leaves, first + leftCount, count - leftCount);
        for (const auto& a : left)
            for (const auto& b : right) {
                context.tick();
                words.push_back("(" + a + "*" + b + ")");
            }
    }
    return words;
}

Json multilinearWords(ScalarContext& context, const Json& request) {
    const auto& degreeValue = request.at("degree");
    if (!degreeValue.is_number_integer() || degreeValue.get<std::int64_t>() < 1 ||
        degreeValue.get<std::int64_t>() > 5)
        throw Error(1, "Multilinear word enumeration supports degrees 1 through 5.");
    const auto degree = degreeValue.get<unsigned>();
    const auto permutations = request.value("permutations", std::string("all"));
    if (permutations != "all" && permutations != "fixed")
        throw Error(1, "Multilinear word permutations must be all or fixed.");
    if (context.approximate() || context.complex() || !context.conditions().empty())
        throw Error(1, "Multilinear identity rows must be unconditional real rational coefficients.");

    static constexpr std::size_t fixedCounts[]{1, 1, 2, 5, 14};
    static constexpr std::size_t allCounts[]{1, 2, 12, 120, 1680};
    const auto wordCount = (permutations == "all" ? allCounts : fixedCounts)[degree - 1];
    std::vector<unsigned> leaves;
    for (unsigned index = 1; index <= degree; ++index) leaves.push_back(index);
    std::vector<std::string> words;
    words.reserve(wordCount);
    do {
        auto current = orderedBracketings(context, leaves, 0, degree);
        words.insert(words.end(), std::make_move_iterator(current.begin()), std::make_move_iterator(current.end()));
    } while (permutations == "all" && std::next_permutation(leaves.begin(), leaves.end()));
    if (words.size() != wordCount || std::set<std::string>(words.begin(), words.end()).size() != wordCount)
        throw Error(4, "Fully bracketed word enumeration failed its count or uniqueness check.");

    Kernel quotient(context, wordCount);
    std::vector<Row> identities;
    const auto& entries = request.at("entries");
    const auto rows = request.value("identity_rows", std::size_t{});
    const auto columns = request.value("identity_columns", std::size_t{});
    const bool hasProjection = rows != 0;
    if (hasProjection && (rows > 64 || wordCount > 64))
        throw Error(7, "The dense quotient supports at most 64 words and 64 identity rows.");
    if (!entries.is_array() || (hasProjection && columns != wordCount) ||
        (!hasProjection && columns) || entries.size() != rows * columns)
        throw Error(1, "Supply an exact rational identity matrix with one column per enumerated word.");
    identities.reserve(rows);
    for (std::size_t row = 0; row < rows; ++row) {
        Row identity;
        for (std::size_t column = 0; column < wordCount; ++column) {
            context.tick();
            auto value = readRational(context, entries.at(row * columns + column));
            if (!context.isZero(value)) identity.emplace(column, std::move(value));
        }
        quotient.insert(identity);
        identities.push_back(std::move(identity));
    }

    const auto free = quotient.freeColumns();
    const auto zero = context.integer(0), one = context.integer(1);
    Vector representatives;
    representatives.reserve(free.size());
    for (const auto column : free)
        representatives.push_back(context.integer(static_cast<int>(column + 1)));
    std::string joined;
    for (const auto& word : words) {
        if (!joined.empty()) joined += '|';
        joined += word;
    }

    Json report{{"execution", "completed"}, {"representation", "formal_multilinear_words"},
                {"verification", hasProjection ? "exact_quotient_projection_verified" : "exact_word_enumeration"},
                {"coverage", hasProjection ? "explicit_same_degree_identity_span" : "full_declared_word_class"},
                {"evidence", hasProjection ? "rational_rank_and_exact_projection_residuals" : "enumeration_count_and_uniqueness"},
                {"coefficient_domain", "Q"}, {"degree", degree}, {"permutations", permutations},
                {"word_count", wordCount}, {"identity_count", rows},
                {"identity_rank", quotient.rank()}, {"quotient_dimension", free.size()},
                {"word_labels", std::move(joined)}, {"words", std::move(words)},
                {"entries", expressionEntries(context, representatives)}, {"rows", free.size()}, {"columns", 1},
                {"text", std::to_string(wordCount) + " fully bracketed words. Quotient dimension " +
                         std::to_string(free.size()) + " over Q."}};

    if (!hasProjection) return report;
    const auto projection = quotient.basis();
    if (projection.size() + quotient.rank() != wordCount || projection.size() != free.size())
        throw Error(4, "The projection dimension does not match the checked identity rank.");
    Vector flat;
    flat.reserve(projection.size() * wordCount);
    for (std::size_t row = 0; row < projection.size(); ++row) {
        const auto& coordinates = projection[row];
        for (std::size_t col = 0; col < free.size(); ++col) {
            context.tick();
            const auto& expected = row == col ? one : zero;
            if (!context.isZero(context.sub(coordinates[free[col]], expected)))
                throw Error(4, "Quotient projection failed its basis-column certificate.");
        }
        for (const auto& identity : identities) {
            auto residual = zero;
            for (const auto& [column, coefficient] : identity) {
                context.tick();
                residual = context.add(residual, context.mul(coefficient, coordinates[column]));
            }
            if (!context.isZero(residual))
                throw Error(4, "Quotient projection failed an exact identity residual.");
        }
        flat.insert(flat.end(), coordinates.begin(), coordinates.end());
    }
    report["projection"] = {{"entries", expressionEntries(context, flat)},
                            {"rows", projection.size()}, {"columns", wordCount}};
    return report;
}
