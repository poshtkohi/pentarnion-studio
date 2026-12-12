// Complete rational product-of-quadratic-fields classification in power bases.
namespace quadratic_etale_isomorphism {

using split_monogenic_isomorphism::PowerBasis;
using quadratic_field::Rational;
constexpr std::string_view scope = "rational_quadratic_etale";

struct Factor {
    Rational constant;
    Rational linear;
    std::optional<Rational> square;
    std::size_t degree() const { return square ? 2 : 1; }
};

std::optional<std::vector<Factor>> factors(ScalarContext& context, const PowerBasis& basis) {
    const auto report = split_monogenic_isomorphism::exactFactors(context, basis);
    const auto& entries = report.at("entries");
    const auto& multiplicities = report.at("multiplicities");
    const std::string variable(split_monogenic_isomorphism::indeterminate);
    const Substitutions zero{{variable, context.integer(0)}};
    const auto exact = [&](const Expr& expression) { return split_monogenic_isomorphism::exact(context, expression); };
    std::vector<Factor> result;
    std::size_t dimension = 0;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (multiplicities[i] != 1) return std::nullopt;
        const auto factor = context.parse(entries[i].get_ref<const std::string&>());
        const auto derivative = context.diff(factor, variable);
        const auto constant = exact(context.substitute(factor, zero));
        if (context.symbols(derivative).empty() && exact(derivative) == 1) {
            result.push_back({constant, 1, std::nullopt});
            ++dimension;
            continue;
        }
        const auto secondDerivative = context.diff(derivative, variable);
        if (!context.symbols(secondDerivative).empty() || exact(secondDerivative) != 2)
            return std::nullopt;
        const auto linear = exact(context.substitute(derivative, zero));
        const Rational square = linear*linear/4 - constant;
        if (square == 0 || quadratic_field::rationalSquareRoot(square))
            throw Error(4, "A reported irreducible quadratic factor has a rational root.");
        result.push_back({constant, linear, square});
        dimension += 2;
    }
    if (dimension + 1 != basis.relation.size())
        throw Error(4, "The residue-field factors did not have the full algebra dimension.");
    std::sort(result.begin(), result.end(), [](const Factor& a, const Factor& b) {
        if (a.degree() != b.degree()) return a.degree() < b.degree();
        if (a.constant != b.constant) return a.constant < b.constant;
        return a.linear < b.linear;
    });
    return result;
}

Json factorReport(const std::vector<Factor>& factors) {
    auto rows = Json::array();
    for (const auto& factor : factors) {
        auto row = Json{{"degree", factor.degree()}};
        if (factor.square) {
            row["polynomial"] = {factor.constant.str(), factor.linear.str(), "1"};
            row["centered_square"] = factor.square->str();
        } else {
            row["polynomial"] = {factor.constant.str(), "1"};
        }
        rows.push_back(std::move(row));
    }
    return rows;
}

std::optional<Rational> compatibleScale(ScalarContext& context, const Factor& source, const Factor& target) {
    context.tick();
    if (source.degree() != target.degree()) return std::nullopt;
    if (!source.square) return Rational(1);
    const Rational ratio = *source.square / *target.square;
    quadratic_field::checkCoefficient(ratio);
    return quadratic_field::rationalSquareRoot(ratio);
}

struct Match {
    std::size_t source;
    Rational scale;
};

