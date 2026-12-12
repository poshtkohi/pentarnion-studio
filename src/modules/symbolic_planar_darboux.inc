// Included after rational Sturm root isolation in the exact polynomial module.

Integer slopeIntegerGcd(Integer x, Integer y) {
    x = abs(x);
    y = abs(y);
    while (y != 0) {
        const Integer remainder = x % y;
        x = std::move(y);
        y = remainder;
    }
    return x;
}

std::optional<Rational> reconstructRationalSlope(Ring& ring, const Polynomial& polynomial,
                                                 const Rational& left, const Rational& right,
                                                 const Integer& denominatorBound) {
    // The midpoint is within 1/(2 q^2) of a rational root of denominator q
    // anywhere in the isolating interval. Such a root is a convergent of the
    // midpoint's simple continued fraction.
    const Rational midpoint = (left + right) / 2;
    Integer remainingNumerator = numerator(midpoint), remainingDenominator = denominator(midpoint);
    Integer previousNumerator = 0, numeratorConvergent = 1;
    Integer previousDenominator = 1, denominatorConvergent = 0;
    while (remainingDenominator != 0) {
        ring.context.tick();
        Integer term = remainingNumerator / remainingDenominator;
        Integer remainder = remainingNumerator % remainingDenominator;
        if (remainder < 0) {
            --term;
            remainder += remainingDenominator;
        }
        remainingNumerator = std::move(remainingDenominator);
        remainingDenominator = std::move(remainder);
        Integer nextNumerator = term * numeratorConvergent + previousNumerator;
        Integer nextDenominator = term * denominatorConvergent + previousDenominator;
        if (nextDenominator > denominatorBound) break;
        const Rational candidate = Rational(nextNumerator) / nextDenominator;
        if (left < candidate && candidate < right && atPoint(ring, polynomial, candidate) == 0)
            return candidate;
        previousNumerator = std::move(numeratorConvergent);
        numeratorConvergent = std::move(nextNumerator);
        previousDenominator = std::move(denominatorConvergent);
        denominatorConvergent = std::move(nextDenominator);
    }
    return {};
}

struct RationalSlopes {
    std::vector<Rational> roots;
    std::size_t realRootCount = 0;
};

RationalSlopes rationalSlopes(Ring& ring, const Polynomial& polynomial) {
    if (constantPolynomial(polynomial)) return {};
    const auto monic = ring.monic(polynomial);
    if (degree(monic.rbegin()->first) == 1)
        return {{monic.contains(Monomial{}) ? -monic.at(Monomial{}) : Rational(0)}, 1};

    // Clearing primitive rational denominators in a monic polynomial gives
    // the smallest positive integer leading coefficient. The rational root
    // theorem bounds every reduced candidate denominator by this coefficient.
    Integer denominatorBound = 1;
    for (const auto& [monomial, coefficient] : monic) {
        (void)monomial;
        const Integer denominatorHere = denominator(coefficient);
        denominatorBound = (denominatorBound / slopeIntegerGcd(denominatorBound, denominatorHere)) *
            denominatorHere;
        if (boost::multiprecision::msb(denominatorBound) >= 120)
            throw Error(7, "The rational slope denominator bound exceeds 120 bits.");
    }
    const auto bits = 2u * static_cast<unsigned>(boost::multiprecision::msb(denominatorBound)) + 3u;
    const auto report = isolateReal(ring, polynomial, bits, 242);
    RationalSlopes result;
    result.realRootCount = report.at("real_root_count").get<std::size_t>();
    for (const auto& interval : report.at("root_intervals")) {
        const Rational left(interval.at("left").get<std::string>());
        const Rational right(interval.at("right").get<std::string>());
        if (auto root = reconstructRationalSlope(ring, polynomial, left, right, denominatorBound))
            result.roots.push_back(std::move(*root));
    }
    return result;
}

struct PlanarDarbouxLine {
    Polynomial form;
    Polynomial cofactor;
};

PlanarDarbouxLine verifyPlanarFactor(Ring& ring, const std::vector<Polynomial>& field, Polynomial form) {
    const auto derivative = lieDerivative(ring, form, field);
    auto division = ring.divide(derivative, {form});
    const auto& cofactor = division.quotients.front();
    if (!division.remainder.empty() || ring.multiply(form, cofactor) != derivative ||
        (!cofactor.empty() && degree(cofactor.rbegin()->first) != 1))
        throw Error(4, "A recovered Darboux factor failed its exact cofactor verification.");
    return {std::move(form), std::move(division.quotients.front())};
}

