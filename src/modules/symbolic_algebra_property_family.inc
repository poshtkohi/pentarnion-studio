// Included in the exact rational polynomial module.
namespace algebra_property_family {

using Table = std::vector<Polynomial>;

Polynomial commonDenominator(Ring& ring, const std::vector<Ring::Fraction>& entries) {
    auto denominator = ring.constant(1);
    for (const auto& entry : entries) {
        const auto common = ring.gcd(denominator, entry.denominator);
        denominator = ring.monic(ring.multiply(ring.exactQuotient(denominator, common), entry.denominator));
    }
    return denominator;
}

class Family {
public:
    Family(Ring& ring, std::size_t dimension, Table coefficients)
        : ring_(ring), dimension_(dimension), coefficients_(std::move(coefficients)) {}

    Polynomial identity(std::string_view property) {
        auto common = ring_.zero();
        for (std::size_t left = 0; left < dimension_; ++left) {
            for (std::size_t right = 0; right < dimension_; ++right) {
                for (std::size_t output = 0; output < dimension_; ++output) {
                    if (property == "commutative") {
                        auto defect = coefficient(left, right, output);
                        ring_.addScaled(defect, coefficient(right, left, output), {}, -1);
                        common = ring_.gcd(std::move(common), std::move(defect));
                        if (constantPolynomial(common) && !common.empty()) return common;
                        continue;
                    }
                    for (std::size_t middle = 0; middle < dimension_; ++middle) {
                        auto defect = associator(left, middle, right, output);
                        if (property == "alternative") {
                            auto rightDefect = defect;
                            ring_.addScaled(defect, associator(middle, left, right, output), {}, 1);
                            ring_.addScaled(rightDefect, associator(left, right, middle, output), {}, 1);
                            common = ring_.gcd(std::move(common), std::move(rightDefect));
                        } else if (property == "flexible") {
                            ring_.addScaled(defect, associator(right, middle, left, output), {}, 1);
                        }
                        common = ring_.gcd(std::move(common), std::move(defect));
                        if (constantPolynomial(common) && !common.empty()) return common;
                    }
                }
            }
        }
        return common;
    }

private:
    const Polynomial& coefficient(std::size_t left, std::size_t right, std::size_t output) const {
        return coefficients_[output * dimension_ * dimension_ + left * dimension_ + right];
    }

    Polynomial associator(std::size_t left, std::size_t middle, std::size_t right, std::size_t output) {
        auto result = ring_.zero();
        for (std::size_t basis = 0; basis < dimension_; ++basis) {
            ring_.addScaled(result, ring_.multiply(coefficient(left, middle, basis), coefficient(basis, right, output)), {}, 1);
            ring_.addScaled(result, ring_.multiply(coefficient(middle, right, basis), coefficient(left, basis, output)), {}, -1);
        }
        return result;
    }

    Ring& ring_;
    std::size_t dimension_;
    Table coefficients_;
};

Json condition(ScalarContext& budget, const Json& request) {
    if (budget.complex() || budget.approximate())
        throw Error(1, "A symbolic algebra family requires exact real table entries.");
    const auto& property = conditional::text(request.at("property"));
    if (!predicate::algebraFamilyProperty(property))
        throw Error(1, "A symbolic algebra family can test commutative, associative, alternative or flexible.");
    const auto dimension = request.at("dimension").get<std::size_t>();
    const auto& entries = request.at("entries");
    if (dimension < 1 || dimension > 5 || !entries.is_array() || entries.size() != dimension * dimension * dimension)
        throw Error(1, "Use an exact multiplication table with d rows and d squared columns, for d from 1 to 5.");

    // Keep parsing and simplification assumptions local so they cannot leak into sibling predicates.
    ScalarContext context(false, [&](std::size_t units) { budget.tick(units); });
    Ring ring(context, {{"variables", {conditional::text(request.at("parameter"))}}});
    auto readFraction = [&](const Expr& expression) {
        if (context.approximate() || !context.exact(expression))
            throw Error(1, "The multiplication table needs exact rational functions of its declared real parameter.");
        return ring.fraction(expressionGraph(context, expression));
    };

    auto guards = request.value("conditions", Json::array());
    conditional::validateSlot(context, {{"entry", "0"}, {"guards", guards}});
    for (const auto& guard : guards) {
        const auto expression = context.parse(conditional::text(guard.at("expression")));
        (void)readFraction(expression);
        context.condition(conditional::text(guard.at("relation")), expression);
    }
    std::vector<Ring::Fraction> fractions;
    fractions.reserve(entries.size());
    for (const auto& entry : entries) fractions.push_back(readFraction(context.parse(conditional::text(entry))));

    const auto denominator = commonDenominator(ring, fractions);
    if (!constantPolynomial(denominator)) context.condition("nonzero", ring.expression(denominator));
    guards = Json::array();
    for (const auto& guard : context.conditions()) {
        (void)readFraction(guard.expression);
        guards.push_back({{"relation", guard.relation}, {"expression", context.source(guard.expression)}});
    }
    Table coefficients;
    coefficients.reserve(fractions.size());
    for (const auto& entry : fractions)
        coefficients.push_back(ring.multiply(entry.numerator, ring.exactQuotient(denominator, entry.denominator)));

    // After clearing the shared denominator, Q[t] gcd preserves the simultaneous zeros
    // of all coefficient defects. The original domain guards remain on that equality.
    Family family(ring, dimension, std::move(coefficients));
    Json slot = {{"entry", ring.source(family.identity(property))}, {"guards", std::move(guards)}};
    conditional::validateSlot(context, slot);
    return {{"condition", {{"op", "eq"}, {"slot", std::move(slot)}}}};
}

} // namespace algebra_property_family
