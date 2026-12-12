// Exponents of a sheared jet exterior system give finite polynomial ansatz bounds.
namespace fuchsian_exterior {
#ifdef PENTA_HAVE_FLINT
constexpr std::string_view coverage="exact_exterior_gauge_enumeration_over_Qx_at_split_regular_singular_poles";

struct CharacteristicMatrix {
    fmpq_mat_t matrix;
    fmpq_poly_t polynomial;
    explicit CharacteristicMatrix(std::size_t size) {
        fmpq_mat_init(matrix,static_cast<slong>(size),static_cast<slong>(size));
        fmpq_poly_init(polynomial);
    }
    CharacteristicMatrix(const CharacteristicMatrix&)=delete;
    CharacteristicMatrix& operator=(const CharacteristicMatrix&)=delete;
    ~CharacteristicMatrix() {
        fmpq_poly_clear(polynomial);
        fmpq_mat_clear(matrix);
    }
};

Polynomial compoundCharacteristic(ParameterField& field,const Polynomial& scalar,
                                  const exterior_factor::Coordinates& coordinates) {
    auto& ring=field.ring;
    Column companion(scalar.rbegin()->first[0]+1);
    for(const auto& [powers,coefficient]:scalar)companion[powers[0]]=RF{coefficient,{}};
    const auto action=exterior_factor::exteriorAction(field,companion,coordinates);
    const auto size=action.size();
    CharacteristicMatrix characteristic(size);
    FlintRationalPolynomials transport(1);
    for(std::size_t i=0;i<size;++i)for(const auto& term:action[i]) {
        ring.context.tick();
        if(term.coefficient.fraction||
           fmpq_set_str(transport.coefficient,term.coefficient.constant.str().c_str(),10)!=0)
            throw Error(4,"Could not transfer the exact additive compound entry.");
        auto* entry=fmpq_mat_entry(characteristic.matrix,static_cast<slong>(i),static_cast<slong>(term.coordinate));
        fmpq_add(entry,entry,transport.coefficient);
    }
    ring.context.tick(size*size);
    fmpq_mat_charpoly(characteristic.polynomial,characteristic.matrix);
    if(fmpq_poly_degree(characteristic.polynomial)!=static_cast<slong>(size))
        throw Error(4,"The exterior indicial polynomial lost its expected degree.");
    auto output=ring.zero();
    for(std::size_t i=0;i<=size;++i) {
        fmpq_poly_get_coeff_fmpq(transport.coefficient,characteristic.polynomial,static_cast<slong>(i));
        const std::unique_ptr<char,decltype(&flint_free)> scalarText(
            fmpq_get_str(nullptr,10,transport.coefficient),&flint_free);
        Monomial power{};
        power[0]=static_cast<std::uint8_t>(i);
        ring.addTerm(output,power,Rational(scalarText.get()));
    }
    return output;
}

#include "symbolic_fuchsian_algebraic_exterior.inc"

unsigned sumWeights(const exterior_factor::Subset& coordinates) {
    return std::accumulate(coordinates.begin(),coordinates.end(),0u);
}

struct ExteriorHit {
    exterior_factor::Candidate candidate;
    RF rate;
    unsigned degreeBound;
    std::size_t dimension;
};

struct Families {
    ParameterField& field;
    const exterior_factor::Coordinates& coordinates;
    const exterior_factor::Action& action;
    const std::vector<std::vector<fuchsian_algebraic::Choice>>& local;
    const std::vector<Rational>& infinity;
    const std::size_t n,k;
    const unsigned maxDegree,maxFamilies;
    std::size_t tuples=0,tested=0,maxDimension=0;
    bool complete=true;
    std::optional<ExteriorHit> hit;
};

void enumerate(Families& families,std::size_t pole,const RF& rate,const Rational& sum) {
    auto& field=families.field;
    auto& ring=field.ring;
    ring.context.tick();
    if(families.hit)return;
    if(families.tuples>=families.maxFamilies) {
        families.complete=false;
        return;
    }
    if(pole<families.local.size()) {
        const auto& local=families.local[pole];
        for(const auto& choice:local) {
            enumerate(families,pole+1,field.add(rate,choice.rate),sum+choice.trace);
            if(families.hit)break;
            if(families.tuples>=families.maxFamilies&& &choice!=&local.back()) {
                families.complete=false;
                break;
            }
        }
        return;
    }
    ++families.tuples;
    std::optional<unsigned> bound;
    for(const auto& exponent:families.infinity) {
        const Rational degree=exponent-sum;
        if(degree<0||denominator(degree)!=1)continue;
        if(degree>families.maxDegree||degree>=384/families.coordinates.size()) {
            families.complete=false;
            continue;
        }
        const auto candidate=degree.convert_to<unsigned>();
        if(!bound||candidate>*bound)bound=candidate;
    }
    if(!bound)return;
    const auto unit=ring.constant(1);
    ++families.tested;
    const auto space=exterior_factor::determiningSpace(field,families.action,unit,rate,*bound);
    families.maxDimension=std::max(families.maxDimension,space.size());
    auto solution=exterior_factor::findDecomposable(field,families.coordinates,families.action,space,
                                                     unit,rate,families.n,families.k);
    if(solution.candidate)
        families.hit=ExteriorHit{std::move(*solution.candidate),rate,*bound,space.size()};
    else if(!solution.complete)families.complete=false;
}

Json stringArray(const std::vector<Rational>& values) {
    auto output=Json::array();
    for(const auto& value:values)output.push_back(value.str());
    return output;
}

Column toOriginalJets(ParameterField& field,const exterior_factor::Coordinates& coordinates,
                      const Column& input,const RF& initialGauge,std::size_t n) {
    if(initialGauge==RF{})return input;
    const Column shift{initialGauge,RF{1,{}}};
    std::vector<Column> transform;
    transform.push_back({RF{1,{}}});
    for(std::size_t i=1;i<n;++i)transform.push_back(compose(field,shift,transform.back()));
    for(auto& row:transform)row.resize(n);
    Column output(coordinates.size());
    for(std::size_t i=0;i<coordinates.size();++i)for(std::size_t j=0;j<coordinates.size();++j) {
        if(input[j]==RF{})continue;
        bool nonzero=true;
        for(std::size_t l=0;l<coordinates[i].size();++l)
            if(coordinates[i][l]<coordinates[j][l]){nonzero=false;break;}
        if(!nonzero)continue;
        std::vector<Column> block;
        for(const auto row:coordinates[i]) {
            auto& minorRow=block.emplace_back();
            for(const auto col:coordinates[j])minorRow.push_back(transform[row][col]);
        }
        const auto determinant=exterior_factor::determinant(field,std::move(block));
        output[i]=field.add(output[i],field.multiply(determinant,input[j]));
    }
    return output;
}
#endif

Json compute(Ring& ring,const Json& request) {
#ifndef PENTA_HAVE_FLINT
    (void)ring;
    (void)request;
    throw Error(4,"Automatic Fuchsian exterior search requires the native FLINT backend.");
#else
    requireDomain(ring);
    ParameterField field{ring};
    const auto original=read(field,request.at("entries"));
    if(order(original)<2)throw Error(1,"Fuchsian exterior search requires a differential operator of order at least two.");
    const auto n=original.size()-1;
    const auto factorOrder=request.value("factor_order",0u);
    const auto maxDegree=request.value("max_degree",32u),maxFamilies=request.value("max_families",256u);
    if(factorOrder>=n||maxDegree>64||!maxFamilies||maxFamilies>4096)
        throw Error(1,"Choose a proper factor order, max_degree in 0..64 and max_families in 1..4096.");
    const auto leading=field.toFraction(original.back());
    ring.context.condition("nonzero",ring.expression(leading.numerator));
    auto normalized=original;
    const auto leadingInverse=inverse(field,original.back());
    for(auto& coefficient:normalized)coefficient=field.multiply(coefficient,leadingInverse);
    RF initialGauge;
    auto gaugeMode="identity";
    if(request.contains("logarithmic_rate")) {
        initialGauge=field.fromFraction(readRationalFunction(ring,request.at("logarithmic_rate")));
        gaugeMode="supplied_rational_exponential";
    }
    const bool algebraicPoles=request.value("search",std::string{})=="fuchsian_algebraic_exterior";
    std::optional<fuchsian_factor::FuchsianData> split;
    std::optional<fuchsian_algebraic::Data> nonsplit;
    const auto analyze=[&](const Column& op) {
        if(algebraicPoles) {
            nonsplit=fuchsian_algebraic::analyze(field,op,false);
            return nonsplit->diagnostic;
        }
        split=fuchsian_factor::analyze(field,op);
        return split->diagnostic;
    };
    auto regular=fuchsian_factor::gauge(field,normalized,initialGauge);
    auto diagnostic=analyze(regular);
    if(!request.contains("logarithmic_rate")&&!diagnostic.empty()) {
        const Rational scale=-Rational(1)/n;
        const auto average=field.multiply(normalized[n-1],RF{scale,{}});
        if(average!=RF{}) {
            initialGauge=average;
            regular=fuchsian_factor::gauge(field,normalized,average);
            diagnostic=analyze(regular);
            gaugeMode="automatic_trace_gauge";
        }
    }
    const auto scope=algebraicPoles?"exact_exterior_gauge_enumeration_over_Qx_with_irreducible_pole_divisors":coverage;
    auto report=status("unchecked",scope);
    report["coefficient_domain"]="rational_function_field";
    report["left_order"]=order(original);
    report["gauge_mode"]=gaugeMode;
    report["fuchsian_gauge"]=render(field,initialGauge);
    report["rank_one_search_complete"]=0;
    report["exterior_search_complete"]=0;
    auto attempts=Json::array();
    if(!diagnostic.empty()) {
        report["outcome"]="fuchsian_class_unsupported";
        report["diagnostic"]=std::move(diagnostic);
        recordGuards(ring,report,{});
        return report;
    }
    bool complete=true;
    for(std::size_t k=factorOrder?factorOrder:1;k<=(factorOrder?factorOrder:n-1);++k) {
        std::size_t size=1;
        for(std::size_t i=1;i<=k;++i)size=size*(n-k+i)/i;
        if(size>64) {
            complete=false;
            attempts.push_back({{"order",k},{"outcome","size_limit"}});
            continue;
        }
        if(nonsplit&&std::ranges::any_of(nonsplit->poles,[&](const auto& pole) {
            const auto d=pole.divisor.rbegin()->first[0];
            return d>8||d*size>32;
        })) {
            complete=false;
            attempts.push_back({{"order",k},{"outcome","pole_field_norm_limit"},{"exterior_dimension",size}});
            continue;
        }
        const auto coordinates=exterior_factor::subsets(n,k);
        const auto highWeight=sumWeights(coordinates.back()),lowWeight=sumWeights(coordinates.front());
        const auto& indicial=nonsplit?*nonsplit->infinityIndicial:split->atInfinity;
        auto infinity=fuchsian_factor::rationalRoots(ring,compoundCharacteristic(field,indicial,coordinates));
        auto certificate=Json{{"infinity_compound_exponents",stringArray(infinity)},{"finite_compound_exponents",Json::array()}};
        for(auto& value:infinity)value-=lowWeight;
        std::vector<std::vector<fuchsian_algebraic::Choice>> local;
        if(nonsplit) {
            for(const auto& pole:nonsplit->poles)
                local.push_back(algebraicLocalChoices(field,pole,coordinates,highWeight,certificate["finite_compound_exponents"]));
        } else {
            for(const auto& pole:split->poles) {
                auto values=fuchsian_factor::rationalRoots(ring,compoundCharacteristic(field,pole.indicial,coordinates));
                certificate["finite_compound_exponents"].push_back({{"point",pole.point.str()},{"exponents",stringArray(values)}});
                auto& choices=local.emplace_back();
                for(auto& value:values) {
                    value-=highWeight;
                    choices.push_back({field.fromFraction(canonicalRationalFunction(ring,{ring.constant(value),pole.factor})),value});
                }
            }
        }
        const auto action=exterior_factor::exteriorAction(field,regular,coordinates);
        Families families{field,coordinates,action,local,infinity,n,k,maxDegree,maxFamilies,0,0,0,true,{}};
        if(!infinity.empty()&&std::ranges::none_of(local,[](const auto& entry){return entry.empty();}))
            enumerate(families,0,RF{},Rational(0));
        const auto outcome=families.hit?"verified_factor":families.complete?"no_factor":"unresolved";
        attempts.push_back({{"order",k},{"outcome",outcome},{"exterior_dimension",size},
            {"kernel_dimension",families.maxDimension},{"residue_tuples",families.tuples},{"polynomial_systems",families.tested}});
        certificate["max_clearing_weight"]=highWeight;
        certificate["min_infinity_weight"]=lowWeight;
        attempts.back()["indicial"]=std::move(certificate);
        complete=complete&&families.complete;
        if(!families.hit)continue;
        const auto& hit=*families.hit;
        const auto divisor=fuchsian_factor::gauge(field,hit.candidate.divisor,field.negate(initialGauge));
        const auto division=divideRight(field,original,divisor);
        if(order(division.remainder)>=0)
            throw Error(4,"A Fuchsian exterior factor failed exact recomposition of the original operator.");
        const auto exterior=toOriginalJets(field,coordinates,hit.candidate.exterior,initialGauge,n);
        const auto rate=field.add(hit.rate,field.multiply(initialGauge,RF{Rational(k),{}}));
        const auto originalAction=exterior_factor::exteriorAction(field,original,coordinates);
        for(std::size_t i=0;i<size;++i) {
            auto value=field.multiply(field.negate(rate),exterior[i]);
            for(const auto& term:originalAction[i])
                value=field.add(value,field.multiply(term.coefficient,exterior[term.coordinate]));
            if(value!=metric_geometry::derivative(field,exterior[i],0))
                throw Error(4,"Returning from the exponential gauge failed the original exterior differential equations.");
        }
        const auto wronskianParts=field.toFraction(exterior.front());
        ring.context.condition("nonzero",ring.expression(wronskianParts.numerator));
        report.update(column(field,division.quotient));
        report["outcome"]="exact_factor";
        report["verification"]="algebraic_certificate_verified";
        report["right_order"]=k;
        report["result_order"]=order(division.quotient);
        report["exterior_dimension"]=size;
        report["exterior_kernel_dimension"]=hit.dimension;
        report["exterior_search_complete"]=1;
        report["wronskian_witness"]=render(field,exterior.front());
        report["exterior_logarithmic_gauge"]=render(field,rate);
        report["exterior_vector"]=column(field,exterior);
        report["right_factor"]=column(field,divisor);
        report["remainder"]=column(field,division.remainder);
        report["verification_method"]="compound_indicial_bounds_exact_Plucker_and_ordered_recomposition";
        attempts.back()["degree_bound"]=hit.degreeBound;
        report["exterior_attempts"]=std::move(attempts);
        recordGuards(ring,report,{"exterior_vector","right_factor","remainder"});
        return report;
    }
    report["outcome"]=complete?"no_rational_right_factor":"exterior_search_unresolved";
    report["exterior_search_complete"]=complete?1:0;
    report["verification"]=complete?"algebraic_certificate_verified":"bounded_search";
    report["verification_method"]="compound_indicial_exhaustion_and_exact_Plucker_conditions";
    report["exterior_attempts"]=std::move(attempts);
    recordGuards(ring,report,{});
    return report;
#endif
}
} // namespace fuchsian_exterior
