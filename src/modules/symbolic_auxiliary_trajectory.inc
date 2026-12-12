
bool usesIndeterminates(const Polynomial& polynomial, std::size_t first, std::size_t last) {
    return std::any_of(polynomial.begin(), polynomial.end(), [&](const auto& term) {
        return std::any_of(term.first.begin() + first, term.first.begin() + last, [](auto n) { return n != 0; });
    });
}

Polynomial specializeAuxiliaries(Ring& ring, const Polynomial& polynomial, std::size_t offset,
                                 std::span<const Rational> initials) {
    auto out = ring.zero();
    for (const auto& [exponents, coefficient] : polynomial) {
        auto projected = exponents;
        auto value = coefficient;
        for (std::size_t i = 0; i < initials.size(); ++i) {
            const auto exponent = exponents[offset + i];
            if (!exponent) continue;
            value *= scalarPower(ring, initials[i], exponent);
            checkCoefficient(value);
            projected[offset + i] = 0;
        }
        ring.addTerm(out, projected, value);
    }
    return out;
}

class RationalTrajectoryPullback {
public:
    RationalTrajectoryPullback(Ring& ring, const std::vector<Polynomial>& field,
                               const std::vector<Ring::Fraction>& trajectory)
        : ring_(ring), denominator_(ring.constant(1)) {
        for (std::size_t state = 0; state < trajectory.size(); ++state) {
            std::uint8_t power = 0;
            for (const auto& component : field)
                for (const auto& [exponents, coefficient] : component) {
                    (void)coefficient;
                    power = std::max(power, exponents[state]);
                }
            maxPowers_.push_back(power);
            auto factor = ring.power(trajectory[state].denominator, power);
            denominator_ = ring.multiply(denominator_, factor);
            factors_.push_back({{0, std::move(factor)}});
        }
    }

    Polynomial numerator(const Polynomial& polynomial, const std::vector<Ring::Fraction>& trajectory) {
        auto out = ring_.zero();
        for (const auto& [exponents, coefficient] : polynomial) {
            auto projected = exponents;
            std::fill_n(projected.begin(), trajectory.size(), std::uint8_t{0});
            auto term = ring_.zero();
            ring_.addTerm(term, projected, coefficient);
            for (std::size_t state = 0; state < trajectory.size(); ++state) {
                const auto power = exponents[state];
                auto& factors = factors_[state];
                auto factor = factors.find(power);
                if (factor == factors.end()) {
                    auto a = ring_.power(trajectory[state].numerator, power);
                    auto b = ring_.power(trajectory[state].denominator, maxPowers_[state] - power);
                    factor = factors.emplace(power, ring_.multiply(a, b)).first;
                }
                term = ring_.multiply(term, factor->second);
            }
            ring_.addScaled(out, term, {}, 1);
        }
        return out;
    }

    const Polynomial& denominator() const { return denominator_; }

private:
    Ring& ring_;
    Polynomial denominator_;
    std::vector<std::uint8_t> maxPowers_;
    std::vector<std::map<unsigned, Polynomial>> factors_;
};

