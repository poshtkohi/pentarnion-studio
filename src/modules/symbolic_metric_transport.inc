// Exact substitutions between coordinate rings, with explicit domain checks.
RationalFunction compose(ParameterField& source, ParameterField& target, const RationalFunction& value,
                         const std::vector<RationalFunction>& map) {
    if (!value.fraction) return value;
    const auto evaluate = [&](const Polynomial& polynomial) {
        RationalFunction sum;
        for (const auto& [powers, coefficient] : polynomial) {
            RationalFunction term{coefficient, {}};
            for (std::size_t i = 0; i < map.size(); ++i) {
                auto power = powers[i];
                auto factor = map[i];
                for (; power != 0; power /= 2) {
                    if (power % 2 == 1) term = target.multiply(term, factor);
                    if (power > 1) factor = target.multiply(factor, factor);
                }
            }
            sum = target.add(sum, term);
        }
        return sum;
    };
    const auto fraction = source.toFraction(value);
    const auto denominator = evaluate(fraction.denominator);
    if (denominator == RationalFunction{})
        throw Error(2, "The substitution lies entirely in an excluded denominator locus.");
    return target.multiply(evaluate(fraction.numerator), target.reciprocal(denominator));
}

Matrix readColumn(ParameterField& field, const Json& entries, std::size_t n) {
    if (!entries.is_array() || entries.size() != n)
        throw Error(1, "A metric chart or path must supply one expression per coordinate.");
    Matrix values(n, 1);
    for (std::size_t i = 0; i < n; ++i)
        values(i,0) = field.fromFraction(readRationalFunction(field.ring, entries.at(i)));
    return values;
}

Matrix transpose(const Matrix& input) {
    Matrix output(input.columns, input.rows);
    for (std::size_t i = 0; i < input.rows; ++i)
        for (std::size_t j = 0; j < input.columns; ++j) output(j,i) = input(i,j);
    return output;
}

void preserveDomain(ParameterField& source, ParameterField& target,
                    const std::vector<RationalFunction>& map,
                    const std::vector<Condition>& guards) {
    for (const auto& guard : guards) {
        auto& context = source.ring.context;
        const auto names = context.symbols(guard.expression);
        if (names.empty() || !std::all_of(names.begin(), names.end(), [&](const auto& name) {
                return std::find(source.ring.ids.begin(), source.ring.ids.end(), name) != source.ring.ids.end();
            })) continue;
        std::optional<RationalFunction> rational;
        try {
            const auto expression = expressionGraph(context, guard.expression);
            rational = source.fromFraction(source.ring.fraction(expression));
        } catch (const Error& error) {
            if (error.status != 1) throw;
        }
        if (rational) {
            const auto pulled = compose(source, target, *rational, map);
            context.condition(guard.relation, context.parse(target.source(pulled)));
        } else {
            Substitutions substitutions;
            for (std::size_t i = 0; i < map.size(); ++i)
                substitutions.emplace(source.ring.ids[i], context.parse(target.source(map[i])));
            context.condition(guard.relation, context.substitute(guard.expression, substitutions));
        }
    }
}

Json conditionsFor(Ring& ring) {
    auto conditions = Json::array();
    const auto all = ring.context.conditions();
    for (const auto& condition : all) {
        const auto names = ring.context.symbols(condition.expression);
        if (std::all_of(names.begin(), names.end(), [&](const auto& name) {
                return std::find(ring.ids.begin(), ring.ids.end(), name) != ring.ids.end();
            }))
            conditions.push_back({{"relation", condition.relation},
                                  {"expression", ring.context.source(condition.expression)}});

    }
    return conditions;
}

void transport(ParameterField& source, const Matrix& metric, const Matrix& gamma,
               const Json& request, Json& report) {
    auto& context = source.ring.context;
    const auto n = metric.rows;
    const std::string parameter = request.at("parameter").get<std::string>();
    if (std::find(source.ring.ids.begin(), source.ring.ids.end(), parameter) != source.ring.ids.end())
        throw Error(1, "Use a fresh parameter for the curve.");
    Ring curveRing(context, {{"variables", {parameter}}});
    ParameterField curve{curveRing};
    const auto guards = context.conditions();
    const auto path = readColumn(curve, request.at("path"), n);
    preserveDomain(source, curve, path.entries, guards);
    std::vector<RationalFunction> tangent;
    tangent.reserve(n);
    for (const auto& component : path.entries) tangent.push_back(derivative(curve, component, 0));

    Matrix along(n,n), generator(n,n);
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j) {
            along(i,j) = compose(source, curve, metric(i,j), path.entries);
            for (std::size_t k = 0; k < n; ++k) {
                if (tangent[k] == RationalFunction{}) continue;
                const auto coefficient = compose(source, curve, gamma(i*n+k,j), path.entries);
                generator(i,j) = difference(curve, generator(i,j), curve.multiply(coefficient, tangent[k]));
            }
        }
    const auto product = quadratic_field::exactProduct(curve, along, generator);
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j)
            verify(curve.add(derivative(curve, along(i,j), 0), curve.add(product(i,j), product(j,i))) ==
                   RationalFunction{}, "Parallel transport failed the exact moving-metric identity.");
    report["matrices"]["path_metric"] = quadratic_field::exactMatrixRepresentation(context, curve, along);
    report["matrices"]["transport_generator"] = quadratic_field::exactMatrixRepresentation(context, curve, generator);
    const auto domain = conditionsFor(curveRing);
    report["matrices"]["path_metric"]["conditions"] = domain;
    report["matrices"]["transport_generator"]["conditions"] = domain;
    report["transport_verified"] = 1;
}


