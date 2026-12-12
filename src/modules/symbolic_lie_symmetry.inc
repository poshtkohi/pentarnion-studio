namespace lie_symmetry {

Json verify(ScalarContext& context,const Json& request) {
    const auto states=request.at("variables").get<std::vector<std::string>>();
    const auto clock=request.at("time").get<std::string>();
    const auto parameters=request.value("parameters",std::vector<std::string>{});
    const auto n=states.size();
    if(n<1||n>5||clock.empty()||parameters.size()>maxVariables||n+1+parameters.size()>maxVariables||
       context.complex()||context.approximate())
        throw Error(1,"Lie symmetry verification needs exact real data, one clock and 1..5 states within eight total symbols.");
    auto ids=states;
    ids.push_back(clock);
    ids.insert(ids.end(),parameters.begin(),parameters.end());
    Ring ring(context,{{"variables",ids}});
    ParameterField field{ring};
    const auto read=[&](const Json& entries) {
        if(!entries.is_array()||entries.size()!=n)
            throw Error(1,"Use one exact expression per state in the flow and spatial generator.");
        std::vector<RationalFunction> values;
        for(const auto& entry:entries)
            values.push_back(field.fromFraction(readRationalFunction(ring,entry)));
        return values;
    };
    const auto dynamics=read(request.at("entries"));
    const auto spatial=read(request.at("generator"));
    const auto tau=request.contains("time_component")?
        field.fromFraction(readRationalFunction(ring,request.at("time_component"))):RationalFunction{};
    const auto partial=[&](const RationalFunction& value,std::size_t i) {
        return metric_geometry::derivative(field,value,i);
    };
    const auto apply=[&](const RationalFunction& value,const RationalFunction& time,
                         const std::vector<RationalFunction>& flow) {
        auto result=field.multiply(time,partial(value,n));
        for(std::size_t j=0;j<n;++j)
            result=field.add(result,field.multiply(flow[j],partial(value,j)));
        return result;
    };
    const auto total=[&](const RationalFunction& value) {
        return apply(value,RationalFunction{1,{}},dynamics);
    };
    if(context.approximate()||context.complex())
        throw Error(1,"The candidate and field must have exact rational coefficients.");

    std::vector<RationalFunction> characteristic;
    for(std::size_t i=0;i<n;++i)
        characteristic.push_back(metric_geometry::difference(field,spatial[i],field.multiply(tau,dynamics[i])));
    const auto dTau=total(tau);
    bool verified=true;
    auto entries=Json::array(),components=Json::array();
    for(std::size_t i=0;i<n;++i) {
        auto residual=metric_geometry::difference(field,total(spatial[i]),apply(dynamics[i],tau,spatial));
        residual=metric_geometry::difference(field,residual,field.multiply(dTau,dynamics[i]));
        const auto independent=metric_geometry::difference(field,total(characteristic[i]),
            apply(dynamics[i],RationalFunction{},characteristic));
        if(residual!=independent)
            throw Error(4,"The two exact Lie symmetry determining identities disagree.");
        verified=verified&&residual==RationalFunction{};
        entries.push_back(field.source(residual));
        components.push_back(field.source(characteristic[i]));
    }
    checkRationalFunctionExclusions(ring);
    auto guards=Json::array();
    for(const auto& guard:context.conditions()) {
        const auto symbols=context.symbols(guard.expression);
        if(!std::all_of(symbols.begin(),symbols.end(),[&](const auto& id) {
            return std::find(ids.begin(),ids.end(),id)!=ids.end();
        }))
            throw Error(1,"A Lie symmetry source guard refers to an undeclared symbol.");
        guards.push_back({{"relation",guard.relation},{"expression",context.source(guard.expression)}});
    }
    const auto nonzero=[](const RationalFunction& value){return value!=RationalFunction{};};
    const bool nontrivial=nonzero(tau)||std::any_of(spatial.begin(),spatial.end(),nonzero);
    const bool transverse=std::any_of(characteristic.begin(),characteristic.end(),nonzero);
    auto result=status("exact_identity_checked","supplied_local_infinitesimal_generator");
    result["outcome"]=!verified?"nonzero_determining_residual":!nontrivial?"zero_generator":
        transverse?"verified_point_symmetry":"verified_tangent_generator";
    result["evidence"]="prolongation_and_evolutionary_residuals_agree";
    result["symmetry_verified"]=verified?1:0;
    result["nontrivial_generator"]=nontrivial?1:0;
    result["nonzero_characteristic"]=transverse?1:0;
    result["time_symbol"]=clock;
    result["rows"]=n;
    result["columns"]=1;
    result["entries"]=std::move(entries);
    result["conditions"]=guards;
    result["domain_conditions"]=guards;
    result["characteristic"]={{"rows",n},{"columns",1},{"entries",std::move(components)},
                              {"conditions",std::move(guards)}};
    result["coefficient_domain"]="rational_function_field";
    return result;
}

}
