// Rational Lyapunov witnesses on a rectangular domain. Included after the exact polynomial helpers.
namespace regional_lyapunov {

Rational closedRational(Ring& ring, const Json& input) {
    const auto value=ring.polynomial(input);
    if(value.empty())return 0;
    if(value.size()!=1||value.begin()->first!=Monomial{})
        throw Error(1,"Regional Lyapunov bounds, margins, levels and witness weights require exact closed rationals.");
    return value.begin()->second;
}

std::vector<Rational> closedColumn(Ring& ring,const Json& request,const char* key) {
    if(!request.contains(key)||!request.at(key).is_array()||request.at(key).size()!=ring.ids.size())
        throw Error(1,std::string("Supply one exact coordinate per state for ")+key+".");
    std::vector<Rational> column;
    for(const auto& entry:request.at(key))column.push_back(closedRational(ring,entry));
    return column;
}

bool vanishesAt(Ring& ring,const Polynomial& polynomial,const Substitutions& point) {
    const auto value=ring.context.substitute(ring.expression(polynomial),point);
    return ring.fromGraph(expressionGraph(ring.context,value)).empty();
}

Polynomial weightedSquares(Ring& ring,const Json& request,const char* key,
                           const std::vector<Polynomial>& generators) {
    auto sum=ring.zero();
    if(!request.contains(key))return sum;
    const auto& rows=request.at(key);
    if(!rows.is_array()||rows.size()>24)
        throw Error(7,"Use at most 24 weighted square rows per identity.");
    for(const auto& row:rows) {
        if(!row.is_array()||row.size()!=3)
            throw Error(1,"A witness row needs [weight, box-coordinate index, polynomial].");
        const auto weight=closedRational(ring,row.at(0));
        const auto index=closedRational(ring,row.at(1));
        if(weight<=0||denominator(index)!=1||index<0||index>generators.size())
            throw Error(1,"SOS weights must be positive and indices must select 0 or a declared box coordinate.");
        const auto root=ring.polynomial(row.at(2));
        const auto generatorIndex=index.convert_to<std::size_t>();
        auto square=ring.multiply(root,root);
        if(generatorIndex>0)square=ring.multiply(generators[generatorIndex-1],square);
        ring.addScaled(sum,square,{},weight);
    }
    return sum;
}

Json verify(Ring& ring,const Json& request) {
    if(ring.context.complex()||ring.context.approximate()||ring.ids.size()>5)
        throw Error(1,"The regional verifier accepts up to five states with exact rational polynomial coefficients.");
    const auto field=ring.polynomials(request.at("entries"),5);
    if(field.size()!=ring.ids.size())throw Error(1,"Supply one field polynomial per declared state.");
    for(const auto* key:{"candidate","level","positive_margin","decrease_margin"})
        if(!request.contains(key))throw Error(1,std::string("Missing Lyapunov certificate option ")+key+".");
    const auto candidate=ring.polynomial(request.at("candidate"));
    const auto lower=closedColumn(ring,request,"lower");
    const auto upper=closedColumn(ring,request,"upper");
    const auto equilibrium=closedColumn(ring,request,"equilibrium");
    const auto level=closedRational(ring,request.at("level"));
    const auto alpha=closedRational(ring,request.at("positive_margin"));
    const auto beta=closedRational(ring,request.at("decrease_margin"));
    if(alpha<=0||beta<=0||level<=0)
        throw Error(1,"The level and both Lyapunov margins must be strictly positive.");

    std::vector<Polynomial> generators;
    auto squaredDistance=ring.zero();
    Substitutions point;
    Rational boundaryDistance=upper.front()-lower.front();
    for(std::size_t i=0;i<ring.ids.size();++i) {
        const Rational left=equilibrium[i]-lower[i], right=upper[i]-equilibrium[i];
        if(left<=0||right<=0)
            throw Error(1,"The proposed equilibrium must be strictly inside every box coordinate.");
        boundaryDistance=std::min({boundaryDistance,left,right});
        point.emplace(ring.ids[i],ring.expression(ring.constant(equilibrium[i])));
        Monomial linear{};
        linear[i]=1;
        auto shift=ring.constant(-equilibrium[i]);
        auto leftFactor=ring.constant(-lower[i]);
        auto rightFactor=ring.constant(upper[i]);
        ring.addTerm(shift,linear,1);
        ring.addTerm(leftFactor,linear,1);
        ring.addTerm(rightFactor,linear,-1);
        ring.addScaled(squaredDistance,ring.multiply(shift,shift),{},1);
        generators.push_back(ring.multiply(leftFactor,rightFactor));
    }
    const auto derivative=lieDerivative(ring,candidate,field);
    auto positiveResidual=candidate;
    ring.addScaled(positiveResidual,squaredDistance,{},-alpha);
    ring.addScaled(positiveResidual,weightedSquares(ring,request,"positive_squares",generators),{},-1);
    auto decreaseResidual=ring.zero();
    ring.addScaled(decreaseResidual,derivative,{},-1);
    ring.addScaled(decreaseResidual,squaredDistance,{},-beta);
    ring.addScaled(decreaseResidual,weightedSquares(ring,request,"decrease_squares",generators),{},-1);
    if(!ring.context.conditions().empty())
        throw Error(1,"The field and SOS witness must be polynomial on the entire closed box, including any canceled denominators.");

    const bool stationary=std::all_of(field.begin(),field.end(),
        [&](const Polynomial& value){return vanishesAt(ring,value,point);});
    const bool zeroAtEquilibrium=vanishesAt(ring,candidate,point);
    const Rational boundaryBound=alpha*boundaryDistance*boundaryDistance;
    checkCoefficient(boundaryBound);
    const bool inside=level<boundaryBound;
    const bool certified=stationary&&zeroAtEquilibrium&&inside&&positiveResidual.empty()&&decreaseResidual.empty();
    auto report=result(ring,{candidate,derivative,positiveResidual,decreaseResidual},
        certified?"algebraic_certificate_verified":"unchecked",
        certified?"complete_within_stated_domain_or_search_class":"unresolved_cases_remain");
    report["evidence"]=certified?"exact_regional_lyapunov_certificate":"no_regional_certificate";
    report["outcome"]=certified?"certified_invariant_attracting_sublevel":"certificate_not_verified";
    report["equilibrium_verified"]=stationary;
    report["normalization_verified"]=zeroAtEquilibrium;
    report["positive_identity_verified"]=positiveResidual.empty();
    report["decrease_identity_verified"]=decreaseResidual.empty();
    report["level_inside_box"]=inside;
    report["boundary_lower_bound"]=ring.source(ring.constant(boundaryBound));
    report["box_generators"]=ring.sources(generators);
    report["entry_order"]="V, Lie derivative of V, positivity identity residual, decrease identity residual";
    report["diagnostic"]=certified?
        "The declared sublevel inside the box is forward invariant. Every trajectory in it converges to the equilibrium.":
        "At least one exact premise failed. These witnesses establish no stability or instability conclusion.";
    return report;
}

}
