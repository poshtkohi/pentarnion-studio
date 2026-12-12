// Included in the exact polynomial kernel after Ring.

#ifdef PENTA_HAVE_FLINT
struct FlintRationalPolynomials {
    fmpq_mpoly_ctx_t context;
    fmpq_mpoly_struct values[5];
    fmpq_t coefficient;

    explicit FlintRationalPolynomials(std::size_t variables) {
        fmpq_mpoly_ctx_init(context, static_cast<slong>(variables), ORD_LEX);
        for (auto& value : values) fmpq_mpoly_init(&value, context);
        fmpq_init(coefficient);
    }

    ~FlintRationalPolynomials() {
        fmpq_clear(coefficient);
        for (auto& value : values) fmpq_mpoly_clear(&value, context);
        fmpq_mpoly_ctx_clear(context);
    }

    void set(Ring& ring, std::size_t index, const Polynomial& input) {
        for (const auto& [monomial, value] : input) {
            ring.context.tick();
            std::array<ulong, maxVariables> powers{};
            std::copy(monomial.begin(), monomial.end(), powers.begin());
            if (fmpq_set_str(coefficient, value.str().c_str(), 10) != 0)
                throw Error(4, "Could not transfer an exact coefficient to FLINT.");
            fmpq_mpoly_set_coeff_fmpq_ui(&values[index], coefficient, powers.data(), context);
        }
    }

    Polynomial get(Ring& ring, std::size_t index) {
        auto result = ring.zero();
        const auto size = fmpq_mpoly_length(&values[index], context);
        if (size > 256) throw Error(7, "A rational function cofactor exceeded 256 terms.");
        for (slong i = 0; i < size; ++i) {
            ring.context.tick();
            std::array<ulong, maxVariables> powers{};
            fmpq_mpoly_get_term_exp_ui(powers.data(), &values[index], i, context);
            Monomial monomial{};
            for (std::size_t j = 0; j < ring.ids.size(); ++j) {
                if (powers[j] > maxDegree) throw Error(7, "An exact exponent exceeded the polynomial degree budget.");
                monomial[j] = static_cast<std::uint8_t>(powers[j]);
            }
            fmpq_mpoly_get_term_coeff_fmpq(coefficient, &values[index], i, context);
            const std::unique_ptr<char, decltype(&flint_free)> scalar(
                fmpq_get_str(nullptr, 10, coefficient), &flint_free);
            ring.addTerm(result, monomial, Rational(std::string(scalar.get())));
        }
        return result;
    }
};

struct ExactPolynomialGcd {
    Polynomial common, left, right;
};

ExactPolynomialGcd checkedFlintGcdCofactors(Ring& ring, const Polynomial& left, const Polynomial& right) {
    FlintRationalPolynomials native(ring.ids.size());
    native.set(ring, 0, left);
    native.set(ring, 1, right);
    ring.context.tick();
    const bool resolved = fmpq_mpoly_gcd_cofactors(&native.values[2], &native.values[3], &native.values[4],
                                                &native.values[0], &native.values[1], native.context) != 0;
    ring.context.tick();
    if (!resolved) throw Error(7, "FLINT could not resolve the multivariate polynomial GCD.");
    ExactPolynomialGcd result{native.get(ring, 2), native.get(ring, 3), native.get(ring, 4)};
    if (result.common.empty() || ring.multiply(result.common, result.left) != left ||
        ring.multiply(result.common, result.right) != right)
        throw Error(4, "Multivariate polynomial GCD cofactors failed exact reconstruction.");
    return result;
}
#endif

Ring::Fraction rationalFieldCofactors(Ring& ring, const Ring::Fraction& original) {
    if (original.numerator.size() > 256 || original.denominator.size() > 256)
        throw Error(7, "Rational function numerators and denominators are limited to 256 terms.");
    if (original.numerator.empty() ||
        (original.numerator.size()==1&&original.numerator.begin()->first==Monomial{}) ||
        (original.denominator.size()==1&&original.denominator.begin()->first==Monomial{})) {
        if (original.numerator.empty()) return {ring.zero(),ring.constant(1)};
        return original;
    }
    if (ring.ids.size() == 1) {
        const auto common = ring.gcd(original.numerator, original.denominator);
        return {ring.exactQuotient(original.numerator, common),
                ring.exactQuotient(original.denominator, common)};
    }
#ifdef PENTA_HAVE_FLINT
    auto reduced = checkedFlintGcdCofactors(ring, original.numerator, original.denominator);
    return {std::move(reduced.left), std::move(reduced.right)};
#else
    throw Error(4, "Multivariate rational function fields require the optional native FLINT backend.");
#endif
}

