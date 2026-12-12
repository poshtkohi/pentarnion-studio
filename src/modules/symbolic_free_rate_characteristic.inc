// Included within coupled_differential_characteristic.
struct FreeRateProof {
    Json decomposition, identity, jets, controls, drift, fields;
};

struct FreeRateProjection {
    Equations constraints;
    Json certificate;
};

FreeRateProjection projectFreeRateCompatibility(Ring& chart,Ring& extended,
        const Equations& constraints,const Equations& numerators,const Polynomial& determinant,Texts& text) {
    auto names=std::vector<std::string>(extended.ids.begin()+static_cast<std::ptrdiff_t>(chart.ids.size()),
                                        extended.ids.end());
    const bool localized=!constantPolynomial(determinant);
    if(localized)
        names.insert(names.begin(),dae_decomposition::uniqueCoordinate(extended.ids,"penta_contact_inverse"));
    const auto eliminated=names.size();
    names.insert(names.end(),chart.ids.begin(),chart.ids.end());
    Ring projection(chart.context,{{"variables",names},{"order","lex"}});
    const auto retained=transport(projection,chart,constraints);
    Equations generators=retained;
    if(localized) {
        const auto pivot=transport(projection,chart,determinant);
        auto inverse=projection.multiply(coordinate(projection,0),pivot);
        projection.addScaled(inverse,projection.constant(1),{},-1);
        differential_jet_ring::exactMonicInsert(projection,generators,inverse);
    }

    for(const auto& numerator:numerators) {
        if(generators.size()>=differential_jet_ring::maxProlongedGenerators)break;
        differential_jet_ring::exactMonicInsert(projection,generators,transport(projection,extended,numerator));
    }

    const auto basis=dae_decomposition::reducedJetBasis(projection,generators);
    FreeRateProjection result;
    auto proofs=Json::array();
    for(std::size_t i=0;i<basis.generators.size();++i) {
        const auto& equation=basis.generators[i];
        bool usesEliminated=false;
        for(std::size_t axis=0;axis<eliminated&&!usesEliminated;++axis)
            usesEliminated=differential_elimination::usesCoordinate(equation,axis);
        if(usesEliminated)continue;
        auto projected=transport(chart,projection,equation);
        if(projection.divide(equation,retained).remainder.empty())continue;
        verifyCombination(projection,equation,projection.zero(),generators,basis.certificates[i]);
        result.constraints.push_back(std::move(projected));
        proofs.push_back({{"equation",text.encode(projection,equation)},
                          {"membership",text.list(projection,basis.certificates[i])}});
    }
    if(!result.constraints.empty())
        result.certificate={{"variables",names},{"eliminated_count",eliminated},
            {"generators",text.list(projection,generators)},{"projected_constraints",std::move(proofs)}};
    return result;
}

