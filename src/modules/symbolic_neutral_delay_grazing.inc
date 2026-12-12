// A grazing certificate uses a simple zero of a base factor and proves
// that the cofactor is nonzero throughout the same time window.
struct EventFactor {
    Function base,cofactor;
    std::vector<Function> gradient;
    std::string baseSource,cofactorSource;
    unsigned multiplicity;
};

std::vector<Function> eventGradient(Ring& parser,const Expr& expression,
                                    const std::vector<std::string>& coordinates,bool analytic) {
    std::vector<Function> gradient;
    for(const auto& coordinate:coordinates) {
        const Json derivative=parser.context.source(parser.context.diff(expression,coordinate));
        gradient.push_back(makeFunction(parser,derivative,Json("1"),coordinates,analytic));
    }
    return gradient;
}

struct EventInvariantReduction {
    Ring ring;
    std::vector<Polynomial> equations;
};

std::optional<EventInvariantReduction> verifyEventInvariants(Ring& timeRing,const Json& request,
    const std::vector<std::string>& coordinates,const HistoryPiece& initialHistory,Json& proof) {
    const auto invariants=request.value("event_invariants",Json::array());
    if(!invariants.is_array()||invariants.size()>8)
        throw Error(1,"Supply at most eight neutral event invariants.");
    if(invariants.empty())return {};
    if(coordinates.size()>maxVariables) {
        proof={{"verification","unsupported_variable_count"}};
        return {};
    }
    auto& c=timeRing.context;
    Ring ring(c,{{"variables",coordinates}});
    Substitutions startup{{coordinates.back(),c.integer(0)}};
    for(std::size_t j=0;j<initialHistory.state.size();++j) {
        const auto& state=initialHistory.state[j];
        const auto numerator=state.analyticNumerator?state.analyticNumerator:timeRing.expression(state.numerator);
        const auto value=c.substitute(numerator,{{timeRing.ids.front(),c.integer(0)}});
        const auto denominator=state.analyticDenominator?
            c.substitute(state.analyticDenominator,{{timeRing.ids.front(),c.integer(0)}}):
            c.rational(atPoint(timeRing,state.denominator,0).str());
        startup[coordinates[j]]=c.div(value,denominator);
    }
    // These initial history denominator conditions were already verified on
    // their closed history piece by the interval or Sturm test.
    c.clearConditions();
    const auto& rhs=request.at("entries");
    const auto denominators=request.value("rhs_denominator",Json::array());
    std::vector<Polynomial> equations;
    auto identities=Json::array();
    for(const auto& specification:invariants) {
        const auto equation=ring.polynomial(specification);
        if(c.approximate()||!c.conditions().empty())
            throw Error(1,"Neutral event invariants must be unconditional exact polynomials.");
        if(equation.empty())continue;
        const auto invariant=ring.expression(equation);
        if(c.zero(c.substitute(invariant,startup))!="proved") {
            proof={{"verification","initial_identity_unresolved"},{"invariant",c.source(invariant)}};
            return {};
        }
        auto numerator=c.diff(invariant,coordinates.back());
        auto denominator=c.integer(1);
        for(std::size_t i=0;i<rhs.size();++i) {
            const auto partial=c.diff(invariant,coordinates[i]);
            if(c.isZero(partial))continue;
            const auto rhsNumerator=c.parse(rhs[i].get_ref<const std::string&>());
            const auto rhsDenominator=denominators.empty()?c.integer(1):
                c.parse(denominators[i].get_ref<const std::string&>());
            numerator=c.add(c.mul(numerator,rhsDenominator),
                            c.mul(denominator,c.mul(partial,rhsNumerator)));
            denominator=c.mul(denominator,rhsDenominator);
        }
        if(c.zero(numerator)!="proved"&&c.zero(c.expand(numerator))!="proved") {
            proof={{"verification","invariance_identity_unresolved"},{"invariant",c.source(invariant)}};
            return {};
        }
        equations.push_back(equation);
        identities.push_back({{"invariant",c.source(invariant)},{"initial_identity","0"},
                              {"cleared_lie_derivative","0"}});
    }
    if(equations.empty())return {};
    proof={{"verification","exact_initial_and_cleared_lie_identities"},{"identities",std::move(identities)}};
    return EventInvariantReduction{std::move(ring),std::move(equations)};
}

using ExactFactor=std::pair<Expr,unsigned>;