Matrix triangularInverse(ParameterField& source, ParameterField& target, const Matrix& forward) {
    const auto n = forward.rows;
    auto& ring = source.ring;
    Matrix inverse(n,1);
    for (std::size_t axis = 0; axis < n; ++axis) {
        const auto fraction = source.toFraction(forward(axis,0));
        const auto split = [&](const Polynomial& expression) {
            std::array<Polynomial,2> coefficients{ring.zero(), ring.zero()};
            for (const auto& [powers, value] : expression) {
                if (powers[axis] > 1 || std::any_of(powers.begin()+axis+1, powers.end(),
                                                      [](auto power){return power != 0;}))
                    throw Error(1, "Automatic inversion needs a triangular fractional-linear chart. Supply inverse for this map.");
                auto stripped = powers;
                stripped[axis] = 0;
                ring.addTerm(coefficients[powers[axis]], stripped, value);
            }
            const auto evaluate = [&](Polynomial coefficient) {
                return compose(source,target,source.fromFraction({std::move(coefficient),ring.constant(1)}),
                               inverse.entries);
            };
            return std::array<RationalFunction,2>{evaluate(std::move(coefficients[0])),
                                                  evaluate(std::move(coefficients[1]))};
        };
        const auto numerator = split(fraction.numerator);
        const auto denominator = split(fraction.denominator);
        const auto determinant = difference(target, target.multiply(numerator[1],denominator[0]),
                                                     target.multiply(numerator[0],denominator[1]));
        if (determinant == RationalFunction{})
            throw Error(2, "The triangular chart has an identically singular fractional-linear component.");
        const auto y = target.fromFraction(readRationalFunction(target.ring,target.ring.ids[axis]));
        const auto right = difference(target,target.multiply(y,denominator[0]),numerator[0]);
        const auto pivot = difference(target,numerator[1],target.multiply(y,denominator[1]));
        inverse(axis,0) = target.multiply(right,target.reciprocal(pivot));
    }
    return inverse;
}

void chartTransition(ParameterField& source, const Matrix& metric, const Json& request, Json& report) {
    auto& context = source.ring.context;
    const auto n = metric.rows;
    const auto targetNames = request.at("target").get<std::vector<std::string>>();
    if (targetNames.size() != n || std::any_of(targetNames.begin(), targetNames.end(), [&](const auto& name) {
            return std::find(source.ring.ids.begin(), source.ring.ids.end(), name) != source.ring.ids.end();
        }))
        throw Error(1, "Use a separate target coordinate symbol for each source coordinate.");
    if (request.contains("parameter") && std::find(targetNames.begin(), targetNames.end(),
            request.at("parameter").get<std::string>()) != targetNames.end())
        throw Error(1, "The curve parameter must be distinct from the chart coordinates.");
    Ring targetRing(context, {{"variables", targetNames}});
    ParameterField target{targetRing};
    const auto forward = readColumn(source, request.at("chart"), n);
    const auto forwardGuards = context.conditions();
    const auto backward = request.contains("inverse") ? readColumn(target, request.at("inverse"), n) :
                                                         triangularInverse(source, target, forward);
    const auto backwardGuards = context.conditions();
    preserveDomain(source, target, backward.entries, forwardGuards);
    preserveDomain(target, source, forward.entries, backwardGuards);
    for (std::size_t i = 0; i < n; ++i) {
        verify(compose(source, target, forward(i,0), backward.entries) ==
               target.fromFraction(readRationalFunction(targetRing, targetNames[i])),
               "The chart composed with its proposed inverse did not give the target coordinates.");
        verify(compose(target, source, backward(i,0), forward.entries) ==
               source.fromFraction(readRationalFunction(source.ring, source.ring.ids[i])),
               "The inverse composed with its proposed chart did not give the source coordinates.");
    }

    Matrix pulled(n,n), inverseJacobian(n,n);
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j) {
            pulled(i,j) = compose(source, target, metric(i,j), backward.entries);
            inverseJacobian(i,j) = derivative(target, backward(i,0), j);
        }
    const auto chartMetric = quadratic_field::exactProduct(target, transpose(inverseJacobian),
                             quadratic_field::exactProduct(target, pulled, inverseJacobian));
    report["matrices"]["chart_metric"] = quadratic_field::exactMatrixRepresentation(context, target, chartMetric);
    report["matrices"]["chart_inverse"] = quadratic_field::exactMatrixRepresentation(context, target, backward);
    report["matrices"]["chart_inverse_jacobian"] = quadratic_field::exactMatrixRepresentation(context, target, inverseJacobian);
    const auto domain = conditionsFor(targetRing);
    for (const auto* name : {"chart_metric", "chart_inverse", "chart_inverse_jacobian"})
        report["matrices"][name]["conditions"] = domain;
    report["chart_inverse_verified"] = 1;
}
