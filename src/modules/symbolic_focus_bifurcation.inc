// Formal focus values at a planar equilibrium with exact rotation on the Hopf line.
namespace focus_bifurcation {

Polynomial homogeneousJet(Ring& plane,const Polynomial& model,unsigned degreeValue,
                          const std::array<Rational,2>& point,const std::array<Rational,2>* tangent=nullptr) {
    auto jet=plane.zero();
    for(const auto& [powers,value]:model) {
        if(static_cast<unsigned>(powers[0])+powers[1]!=degreeValue)continue;
        Rational term=0;
        if(tangent) {
            if(powers[2])term+=powers[2]*(*tangent)[0]*scalarPower(plane,point[0],powers[2]-1)*scalarPower(plane,point[1],powers[3]);
            if(powers[3])term+=powers[3]*(*tangent)[1]*scalarPower(plane,point[0],powers[2])*scalarPower(plane,point[1],powers[3]-1);
        } else term=scalarPower(plane,point[0],powers[2])*scalarPower(plane,point[1],powers[3]);
        Monomial termPower{};
        termPower[0]=powers[0];
        termPower[1]=powers[1];
        plane.addTerm(jet,termPower,term*value);
    }
    return jet;
}

Polynomial derivative(Ring& plane,const Polynomial& value,const std::array<Polynomial,2>& field) {
    auto result=plane.multiply(plane.derivative(value,0),field[0]);
    plane.addScaled(result,plane.multiply(plane.derivative(value,1),field[1]),{},1);
    return result;
}

struct FocusStep {
    Polynomial correction;
    Rational focus;
};

FocusStep solve(Ring& plane,const std::array<Polynomial,2>& linear,const Polynomial& radius,
                const Polynomial& lowerTerms,unsigned degreeValue) {
    const bool even=(degreeValue%2)==0;
    const std::size_t width=degreeValue+1+(even?1u:0u);
    quadratic_field::ExactMatrix system(width,width),right(width,1);
    const auto radial=even?plane.power(radius,degreeValue/2):plane.zero();
    const auto put=[&](const Polynomial& polynomial,std::size_t column,const Rational& sign) {
        for(const auto& [powers,coefficient]:polynomial)
            system(powers[1],column).scalar=sign*coefficient;
    };
    for(unsigned j=0;j<=degreeValue;++j) {
        const auto monomial=global_radial_orbits::powers(degreeValue-j,j);
        auto basis=plane.zero();
        plane.addTerm(basis,monomial,1);
        put(derivative(plane,basis,linear),j,1);
    }
    for(const auto& [powers,coefficient]:lowerTerms)right(powers[1],0).scalar=-coefficient;
    if(even) {
        put(radial,degreeValue+1,-1);
        // Remove the freedom to add a multiple of the quadratic first integral.
        system(degreeValue+1,0).scalar=1;
    }
    quadratic_field::Field arithmetic(plane.context);
    const auto reduced=quadratic_field::exactReduce(arithmetic,system);
    const auto solution=quadratic_field::exactSolve(arithmetic,system,reduced,
        std::optional<quadratic_field::ExactMatrix>(std::move(right)));
    if(solution.kind!="unique")throw Error(4,"The exact oscillator homological equation did not have its required unique solution.");
    auto correction=plane.zero();
    for(unsigned j=0;j<=degreeValue;++j)
        plane.addTerm(correction,global_radial_orbits::powers(degreeValue-j,j),solution.particular(j,0).scalar);
    const Rational focus=even?solution.particular(degreeValue+1,0).scalar:Rational(0);
    auto residual=derivative(plane,correction,linear);
    plane.addScaled(residual,lowerTerms,{},1);
    plane.addScaled(residual,radial,{},-focus);
    if(!residual.empty())throw Error(4,"The planar focus identity failed exact recomposition.");
    return {std::move(correction),focus};
}

Json certify(Ring& ambient,const Json& request) {
    if(request.value("state_count",0u)!=2||ambient.ids.size()!=4||ambient.context.complex()||
       ambient.context.approximate()||!ambient.context.conditions().empty())
        throw Error(1,"The focus method needs two exact centered state equations and two unfolding parameters.");
    const auto field=ambient.polynomials(request.at("entries"),2);
    if(field.size()!=2||!ambient.context.conditions().empty())
        throw Error(1,"Use two unconditional exact polynomial field components.");
    for(const auto& component:field)for(const auto& term:component)
        if(degree(term.first)>16)throw Error(7,"The formal focus method supports total degrees through sixteen.");
    Ring plane(ambient.context,{{"variables",{ambient.ids[0],ambient.ids[1]}}});
    Ring parameters(ambient.context,{{"variables",{ambient.ids[2],ambient.ids[3]}}});
    const auto& raw=request.value("parameter_point",Json::array({"0","0"}));
    if(!raw.is_array()||raw.size()!=2)throw Error(1,"Use a two-entry exact parameter candidate column.");
    const std::array<Rational,2> point{regional_lyapunov::closedRational(parameters,raw[0]),
        regional_lyapunov::closedRational(parameters,raw[1])};
    if(!ambient.context.conditions().empty())throw Error(1,"Parameter data must be unconditional.");
    const auto coefficient=[&](std::size_t component,unsigned x,unsigned y) {
        return generalized_hopf::coefficient(parameters,field[component],2,x,y);
    };
    auto report=status("unchecked","exact_planar_focus_values_with_affine_rotation_unfolding");
    report["hopf_certified"]=0;
    report["transverse_dimension"]=0;
    const auto reject=[&](std::string_view reason,const char* explanation) {
        report["outcome"]=reason;
        report["text"]=explanation;
        return report;
    };
    const auto alpha=coefficient(0,1,0),omegaPoly=coefficient(1,1,0);
    auto inverse=parameters.zero();
    parameters.addScaled(inverse,omegaPoly,{},-1);
    if(!coefficient(0,0,0).empty()||!coefficient(1,0,0).empty()||alpha!=coefficient(1,0,1)||
       inverse!=coefficient(0,0,1)||!constantPolynomial(omegaPoly)||
       !std::ranges::all_of(alpha,[](const auto& term){return degree(term.first)<=1;}))
        return reject("outside_focus_unfolding","The centered linear part needs an affine scalar drift and constant rotation.");
    const Rational omega=constantCoefficient(omegaPoly);
    const Rational ap=constantCoefficient(parameters.derivative(alpha,0)),aq=constantCoefficient(parameters.derivative(alpha,1));
    if(omega==0||constantCoefficient(alpha)+ap*point[0]+aq*point[1]!=0||(ap==0&&aq==0))
        return reject("noncritical_candidate","The exact candidate failed the frequency, trace or linear unfolding test.");
    const std::array<Rational,2> tangent{aq,-ap};
    std::vector<std::array<Polynomial,2>> jets(6,{plane.zero(),plane.zero()});
    for(unsigned k=1;k<=5;++k)for(std::size_t component=0;component<2;++component)
        jets[k][component]=homogeneousJet(plane,field[component],k,point);
    const auto radius=global_radial_orbits::squaredRadius(plane);
    if(!derivative(plane,radius,jets[1]).empty())throw Error(4,"The declared linear rotation failed to preserve the quadratic radius.");
    std::vector<Polynomial> terms(7,plane.zero());
    terms[2]=radius;
    Rational first=0,second=0;
    auto proof=Json::array();
    for(unsigned k=3;k<=6;++k) {
        auto drift=plane.zero();
        for(unsigned j=2;j<k;++j)plane.addScaled(drift,derivative(plane,terms[j],jets[k-j+1]),{},1);
        auto correction=solve(plane,jets[1],radius,drift,k);
        if(k==4)first=correction.focus;
        if(k==6)second=correction.focus;
        proof.push_back({{"degree",k},{"correction",plane.source(correction.correction)},{"focus",correction.focus.str()}});
        terms[k]=std::move(correction.correction);
    }
    std::array<Polynomial,2> quadraticDerivative{
        homogeneousJet(plane,field[0],2,point,&tangent),homogeneousJet(plane,field[1],2,point,&tangent)};
    std::array<Polynomial,2> cubicDerivative{
        homogeneousJet(plane,field[0],3,point,&tangent),homogeneousJet(plane,field[1],3,point,&tangent)};
    const auto firstCorrection=solve(plane,jets[1],radius,derivative(plane,radius,quadraticDerivative),3);
    auto differentiated=derivative(plane,radius,cubicDerivative);
    plane.addScaled(differentiated,derivative(plane,firstCorrection.correction,jets[2]),{},1);
    plane.addScaled(differentiated,derivative(plane,terms[3],quadraticDerivative),{},1);
    const auto focusDerivative=solve(plane,jets[1],radius,differentiated,4);
    const Rational determinant=-focusDerivative.focus;
    report.update({{"entries",{omega.str(),first.str(),second.str(),determinant.str()}},{"rows",1},{"columns",4},
        {"focus_identity",std::move(proof)},{"first_focus_hopf_tangent",focusDerivative.focus.str()}});
    if(first!=0||second==0||determinant==0)
        return reject("non_bautin_focus_values","The first or second focus value or the exact unfolding determinant failed the generalized Hopf test.");
    report.update({{"outcome","verified"},{"hopf_certified",1},{"verification","exact_focus_and_unfolding_identities"},
        {"evidence","exact_homogeneous_focus_equations_through_degree_six"},
        {"stable_branch",second<0?"outer":"inner"},{"unstable_branch",second<0?"inner":"outer"},
        {"text","Verified a planar generalized Hopf point by exact focus identities and an independent two-parameter unfolding."}});
    return report;
}
} // namespace focus_bifurcation
