// Exact endpoint valuations and power substitutions for algebraically weighted quadrature.
namespace weighted_quadrature {

Rational constantOption(Ring& ring,const Json& request,const char* key,const Rational& fallback) {
    if(!request.contains(key))return fallback;
    const auto value=ring.polynomial(request.at(key));
    if(!constantPolynomial(value))throw Error(1,"Weighted quadrature endpoints and exponents must be exact rationals.");
    return constantCoefficient(value);
}

Polynomial coordinate(Ring& ring) {
    auto result=ring.zero();
    Monomial power{};
    power[0]=1;
    ring.addTerm(result,power,1);
    return result;
}

unsigned strip(Ring& ring,Polynomial& input,const Polynomial& factor) {
    if(input.empty())return 0;
    unsigned multiplicity=0;
    for(;;) {
        auto division=ring.divide(input,{factor});
        if(!division.remainder.empty())return multiplicity;
        input=std::move(division.quotients.front());
        ++multiplicity;
    }
}

bool intervalNonzero(Ring& ring,const Polynomial& input,const Rational& a,const Rational& b) {
    if(input.empty())return false;
    if(constantPolynomial(input))return true;
    const auto squarefree=ring.exactQuotient(input,ring.gcd(input,ring.derivative(input,0)));
    const auto sturm=sturmSequence(ring,squarefree);
    return variations(ring,sturm,a)==variations(ring,sturm,b);
}

struct Endpoints {
    Rational lower;
    std::optional<Rational> upper;
    Polynomial leftFactor,rightFactor;
};

bool openNonzero(Ring& ring,Polynomial value,const Endpoints& endpoints) {
    if(value.empty())return false;
    strip(ring,value,endpoints.leftFactor);
    if(endpoints.upper) {
        strip(ring,value,endpoints.rightFactor);
        return intervalNonzero(ring,value,endpoints.lower,*endpoints.upper);
    }
    const auto t=coordinate(ring);
    auto numerator=ring.constant(endpoints.lower);
    ring.addScaled(numerator,t,{},1-endpoints.lower);
    auto denominator=ring.constant(1);
    ring.addScaled(denominator,t,{},-1);
    return improper_quadrature::neverZero(ring,improper_quadrature::compactify(ring,value,numerator,denominator));
}

std::string integerPower(const std::string& base,int exponent) {
    if(exponent<0||exponent>32)throw Error(7,"A regularized endpoint power exceeds 32.");
    if(exponent==0)return "1";
    return "("+base+")^"+std::to_string(exponent);
}

std::string positivePower(const std::string& base,const Rational& exponent) {
    if(exponent==0)return "1";
    if(denominator(exponent)==1&&exponent>=0&&exponent<=32)
        return integerPower(base,exponent.convert_to<int>());
    return "exp(("+exponent.str()+")*log("+base+"))";
}

Polynomial substitute(Ring& ring,const Polynomial& value,const Polynomial& argument) {
    auto output=ring.zero();
    for(const auto& [power,coefficient]:value) {
        ring.addScaled(output,ring.power(argument,power[0]),{},coefficient);
    }
    return output;
}

int integerValue(const Rational& value) {
    if(denominator(value)!=1||value<0||value>32)
        throw Error(7,"A power substitution exceeds its nonnegative integer exponent limit.");
    return value.convert_to<int>();
}

unsigned substitutionOrder(const Rational& exponent) {
    return denominator(exponent).convert_to<unsigned>();
}

std::string finitePanel(Ring& ring,const Ring::Fraction& body,const Endpoints& endpoints,
                        const Rational& p,const Rational& q,bool right) {
    const auto& near=right?q:p;
    const auto& far=right?p:q;
    const auto order=substitutionOrder(near);
    const auto t=ring.source(coordinate(ring));
    const Rational half=(*endpoints.upper-endpoints.lower)/2;
    auto argument=ring.constant(right?*endpoints.upper:endpoints.lower);
    const Rational displacement=right?Rational(-half):half;
    ring.addScaled(argument,ring.power(coordinate(ring),order),{},displacement);
    auto farBase=ring.constant(2*half);
    ring.addScaled(farBase,ring.power(coordinate(ring),order),{},-half);
    const auto numerator=ring.source(substitute(ring,body.numerator,argument));
    const auto denominator=ring.source(substitute(ring,body.denominator,argument));
    const Rational jacobian=half*order;
    const Rational nearPower=(near+1)*order-1;
    return "("+jacobian.str()+")*"+positivePower(half.str(),near)+"*"+
        integerPower(t,integerValue(nearPower))+"*"+positivePower(ring.source(farBase),far)+
        "*("+numerator+")/("+denominator+")";
}

std::string halfLinePanel(Ring& ring,const Ring::Fraction& body,const Rational& lower,
                          const Rational& p,int relativeDegree) {
    const auto t=coordinate(ring);
    auto oneMinus=ring.constant(1);
    ring.addScaled(oneMinus,t,{},-1);
    const auto order=substitutionOrder(p);
    const auto denominator=ring.power(oneMinus,order);
    auto numerator=ring.power(t,order);
    ring.addScaled(numerator,denominator,{},lower);
    const auto compactNumerator=improper_quadrature::compactify(ring,body.numerator,numerator,denominator);
    const auto compactDenominator=improper_quadrature::compactify(ring,body.denominator,numerator,denominator);
    const Rational leftPower=(p+1)*order-1;
    const Rational rightPower=(Rational(relativeDegree)-p-1)*order-1;
    return std::to_string(order)+"*"+integerPower(ring.source(t),integerValue(leftPower))+"*"+
        integerPower(ring.source(oneMinus),integerValue(rightPower))+"*("+ring.source(compactNumerator)+
        ")/("+ring.source(compactDenominator)+")";
}

Json integrate(Ring& ring,const Json& request) {
    const auto& entries=request.at("entries");
    if(ring.ids.size()!=1||ring.context.complex()||ring.context.approximate()||
       !entries.is_array()||entries.size()!=1||!request.contains("lower"))
        throw Error(1,"Weighted improper quadrature needs a rational body and exact endpoints.");
    auto body=ring.fraction(ring.graph(entries.at(0)));
    const auto lower=constantOption(ring,request,"lower",0);
    Endpoints endpoints{lower,{},coordinate(ring),ring.zero()};
    ring.addScaled(endpoints.leftFactor,ring.constant(-lower),{},1);
    if(request.contains("upper")) {
        endpoints.upper=constantOption(ring,request,"upper",0);
        if(*endpoints.upper<=lower)throw Error(1,"The finite upper endpoint must exceed the lower endpoint.");
        endpoints.rightFactor=coordinate(ring);
        ring.addScaled(endpoints.rightFactor,ring.constant(-*endpoints.upper),{},1);
    }
    if(!endpoints.upper&&request.contains("upper_exponent"))
        throw Error(1,"upper_exponent requires a finite upper endpoint.");
    auto p=constantOption(ring,request,"lower_exponent",0),q=constantOption(ring,request,"upper_exponent",0);
    if(ring.context.approximate()||p< -8||p>8||q< -8||q>8||denominator(p)>8||denominator(q)>8)
        throw Error(1,"Use exact endpoint exponents in [-8,8] with denominators at most eight.");
    const auto tolerance=constantOption(ring,request,"tolerance",1);
    if(tolerance<=0)throw Error(1,"Quadrature tolerance must be strictly positive.");
    Json report={{"execution","completed"},{"coverage","complete_for_declared_scope"},
        {"representation","weighted_improper_rational_integral"},{"method","Exact valuations, power substitution and Arb quadrature"},
        {"conditions",Json::array()},{"lower_bound",lower.str()}};
    if(endpoints.upper)report["upper_bound"]=endpoints.upper->str();
    const auto domainFailure=[&] {
        report["execution"]="partial";
        report["coverage"]="domain_excluded";
        report["outcome"]="domain_pole_or_exclusion";
        report["evidence"]="unchecked";
        report["diagnostic"]="The rational body or a source condition is undefined inside the interval.";
        return report;
    };
    if(!openNonzero(ring,body.denominator,endpoints))return domainFailure();
    Rational sample=lower+1;
    if(endpoints.upper)sample=(lower+*endpoints.upper)/2;
    auto checked=Json::array();
    for(const auto& guard:ring.context.conditions()) {
        const auto fraction=ring.fraction(expressionGraph(ring.context,guard.expression));
        if(!openNonzero(ring,fraction.denominator,endpoints))return domainFailure();
        if(guard.relation=="nonnegative"&&fraction.numerator.empty())continue;
        if(!openNonzero(ring,fraction.numerator,endpoints))return domainFailure();
        if(guard.relation!="nonzero"&&
           ((guard.relation!="positive"&&guard.relation!="branch"&&guard.relation!="nonnegative")||
            atPoint(ring,fraction.numerator,sample)/atPoint(ring,fraction.denominator,sample)<=0))
            return domainFailure();
        checked.push_back({{"relation",guard.relation},{"expression",ring.context.source(guard.expression)}});
    }
    report["verified_domain_conditions"]=std::move(checked);
    if(body.numerator.empty()) {
        report["outcome"]="enclosed";
        report["verification"]="exact_identity_checked";
        report["evidence"]="exact_identity_checked";
        report["entries"]={"0","0"};
        report["rows"]=2;
        report["columns"]=1;
        return report;
    }
    const auto lp=strip(ring,body.numerator,endpoints.leftFactor);
    const auto ld=strip(ring,body.denominator,endpoints.leftFactor);
    p+=Rational(lp)-ld;
    int relativeDegree=0;
    if(endpoints.upper) {
        const auto up=strip(ring,body.numerator,endpoints.rightFactor);
        const auto ud=strip(ring,body.denominator,endpoints.rightFactor);
        q+=Rational(up)-ud;
        if((up+ud)%2)
            for(auto& term:body.numerator)term.second=-term.second;
    } else {
        relativeDegree=static_cast<int>(improper_quadrature::degreeOf(body.denominator))-
            static_cast<int>(improper_quadrature::degreeOf(body.numerator));
        q=Rational(relativeDegree)-p-2;
    }
    report["weighted_endpoint_data"]={{"lower_valuation",p.str()},{"upper_or_inverse_tail_valuation",q.str()}};
    if(p<=-1||q<=-1) {
        const bool left=p<=-1,right=q<=-1;
        const auto signAt=[&](const Rational& x) {
            return atPoint(ring,body.numerator,x)/atPoint(ring,body.denominator,x)>0;
        };
        const bool leftPositive=left&&signAt(lower);
        const bool rightPositive=right&&(endpoints.upper?signAt(*endpoints.upper):
            body.numerator.rbegin()->second/body.denominator.rbegin()->second>0);
        report["outcome"]=left&&right&&leftPositive!=rightPositive?"divergent_opposite_sides":
            (leftPositive||rightPositive?"divergent_positive":"divergent_negative");
        report["verification"]="exact_endpoint_valuation";
        report["evidence"]="exact_identity_checked";
        return report;
    }
    std::vector<std::string> panels;
    if(endpoints.upper) {
        panels.push_back(finitePanel(ring,body,endpoints,p,q,false));
        panels.push_back(finitePanel(ring,body,endpoints,p,q,true));
    } else panels.push_back(halfLinePanel(ring,body,lower,p,relativeDegree));
    Rational resultLow=0,resultHigh=0;
    Json evidence=Json::array();
    for(const auto& panel:panels) {
        auto bounded=request;
        bounded.erase("tolerance");
        bounded["entries"]={panel};
        bounded["lower"]="0";
        bounded["upper"]="1";
        bounded["conditions"]=Json::array();
        ScalarContext intervalContext(false,[&](std::size_t amount){ring.context.tick(amount);});
        auto result=executeFlint(intervalContext,bounded,"certify_integral");
        if(!result)throw Error(4,"Weighted improper quadrature requires the optional FLINT backend.");
        if(!result->contains("entries")) {
            report["execution"]="partial";
            report["coverage"]="unresolved_compact_interval";
            report["outcome"]="inconclusive";
            report["evidence"]="unchecked";
            report["diagnostic"]=result->value("diagnostic",std::string{});
            return report;
        }
        const auto endpoint=[&](std::size_t index) {
            return quadratic_field::rationalFromGraph(ring.graph(result->at("entries").at(index)));
        };
        resultLow+=endpoint(0);
        resultHigh+=endpoint(1);
        evidence.push_back({{"transformed_integrand",panel},{"panels_certified",result->at("panels_certified")}});
    }
    const bool widthMet=!request.contains("tolerance")||resultHigh-resultLow<=tolerance;
    report["outcome"]=widthMet?"enclosed":"enclosed_width_not_met";
    report["verification"]="interval_certified";
    report["evidence"]="interval_certified";
    report["weighted_endpoint_data"]["compact_intervals"]=std::move(evidence);
    report["entries"]={resultLow.str(),resultHigh.str()};
    report["rows"]=2;
    report["columns"]=1;
    return report;
}

} // namespace weighted_quadrature
