// Exact classification in the power bases of split commutative algebras.
namespace split_monogenic_isomorphism {
using quadratic_field::Rational;
constexpr std::string_view scope = "rational_split_monogenic";
constexpr std::string_view indeterminate = "penta_monogenic_generator";

struct Factor {
    Rational root;
    std::size_t length;
};

struct PowerBasis {
    Vector unit;
    Vector generator;
    Matrix powers;
    Vector relation;
    std::vector<Factor> factors;
};

Vector inferUnit(ScalarContext& context, const Table& table) {
    const auto n = table.dimension();
    Kernel equations(context, n + 1);
    for (std::size_t input = 0; input < n; ++input) {
        for (const bool onLeft : {true, false}) {
            std::vector<Row> rows(n);
            for (std::size_t j = 0; j < n; ++j)
                for (const auto& term : onLeft ? table.product(j, input) : table.product(input, j))
                    coefficient(context, rows[term.output], j, term.value, false);
            coefficient(context, rows[input], n, context.integer(1), true);
            insertRows(equations, std::move(rows));
        }
    }
    for (auto row : equations.basis()) {
        if (context.isZero(row.back())) continue;
        const auto scale = row.back();
        row.pop_back();
        for (auto& value : row) value = context.div(value, scale);
        return row;
    }
    return {};
}

Matrix matrixFromColumns(const std::vector<Vector>& columns) {
    Matrix matrix(columns.front().size());
    for (const auto& column : columns)
        for (std::size_t i = 0; i < matrix.size(); ++i) matrix[i].push_back(column[i]);
    return matrix;
}

Vector evaluate(ScalarContext& context, const Table& table, const Vector& unit,
                const Vector& generator, const Vector& coefficients) {
    Vector result(table.dimension(), context.integer(0));
    for (auto coefficient = coefficients.rbegin(); coefficient != coefficients.rend(); ++coefficient) {
        result = table.multiply(generator, result);
        for (std::size_t i = 0; i < result.size(); ++i)
            result[i] = context.add(result[i], context.mul(*coefficient, unit[i]));
    }
    return result;
}

bool associativeCommutative(ScalarContext& context, const Table& table) {
    const auto n = table.dimension();
    const auto equal = [&](const Vector& left, const Vector& right) {
        for (std::size_t i = 0; i < n; ++i)
            if (!context.equal(left[i], right[i])) return false;
        return true;
    };
    std::vector<Vector> basis, products;
    for (std::size_t i = 0; i < n; ++i) basis.push_back(basisVector(context, n, i));
    for (const auto& left : basis)
        for (const auto& right : basis) products.push_back(table.multiply(left, right));
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j) {
            if (!equal(products[i*n+j], products[j*n+i])) return false;
            for (std::size_t k = 0; k < n; ++k)
                if (!equal(table.multiply(products[i*n+j], basis[k]),
                           table.multiply(basis[i], products[j*n+k]))) return false;
        }
    return true;
}

std::optional<PowerBasis> trial(ScalarContext& context, const Table& table, const Vector& unit,
                                const Vector& generator) {
    const auto n = table.dimension();
    Kernel span(context, n);
    std::vector<Vector> powers;
    auto power = unit;
    for (std::size_t i = 0; i < n; ++i) {
        Row row;
        for (std::size_t k = 0; k < n; ++k) coefficient(context, row, k, power[k], false);
        if (!span.insert(std::move(row))) return std::nullopt;
        powers.push_back(power);
        power = table.multiply(power, generator);
    }
    auto basis = matrixFromColumns(powers);
    auto coefficients = context.linearSolve(basis, matrixFromColumns({power}));
    Vector relation;
    for (const auto& row : coefficients) relation.push_back(context.neg(row.front()));
    relation.push_back(context.integer(1));
    verifyEquation(context, evaluate(context, table, unit, generator, relation),
                   Vector(n, context.integer(0)));
    return PowerBasis{unit, generator, std::move(basis), std::move(relation), {}};
}

