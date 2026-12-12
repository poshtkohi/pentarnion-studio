// The last coordinate is the caller's candidate primitive coordinate.
namespace shape_position {

constexpr unsigned maxParameterDegree=32;
constexpr std::size_t maxQuotientCandidates=16'384;

std::optional<std::size_t> quotientDimension(Ring& ring,const Groebner& basis,
                                             const std::vector<unsigned>& purePowers) {
    std::size_t candidates=1;
    for(const auto power:purePowers) {
        if(candidates>maxQuotientCandidates/power)return {};
        candidates*=power;
    }
    std::size_t dimension=0;
    for(std::size_t index=0;index<candidates;++index) {
        ring.context.tick(basis.generators.size()+1);
        auto combinations=index;
        Monomial monomial{};
        for(std::size_t axis=0;axis<purePowers.size();++axis) {
            monomial[axis]=static_cast<std::uint8_t>(combinations%purePowers[axis]);
            combinations/=purePowers[axis];
        }
        if(std::none_of(basis.generators.begin(),basis.generators.end(),[&](const auto& generator) {
            return divides(generator.rbegin()->first,monomial);
        })) ++dimension;
    }
    return dimension;
}

Json certifyEqualIdeals(Ring& ring,const std::vector<Polynomial>& originals,const Groebner& basis,
                       const std::vector<Polynomial>& triangular) {
    Json memberships=Json::array(),reductions=Json::array();
    for(const auto& candidate:triangular) {
        const auto division=ring.divide(candidate,basis.generators);
        if(!division.remainder.empty())throw Error(4,"A proposed triangular generator is outside the original ideal.");
        auto coefficients=std::vector<Polynomial>(originals.size(),ring.zero());
        for(std::size_t j=0;j<basis.generators.size();++j) {
            if(division.quotients[j].empty())continue;
            for(std::size_t i=0;i<originals.size();++i)
                ring.addScaled(coefficients[i],ring.multiply(division.quotients[j],basis.certificates[j][i]),{},1);
        }
        verifyCombination(ring,candidate,ring.zero(),originals,coefficients);
        memberships.push_back(ring.sources(coefficients));
    }
    for(const auto& original:originals) {
        const auto division=ring.divide(original,triangular);
        if(!division.remainder.empty())throw Error(4,"The triangular ideal does not contain an original generator.");
        verifyCombination(ring,original,ring.zero(),triangular,division.quotients);
        reductions.push_back(ring.sources(division.quotients));
    }
    return {{"shape_in_original",std::move(memberships)},{"original_in_shape",std::move(reductions)}};
}

Polynomial powerModulo(Ring& ring,Polynomial factor,unsigned power,const Polynomial& modulus) {
    auto result=ring.constant(1);
    for(;power;power/=2) {
        if(power%2)result=ring.divide(ring.multiply(result,factor),{modulus}).remainder;
        if(power>1)factor=ring.divide(ring.multiply(factor,factor),{modulus}).remainder;
    }
    return result;
}

std::size_t infinityVariations(Ring& ring,const Sturm& sequence,bool negative) {
    std::size_t variations=0;
    int previous=0;
    for(const auto& polynomial:sequence) {
        ring.context.tick();
        const auto& [leading,coefficient]=*polynomial.rbegin();
        int sign=coefficient>0?1:-1;
        if(negative&&degree(leading)%2)sign=-sign;
        if(previous&&previous!=sign)++variations;
        previous=sign;
    }
    return variations;
}

void classifyPoints(Ring& ring,const Polynomial& parameter,Json& report) {
    const auto d=degree(parameter.rbegin()->first);
    if(d>maxParameterDegree) {
        report["coverage"]="shape_verified_without_point_counts";
        report["diagnostic"]="Exact point counts are limited to parameter polynomials of degree 32.";
        return;
    }
    Ring univariate(ring.context,{{"variables",{ring.ids.back()}}});
    const auto f=univariate.polynomial(ring.source(parameter));
    const auto repeated=univariate.gcd(f,univariate.derivative(f,0));
    const auto radical=univariate.exactQuotient(f,repeated);
    if(univariate.multiply(repeated,radical)!=f||
       univariate.gcd(radical,univariate.derivative(radical,0))!=univariate.constant(1)||
       !powerModulo(univariate,radical,d,f).empty())
        throw Error(4,"The parameter polynomial and its square-free root polynomial failed exact verification.");
    const auto sturm=sturmSequence(univariate,radical);
    if(degree(sturm.back().rbegin()->first)!=0)
        throw Error(4,"The exact Sturm sequence did not terminate in a constant.");
    const auto negative=infinityVariations(univariate,sturm,true);
    const auto positive=infinityVariations(univariate,sturm,false);
    const auto total=degree(radical.rbegin()->first);
    if(negative<positive||negative-positive>total||(total-(negative-positive))%2!=0)
        throw Error(4,"The exact real root count is inconsistent with the square-free degree.");
    report["verification"]="exact_ideal_and_point_counts_checked";
    report["squarefree_polynomial"]=univariate.source(radical);
    report["distinct_complex_points"]=total;
    report["distinct_real_points"]=negative-positive;
    report["distinct_nonreal_points"]=total-(negative-positive);
    report["is_radical"]=d==total?1:0;
    report["has_point_counts"]=1;
    report["sturm_variations"]={{"negative_infinity",negative},{"positive_infinity",positive}};
}

Json compute(Ring& ring,const Json& request) {
    const auto count=ring.ids.size();
    if(count<2||count>5||ring.order!=Order::lex||ring.context.complex()||ring.context.approximate())
        throw Error(1,"Shape position requires 2 to 5 exact rational polynomial coordinates in lex order.");
    const auto originals=ring.polynomials(request.at("entries"),8);
    if(ring.context.approximate()||!ring.context.conditions().empty())
        throw Error(1,"Shape position requires polynomial equations with no unresolved source conditions.");
    const auto basis=groebner(ring,originals);
    auto report=status("algebraic_certificate_verified","complete_within_stated_domain_or_search_class");
    report["evidence"]="algebraic_certificate_verified";
    report["representation"]="lexicographic_shape_position";
    report["variables"]=ring.ids;
    report["parameter_coordinate"]=ring.ids.back();
    report["has_point_counts"]=0;
    report["quotient_dimension"]=-1;
    report["dimension_status"]="positive_dimensional";
    report["outcome"]="positive_dimensional";
    std::vector<unsigned> purePowers(count);
    const Polynomial* parameter=nullptr;
    for(std::size_t i=0;i<basis.generators.size();++i) {
        const auto& generator=basis.generators[i];
        const auto& leading=generator.rbegin()->first;
        const auto totalDegree=degree(leading);
        if(totalDegree==0) {
            report["outcome"]="unit_ideal";
            report["dimension_status"]="empty";
            report["text"]="The input ideal contains one and its zero set is empty.";
            report["quotient_dimension"]=0;
            report["has_point_counts"]=1;
            report["distinct_complex_points"]=0;
            report["distinct_real_points"]=0;
            report["distinct_nonreal_points"]=0;
            report["is_radical"]=1;
            report["unit_certificate"]=ring.sources(basis.certificates[i]);
            return report;
        }
        for(std::size_t axis=0;axis<count;++axis) {
            if(leading[axis]!=totalDegree||(purePowers[axis]&&purePowers[axis]<=totalDegree))continue;
            purePowers[axis]=totalDegree;
            if(axis+1==count)parameter=&generator;
        }
    }
    report["leading_pure_powers"]=purePowers;
    if(std::ranges::find(purePowers,0)!=purePowers.end()) {
        report["text"]="A coordinate has no pure power in the lexicographic leading ideal. The zero set has positive dimension.";
        return report;
    }
    report["dimension_status"]="zero_dimensional";
    if(std::any_of(purePowers.begin(),purePowers.end()-1,[](unsigned power){return power!=1;})) {
        if(const auto dimension=quotientDimension(ring,basis,purePowers))report["quotient_dimension"]=*dimension;
        report["outcome"]="zero_dimensional_outside_shape";
        report["coverage"]="dimension_verified_only";
        report["text"]="The ideal is zero-dimensional. The chosen final coordinate does not give lexicographic shape position.";
        return report;
    }
    if(!parameter)throw Error(4,"The shape parameter generator is missing.");
    const auto parameterDegree=purePowers.back();
    const auto isParameterTerm=[&](const auto& term) {return degree(term.first)==term.first[count-1];};
    if(!std::all_of(parameter->begin(),parameter->end(),isParameterTerm))
        throw Error(4,"The shape parameter polynomial is not univariate.");
    std::vector<Polynomial> triangular,coordinates;
    for(std::size_t axis=0;axis+1<count;++axis) {
        Monomial leading{};
        leading[axis]=1;
        auto generator=ring.zero();
        ring.addTerm(generator,leading,1);
        auto remainder=ring.divide(generator,basis.generators).remainder;
        if(!std::all_of(remainder.begin(),remainder.end(),[&](const auto& term) {
            return isParameterTerm(term)&&term.first[count-1]<parameterDegree;
        }))throw Error(4,"A shape coordinate did not reduce to a bounded univariate polynomial.");
        ring.addScaled(generator,remainder,{},-1);
        if(generator.rbegin()->first!=leading)
            throw Error(4,"A shape coordinate does not have its expected leading variable.");
        triangular.push_back(std::move(generator));
        coordinates.push_back(std::move(remainder));
    }
    triangular.push_back(*parameter);
    report["outcome"]="shape_position";
    report["verification"]="exact_ideal_equality_checked";
    report["text"]="Exact lexicographic shape position. Each root of the parameter polynomial determines all remaining coordinates.";
    report["entries"]=ring.sources(triangular);
    report["rows"]=triangular.size();
    report["columns"]=1;
    report["coordinate_polynomials"]=ring.sources(coordinates);
    report["parameter_polynomial"]=ring.source(*parameter);
    report["quotient_dimension"]=parameterDegree;
    report["ideal_certificates"]=certifyEqualIdeals(ring,originals,basis,triangular);
    classifyPoints(ring,*parameter,report);
    return report;
}

} // namespace shape_position
