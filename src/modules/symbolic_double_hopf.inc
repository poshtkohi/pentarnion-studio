// Exact double-Hopf reduction for two interacting elliptic radial modes.
namespace double_hopf {
constexpr std::size_t states=4;

Polynomial coefficient(Ring& parameters,const Polynomial& field,const Monomial& powers) {
    auto result=parameters.zero();
    for(const auto& [axis,value]:field) {
        if(!std::equal(powers.begin(),powers.begin()+states,axis.begin()))continue;
        Monomial exponent{};
        exponent[0]=axis[states];
        exponent[1]=axis[states+1];
        parameters.addTerm(result,exponent,value);
    }
    return result;
}

Json matrix(std::size_t rows,std::size_t columns,std::initializer_list<Rational> values) {
    auto entries=Json::array();
    for(const auto& value:values)entries.push_back(value.str());
    return {{"rows",rows},{"columns",columns},{"entries",std::move(entries)}};
}

Json certify(Ring& ring,const Json& request) {
    if(request.value("state_count",0u)!=states||ring.ids.size()!=states+2||ring.context.approximate()||
       ring.context.complex()||!ring.context.conditions().empty())
        throw Error(1,"The double-Hopf certificate uses four exact real states and two unfolding parameters.");
    const auto field=ring.polynomials(request.at("entries"),states);
    if(field.size()!=states||!ring.context.conditions().empty())
        throw Error(1,"Supply four unconditional exact polynomial field components.");
    Ring parameters(ring.context,{{"variables",{ring.ids[states],ring.ids[states+1]}}});
    std::array<Polynomial,states> coordinate{
        ring.polynomial(ring.ids[0]),ring.polynomial(ring.ids[1]),ring.polynomial(ring.ids[2]),ring.polynomial(ring.ids[3])};
    constexpr std::size_t modes=2;
    std::array<Polynomial,modes> drift{parameters.zero(),parameters.zero()};
    std::array<Polynomial,modes> radius{ring.zero(),ring.zero()};
    std::array<Rational,modes> omegaSquared{};
    std::array<std::array<Rational,modes>,modes> modal{};
    auto report=status("unchecked","exact_interacting_radial_double_hopf");
    report["hopf_certified"]=0;
    const auto reject=[&](std::string_view reason,const char* explanation) {
        report["outcome"]=reason;
        report["text"]=explanation;
        return report;
    };
    for(std::size_t i=0;i<modes;++i) {
        const auto x=2*i,y=x+1;
        Monomial linearX{},linearY{};
        linearX[x]=1;
        linearY[y]=1;
        const auto frequency=coefficient(parameters,field[x],linearY);
        drift[i]=coefficient(parameters,field[x],linearX);
        if(!constantPolynomial(frequency)||!std::ranges::all_of(drift[i],[](const auto& term){return degree(term.first)<=1;}))
            return reject("outside_double_hopf_form","Require affine modal drift and constant elliptic rotation.");
        omegaSquared[i]=-constantCoefficient(frequency);
        if(omegaSquared[i]<=0)
            return reject("nonpositive_frequency","Both squared angular frequencies must be positive.");
        radius[i]=ring.multiply(coordinate[x],coordinate[x]);
        ring.addScaled(radius[i],ring.multiply(coordinate[y],coordinate[y]),{},omegaSquared[i]);
        for(std::size_t j=0;j<modes;++j) {
            auto exponents=linearX;
            exponents[2*j]+=2;
            const auto coupling=coefficient(parameters,field[x],exponents);
            if(!constantPolynomial(coupling))
                return reject("outside_double_hopf_form","The two-by-two cubic radial coupling matrix must be constant.");
            modal[i][j]=constantCoefficient(coupling);
        }
    }
    if(quadratic_field::rationalSquareRoot(omegaSquared[0]/omegaSquared[1]))
        return reject("frequency_ratio_rational","This torus certificate requires irrational frequency ratio.");

    for(std::size_t i=0;i<modes;++i) {
        auto rate=generalized_hopf::lift(ring,drift[i],states);
        for(std::size_t j=0;j<modes;++j)ring.addScaled(rate,radius[j],{},modal[i][j]);
        const auto x=2*i,y=x+1;
        auto first=ring.multiply(coordinate[x],rate),second=ring.multiply(coordinate[y],rate);
        ring.addScaled(first,coordinate[y],{},-omegaSquared[i]);
        ring.addScaled(second,coordinate[x],{},1);
        if(first!=field[x]||second!=field[y])
            return reject("outside_double_hopf_form","The original field failed the exact two-mode radial identities.");
    }
    if(modal[0][0]==0||modal[1][1]==0||modal[0][0]*modal[1][1]-modal[0][1]*modal[1][0]==0)
        return reject("degenerate_modal_coupling","The modal self-couplings and their determinant must be nonzero.");
    const Rational a0=constantCoefficient(drift[0]),b0=constantCoefficient(drift[1]);
    const Rational a1=constantCoefficient(parameters.derivative(drift[0],0)),a2=constantCoefficient(parameters.derivative(drift[0],1));
    const Rational b1=constantCoefficient(parameters.derivative(drift[1],0)),b2=constantCoefficient(parameters.derivative(drift[1],1));
    const Rational determinant=a1*b2-a2*b1;
    if(determinant==0)return reject("degenerate_parameter_unfolding","Both linear modal drifts must vary independently.");
    const auto inverse=[&](const Rational& alpha,const Rational& beta) {
        const Rational mu=((alpha-a0)*b2-(beta-b0)*a2)/determinant;
        const Rational nu=(a1*(beta-b0)-b1*(alpha-a0))/determinant;
        if(a0+a1*mu+a2*nu!=alpha||b0+b1*mu+b2*nu!=beta)
            throw Error(4,"The exact double-Hopf unfolding inversion failed.");
        return std::array<Rational,2>{mu,nu};
    };
    const auto requested=request.value("radii_squared",Json::array({"1/16","1/16"}));
    if(!requested.is_array()||requested.size()!=2)throw Error(1,"Supply two positive exact squared modal radii.");
    const Rational s=regional_lyapunov::closedRational(parameters,requested[0]);
    const Rational t=regional_lyapunov::closedRational(parameters,requested[1]);
    if(s<=0||t<=0||!ring.context.conditions().empty())
        throw Error(1,"Both requested squared modal radii must be unconditional and positive.");
    const auto critical=inverse(0,0);
    const auto mixed=inverse(-modal[0][0]*s-modal[0][1]*t,-modal[1][0]*s-modal[1][1]*t);
    const auto pureFirst=inverse(-modal[0][0]*s,-modal[1][0]*s);
    const auto pureSecond=inverse(-modal[0][1]*t,-modal[1][1]*t);
    const Rational j00=2*s*modal[0][0],j01=2*s*modal[0][1],j10=2*t*modal[1][0],j11=2*t*modal[1][1];
    const Rational trace=j00+j11,det=j00*j11-j01*j10;
    const auto stability=det<0?"saddle":trace<0?"attracting":trace>0?"repelling":"nonhyperbolic";
    report.update(matrix(2,2,{critical[0],mixed[0],critical[1],mixed[1]}));
    report.update({{"outcome","verified"},{"hopf_certified",1},{"verification","exact_nonresonant_double_hopf_identities"},
        {"evidence","exact_modal_restrictions_and_irrational_frequency_ratio"},
        {"modal_frequencies_squared",matrix(2,1,{omegaSquared[0],omegaSquared[1]})},
        {"torus_radial_jacobian",matrix(2,2,{j00,j01,j10,j11})},
        {"pure_mode_transition_parameters",matrix(2,2,{pureFirst[0],pureSecond[0],pureFirst[1],pureSecond[1]})},
        {"torus_stability",stability},{"unfolding_determinant",determinant.str()},
        {"text","Verified a double-Hopf point, pure-mode transition parameters and a quasiperiodic invariant torus."}});
    return report;
}
} // namespace double_hopf