std::optional<FreeRateProof> proveFreeRates(Ring& chart,const Layout& layout,const IndexList& profile,
                                          const IndexList& leaders,const Equations& constraints,
                                          const dae_decomposition::Matrix& jacobian,const Polynomial& determinant,
                                          const IndexList& rows,const IndexList& pivots,const Equations& sources,
                                          unsigned closureLimit,FreeRateProjection* projection,Texts& text) {
    const auto clocked=!layout.time.empty();
    const auto dimension=chart.ids.size()-clocked;
    IndexList free;
    for(std::size_t state=0;state<leaders.size();++state)
        if(!std::binary_search(pivots.begin(),pivots.end(),state))free.push_back(state);
    const auto minimum=*std::ranges::min_element(profile);
    const auto controlOrders=std::max(std::size_t(1),layout.columns-minimum-1);
    auto names=chart.ids;
    auto reserved=layout.jets;
    if(clocked)reserved.push_back(layout.time);
    auto controls=Json::array();
    for(const auto state:free) {
        auto group=Json::array();
        for(std::size_t k=0;k<controlOrders;++k) {
            auto name=dae_decomposition::uniqueCoordinate(reserved,"penta_rate_"+std::to_string(state+1)+"_"+std::to_string(k));
            reserved.push_back(name);
            names.push_back(name);
            group.push_back(std::move(name));
        }
        controls.push_back({{"state",state+1},{"symbols",std::move(group)}});
    }
    const auto offset=constantPolynomial(determinant)?0u:1u;
    if(names.size()+offset>maxVariables)return {};

    ParameterField field{chart};
    const auto asFunction=[&](const Polynomial& p){return dae_analytic_lift::asFunction(chart,field,p);};
    std::vector<RationalFunction> drift(dimension);
    std::vector<std::vector<RationalFunction>> fields(free.size(),std::vector<RationalFunction>(dimension));
    for(std::size_t i=0;i<dimension;++i)
        if(!std::binary_search(leaders.begin(),leaders.end(),i))drift[i]=asFunction(coordinate(chart,i+1));
    for(std::size_t input=0;input<free.size();++input)fields[input][leaders[free[input]]]={1,{}};
    for(std::size_t column=0;column<pivots.size();++column) {
        for(std::size_t input=0;input<=free.size();++input) {
            auto replaced=jacobian;
            for(std::size_t row=0;row<pivots.size();++row) {
                const auto& constraint=constraints[rows[row]];
                auto forcing=chart.zero();
                if(input==0) {
                    if(clocked)chart.addScaled(forcing,chart.derivative(constraint,dimension),{},-1);
                    for(std::size_t i=0;i<dimension;++i)
                        if(!std::binary_search(leaders.begin(),leaders.end(),i))
                            chart.addScaled(forcing,chart.multiply(chart.derivative(constraint,i),coordinate(chart,i+1)),{},-1);
                } else chart.addScaled(forcing,chart.derivative(constraint,leaders[free[input-1]]),{},-1);
                replaced[row][column]=std::move(forcing);
            }
            auto rate=dae_analytic_lift::quotient(chart,field,dae_decomposition::determinant(chart,replaced),determinant);
            (input==0?drift:fields[input-1])[leaders[pivots[column]]]=std::move(rate);
        }
    }

    Ring extended(chart.context,{{"variables",names},{"order","lex"}});
    ParameterField formal{extended};
    const auto lift=[&](const RationalFunction& value) {
        const auto fraction=field.toFraction(value);
        return formal.fromFraction({transport(extended,chart,fraction.numerator),
                                    transport(extended,chart,fraction.denominator)});
    };
    const auto indeterminate=[&](std::size_t i) {
        return dae_analytic_lift::asFunction(extended,formal,coordinate(extended,i));
    };
    std::vector<RationalFunction> rates;
    for(std::size_t i=0;i<dimension;++i) {
        auto formula=lift(drift[i]);
        for(std::size_t j=0;j<free.size();++j)
            formula=formal.add(formula,formal.multiply(lift(fields[j][i]),indeterminate(chart.ids.size()+j*controlOrders)));
        rates.push_back(std::move(formula));
    }
    if(clocked)rates.push_back({1,{}});
    for(std::size_t j=0;j<free.size();++j)
        for(std::size_t k=0;k<controlOrders;++k)
            rates.push_back(k+1<controlOrders?indeterminate(chart.ids.size()+j*controlOrders+k+1):RationalFunction{});
    Equations numerators;
    for(const auto& equation:constraints) {
        const auto function=dae_analytic_lift::asFunction(extended,formal,transport(extended,chart,equation));
        numerators.push_back(formal.toFraction(dae_analytic_lift::derive(formal,function,rates)).numerator);
    }
    std::vector<RationalFunction> jets;
    std::size_t start=0;
    for(std::size_t i=0;i<layout.states;++i) {
        for(std::size_t order=0;order<=profile[i];++order)jets.push_back(indeterminate(start+order));
        start+=profile[i]+1;
        auto next=rates[leaders[i]];
        for(std::size_t order=profile[i]+1;order<layout.columns;++order) {
            jets.push_back(next);
            if(order+1<layout.columns) {
                const auto part=formal.toFraction(next);
                for(std::size_t input=0;input<free.size();++input) {
                    const auto last=chart.ids.size()+(input+1)*controlOrders-1;
                    if(differential_elimination::usesCoordinate(part.numerator,last)||
                       differential_elimination::usesCoordinate(part.denominator,last))
                        throw Error(4,"The free-rate jet recurrence attempted to differentiate its highest control jet.");
                }
                next=dae_analytic_lift::derive(formal,next,rates);
            }
        }
    }
    if(clocked)jets.push_back(indeterminate(dimension));
    for(const auto& equation:sources)
        numerators.push_back(formal.toFraction(dae_analytic_lift::substitute(formal,equation,jets)).numerator);

    // The only divisions used to form the rates are by the chart pivot. Its
    // nonzero condition must suffice on the whole control-jet polynomial ring.
    const auto guard=transport(extended,chart,determinant);
    const auto extendedConstraints=transport(extended,chart,constraints);
    auto proof=dae_analytic_lift::residualProof(extended,extendedConstraints,guard,numerators);
    if(!proof) {
        if(projection) {
            for(const auto row:rows)
                if(!numerators[row].empty())
                    throw Error(4,"The selected contact equations failed the free-rate pivot identity.");
            *projection=projectFreeRateCompatibility(chart,extended,constraints,numerators,determinant,text);
        }
        return {};
    }

    auto driftSource=Json::array(), controlFields=Json::array(), formulas=Json::array();
    for(const auto& rate:drift)driftSource.push_back(field.source(rate));
    for(const auto& column:fields) {
        auto components=Json::array();
        for(const auto& rate:column)components.push_back(field.source(rate));
        controlFields.push_back(std::move(components));
    }
    for(const auto& jet:jets)formulas.push_back(formal.source(jet));
    // Render control-jet formulas in a separate context from the autonomous
    // decomposition. Only the drift and affine control columns belong there.
    ScalarContext splitContext(false,[&](std::size_t work){chart.context.tick(work);});
    Json request{{"variables",std::vector<std::string>(chart.ids.begin(),chart.ids.begin()+static_cast<std::ptrdiff_t>(dimension))},
        {"entries",driftSource},{"control_fields",controlFields},{"nonzero",{chart.source(determinant)}},
        {"constraints",constraints.empty()?Json::array({"0"}):Json(chart.sources(constraints))},{"max_closure",closureLimit}};
    if(clocked)request["time"]=layout.time;
    return FreeRateProof{differential_decomposition::compute(splitContext,request),std::move(*proof),
        std::move(formulas),std::move(controls),std::move(driftSource),std::move(controlFields)};
}
