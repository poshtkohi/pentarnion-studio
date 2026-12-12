namespace geodesic_field {

Json compute(ScalarContext& context,const Json& request) {
    const auto coordinates=request.at("variables").get<std::vector<std::string>>();
    const auto velocities=request.at("velocities").get<std::vector<std::string>>();
    const auto n=coordinates.size();
    if(context.approximate()||context.complex()||n<1||n>4||velocities.size()!=n)
        throw Error(1,"An exact geodesic field requires a real rational metric in one to four coordinates and independent velocity symbols.");
    auto variables=coordinates;
    variables.insert(variables.end(),velocities.begin(),velocities.end());
    auto sorted=variables;
    std::sort(sorted.begin(),sorted.end());
    if(std::adjacent_find(sorted.begin(),sorted.end())!=sorted.end())
        throw Error(1,"All coordinate and velocity symbols must be distinct.");

    Ring coordinateRing(context,request);
    const auto checkedMetric=metric_geometry::compute(coordinateRing,request);
    const auto& connection=checkedMetric.at("matrices").at("connection").at("entries");
    Ring stateRing(context,{{"variables",variables}});
    ParameterField field{stateRing};
    requireRationalFunctionParameters(stateRing, 8);
    const auto read=[&](const Json& expression) {return field.fromFraction(readRationalFunction(stateRing,expression));};

    std::vector<RationalFunction> rhs(2*n);
    for(std::size_t i=0;i<n;++i)rhs[i]=read(velocities[i]);
    RationalFunction speedSquared;
    for(std::size_t j=0;j<n;++j)for(std::size_t k=0;k<n;++k) {
        const auto product=field.multiply(rhs[j],rhs[k]);
        speedSquared=field.add(speedSquared,field.multiply(read(request.at("entries").at(j*n+k)),product));
        for(std::size_t i=0;i<n;++i)
            rhs[n+i]=metric_geometry::difference(field,rhs[n+i],field.multiply(read(connection.at((i*n+j)*n+k)),product));
    }
    RationalFunction change;
    for(std::size_t i=0;i<rhs.size();++i)
        change=field.add(change,field.multiply(metric_geometry::derivative(field,speedSquared,i),rhs[i]));
    metric_geometry::verify(change==RationalFunction{},"The exact geodesic field failed the conserved metric-speed identity.");

    auto report=status("geodesic_field_verified","exact_on_metric_domain_and_declared_coordinates");
    report.update(poisson_structure::matrixJson(field,2*n,1,rhs));
    report["metric_speed_verified"]=1;
    report["state_count"]=2*n;
    report["speed_squared"]=field.source(speedSquared);
    report["evidence"]="checked_metric_compatibility_and_exact_speed_derivative";
    report["conditions"]=Json::array();
    for(const auto& condition:context.conditions())
        report["conditions"].push_back({{"relation",condition.relation},{"expression",context.source(condition.expression)}});
    report["text"]="Exact first-order geodesic field and metric-speed conservation verified.";
    return report;
}

} // namespace geodesic_field