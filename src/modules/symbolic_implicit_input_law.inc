// The implicit jet ring shares the known-law base coordinates, then appends one rate per input.
namespace implicit_input {

using Matrix = std::vector<Polynomials>;

struct Certificate {
    Fractions rates;
    Polynomial jacobian, guard;
    std::size_t equations;
    bool suppliedBranch;
    Json conditions = Json::array();
    Json prolongations = Json::array();
};

Polynomial det(Ring& base, const Matrix& matrix) {
    const auto n = matrix.size();
    std::vector<std::size_t> columns(n);
    std::iota(columns.begin(), columns.end(), std::size_t{0});
    auto value = base.zero();
    do {
        auto term = base.constant(1);
        unsigned inversions = 0;
        for (std::size_t row = 0; row < n; ++row) {
            term = base.multiply(term, matrix[row][columns[row]]);
            for (std::size_t earlier = 0; earlier < row; ++earlier)
                inversions += columns[earlier] > columns[row];
        }
        base.addScaled(value, term, {}, inversions % 2 ? -1 : 1);
    } while (std::next_permutation(columns.begin(), columns.end()));
    differential_elimination::checkJetBudget(value);
    return value;
}

// A rectangular real Jacobian has full column rank wherever its Gram determinant is nonzero.
// Reusing this matrix for the affine solve avoids choosing an arbitrary individual chart.
Matrix regularityMatrix(Ring& base, const Matrix& matrix) {
    const auto n = matrix.front().size();
    if (matrix.size() < n) throw Error(1, "The implicit input equations do not determine every input derivative.");
    if (matrix.size() == n) return matrix;
    Matrix gram(n, Polynomials(n, base.zero()));
    for (const auto& row : matrix)
        for (std::size_t i = 0; i < n; ++i)
            for (std::size_t j = 0; j < n; ++j)
                base.addScaled(gram[i][j], base.multiply(row[i], row[j]), {}, 1);
    return gram;
}

struct Substitution {
    Ring& base;
    ParameterField field;
    std::vector<std::vector<RationalFunction>> powers;

    Substitution(Ring& owner, const Fractions& rates) : base(owner), field{base} {
        for (const auto& rate : rates)
            powers.push_back({{1, {}}, field.fromFraction(rate)});
    }

    RationalFunction operator()(const Polynomial& source) {
        RationalFunction result;
        const auto split = base.ids.size();
        for (const auto& [exponents, coefficient] : source) {
            Monomial monomial{};
            std::copy_n(exponents.begin(), split, monomial.begin());
            auto polynomial = base.zero();
            base.addTerm(polynomial, monomial, coefficient);
            auto term = field.fromFraction({std::move(polynomial), base.constant(1)});
            for (std::size_t rate = 0; rate < powers.size(); ++rate) {
                const auto exponent = exponents[split + rate];
                auto& cache = powers[rate];
                while (exponent >= cache.size()) {
                    auto next = field.multiply(cache.back(), cache[1]);
                    cache.push_back(std::move(next));
                }
                term = field.multiply(term, cache[exponent]);
            }
            result = field.add(result, term);
        }
        return result;
    }

