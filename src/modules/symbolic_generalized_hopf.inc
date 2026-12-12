// A verified radial generalized Hopf normal form and its two cycle branches.
namespace generalized_hopf {

Polynomial plane(Ring& ring,const Polynomial& polynomial,std::size_t states) {
    auto result=ring.zero();
    for(const auto& [powers,coefficient]:polynomial) {
        if(std::any_of(powers.begin()+2,powers.begin()+states,[](unsigned p){return p!=0;}))continue;
        ring.addTerm(result,powers,coefficient);
    }
    return result;
}

Polynomial coefficient(Ring& parameters,const Polynomial& polynomial,std::size_t states,unsigned x,unsigned y) {
    auto result=parameters.zero();
    for(const auto& [powers,value]:polynomial)if(powers[0]==x&&powers[1]==y) {
        Monomial term{};
        term[0]=powers[states];
        term[1]=powers[states+1];
        parameters.addTerm(result,term,value);
    }
    return result;
}

Polynomial lift(Ring& ring,const Polynomial& polynomial,std::size_t states) {
    auto result=ring.zero();
    for(const auto& [powers,value]:polynomial) {
        Monomial term{};
        term[states]=powers[0];
        term[states+1]=powers[1];
        ring.addTerm(result,term,value);
    }
    return result;
}

Json certify(Ring& ring,const Json& request) {
    const auto states=request.value("state_count",0u);
    if(states<2||states>6||ring.ids.size()!=states+2||ring.context.complex()||
       ring.context.approximate()||!ring.context.conditions().empty())
        throw Error(1,"Use two to six exact real state equations and two independent unfolding parameters.");
    const auto field=ring.polynomials(request.at("entries"),6);
    if(field.size()!=states||!ring.context.conditions().empty())
        throw Error(1,"Supply an unconditional polynomial field with one entry per state.");
    Ring parameters(ring.context,{{"variables",{ring.ids[states],ring.ids[states+1]}}});
    const auto xField=plane(ring,field[0],states),yField=plane(ring,field[1],states);
    const auto a=coefficient(parameters,xField,states,1,0);
    const auto b=coefficient(parameters,xField,states,3,0);
    const auto c=coefficient(parameters,xField,states,5,0);
    const auto frequency=coefficient(parameters,yField,states,1,0);
    auto report=status("unchecked","radial_generalized_hopf_with_hurwitz_transverse_block");
    report["hopf_certified"]=0;
    report["transverse_dimension"]=states-2;
    const auto reject=[&](std::string_view reason,const char* text) {
        report["outcome"]=reason;
        report["text"]=text;
        return report;
    };
    const auto affine=[](const auto& value){return std::ranges::all_of(value,[](const auto& entry){
        return degree(entry.first)<=1;});};
    if(!affine(a)||!affine(b)||!constantPolynomial(c)||!constantPolynomial(frequency))
        return reject("outside_radial_normal_form","Require affine linear and cubic radial coefficients and constant quintic and angular terms.");
    const Rational quintic=constantCoefficient(c),omega=constantCoefficient(frequency);
    if(quintic==0||omega==0)
        return reject("degenerate_radial_normal_form","The quintic radial coefficient and frequency both need to be nonzero.");
    const auto x=ring.polynomial(ring.ids[0]),y=ring.polynomial(ring.ids[1]);
    const auto radius=global_radial_orbits::squaredRadius(ring);
    auto drift=lift(ring,a,states);
    ring.addScaled(drift,ring.multiply(lift(ring,b,states),radius),{},1);
    ring.addScaled(drift,ring.multiply(radius,radius),{},quintic);
    auto expectedX=ring.multiply(x,drift),expectedY=ring.multiply(y,drift);
    ring.addScaled(expectedX,y,{},-omega);
    ring.addScaled(expectedY,x,{},omega);
    if(expectedX!=xField||expectedY!=yField)
        return reject("outside_radial_normal_form","The exact restriction does not give a quintic radial equation with constant angular speed.");

    if(states>2) {
        std::vector<Rational> linear((states-2)*(states-2));
        for(std::size_t i=2;i<states;++i)for(const auto& [powers,value]:field[i]) {
            unsigned normalDegree=0;
            for(std::size_t j=2;j<states;++j)normalDegree+=powers[j];
            if(normalDegree==0)
                return reject("plane_not_invariant","The transverse vector field does not vanish on the proposed invariant plane.");
            if(normalDegree>1)continue;
            if(degree(powers)!=1)
                return reject("nonconstant_transverse_linearization","The transverse linearization on the invariant plane must be constant.");
            for(std::size_t j=2;j<states;++j)if(powers[j])linear[(i-2)*(states-2)+j-2]=value;
        }
        auto entries=Json::array();
        for(const auto& value:linear)entries.push_back(value.str());
        const auto stability=quadratic_field::exactLinearLyapunov(ring.context,
            {{"entries",entries},{"matrix_rows",states-2},{"matrix_columns",states-2}});
        if(stability.at("outcome")!="hurwitz_certified")
            return reject("transverse_not_hurwitz","The constant transverse matrix did not pass exact Hurwitz certification.");
        report["transverse_certificate"]=stability;
    }
    const Rational a0=constantCoefficient(a),b0=constantCoefficient(b);
    const Rational a1=constantCoefficient(parameters.derivative(a,0)),a2=constantCoefficient(parameters.derivative(a,1));
    const Rational b1=constantCoefficient(parameters.derivative(b,0)),b2=constantCoefficient(parameters.derivative(b,1));
    const Rational determinant=a1*b2-a2*b1;
    if(determinant==0)
        return reject("degenerate_parameter_unfolding","The two parameters do not vary the linear and cubic coefficients independently.");
    const auto invert=[&](const Rational& alpha,const Rational& beta) {
        const Rational mu=((alpha-a0)*b2-(beta-b0)*a2)/determinant;
        const Rational nu=(a1*(beta-b0)-b1*(alpha-a0))/determinant;
        if(a0+a1*mu+a2*nu!=alpha||b0+b1*mu+b2*nu!=beta)
            throw Error(4,"Generalized Hopf unfolding inversion failed exact substitution.");
        return std::array<Rational,2>{mu,nu};
    };
    const auto origin=invert(0,0);
    const auto atOne=invert(0,-2*quintic),atTwo=invert(quintic,0);
    const std::array<Rational,2> linear{atOne[0]-origin[0],atOne[1]-origin[1]};
    const std::array<Rational,2> quadratic{atTwo[0]-origin[0],atTwo[1]-origin[1]};
    // A fold occurs at alpha=quintic*s^2, beta=-2*quintic*s for the squared radius s>0.
    const auto target=regional_lyapunov::closedRational(parameters,request.value("switch_radius2",Json("1/16")));
    if(target<=0)throw Error(1,"Use a strictly positive exact squared radius for the branch switch.");
    const Rational delta=target/2,alpha=quintic*(target*target-delta*delta),beta=-2*quintic*target;
    const auto switched=invert(alpha,beta);
    const Rational small=target-delta,large=target+delta;
    if(alpha+small*(beta+small*quintic)!=0||alpha+large*(beta+large*quintic)!=0)
        throw Error(4,"The two switched cycle radii failed direct exact substitution.");

    report.update({{"outcome","verified"},{"hopf_certified",1},{"verification","exact_generalized_hopf_and_cycle_branch_identities"},
        {"evidence","exact_radial_unfolding_and_transverse_lyapunov"},{"rows",2},{"columns",3},
        {"entries",{origin[0].str(),linear[0].str(),quadratic[0].str(),origin[1].str(),linear[1].str(),quadratic[1].str()}},
        {"switch_parameters",{{"rows",2},{"columns",1},{"entries",{switched[0].str(),switched[1].str()}}}},
        {"cycle_radii_squared",{{"rows",2},{"columns",1},{"entries",{small.str(),large.str()}}}},
        {"frequency",omega.str()},{"radial_quintic",quintic.str()},{"unfolding_determinant",determinant.str()},
        {"stable_branch",quintic<0?"outer":"inner"},{"unstable_branch",quintic<0?"inner":"outer"},
        {"text","Generalized Hopf point, fold-of-cycles curve and two exact switched cycle seeds verified."}});
    return report;
}
} // namespace generalized_hopf
