// Desingularize a first-order implicit subsystem when its square velocity
// system loses rank but its acceleration fractions have removable factors.
using ContactIndices=differential_jet_ring::IndexList;

Polynomial contactCoordinate(Ring& ring,std::size_t axis) {
    Monomial powers{};
    powers[axis]=1;
    auto value=ring.zero();
    ring.addTerm(value,powers,1);
    return value;
}

std::optional<Json> stationaryContactAlternative(Ring& source,const differential_jet_ring::Layout& layout,
        const PolynomialList& residuals,const std::vector<Rational>& required,const Rational& anchorTime) {
    for(std::size_t i=0;i<required.size();++i)
        if(i%layout.columns&&required[i]!=0)return {};
    std::vector<std::string> names{layout.jets.front()};
    std::vector<Rational> initial{required.front()};
    if(!layout.time.empty()) {
        names.push_back(layout.time);
        initial.push_back(anchorTime);
    }
    Ring chart(source.context,{{"variables",names}});
    Chart plan{std::move(initial),{RationalFunction{}},{},{},chart.constant(1),1,"automatic_stationary_lift"};
    for(std::size_t state=0;state<layout.states;++state)
        plan.embedding.push_back({required[state*layout.columns],{}});
    auto result=certify(source,chart,layout,residuals,std::move(plan),required);
    if(result.at("outcome")!="verified")return {};
    return result;
}

std::optional<Json> tryImplicitStateContactCore(Ring& source,const differential_jet_ring::Layout& layout,
        const PolynomialList& residuals,const std::vector<Rational>& required,const Rational& anchorTime,
        Ring& contact,const PolynomialList& equations,const ContactIndices& sourceRows,
        const std::vector<Rational>& anchor) {
    const auto n=layout.states;
    const bool clocked=!layout.time.empty();
    const auto nonlinear=[&](std::size_t axis) {
        return axis%2==0&&std::ranges::any_of(equations,[&](const auto& equation) {
            return std::ranges::any_of(equation,[&](const auto& term){return term.first[axis]>1;});
        });
    };
    bool nonlinearState=false;
    for(std::size_t axis=0;axis<2*n&&!nonlinearState;axis+=2)nonlinearState=nonlinear(axis);
    if(!nonlinearState)return {};

    dae_decomposition::Matrix velocityJacobian;
    PolynomialList forcing;
    for(const auto& equation:equations) {
        auto& row=velocityJacobian.emplace_back();
        auto rhs=contact.zero();
        if(clocked)contact.addScaled(rhs,contact.derivative(equation,2*n),{},-1);
        for(std::size_t state=0;state<n;++state) {
            const auto velocity=2*state+1;
            row.push_back(contact.derivative(equation,velocity));
            auto chain=contact.multiply(contact.derivative(equation,velocity-1),contactCoordinate(contact,velocity));
            contact.addScaled(rhs,chain,{},-1);
        }
        forcing.push_back(std::move(rhs));
    }
    const auto pivot=dae_decomposition::determinant(contact,velocityJacobian);
    if(pivot.empty()||exactAt(contact,pivot,anchor)!=0)return {};
    ParameterField ambient{contact};
    Functions fieldRates;
    auto reducedDenominators=Json::array(),accelerations=Json::array();
    bool nonstationary=false;
    for(std::size_t state=0;state<n;++state) {
        auto replaced=velocityJacobian;
        for(std::size_t row=0;row<n;++row)replaced[row][state]=forcing[row];
        const auto numerator=dae_decomposition::determinant(contact,replaced);
        auto acceleration=quotient(contact,ambient,numerator,pivot);
        const auto reduced=ambient.toFraction(acceleration);
        if(exactAt(contact,reduced.denominator,anchor)==0)return {};
        if(contact.multiply(reduced.numerator,pivot)!=contact.multiply(numerator,reduced.denominator))
            throw Error(4,"The implicit contact cancellation failed its exact cross-product identity.");
        const auto value=valueAt(contact,ambient,acceleration,anchor);
        accelerations.push_back(value.str());
        nonstationary=nonstationary||value!=0;
        reducedDenominators.push_back(contact.source(reduced.denominator));
        fieldRates.push_back(asFunction(contact,ambient,contactCoordinate(contact,2*state+1)));
        fieldRates.push_back(std::move(acceleration));
    }
    if(clocked)fieldRates.push_back({1,{}});
    for(const auto& equation:equations)
        if(derive(ambient,asFunction(contact,ambient,equation),fieldRates)!=RationalFunction{})
            throw Error(4,"The desingularized first-order contact field failed exact tangency.");

    std::vector<ContactIndices> partitions;
    ContactIndices working;
    differential_jet_ring::indexCombinations(2*n,n,working,partitions);
    for(const auto& dependent:partitions) {
        // The rational graph search already handles linear state projections.
        // Seek a genuinely nonlinear state in this dependent block.
        if(std::ranges::none_of(dependent,nonlinear))continue;
        ExactRows jacobian;
        for(const auto& equation:equations) {
            auto& row=jacobian.emplace_back();
            for(const auto axis:dependent)row.push_back(exactAt(contact,contact.derivative(equation,axis),anchor));
        }
        if(exactKernel(contact,std::move(jacobian),n).rank!=n)continue;

        ContactIndices order;
        for(std::size_t axis=0;axis<2*n;++axis)
            if(!std::binary_search(dependent.begin(),dependent.end(),axis))order.push_back(axis);
        order.insert(order.end(),dependent.begin(),dependent.end());
        if(clocked)order.push_back(2*n);
        std::vector<std::string> names;
        std::vector<Rational> initial;
        for(const auto axis:order) {
            names.push_back(contact.ids[axis]);
            initial.push_back(anchor[axis]);
        }
        Ring chart(source.context,{{"variables",names},{"order","lex"}});
        ParameterField field{chart};
        const auto transport=[&](const Polynomial& value) {
            return ideal_decomposition::transport(chart,contact,value);
        };
        Chart plan{std::move(initial),{},{},ideal_decomposition::transport(chart,contact,equations),
            chart.constant(1),n,"automatic_implicit_state_graph_with_removable_contact"};
        for(std::size_t axis=0;axis<n;++axis) {
            const auto rate=ambient.toFraction(fieldRates[order[axis]]);
            plan.rates.push_back(quotient(chart,field,transport(rate.numerator),transport(rate.denominator)));
            plan.embedding.push_back(asFunction(chart,field,transport(contactCoordinate(contact,2*axis))));
        }
        auto result=certify(source,chart,layout,residuals,std::move(plan),required);
        if(result.at("outcome")!="verified")continue;
        auto dependentNames=Json::array();
        for(const auto axis:dependent)dependentNames.push_back(contact.ids[axis]);
        result["chart_certificate"]["removable_contact"]={{"source_equation_indices",sourceRows},
            {"original_velocity_determinant",contact.source(pivot)},{"original_velocity_determinant_at_anchor","0"},
            {"ambient_coordinates",contact.ids},{"dependent_coordinates",std::move(dependentNames)},
            {"reduced_acceleration_denominators",reducedDenominators},{"accelerations_at_anchor",accelerations},
            {"exact_acceleration_laws",Json::array()},{"verified_contact_tangency",true}};
        auto& laws=result["chart_certificate"]["removable_contact"]["exact_acceleration_laws"];
        for(std::size_t state=0;state<n;++state)laws.push_back(ambient.source(fieldRates[2*state+1]));
        result["stationary_alternative_verified"]=0;
        if(nonstationary) {
            try {
                if(auto stationary=stationaryContactAlternative(source,layout,residuals,required,anchorTime)) {
                    result["stationary_alternative_verified"]=1;
                    result["chart_certificate"]["stationary_alternative"]=std::move(*stationary);
                }
            } catch(const Error& error) {
                if(error.status!=7)throw;
            }
        }
        return result;
    }
    return {};
}

