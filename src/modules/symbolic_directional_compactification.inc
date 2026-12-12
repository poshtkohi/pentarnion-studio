// Included in the chart module's anonymous namespace.

struct DirectionalChart {
    Expressions forward, inverse, scaled, field;
    Expr clock;
};

DirectionalChart buildDirectionalChart(ScalarContext& c,const Expressions& states,const Expressions& coordinates,
                                       const Json& polynomials,std::size_t axis,int direction,int clockPower) {
    const auto sign=c.integer(direction);
    const auto& z=coordinates.front();
    const auto n=states.size();
    Expressions numerator(n);
    for(std::size_t i=0,j=1;i<n;++i)numerator[i]=i==axis?sign:coordinates[j++];

    DirectionalChart result;
    result.clock=c.pow(z,clockPower);
    const auto reciprocal=c.div(sign,states[axis]);
    result.inverse.push_back(reciprocal);
    for(std::size_t i=0;i<n;++i) {
        result.forward.push_back(c.div(numerator[i],z));
        if(i!=axis)result.inverse.push_back(c.mul(reciprocal,states[i]));
    }
    for(const auto& polynomial:polynomials) {
        auto sum=c.integer(0);
        for(const auto& term:polynomial.at("terms")) {
            const auto powers=term.at("exponents").get<std::vector<int>>();
            const auto total=std::accumulate(powers.begin(),powers.end(),0);
            const auto coefficient=c.rational(term.at("coefficient").get<std::string>());
            auto scaled=c.mul(coefficient,c.pow(z,clockPower+1-total));
            for(std::size_t i=0;i<n;++i)
                scaled=c.mul(scaled,c.pow(numerator[i],powers[i]));
            sum=c.add(sum,scaled);
        }
        result.scaled.push_back(c.simplify(sum));
    }
    const auto pivot=c.mul(sign,result.scaled[axis]);
    result.field.push_back(c.neg(c.mul(z,pivot)));
    for(std::size_t i=0;i<n;++i)
        if(i!=axis)result.field.push_back(c.simplify(c.sub(result.scaled[i],c.mul(numerator[i],pivot))));
    return result;
}

Expressions compactificationResiduals(ScalarContext& c,const Expressions& actual,const Expressions& expected) {
    Expressions residuals;
    residuals.reserve(actual.size());
    for(std::size_t i=0;i<actual.size();++i)
        residuals.push_back(c.simplify(c.expand(c.sub(actual[i],expected[i]))));
    return residuals;
}

Json directionalOverlap(ScalarContext& c,const DirectionalChart& first,const DirectionalChart& second,
                        const Symbols& stateNames,const Symbols& chartNames,const Expressions& coordinates,
                        std::size_t targetAxis,int targetDirection) {
    auto toSecond=substituteAll(c,second.inverse,coordinateBindings(stateNames,first.forward));
    auto toFirst=substituteAll(c,first.inverse,coordinateBindings(stateNames,second.forward));
    const auto secondInFirst=coordinateBindings(chartNames,toSecond);
    const auto firstInSecond=coordinateBindings(chartNames,toFirst);
    const auto roundTripA=compactificationResiduals(c,substituteAll(c,toFirst,secondInFirst),coordinates);
    const auto roundTripB=compactificationResiduals(c,substituteAll(c,toSecond,firstInSecond),coordinates);
    if(verification(c,roundTripA,true)!="conditional"||verification(c,roundTripB,true)!="conditional")
        throw Error(4,"Could not verify the directional chart overlap inverse exactly.");
    const auto timeChange=c.div(first.clock,c.substitute(second.clock,secondInFirst));

    const auto lhs=multiply(c,jacobian(c,toSecond,chartNames),first.field);
    auto rhs=substituteAll(c,second.field,secondInFirst);
    for(auto& entry:rhs)entry=c.mul(timeChange,entry);
    const auto residuals=compactificationResiduals(c,lhs,rhs);
    if(verification(c,residuals,true)!="conditional")
        throw Error(4,"Could not verify the directional chart overlap vector field within the exact bound.");

    const auto anchor=c.mul(c.integer(targetDirection),first.forward[targetAxis]);
    return {{"target_axis",targetAxis+1},{"target_direction",targetDirection},
        {"target_coordinates",chartNames},{"source_to_target",sources(c,toSecond)},
        {"target_to_source",sources(c,toFirst)},{"d_target_time_d_source_time",c.source(timeChange)},
        {"source_round_trip_residuals",sources(c,roundTripA)},{"target_round_trip_residuals",sources(c,roundTripB)},
        {"vector_field_residuals",sources(c,residuals)},{"verification","exact_identity_checked"},
        {"conditions",Json::array({{{"relation","positive"},{"expression",c.source(coordinates.front())}},
                                  {{"relation","positive"},{"expression",c.source(anchor)}}})}};
}