std::optional<std::vector<Match>> match(ScalarContext& context, const std::vector<Factor>& source,
                                        const std::vector<Factor>& target, const Json& request) {
    if (source.size() != target.size()) return std::nullopt;
    std::vector<Match> automatic;
    std::set<std::size_t> used;
    for (const auto& factor : target) {
        bool found = false;
        // Compatibility is an equivalence relation. Greedy matching
        // accounts for multiplicities independently in each square class.
        for (std::size_t i = 0; i < source.size(); ++i) {
            if (used.contains(i)) continue;
            auto scale = compatibleScale(context, source[i], factor);
            if (!scale) continue;
            automatic.push_back({i, std::move(*scale)});
            used.insert(i);
            found = true;
            break;
        }
        if (!found) return std::nullopt;
    }
    if (!request.contains("factor_order")) return automatic;
    const auto& order = request.at("factor_order");
    if (!order.is_array() || order.size() != target.size())
        throw Error(1, "Give one source factor index for every target factor.");
    used.clear();
    std::vector<Match> chosen;
    for (std::size_t j = 0; j < target.size(); ++j) {
        if (!order[j].is_number_integer()) throw Error(1, "Factor order requires integer indices.");
        const auto i = order[j].get<std::size_t>();
        if (!i || i > source.size() || !used.insert(i).second)
            throw Error(1, "Factor order must be a one-based permutation.");
        auto scale = compatibleScale(context, source[i-1], target[j]);
        if (!scale) throw Error(1, "Each chosen factor pair must have the same rational square class.");
        chosen.push_back({i-1, std::move(*scale)});
    }
    return chosen;
}

std::vector<bool> conjugation(const std::vector<Factor>& target, const Json& request) {
    std::vector<bool> flags(target.size(), false);
    if (!request.contains("conjugate_factors")) return flags;
    const auto& choices = request.at("conjugate_factors");
    if (!choices.is_array() || choices.size() != target.size())
        throw Error(1, "Give one conjugation flag per target factor.");
    for (std::size_t i = 0; i < target.size(); ++i) {
        if (!choices[i].is_number_integer() || (choices[i] != 0 && choices[i] != 1))
            throw Error(1, "Conjugation flags must be zero or one.");
        flags[i] = choices[i] == 1;
        if (flags[i] && !target[i].square) throw Error(1, "Only quadratic factors admit conjugation.");
    }
    return flags;
}

Vector interpolate(ScalarContext& context, const Table& table, const PowerBasis& target,
                   const std::vector<Factor>& sourceFactors, const std::vector<Factor>& targetFactors,
                   const std::vector<Match>& mapping, const std::vector<bool>& conjugate) {
    Matrix coefficients, destination;
    for (std::size_t i = 0; i < targetFactors.size(); ++i) {
        const auto& from = sourceFactors[mapping[i].source];
        const auto& to = targetFactors[i];
        const auto n = table.dimension();
        if (!to.square) {
            const auto root = context.rational(Rational(-to.constant).str());
            auto& row = coefficients.emplace_back();
            for (std::size_t k = 0; k < n; ++k)
                row.push_back(context.pow(root, static_cast<int>(k)));
            destination.push_back({context.rational(Rational(-from.constant).str())});
            continue;
        }
        Vector constantRow, linearRow;
        auto constantPower = context.integer(1), linearPower = context.integer(0);
        const auto constant = context.rational(to.constant.str()), linear = context.rational(to.linear.str());
        for (std::size_t k = 0; k < n; ++k) {
            constantRow.push_back(constantPower);
            linearRow.push_back(linearPower);
            const auto next = context.sub(constantPower, context.mul(linearPower, linear));
            constantPower = context.neg(context.mul(linearPower, constant));
            linearPower = next;
        }
        coefficients.push_back(std::move(constantRow));
        coefficients.push_back(std::move(linearRow));
        const Rational scale = conjugate[i] ? -mapping[i].scale : mapping[i].scale;
        const Rational offset = (scale*to.linear - from.linear)/2;
        destination.push_back({context.rational(offset.str())});
        destination.push_back({context.rational(scale.str())});
    }
    Vector imageCoordinates;
    for (const auto& value : context.linearSolve(coefficients, destination)) imageCoordinates.push_back(value.front());
    return split_monogenic_isomorphism::evaluate(context, table, target.unit, target.generator, imageCoordinates);
}

