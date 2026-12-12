// Complete rank-one search on the supported Fuchsian class, including exact exponential gauges.
namespace fuchsian_factor {
#ifdef PENTA_HAVE_FLINT
constexpr auto scope="exhaustive_rank_one_over_Qx_up_to_regular_singular_gauge";

struct Pole {
    Rational point;
    Polynomial factor;
    Polynomial indicial;
    std::vector<Rational> exponents;
};

struct FuchsianData {
    std::string diagnostic;
    std::vector<Pole> poles;
    Polynomial atInfinity;
    std::vector<Rational> infinityExponents;
};

Column gauge(ParameterField& field,const Column& input,const RF& logarithmicRate) {
    if(logarithmicRate==RF{})return input;
    const Column shift{logarithmicRate,RF{1,{}}};
    Column result(1),power{RF{1,{}}};
    for(std::size_t i=0;i<input.size();++i) {
        addScaled(field,result,power,input[i]);
        if(i+1<input.size())power=compose(field,shift,power);
    }
    trim(result);
    return result;
}

std::vector<PolynomialFactor> verifiedFactors(Ring& ring,const Polynomial& value) {
    if(constantPolynomial(value))return {};
    requireBoundedFactorInput(ring,value,1,64);
    auto factors=factorWithFlint(ring,value,false,64);
    auto reconstructed=ring.constant(1);
    for(const auto& factor:factors)
        reconstructed=ring.multiply(reconstructed,ring.power(factor.value,factor.multiplicity));
    if(reconstructed!=ring.monic(value))
        throw Error(4,"Exact Fuchsian factorization failed to reconstruct its polynomial.");
    return factors;
}

std::vector<Rational> rationalRoots(Ring& ring,const Polynomial& indicial) {
    std::vector<Rational> roots;
    for(const auto& factor:verifiedFactors(ring,indicial)) {
        if(factor.value.rbegin()->first[0]!=1)continue;
        Rational root=-constantCoefficient(factor.value)/factor.value.rbegin()->second;
        if(atPoint(ring,indicial,root)!=0)
            throw Error(4,"A rational indicial exponent failed exact substitution.");
        roots.push_back(std::move(root));
    }
    std::ranges::sort(roots);
    return roots;
}

Polynomial fallingIndicial(Ring& ring,const std::vector<Rational>& leadingLimits) {
    auto falling=ring.constant(1),result=ring.zero();
    Monomial variable{};
    variable[0]=1;
    for(std::size_t j=0;j<leadingLimits.size();++j) {
        ring.addScaled(result,falling,{},leadingLimits[j]);
        auto factor=ring.constant(-Rational(j));
        ring.addTerm(factor,variable,1);
        falling=ring.multiply(falling,factor);
    }
    return result;
}

FuchsianData analyze(ParameterField& field,const Column& monic) {
    auto& ring=field.ring;
    const auto n=monic.size()-1;
    FuchsianData result{{},{},ring.zero(),{}};
    std::vector<Ring::Fraction> coefficients;
    std::vector<Rational> infinityLimits(monic.size(),0);
    infinityLimits.back()=1;
    for(std::size_t j=0;j<n;++j) {
        coefficients.push_back(field.toFraction(monic[j]));
        const auto& [numerator,denominator]=coefficients.back();
        if(numerator.empty())continue;
        const auto top=numerator.rbegin()->first[0],bottom=denominator.rbegin()->first[0];
        if(static_cast<std::size_t>(top)+n-j>bottom) {
            result.diagnostic="The normalized coefficient violates the regular-singular condition at infinity.";
            return result;
        }
        if(static_cast<std::size_t>(top)+n-j==bottom)
            infinityLimits[j]=numerator.rbegin()->second/denominator.rbegin()->second;
    }
    for(const auto& coefficient:coefficients) {
        for(const auto& factor:verifiedFactors(ring,coefficient.denominator)) {
            if(factor.value.rbegin()->first[0]!=1) {
                result.diagnostic="A finite singularity lies outside the supported rational split pole class.";
                return result;
            }
            if(std::ranges::any_of(result.poles,[&](const auto& pole){return pole.factor==factor.value;}))continue;
            const Rational point=-constantCoefficient(factor.value)/factor.value.rbegin()->second;
            result.poles.push_back({point,factor.value,ring.zero(),{}});
        }
    }
    std::ranges::sort(result.poles,{},&Pole::point);
    for(auto& pole:result.poles) {
        std::vector<Rational> limits(monic.size(),0);
        limits.back()=1;
        for(std::size_t j=0;j<n;++j) {
            const auto& [numerator,denominator]=coefficients[j];
            if(numerator.empty())continue;
            auto regularPart=denominator;
            std::size_t multiplicity=0;
            for(;;) {
                auto division=ring.divide(regularPart,{pole.factor});
                if(!division.remainder.empty())break;
                regularPart=std::move(division.quotients.front());
                if(++multiplicity>n-j) {
                    result.diagnostic="A normalized coefficient violates the regular-singular condition at a finite pole.";
                    return result;
                }
            }
            if(multiplicity==n-j) {
                const auto regular=atPoint(ring,regularPart,pole.point);
                if(!regular||atPoint(ring,numerator,pole.point)==0)
                    throw Error(4,"Rational coefficient normalization lost a local valuation.");
                // The certified pole factor is monic and linear, so its derivative is one.
                limits[j]=atPoint(ring,numerator,pole.point)/regular;
            }
        }
        pole.indicial=fallingIndicial(ring,limits);
        pole.exponents=rationalRoots(ring,pole.indicial);
    }
    result.atInfinity=fallingIndicial(ring,infinityLimits);
    result.infinityExponents=rationalRoots(ring,result.atInfinity);
    return result;
}

struct SearchHit {
    RF rate,polynomial;
    std::vector<Rational> exponents;
    Rational infinityExponent;
    unsigned degreeBound;
};

struct SearchState {
    const unsigned maxDegree;
    const std::size_t maxFamilies;
    std::size_t tested=0,enumerated=0;
    bool exhausted=true;
    std::optional<SearchHit> hit;
};

void search(ParameterField& field,const Column& regular,const FuchsianData& data,SearchState& state,
            std::vector<Rational>& chosen,const RF& fixedRate,const Rational& sum) {
    if(state.hit||state.enumerated>=state.maxFamilies) {
        if(!state.hit)state.exhausted=false;
        return;
    }
    auto& ring=field.ring;
    ring.context.tick();
    if(chosen.size()<data.poles.size()) {
        const auto& pole=data.poles[chosen.size()];
        for(const auto& exponent:pole.exponents) {
            chosen.push_back(exponent);
            const auto part=field.fromFraction(canonicalRationalFunction(ring,{ring.constant(exponent),pole.factor}));
            search(field,regular,data,state,chosen,field.add(fixedRate,part),sum+exponent);
            chosen.pop_back();
            if(state.hit||state.enumerated>=state.maxFamilies) {
                // At a capped tree frontier there may be unvisited tuples.
                if(!state.hit && &exponent!=&pole.exponents.back())state.exhausted=false;
                break;
            }
        }
        return;
    }
    ++state.enumerated;
    std::optional<Column> shifted;
    for(const auto& infinity:data.infinityExponents) {
        const Rational degree=infinity-sum;
        if(degree<0||denominator(degree)!=1)continue;
        if(degree>state.maxDegree) {
            state.exhausted=false;
            continue;
        }
        if(!shifted)shifted=gauge(field,regular,fixedRate);
        ++state.tested;
        const auto degreeBound=degree.convert_to<unsigned>();
        const auto witness=findRationalSolution(field,*shifted,ring.constant(1),degreeBound);
        if(!witness)continue;
        const auto derivative=metric_geometry::derivative(field,*witness,0);
        const auto rate=field.add(fixedRate,field.multiply(derivative,inverse(field,*witness)));
        state.hit=SearchHit{rate,*witness,chosen,infinity,degreeBound};
        return;
    }
}

#endif

Json compute(Ring& ring,const Json& request) {
#ifndef PENTA_HAVE_FLINT
    (void)ring;
    (void)request;
    throw Error(4,"Fuchsian rank-one factor search requires the native FLINT factorization backend.");
#else
    requireDomain(ring);
    ParameterField field{ring};
    const auto original=read(field,request.at("entries"));
    if(order(original)<2)throw Error(1,"Supply a differential operator of order at least two.");
    const auto maxDegree=request.value("max_degree",32u);
    const auto maxFamilies=request.value("max_families",256u);
    if(maxDegree>64||!maxFamilies||maxFamilies>4096)
        throw Error(1,"Choose max_degree in 0..64 and max_families in 1..4096.");
    const auto leading=field.toFraction(original.back());
    ring.context.condition("nonzero",ring.expression(leading.numerator));
    auto monic=original;
    const auto reciprocal=inverse(field,original.back());
    for(auto& coefficient:monic)coefficient=field.multiply(coefficient,reciprocal);
    RF initialGauge;
    std::string gaugeMode="identity";
    if(request.contains("logarithmic_rate")) {
        initialGauge=field.fromFraction(readRationalFunction(ring,request.at("logarithmic_rate")));
        gaugeMode="supplied_rational_exponential";
    }
    auto regular=gauge(field,monic,initialGauge);
    auto data=analyze(field,regular);
    if(!request.contains("logarithmic_rate")&&!data.diagnostic.empty()) {
        const Rational scale=-Rational(1)/(monic.size()-1);
        const auto average=field.multiply(monic[monic.size()-2],RF{scale,{}});
        if(average!=RF{}) {
            initialGauge=average;
            regular=gauge(field,monic,average);
            data=analyze(field,regular);
            gaugeMode="automatic_trace_gauge";
        }
    }
    auto report=status("no_match",scope);
    report["left_order"]=order(original);
    report["gauge_mode"]=std::move(gaugeMode);
    report["fuchsian_gauge"]=render(field,initialGauge);
    report["rank_one_search_complete"]=0;
    if(!data.diagnostic.empty()) {
        report["outcome"]="fuchsian_class_unsupported";
        report["diagnostic"]=std::move(data.diagnostic);
        recordGuards(ring,report,{});
        return report;
    }
    auto poles=Json::array(),infinity=Json::array();
    for(const auto& pole:data.poles) {
        auto exponents=Json::array();
        for(const auto& exponent:pole.exponents)exponents.push_back(exponent.str());
        poles.push_back({{"point",pole.point.str()},{"indicial",ring.source(pole.indicial)},
                         {"rational_exponents",std::move(exponents)}});
    }
    for(const auto& exponent:data.infinityExponents)infinity.push_back(exponent.str());
    report["fuchsian_data"]={{"finite_poles",std::move(poles)},
                              {"infinity_indicial",ring.source(data.atInfinity)},
                              {"infinity_x_exponents",std::move(infinity)}};
    SearchState state{maxDegree,maxFamilies,0,0,true,{}};
    std::vector<Rational> residues;
    if(!data.infinityExponents.empty()&&std::ranges::none_of(data.poles,[](const auto& pole){return pole.exponents.empty();}))
        search(field,regular,data,state,residues,RF{},Rational(0));
    report["rank_one_families_tested"]=state.tested;
    report["rank_one_residue_tuples"]=state.enumerated;
    if(!state.hit) {
        report["outcome"]=state.exhausted?"no_rational_rank_one_factor":"rank_one_search_unresolved";
        report["rank_one_search_complete"]=state.exhausted?1:0;
        report["verification"]=state.exhausted?"algebraic_certificate_verified":"bounded_search";
        report["verification_method"]="verified_local_indicial_exhaustion_and_exact_polynomial_kernels";
        recordGuards(ring,report,{});
        return report;
    }
    const auto rate=field.add(initialGauge,state.hit->rate);
    const Column divisor{field.negate(rate),RF{1,{}}};
    const auto division=divideRight(field,original,divisor);
    if(order(division.remainder)>=0)
        throw Error(4,"A Fuchsian rank-one candidate failed exact ordered recomposition.");
    auto selectedFinite=Json::array();
    for(const auto& exponent:state.hit->exponents)selectedFinite.push_back(exponent.str());
    report["fuchsian_data"]["selected_finite_gauge_exponents"]=std::move(selectedFinite);
    report["fuchsian_data"]["selected_infinity_degree_bound_exponent"]=state.hit->infinityExponent.str();
    report["fuchsian_data"]["polynomial_degree_bound"]=state.hit->degreeBound;
    report["rank_one_search_complete"]=1;
    report["verification"]="algebraic_certificate_verified";
    report["verification_method"]="local_indicial_gauges_exact_polynomial_kernel_and_ordered_recomposition";
    report["outcome"]="exact_factor";
    report["coefficient_domain"]="rational_function_field";
    report.update(column(field,division.quotient));
    report["right_order"]=1;
    report["result_order"]=order(division.quotient);
    report["right_factor"]=column(field,divisor);
    report["remainder"]=column(field,division.remainder);
    report["polynomial_witness"]=render(field,state.hit->polynomial);
    report["logarithmic_derivative"]=render(field,rate);
    recordGuards(ring,report,{"right_factor","remainder"});
    return report;
#endif
}
} // namespace fuchsian_factor