Json directionalTimeReconstruction(ScalarContext& c,const Json& request,const DirectionalChart& chart,
                                    const Expressions& input,const Expressions& states,const Symbols& stateNames,
                                    const Symbols& chartNames,
                                    const std::vector<Condition>& modelConditions,std::size_t axis,int direction) {
    if(!request.contains("rhs"))return {{"outcome","initial_not_supplied"}};
    const auto initial=parseExpressions(c,request.at("rhs"));
    require(initial.size()==states.size() &&
        std::all_of(initial.begin(),initial.end(),[&](const auto& value){
            return expressionGraph(c,value).at("kind")=="rational";
        }),"The directional chart needs one exact rational initial coordinate per physical state.");
    require(c.sign(initial[axis])==direction,"The initial point must follow the selected component sign.");
    const auto physicalBindings=coordinateBindings(stateNames,initial);
    for(const auto& condition:modelConditions) {
        const auto sign=c.sign(c.substitute(condition.expression,physicalBindings));
        const auto& relation=condition.relation;
        const bool valid=sign&&(relation=="nonzero"?*sign!=0:relation=="nonnegative"?*sign>=0:*sign>0);
        require(valid,"Could not verify an original domain condition at the initial point.");
    }
    const auto chartInitial=substituteAll(c,chart.inverse,physicalBindings);
    Json result={{"outcome","clock_ode_only"},{"initial_state",sources(c,initial)},
                 {"initial_chart_state",sources(c,chartInitial)},{"clock_initial","0"}};
    if(!modelConditions.empty())return result;

    // A constant transverse vector is an invariant ray when all transverse
    // equations vanish as identities on that ray.
    Substitutions ray;
    for(std::size_t i=1;i<chartNames.size();++i)ray.emplace(chartNames[i],chartInitial[i]);
    for(std::size_t i=1;i<chart.field.size();++i)
        if(c.zero(c.substitute(chart.field[i],ray))!="proved")return result;
    result["invariant_ray_evidence"]="exact_identity_checked";

    Substitutions physicalRay;
    for(std::size_t i=0;i<states.size();++i)
        if(i!=axis)physicalRay.emplace(stateNames[i],
                        c.mul(c.div(initial[i],initial[axis]),states[axis]));
    const auto onRay=c.expand(c.substitute(input[axis],physicalRay));
    const auto ring=executePolynomials(c,{{"variables",{stateNames[axis]}},{"entries",{c.source(onRay)}}},"polynomial_info").value();
    const auto& terms=ring.at("polynomials").at(0).at("terms");
    if(terms.size()!=1)return result;
    const auto& term=terms.front();
    const auto degree=term.at("exponents").at(0).get<int>();
    const auto coefficient=c.rational(term.at("coefficient").get<std::string>());
    const auto sign=c.integer(direction);
    const auto outward=c.mul(coefficient,c.pow(sign,degree+1));
    if(c.sign(outward)!=1) {
        result["outcome"]="outgoing_escape_not_established";
        return result;
    }
    result["evidence"]="exact_identity_checked";
    if(degree<=1) {
        result["outcome"]="infinite_physical_time";
    } else {
        const auto distance=c.mul(sign,initial[axis]);
        const auto denominator=c.mul(c.integer(degree-1),c.mul(outward,c.pow(distance,degree-1)));
        result["elapsed"]=c.source(c.div(c.integer(1),denominator));
        result["outcome"]="finite_physical_time";
    }
    return result;
}

