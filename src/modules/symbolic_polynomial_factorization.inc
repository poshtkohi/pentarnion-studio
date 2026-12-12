// Included after the rational polynomial and FLINT transport helpers.

void requireBoundedFactorInput(Ring& ring,const Polynomial& polynomial,std::size_t variableLimit=4,unsigned degreeLimit=32) {
    if (ring.context.complex() || ring.context.approximate() || ring.ids.size() > variableLimit)
        throw Error(1, "Exact rational polynomial factorization exceeds its coefficient domain or variable limit of "+
                       std::to_string(variableLimit)+".");
    if (polynomial.size() > 256)
        throw Error(7, "This polynomial operation supports at most 256 input terms.");
    for (const auto& [monomial, coefficient] : polynomial) {
        ring.context.tick();
        if(degree(monomial)>degreeLimit)
            throw Error(7,"This polynomial operation supports total degree at most "+std::to_string(degreeLimit)+".");
        const Integer magnitude = boost::multiprecision::abs(numerator(coefficient));
        if (boost::multiprecision::msb(magnitude) >= 1024 ||
            boost::multiprecision::msb(denominator(coefficient)) >= 1024)
            throw Error(7, "This polynomial operation supports coefficient numerators and denominators of at most 1024 bits.");
    }
}

struct PolynomialFactor {
    Polynomial value;
    unsigned multiplicity;
};

#ifdef PENTA_HAVE_FLINT
struct FlintPolynomialFactors {
    const fmpq_mpoly_ctx_struct* const context;
    fmpq_mpoly_factor_t value;

    explicit FlintPolynomialFactors(const fmpq_mpoly_ctx_struct* owner) : context(owner) {
        fmpq_mpoly_factor_init(value, context);
    }
    FlintPolynomialFactors(const FlintPolynomialFactors&) = delete;
    FlintPolynomialFactors& operator=(const FlintPolynomialFactors&) = delete;
    ~FlintPolynomialFactors() { fmpq_mpoly_factor_clear(value, context); }
};
#endif

std::vector<PolynomialFactor> factorWithFlint(Ring& ring,const Polynomial& polynomial,bool squareFreeOnly,
                                               unsigned degreeLimit=32) {
#ifdef PENTA_HAVE_FLINT
    FlintRationalPolynomials transport(ring.ids.size());
    transport.set(ring, 0, polynomial);
    FlintPolynomialFactors factors(transport.context);
    ring.context.tick();
    const bool found = (squareFreeOnly
        ? fmpq_mpoly_factor_squarefree(factors.value, &transport.values[0], transport.context)
        : fmpq_mpoly_factor(factors.value, &transport.values[0], transport.context)) != 0;
    ring.context.tick();
    if (!found) throw Error(7, "FLINT did not resolve the polynomial decomposition.");
    const auto count = fmpq_mpoly_factor_length(factors.value, transport.context);
    if (count < 1 || count > static_cast<slong>(degreeLimit))
        throw Error(4, "FLINT returned a factor count outside the declared polynomial degree bound.");

    std::vector<PolynomialFactor> result;
    std::map<unsigned, Polynomial> squareFreeGroups;
    for (slong i = 0; i < count; ++i) {
        ring.context.tick();
        fmpq_mpoly_factor_get_base(&transport.values[1], factors.value, i, transport.context);
        auto factor = transport.get(ring, 1);
        const auto exponent = fmpq_mpoly_factor_get_exp_si(factors.value, i, transport.context);
        if (constantPolynomial(factor) || exponent < 1 || exponent > static_cast<slong>(degreeLimit))
            throw Error(4, "FLINT returned a constant factor or an invalid multiplicity.");
        factor = ring.monic(factor);
        const auto multiplicity = static_cast<unsigned>(exponent);
        if (squareFreeOnly) {
            const auto group = squareFreeGroups.find(multiplicity);
            if (group == squareFreeGroups.end()) squareFreeGroups.emplace(multiplicity, std::move(factor));
            else group->second = ring.multiply(group->second, factor);
        } else {
            result.push_back({std::move(factor), multiplicity});
        }
    }
    for (auto& [multiplicity, value] : squareFreeGroups)
        result.push_back({std::move(value), multiplicity});
    return result;
#else
    (void)ring;
    (void)polynomial;
    (void)squareFreeOnly;
    (void)degreeLimit;
    throw Error(4, "Polynomial factorization and multivariate square-free decomposition require the optional native FLINT backend.");
#endif
}