    Ring::Fraction fraction(const Polynomial& input) { return field.toFraction((*this)(input)); }
};

void requireKnown(const Ring::Fraction& fraction, std::size_t unknowns) {
    if (usesPrefix(fraction.numerator, unknowns) || usesPrefix(fraction.denominator, unknowns))
        throw Error(1, "An implicit input law, its branch and its guards may depend only on known inputs, the clock and their declared derivatives.");
}

void appendTangent(Ring& jet,Ring& base,const SourceLayout& layout,
                   std::span<const std::size_t> embedding,const Polynomial& invariant,Fractions& equations) {
    const auto split=base.ids.size();
    const auto copied=std::vector<std::size_t>(embedding.begin(),embedding.end());
    auto tangent=layout.time.empty()?jet.zero():lift(jet,base.derivative(invariant,split-1),copied);
    for(std::size_t i=0;i<layout.inputs.size();++i) {
        Monomial rate{};
        rate[split+i]=1;
        jet.addScaled(tangent,lift(jet,base.derivative(invariant,layout.unknowns+i),copied),rate,1);
    }
    differential_elimination::checkJetBudget(tangent);
    if(!tangent.empty())equations.push_back({std::move(tangent),jet.constant(1)});
}

Json prolongHiddenInputs(Ring& base,Ring& jet,const SourceLayout& layout,
                         const std::vector<std::string>& derivatives,
                         const std::vector<std::size_t>& embedding,Fractions& equations,
                         Polynomials& invariants,unsigned rounds) {
    auto report=Json::array();
    if(!rounds)return report;
    auto symbols=derivatives;
    symbols.insert(symbols.end(),base.ids.begin(),base.ids.end());
    Ring prioritized(base.context,{{"variables",symbols},{"order","lex"}});
    const auto n=derivatives.size(),split=base.ids.size();
    std::vector<std::size_t> originalAxes(split+n),retainedAxes(split+n,maxVariables);
    for(std::size_t i=0;i<split;++i) {
        originalAxes[i]=i+n;
        retainedAxes[i+n]=i;
    }
    for(std::size_t i=0;i<n;++i)originalAxes[split+i]=i;
    for(unsigned round=1;round<=rounds;++round) {
        Polynomials generators;
        for(const auto& equation:equations)
            appendDistinct(generators,lift(prioritized,equation.numerator,originalAxes));
        for(const auto& invariant:invariants)
            appendDistinct(generators,lift(prioritized,lift(jet,invariant,embedding),originalAxes));
        const auto basis=groebner(prioritized,generators);
        const auto oldBasis=groebner(base,invariants).generators;
        Json discovered=Json::array();
        for(std::size_t j=0;j<basis.generators.size();++j) {
            const auto& projected=basis.generators[j];
            if(usesPrefix(projected,n))continue;
            auto hidden=lift(base,projected,retainedAxes);
            if(contains(base,oldBasis,hidden))continue;
            if(constantPolynomial(hidden))
                throw Error(1,"The prolonged implicit input equations have an exact constant contradiction.");
            differential_elimination::checkJetBudget(hidden);
            if(invariants.size()>=16)
                throw Error(7,"Implicit input prolongation exceeds the sixteen-equation invariant budget.");
            verifyCombination(prioritized,projected,prioritized.zero(),generators,basis.certificates[j]);
            discovered.push_back({{"constraint",base.source(hidden)},
                {"combination",prioritized.sources(basis.certificates[j])}});
            appendTangent(jet,base,layout,embedding,hidden,equations);
            appendDistinct(invariants,std::move(hidden));
        }
        if(discovered.empty())break;
        report.push_back({{"round",round},{"generators",prioritized.sources(generators)},
            {"hidden_constraints",std::move(discovered)}});
    }
    return report;
}

Certificate certify(Ring& base, const SourceLayout& layout, const Json& request,
                    Polynomials& invariants) {
    const auto derivatives = symbols(request, "input_derivatives");
    const auto residuals = request.value("input_residuals", Json::array());
    const auto n = layout.inputs.size();
    auto jetSymbols = base.ids;
    jetSymbols.insert(jetSymbols.end(), derivatives.begin(), derivatives.end());
    if (n == 0 || n > 4 || derivatives.size() != n || jetSymbols.size() > maxVariables ||
        !residuals.is_array() || (residuals.empty() && invariants.empty()) || residuals.size() > 8 ||
        std::set<std::string>(jetSymbols.begin(), jetSymbols.end()).size() != jetSymbols.size())
        throw Error(1, "Use one to four known inputs, distinct derivative symbols, and exact residuals or invariant equalities within the eight-symbol jet limit.");
    const auto split = base.ids.size();
    Ring jet(base.context, {{"variables", jetSymbols}, {"order", "lex"}});
    std::vector<Condition> originalGuards(base.context.conditions());
    Fractions equations;
    for (const auto& residual : residuals) {
        const auto value = readFraction(jet, residual);
        requireKnown(value, layout.unknowns);
        equations.push_back(value);
    }
    const auto readGuards = [&](const char* name) {
        const auto result = request.value(name, Json::array());
        if (!result.is_array() || result.size() > 1024) throw Error(1, "Invalid implicit input source guards.");
        return result;
    };
    // The stored source guards include denominators cancelled during symbolic preprocessing.
    for (const auto& name : {"input_residual_conditions", "input_branch_conditions"})
        for (const auto& condition : readGuards(name)) {
            const auto guard = readFraction(jet, condition.at("expression"));
            requireKnown(guard, layout.unknowns);
            base.context.condition(condition.at("relation").get<std::string>(),
                base.context.div(jet.expression(guard.numerator), jet.expression(guard.denominator)));
        }
    std::vector<std::size_t> embedding(split);
    std::iota(embedding.begin(), embedding.end(), 0);
    for(const auto& invariant:invariants)appendTangent(jet,base,layout,embedding,invariant,equations);
    const auto rounds=request.value("input_index_depth",0);
    if(rounds<0||rounds>3)throw Error(1,"Implicit input prolongation depth must be in 0..3.");
    auto hidden=prolongHiddenInputs(base,jet,layout,derivatives,embedding,equations,invariants,
                                   static_cast<unsigned>(rounds));
    const auto invariantBasis=invariants.empty()?Polynomials{}:groebner(base,invariants).generators;
    if (equations.empty()) throw Error(1, "The supplied equalities do not determine an implicit differential input law.");
    Certificate certificate{{}, base.zero(), base.constant(1), equations.size(), request.contains("input_branch")};
    certificate.prolongations=std::move(hidden);
    Matrix jacobian;
    Polynomials rhs;
    if (certificate.suppliedBranch) {
        const auto& branch = request.at("input_branch");
        if (!branch.is_array() || branch.size() != n) throw Error(1, "Supply one exact rational rate per input in input_branch.");
        for (const auto& entry : branch) {
            auto rate = readFraction(base, entry);
            requireKnown(rate, layout.unknowns);
            certificate.rates.push_back(std::move(rate));
        }
        Substitution substitute(base, certificate.rates);
        for (const auto& equation : equations) {
            Fractions row;
            auto common = base.constant(1);
            for (std::size_t i = 0; i < n; ++i) {
                row.push_back(substitute.fraction(jet.derivative(equation.numerator, split + i)));
                differential_elimination::retainNonzero(base, common, row.back().denominator);
            }
            differential_elimination::retainNonzero(base, certificate.guard, common);
            jacobian.push_back(scaleRates(base, row, common));
        }
    } else {
        for (const auto& equation : equations) {
            Polynomials row(n, base.zero());
            auto constant = base.zero();
            bool affine = true;
            for (const auto& [powers, coefficient] : equation.numerator) {
                std::size_t rateDegree = 0;
                std::size_t axis = 0;
                Monomial rest = powers;
                for (std::size_t i = 0; i < n; ++i) {
                    rateDegree += powers[split + i];
                    if (powers[split + i] != 0) axis = i;
                    rest[split + i] = 0;
                }
                if (rateDegree > 1) {
                    affine = false;
                    break;
                }
                if (rateDegree == 1) base.addTerm(row[axis], rest, coefficient);
                else base.addTerm(constant, rest, -coefficient);
            }
            if (affine) {
                jacobian.push_back(std::move(row));
                rhs.push_back(std::move(constant));
            }
        }
        if (jacobian.size() < n)
            throw Error(1, "Provide enough affine determining equations or an exact rational input_branch for nonlinear input residuals.");
    }
    const auto matrix = regularityMatrix(base, jacobian);
    certificate.jacobian = det(base, matrix);
    if (certificate.jacobian.empty() || (!invariants.empty() && contains(base, invariantBasis, certificate.jacobian)))
        throw Error(1, "The implicit input Jacobian fails full column rank on the supplied regular chart.");
    differential_elimination::retainNonzero(base, certificate.guard, certificate.jacobian);

    if (!certificate.suppliedBranch) {
        if (jacobian.size() != n) {
            auto normal = Polynomials(n, base.zero());
            for (std::size_t row = 0; row < jacobian.size(); ++row)
                for (std::size_t i = 0; i < n; ++i)
                    base.addScaled(normal[i], base.multiply(jacobian[row][i], rhs[row]), {}, 1);
            rhs = std::move(normal);
        }
        for (std::size_t i = 0; i < n; ++i) {
            auto replacement = matrix;
            for (std::size_t j = 0; j < n; ++j) replacement[j][i] = rhs[j];
            auto numerator = det(base, replacement);
            auto division = base.divide(numerator, {certificate.jacobian});
            if (division.remainder.empty())
                certificate.rates.push_back({std::move(division.quotients.front()), base.constant(1)});
            else certificate.rates.push_back(canonicalRationalFunction(base, {std::move(numerator), certificate.jacobian}));
        }
    }

    if(!certificate.prolongations.empty()) {
        for(auto& rate:certificate.rates) {
            auto normalized=base.divide(rate.numerator,invariantBasis);
            verifyCombination(base,rate.numerator,normalized.remainder,invariantBasis,normalized.quotients);
            differential_elimination::retainNonzero(base,certificate.guard,rate.denominator);
            rate.numerator=std::move(normalized.remainder);
            if(rate.numerator.empty())rate.denominator=base.constant(1);
        }
    }
    Substitution substitute(base, certificate.rates);
    for (const auto& equation : equations) {
        const auto value = substitute.fraction(equation.numerator);
        if (!value.numerator.empty() && !contains(base, invariantBasis, value.numerator))
            throw Error(1, "The implicit input law does not vanish on the certified derivative graph.");
        const auto denominator = substitute.fraction(equation.denominator);
        differential_elimination::retainNonzero(base, certificate.guard, value.denominator);
        differential_elimination::retainNonzero(base, certificate.guard, denominator.numerator);
        differential_elimination::retainNonzero(base, certificate.guard, denominator.denominator);
    }

    // Remove the derivative-coordinate guards from the common model context and reintroduce their pullbacks.
    const auto guards = base.context.conditions();
    base.context.clearConditions();
    for (const auto& condition : originalGuards)
        base.context.condition(condition.relation, condition.expression);
    for (const auto& condition : guards) {
        if (std::any_of(originalGuards.begin(), originalGuards.end(), [&](const auto& previous) {
            return previous.relation == condition.relation && previous.expression == condition.expression;
        })) continue;
        auto fraction = jet.fraction(expressionGraph(base.context, condition.expression));
        requireKnown(fraction, layout.unknowns);
        auto top = substitute.fraction(fraction.numerator);
        auto bottom = substitute.fraction(fraction.denominator);
        differential_elimination::retainNonzero(base, certificate.guard, top.denominator);
        differential_elimination::retainNonzero(base, certificate.guard, bottom.numerator);
        differential_elimination::retainNonzero(base, certificate.guard, bottom.denominator);
        // Multiplication by this denominator squared preserves the sign of the original fraction.
        auto sign = base.multiply(base.multiply(top.numerator, top.denominator),
                                 base.multiply(bottom.numerator, bottom.denominator));
        differential_elimination::checkJetBudget(sign);
        if (condition.relation != "nonzero" && condition.relation != "positive")
            throw Error(1, "Implicit input analysis supports only nonzero and positive source guards.");
        base.context.condition(condition.relation, base.expression(sign));
        certificate.conditions.push_back({{"relation", condition.relation}, {"expression", base.source(sign)}});
    }
    return certificate;
}

} // namespace implicit_input
