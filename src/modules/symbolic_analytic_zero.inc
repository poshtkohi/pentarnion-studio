// Lower exact real sine/cosine and principal square roots to indeterminates.
// The relations used below hold pointwise wherever the source is defined,
// including at zeros of square roots. A nonzero remainder is inconclusive.
class AnalyticAtoms {
public:
    struct Circle { std::string sine, cosine; };
    struct Root { std::string id; Json radicand; };

    explicit AnalyticAtoms(std::set<std::string> reserved) : reserved_(std::move(reserved)) {}

    bool lower(Json& node) {
        const auto kind = node.at("kind").get<std::string>();
        if (kind == "rational") return true;
        if (kind == "symbol") {
            free_.insert(node.at("id").get<std::string>());
            return true;
        }
        if (kind != "call") return false;
        const auto name = node.at("name").get<std::string>();
        auto& args = node.at("args");
        if ((name == "sin" || name == "cos") && args.size() == 1) {
            const auto argument = args.at(0).dump();
            auto [where, inserted] = circles_.try_emplace(argument);
            if (inserted) where->second = {nextId(), nextId()};
            const auto& circle = where->second;
            node = {{"kind", "symbol"}, {"id", name == "sin" ? circle.sine : circle.cosine}};
            return true;
        }
        if (name == "sqrt" && args.size() == 1) {
            const auto key = args.at(0).dump();
            if (const auto found = rootIds_.find(key); found != rootIds_.end()) {
                node = {{"kind", "symbol"}, {"id", found->second}};
                return true;
            }
            auto radicand = args.at(0);
            if (!lower(radicand)) return false;
            const auto id = nextId();
            rootIds_.emplace(key, id);
            roots_.push_back({id, std::move(radicand)});
            node = {{"kind", "symbol"}, {"id", id}};
            return true;
        }
        if (name != "add" && name != "mul" && name != "neg" && name != "pow" && name != "div")
            return false;
        return std::all_of(args.begin(), args.end(), [this](Json& argument) { return lower(argument); });
    }

    std::vector<std::string> variables() const {
        // Place a root before every indeterminate used by its radicand in lex order.
        std::vector<std::string> ids;
        for (auto it = roots_.rbegin(); it != roots_.rend(); ++it) ids.push_back(it->id);
        for (const auto& [argument, circle] : circles_) {
            (void)argument;
            ids.push_back(circle.cosine);
            ids.push_back(circle.sine);
        }
        ids.insert(ids.end(), free_.begin(), free_.end());
        return ids;
    }

    const auto& roots() const { return roots_; }
    const auto& circles() const { return circles_; }

private:
    std::string nextId() {
        std::string id;
        do {
            id = "_analytic_zero_" + std::to_string(++serial_);
        } while (!reserved_.insert(id).second);
        return id;
    }

    std::set<std::string> reserved_, free_;
    std::map<std::string, Circle> circles_;
    std::map<std::string, std::string> rootIds_;
    std::vector<Root> roots_;
    std::size_t serial_ = 0;
};

Polynomial analyticVariable(Ring& ring, const std::string& id) {
    return ring.fromGraph({{"kind", "symbol"}, {"id", id}});
}

std::optional<Rational> rationalProportion(const Polynomial& a, const Polynomial& b) {
    if (a.empty() || a.size() != b.size()) return {};
    const Rational proportion = a.begin()->second / b.begin()->second;
    if (!std::equal(a.begin(), a.end(), b.begin(), [&](const auto& left, const auto& right) {
            return left.first == right.first && left.second == proportion * right.second;
        })) return {};
    return proportion;
}

std::optional<Rational> rationalRoot(const Rational& value) {
    if (value <= 0) return {};
    const Integer numeratorRoot = sqrt(numerator(value));
    const Integer denominatorRoot = sqrt(denominator(value));
    if (numeratorRoot*numeratorRoot != numerator(value) ||
        denominatorRoot*denominatorRoot != denominator(value)) return {};
    return Rational(numeratorRoot) / denominatorRoot;
}

