namespace affine_connection {

Json certify(ScalarContext& context,const Json& request) {
    Ring fieldRing(context,request);
    const auto n=fieldRing.ids.size();
    const auto& rawField=request.at("entries");
    const auto& rawStart=request.at("start");
    const auto& rawFinish=request.at("finish");
    if(context.complex()||context.approximate()||!request.value("conditions",Json::array()).empty()||
       !rawField.is_array()||rawField.size()!=n||!rawStart.is_array()||rawStart.size()!=n||
       !rawFinish.is_array()||rawFinish.size()!=n)
        throw Error(1,"Use unconditional real rational polynomials and two matching exact equilibrium columns.");

    auto parameter=request.value("parameter",std::string("penta_connection_segment_s"));
    while(std::find(fieldRing.ids.begin(),fieldRing.ids.end(),parameter)!=fieldRing.ids.end()) {
        if(request.contains("parameter"))
            throw Error(1,"Use a segment parameter independent of the state coordinates.");
        parameter+="_";
    }
    Ring segment(context,{{"variables",{parameter}}});
    const auto field=fieldRing.polynomials(rawField);
    const auto start=segment.polynomials(rawStart);
    const auto finish=segment.polynomials(rawFinish);
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"The field and endpoints must be unconditional and exact.");
    const auto s=segment.polynomial(parameter);
    auto sMinusOne=s;
    segment.addTerm(sMinusOne,{},-1);

    auto report=status("unchecked","affine_segment_only");
    report["endpoint_equilibria_verified"]=0;
    report["path_identity_verified"]=0;
    report["interior_equilibria"]=-1;
    const auto reject=[&](const char* reason,const char* explanation) {
        report["outcome"]=reason;
        report["verification"]="candidate_rejected";
        report["connection_type"]="unproved";
        report["text"]=explanation;
        return report;
    };
    std::vector<Rational> delta;
    std::vector<Polynomial> path;
    delta.reserve(n);
    path.reserve(n);
    for(std::size_t i=0;i<n;++i) {
        if(certified_delay_events::polynomialDegree(start[i])!=0||
           certified_delay_events::polynomialDegree(finish[i])!=0)
            throw Error(1,"Affine connection endpoints must be closed exact rational coordinates.");
        const Rational difference=atPoint(segment,finish[i],0)-atPoint(segment,start[i],0);
        auto coordinate=start[i];
        segment.addScaled(coordinate,s,{},difference);
        delta.push_back(difference);
        path.push_back(std::move(coordinate));
    }
    const auto pivot=std::find_if(delta.begin(),delta.end(),[](const auto& entry){return entry!=0;});
    if(pivot==delta.end())return reject("identical_endpoints","A heteroclinic segment requires two distinct endpoints.");

    std::vector<Polynomial> restricted;
    restricted.reserve(n);
    for(const auto& component:field) {
        if(std::any_of(component.begin(),component.end(),[](const auto& term){return degree(term.first)>32;}))
            throw Error(7,"Affine connection fields support total degrees through 32.");
        auto trace=certified_polynomial_delay::compose(segment,component,path);
        if(atPoint(segment,trace,0)!=0||atPoint(segment,trace,1)!=0)
            return reject("endpoint_not_equilibrium","At least one supplied point is not an equilibrium.");
        restricted.push_back(std::move(trace));
    }
    report["endpoint_equilibria_verified"]=1;
    auto speed=segment.zero();
    segment.addScaled(speed,restricted[static_cast<std::size_t>(pivot-delta.begin())],{},1/(*pivot));
    for(std::size_t i=0;i<n;++i) {
        auto tangent=segment.zero();
        segment.addScaled(tangent,speed,{},delta[i]);
        if(restricted[i]!=tangent)
            return reject("tangency_failed","The vector field has a nonzero transverse component on the candidate segment.");
    }
    report["path_identity_verified"]=1;
    if(speed.empty())return reject("stationary_segment","The whole candidate segment consists of equilibria.");

    auto interior=speed;
    const auto removeEndpoint=[&](const Polynomial& factor,const Rational& point) {
        unsigned order=0;
        while(atPoint(segment,interior,point)==0) {
            interior=segment.exactQuotient(std::move(interior),factor);
            ++order;
        }
        return order;
    };
    const auto startOrder=removeEndpoint(s,0),finishOrder=removeEndpoint(sMinusOne,1);
    if(startOrder==0||finishOrder==0)
        throw Error(4,"Affine speed failed to reproduce the stationary endpoints.");
    const auto sequence=sturmSequence(segment,certified_delay_events::radical(segment,interior));
    const auto left=variations(segment,sequence,0),right=variations(segment,sequence,1);
    if(left<right)throw Error(4,"The segment Sturm count failed variation monotonicity.");
    report["interior_equilibria"]=left-right;
    report["start_vanishing_order"]=startOrder;
    report["finish_vanishing_order"]=finishOrder;
    report["interior_sturm_variations"]={left,right};
    report["deflated_speed"]=segment.source(interior);
    report["segment_path"]={{"rows",n},{"columns",1},{"entries",segment.sources(path)}};
    report["segment_speed"]=segment.source(speed);
    report["parameter_id"]=parameter;
    if(left!=right)return reject("interior_equilibrium","An interior equilibrium separates the two supplied endpoints.");

    const auto midpoint=atPoint(segment,speed,Rational(1)/2);
    if(midpoint==0)throw Error(4,"A root-free segment unexpectedly has zero midpoint speed.");
    const bool forward=midpoint>0;
    auto endpoints=Json::array();
    for(std::size_t i=0;i<n;++i) {
        endpoints.push_back(segment.source(forward?start[i]:finish[i]));
        endpoints.push_back(segment.source(forward?finish[i]:start[i]));
    }
    // Polynomial zeros of positive order at both ends make the travel
    // time integral diverge at each end, giving an orbit for t in R.
    report["entries"]=std::move(endpoints);
    report["rows"]=n;
    report["columns"]=2;
    report["outcome"]="verified";
    report["connection_type"]="heteroclinic";
    report["direction"]=forward?1:-1;
    report["verification"]="verified_affine_heteroclinic";
    report["coverage"]="affine_segment_connection_over_all_real_time";
    report["evidence"]="exact_tangency_endpoint_orders_and_sturm_speed_sign";
    report["text"]="A heteroclinic orbit on the supplied affine segment is verified for all real time.";
    return report;
}

} // namespace affine_connection
