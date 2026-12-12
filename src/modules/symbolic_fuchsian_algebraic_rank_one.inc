// Regular-singular rank-one search with exact residue fields at irreducible finite divisors.
namespace fuchsian_algebraic {
#ifdef PENTA_HAVE_FLINT
constexpr std::string_view coverage="exact_rank_one_over_Qx_with_irreducible_regular_singular_pole_divisors";

struct NativePolynomial {
    fmpq_poly_t value;
    NativePolynomial() { fmpq_poly_init(value); }
    NativePolynomial(const NativePolynomial&)=delete;
    NativePolynomial& operator=(const NativePolynomial&)=delete;
    ~NativePolynomial() { fmpq_poly_clear(value); }
};

struct NativeAlgebraic {
    qqbar_t value;
    NativeAlgebraic() { qqbar_init(value); }
    NativeAlgebraic(const NativeAlgebraic&)=delete;
    NativeAlgebraic& operator=(const NativeAlgebraic&)=delete;
    NativeAlgebraic(NativeAlgebraic&& other) noexcept:NativeAlgebraic() { qqbar_swap(value,other.value); }
    ~NativeAlgebraic() { qqbar_clear(value); }
};

struct NativeRoots {
    const slong count;
    qqbar_ptr values;
    explicit NativeRoots(slong size):count(size),values(_qqbar_vec_init(size)) {}
    NativeRoots(const NativeRoots&)=delete;
    NativeRoots& operator=(const NativeRoots&)=delete;
    ~NativeRoots() { _qqbar_vec_clear(values,count); }
};

struct FractionTransfer {
    fmpq_t value;
    FractionTransfer() { fmpq_init(value); }
    FractionTransfer(const FractionTransfer&)=delete;
    FractionTransfer& operator=(const FractionTransfer&)=delete;
    ~FractionTransfer() { fmpq_clear(value); }
    void set(const Rational& number) {
        if(fmpq_set_str(value,number.str().c_str(),10)!=0)
            throw Error(4,"Could not transfer an exact pole residue coefficient to FLINT.");
    }
    Rational get() const {
        const std::unique_ptr<char,decltype(&flint_free)> text(fmpq_get_str(nullptr,10,value),&flint_free);
        return Rational(text.get());
    }
};

void transfer(FractionTransfer& scalar,NativePolynomial& native,const Polynomial& p) {
    for(const auto& [powers,value]:p) {
        scalar.set(value);
        fmpq_poly_set_coeff_fmpq(native.value,powers[0],scalar.value);
    }
}

Polynomial transfer(Ring& ring,FractionTransfer& scalar,const NativePolynomial& native) {
    auto output=ring.zero();
    for(slong i=0;i<=fmpq_poly_degree(native.value);++i) {
        fmpq_poly_get_coeff_fmpq(scalar.value,native.value,i);
        Monomial power{};
        power[0]=static_cast<std::uint8_t>(i);
        ring.addTerm(output,power,scalar.get());
    }
    return output;
}

struct ResidueField {
    Ring& ring;
    const Polynomial& divisor;

    Polynomial reduce(Polynomial value) {
        return ring.divide(std::move(value),{divisor}).remainder;
    }

    Polynomial multiply(const Polynomial& lhs,const Polynomial& rhs) {
        return reduce(ring.multiply(lhs,rhs));
    }

    Polynomial reciprocal(const Polynomial& value) {
        NativePolynomial first,second,common,cofactor,other;
        FractionTransfer scalar;
        transfer(scalar,first,value);
        transfer(scalar,second,divisor);
        fmpq_poly_xgcd(common.value,cofactor.value,other.value,first.value,second.value);
        auto result=reduce(transfer(ring,scalar,cofactor));
        if(multiply(value,result)!=ring.constant(1))
            throw Error(4,"The irreducible pole residue inverse failed exact verification.");
        return result;
    }