Json renderPolynomialFactorization(Ring& ring, Json report, const Names& names, std::string_view method) {
    const auto& factors = report.at("entries");
    const auto& multiplicities = report.at("multiplicities");
    const auto unit = ring.context.rational(report.at("unit").get_ref<const std::string&>());
    auto text = ring.context.plain(unit, names);
    auto latex = ring.context.latex(unit, names);
    for (std::size_t i = 0; i < factors.size(); ++i) {
        const auto value = ring.context.parse(factors.at(i).get_ref<const std::string&>());
        const auto multiplicity = multiplicities.at(i).get<unsigned>();
        text += " * (" + ring.context.plain(value, names) + ")";
        latex += "\\,\\left(" + ring.context.latex(value, names) + "\\right)";
        if (multiplicity != 1) {
            text += "^" + std::to_string(multiplicity);
            latex += "^{" + std::to_string(multiplicity) + "}";
        }
    }
    report["factor_count"] = factors.size();
    report["method"] = method;
    report["text"] = std::move(text);
    report["latex"] = std::move(latex);
    report["evidence"] = "exact_factor_product_checked";
    return report;
}

Json polynomialFactorization(Ring& ring, const Polynomial& input, bool squareFreeOnly, const Names& names) {
    if (input.empty()) throw Error(1, "The zero polynomial has no finite factor decomposition.");
    if (squareFreeOnly && ring.ids.size() == 1)
        return renderPolynomialFactorization(ring, squareFree(ring, input), names, "native_exact_square_free");
    requireBoundedFactorInput(ring, input);
    const auto unit = input.rbegin()->second;
    auto factors = constantPolynomial(input) ? std::vector<PolynomialFactor>{}
                                             : factorWithFlint(ring, input, squareFreeOnly);
    std::sort(factors.begin(), factors.end(), [](const auto& a, const auto& b) {
        if (a.multiplicity != b.multiplicity) return a.multiplicity < b.multiplicity;
        return a.value < b.value;
    });
    std::vector<Polynomial> bases;
    auto multiplicities = Json::array();
    auto recomposed = ring.constant(unit);
    for (auto& factor : factors) {
        ring.context.tick();
        if (std::find(bases.begin(), bases.end(), factor.value) != bases.end())
            throw Error(4, "The polynomial decomposition repeated a normalized factor.");
        recomposed = ring.multiply(recomposed, ring.power(factor.value, factor.multiplicity));
        bases.push_back(std::move(factor.value));
        multiplicities.push_back(factor.multiplicity);
    }
    if (recomposed != input)
        throw Error(4, "The exact polynomial factor product did not reconstruct the input.");
    auto report = result(ring, bases, "algebraic_certificate_verified", "complete_for_declared_scope");
    report["unit"] = unit.str();
    report["multiplicities"] = std::move(multiplicities);
    report["classification_source"] = factors.empty() ? "constant_polynomial" : "flint";
    return renderPolynomialFactorization(ring, std::move(report), names,
        factors.empty() ? "constant_polynomial" : squareFreeOnly ? "flint_square_free" : "flint_factorization");
}

