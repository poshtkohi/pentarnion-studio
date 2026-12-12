// Pilot numerics propose an exact dyadic box only. They are never a
// premise of any interval root, containment, least-period or exclusion claim.
struct OrbitWindowProposal {
    Box region;
    ExactInterval period;
    Cut cut;
    ApproximateOrbit guess;
    Rational nominalReturn;
    std::size_t completedSteps;
};

struct OrbitWindowPlan {
    std::optional<OrbitWindowProposal> region;
    std::string_view status;
};

Rational pilotDyadic(double value) {
    if(!std::isfinite(value))throw Error(7,"The pilot window is outside the finite range.");
    Endpoint endpoint;
    arf_set_d(endpoint.value,value);
    Rational exact;
    arf_get_fmpq(exact.value,endpoint.value);
    return exact;
}

OrbitWindowPlan proposeOrbitWindow(ScalarContext& context,const Json& request) {
    const auto variables=request.at("variables").get<std::vector<std::string>>();
    const auto n=variables.size();
    const auto& entries=request.at("entries");
    const auto& seed=request.at("seed");
    const auto pilotSteps=request.value("pilot_steps",std::size_t{256});
    const auto bits=request.value("bits",std::size_t{128});
    auto identifiers=variables;
    std::sort(identifiers.begin(),identifiers.end());
    if(context.complex()||context.approximate()||n<2||n>maxSpatialStates||!entries.is_array()||entries.size()!=n||
       !seed.is_array()||seed.size()!=n||pilotSteps<64||pilotSteps>1024||bits<64||bits>512||
       std::adjacent_find(identifiers.begin(),identifiers.end())!=identifiers.end())
        throw Error(1,"Use two to six real states, an exact seed column and 64 to 1024 pilot steps.");
    ScalarContext pilot(false,[&](std::size_t cost){context.tick(cost);});
    Rational horizon;
    readRational(pilot,request.at("horizon"),horizon.value);
    const auto precision=static_cast<slong>(bits);
    const auto elapsed=approximateRational(horizon,precision);
    if(fmpq_sgn(horizon.value)<=0||!(elapsed>0)||!std::isfinite(elapsed))
        throw Error(1,"The pilot horizon needs a positive exact value in finite binary64 range.");

    std::vector<Rational> exactSeed(n);
    Balls state(n),slopes(n);
    ApproximateOrbit point{},previous{},lower{},upper{},guess{};
    for(std::size_t i=0;i<n;++i) {
        readRational(pilot,seed.at(i),exactSeed[i].value);
        point[i]=approximateRational(exactSeed[i],precision);
        if(!std::isfinite(point[i]))throw Error(1,"The numerical pilot seed must be finite.");
        arb_set_d(state[i].value,point[i]);
        lower[i]=upper[i]=point[i];
    }
    if(!pilot.conditions().empty()||pilot.approximate())
        throw Error(1,"Use unconditional exact rational pilot inputs.");
    const Field field(pilot,entries,variables,precision);
    if(!field.value(state,slopes))return {{},"pilot_field_undefined"};
    std::size_t axis=0;
    double best=0.,direction=0.;
    for(std::size_t i=0;i<n;++i) {
        const double slope=arf_get_d(arb_midref(slopes[i].value),ARF_RND_NEAR);
        if(std::isfinite(slope)&&std::abs(slope)>best) {
            best=std::abs(slope);
            direction=slope>0?1.:-1.;
            axis=i;
        }
    }
    if(best==0.)return {{},"pilot_no_transverse_start"};
    const auto plane=point[axis];
    const auto step=elapsed/static_cast<double>(pilotSteps);
    bool crossedBack=false;
    for(std::size_t slab=0;slab<pilotSteps;++slab) {
        previous=point;
        if(!field.guess(state,step,1))return {{},"pilot_flow_unresolved"};
        for(std::size_t i=0;i<n;++i) {
            point[i]=arf_get_d(arb_midref(state[i].value),ARF_RND_NEAR);
            lower[i]=std::min(lower[i],point[i]);
            upper[i]=std::max(upper[i],point[i]);
        }
        const auto before=direction*(previous[axis]-plane),after=direction*(point[axis]-plane);
        if(after<0.)crossedBack=true;
        if(!crossedBack||!(before<0.&&after>=0.))continue;
        const auto fraction=-before/(after-before);
        const auto period=(static_cast<double>(slab)+fraction)*step;
        if(!(period>0.)||!std::isfinite(period))return {{},"pilot_period_out_of_range"};
        for(std::size_t i=0,j=0;i<n;++i)
            if(i!=axis)guess[j++]=std::lerp(previous[i],point[i],fraction);
        guess[n-1]=period;
        Box region;
        region.reserve(n);
        for(std::size_t i=0;i<n;++i) {
            const auto padding=std::max((upper[i]-lower[i])/8.,std::max(1.,std::abs(point[i]))/32.);
            const auto lo=lower[i]-padding,hi=upper[i]+padding;
            if(!std::isfinite(lo)||!std::isfinite(hi)||lo>=hi)
                return {{},"pilot_region_out_of_range"};
            region.push_back({pilotDyadic(lo),pilotDyadic(hi)});
        }
        const auto periodLower=period*.75,periodUpper=period*1.25;
        if(!(periodLower>0.)||!std::isfinite(periodUpper)||periodLower>=periodUpper)
            return {{},"pilot_period_out_of_range"};
        ExactInterval window{pilotDyadic(periodLower),pilotDyadic(periodUpper)};
        return {OrbitWindowProposal{std::move(region),std::move(window),Cut{axis,exactSeed[axis]},
                                    guess,pilotDyadic(period),slab+1},"window_proposed"};
    }
    return {{},"pilot_no_same_direction_return"};
}
