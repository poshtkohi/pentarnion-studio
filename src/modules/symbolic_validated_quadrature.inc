// Included by symbolic_flint.cpp after the natural interval and endpoint helpers.
namespace quadrature {

struct Guard {
    std::string relation;
    IntervalExpression expression;
};

std::vector<Guard> compileGuards(ScalarContext& context,const std::vector<std::string>& variables,
                                 slong bits,std::size_t& remaining) {
    std::vector<Guard> result;
    for(const auto& condition:context.conditions()) {
        result.push_back({condition.relation,IntervalExpression(expressionGraph(context,condition.expression),
                                                               variables,bits,remaining,true)});
    }
    return result;
}

bool guardsHold(ScalarContext& context,const std::vector<Guard>& guards,const Balls& box,slong bits) {
    for(const auto& guard:guards) {
        Ball value;
        if(!guard.expression.evaluate(context,box,value.value,bits))return false;
        const auto& relation=guard.relation;
        const bool verified=(relation=="nonzero"&&arb_is_nonzero(value.value))||
            (relation=="nonnegative"&&arb_is_nonnegative(value.value))||
            ((relation=="positive"||relation=="branch")&&arb_is_positive(value.value));
        if(!verified)return false;
    }
    return true;
}

bool mayDifferentiate(const IntervalExpression& expression) {
    return expression.operation!=IntervalExpression::Operation::abs&&
           std::all_of(expression.operands.begin(),expression.operands.end(),mayDifferentiate);
}

Json integrate(ScalarContext& context,const Json& request) {
    const auto variables=request.at("variables").get<std::vector<std::string>>();
    const auto& entries=request.at("entries");
    const auto bits=request.value("bits",std::size_t{128});
    const auto panels=request.value("panels",std::size_t{64});
    if(variables.size()!=1||!entries.is_array()||entries.size()!=1||bits<32||bits>2048||
       panels<1||panels>1024||context.complex()||context.approximate()||
       !request.contains("lower")||!request.contains("upper"))
        throw Error(1,"Quadrature requires one exact real expression and coordinate, two exact finite endpoints, 1..1024 panels and 32..2048 bits.");

    Rational lower,upper,step,factor,tolerance;
    scalar_root::readEndpoint(context,request.at("lower"),lower.value);
    scalar_root::readEndpoint(context,request.at("upper"),upper.value);
    const bool reverse=fmpq_cmp(lower.value,upper.value)>0;
    if(reverse)fmpq_swap(lower.value,upper.value);
    const bool requireWidth=request.contains("tolerance");
    if(requireWidth) {
        scalar_root::readEndpoint(context,request.at("tolerance"),tolerance.value);
        if(fmpq_sgn(tolerance.value)<=0)throw Error(1,"Quadrature tolerance must be an exact positive rational width.");
    }
    const auto expression=context.parse(entries.at(0).get<std::string>());
    if(context.approximate())throw Error(1,"Quadrature requires exact real input.");
    const auto precision=static_cast<slong>(bits);
    std::size_t remaining=2048;
    const IntervalExpression evaluator(expressionGraph(context,expression),variables,precision,remaining,true);
    const auto inputGuards=compileGuards(context,variables,precision,remaining);
    Json conditions=Json::array();
    for(const auto& guard:context.conditions())
        conditions.push_back({{"relation",guard.relation},{"expression",context.source(guard.expression)}});

    std::unique_ptr<IntervalExpression> derivative;
    std::vector<Guard> derivativeGuards;
    if(mayDifferentiate(evaluator)) {
        try {
            const auto second=context.diff(context.diff(expression,variables.front()),variables.front());
            derivative=std::make_unique<IntervalExpression>(expressionGraph(context,second),
                                                           variables,precision,remaining,true);
            derivativeGuards=compileGuards(context,variables,precision,remaining);
        } catch(const Error& error) {
            if(error.status!=1&&error.status!=2)throw;
            derivative.reset();
        }
    }
    auto result=base("rigorous_quadrature","partial");
    result["working_precision_bits"]=bits;
    result["method"]="Composite Arb range and midpoint enclosures";
    result["panels_requested"]=panels;
    result["input"]=request;
    result["input"]["conditions"]=conditions;
    std::size_t midpointPanels=0,completed=0;
    const auto recordPanelCounts=[&] {
        result["panels_certified"]=completed;
        result["midpoint_panels"]=midpointPanels;
    };
    const auto unresolved=[&](const char* diagnostic) {
        recordPanelCounts();
        result["outcome"]="inconclusive";
        result["evidence"]="unchecked";
        result["diagnostic"]=diagnostic;
        result["conditions"]=conditions;
        return result;
    };

    fmpq_sub(step.value,upper.value,lower.value);
    Rational count,constant;
    fmpq_set_ui(count.value,panels,1);
    fmpq_div(step.value,step.value,count.value);
    fmpq_pow_si(factor.value,step.value,3);
    fmpq_set_ui(constant.value,24,1);
    fmpq_div(factor.value,factor.value,constant.value);
    Ball h,errorFactor,sum,range,curvature,estimate,error;
    arb_set_fmpq(h.value,step.value,precision);
    arb_set_fmpq(errorFactor.value,factor.value,precision);
    Box interval(1);
    fmpq_set(interval.front().lower.value,lower.value);
    const auto panelCount=fmpq_is_zero(step.value)?std::size_t{1}:panels;
    for(std::size_t i=0;i<panelCount;++i) {
        fmpq_add(interval.front().upper.value,interval.front().lower.value,step.value);
        const Enclosure domain(interval,precision);
        if(!guardsHold(context,inputGuards,domain.box,precision)||
           !evaluator.evaluate(context,domain.box,range.value,precision))
            return unresolved("The integrand or an original domain condition could not be certified on every panel.");

        arb_mul(range.value,range.value,h.value,precision);
        if(derivative&&guardsHold(context,derivativeGuards,domain.box,precision)&&
           derivative->evaluate(context,domain.box,curvature.value,precision)&&
           evaluator.evaluate(context,domain.center,estimate.value,precision)) {
            // The midpoint remainder is bounded in absolute value by h^3 sup|f''| / 24.
            arb_mul(estimate.value,estimate.value,h.value,precision);
            arb_mul(error.value,curvature.value,errorFactor.value,precision);
            arb_abs(error.value,error.value);
            arb_add_error(estimate.value,error.value);
            if(!arb_intersection(range.value,range.value,estimate.value,precision))
                throw Error(4,"Two rigorous quadrature bounds failed their intersection check.");
            ++midpointPanels;
        }
        arb_add(sum.value,sum.value,range.value,precision);
        ++completed;
        fmpq_set(interval.front().lower.value,interval.front().upper.value);
    }
    if(reverse)arb_neg(sum.value,sum.value);
    if(!arb_is_finite(sum.value))return unresolved("The summed quadrature bounds are not finite at the working precision.");
    Endpoint left,right,width;
    arb_get_interval_arf(left.value,right.value,sum.value,precision);
    bool met=true;
    if(requireWidth) {
        arf_sub(width.value,right.value,left.value,precision,ARF_RND_CEIL);
        Ball allowed;
        arb_set_fmpq(allowed.value,tolerance.value,precision);
        Endpoint lowerTolerance;
        arb_get_lbound_arf(lowerTolerance.value,allowed.value,precision);
        met=arf_cmp(width.value,lowerTolerance.value)<=0;
    }
    recordPanelCounts();
    result["execution"]="completed";
    result["outcome"]=met?"enclosed":"enclosed_width_not_met";
    result["verification"]="interval_certified";
    result["evidence"]="interval_certified";
    result["coverage"]="complete_for_declared_scope";
    result["conditions"]=Json::array();
    result["bounds"]=Json::array({dyadic(left),dyadic(right)});
    result["entries"]=Json::array({exactEndpoint(context,left.value),exactEndpoint(context,right.value)});
    result["rows"]=2;
    result["columns"]=1;
    result["text"]=met?"Certified definite integral bounds.":"Certified integral bounds. Requested width was not achieved.";
    return result;
}
} // namespace quadrature