std::optional<PowerBasis> discover(ScalarContext& context, const Table& table, const Vector& unit) {
    const auto n = table.dimension();
    for (std::size_t i = 0; i < n; ++i)
        if (auto basis = trial(context, table, unit, basisVector(context, n, i))) return basis;
    // In a split monogenic algebra, generation fails only on linear
    // hyperplanes where two residues coincide or a local derivative vanishes.
    // Each hyperplane meets this rational moment curve at most n-1 times.
    const auto badSamples = (n - 1) * (n*(n-1)/2 + n);
    for (std::size_t t = 1; t <= badSamples + 1; ++t) {
        const auto point = context.integer(static_cast<int>(t));
        Vector generator(n, context.integer(1));
        for (std::size_t i = 1; i < n; ++i) generator[i] = context.mul(generator[i-1], point);
        if (auto basis = trial(context, table, unit, generator)) return basis;
    }
    return {};
}

Rational exact(ScalarContext& context, const Expr& expr) {
    return quadratic_field::rationalFromGraph(expressionGraph(context, expr));
}

Json exactFactors(ScalarContext& context, const PowerBasis& basis) {
    const auto x = context.variable(indeterminate);
    auto polynomial = context.integer(0);
    for (auto entry = basis.relation.rbegin(); entry != basis.relation.rend(); ++entry)
        polynomial = context.add(context.mul(polynomial, x), *entry);
    auto result = executePolynomials(context,
        {{"entries", {context.source(polynomial)}}, {"variables", {indeterminate}}}, "polynomial_factor");
    if (!result) throw Error(4, "The monogenic factorization action was unavailable.");
    return std::move(*result);
}

bool factor(ScalarContext& context, PowerBasis& basis) {
    const auto result = exactFactors(context, basis);
    const auto& factors = result.at("entries");
    const auto& lengths = result.at("multiplicities");
    std::size_t dimension = 0;
    for (std::size_t i = 0; i < factors.size(); ++i) {
        const auto value = context.parse(factors[i].get_ref<const std::string&>());
        const auto derivative = context.diff(value, std::string(indeterminate));
        if (!context.symbols(derivative).empty() || context.isZero(derivative)) return false;
        const auto constant = context.substitute(value, {{std::string(indeterminate), context.integer(0)}});
        const auto root = exact(context, context.div(context.neg(constant), derivative));
        const auto length = lengths[i].get<std::size_t>();
        basis.factors.push_back({root, length});
        dimension += length;
    }
    if (dimension + 1 != basis.relation.size())
        throw Error(4, "The certified local factors did not have the full algebra dimension.");
    std::sort(basis.factors.begin(), basis.factors.end(), [](const Factor& a, const Factor& b) {
        if (a.length != b.length) return a.length < b.length;
        return a.root < b.root;
    });
    return true;
}

std::vector<std::size_t> lengths(const PowerBasis& basis) {
    std::vector<std::size_t> result;
    for (const auto& factor : basis.factors) result.push_back(factor.length);
    return result;
}

Json factors(const PowerBasis& basis) {
    auto result = Json::array();
    for (const auto& factor : basis.factors)
        result.push_back({{"root", factor.root.str()}, {"length", factor.length},
                          {"substitution_parameter_count", factor.length-1}});
    return result;
}

int binomial(std::size_t n, std::size_t k) {
    int result = 1;
    for (std::size_t i = 1; i <= k; ++i) result = result * static_cast<int>(n-i+1) / static_cast<int>(i);
    return result;
}

std::vector<std::size_t> selectedFactors(const Json& request, const PowerBasis& source,
                                        const PowerBasis& target) {
    std::vector<std::size_t> selection;
    const auto count = target.factors.size();
    if (!request.contains("factor_order")) {
        for (std::size_t i = 0; i < count; ++i) selection.push_back(i);
        return selection;
    }
    const auto& raw = request.at("factor_order");
    if (!raw.is_array() || raw.size() != count)
        throw Error(1, "Provide one source factor index per target factor.");
    std::set<std::size_t> used;
    for (std::size_t i = 0; i < count; ++i) {
        if (!raw[i].is_number_integer())
            throw Error(1, "The factor order must contain one-based integer indices.");
        const auto index = raw[i].get<std::size_t>();
        if (index < 1 || index > count || !used.insert(index).second ||
            source.factors[index - 1].length != target.factors[i].length)
            throw Error(1, "The factor order must permute matching local lengths.");
        selection.push_back(index - 1);
    }
    return selection;
}