    Polynomial evaluate(const std::vector<Polynomial>& coefficients,const Polynomial& z) {
        auto value=ring.zero();
        for(auto term=coefficients.rbegin();term!=coefficients.rend();++term) {
            value=multiply(value,z);
            ring.addScaled(value,*term,{},1);
        }
        return value;
    }
};

std::vector<Polynomial> indicial(ResidueField& field,const std::vector<Ring::Fraction>& input,
                                 const Polynomial& slope,bool& regular) {
    auto& ring=field.ring;
    const auto n=input.size();
    auto falling=ring.constant(1);
    std::vector<Polynomial> result(n+1,ring.zero());
    Monomial variable{};
    variable[0]=1;
    auto slopePower=ring.constant(1);
    std::vector<Polynomial> slopePowers{std::move(slopePower)};
    for(std::size_t i=1;i<=n;++i)slopePowers.push_back(field.multiply(slopePowers.back(),slope));
    for(std::size_t j=0;j<=n;++j) {
        auto limit=ring.zero();
        if(j==n)limit=ring.constant(1);
        else if(!input[j].numerator.empty()) {
            auto regularDenominator=input[j].denominator;
            std::size_t poleOrder=0;
            for(;;) {
                auto divided=ring.divide(regularDenominator,{field.divisor});
                if(!divided.remainder.empty())break;
                regularDenominator=std::move(divided.quotients.front());
                if(++poleOrder>n-j) {
                    regular=false;
                    return {};
                }
            }
            if(poleOrder==n-j) {
                const auto denominator=field.multiply(field.reduce(std::move(regularDenominator)),slopePowers[poleOrder]);
                limit=field.multiply(field.reduce(input[j].numerator),field.reciprocal(denominator));
            }
        }
        for(const auto& [power,value]:falling)ring.addScaled(result[power[0]],limit,{},value);
        auto next=ring.constant(-Rational(j));
        ring.addTerm(next,variable,1);
        falling=ring.multiply(falling,next);
    }
    return result;
}

Polynomial normPolynomial(Ring& ring,const Polynomial& divisor,const std::vector<Polynomial>& equation) {
    auto liftedDivisor=ring.zero(),liftedEquation=ring.zero();
    for(const auto& [power,value]:divisor) {
        Monomial lifted{};
        lifted[1]=power[0];
        ring.addTerm(liftedDivisor,lifted,value);
    }
    for(std::size_t i=0;i<equation.size();++i)for(const auto& [power,value]:equation[i]) {
        Monomial lifted{};
        lifted[0]=static_cast<std::uint8_t>(i);
        lifted[1]=power[0];
        ring.addTerm(liftedEquation,lifted,value);
    }
    FlintRationalPolynomials native(2);
    native.set(ring,0,liftedDivisor);
    native.set(ring,1,liftedEquation);
    const auto width=divisor.rbegin()->first[0]+equation.size();
    ring.context.tick(16*width*width);
    if(!fmpq_mpoly_resultant(&native.values[2],&native.values[0],&native.values[1],1,native.context))
        throw Error(7,"FLINT could not eliminate the pole generator from its local indicial equation.");
    if(fmpq_mpoly_degree_si(&native.values[2],1,native.context)!=0)
        throw Error(4,"The exact indicial norm retained its eliminated pole generator.");
    auto output=native.get(ring,2);
    const auto expected=static_cast<unsigned>(divisor.rbegin()->first[0])*(equation.size()-1);
    if(output.empty()||output.rbegin()->first[0]!=expected)
        throw Error(4,"The indicial field norm lost its expected degree.");
    return ring.exactQuotient(output,ring.gcd(output,ring.derivative(output,0)));
}

Rational algebraicTrace(FractionTransfer& scalar,qqbar_srcptr value,unsigned dimension) {
    const auto degree=qqbar_degree(value);
    if(degree<1||dimension%static_cast<std::size_t>(degree))
        throw Error(4,"A trace requires the minimal degree to divide the ambient field degree.");
    const auto* minimal=QQBAR_POLY(value);
    fmpq_set_fmpz_frac(scalar.value,fmpz_poly_get_coeff_ptr(minimal,degree-1),fmpz_poly_get_coeff_ptr(minimal,degree));
    return -scalar.get()*Rational(dimension/static_cast<unsigned>(degree));
}

struct TraceCoordinates {
    Ring& ring;
    const unsigned dimension;
    FractionTransfer scalar;
    std::vector<NativeAlgebraic> powers;
    std::vector<Rational> traces;

    TraceCoordinates(Ring& owner,qqbar_srcptr generator,unsigned degree):ring(owner),dimension(degree) {
        powers.reserve(2*degree-1);
        qqbar_one(powers.emplace_back().value);
        for(unsigned i=1;i<2*degree-1;++i) {
            ring.context.tick(degree*degree);
            auto& power=powers.emplace_back();
            qqbar_mul(power.value,powers[i-1].value,generator);
        }
        for(const auto& power:powers)traces.push_back(algebraicTrace(scalar,power.value,degree));
    }