std::optional<Json> discoverImplicitStateContact(Ring& source,const differential_jet_ring::Layout& layout,
        const PolynomialList& residuals,const std::vector<Rational>& required,const Rational& timeInitial) {
    if(required.size()!=layout.jets.size())return {};
    auto sourceAnchor=required;
    const bool clocked=!layout.time.empty();
    if(clocked)sourceAnchor.push_back(timeInitial);
    for(const auto& equation:residuals)
        if(exactAt(source,equation,sourceAnchor)!=0)return {};
    const differential_jet_ring::JetDerivation jet(layout,source);
    std::vector<std::string> names;
    std::vector<Rational> anchor;
    for(std::size_t state=0;state<layout.states;++state)
        for(std::size_t order=0;order<2;++order) {
            names.push_back(layout.jets[state*layout.columns+order]);
            anchor.push_back(required[state*layout.columns+order]);
        }
    if(clocked) {
        names.push_back(layout.time);
        anchor.push_back(timeInitial);
    }
    Ring contact(source.context,{{"variables",names},{"order","lex"}});
    PolynomialList candidates;
    ContactIndices sourceIndexes;
    for(std::size_t i=0;i<residuals.size();++i) {
        bool firstOrder=!constantPolynomial(residuals[i]);
        for(std::size_t state=0;state<layout.states&&firstOrder;++state)
            firstOrder=jet.order(residuals[i],state)<=1;
        if(firstOrder) {
            candidates.push_back(ideal_decomposition::transport(contact,source,residuals[i]));
            sourceIndexes.push_back(i+1);
        }
    }
    if(candidates.size()<layout.states)return {};

    std::vector<ContactIndices> selections;
    ContactIndices working;
    differential_jet_ring::indexCombinations(candidates.size(),layout.states,working,selections);
    for(std::size_t attempt=0;attempt<std::min(std::size_t(24),selections.size());++attempt) {
        PolynomialList equations;
        ContactIndices rows;
        for(const auto index:selections[attempt]) {
            equations.push_back(candidates[index]);
            rows.push_back(sourceIndexes[index]);
        }
        try {
            if(auto result=tryImplicitStateContactCore(source,layout,residuals,required,timeInitial,
                                                      contact,equations,rows,anchor))
                return result;
        } catch(const Error& error) {
            if(error.status!=7)throw;
        }
    }
    return {};
}
