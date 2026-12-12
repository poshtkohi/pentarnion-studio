Rational exactClosedCoefficient(Ring& ring,const Json& expression) {
    const auto parsed=ring.fromGraph(ring.graph(expression));
    if(parsed.empty())return 0;
    if(parsed.size()!=1||parsed.begin()->first!=Monomial{})
        throw Error(1,"Nondimensionalization scales and initial data must be exact closed rationals.");
    return parsed.begin()->second;
}

Polynomial rescalePolynomial(Ring& ring,const Polynomial& input,const std::vector<Rational>& scales,
                             const Rational& outputScale) {
    auto result=ring.zero();
    for(const auto& [term,coefficient]:input) {
        Rational value=coefficient*outputScale;
        for(std::size_t i=0;i<scales.size();++i) {
            for(unsigned power=0;power<term[i];++power) {
                ring.context.tick();
                value*=scales[i];
                checkCoefficient(value);
            }
        }
        ring.addTerm(result,term,value);
    }
    return result;
}

Json nondimensionalOde(Ring& ring,const Json& request) {
    const auto n=ring.ids.size();
    if(ring.context.complex()||ring.context.approximate()||n>5)
        throw Error(1,"Nondimensionalization accepts exact real polynomial fields with up to five states.");
    if(!request.contains("state_scales")||!request.contains("time_scale"))
        throw Error(1,"State and time scales are required for nondimensionalization.");
    const auto& stateOptions=request.at("state_scales");
    const auto& timeOptions=request.at("time_scale");
    if(!stateOptions.is_array()||stateOptions.size()!=n||!timeOptions.is_array()||timeOptions.size()!=1)
        throw Error(1,"Supply one exact positive scale per state and one exact positive time scale.");
    const auto field=ring.polynomials(request.at("entries"),5);
    if(field.size()!=n)throw Error(1,"Supply one field formula per declared state.");
    const auto tau=exactClosedCoefficient(ring,timeOptions.at(0));
    if(tau<=0)throw Error(1,"The time scale must be strictly positive.");

    std::vector<Rational> scales,invScales;
    std::vector<Polynomial> scaleEntries;
    for(const auto& input:stateOptions) {
        const Rational scale=exactClosedCoefficient(ring,input);
        if(scale<=0)throw Error(1,"Every state scale must be strictly positive.");
        scales.push_back(scale);
        invScales.push_back(1/scale);
        scaleEntries.push_back(ring.constant(scale));
    }
    std::vector<Polynomial> transformed;
    for(std::size_t i=0;i<n;++i) {
        auto equation=rescalePolynomial(ring,field[i],scales,tau*invScales[i]);
        if(rescalePolynomial(ring,equation,invScales,scales[i]/tau)!=field[i])
            throw Error(4,"Inverse transformation failed verification for a nondimensional equation.");
        transformed.push_back(std::move(equation));
    }
    const auto matrix=[&](const std::vector<Polynomial>& column) {
        return Json{{"entries",ring.sources(column)},{"rows",column.size()},{"columns",1}};
    };
    auto report=result(ring,transformed,"algebraic_certificate_verified");
    report["evidence"]="exact_inverse_checked";
    report["time_scale"]=ring.source(ring.constant(tau));
    report["state_scales"]=matrix(scaleEntries);
    report["transform"]="physical_state[i]=state_scales[i]*value_state[i], physical_time=time_scale*value_time";
    Substitutions initialPoint;
    if(request.contains("initial_state")) {
        const auto& supplied=request.at("initial_state");
        if(!supplied.is_array()||supplied.size()!=n)
            throw Error(1,"Supply one exact initial coordinate per state.");
        std::vector<Polynomial> initial;
        for(std::size_t i=0;i<n;++i) {
            const auto physical=exactClosedCoefficient(ring,supplied.at(i));
            const Rational scaled=physical*invScales[i];
            if(scaled*scales[i]!=physical)throw Error(4,"Initial-state inverse check failed.");
            initial.push_back(ring.constant(scaled));
            initialPoint.emplace(ring.ids[i],ring.expression(ring.constant(physical)));
        }
        report["initial_state"]=matrix(initial);
    }
    const bool boundaryRequested=request.contains("boundary_left")||request.contains("boundary_right")||
        request.contains("boundary_residuals")||request.contains("boundary_clock")||request.contains("boundary_times");
    if(boundaryRequested){
        if(!request.contains("boundary_left")||!request.contains("boundary_right")||!request.contains("boundary_residuals"))
            throw Error(1,"Supply both endpoint-state columns and an exact boundary residual column.");
        auto variables=request.at("boundary_left").get<std::vector<std::string>>();
        const auto right=request.at("boundary_right").get<std::vector<std::string>>();
        if(variables.size()!=n||right.size()!=n)
            throw Error(1,"Each boundary endpoint needs one distinct variable per state.");
        variables.insert(variables.end(),right.begin(),right.end());
        auto boundaryScales=scales;
        boundaryScales.insert(boundaryScales.end(),scales.begin(),scales.end());
        auto boundaryInverses=invScales;
        boundaryInverses.insert(boundaryInverses.end(),invScales.begin(),invScales.end());
        if(const auto clock=request.find("boundary_clock");clock!=request.end()){
            const auto times=clock->get<std::vector<std::string>>();
            if(times.size()!=2)throw Error(1,"The boundary clock needs the initial and final time symbols.");
            variables.insert(variables.end(),times.begin(),times.end());
            boundaryScales.insert(boundaryScales.end(),2,tau);
            boundaryInverses.insert(boundaryInverses.end(),2,Rational(1)/tau);
        }
        if(variables.size()>maxVariables)
            throw Error(1,"Exact boundary scaling supports up to eight independent endpoint variables.");
        Ring boundaryRing(ring.context,{{"variables",variables}});
        const auto conditionCount=ring.context.conditions().size();
        const auto original=boundaryRing.polynomials(request.at("boundary_residuals"),16);
        if(original.empty())throw Error(1,"Supply at least one boundary residual to set equal to zero.");
        std::vector<Polynomial> residuals;
        for(const auto& residual:original){
            auto scaled=rescalePolynomial(boundaryRing,residual,boundaryScales,1);
            if(rescalePolynomial(boundaryRing,scaled,boundaryInverses,1)!=residual)
                throw Error(4,"The inverse of a nondimensional boundary residual failed verification.");
            residuals.push_back(std::move(scaled));
        }
        if(ring.context.conditions().size()!=conditionCount)
            throw Error(1,"Boundary residuals must be unconditional polynomials.");
        report["boundary_residuals"]={{"entries",boundaryRing.sources(residuals)},{"rows",residuals.size()},{"columns",1}};
        if(const auto times=request.find("boundary_times");times!=request.end()){
            if(!times->is_array()||times->size()!=2)
                throw Error(1,"Supply exactly the initial and final physical boundary times.");
            const auto initial=exactClosedCoefficient(ring,times->at(0)),final=exactClosedCoefficient(ring,times->at(1));
            if(ring.context.conditions().size()!=conditionCount||initial>=final)
                throw Error(1,"Physical boundary times must be unconditional exact rationals in increasing order.");
            std::vector<Polynomial> scaledTimes;
            for(const auto& physical:{initial,final}){
                const Rational scaled=physical/tau;
                if(scaled*tau!=physical)throw Error(4,"The inverse of a boundary time scale failed verification.");
                scaledTimes.push_back(ring.constant(scaled));
            }
            report["boundary_times"]=matrix(scaledTimes);
        }
        report["boundary_evidence"]="exact_endpoint_inverse_checked";
    }
    if(request.contains("observations")) {
        const auto original=ring.polynomials(request.at("observations"),16);
        std::vector<Polynomial> observations;
        for(const auto& observation:original) {
            auto scaled=rescalePolynomial(ring,observation,scales,1);
            if(rescalePolynomial(ring,scaled,invScales,1)!=observation)
                throw Error(4,"Observation inverse scale check failed.");
            observations.push_back(std::move(scaled));
        }
        report["observations"]=matrix(observations);
    }
    const auto physicalConditions=ring.context.conditions();
    Substitutions physicalState;
    for(std::size_t i=0;i<n;++i)
        physicalState.emplace(ring.ids[i],ring.context.mul(ring.expression(ring.constant(scales[i])),
                                                          ring.context.variable(ring.ids[i])));
    ring.context.clearConditions();
    std::string initialStatus=initialPoint.empty()?"not_supplied":"satisfies_conditions";
    report["physical_conditions"]=Json::array();
    for(const auto& guard:physicalConditions) {
        if(!initialPoint.empty()&&initialStatus!="excluded") {
            try {
                const auto evaluation=ring.context.substitute(guard.expression,initialPoint);
                const auto relation=guard.relation=="nonzero"?"ne":guard.relation=="nonnegative"?"ge":"gt";
                const auto valid=ring.context.symbols(evaluation).empty()?
                    ring.context.compareRealToZero(evaluation,relation):std::optional<bool>{};
                if(!valid)initialStatus="unresolved";
                else if(!*valid)initialStatus="excluded";
            } catch(const Error& failure) {
                if(failure.status!=2)throw;
                initialStatus="excluded";
            }
        }
        report["physical_conditions"].push_back({{"relation",guard.relation},
                                                  {"expression",ring.context.source(guard.expression)}});
        ring.context.condition(guard.relation,ring.context.substitute(guard.expression,physicalState));
    }
    report["initial_domain_status"]=initialStatus;
    report["text"]="Exact nondimensional autonomous field with verified inverse scaling.";
    return report;
}