Json verifyAuxiliaryTrajectory(Ring& ring, const Json& request) {
    const auto states = request.value("state_count", std::size_t{0});
    const auto auxiliaries = request.value("aux_count", std::size_t{0});
    const auto relationCount = request.value("relation_count", std::size_t{0});
    if (!states || states > 4 || !auxiliaries || auxiliaries > 4 || states + auxiliaries > ring.ids.size() ||
        !relationCount || relationCount > 8 || ring.context.complex())
        throw Error(1, "Use 1..4 real states, 1..4 real auxiliaries and 1..8 relations, listing states, auxiliaries, then parameters.");
    const auto field = ring.polynomials(request.at("entries"));
    const auto supplied = request.find("rhs");
    if (field.size() != states || supplied == request.end() || !supplied->is_array() ||
        supplied->size() != 2 * (states + auxiliaries) + relationCount)
        throw Error(1, "Supply the state field as input and rhs=[auxiliary RHS;relations as zero polynomials;trajectory;auxiliary initials;state initials].");
    const auto& data = *supplied;
    if (std::any_of(field.begin(), field.end(), [&](const auto& p) { return usesIndeterminates(p, states, states + auxiliaries); }))
        throw Error(1, "The original polynomial field may depend on states and parameters only.");
    const auto readAuxPolynomial = [&](std::size_t index) {
        auto p = ring.polynomial(data.at(index));
        if (usesIndeterminates(p, 0, states))
            throw Error(1, "Auxiliary equations, relations and expressions may depend only on auxiliaries and parameters.");
        return p;
    };

    std::vector<Polynomial> auxiliaryField(ring.ids.size(), ring.zero());
    for (std::size_t i = 0; i < auxiliaries; ++i) auxiliaryField[states + i] = readAuxPolynomial(i);
    std::vector<Polynomial> relations;
    for (std::size_t i = 0; i < relationCount; ++i) relations.push_back(readAuxPolynomial(auxiliaries + i));
    const auto relationsBasis = groebner(ring, relations).generators;
    if (std::any_of(relationsBasis.begin(), relationsBasis.end(), constantPolynomial))
        throw Error(1, "The auxiliary relations generate the unit ideal and admit no consistent initial point.");

    std::vector<Ring::Fraction> trajectory;
    Json rationalComponents = Json::array();
    for (std::size_t i = 0; i < states; ++i) {
        auto f = ring.fraction(ring.graph(data.at(auxiliaries + relationCount + i)));
        if (usesIndeterminates(f.numerator, 0, states) || usesIndeterminates(f.denominator, 0, states))
            throw Error(1, "A trajectory component may use auxiliaries and parameters only.");
        ring.context.condition("nonzero", ring.expression(f.denominator));
        rationalComponents.push_back({{"numerator", ring.source(f.numerator)}, {"denominator", ring.source(f.denominator)}});
        trajectory.push_back(std::move(f));
    }
    const auto readInitial = [&](std::size_t start, std::size_t count) {
        std::vector<Rational> values;
        for (std::size_t i = 0; i < count; ++i) {
            const auto p = ring.polynomial(data.at(start + i));
            if (!constantPolynomial(p)) throw Error(1, "Auxiliary and state initial values must be exact rational constants.");
            values.push_back(constantCoefficient(p));
        }
        return values;
    };
    const auto firstInitial = auxiliaries + relationCount + states;
    const auto auxiliaryInitial = readInitial(firstInitial, auxiliaries);
    const auto stateInitial = readInitial(firstInitial + auxiliaries, states);
    const auto atInitial = [&](const Polynomial& p) {
        return specializeAuxiliaries(ring, p, states, auxiliaryInitial);
    };

    bool relationsInitiallyHold = true;
    bool idealPreserved = true;
    Json relationResiduals = Json::array();
    Json relationInitialResiduals = Json::array();
    for (const auto& relation : relations) {
        auto derivative = lieDerivative(ring, relation, auxiliaryField);
        auto reduced = ring.divide(std::move(derivative), relationsBasis).remainder;
        auto initial = atInitial(relation);
        idealPreserved &= reduced.empty();
        relationsInitiallyHold &= initial.empty();
        relationResiduals.push_back(ring.source(reduced));
        relationInitialResiduals.push_back(ring.source(initial));
    }
    // The core also records exclusions from evaluation before canonical
    // cancellation, so inspect those as well as the reduced denominators.
    bool invalidInitialDomain = false;
    bool initialGuardUnresolved = false;
    auto guards = ring.context.conditions();
    Json conditions = Json::array();
    for (const auto& condition : guards) {
        auto p = ring.fromGraph(expressionGraph(ring.context, condition.expression));
        if (usesIndeterminates(p, 0, states))
            throw Error(1, "A state-dependent domain guard needs explicit transport before an auxiliary trajectory can be checked.");
        const bool mentionsAuxiliary = usesIndeterminates(p, states, states + auxiliaries);
        const auto specialized = mentionsAuxiliary ? atInitial(p) : p;
        if (constantPolynomial(specialized)) {
            const auto value = constantCoefficient(specialized);
            if (condition.relation == "nonnegative") invalidInitialDomain |= value < 0;
            else if (condition.relation == "nonzero") invalidInitialDomain |= value == 0;
            else invalidInitialDomain |= value <= 0;
        } else if (mentionsAuxiliary) {
            initialGuardUnresolved = true;
        }
        conditions.push_back({{"relation", condition.relation}, {"expression", ring.source(p)}});
    }
    bool stateInitiallyHolds = true;
    Json stateInitialResiduals = Json::array();
    for (std::size_t i = 0; i < states; ++i) {
        auto denominator = atInitial(trajectory[i].denominator);
        auto residual = atInitial(trajectory[i].numerator);
        ring.addScaled(residual, denominator, {}, -stateInitial[i]);
        if (denominator.empty()) invalidInitialDomain = true;
        stateInitiallyHolds &= residual.empty();
        stateInitialResiduals.push_back(ring.source(residual));
    }

    RationalTrajectoryPullback pullback(ring, field, trajectory);
    std::vector<Polynomial> residuals;
    for (std::size_t i = 0; i < states; ++i) {
        const auto& y = trajectory[i];
        auto numerator = ring.multiply(y.denominator, lieDerivative(ring, y.numerator, auxiliaryField));
        ring.addScaled(numerator, ring.multiply(y.numerator, lieDerivative(ring, y.denominator, auxiliaryField)), {}, -1);
        auto residual = ring.multiply(numerator, pullback.denominator());
        ring.addScaled(residual, ring.multiply(ring.multiply(y.denominator, y.denominator),
                                              pullback.numerator(field[i], trajectory)), {}, -1);
        residuals.push_back(ring.divide(std::move(residual), relationsBasis).remainder);
    }
    const bool residualsVanish = std::all_of(residuals.begin(), residuals.end(),
                                             [](const Polynomial& p) { return p.empty(); });
    const bool verified = idealPreserved && relationsInitiallyHold && stateInitiallyHolds &&
        !invalidInitialDomain && !initialGuardUnresolved && residualsVanish;
    auto answer = result(ring, residuals, verified ? "exact_residual_verified" : "unknown");
    answer["verified"] = verified;
    answer["evidence"] = verified ? "exact_identity_checked" : "unchecked";
    answer["ideal_preserved"] = idealPreserved;
    answer["initial_relation_residuals"] = std::move(relationInitialResiduals);
    answer["initial_relations_satisfied"] = relationsInitiallyHold;
    answer["initial_states_satisfied"] = stateInitiallyHolds;
    answer["ode_residuals_in_ideal"] = residualsVanish;
    answer["initial_state_residuals"] = std::move(stateInitialResiduals);
    answer["relation_derivative_remainders"] = std::move(relationResiduals);
    answer["initial_domain"] = invalidInitialDomain ? "excluded" : initialGuardUnresolved ? "unresolved" : "satisfied_on_parameter_domain";
    answer["trajectory"] = std::move(rationalComponents);
    answer["trajectory_domain"] = std::move(conditions);
    answer["text"] = verified ? "The supplied rational trajectory satisfies the ODE and initial data on its stated domain."
                               : "The supplied trajectory did not receive an exact certificate. See the residuals, initial data and domain details.";
    answer["search_scope"] =
        "Checks a supplied rational ansatz in a polynomial auxiliary differential system. The certificate holds along solutions of that auxiliary IVP while the retained domain guards hold. No existence interval or general ansatz search is inferred.";
    return answer;
}