Ring::Fraction canonicalRationalFunction(Ring& ring, const Ring::Fraction& original) {
    if (original.denominator.empty()) throw Error(2, "A rational function has a zero denominator.");
    const auto reduced = rationalFieldCofactors(ring, original);
    if (reduced.denominator.empty()) throw Error(4, "Rational function normalization produced a zero denominator.");
    const Rational scale = Rational(1) / reduced.denominator.rbegin()->second;
    auto top = ring.zero();
    auto bottom = ring.zero();
    ring.addScaled(top, reduced.numerator, {}, scale);
    ring.addScaled(bottom, reduced.denominator, {}, scale);
    if (ring.multiply(original.numerator, bottom) != ring.multiply(top, original.denominator))
        throw Error(4, "Rational function field normalization failed exact cross multiplication.");
    return {std::move(top),std::move(bottom)};
}

void requireRationalFunctionParameters(Ring& ring, std::size_t limit = 4) {
    if (ring.context.approximate() || ring.context.complex() || ring.ids.size() > limit)
        throw Error(1, "Rational function fields require exact real data and 1.." +
                       std::to_string(limit) + " independent parameters.");
#ifndef PENTA_HAVE_FLINT
    if (ring.ids.size()>1) throw Error(4, "Multivariate rational function fields require the optional native FLINT backend.");
#endif
}

Ring::Fraction readRationalFunction(Ring& ring,const Json& entry) {
    auto original=ring.fraction(ring.graph(entry));
    if (original.denominator.empty()) throw Error(2, "A rational function has a zero denominator.");
    ring.context.condition("nonzero",ring.expression(original.denominator));
    return canonicalRationalFunction(ring,original);
}

void checkRationalFunctionExclusions(Ring& ring) {
    const auto guards=ring.context.conditions();
    for (const auto& guard : guards) {
        if (guard.relation!="nonzero") continue;
        try {
            const auto expression=expressionGraph(ring.context,guard.expression);
            if (ring.fraction(expression).numerator.empty())
                throw Error(2,"A rational function has an identically zero source denominator.");
        } catch (const Error& failure) {
            // Constraints from earlier symbolic operations can lie outside Q(parameters).
            if (failure.status!=1) throw;
        }
    }
}

Json rationalField(Ring& ring, const Json& request) {
    requireRationalFunctionParameters(ring);
    const auto rows = request.at("rows").get<std::size_t>();
    const auto columns = request.at("columns").get<std::size_t>();
    const auto& input = request.at("entries");
    if (ring.ids.empty() || ring.ids.size() > 4 || rows == 0 || rows > 16 ||
        columns == 0 || columns > 16 || !input.is_array() || input.size() != rows * columns)
        throw Error(1, "Rational function fields need 1..4 independent real parameters and a 1..16 by 1..16 array.");

    auto report = status("algebraic_certificate_verified", "complete_within_stated_domain_or_search_class");
    report["rows"] = rows;
    report["columns"] = columns;
    report["variables"] = ring.ids;
    report["entries"] = Json::array();
    report["fractions"] = Json::array();
    for (const auto& entry : input) {
        const auto reduced=readRationalFunction(ring,entry);
        const auto numerator=ring.expression(reduced.numerator);
        const auto denominator=ring.expression(reduced.denominator);
        report["fractions"].push_back({{"numerator", ring.context.source(numerator)},
                                        {"denominator", ring.context.source(denominator)}});
        report["entries"].push_back(ring.context.source(ring.context.div(numerator, denominator)));
    }
    checkRationalFunctionExclusions(ring);
    report["coefficient_domain"]="rational_function_field";
    report["evidence"]="exact_identity_checked";
    return report;
}

struct RationalFunction {
    Rational constant{};
    std::optional<Ring::Fraction> fraction{};
    bool operator==(const RationalFunction& other) const {
        if (!fraction||!other.fraction) return !fraction&&!other.fraction&&constant==other.constant;
        return fraction->numerator==other.fraction->numerator&&fraction->denominator==other.fraction->denominator;
    }
};

struct ParameterField {
    Ring& ring;

    RationalFunction fromFraction(Ring::Fraction fraction) {
        if (fraction.numerator.empty()) return {};
        if (fraction.numerator.size()==1&&fraction.numerator.begin()->first==Monomial{}&&
            fraction.denominator==ring.constant(1))
            return {fraction.numerator.begin()->second,{}};
        return {0,std::move(fraction)};
    }

