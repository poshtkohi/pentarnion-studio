// The unconstrained variational proof over the existing exact rational field.
Json rationalVariationalJets(Ring& ring,const Json& request,std::size_t rows,std::size_t columns,bool hasTime) {
#ifndef PENTA_HAVE_FLINT
    throw Error(1,"Rational variational jets require the optional native FLINT backend.");
#endif
    if(ring.context.complex()||ring.context.approximate()||request.contains("constraints")||
       request.contains("constraint_anchor")||request.contains("generator")||request.contains("boundary"))
        throw Error(1,"Rational variational jets require exact real unconstrained actions without a Noether generator.");
    const auto order=(columns-1)/2,jetCount=rows*columns;
    const auto checkOrder=[&](const Polynomial& polynomial) {
        for(const auto& [powers,coefficient]:polynomial) {
            (void)coefficient;
            for(std::size_t row=0;row<rows;++row)
                for(std::size_t jet=order+1;jet<columns;++jet)
                    if(powers[row*columns+jet])
                        throw Error(1,"The rational action or its domain uses a jet above its declared order.");
        }
    };

    std::vector<Polynomial> guards;
    const auto addGuard=[&](const Polynomial& value) {
        if(value.empty())throw Error(2,"The rational action has an identically zero denominator or domain guard.");
        if(constantPolynomial(value))return;
        auto guard=ring.monic(value);
        if(std::ranges::find(guards,guard)==guards.end())guards.push_back(std::move(guard));
    };
    const auto original=ring.fraction(ring.graph(request.at("entries").front()));
    checkOrder(original.numerator);
    checkOrder(original.denominator);
    addGuard(original.denominator);
    if(ring.context.approximate())throw Error(1,"A rational action must have exact rational coefficients.");
    for(const auto& condition:ring.context.conditions()) {
        if(condition.relation!="nonzero")
            throw Error(1,"Rational variational jets support exact nonzero rational domain conditions.");
        const auto fraction=ring.fraction(expressionGraph(ring.context,condition.expression));
        checkOrder(fraction.numerator);
        checkOrder(fraction.denominator);
        addGuard(fraction.numerator);
        addGuard(fraction.denominator);
    }

    ParameterField field{ring};
    const auto lagrangian=field.fromFraction(canonicalRationalFunction(ring,original));
    const auto partial=[&](const RationalFunction& value,std::size_t axis) {
        return metric_geometry::derivative(field,value,axis);
    };
    std::vector<RationalFunction> coordinates;
    for(std::size_t axis=0;axis<jetCount;++axis) {
        Monomial power{};
        power[axis]=1;
        auto polynomial=ring.zero();
        ring.addTerm(polynomial,power,1);
        coordinates.push_back(field.fromFraction({std::move(polynomial),ring.constant(1)}));
    }
    const auto derivative=[&](const RationalFunction& value) {
        auto sum=hasTime?partial(value,jetCount):RationalFunction{};
        for(std::size_t row=0;row<rows;++row) {
            const auto first=row*columns;
            for(std::size_t jet=0;jet+1<columns;++jet)
                sum=field.add(sum,field.multiply(partial(value,first+jet),coordinates[first+jet+1]));
            if(partial(value,first+columns-1)!=RationalFunction{})
                throw Error(4,"Total differentiation exceeded the rational variational jet layout.");
        }
        return sum;
    };

    std::vector<RationalFunction> equations,momenta(rows*order),hessian;
    auto energy=field.negate(lagrangian);
    for(std::size_t row=0;row<rows;++row) {
        const auto base=row*columns;
        const auto momentum=row*order;
        auto highest=partial(lagrangian,base+order);
        momenta[momentum+order-1]=highest;
        for(std::size_t j=order-1;j>0;--j)
            momenta[momentum+j-1]=field.add(partial(lagrangian,base+j),field.negate(derivative(momenta[momentum+j])));
        auto euler=field.add(partial(lagrangian,base),field.negate(derivative(momenta[momentum])));
        RationalFunction alternating;
        for(std::size_t j=0;j<=order;++j) {
            auto term=partial(lagrangian,base+j);
            for(std::size_t k=0;k<j;++k)term=derivative(term);
            alternating=field.add(alternating,j%2?field.negate(term):term);
        }
        if(euler!=alternating)
            throw Error(4,"The rational Euler–Lagrange and boundary-momentum proofs disagree.");
        equations.push_back(std::move(euler));
        for(std::size_t j=0;j<order;++j)
            energy=field.add(energy,field.multiply(momenta[momentum+j],coordinates[base+j+1]));
        for(std::size_t col=0;col<rows;++col)hessian.push_back(partial(highest,col*columns+order));
    }
    const auto timePartial=hasTime?partial(lagrangian,jetCount):RationalFunction{};
    auto balance=field.add(derivative(energy),timePartial);
    for(std::size_t row=0;row<rows;++row)
        balance=field.add(balance,field.multiply(equations[row],coordinates[row*columns+1]));
    if(balance!=RationalFunction{})
        throw Error(4,"The rational variational energy identity failed exact verification.");

    const auto source=[&](const RationalFunction& value) {
        addGuard(field.toFraction(value).denominator);
        return field.source(value);
    };
    const auto matrix=[&](const std::vector<RationalFunction>& values,std::size_t width) {
        Json data={{"rows",values.size()/width},{"columns",width},{"entries",Json::array()}};
        for(const auto& value:values)data["entries"].push_back(source(value));
        return data;
    };
    auto report=result(ring,{},"exact_variational_identity_verified","rational_formal_variation");
    report.update(matrix(equations,1));
    report["rational_action"]=1;
    report["derivative_order"]=order;
    report["coordinate_count"]=rows;
    report["time_translation_invariant"]=timePartial==RationalFunction{}?1:0;
    report["lagrangian_denominator"]=ring.source(field.toFraction(lagrangian).denominator);
    report["energy"]=source(energy);
    report["explicit_time_derivative"]=source(timePartial);
    report["energy_identity_residual"]="0";
    report["matrices"]={{"momenta",matrix(momenta,order)},{"highest_derivative_hessian",matrix(hessian,rows)}};
    report["matrices"]["denominator_guards"]=result(ring,guards,"exact_variational_identity_verified");
    report["conditions"]=Json::array();
    for(const auto& guard:guards)report["conditions"].push_back({{"relation","nonzero"},{"expression",ring.source(guard)}});
    return report;
}