    std::optional<Polynomial> express(qqbar_srcptr generator,qqbar_srcptr candidate) {
        if(qqbar_is_rational(candidate)) {
            qqbar_get_fmpq(scalar.value,candidate);
            return ring.constant(scalar.get());
        }
        if(dimension%static_cast<std::size_t>(qqbar_degree(candidate)))return {};
        NativeAlgebraic product;
        ExactRows augmented;
        for(unsigned i=0;i<dimension;++i) {
            ring.context.tick(dimension*dimension);
            qqbar_mul(product.value,powers[i].value,candidate);
            const auto subdegree=static_cast<std::size_t>(qqbar_degree(product.value));
            if(dimension%subdegree)return {};
            auto& row=augmented.emplace_back(traces.begin()+i,traces.begin()+i+dimension);
            row.push_back(-algebraicTrace(scalar,product.value,dimension));
        }
        // Over a separable field this augmented trace-pairing kernel has dimension exactly one.
        const auto kernel=exactKernel(ring,std::move(augmented),dimension+1);
        if(kernel.basis.size()!=1||kernel.basis.front().back()==0)
            throw Error(4,"The separable pole field trace pairing lost rank.");
        const auto& solution=kernel.basis.front();
        auto output=ring.zero();
        for(unsigned i=0;i<dimension;++i) {
            Monomial power{};
            power[0]=static_cast<std::uint8_t>(i);
            ring.addTerm(output,power,solution[i]/solution.back());
        }
        NativePolynomial native;
        transfer(scalar,native,output);
        qqbar_evaluate_fmpq_poly(product.value,native.value,generator);
        if(!qqbar_equal(product.value,candidate))return {};
        return output;
    }
};

std::vector<Polynomial> localRoots(ResidueField& field,const std::vector<Polynomial>& equation,
                                    Polynomial& norm) {
    auto& ring=field.ring;
    const auto d=field.divisor.rbegin()->first[0];
    if(static_cast<std::size_t>(d)*(equation.size()-1)>32||d>8)
        throw Error(7,"A nonsplit pole exceeds field degree eight or indicial norm degree 32.");
    norm=normPolynomial(ring,field.divisor,equation);
    if(d==1) {
        std::vector<Polynomial> output;
        for(const auto& root:fuchsian_factor::rationalRoots(ring,norm))output.push_back(ring.constant(root));
        return output;
    }
    NativePolynomial divisor,nativeNorm;
    FractionTransfer scalar;
    transfer(scalar,divisor,field.divisor);
    transfer(scalar,nativeNorm,norm);
    NativeRoots poles(d),candidates(fmpq_poly_degree(nativeNorm.value));
    ring.context.tick(static_cast<std::size_t>(d*d));
    qqbar_roots_fmpq_poly(poles.values,divisor.value,QQBAR_ROOTS_IRREDUCIBLE);
    ring.context.tick(static_cast<std::size_t>(candidates.count*candidates.count));
    qqbar_roots_fmpq_poly(candidates.values,nativeNorm.value,0);
    const auto* generator=poles.values;
    TraceCoordinates coordinates(ring,generator,d);
    std::vector<NativeAlgebraic> values;
    values.reserve(equation.size());
    for(const auto& coefficient:equation) {
        NativePolynomial native;
        transfer(scalar,native,coefficient);
        qqbar_evaluate_fmpq_poly(values.emplace_back().value,native.value,generator);
    }
    std::vector<Polynomial> output;
    for(slong i=0;i<candidates.count;++i) {
        ring.context.tick(equation.size());
        const auto* candidate=candidates.values+i;
        if(d%static_cast<std::size_t>(qqbar_degree(candidate)))continue;
        NativeAlgebraic image;
        for(auto term=values.rbegin();term!=values.rend();++term) {
            qqbar_mul(image.value,image.value,candidate);
            qqbar_add(image.value,image.value,term->value);
        }
        if(!qqbar_is_zero(image.value))continue;
        auto result=coordinates.express(generator,candidate);
        if(!result)continue;
        if(!field.evaluate(equation,*result).empty())
            throw Error(4,"A pole residue failed exact indicial substitution in the number field.");
        output.push_back(std::move(*result));
    }
    std::ranges::sort(output,[&](const auto& first,const auto& second){return ring.source(first)<ring.source(second);});
    return output;
}

struct Choice {
    RF rate;
    Rational trace;
};
Choice poleChoice(ParameterField& field,ResidueField& residue,const Polynomial& root,const Polynomial& slope) {
    auto& ring=field.ring;
    const auto numerator=residue.multiply(root,slope);
    Monomial degree{};
    degree[0]=residue.divisor.rbegin()->first[0]-1;
    const auto coefficient=numerator.find(degree);
    const Rational trace=coefficient==numerator.end()?Rational(0):coefficient->second;
    return {field.fromFraction(canonicalRationalFunction(ring,{numerator,residue.divisor})),trace};
}
struct Pole {
    Polynomial divisor;
    std::vector<Polynomial> indicialCoefficients;
    std::vector<Choice> choices;
};
struct Data {
    std::string diagnostic;
    std::vector<Pole> poles;
    std::vector<Rational> infinity;
    std::optional<Polynomial> infinityIndicial;
    Json certificate=Json::array();
};

Data analyze(ParameterField& field,const Column& monic,bool solveResidues=true) {
    auto& ring=field.ring;
    const auto n=monic.size()-1;
    Data data;
    std::vector<Ring::Fraction> fractions;
    std::vector<Rational> leading(n+1,0);
    leading.back()=1;
    for(std::size_t j=0;j<n;++j) {
        fractions.push_back(field.toFraction(monic[j]));
        const auto& [top,bottom]=fractions.back();
        if(top.empty())continue;
        const auto order=static_cast<std::size_t>(top.rbegin()->first[0])+n-j;
        if(order>bottom.rbegin()->first[0]) {
            data.diagnostic="A normalized coefficient violates regular singularity at infinity.";
            return data;
        }
        if(order==bottom.rbegin()->first[0])leading[j]=top.rbegin()->second/bottom.rbegin()->second;
    }
    for(const auto& fraction:fractions)
        for(auto& factor:fuchsian_factor::verifiedFactors(ring,fraction.denominator)) {
            if(std::ranges::none_of(data.poles,[&](const auto& pole){return pole.divisor==factor.value;}))
                data.poles.push_back({std::move(factor.value),{},{}});
        }
    for(auto& pole:data.poles) {
        ResidueField residue{ring,pole.divisor};
        const auto slope=ring.derivative(pole.divisor,0);
        bool regular=true;
        pole.indicialCoefficients=indicial(residue,fractions,slope,regular);
        if(!regular) {
            data.diagnostic="A normalized coefficient violates regular singularity at a finite pole.";
            return data;
        }
    }
    data.infinityIndicial=fuchsian_factor::fallingIndicial(ring,leading);
    if(!solveResidues)return data;
    data.infinity=fuchsian_factor::rationalRoots(ring,*data.infinityIndicial);
    for(auto& pole:data.poles) {
        ResidueField residue{ring,pole.divisor};
        const auto slope=ring.derivative(pole.divisor,0);
        auto norm=ring.zero();
        const auto roots=localRoots(residue,pole.indicialCoefficients,norm);
        auto certificate=Json{{"pole_divisor",ring.source(pole.divisor)},{"indicial_norm",ring.source(norm)},
                              {"residue_polynomials",Json::array()}};
        for(const auto& root:roots) {
            pole.choices.push_back(poleChoice(field,residue,root,slope));
            certificate["residue_polynomials"].push_back({{"residue",ring.source(root)},{"trace",pole.choices.back().trace.str()}});
        }
        data.certificate.push_back(std::move(certificate));
    }
    return data;
}

void search(ParameterField& field,const Column& regular,const Data& data,fuchsian_factor::SearchState& state,
            std::size_t index,const RF& fixedRate,const Rational& trace) {
    if(state.hit)return;
    if(state.enumerated>=state.maxFamilies) {
        state.exhausted=false;
        return;
    }
    auto& ring=field.ring;
    ring.context.tick();
    if(index<data.poles.size()) {
        const auto& choices=data.poles[index].choices;
        for(const auto& choice:choices) {
            search(field,regular,data,state,index+1,field.add(fixedRate,choice.rate),trace+choice.trace);
            if(state.hit)break;
            if(state.enumerated>=state.maxFamilies&& &choice!=&choices.back()) {
                state.exhausted=false;
                break;
            }
        }
        return;
    }
    ++state.enumerated;
    std::optional<unsigned> degreeBound;
    for(const auto& exponent:data.infinity) {
        const Rational degree=exponent-trace;
        if(degree<0||denominator(degree)!=1)continue;
        if(degree>state.maxDegree) {
            state.exhausted=false;
            continue;
        }
        const auto value=degree.convert_to<unsigned>();
        if(!degreeBound||value>*degreeBound)degreeBound=value;
    }
    if(!degreeBound)return;
    ++state.tested;
    const auto shifted=fuchsian_factor::gauge(field,regular,fixedRate);
    const auto witness=findRationalSolution(field,shifted,ring.constant(1),*degreeBound);
    if(!witness)return;
    const auto derivative=metric_geometry::derivative(field,*witness,0);
    const auto rate=field.add(fixedRate,field.multiply(derivative,inverse(field,*witness)));
    state.hit=fuchsian_factor::SearchHit{rate,*witness,{},Rational(0),*degreeBound};
}
#endif

Json compute(Ring& ring,const Json& request) {
#ifndef PENTA_HAVE_FLINT
    (void)ring;
    (void)request;
    throw Error(4,"Algebraic-pole rank-one factor search requires the native FLINT backend.");
#else
    requireDomain(ring);
    ParameterField field{ring};
    const auto original=read(field,request.at("entries"));
    if(order(original)<2)throw Error(1,"Supply a differential operator of order at least two.");
    const auto maxDegree=request.value("max_degree",32u),maxFamilies=request.value("max_families",256u);
    if(maxDegree>64||!maxFamilies||maxFamilies>4096)
        throw Error(1,"Choose max_degree in 0..64 and max_families in 1..4096.");
    const auto leading=field.toFraction(original.back());
    ring.context.condition("nonzero",ring.expression(leading.numerator));
    auto monic=original;
    const auto reciprocal=inverse(field,original.back());
    for(auto& coefficient:monic)coefficient=field.multiply(coefficient,reciprocal);
    RF initialGauge;
    auto gaugeMode="identity";
    if(request.contains("logarithmic_rate")) {
        initialGauge=field.fromFraction(readRationalFunction(ring,request.at("logarithmic_rate")));
        gaugeMode="supplied_rational_exponential";
    }
    auto regular=fuchsian_factor::gauge(field,monic,initialGauge);
    auto data=analyze(field,regular);
    if(!request.contains("logarithmic_rate")&&!data.diagnostic.empty()) {
        const Rational scale=-Rational(1)/(monic.size()-1);
        const auto average=field.multiply(monic[monic.size()-2],RF{scale,{}});
        if(average!=RF{}) {
            initialGauge=average;
            regular=fuchsian_factor::gauge(field,monic,average);
            data=analyze(field,regular);
            gaugeMode="automatic_trace_gauge";
        }
    }
    auto report=status("unchecked",coverage);
    report["coefficient_domain"]="rational_function_field";
    report["left_order"]=order(original);
    report["gauge_mode"]=gaugeMode;
    report["fuchsian_gauge"]=render(field,initialGauge);
    report["rank_one_search_complete"]=0;
    if(!data.diagnostic.empty()) {
        report["outcome"]="fuchsian_class_unsupported";
        report["diagnostic"]=std::move(data.diagnostic);
        recordGuards(ring,report,{});
        return report;
    }
    auto infinity=Json::array();
    for(const auto& exponent:data.infinity)infinity.push_back(exponent.str());
    report["fuchsian_data"]={{"irreducible_finite_pole_divisors",std::move(data.certificate)},
                              {"infinity_x_exponents",std::move(infinity)}};
    fuchsian_factor::SearchState state{maxDegree,maxFamilies,0,0,true,{}};
    if(!data.infinity.empty()&&std::ranges::none_of(data.poles,[](const auto& pole){return pole.choices.empty();}))
        search(field,regular,data,state,0,RF{},Rational(0));
    report["rank_one_families_tested"]=state.tested;
    report["rank_one_residue_tuples"]=state.enumerated;
    if(!state.hit) {
        report["outcome"]=state.exhausted?"no_rational_rank_one_factor":"rank_one_search_unresolved";
        report["rank_one_search_complete"]=state.exhausted?1:0;
        report["verification"]=state.exhausted?"algebraic_certificate_verified":"bounded_search";
        report["verification_method"]="exact_indicial_norm_residue_field_traces_and_polynomial_kernels";
        recordGuards(ring,report,{});
        return report;
    }
    const auto rate=field.add(initialGauge,state.hit->rate);
    const Column divisor{field.negate(rate),RF{1,{}}};
    const auto division=divideRight(field,original,divisor);
    if(order(division.remainder)>=0)
        throw Error(4,"The algebraic-pole rank-one factor failed ordered recomposition.");
    report["fuchsian_data"]["polynomial_degree_bound"]=state.hit->degreeBound;
    report["rank_one_search_complete"]=1;
    report["outcome"]="exact_factor";
    report["verification"]="algebraic_certificate_verified";
    report["verification_method"]="exact_indicial_norm_residue_field_traces_and_ordered_recomposition";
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
} // namespace fuchsian_algebraic