Json principalPrimary(Ring& ring, const Json& request) {
    const auto& entries = request.at("entries");
    if (!entries.is_array() || entries.size() != 1)
        throw Error(1, "A principal ideal takes one exact rational polynomial generator.");
    const auto input = ring.polynomial(entries.front());
    requireBoundedFactorInput(ring, input);
    if (!ring.context.conditions().empty())
        throw Error(1, "Principal ideal decomposition requires an unconditional polynomial over Q.");

    const bool zero = input.empty();
    const bool unit = !zero && constantPolynomial(input);
    const Rational scale = zero ? Rational(1) : input.rbegin()->second;
    const auto monic = ring.monic(input);
    auto radical = ring.constant(zero ? 0 : 1);
    auto rows = Json::array(), multiplicities = Json::array();
    bool isRadical = true;
    if (zero) {
        // The coefficient polynomial ring is a domain, so (0) is prime.
        rows = Json::array({"0", "0"});
    } else if (!unit) {
        auto factors = factorWithFlint(ring, input, false);
        std::sort(factors.begin(), factors.end(), [](const auto& a, const auto& b) { return a.value < b.value; });
        auto reconstructed = ring.constant(scale);
        for (std::size_t i = 0; i < factors.size(); ++i) {
            ring.context.tick();
            const auto& factor = factors[i];
            if (i != 0 && factor.value == factors[i - 1].value)
                throw Error(4, "The principal-ideal decomposition repeated a normalized prime factor.");
            const auto primary = ring.power(factor.value, factor.multiplicity);
            reconstructed = ring.multiply(reconstructed, primary);
            radical = ring.multiply(radical, factor.value);
            rows.push_back(ring.source(factor.value));
            rows.push_back(ring.source(primary));
            multiplicities.push_back(factor.multiplicity);
            isRadical = isRadical && factor.multiplicity == 1;
        }
        if (reconstructed != input)
            throw Error(4, "The powered generators did not reconstruct the exact input polynomial.");
        // In the UFD Q[X], membership in (p^m) fixes a lower bound m
        // on the p-adic valuation, so the intersection equals (input).
    }

    auto report = status("exact_primary_intersection_checked", "complete_for_declared_scope");
    const auto count = rows.size() / 2;
    report.update(Json{{"representation", "rational_principal_primary_decomposition"},
        {"evidence", "exact_primary_intersection_checked"}, {"outcome", zero ? "zero_ideal" : unit ? "unit_ideal" : "decomposed"},
        {"classification_source", zero || unit ? "polynomial_ring_exact_arithmetic" : "flint_irreducible_factors"},
        {"certificate_rule", "unique_factorization_prime_valuations"},
        {"rows", count}, {"columns", 2}, {"entries", std::move(rows)}, {"component_count", count},
        {"multiplicities", std::move(multiplicities)}, {"is_radical", isRadical ? 1 : 0},
        {"monic_generator", ring.source(monic)}, {"generator_scale", scale.str()},
        {"radical_generator", ring.source(radical)}, {"conditions", Json::array()},
        {"text", zero ? "The zero ideal is prime in the declared rational polynomial ring." :
                 unit ? "A nonzero rational constant generates the unit ideal." :
                 "The verified product of primary powers generates their intersection over the rationals."}});
    return report;
}

Json multivariatePolynomialGcd(Ring& ring, const Polynomial& left, const Polynomial& right) {
    requireBoundedFactorInput(ring, left);
    requireBoundedFactorInput(ring, right);
    auto common = ring.zero();
    auto leftCofactor = ring.zero();
    auto rightCofactor = ring.zero();
    std::string_view method = "zero_input";
    if (left.empty() || right.empty()) {
        common = ring.monic(left.empty() ? right : left);
        if (!common.empty()) {
            leftCofactor = ring.exactQuotient(left, common);
            rightCofactor = ring.exactQuotient(right, common);
        }
    } else {
#ifdef PENTA_HAVE_FLINT
        auto native = checkedFlintGcdCofactors(ring, left, right);
        common = ring.monic(native.common);
        const auto multiplier = native.common.rbegin()->second;
        ring.addScaled(leftCofactor, native.left, {}, multiplier);
        ring.addScaled(rightCofactor, native.right, {}, multiplier);
        method = "flint_exact_gcd";
#else
        throw Error(4, "Multivariate rational polynomial GCD requires the optional native FLINT backend.");
#endif
    }
    if (ring.multiply(common, leftCofactor) != left || ring.multiply(common, rightCofactor) != right)
        throw Error(4, "The normalized GCD did not reconstruct both polynomials with its exact cofactors.");
    auto report = result(ring, {common}, "algebraic_certificate_verified", "complete_for_declared_scope");
    report["left_cofactor"] = ring.source(leftCofactor);
    report["right_cofactor"] = ring.source(rightCofactor);
    report["method"] = method;
    report["evidence"] = "exact_cofactors_checked";
    return report;
}