void appendPlanarIntegral(Ring& ring, const std::vector<Polynomial>& field,
                          const Polynomial& numerator, const Polynomial& denominator,
                          const std::vector<int>& powers, Json& output) {
    auto residual = ring.multiply(denominator, lieDerivative(ring, numerator, field));
    ring.addScaled(residual, ring.multiply(numerator, lieDerivative(ring, denominator, field)), {}, -1);
    if (!residual.empty() || denominator.empty() || numerator.empty() ||
        (constantPolynomial(numerator) && constantPolynomial(denominator)))
        throw Error(4, "Exact cofactor-balanced integral verification failed.");

    Json conditions = Json::array();
    if (!constantPolynomial(denominator))
        conditions.push_back({{"relation", "nonzero"}, {"expression", ring.source(denominator)}});
    output.push_back({{"numerator", ring.source(numerator)}, {"denominator", ring.source(denominator)},
                      {"powers", powers}, {"conditions", std::move(conditions)}, {"verified", true}});
}

Json planarBalancedIntegrals(Ring& ring, const std::vector<Polynomial>& field,
                             const std::vector<PlanarDarbouxLine>& factors, int bound) {
    Json integrals = Json::array();
    std::vector<int> powers(factors.size(), 0);
    std::vector<int> degrees;
    for (const auto& factor : factors)
        degrees.push_back(static_cast<int>(degree(factor.form.rbegin()->first)));
    const auto visit = [&](const auto& recurse, std::size_t coordinate, int positive, int negative,
                           int commonPower, bool nonzero) -> void {
        ring.context.tick();
        if (coordinate == powers.size()) {
            if (commonPower != 1) return;
            auto balance = ring.zero();
            for (std::size_t i = 0; i < powers.size(); ++i)
                ring.addScaled(balance, factors[i].cofactor, {}, powers[i]);
            if (!balance.empty()) return;

            auto top = ring.constant(1), bottom = ring.constant(1);
            for (std::size_t i = 0; i < powers.size(); ++i) {
                if (powers[i] > 0)
                    top = ring.multiply(top, ring.power(factors[i].form, static_cast<unsigned>(powers[i])));
                else if (powers[i] < 0)
                    bottom = ring.multiply(bottom, ring.power(factors[i].form, static_cast<unsigned>(-powers[i])));
            }
            appendPlanarIntegral(ring, field, top, bottom, powers, integrals);
            return;
        }
        // Choose the first nonzero power to be positive, giving one
        // representative of each ratio and its reciprocal.
        const auto weight = degrees[coordinate];
        const auto minimum = nonzero ? (negative - bound) / weight : 0;
        for (int power = minimum; power <= (bound - positive) / weight; ++power) {
            powers[coordinate] = power;
            recurse(recurse, coordinate + 1, positive + weight * std::max(0, power),
                    negative + weight * std::max(0, -power),
                    std::gcd(commonPower, std::abs(power)), nonzero || power != 0);
        }
    };
    visit(visit, 0, 0, 0, 0, false);
    return integrals;
}

std::optional<Polynomial> remainingSlopeFactor(Ring& ring, const Polynomial& slope,
                                                const std::vector<Rational>& rationalRoots) {
    auto irreducible = ring.exactQuotient(slope, ring.gcd(slope, ring.derivative(slope, 0)));
    Monomial variable{};
    variable[0] = 1;
    for (const auto& root : rationalRoots) {
        auto linear = ring.constant(-root);
        ring.addTerm(linear, variable, 1);
        irreducible = ring.exactQuotient(std::move(irreducible), linear);
    }
    if (constantPolynomial(irreducible)) return {};
    const auto order = degree(irreducible.rbegin()->first);
    if (order != 2 && order != 3)
        throw Error(4, "The residual planar slope factor could not be certified irreducible.");
    // A quadratic or cubic with no rational root is irreducible over Q.
    // Homogenize it so its algebraic directions contribute one Q-factor.
    auto factor = ring.zero();
    for (const auto& [exponents, coefficient] : ring.monic(irreducible)) {
        Monomial homogeneous{};
        homogeneous[0] = static_cast<std::uint8_t>(order - exponents[0]);
        homogeneous[1] = exponents[0];
        ring.addTerm(factor, homogeneous, coefficient);
    }
    return factor;
}

