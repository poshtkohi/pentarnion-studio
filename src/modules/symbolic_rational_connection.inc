namespace rational_connection {

using Scalar=RationalFunction;

bool avoidsZero(Ring& ring,const Polynomial& polynomial) {
    using namespace certified_delay_events;
    if(atPoint(ring,polynomial,0)==0||atPoint(ring,polynomial,1)==0)return false;
    const auto order=polynomialDegree(polynomial);
    if(order>32)throw Error(7,"The connecting-orbit domain check supports polynomials through degree 32.");
    if(order==0)return true;
    const auto sequence=sturmSequence(ring,radical(ring,polynomial));
    return variations(ring,sequence,0)==variations(ring,sequence,1);
}

Rational evaluate(const Scalar& value,ParameterField& field,const Rational& point) {
    const auto fraction=field.toFraction(value);
    return atPoint(field.ring,fraction.numerator,point)/atPoint(field.ring,fraction.denominator,point);
}

Scalar compose(ParameterField& field,const Polynomial& polynomial,std::span<const Scalar> path) {
    Scalar result;
    for(const auto& [powers,coefficient]:polynomial) {
        if(degree(powers)>8)throw Error(7,"Connecting-orbit vector fields are bounded to total degree eight.");
        Scalar term{coefficient,{}};
        for(std::size_t i=0;i<path.size();++i)
            for(unsigned exponent=0;exponent<powers[i];++exponent)
                term=field.multiply(term,path[i]);
        result=field.add(result,term);
    }
    return result;
}

Json verify(ScalarContext& context,const Json& request) {
    const auto& vector=request.at("entries");
    const auto& coordinates=request.at("path");
    const auto name=request.at("parameter").get<std::string>();
    const auto symbols=request.at("variables").get<std::vector<std::string>>();
    const auto n=symbols.size();
    if(context.approximate()||context.complex()||n<1||n>4||!vector.is_array()||!coordinates.is_array()||
       vector.size()!=n||coordinates.size()!=n||std::find(symbols.begin(),symbols.end(),name)!=symbols.end())
        throw Error(1,"Supply one to four exact real autonomous equations, an independent path parameter and a matching rational path.");

    Ring fieldRing(context,request);
    Ring parameterRing(context,{{"variables",{name}}});
    ParameterField field{parameterRing};
    const auto rate=certified_delay_events::exactConstant(parameterRing,request.value("rate",Json("1")));
    if(rate<=0)throw Error(1,"The logistic time-map rate must be a positive exact rational.");
    const auto equations=fieldRing.polynomials(vector);
    const auto invalid=[](std::string_view reason,std::string_view message) {
        auto report=status(reason,"candidate_rejected");
        report["verification"]="rejected";
        report["outcome"]=reason;
        report["connection_type"]="unproved";
        report["text"]=message;
        return report;
    };

    std::vector<Scalar> path;
    path.reserve(n);
    for(const auto& entry:coordinates) {
        const auto fraction=readRationalFunction(parameterRing,entry);
        if(certified_delay_events::polynomialDegree(fraction.numerator)>16||
           certified_delay_events::polynomialDegree(fraction.denominator)>16)
            throw Error(7,"The connecting path coordinates must have numerator and denominator degree at most 16.");
        if(!avoidsZero(parameterRing,fraction.denominator))
            return invalid("path_has_pole","A path denominator vanishes on the closed parameter interval [0,1].");
        path.push_back(field.fromFraction(fraction));
    }

    const auto guardSnapshot=context.conditions();
    for(const auto& guard:guardSnapshot) {
        if(guard.relation!="nonzero")
            throw Error(1,"The exact connection check supports only nonzero guards in the path parameter.");
        const auto fraction=parameterRing.fraction(expressionGraph(context,guard.expression));
        if(!avoidsZero(parameterRing,fraction.numerator)||!avoidsZero(parameterRing,fraction.denominator))
            return invalid("source_domain_excludes_path","A retained source denominator excludes part of [0,1].");
    }
    if(std::all_of(path.begin(),path.end(),[](const Scalar& entry){return !entry.fraction;}))
        return invalid("constant_path","An equilibrium alone is not a connecting orbit.");

    const auto identity=parameterRing.polynomial(name);
    auto compactSpeed=identity;
    parameterRing.addScaled(compactSpeed,parameterRing.multiply(identity,identity),{},-1);
    const auto speed=field.multiply(Scalar{rate,{}},field.fromFraction({std::move(compactSpeed),parameterRing.constant(1)}));
    std::vector<Scalar> endpoints;
    endpoints.reserve(2*n);
    bool same=true;
    for(std::size_t i=0;i<n;++i) {
        const auto image=compose(field,equations[i],path);
        const auto tangent=field.multiply(metric_geometry::derivative(field,path[i],0),speed);
        if(tangent!=image)
            return invalid("flow_identity_failed","The path does not satisfy the vector field with the declared time map.");
        if(evaluate(image,field,0)!=0||evaluate(image,field,1)!=0)
            throw Error(4,"The verified connection did not reproduce stationary endpoints.");
        const auto from=evaluate(path[i],field,0);
        const auto to=evaluate(path[i],field,1);
        same=same&&from==to;
        endpoints.push_back({from,{}});
        endpoints.push_back({to,{}});
    }

    auto result=status("verified_connecting_orbit","exact_path_on_entire_real_time");
    result.update(poisson_structure::matrixJson(field,n,2,endpoints));
    result["outcome"]="verified";
    result["connection_type"]=same?"homoclinic":"heteroclinic";
    result["endpoint_equilibria_verified"]=1;
    result["path_identity_verified"]=1;
    result["path_domain_verified"]=1;
    result["orbit_parameterization"]=poisson_structure::matrixJson(field,n,1,path);
    result["evidence"]="sturm_domain_and_exact_logistic_flow_identity";
    if(n==2) {
        std::array<Scalar,4> jacobian;
        for(std::size_t i=0;i<2;++i)for(std::size_t j=0;j<2;++j)
            jacobian[i*2+j]=compose(field,fieldRing.derivative(equations[i],j),path);
        const auto determinant=metric_geometry::difference(field,field.multiply(jacobian[0],jacobian[3]),
                                                             field.multiply(jacobian[1],jacobian[2]));
        result["start_planar_saddle"]=static_cast<int>(evaluate(determinant,field,0)<0);
        result["end_planar_saddle"]=static_cast<int>(evaluate(determinant,field,1)<0);
    }
    result["text"]=same?"Exact homoclinic orbit over all real time is verified.":"Exact heteroclinic orbit over all real time is verified.";
    return result;
}

} // namespace rational_connection