// If two radicands, or one radicand and a product, are proportional by a
// positive rational square, their principal roots have the corresponding
// positive scaling. Testing the relation in the rational quotient handles
// algebraically equivalent expressions as well as structurally shared ones.
void addPrincipalRootRelations(Ring& ring, const std::vector<Polynomial>& roots,
                               const std::vector<Ring::Fraction>& radicands,
                               std::vector<Polynomial>& relations) {
    const auto originals = relations;
    const auto addRelation = [&](std::size_t target, const Polynomial& rootProduct,
                                 const Ring::Fraction& radicandProduct) {
        if (relations.size() >= maxGenerators) return;
        const auto& radicand = radicands[target];
        const auto left = ring.divide(ring.multiply(radicand.numerator, radicandProduct.denominator), originals).remainder;
        const auto right = ring.divide(ring.multiply(radicandProduct.numerator, radicand.denominator), originals).remainder;
        const auto proportion = rationalProportion(left, right);
        if (!proportion) return;
        const auto scale = rationalRoot(*proportion);
        if (!scale) return;
        auto relation = roots[target];
        ring.addScaled(relation, rootProduct, {}, -*scale);
        relations.push_back(std::move(relation));
    };
    for (std::size_t i = 0; i < roots.size(); ++i) {
        for (std::size_t j = 0; j < i; ++j) {
            addRelation(i, roots[j], radicands[j]);
            const auto product = ring.multiply(roots[i], roots[j]);
            const Ring::Fraction radicandProduct{
                ring.multiply(radicands[i].numerator, radicands[j].numerator),
                ring.multiply(radicands[i].denominator, radicands[j].denominator)};
            for (std::size_t k = 0; k < roots.size(); ++k)
                if (k != i && k != j) addRelation(k, product, radicandProduct);
        }
    }
}

// Reduce at each arithmetic operation and use a common factored denominator.
// Multiplying identical denominators at every addition would grow the degree
// with the number of summands even when their poles and orders are the same.
class AnalyticFractions {
public:
    AnalyticFractions(Ring& ring, const std::vector<Polynomial>& basis) : ring_(ring), basis_(basis) {}

    Ring::Fraction read(const Json& graph) {
        auto result = lower(graph);
        return {std::move(result.numerator), multiplyFactors(ring_.constant(1), result.denominator)};
    }

private:
    using Factors = std::map<std::size_t, unsigned>;
    struct Fraction { Polynomial numerator; Factors denominator; };

    Polynomial product(const Polynomial& a, const Polynomial& b) {
        return ring_.divide(ring_.multiply(a, b), basis_).remainder;
    }

    Polynomial multiplyFactors(Polynomial value, const Factors& factors) {
        for (const auto& [index, count] : factors)
            for (unsigned n = 0; n < count; ++n) value = product(value, factors_.at(index));
        return value;
    }

    Fraction add(Fraction a, Fraction b) {
        for (const auto& [factor, count] : b.denominator) {
            auto& present = a.denominator[factor];
            if (count > present) {
                a.numerator = multiplyFactors(std::move(a.numerator), {{factor, count-present}});
                present = count;
            }
        }
        for (const auto& [factor, count] : a.denominator) {
            const auto old = b.denominator.find(factor);
            const auto present = old == b.denominator.end() ? 0u : old->second;
            if (count > present)
                b.numerator = multiplyFactors(std::move(b.numerator), {{factor, count-present}});
        }
        ring_.addScaled(a.numerator, b.numerator, {}, 1);
        return a;
    }

    Fraction multiply(Fraction a, const Fraction& b) {
        for (const auto& [factor, count] : b.denominator) a.denominator[factor] += count;
        a.numerator = product(a.numerator, b.numerator);
        return a;
    }

    Fraction invert(const Fraction& value) {
        if (value.numerator.empty()) throw Error(2, "An exact analytic denominator is identically zero.");
        const Rational scale = Rational(1) / value.numerator.rbegin()->second;
        auto numerator = multiplyFactors(ring_.constant(scale), value.denominator);
        const auto monic = ring_.monic(value.numerator);
        if (monic == ring_.constant(1)) return {std::move(numerator), {}};
        const auto found = std::find(factors_.begin(), factors_.end(), monic);
        const auto index = static_cast<std::size_t>(found-factors_.begin());
        if (found == factors_.end()) factors_.push_back(monic);
        return {std::move(numerator), {{index, 1}}};
    }

    Fraction power(Fraction base, int exponent) {
        if (exponent < 0) base = invert(base);
        auto result = Fraction{ring_.constant(1), {}};
        for (auto n = static_cast<unsigned>(std::abs(exponent)); n > 0; n /= 2) {
            if (n % 2 == 1) result = multiply(std::move(result), base);
            if (n > 1) base = multiply(base, base);
        }
        return result;
    }