void collectEventFactors(ScalarContext& c,const Json& graph,unsigned multiplicity,
                         std::vector<ExactFactor>& factors) {
    c.tick();
    if(graph.at("kind")=="call") {
        const auto& name=graph.at("name");
        const auto& args=graph.at("args");
        if(name=="mul") {
            for(const auto& arg:args)collectEventFactors(c,arg,multiplicity,factors);
            return;
        }
        if(name=="neg") {
            collectEventFactors(c,args.front(),multiplicity,factors);
            factors.emplace_back(c.integer(-1),multiplicity);
            return;
        }
        if(name=="pow"&&args.size()==2&&args[1].at("kind")=="rational") {
            const auto power=denseRational(args[1]);
            if(denominator(power)==1&&power>=1&&power*multiplicity<=maxDegree) {
                collectEventFactors(c,args.front(),power.convert_to<unsigned>()*multiplicity,factors);
                return;
            }
        }
    }
    const auto expression=fromExpressionGraph(c,graph);
    const auto match=std::ranges::find_if(factors,[&](const auto& factor){return c.equal(factor.first,expression);});
    if(match==factors.end())factors.emplace_back(expression,multiplicity);
    else match->second+=multiplicity;
}

std::vector<ExactFactor> recoverPolynomialFactors(Ring& parser,const Json& graph,
                                                 const std::vector<std::string>& coordinates) {
#ifdef PENTA_HAVE_FLINT
    if(hasElementary(graph))return {};
    std::vector<std::size_t> axes;
    auto ring=localRing(parser,graph,graph,coordinates,coordinates.size(),axes);
    if(!ring||ring->ids.size()>4)return {};
    try {
        const auto polynomial=ring->fromGraph(graph);
        if(constantPolynomial(polynomial))return {};
        requireBoundedFactorInput(*ring,polynomial);
        const auto unit=polynomial.rbegin()->second;
        std::vector<ExactFactor> exact{{parser.context.rational(unit.str()),1}};
        auto product=ring->constant(unit);
        for(const auto& factor:factorWithFlint(*ring,polynomial,true)) {
            product=ring->multiply(product,ring->power(factor.value,factor.multiplicity));
            exact.emplace_back(ring->expression(factor.value),factor.multiplicity);
        }
        if(product!=polynomial)throw Error(4,"A neutral event factorization failed exact reconstruction.");
        return exact;
    } catch(const Error& failure) {
        if(failure.status!=1&&failure.status!=7)throw;
        parser.context.tick();
    }
#else
    (void)parser;
    (void)graph;
    (void)coordinates;
#endif
    return {};
}

std::vector<EventFactor> prepareEventFactors(Ring& parser,const Expr& expression,
    const std::vector<std::string>& coordinates,bool analytic) {
    auto& c=parser.context;
    const auto graph=expressionGraph(c,expression);
    std::vector<ExactFactor> factors;
    collectEventFactors(c,graph,1,factors);
    const auto suitable=[&](const ExactFactor& factor) {
        return factor.second>=2&&factor.second<=maxDegree&&factor.second%2==0&&
            !c.symbols(factor.first).empty();
    };
    if(auto expanded=recoverPolynomialFactors(parser,graph,coordinates);
       std::ranges::any_of(expanded,suitable))factors=std::move(expanded);
    std::vector<EventFactor> certificates;
    for(std::size_t i=0;i<factors.size();++i) {
        if(!suitable(factors[i]))continue;
        const auto& [base,multiplicity]=factors[i];
        auto cofactor=c.integer(1);
        for(std::size_t j=0;j<factors.size();++j)
            if(i!=j)cofactor=c.mul(cofactor,c.pow(factors[j].first,static_cast<int>(factors[j].second)));
        const auto baseSource=c.source(base),cofactorSource=c.source(cofactor);
        certificates.push_back({makeFunction(parser,Json(baseSource),Json("1"),coordinates,analytic),
            makeFunction(parser,Json(cofactorSource),Json("1"),coordinates,analytic),
            eventGradient(parser,base,coordinates,analytic),baseSource,cofactorSource,multiplicity});
    }
    return certificates;
}

Expr reduceEventByInvariants(EventInvariantReduction& invariant,const Expr& expression,Json& evidence) {
    auto& ring=invariant.ring;
    const auto graph=expressionGraph(ring.context,expression);
    if(hasElementary(graph))return expression;
    const auto polynomial=ring.fromGraph(graph);
    const auto reduction=ring.divide(polynomial,invariant.equations);
    verifyCombination(ring,polynomial,reduction.remainder,invariant.equations,reduction.quotients);
    if(reduction.remainder==polynomial)return expression;
    evidence={{"original",ring.source(polynomial)},{"remainder",ring.source(reduction.remainder)},
              {"multipliers",ring.sources(reduction.quotients)}};
    return ring.expression(reduction.remainder);
}