Json classify(ScalarContext& context, const Json& request) {
    const auto& a = request.at("source");
    const auto& b = request.at("target");
    const auto n = a.at("dimension").get<std::size_t>();
    if (n != b.at("dimension").get<std::size_t>()) return verifyIsomorphism(context, request);
    if (!n || n > 8 || context.complex() || context.approximate() || !context.conditions().empty() ||
        a.at("coefficient_domain") != "rational" || b.at("coefficient_domain") != "rational")
        throw Error(1, "The quadratic residue-field scope requires two exact rational tables of order 1 through 8.");
    if (request.contains("max_nodes") || request.contains("local_jets"))
        throw Error(1, "Search bounds and nilpotent local jets are outside the quadratic residue-field scope.");
    Json result{{"execution", "partial"}, {"representation", "quadratic_etale_classification"},
        {"search_scope", scope}, {"outcome", "unresolved"}, {"verification", "unresolved"},
        {"coverage", "outside_certified_class"}, {"source_algebra_id", a.at("algebra_id")},
        {"target_algebra_id", b.at("algebra_id")}, {"conditions", Json::array()}};
#ifndef PENTA_HAVE_FLINT
    result["diagnostic"] = "Quadratic residue-field classification requires the optional exact FLINT backend.";
    return result;
#endif
    const Table source(context, a), target(context, b);
    auto u = readIsomorphismUnit(context, a, n), v = readIsomorphismUnit(context, b, n);
    if (u.empty()) u = split_monogenic_isomorphism::inferUnit(context, source);
    if (v.empty()) v = split_monogenic_isomorphism::inferUnit(context, target);
    if (u.empty() || v.empty() || !split_monogenic_isomorphism::associativeCommutative(context, source) ||
        !split_monogenic_isomorphism::associativeCommutative(context, target)) {
        result["diagnostic"] = "The residue-field scope requires unital, commutative, associative tables.";
        return result;
    }
    checkIsomorphismUnit(context, source, u);
    checkIsomorphismUnit(context, target, v);
    const auto left = split_monogenic_isomorphism::discover(context, source, u);
    const auto right = split_monogenic_isomorphism::discover(context, target, v);
    if (!left || !right) {
        result["diagnostic"] = "The tables did not yield two certified power-basis presentations.";
        return result;
    }
    const auto from = factors(context, *left), to = factors(context, *right);
    if (!from || !to) {
        result["diagnostic"] = "Each power relation must be square-free with only linear and irreducible quadratic factors.";
        return result;
    }
    Json details{{"classification_method", "rational_quadratic_square_classes_and_crt"},
        {"search_scope", scope}, {"coverage", "all_rational_linear_isomorphisms"},
        {"source_local_factors", factorReport(*from)}, {"target_local_factors", factorReport(*to)},
        {"source_power_generator", expressionEntries(context, left->generator)},
        {"target_power_generator", expressionEntries(context, right->generator)},
        {"automorphism_rule", "Permute factors in each rational square class and optionally conjugate each quadratic factor."}};
    const auto mapping = match(context, *from, *to, request);
    if (!mapping) {
        result.update(details);
        result["execution"] = "completed";
        result["outcome"] = "no_rational_isomorphism";
        result["verification"] = "exact_residue_field_obstruction";
        result["evidence"] = "exact_residue_field_obstruction";
        result["diagnostic"] = "The rational and quadratic residue-field multisets have different square classes or multiplicities.";
        return result;
    }
    const auto choices = conjugation(*to, request);
    const auto image = interpolate(context, target, *right, *from, *to, *mapping, choices);
    result = split_monogenic_isomorphism::verifyGeneratorImage(context, target, *left, *right, image, request);
    details["target_generator_image"] = expressionEntries(context, image);
    details["quadratic_conjugation_flags"] = choices;
    auto matchReport = Json::array();
    for (std::size_t j = 0; j < mapping->size(); ++j)
        matchReport.push_back({{"source_factor", (*mapping)[j].source+1},
            {"target_factor", j+1}, {"scale_magnitude", (*mapping)[j].scale.str()},
            {"conjugated", choices[j]}});
    details["matched_factors"] = std::move(matchReport);
    result.update(details);
    return result;
}

} // namespace quadratic_etale_isomorphism
