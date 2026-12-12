// All-space periodic solutions of real affine linear systems over Q.
namespace affine_linear_orbits {

using quadratic_field::ExactMatrix;
using quadratic_field::Field;
using quadratic_field::Number;
using global_radial_orbits::coefficient;
using quadratic_field::exactMatrixRepresentation;

struct Mode {
    std::size_t factor,positiveRoot,dimension;
    Json root;
};
struct FrequencyClass {
    std::vector<std::size_t> modes;
    std::vector<Rational> ratios;
};

Monomial power(unsigned degree) {
    Monomial term{};
    term[0]=static_cast<std::uint8_t>(degree);
    return term;
}

ExactMatrix matrixPolynomial(Field& rational,const Polynomial& polynomial,const ExactMatrix& matrix) {
    const auto n=matrix.rows;
    ExactMatrix value(n,n);
    for(int exponent=polynomial.rbegin()->first[0];exponent>=0;--exponent) {
        value=exactProduct(rational,matrix,value);
        const auto scalar=coefficient(polynomial,power(static_cast<unsigned>(exponent)));
        for(std::size_t i=0;i<n;++i)value(i,i)=rational.add(value(i,i),Number{scalar,0});
    }
    return value;
}

// If beta=m^2*alpha for a rational m>0, their monic minimal
// polynomials satisfy q(s)=m^(2d)*p(s/m^2). Their nonzero constant
// ratio fixes m uniquely; every coefficient must then agree.
std::optional<Rational> frequencyRatio(Field& rational,const Polynomial& p,const Polynomial& q) {
    const auto d=degree(p.rbegin()->first);
    if(d!=degree(q.rbegin()->first))return {};
    const Rational constantRatio=coefficient(q,power(0))/coefficient(p,power(0));
    if(constantRatio<=0)return {};
    const auto numeratorRoot=quadratic_field::exactPositiveRoot(rational,numerator(constantRatio),2*d);
    const auto denominatorRoot=quadratic_field::exactPositiveRoot(rational,denominator(constantRatio),2*d);
    if(!numeratorRoot||!denominatorRoot)return {};
    const Rational ratio=Rational(*numeratorRoot)/(*denominatorRoot);
    const Rational square=ratio*ratio;
    Rational scale=1;
    for(unsigned i=d;;--i) {
        rational.tick();
        if(coefficient(q,power(i))!=scale*coefficient(p,power(i)))return {};
        if(i==0)break;
        scale*=square;
        checkCoefficient(scale);
    }
    return ratio;
}

Json periods(Field& rational,const FrequencyClass& group) {
    auto rows=Json::array();
    for(std::size_t mask=1;mask<(std::size_t{1}<<group.modes.size());++mask) {
        Integer denominatorLcm=1;
        auto active=Json::array();
        for(std::size_t k=0;k<group.modes.size();++k) {
            if(!(mask&(std::size_t{1}<<k)))continue;
            const auto d=denominator(group.ratios[k]);
            denominatorLcm=(denominatorLcm/quadratic_field::dimensionExponentGcd(rational,denominatorLcm,d))*d;
            active.push_back(group.modes[k]+1);
        }
        Integer gcd=0;
        for(std::size_t k=0;k<group.modes.size();++k) {
            if(!(mask&(std::size_t{1}<<k)))continue;
            const Integer harmonic=numerator(group.ratios[k])*(denominatorLcm/denominator(group.ratios[k]));
            gcd=quadratic_field::dimensionExponentGcd(rational,gcd,harmonic);
        }
        const Rational multiplier=Rational(2*denominatorLcm)/gcd;
        rows.push_back({{"active_modes",std::move(active)},{"reference_mode",group.modes.front()+1},
                        {"least_period_pi_multiplier",multiplier.str()}});
    }
    return rows;
}

Json classify(ScalarContext& context,const Json& request) {
    Ring ambient(context,request);
    const auto n=ambient.ids.size();
    if(context.complex()||context.approximate()||!context.conditions().empty())
        throw Error(1,"Supply an unconditional exact real rational affine-linear field.");
    const auto field=ambient.polynomials(request.at("entries"),8);
    if(field.size()!=n||context.approximate()||!context.conditions().empty())
        throw Error(1,"Supply one unconditional exact rational affine-linear equation per state.");
    Field rational(context);
    ExactMatrix a(n,n),rhs(n,1);
    for(std::size_t i=0;i<n;++i) {
        for(const auto& [term,scalar]:field[i]) {
            const auto order=degree(term);
            if(order>1)throw Error(1,"Periodic affine classification requires total degree at most one.");
            if(!order)rhs(i,0)={-scalar,0};
            else a(i,std::find(term.begin(),term.end(),1)-term.begin())={scalar,0};
        }
    }
    const auto reduction=exactReduce(rational,a);
    checkReduction(rational,a,reduction);
    const auto equilibrium=exactSolve(rational,a,reduction,std::optional<ExactMatrix>{rhs});
    auto report=status("algebraic_certificate_verified","all_real_states_and_periods");
    report.update(Json{{"method","exact_affine_linear_periodic_classes"},
        {"state_count",n},{"coverage_complete",1},{"orbit_excluded",1},{"frequency_count",0},
        {"resonance_class_count",0},{"periodic_support_count",0},{"equilibrium_exists",0},
        {"equilibrium_dimension",0},{"rows",0},{"columns",4},{"entries",Json::array()},
        {"entry_order","mode number, lower squared frequency, upper squared frequency, real eigenspace dimension"},
        {"outcome","no_equilibrium"}});
    auto proof=Json{{"variables",ambient.ids},{"matrix",exactMatrixRepresentation(context,rational,a)},
        {"equilibrium_rhs",exactMatrixRepresentation(context,rational,rhs)},
        {"squared_frequency_variable","s"},{"equilibria",Json::object()}};
    if(equilibrium.kind=="inconsistent") {
        proof["equilibria"]={{"left_witness",exactMatrixRepresentation(context,rational,equilibrium.witness)},
                             {"left_witness_residual",rational.source(equilibrium.witnessResidual)}};
        report["proof_report"]=std::move(proof);
        report["text"]="No equilibrium exists. The mean of a periodic trajectory would be an equilibrium.";
        return report;
    }
    const auto kernel=exactRightKernel(rational,reduction);
    if(exactProduct(rational,a,kernel)!=ExactMatrix(n,kernel.columns))
        throw Error(4,"The affine equilibrium nullspace failed its exact residual check.");
    proof["equilibria"]={{"particular",exactMatrixRepresentation(context,rational,equilibrium.particular)},
                         {"kernel",exactMatrixRepresentation(context,rational,kernel)}};
    report["equilibrium"]=proof.at("equilibria").at("particular");
    report["equilibrium_exists"]=1;
    report["equilibrium_dimension"]=kernel.columns;
    report["outcome"]="only_equilibria";

    auto squared=exactProduct(rational,a,a);
    for(auto& entry:squared.entries)entry=rational.negate(entry);
    ScalarContext spectralContext(false,[&](std::size_t work){context.tick(work);});
    Ring spectral(spectralContext,{{"variables",{"s"}}});
    const auto characteristic=global_radial_orbits::characteristicPolynomial(spectral,squared);
    requireBoundedFactorInput(spectral,characteristic);
    auto factors=factorWithFlint(spectral,characteristic,false);
    std::ranges::sort(factors,[](const auto& a,const auto& b){return a.value<b.value;});
    auto reconstructed=spectral.constant(1);
    auto factorEvidence=Json::array();
    std::vector<Mode> modes;
    for(std::size_t factor=0;factor<factors.size();++factor) {
        const auto& [polynomial,multiplicity]=factors[factor];
        reconstructed=spectral.multiply(reconstructed,spectral.power(polynomial,multiplicity));
        const auto factorMatrix=matrixPolynomial(rational,polynomial,squared);
        const auto factorReduction=exactReduce(rational,factorMatrix);
        checkReduction(rational,factorMatrix,factorReduction);
        const auto nullity=n-factorReduction.pivots.size();
        const auto d=degree(polynomial.rbegin()->first);
        if(!nullity||nullity%d)throw Error(4,"The dimension of a squared-frequency kernel failed its factor-degree check.");
        const auto dimension=nullity/d;
        auto count=Json::object();
        const auto roots=global_radial_orbits::positiveRoots(spectral,polynomial,count);
        factorEvidence.push_back({{"polynomial",spectral.source(polynomial)},{"algebraic_multiplicity",multiplicity},
            {"kernel_dimension",nullity},{"geometric_dimension_per_root",dimension},
            {"positive_root_count",roots.size()},{"sturm_variations",std::move(count)}});
        if(!roots.empty()&&(dimension%2||dimension>multiplicity))
            throw Error(4,"A real oscillator eigenspace failed its even dimension or multiplicity check.");
        for(std::size_t rank=0;rank<roots.size();++rank)
            modes.push_back({factor,rank,dimension,roots[rank]});
    }
    if(reconstructed!=characteristic)
        throw Error(4,"The factors failed exact reconstruction of the squared-frequency characteristic polynomial.");

    std::vector<FrequencyClass> groups;
    auto modeEvidence=Json::array();
    auto& rows=report.at("entries");
    for(std::size_t index=0;index<modes.size();++index) {
        const auto& mode=modes[index];
        bool joined=false;
        for(auto& group:groups) {
            const auto& representative=modes[group.modes.front()];
            if(representative.positiveRoot!=mode.positiveRoot)continue;
            const auto ratio=frequencyRatio(rational,factors[representative.factor].value,factors[mode.factor].value);
            if(!ratio)continue;
            group.modes.push_back(index);
            group.ratios.push_back(*ratio);
            joined=true;
            break;
        }
        if(!joined)groups.push_back({{index},{Rational(1)}});
        const auto& factor=factors[mode.factor];
        auto record=Json{{"mode",index+1},{"factor",mode.factor+1},{"positive_root",mode.positiveRoot+1},
            {"root_interval",{mode.root.at("left"),mode.root.at("right")}},
            {"geometric_dimension",mode.dimension},{"generalized_dimension",factor.multiplicity-mode.dimension}};
        if(degree(factor.value.rbegin()->first)==1) {
            const Rational root=-coefficient(factor.value,power(0));
            record["exact_squared_frequency"]=root.str();
        }
        modeEvidence.push_back(std::move(record));
        for(const auto& value:{Json(std::to_string(index+1)),mode.root.at("left"),mode.root.at("right"),
                              Json(std::to_string(mode.dimension))})rows.push_back(value);
    }
    auto groupEvidence=Json::array();
    std::size_t supportCount=0;
    for(const auto& group:groups) {
        auto members=Json::array();
        for(std::size_t i=0;i<group.modes.size();++i)
            members.push_back({{"mode",group.modes[i]+1},{"angular_ratio_to_reference",group.ratios[i].str()}});
        auto supports=periods(rational,group);
        supportCount+=supports.size();
        groupEvidence.push_back({{"reference_mode",group.modes.front()+1},{"members",std::move(members)},
                                 {"supports",std::move(supports)}});
    }

    proof["negative_matrix_square"]=exactMatrixRepresentation(context,rational,squared);
    proof["characteristic_polynomial"]=spectral.source(characteristic);
    proof["irreducible_factors"]=std::move(factorEvidence);
    proof["modes"]=std::move(modeEvidence);
    proof["resonance_classes"]=std::move(groupEvidence);
    report["proof_report"]=std::move(proof);
    report["frequency_count"]=report["rows"]=modes.size();
    report["resonance_class_count"]=groups.size();
    report["periodic_support_count"]=supportCount;
    if(!modes.empty()) {
        report["orbit_excluded"]=0;
        report["outcome"]="periodic_families_classified";
    }
    report["text"]=modes.empty()?"The equilibria are the only periodic motions.":
        "All nonconstant periodic initial states are classified by commensurate oscillator supports and their exact least periods.";
    return report;
}

} // namespace affine_linear_orbits