Json compactifyDirectional(ScalarContext& c,const Json& request) {
    require(!c.complex()&&!c.approximate(),"Directional compactification requires exact real polynomials over Q.");
    const auto& entries=request.at("entries");
    require(entries.is_array()&&entries.size()>=2&&entries.size()<=5,
            "A multidimensional directional chart needs 2 through 5 polynomial components.");
    const auto n=entries.size();
    const auto names=request.at("variables").get<Symbols>();
    require(names.size()==2*n+2,
            "Supply the physical states, radial and transverse chart coordinates, physical time and chart time.");
    checkSymbols(c,names,"directional compactification");
    const Symbols stateNames(names.begin(),names.begin()+static_cast<std::ptrdiff_t>(n));
    const Symbols chartNames(names.begin()+static_cast<std::ptrdiff_t>(n),names.end()-2);
    const auto axisOption=request.at("axis").get<std::size_t>();
    const auto direction=request.value("direction",1);
    require(axisOption>=1&&axisOption<=n&&(direction==1||direction==-1),
            "Select a one-based physical axis and direction +1 or -1.");
    const auto axis=axisOption-1;
    const auto state=variables(c,stateNames), q=variables(c,chartNames);
    const auto& z=q.front();
    const auto& time=names[2*n];
    const auto& chartTime=names.back();
    const auto input=parseExpressions(c,entries);
    const auto modelConditions=c.conditions();
    for(const auto& guard:modelConditions)
        for(const auto& symbol:c.symbols(guard.expression))
            require(std::find(stateNames.begin(),stateNames.end(),symbol)!=stateNames.end(),
                    "The retained conditions of a directional chart must be autonomous in its physical states.");

    auto ringRequest=request;
    ringRequest["variables"]=stateNames;
    const auto polynomials=executePolynomials(c,ringRequest,"polynomial_info").value().at("polynomials");
    int maxDegree=0;
    for(const auto& polynomial:polynomials)
        if(!polynomial.at("terms").empty())maxDegree=std::max(maxDegree,polynomial.at("total_degree").get<int>());
    if(maxDegree>16)throw Error(7,"Directional compactification supports polynomial degrees through 16.");
    const auto clockPower=std::max(0,maxDegree-1);

    c.clearConditions();
    const auto chart=buildDirectionalChart(c,state,q,polynomials,axis,direction,clockPower);
    const auto toPhysical=coordinateBindings(stateNames,chart.forward);
    std::vector<Constraint> physicalDomain;
    addConstraint(c,physicalDomain,"positive",z,"Physical chart interior and positive clock.");
    for(const auto& guard:modelConditions)
        addConstraint(c,physicalDomain,guard.relation,c.substitute(guard.expression,toPhysical),
                      "Original physical domain condition pulled back to the directional chart.");

    auto suppliedField=substituteAll(c,input,toPhysical);
    for(auto& component:suppliedField)component=c.mul(c.mul(chart.clock,c.pow(z,2)),component);
    auto pushedField=multiply(c,jacobian(c,chart.forward,chartNames),chart.field);
    for(auto& component:pushedField)component=c.mul(c.pow(z,2),component);
    const auto physicalProof=compactificationResiduals(c,pushedField,suppliedField);
    const auto inverseProof=compactificationResiduals(c,substituteAll(c,chart.inverse,toPhysical),q);
    const auto forwardProof=compactificationResiduals(c,substituteAll(c,chart.forward,coordinateBindings(chartNames,chart.inverse)),state);
    if(verification(c,physicalProof,true)!="conditional"||verification(c,inverseProof,true)!="conditional"||
       verification(c,forwardProof,true)!="conditional")
        throw Error(4,"Could not verify the directional chart identity and inverse within the exact bound.");

    auto transformed=chart.field;
    transformed.push_back(chart.clock);
    const auto boundary=substituteAll(c,transformed,{{chartNames.front(),c.integer(0)}});
    Json result={{"execution","completed"},{"coverage","complete_for_declared_scope"},
        {"evidence","exact_identity_checked"},{"verification","exact_identity_checked"},
        {"coefficient_domain","Q"},{"representation","directional_polynomial_compactification"},
        {"entries",sources(c,transformed)},{"rows",n+1},{"columns",1},{"time",chartTime},{"physical_time",time},
        {"states",chartNames},{"original_states",stateNames},{"original_rhs",sources(c,input)},
        {"conditions",Json::array({{{"relation","nonnegative"},{"expression",c.source(z)},
                                    {"reason","Regular boundary included in the desingularized extension."}}})},
        {"physical_conditions",constraintSources(c,physicalDomain)},
        {"chart",{{"axis",axisOption},{"direction",direction},{"clock_power",clockPower},
                   {"forward",sources(c,chart.forward)},{"inverse",sources(c,chart.inverse)},
                   {"inverse_domain",Json::array({{{"relation","positive"},{"expression",
                       c.source(c.mul(c.integer(direction),state[axis]))}}})}}},
        {"boundary_rhs",sources(c,boundary)},
        {"cleared_physical_rhs_residuals",sources(c,physicalProof)},
        {"inverse_after_forward_residuals",sources(c,inverseProof)},
        {"forward_after_inverse_residuals",sources(c,forwardProof)},
        {"time_reconstruction",directionalTimeReconstruction(c,request,chart,input,state,stateNames,chartNames,
                                                             modelConditions,axis,direction)}};
    result["states"].push_back(time);
    if(request.contains("overlap_axis")||request.contains("overlap_direction")) {
        const auto targetAxis=request.at("overlap_axis").get<std::size_t>();
        const auto targetDirection=request.at("overlap_direction").get<int>();
        require(targetAxis>=1&&targetAxis<=n&&targetAxis!=axisOption&&(targetDirection==1||targetDirection==-1),
                "Select a distinct one-based overlap axis and direction +1 or -1.");
        result["overlap"]=directionalOverlap(c,chart,
            buildDirectionalChart(c,state,q,polynomials,targetAxis-1,targetDirection,clockPower),
            stateNames,chartNames,q,targetAxis-1,targetDirection);
    }
    const auto displayNames=request.value("names",Names{});
    const auto renderedTime=c.plain(c.variable(chartTime),displayNames);
    const auto radial=c.plain(z,displayNames);
    std::string text, latex="\\begin{aligned}";
    for(std::size_t i=0;i<transformed.size();++i) {
        if(i){text+='\n';latex+="\\\\";}
        const auto variable=c.variable(i==n?time:chartNames[i]);
        text+="d("+c.plain(variable,displayNames)+")/d("+renderedTime+") = "+c.plain(transformed[i],displayNames);
        latex+="\\frac{\\mathrm{d} "+c.latex(variable,displayNames)+"}{\\mathrm{d} "+
               c.latex(c.variable(chartTime),displayNames)+"}&="+c.latex(transformed[i],displayNames);
    }
    text+="\nPhysical chart uses "+radial+" > 0. The regular extension includes "+radial+" = 0.";
    const auto& physicalTime=result.at("time_reconstruction");
    if(physicalTime.at("outcome")=="finite_physical_time")
        text+="\nExact physical travel time on the invariant ray: "+
            c.plain(c.parse(physicalTime.at("elapsed").get<std::string>()),displayNames)+".";
    else if(physicalTime.at("outcome")=="infinite_physical_time")
        text+="\nThe trajectory on this invariant ray reaches infinity only in infinite physical time.";
    result["text"]=std::move(text);
    result["latex"]=latex+"\\end{aligned}";
    return result;
}