Vector localImage(ScalarContext& context, const Factor& source, const Json& request,
                  std::size_t row, std::size_t width) {
    Vector image{context.rational(source.root.str())};
    if (!request.contains("local_jets")) {
        for (std::size_t k = 1; k < source.length; ++k) image.push_back(context.integer(k == 1));
        return image;
    }
    const auto& values = request.at("local_jets");
    for (std::size_t k = 1; k <= width; ++k) {
        auto value = readRational(context, values[row * width + k - 1]);
        if (k < source.length) {
            if (k == 1 && context.isZero(value))
                throw Error(1, "The linear jet coefficient must be nonzero for every nonreduced factor.");
            image.push_back(std::move(value));
        } else if (!context.isZero(value)) {
            throw Error(1, "Jet coefficients beyond a local truncation must be zero.");
        }
    }
    return image;
}

Vector buildGeneratorImage(ScalarContext& context, const Table& table, const PowerBasis& source,
                           const PowerBasis& target, const Json& request) {
    const auto n = table.dimension();
    const auto width = lengths(target).back() - 1;
    if (request.contains("local_jets")) {
        const auto& raw = request.at("local_jets");
        if (!width || !raw.is_array() || raw.size() != width * target.factors.size() ||
            request.value("local_jet_rows", target.factors.size()) != target.factors.size() ||
            request.value("local_jet_columns", width) != width)
            throw Error(1, "The jet matrix needs one row per target factor and one column per possible jet order.");
    }
    const auto chosen = selectedFactors(request, source, target);
    Matrix taylor, rhs;
    for (std::size_t i = 0; i < target.factors.size(); ++i) {
        const auto& factor = target.factors[i];
        const auto root = context.rational(factor.root.str());
        const auto image = localImage(context, source.factors[chosen[i]], request, i, width);
        for (std::size_t order = 0; order < factor.length; ++order) {
            auto& row = taylor.emplace_back();
            for (std::size_t power = 0; power < n; ++power)
                row.push_back(power < order ? context.integer(0) :
                    context.mul(context.integer(binomial(power, order)),
                                context.pow(root, static_cast<int>(power-order))));
            rhs.push_back({image[order]});
        }
    }
    Vector coordinates;
    for (const auto& coefficient : context.linearSolve(taylor, rhs)) coordinates.push_back(coefficient.front());
    return evaluate(context, table, target.unit, target.generator, coordinates);
}

Json verifyGeneratorImage(ScalarContext& context, const Table& target, const PowerBasis& sourceBasis,
                          const PowerBasis& targetBasis, const Vector& image, const Json& request) {
    const auto n = target.dimension();
    verifyEquation(context, evaluate(context, target, targetBasis.unit, image, sourceBasis.relation),
                   Vector(n, context.integer(0)));
    std::vector<Vector> powers{targetBasis.unit};
    for (std::size_t i = 1; i < n; ++i) powers.push_back(target.multiply(powers.back(), image));
    Matrix identity;
    for (std::size_t i = 0; i < n; ++i) identity.push_back(basisVector(context, n, i));
    const auto inverse = context.linearSolve(sourceBasis.powers, identity);
    auto map = Vector(n*n, context.integer(0));
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j)
            for (std::size_t k = 0; k < n; ++k)
                map[i*n+j] = context.add(map[i*n+j], context.mul(powers[k][i], inverse[k][j]));
    auto candidate = request;
    candidate["point"] = expressionEntries(context, map);
    candidate["source"]["unit"] = expressionEntries(context, sourceBasis.unit);
    candidate["target"]["unit"] = expressionEntries(context, targetBasis.unit);
    auto result = verifyIsomorphism(context, candidate);
    if (result.at("outcome") != "certified_isomorphism")
        throw Error(4, "The generator image failed independent multiplication verification.");
    return result;
}

