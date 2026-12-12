namespace differential_jet_fiber {

struct Measurements {
    std::size_t rows,columns;
    std::vector<Rational> values;
};

Measurements readMeasurements(ScalarContext& context,const Json& request,std::size_t observationCount) {
    const auto rows=request.value("observed_rows",std::size_t{0});
    const auto columns=request.value("observed_columns",std::size_t{0});
    const auto& supplied=request.at("measured");
    if(rows!=observationCount||!columns||columns>4||!supplied.is_array()||supplied.size()!=rows*columns)
        throw Error(1,"Supply one measurement row per observation and derivative columns of order zero through three.");

    ScalarContext exactValues(false,[&](std::size_t cost){context.tick(cost);});
    Ring numbers(exactValues,{{"variables",{"__measurement_unused"}}});
    Measurements result{rows,columns,{}};
    result.values.reserve(supplied.size());
    for(const auto& entry:supplied) {
        const auto value=numbers.polynomial(entry);
        if(!constantPolynomial(value)||exactValues.approximate()||!exactValues.conditions().empty())
            throw Error(1,"Every measured jet entry must be a closed exact rational number.");
        result.values.push_back(constantCoefficient(value));
    }
    return result;
}

Json compute(ScalarContext& context,const Json& request) {
    using namespace differential_elimination;
    const auto states=request.at("variables").get<std::vector<std::string>>();
    const auto parameters=request.value("parameters",std::vector<std::string>{});
    auto coordinates=states;
    coordinates.insert(coordinates.end(),parameters.begin(),parameters.end());
    const auto& entries=request.at("entries");
    if(context.complex()||context.approximate()||states.empty()||coordinates.size()>5||
       !entries.is_array()||entries.size()<=states.size()||entries.size()>states.size()+2)
        throw Error(1,"Use exact real rational dynamics and one or two outputs with up to five states and parameters.");
    const auto count=entries.size()-states.size();
    const auto measurements=readMeasurements(context,request,count);

    Ring base(context,{{"variables",coordinates},{"order","lex"}});
    ParameterField field{base};
    auto excluded=base.constant(1);
    std::vector<RationalFunction> dynamics,outputs;
    for(std::size_t i=0;i<entries.size();++i) {
        const auto fraction=base.fraction(base.graph(entries.at(i)));
        checkJetBudget(fraction.numerator);
        checkJetBudget(fraction.denominator);
        retainNonzero(base,excluded,fraction.denominator);
        auto value=field.fromFraction(canonicalRationalFunction(base,fraction));
        (i<states.size()?dynamics:outputs).push_back(std::move(value));
    }

    auto domain=Json::array();
    const auto conditions=context.conditions();
    for(const auto& condition:conditions) {
        if(condition.relation!="nonzero")
            throw Error(1,"Exact jet fibers support nonzero source guards. Sign or branch restrictions require a different analysis.");
        const auto fraction=base.fraction(expressionGraph(context,condition.expression));
        retainNonzero(base,excluded,fraction.numerator);
        retainNonzero(base,excluded,fraction.denominator);
        domain.push_back({{"relation","nonzero"},{"expression",context.source(condition.expression)}});
    }
    if(context.approximate())throw Error(1,"Jet compatibility requires exact rational model coefficients.");

    std::vector<Polynomial> relations;
    auto jetEntries=Json::array();
    for(std::size_t output=0;output<count;++output) {
        auto value=outputs[output];
        for(std::size_t order=0;order<measurements.columns;++order) {
            auto fraction=field.toFraction(value);
            checkJetBudget(fraction.numerator);
            checkJetBudget(fraction.denominator);
            retainNonzero(base,excluded,fraction.denominator);
            jetEntries.push_back(field.source(value));
            const auto& observed=measurements.values[output*measurements.columns+order];
            base.addScaled(fraction.numerator,fraction.denominator,{},-observed);
            checkJetBudget(fraction.numerator);
            relations.push_back(std::move(fraction.numerator));
            if(order+1==measurements.columns)break;
            RationalFunction next;
            for(std::size_t state=0;state<states.size();++state)
                next=field.add(next,field.multiply(metric_geometry::derivative(field,value,state),dynamics[state]));
            value=std::move(next);
        }
    }

    auto extendedCoordinates=coordinates;
    const bool localized=excluded!=base.constant(1);
    if(localized) {
        std::string auxiliary="__observed_jet_inverse";
        while(std::find(coordinates.begin(),coordinates.end(),auxiliary)!=coordinates.end())auxiliary+='_';
        extendedCoordinates.insert(extendedCoordinates.begin(),std::move(auxiliary));
    }
    Ring target(context,{{"variables",extendedCoordinates},{"order","lex"}});
    std::vector<Polynomial> generators;
    for(const auto& relation:relations)
        generators.push_back(liftPolynomial(target,relation,localized?1:0,coordinates.size()));
    if(localized)generators.push_back(localizationEquation(target,excluded,coordinates.size()));

    std::vector<Polynomial> radical;
    auto report=zero_dimensional_radical::analyze(target,generators,{},&radical);
    const auto idealOutcome=report.at("outcome").get<std::string>();
    report["ideal_outcome"]=idealOutcome;
    report["representation"]="exact_measured_differential_jet_fiber";
    report["states"]=states;
    report["parameters"]=parameters;
    report["variables"]=coordinates;
    report["domain_conditions"]=std::move(domain);
    report["conditions"]=Json::array();
    report["localization_guard"]=base.source(excluded);
    report["jet_formulas"]={{"entries",std::move(jetEntries)},{"rows",measurements.rows},{"columns",measurements.columns}};
    report["measured_relations"]=base.sources(relations);
    // The extended ideal has exactly one inverse coordinate over every
    // compatible point. Projections of a finite affine set are closed.
    if(idealOutcome=="radical_certified"||idealOutcome=="unit_ideal") {
        std::vector<Polynomial> projected;
        for(const auto& generator:radical)
            if((!localized||!usesCoordinate(generator,0))&&
               std::find(projected.begin(),projected.end(),generator)==projected.end())
                projected.push_back(generator);
        if(projected.empty())throw Error(4,"Finite jet localization did not produce a projected basis.");
        report["entries"]=target.sources(projected);
        report["rows"]=projected.size();
        report["columns"]=1;
        report["verification"]="exact_measured_jet_fiber_checked";
        report["evidence"]="exact_measured_jet_fiber_checked";
        const auto realCount=report.at("distinct_real_points").get<std::size_t>();
        report["outcome"]=realCount==0?"no_real_compatible_point":
            realCount==1?"unique_real_finite_jet":"multiple_real_finite_jet";
        report["text"]="Compatibility of initial states and constant parameters with the supplied finite observation data was checked exactly.";
    } else {
        report["outcome"]=idealOutcome=="positive_dimensional"?
            "positive_dimensional_complex_fiber":"finite_jet_fiber_limit";
        report["text"]=idealOutcome=="positive_dimensional"?
            "The algebraic complex jet fiber has positive dimension. Real compatibility remains unresolved.":
            "The finite jet fiber exceeded its trace computation cap. Real compatibility remains unresolved.";
    }
    return report;
}

} // namespace differential_jet_fiber
