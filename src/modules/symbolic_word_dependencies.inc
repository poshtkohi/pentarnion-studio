
Json wordDependencies(Ring& ring, const Json& request) {
    const auto wordCount = request.value("word_count", std::size_t{0});
    const auto componentCount = request.value("component_count", std::size_t{0});
    if (!wordCount || wordCount > 32 || !componentCount || componentCount > 16)
        throw Error(1, "word_dependencies needs 1..32 labeled word columns and 1..16 component rows.");
    if (ring.context.complex()) throw Error(1, "This exact word comparison requires real rational polynomial components.");
    const auto entries = ring.polynomials(request.at("entries"), wordCount * componentCount);
    if (entries.size() != wordCount * componentCount)
        throw Error(1, "Supply the component matrix with one row per output component and one column per word.");

    Json labels = Json::array();
    if (request.contains("word_labels")) {
        const auto source = request.at("word_labels").get<std::string>();
        if (source.size() > 4096) throw Error(7, "Word labels exceed 4096 bytes.");
        for (std::size_t start = 0; start <= source.size();) {
            const auto end = source.find('|', start);
            const auto label = source.substr(start, end == std::string::npos ? source.size() - start : end - start);
            if (label.empty() || label.size() > 256) throw Error(1, "Supply one nonempty label of at most 256 bytes per word.");
            labels.push_back(label);
            if (end == std::string::npos) break;
            start = end + 1;
        }
        if (labels.size() != wordCount) throw Error(1, "Use | to separate exactly one label per word.");
    }

    using ComponentTerm = std::pair<std::size_t, Monomial>;
    std::map<ComponentTerm, std::vector<Rational>> coefficients;
    for (std::size_t row = 0; row < componentCount; ++row)
        for (std::size_t column = 0; column < wordCount; ++column)
            for (const auto& [exponents, coefficient] : entries[row * wordCount + column])
                addDeterminingCoefficient(ring, coefficients, ComponentTerm{row, exponents}, column, wordCount, coefficient);
    auto rows = determiningRows(std::move(coefficients));
    const auto coefficientCount = rows.size();
    auto kernel = exactKernel(ring, std::move(rows), wordCount);

    for (const auto& basis : kernel.basis) {
        for (std::size_t row = 0; row < componentCount; ++row) {
            auto residual = ring.zero();
            for (std::size_t column = 0; column < wordCount; ++column)
                ring.addScaled(residual, entries[row * wordCount + column], {}, basis[column]);
            if (!residual.empty()) throw Error(4, "Internal exact word-dictionary verification failed.");
        }
    }

    std::vector<Polynomial> relationCoefficients;
    Json independentWords = Json::array();
    for (std::size_t word = 0; word < wordCount; ++word) {
        if (!std::binary_search(kernel.freeColumns.begin(), kernel.freeColumns.end(), word))
            independentWords.push_back(word + 1);
        for (const auto& relation : kernel.basis) relationCoefficients.push_back(ring.constant(relation[word]));
    }
    auto answer = result(ring, relationCoefficients, "exact_residual_verified");
    answer["rows"] = wordCount;
    answer["columns"] = kernel.basis.size();
    answer["rank"] = kernel.rank;
    answer["nullity"] = kernel.basis.size();
    answer["component_count"] = componentCount;
    answer["coefficient_equations"] = coefficientCount;
    answer["independent_words"] = std::move(independentWords);
    answer["word_labels"] = std::move(labels);
    answer["component_map_entries"] = ring.sources(entries);
    answer["evidence"] = "exact_identity_checked";
    answer["text"] = "Exact dictionary rank " + std::to_string(kernel.rank) + " of " + std::to_string(wordCount) +
        " words. Independent relation count " + std::to_string(kernel.basis.size()) + ".";
    answer["search_scope"] =
        "Rational constant-coefficient relations holding as polynomial identities for the supplied lowered word maps. The columns of value give a basis. Components are compared in the supplied common coordinate basis; no detection of additional parameter-specialized or data-dependent relations.";
    return answer;
}