    Fraction lower(const Json& graph) {
        ring_.context.tick();
        if (graph.at("kind") != "call")
            return {ring_.divide(ring_.fromGraph(graph), basis_).remainder, {}};
        const auto& args = graph.at("args");
        const auto name = graph.at("name").get<std::string>();
        if ((name == "add" || name == "mul") && !args.empty()) {
            auto result = lower(args.front());
            for (std::size_t i = 1; i < args.size(); ++i)
                result = name == "add" ? add(std::move(result), lower(args.at(i)))
                                       : multiply(std::move(result), lower(args.at(i)));
            return result;
        }
        if (name == "pow" && args.size() == 2 && args.at(1).at("kind") == "rational" &&
            args.at(1).at("denominator") == "1") {
            const auto n = std::stoi(args.at(1).at("numerator").get<std::string>());
            return power(lower(args.front()), n);
        }
        if (name == "neg" && args.size() == 1)
            return multiply(lower(args.front()), Fraction{ring_.constant(-1), {}});
        if (name == "div" && args.size() == 2)
            return multiply(lower(args.front()), invert(lower(args.back())));
        throw Error(1, "This operation is outside exact analytic rational reduction.");
    }

    Ring& ring_;
    const std::vector<Polynomial>& basis_;
    std::vector<Polynomial> factors_;
};

bool analyticRationalZero(ScalarContext& context, const Expr& input) {
    auto graph = expressionGraph(context, input);
    auto reserved = context.symbols(input);
    const auto conditions = context.conditions();
    for (const auto& condition : conditions) {
        const auto symbols = context.symbols(condition.expression);
        reserved.insert(symbols.begin(), symbols.end());
    }
    AnalyticAtoms atoms(std::move(reserved));
    if (!atoms.lower(graph)) return false;
    std::vector<Json> guardGraphs;
    for (const auto& condition : conditions) {
        auto guard = expressionGraph(context, condition.expression);
        if (!atoms.lower(guard)) return false;
        guardGraphs.push_back(std::move(guard));
    }
    if (atoms.roots().empty() && atoms.circles().empty()) return false;
    const auto variables = atoms.variables();
    if (variables.size() > maxVariables) return false;
    Ring ring(context, Json{{"variables", variables}, {"order", "lex"}});
    std::vector<Polynomial> relations, roots;
    std::vector<Ring::Fraction> radicands;
    for (const auto& [argument, circle] : atoms.circles()) {
        (void)argument;
        auto unit = ring.power(analyticVariable(ring, circle.sine), 2);
        ring.addScaled(unit, ring.power(analyticVariable(ring, circle.cosine), 2), {}, 1);
        ring.addScaled(unit, ring.constant(1), {}, -1);
        relations.push_back(std::move(unit));
    }
    for (const auto& root : atoms.roots()) {
        roots.push_back(analyticVariable(ring, root.id));
        radicands.push_back(ring.fraction(root.radicand));
        const auto& [num, den] = radicands.back();
        auto square = ring.multiply(ring.power(roots.back(), 2), den);
        ring.addScaled(square, num, {}, -1);
        relations.push_back(std::move(square));
    }
    addPrincipalRootRelations(ring, roots, radicands, relations);
    const auto basis = groebner(ring, relations);
    const auto unit = ring.constant(1);
    if (std::find(basis.generators.begin(), basis.generators.end(), unit) != basis.generators.end())
        throw Error(2, "The exact analytic relations have no admissible domain.");
    AnalyticFractions fractions(ring, basis.generators);
    const auto [numerator, denominator] = fractions.read(graph);
    if (denominator.empty()) throw Error(2, "An exact analytic denominator is identically zero.");

    for (std::size_t i = 0; i < conditions.size(); ++i) {
        const auto [top, bottom] = fractions.read(guardGraphs[i]);
        if (bottom.empty()) throw Error(2, "An exact analytic guard has an identically zero denominator.");
        const auto& relation = conditions[i].relation;
        if (relation == "nonzero" && top.empty())
            throw Error(2, "An exact analytic expression cannot satisfy its nonzero guard.");
        if (relation == "positive" || relation == "nonnegative") {
            const auto constant = rationalProportion(top, bottom);
            if ((top.empty() && relation == "positive") || (constant && *constant < 0))
                throw Error(2, "An exact analytic expression cannot satisfy its sign guard.");
        }
    }
    return numerator.empty();
}