    Ring::Fraction toFraction(const RationalFunction& value) {
        if (value.fraction) return *value.fraction;
        return {ring.constant(value.constant),ring.constant(1)};
    }

    RationalFunction add(const RationalFunction& left,const RationalFunction& right) {
        if (!left.fraction&&!right.fraction) {
            Rational result=left.constant+right.constant;
            checkCoefficient(result);
            return {std::move(result),{}};
        }
        if (left==RationalFunction{}) return right;
        if (right==RationalFunction{}) return left;
        const auto a=toFraction(left),b=toFraction(right);
        auto top=ring.multiply(a.numerator,b.denominator);
        ring.addScaled(top,ring.multiply(a.denominator,b.numerator),{},1);
        return fromFraction(canonicalRationalFunction(ring,{std::move(top),ring.multiply(a.denominator,b.denominator)}));
    }

    RationalFunction multiply(const RationalFunction& left,const RationalFunction& right) {
        if (!left.fraction&&!right.fraction) {
            Rational result=left.constant*right.constant;
            checkCoefficient(result);
            return {std::move(result),{}};
        }
        if (left==RationalFunction{}||right==RationalFunction{}) return {};
        if (!left.fraction&&left.constant==1) return right;
        if (!right.fraction&&right.constant==1) return left;
        const auto a=toFraction(left),b=toFraction(right);
        return fromFraction(canonicalRationalFunction(ring,
            {ring.multiply(a.numerator,b.numerator),ring.multiply(a.denominator,b.denominator)}));
    }

    RationalFunction negate(RationalFunction value) {
        ring.context.tick();
        if (value.fraction) for (auto& term : value.fraction->numerator) term.second=-term.second;
        else value.constant=-value.constant;
        return value;
    }

    RationalFunction reciprocal(const RationalFunction& value) {
        if (!value.fraction) {
            if (value.constant==0) throw Error(4,"Cannot invert a zero rational function pivot.");
            return {1/value.constant,{}};
        }
        ring.context.condition("nonzero",ring.expression(value.fraction->numerator));
        return fromFraction(canonicalRationalFunction(ring,{value.fraction->denominator,value.fraction->numerator}));
    }

    std::string source(const RationalFunction& value) const {
        if (!value.fraction) return ring.source(ring.constant(value.constant));
        return ring.context.source(ring.context.div(ring.expression(value.fraction->numerator),
                                                    ring.expression(value.fraction->denominator)));
    }
};

Json rationalFieldMatrix(Ring& ring,const Json& request) {
    requireRationalFunctionParameters(ring);
    const auto rows=request.at("rows").get<std::size_t>(),columns=request.at("columns").get<std::size_t>();
    const auto& entries=request.at("entries");
    if (rows==0||rows>8||columns==0||columns>8||!entries.is_array()||entries.size()!=rows*columns)
        throw Error(1,"Rational function matrix certificates require a 1..8 by 1..8 array.");
    using ParametricMatrix=quadratic_field::CertifiedMatrix<RationalFunction>;
    ParameterField field{ring};
    ParametricMatrix matrix(rows,columns);
    for (std::size_t i=0;i<entries.size();++i)
        matrix.entries[i]=field.fromFraction(readRationalFunction(ring,entries[i]));
    std::optional<ParametricMatrix> rhs;
    if (request.contains("rhs")) {
        const auto& values=request.at("rhs");
        if (!values.is_array()||values.size()!=rows) throw Error(1,"Expected a matching rational function column RHS.");
        rhs.emplace(rows,1);
        for (std::size_t i=0;i<values.size();++i)
            rhs->entries[i]=field.fromFraction(readRationalFunction(ring,values[i]));
    }
    checkRationalFunctionExclusions(ring);
    auto report=quadratic_field::exactMatrixAnalysis(ring.context,field,matrix,rhs);
    if (report["solution_kind"]=="inconsistent")
        ring.context.condition("nonzero",ring.context.parse(report.at("witness_rhs").get<std::string>()));
    auto guards=Json::array();
    for (const auto& guard : ring.context.conditions())
        guards.push_back({{"relation",guard.relation},{"expression",ring.context.source(guard.expression)}});
    for (auto& [name,matrixData] : report["matrices"].items()) {
        (void)name;
        matrixData["conditions"]=guards;
    }
    report.update(status("algebraic_certificate_verified","generic_parameter_domain"));
    report["coefficient_domain"]="rational_function_field";
    report["evidence"]="exact_identity_checked";
    report["rank_scope"]="generic; reported exclusions must hold for the certificate to specialize";
    report["variables"]=ring.ids;
    return report;
}