Json planarDarbouxLines(Ring& ring, const Json& request) {
    const auto field = ring.polynomials(request.at("entries"));
    if (ring.context.complex() || ring.context.approximate() || ring.ids.size() != 2 || field.size() != 2)
        throw Error(1, "planar_darboux_lines needs two exact rational components and two real variables.");
    for (const auto& component : field)
        for (const auto& [monomial, coefficient] : component) {
            (void)coefficient;
            if (degree(monomial) != 2)
                throw Error(1, "The complete line search requires a homogeneous quadratic field.");
        }
    const auto setting = request.find("integral_degree");
    if (setting != request.end() && (!setting->is_number_integer() || *setting < 1 || *setting > 12))
        throw Error(1, "The power-product integral degree bound must be an integer in 1..12.");
    const auto limit = setting == request.end() ? 6 : setting->get<int>();

    // In the chart y=s*x, the line derivative is Q(1,s)-s*P(1,s).
    // The missing projective direction x=0 is checked separately.
    auto slopesPolynomial = ring.zero();
    bool vertical = true;
    for (const auto& [monomial, coefficient] : field[0]) {
        Monomial slope{};
        slope[0] = static_cast<std::uint8_t>(monomial[1] + 1);
        ring.addTerm(slopesPolynomial, slope, -coefficient);
        if (monomial[1] == 2) vertical = false;
    }
    for (const auto& [monomial, coefficient] : field[1]) {
        Monomial slope{};
        slope[0] = monomial[1];
        ring.addTerm(slopesPolynomial, slope, coefficient);
    }

    Monomial xExponent{}, yExponent{};
    xExponent[0] = yExponent[1] = 1;
    auto x = ring.zero(), y = ring.zero();
    ring.addTerm(x, xExponent, 1);
    ring.addTerm(y, yExponent, 1);
    const bool radial = slopesPolynomial.empty();
    const auto slopes = radial ? RationalSlopes{} : rationalSlopes(ring, slopesPolynomial);
    std::vector<PlanarDarbouxLine> lines;
    if (vertical || radial) lines.push_back(verifyPlanarFactor(ring, field, x));
    if (radial) {
        lines.push_back(verifyPlanarFactor(ring, field, y));
        if (lines[0].cofactor != lines[1].cofactor)
            throw Error(4, "The radial Darboux family must have one common cofactor.");
    } else {
        for (const auto& slope : slopes.roots) {
            auto form = y;
            ring.addScaled(form, x, {}, -slope);
            lines.push_back(verifyPlanarFactor(ring, field, std::move(form)));
        }
    }

    std::vector<Polynomial> entries;
    Json families = Json::array(), integrals = Json::array(), integralFactors = Json::array();
    for (const auto& line : lines) {
        entries.push_back(line.form);
        entries.push_back(line.cofactor);
        if (!radial)
            families.push_back({{"basis_rows", {entries.size() / 2}}, {"cofactor", ring.source(line.cofactor)},
                {"cofactor_zero", line.cofactor.empty()}, {"arbitrary_constant_shift", line.cofactor.empty()}});
    }
    if (radial) {
        const auto& cofactor = lines.front().cofactor;
        families.push_back({{"basis_rows", {1, 2}}, {"cofactor", ring.source(cofactor)},
                            {"cofactor_zero", cofactor.empty()}, {"arbitrary_constant_shift", cofactor.empty()},
                            {"projective_linear_family", true}});
        appendPlanarIntegral(ring, field, y, x, {-1, 1}, integrals);
    } else {
        auto factors = lines;
        if (auto irreducible = remainingSlopeFactor(ring, slopesPolynomial, slopes.roots))
            factors.push_back(verifyPlanarFactor(ring, field, std::move(*irreducible)));
        for (const auto& factor : factors)
            integralFactors.push_back({{"form", ring.source(factor.form)}, {"cofactor", ring.source(factor.cofactor)},
                                       {"degree", degree(factor.form.rbegin()->first)}});
        integrals = planarBalancedIntegrals(ring, field, factors, limit);
    }

    auto answer = result(ring, entries, "exact_residual_verified", "complete_for_declared_scope");
    answer["rows"] = lines.size();
    answer["columns"] = 2;
    answer["evidence"] = "exact_identity_checked";
    answer["slope_polynomial"] = ring.source(slopesPolynomial);
    answer["slope_variable"] = ring.ids.front();
    answer["vertical_direction"] = vertical || radial;
    answer["all_line_directions"] = radial;
    answer["finite_slope_real_count"] = radial ? Json() : Json(slopes.realRootCount);
    answer["finite_rational_slopes"] = Json::array();
    for (const auto& root : slopes.roots) answer["finite_rational_slopes"].push_back(root.str());
    answer["families"] = std::move(families);
    answer["integral_degree"] = limit;
    answer["integral_factors"] = std::move(integralFactors);
    answer["rational_integrals"] = std::move(integrals);
    if (radial) {
        answer["radial_integral_family"] = lines.front().cofactor.empty()
            ? "All homogeneous rational expressions are first integrals of the zero field."
            : "A homogeneous numerator and denominator of the same degree give a rational first integral.";
    }
    answer["scope"] =
        "Degree-one Darboux forms up to nonzero rational scaling for fixed homogeneous planar quadratic fields. "
        "A zero cofactor also permits any constant shift. The radial case gives an entire rational projective family. "
        "Coprime homogeneous rational first integrals factor over Q into powers of the vertical form and the "
        "homogenized irreducible slope factors. Cofactor balance therefore gives the full bounded homogeneous "
        "search, up to nonzero scalar, powers, and reciprocal. Each numerator and denominator degree is "
        "at most the stated bound. The radial case describes the family and includes a verified representative ratio.";
    if (lines.empty()) {
        const auto count = answer.at("rational_integrals").size();
        const auto message = "Rational linear directions: 0. Homogeneous rational integral representatives: " +
            std::to_string(count) + '.';
        answer["text"] = message;
        answer["latex"] = "\\text{" + message + '}';
    }
    return answer;
}