Json classify(ScalarContext& context, const Json& request) {
    const auto& a = request.at("source");
    const auto& b = request.at("target");
    const auto n = a.at("dimension").get<std::size_t>();
    if (n != b.at("dimension").get<std::size_t>()) return verifyIsomorphism(context, request);
    if (!n || n > 8 || context.complex() || context.approximate() || !context.conditions().empty() ||
        a.at("coefficient_domain") != "rational" || b.at("coefficient_domain") != "rational")
        throw Error(1, "The split monogenic scope requires exact rational tables of dimensions 1 through 8.");
    if (request.contains("max_nodes")) throw Error(1, "max_nodes applies to signed permutations.");

    Json result{{"execution", "partial"}, {"representation", "split_monogenic_classification"},
        {"search_scope", scope}, {"outcome", "unresolved"}, {"verification", "unresolved"},
        {"coverage", "outside_certified_class"}, {"source_algebra_id", a.at("algebra_id")},
        {"target_algebra_id", b.at("algebra_id")}, {"conditions", Json::array()}};
#ifndef PENTA_HAVE_FLINT
    result["diagnostic"] = "The split monogenic scope requires the optional exact FLINT factorization backend.";
    return result;
#endif
    const Table source(context, a), target(context, b);
    auto sourceUnit = readIsomorphismUnit(context, a, n), targetUnit = readIsomorphismUnit(context, b, n);
    if (sourceUnit.empty()) sourceUnit = inferUnit(context, source);
    if (targetUnit.empty()) targetUnit = inferUnit(context, target);
    if (sourceUnit.empty() || targetUnit.empty() ||
        !associativeCommutative(context, source) || !associativeCommutative(context, target)) {
        result["diagnostic"] = "The split monogenic scope requires unital, associative and commutative tables.";
        return result;
    }
    checkIsomorphismUnit(context, source, sourceUnit);
    checkIsomorphismUnit(context, target, targetUnit);
    auto left = discover(context, source, sourceUnit);
    auto right = discover(context, target, targetUnit);
    if (!left || !right || !factor(context, *left) || !factor(context, *right)) {
        result["diagnostic"] = "The input did not yield two certified split monogenic presentations.";
        return result;
    }
    const auto sourceLengths = lengths(*left);
    const auto targetLengths = lengths(*right);
    Json details{{"classification_method", "rational_power_basis_and_local_jet_matching"},
        {"search_scope", scope}, {"coverage", "all_rational_linear_isomorphisms"},
        {"source_local_lengths", sourceLengths}, {"target_local_lengths", targetLengths},
        {"source_relation_coefficients", expressionEntries(context, left->relation)},
        {"target_relation_coefficients", expressionEntries(context, right->relation)},
        {"source_power_generator", expressionEntries(context, left->generator)},
        {"target_power_generator", expressionEntries(context, right->generator)},
        {"source_local_factors", factors(*left)}, {"target_local_factors", factors(*right)},
        {"automorphism_rule", "Permute equal-length factors; independently substitute each local generator by a truncated rational polynomial with constant coefficient zero and nonzero linear coefficient."}};
    if (sourceLengths != targetLengths) {
        result.update(details);
        result["execution"] = "completed";
        result["outcome"] = "no_rational_isomorphism";
        result["verification"] = "exact_local_length_obstruction";
        result["evidence"] = "exact_local_length_obstruction";
        result["diagnostic"] = "The certified local factors have different dimension multisets.";
        return result;
    }
    const auto generatorImage = buildGeneratorImage(context, target, *left, *right, request);
    result = verifyGeneratorImage(context, target, *left, *right, generatorImage, request);
    details["target_generator_image"] = expressionEntries(context, generatorImage);
    result.update(details);
    return result;
}
} // namespace split_monogenic_isomorphism
