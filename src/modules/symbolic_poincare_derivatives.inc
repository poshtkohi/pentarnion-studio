bool returnLinearizationProved(const Json& evidence) {
    const auto map=evidence.find("return_map");
    return map!=evidence.end()&&map->at("status")=="proved";
}

Json returnLinearization(ScalarContext& context,const Field& field,const Section& section,
        const Balls& enclosure,const SearchSettings& cfg,std::size_t& attempted,bool firstReturn) {
    const auto n=section.normal.size();
    const auto bits=section.bits;
    const auto initial=section.node(enclosure,0);
    Balls velocity(n),speed(1);
    if(!field.value(initial,velocity))
        return {{"status","unresolved"},{"reason","section_field_unproved"}};
    for(std::size_t i=0;i<n;++i)
        arb_addmul(speed.front().value,section.normal[i].value,velocity[i].value,bits);
    if(!arb_is_nonzero(speed.front().value))
        return {{"status","unresolved"},{"reason","section_transversality_unproved"}};

    Balls periodVariation(n*n);
    for(std::size_t i=0;i<n;++i)arb_one(periodVariation[i*n+i].value);
    for(std::size_t segment=0;segment<cfg.segments;++segment) {
        auto endpoint=section.node(enclosure,segment);
        Balls local(n*n);
        if(!field.flow(endpoint,enclosure.back().value,cfg.segments,cfg.pieces,cfg.order,
                       cfg.maximum,attempted,&local))
            return {{"status","unresolved"},{"reason",attempted==cfg.maximum?
                        "step_budget_exhausted":"variational_flow_unproved"}};
        context.tick(n*n*n);
        if(!nonlinear_flow::composeVariation(periodVariation,local,n,bits))
            return {{"status","unresolved"},{"reason","unbounded_variational_composition"}};
    }

    // Y=D Phi_T E where E embeds the free section coordinates. Enforce
    // n^T(Y+F dT)=0 by solving for each time sensitivity.
    const auto width=n-1;
    Balls timeGradient(width),derivative(width*width);
    for(std::size_t j=0,col=0;j<n;++j) {
        if(j==section.pivot)continue;
        Balls projected(n);
        for(std::size_t i=0;i<n;++i) {
            auto& value=projected[i];
            arb_set(value.value,periodVariation[i*n+j].value);
            arb_addmul(value.value,periodVariation[i*n+section.pivot].value,section.embedding[j].value,bits);
            arb_addmul(timeGradient[col].value,section.normal[i].value,value.value,bits);
        }
        arb_div(timeGradient[col].value,timeGradient[col].value,speed.front().value,bits);
        arb_neg(timeGradient[col].value,timeGradient[col].value);
        if(!nonlinear_flow::bounded(timeGradient[col].value))
            return {{"status","unresolved"},{"reason","unbounded_return_time_derivative"}};
        for(std::size_t i=0,row=0;i<n;++i) {
            if(i==section.pivot)continue;
            auto& value=derivative[row++*width+col];
            arb_set(value.value,projected[i].value);
            arb_addmul(value.value,velocity[i].value,timeGradient[col].value,bits);
            if(!nonlinear_flow::bounded(value.value))
                return {{"status","unresolved"},{"reason","unbounded_section_derivative"}};
        }
        ++col;
    }

    Magnitude maximum,rowSum,entry;
    for(std::size_t i=0;i<width;++i) {
        mag_zero(rowSum.value);
        for(std::size_t j=0;j<width;++j) {
            arb_get_mag(entry.value,derivative[i*width+j].value);
            mag_add(rowSum.value,rowSum.value,entry.value);
        }
        if(mag_cmp(rowSum.value,maximum.value)>0)mag_set(maximum.value,rowSum.value);
    }
    Endpoint normBound;
    arf_set_mag(normBound.value,maximum.value);
    return {{"status","proved"},{"scope",firstReturn?"first_local_return":"local_return_near_certified_time"},
            {"section_transverse_speed",bounds(speed,bits).front()},
            {"state_transition",bounds(periodVariation,bits)},{"return_time_gradient",bounds(timeGradient,bits)},
            {"section_derivative",bounds(derivative,bits)},{"dimension",width},
            {"derivative_infinity_norm_upper",dyadic(normBound)},
            {"strict_contraction",mag_cmp_2exp_si(maximum.value,0)<0}};
}

Json checkedReturnLinearization(ScalarContext& context,const Field& field,const Section& section,
        const Balls& enclosure,const SearchSettings& cfg,std::size_t& attempted,bool firstReturn) {
    try {
        return returnLinearization(context,field,section,enclosure,cfg,attempted,firstReturn);
    } catch(const Error& error) {
        if(error.status!=7)throw;
        return {{"status","unresolved"},{"reason","symbolic_work_limit"}};
    }
}
