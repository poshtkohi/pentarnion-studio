// Rational growth bounds and exact exponential moments on a positive half-line.
namespace exponential_quadrature {
using weighted_quadrature::constantOption;

Rational magnitude(const Rational& value) {
    return value<0?Rational(-value):value;
}

Rational tailBound(Ring& ring,const Polynomial& numerator,unsigned denominatorDegree,
                   const Rational& leading,const Rational& rate,const Rational& start) {
    const auto upperDegree=improper_quadrature::degreeOf(numerator);
    std::vector<Rational> moments(upperDegree+1);
    moments[0]=Rational(1)/rate;
    Rational power=1;
    for(unsigned i=1;i<=upperDegree;++i) {
        ring.context.tick();
        power*=start;
        moments[i]=(power+Rational(i)*moments[i-1])/rate;
        checkCoefficient(moments[i]);
    }
    const Rational argument=rate*start;
    Rational exponentialLower=1,term=1;
    for(unsigned i=1;i<=64;++i) {
        ring.context.tick();
        term=term*argument/Rational(i);
        exponentialLower+=term;
        checkCoefficient(exponentialLower);
    }
    Rational sum=0;
    for(const auto& [monomial,coefficient]:numerator) {
        const auto degreeOfTerm=static_cast<unsigned>(monomial[0]);
        const auto growth=degreeOfTerm>denominatorDegree?degreeOfTerm-denominatorDegree:0;
        sum+=magnitude(coefficient)*moments[growth];
    }
    return (2*sum)/(leading*exponentialLower);
}

Json integrate(Ring& ring,const Json& request) {
    const auto& entries=request.at("entries");
    if(ring.ids.size()!=1||ring.context.approximate()||ring.context.complex()||!entries.is_array()||
       entries.size()!=1||!request.contains("lower")||!request.contains("rate"))
        throw Error(1,"Exponential quadrature needs a rational body, a finite lower endpoint and a positive rate.");
    const auto a=constantOption(ring,request,"lower",0),rate=constantOption(ring,request,"rate",0);
    const auto tolerance=constantOption(ring,request,"tolerance",Rational(1)/1000000);
    const auto cap=request.value("max_tail_doublings",12u);
    if(rate<=0||tolerance<=0||cap>24||ring.context.approximate())
        throw Error(1,"Use a positive exact exponential rate and tolerance, with at most 24 tail doublings.");
    const auto input=ring.fraction(ring.graph(entries.at(0)));
    weighted_quadrature::Endpoints endpoints{a,{},weighted_quadrature::coordinate(ring),ring.zero()};
    ring.addTerm(endpoints.leftFactor,{},-a);
    Json report={{"execution","completed"},{"coverage","rational_body_with_exponential_half_line_weight"},
        {"representation","exponential_improper_rational_integral"},{"method","Arb finite quadrature and exact polynomial exponential tail moments"},
        {"conditions",Json::array()},{"lower_bound",a.str()},{"exponential_rate",rate.str()}};
    const auto excluded=[&] {
        report["execution"]="partial";
        report["outcome"]="domain_pole_or_exclusion";
        report["evidence"]="unchecked";
        report["diagnostic"]="A rational body pole or source condition excludes a point in the open half-line.";
        return report;
    };
    if(!weighted_quadrature::openNonzero(ring,input.denominator,endpoints))return excluded();
    auto verifiedGuards=Json::array();
    for(const auto& guard:ring.context.conditions()) {
        const auto fraction=ring.fraction(expressionGraph(ring.context,guard.expression));
        if(!weighted_quadrature::openNonzero(ring,fraction.denominator,endpoints))return excluded();
        if(guard.relation=="nonnegative"&&fraction.numerator.empty())continue;
        if(!weighted_quadrature::openNonzero(ring,fraction.numerator,endpoints))return excluded();
        if(guard.relation!="nonzero"&&
           ((guard.relation!="positive"&&guard.relation!="branch"&&guard.relation!="nonnegative")||
            atPoint(ring,fraction.numerator,a+1)/atPoint(ring,fraction.denominator,a+1)<=0))
            return excluded();
        verifiedGuards.push_back({{"relation",guard.relation},{"expression",ring.context.source(guard.expression)}});
    }
    report["verified_domain_conditions"]=std::move(verifiedGuards);
    if(input.numerator.empty()) {
        report["outcome"]="enclosed";
        report["verification"]="exact_identity_checked";
        report["evidence"]="exact_identity_checked";
        report["entries"]={"0","0"};
        report["rows"]=2;
        report["columns"]=1;
        return report;
    }
    auto shifted=weighted_quadrature::coordinate(ring);
    ring.addTerm(shifted,{},a);
    auto numerator=weighted_quadrature::substitute(ring,input.numerator,shifted);
    auto denominator=weighted_quadrature::substitute(ring,input.denominator,shifted);
    const auto gcd=ring.gcd(numerator,denominator);
    numerator=ring.exactQuotient(numerator,gcd);
    denominator=ring.exactQuotient(denominator,gcd);
    if(atPoint(ring,denominator,0)==0) {
        const auto positive=numerator.begin()->second/denominator.begin()->second>0;
        report["outcome"]=positive?"divergent_positive":"divergent_negative";
        report["verification"]="exact_endpoint_valuation";
        report["evidence"]="exact_identity_checked";
        return report;
    }

    const auto order=improper_quadrature::degreeOf(denominator);
    const auto leading=magnitude(denominator.rbegin()->second);
    Rational lowerCoefficientSum=0;
    for(const auto& [monomial,coefficient]:denominator)
        if(monomial[0]<order)lowerCoefficientSum+=magnitude(coefficient);
    const Rational threshold=2*lowerCoefficientSum/leading;
    Rational start=1;
    unsigned minimumDoublings=0;
    while(start<threshold&&minimumDoublings<32) {
        start*=2;
        ++minimumDoublings;
    }
    if(start<threshold)throw Error(7,"The dyadic denominator dominance cutoff exceeds 2^32.");
    auto tail=tailBound(ring,numerator,order,leading,rate,start);
    unsigned attempted=0;
    Rational proposed=start;
    while(tail>tolerance/4&&attempted<cap) {
        proposed*=2;
        const auto next=tailBound(ring,numerator,order,leading,rate,proposed);
        if(next<tail) {
            tail=next;
            start=proposed;
        }
        ++attempted;
    }
    report["tail_bound"]=tail.str();
    report["tail_cutoff"]=start.str();
    report["tail_doublings"]=attempted;
    report["tail_target_met"]=tail<=tolerance/4?1:0;
    const Rational halfLeading=leading/2;
    report["exponential_tail_data"]={{"denominator_degree",order},{"leading_half",halfLeading.str()},
        {"tail_dominance_threshold",threshold.str()},{"shifted_numerator",ring.source(numerator)},
        {"shifted_denominator",ring.source(denominator)},{"exponential_series_order",64}};
    const auto variable=ring.source(weighted_quadrature::coordinate(ring));
    const auto source="("+ring.source(numerator)+")*exp(-("+rate.str()+")*"+variable+")/("+ring.source(denominator)+")";
    auto finite=request;
    finite.erase("tolerance");
    finite["entries"]={source};
    finite["lower"]="0";
    finite["upper"]=start.str();
    finite["conditions"]=Json::array();
    ScalarContext intervalContext(false,[&](std::size_t amount){ring.context.tick(amount);});
    const auto bounded=executeFlint(intervalContext,finite,"certify_integral");
    if(!bounded)throw Error(4,"Exponential improper quadrature requires the optional FLINT backend.");
    if(!bounded->contains("entries")) {
        report["execution"]="partial";
        report["outcome"]="inconclusive";
        report["evidence"]="unchecked";
        report["diagnostic"]=bounded->value("diagnostic",std::string{});
        return report;
    }
    const auto endpoint=[&](std::size_t i) {
        return quadratic_field::rationalFromGraph(ring.graph(bounded->at("entries").at(i)));
    };
    const Rational lower=endpoint(0)-tail,upper=endpoint(1)+tail;
    const bool widthMet=!request.contains("tolerance")||upper-lower<=tolerance;
    report["outcome"]=widthMet?"enclosed":"enclosed_width_not_met";
    report["verification"]="interval_certified";
    report["evidence"]="interval_certified";
    report["entries"]={lower.str(),upper.str()};
    report["rows"]=2;
    report["columns"]=1;
    return report;
}

} // namespace exponential_quadrature
