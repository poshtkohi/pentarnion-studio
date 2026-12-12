// Included after the exact polynomial division and Sturm helpers.
namespace improper_quadrature {

unsigned degreeOf(const Polynomial& value) {
    const auto result=value.empty()?0:degree(value.rbegin()->first);
    if(result>24)throw Error(7,"Improper rational quadrature supports numerator and denominator degrees at most 24.");
    return result;
}

Polynomial compactify(Ring& ring,const Polynomial& value,const Polynomial& numerator,
                      const Polynomial& denominator) {
    const auto maximum=degreeOf(value);
    auto result=ring.zero();
    for(const auto& [term,coefficient]:value) {
        const auto exponent=degree(term);
        auto product=ring.multiply(ring.power(numerator,exponent),ring.power(denominator,maximum-exponent));
        ring.addScaled(result,product,{},coefficient);
    }
    return result;
}

bool neverZero(Ring& ring,const Polynomial& transformed) {
    if(transformed.empty()||atPoint(ring,transformed,0)==0||atPoint(ring,transformed,1)==0)return false;
    if(degreeOf(transformed)==0)return true;
    const auto radical=ring.exactQuotient(transformed,ring.gcd(transformed,ring.derivative(transformed,0)));
    const auto sturm=sturmSequence(ring,radical);
    return variations(ring,sturm,0)==variations(ring,sturm,1);
}

Json integrate(Ring& ring,const Json& request) {
    const auto& entries=request.at("entries");
    if(ring.ids.size()!=1||ring.context.complex()||ring.context.approximate()||
       !entries.is_array()||entries.size()!=1||!request.contains("lower"))
        throw Error(1,"Improper quadrature needs one exact real rational integrand and a finite rational lower bound.");
    const auto low=ring.polynomial(request.at("lower"));
    if(degreeOf(low)!=0)throw Error(1,"The finite lower bound must be a rational constant.");
    const auto lower=atPoint(ring,low,0);
    const auto integrand=ring.fraction(ring.graph(entries.at(0)));
    if(ring.context.approximate())throw Error(1,"Improper quadrature requires exact rational data.");

    Monomial variable{};
    variable[0]=1;
    auto t=ring.zero();
    ring.addTerm(t,variable,1);
    auto numerator=ring.constant(lower),denominator=ring.constant(1);
    ring.addScaled(numerator,t,{},1-lower);
    ring.addScaled(denominator,t,{},-1);
    const auto compact=[&](const Polynomial& p){return compactify(ring,p,numerator,denominator);};
    Json report={{"execution","completed"},{"coverage","complete_for_declared_scope"},
        {"representation","improper_rational_integral"},{"method","Exact rational compactification and Arb quadrature"},
        {"conditions",Json::array()},{"lower_bound",lower.str()},{"transform","x=a+t/(1-t)"}};
    const auto excluded=[&] {
        report["execution"]="partial";
        report["coverage"]="domain_excluded";
        report["outcome"]="domain_pole_or_exclusion";
        report["evidence"]="unchecked";
        report["diagnostic"]="A source pole or guard prevents certifying the full half-line.";
        return report;
    };
    auto compactDenominator=compact(integrand.denominator);
    if(!neverZero(ring,compactDenominator))return excluded();
    auto checked=Json::array();
    for(const auto& guard:ring.context.conditions()) {
        const auto ratio=ring.fraction(expressionGraph(ring.context,guard.expression));
        if(!neverZero(ring,compact(ratio.denominator)))return excluded();
        if(guard.relation=="nonnegative"&&ratio.numerator.empty())continue;
        if(!neverZero(ring,compact(ratio.numerator)))return excluded();
        if(guard.relation!="nonzero") {
            const bool ordered=guard.relation=="positive"||guard.relation=="nonnegative"||guard.relation=="branch";
            if(!ordered||atPoint(ring,ratio.numerator,lower)/atPoint(ring,ratio.denominator,lower)<=0)
                return excluded();
        }
        checked.push_back({{"relation",guard.relation},{"expression",ring.context.source(guard.expression)}});
    }
    report["verified_domain_conditions"]=std::move(checked);
    if(integrand.numerator.empty()) {
        report["outcome"]="enclosed";
        report["verification"]="exact_identity_checked";
        report["evidence"]="exact_identity_checked";
        report["entries"]={"0","0"};
        report["rows"]=2;
        report["columns"]=1;
        report["text"]="The rational integrand vanishes throughout the declared half-line.";
        return report;
    }

    const int relativeDegree=static_cast<int>(degreeOf(integrand.denominator))-
        static_cast<int>(degreeOf(integrand.numerator));
    report["relative_degree"]=relativeDegree;
    if(relativeDegree<2) {
        const bool positive=(integrand.numerator.rbegin()->second/integrand.denominator.rbegin()->second)>0;
        report["outcome"]=positive?"divergent_positive":"divergent_negative";
        report["verification"]="exact_rational_tail";
        report["evidence"]="exact_identity_checked";
        report["text"]="The exact rational tail has fixed sign and fails the integrable degree bound.";
        return report;
    }

    const auto compactNumerator=ring.multiply(compact(integrand.numerator),
                                             ring.power(denominator,static_cast<unsigned>(relativeDegree-2)));
    const auto integrandSource="("+ring.source(compactNumerator)+")/("+ring.source(compactDenominator)+")";
    auto bounded=request;
    bounded["entries"]={integrandSource};
    bounded["lower"]="0";
    bounded["upper"]="1";
    bounded["conditions"]=Json::array();
    ScalarContext intervalContext(false,[&](std::size_t amount){ring.context.tick(amount);});
    auto integral=executeFlint(intervalContext,bounded,"certify_integral");
    if(!integral)throw Error(4,"Validated improper quadrature requires the optional FLINT backend.");
    integral->update(report);
    // Preserve the finite-panel solver's distinction between enclosure and unresolved coverage.
    const bool enclosure=integral->contains("entries");
    if(!enclosure) {
        (*integral)["execution"]="partial";
        (*integral)["coverage"]="unresolved_compact_interval";
        (*integral)["conditions"]=Json::array();
    }
    (*integral)["transformed_integrand"]=integrandSource;
    return std::move(*integral);
}
} // namespace improper_quadrature