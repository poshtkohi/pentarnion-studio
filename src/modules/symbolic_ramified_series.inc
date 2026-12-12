namespace ramified_series {
struct Scaling {
    int valuation;
    int ramification;
    bool operator==(const Scaling&) const=default;
};

using Coefficients=std::vector<Rational>;
// Weight the exponents of P(x,y) after x=t^(±q), y=t^p z.
int weight(const Monomial& powers,Scaling scaling,bool infinity) {
    return (infinity?-1:1)*scaling.ramification*powers[0]+scaling.valuation*powers[1];
}

int initialWeight(const Polynomial& equation,Scaling scaling,bool infinity) {
    return weight(std::ranges::min_element(equation,{},[&](const auto& term) {
        return weight(term.first,scaling,infinity);
    })->first,scaling,infinity);
}

std::pair<Rational,Rational> leadingEquation(Ring& ring,const Polynomial& equation,
    Scaling scaling,bool infinity,const Rational& leading) {
    const auto minimum=initialWeight(equation,scaling,infinity);
    Rational residue=0,derivative=0;
    for(const auto& [powers,coefficient]:equation) {
        if(weight(powers,scaling,infinity)!=minimum)continue;
        const unsigned degree=powers[1];
        residue+=coefficient*scalarPower(ring,leading,degree);
        if(degree)derivative+=degree*coefficient*scalarPower(ring,leading,degree-1);
        checkCoefficient(residue);
        checkCoefficient(derivative);
    }
    return {residue,derivative};
}

std::vector<Scaling> candidateScalings(Ring& ring,const Polynomial& equation,bool infinity,bool bounded=true) {
    std::vector<Scaling> candidates;
    for(auto first=equation.begin();first!=equation.end();++first)
        for(auto second=std::next(first);second!=equation.end();++second) {
            ring.context.tick();
            int p=(infinity?-1:1)*(int(second->first[0])-int(first->first[0]));
            int q=int(first->first[1])-int(second->first[1]);
            if(q==0)continue;
            if(q<0) { p=-p; q=-q; }
            const auto divisor=std::gcd(p,q);
            const Scaling candidate{p/divisor,q/divisor};
            if((!bounded||(candidate.ramification<=16&&std::abs(candidate.valuation)<=64))&&
               std::ranges::find(candidates,candidate)==candidates.end())candidates.push_back(candidate);
        }
    return candidates;
}

Coefficients multiply(Ring& ring,const Coefficients& a,const Coefficients& b,std::size_t count) {
    Coefficients out(count);
    for(std::size_t i=0;i<std::min(a.size(),count);++i) {
        if(a[i]==0)continue;
        for(std::size_t j=0;j<std::min(b.size(),count-i);++j) {
            ring.context.tick();
            out[i+j]+=a[i]*b[j];
            checkCoefficient(out[i+j]);
        }
    }
    return out;
}

Coefficients residual(Ring& ring,const std::vector<Coefficients>& byPower,
                     const Coefficients& series,std::size_t count) {
    Coefficients out(count);
    for(auto i=byPower.rbegin();i!=byPower.rend();++i) {
        out=multiply(ring,out,series,count);
        for(std::size_t j=0;j<count;++j) {
            out[j]+=i->at(j);
            checkCoefficient(out[j]);
        }
    }
    return out;
}

Polynomial shiftLeadingRoot(Ring& ring,const Polynomial& equation,Scaling scaling,bool infinity,
                            const Rational& leading,int minimum) {
    auto transformed=ring.zero();
    for(const auto& [powers,coefficient]:equation) {
        const auto shiftedWeight=weight(powers,scaling,infinity)-minimum;
        if(shiftedWeight>64)throw Error(7,"The refined Newton edge exceeds exponent 64.");
        unsigned choose=1;
        for(unsigned j=0;j<=powers[1];++j) {
            Monomial monomial{};
            monomial[0]=static_cast<std::uint8_t>(shiftedWeight);
            monomial[1]=static_cast<std::uint8_t>(j);
            ring.addTerm(transformed,monomial,coefficient*choose*scalarPower(ring,leading,powers[1]-j));
            if(j<powers[1])choose=choose*(powers[1]-j)/(j+1);
        }
    }
    return transformed;
}

#include "symbolic_automatic_newton_series.inc"

Json compute(Ring& ring,const Json& request) {
    const auto automaticMode=request.value("auto_refine",0);
    if(automaticMode==1) return automatic::compute(ring,request);
    if(automaticMode!=0||request.contains("generator")||request.contains("branch")||request.contains("max_depth"))
        throw Error(1,"Use auto_refine=1 with generator, branch and max_depth.");
    if(ring.ids.size()!=2||request.at("entries").size()!=1)
        throw Error(1,"Ramified series requires one equation and independent symbols [x;y].");
    differential_operator::requireExact(ring);
    auto equation=ring.polynomial(request.at("entries").front());
    requireBoundedFactorInput(ring,equation,2,24);
    const auto leadingPolynomial=ring.polynomial(request.at("leading"));
    if(!constantPolynomial(leadingPolynomial))
        throw Error(1,"The leading coefficient must be rational and independent of both variables.");
    std::vector<Rational> leadingTerms{constantCoefficient(leadingPolynomial)};
    if(request.contains("refinements"))
        for(const auto& polynomial:ring.polynomials(request.at("refinements"),3)) {
            if(!constantPolynomial(polynomial)||polynomial.empty())
                throw Error(1,"Newton refinements require nonzero rational leading roots.");
            leadingTerms.push_back(constantCoefficient(polynomial));
        }
    const auto count=request.value("terms",12);
    const auto at=request.value("at",std::string("zero"));
    if(equation.empty()||leadingTerms.front()==0||count<1||count>48||(at!="zero"&&at!="infinity"))
        throw Error(1,"Use a nonzero equation and nonzero rational leading term, 1..48 terms, and zero or infinity.");
    bool infinity=at=="infinity";
    std::vector<Scaling> candidates;
    if(request.contains("valuation")||request.contains("ramification")) {
        const auto p=request.value("valuation",0);
        const auto q=request.value("ramification",1);
        if(p < -64 || p > 64 || q<1 || q>16)
            throw Error(1,"Use valuation numerator in -64..64 and ramification 1..16.");
        const auto divisor=std::gcd(p,q);
        candidates.push_back({p/divisor,q/divisor});
    } else candidates=candidateScalings(ring,equation,infinity);
    std::vector<std::pair<int,Rational>> prefix;
    int valuation=0,ramification=1,residualWeight=0,minimum=0;
    Scaling scaling{};
    Rational pivot;
    for(std::size_t depth=0;depth<leadingTerms.size();++depth) {
        const bool final=depth+1==leadingTerms.size();
        std::vector<std::pair<Scaling,Rational>> choices;
        for(const auto candidate:candidates) {
            if(depth>0&&candidate.valuation<=0)continue;
            auto [value,derivative]=leadingEquation(ring,equation,candidate,infinity,leadingTerms[depth]);
            if(value==0&&(final==(derivative!=0)))choices.emplace_back(candidate,std::move(derivative));
        }
        if(choices.size()!=1) {
            auto report=status("unresolved","rational_newton_polygon_branches_with_simple_final_edge");
            report["outcome"]=choices.empty()?"no_supported_simple_branch":"ambiguous_leading_branch";
            report["matching_branches"]=choices.size();
            return report;
        }
        std::tie(scaling,pivot)=choices.front();
        minimum=initialWeight(equation,scaling,infinity);
        valuation=valuation*scaling.ramification+scaling.valuation;
        ramification*=scaling.ramification;
        residualWeight=residualWeight*scaling.ramification+minimum;
        for(auto& [exponent,coefficient]:prefix) {
            (void)coefficient;
            exponent*=scaling.ramification;
        }
        if(ramification>16)throw Error(7,"The refined series requires overall ramification above sixteen.");
        if(final)break;
        prefix.emplace_back(valuation,leadingTerms[depth]);
        equation=shiftLeadingRoot(ring,equation,scaling,infinity,leadingTerms[depth],minimum);
        infinity=false;
        candidates=candidateScalings(ring,equation,false);
    }
    const auto highest=std::ranges::max_element(equation,{},[](const auto& term){return term.first[1];})->first[1];
    std::vector<Coefficients> normalized(highest+1,Coefficients(static_cast<std::size_t>(count)));
    for(const auto& [powers,coefficient]:equation) {
        const int j=weight(powers,scaling,infinity)-minimum;
        if(j<count)normalized[powers[1]][static_cast<std::size_t>(j)]=coefficient;
    }
    Coefficients series(static_cast<std::size_t>(count));
    series.front()=leadingTerms.back();
    for(std::size_t i=1;i<series.size();++i) {
        series[i]=-residual(ring,normalized,series,i+1)[i]/pivot;
        checkCoefficient(series[i]);
    }
    const auto check=residual(ring,normalized,series,series.size());
    if(std::ranges::any_of(check,[](const auto& value){return value!=0;}))
        throw Error(4,"The formal series failed exact residual verification.");
    const auto firstExponent=prefix.empty()?valuation:prefix.front().first;
    const auto offset=static_cast<std::size_t>(valuation-firstExponent);
    if(offset+series.size()>96)
        throw Error(7,"The refined series exceeds 96 slots on its final ramified exponent grid.");
    std::vector<Polynomial> entries(offset,ring.zero());
    for(const auto& [exponent,coefficient]:prefix)entries[exponent-firstExponent]=ring.constant(coefficient);
    for(const auto& coefficient:series)entries.push_back(ring.constant(coefficient));
    auto report=result(ring,entries,"algebraic_certificate_verified","rational_newton_polygon_branches_with_simple_final_edge");
    report["outcome"]="verified";
    report["matching_branches"]=1;
    report["at"]=at;
    report["valuation"]=firstExponent;
    report["ramification"]=ramification;
    report["residual_order"]=residualWeight+count;
    return report;
}
} // namespace ramified_series
