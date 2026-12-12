// Build a contact chart whose highest active derivatives are implicit
// analytic functions of lower jets and, when present, selected free rates.
std::optional<Json> discoverImplicitRateChart(Ring& source,const differential_jet_ring::Layout& layout,
        const PolynomialList& residuals,const std::vector<Rational>& required,const Rational& timeInitial,
        const PolynomialList* selectedEquations=nullptr) {
    using differential_jet_ring::IndexList;
    const bool clocked=!layout.time.empty();
    auto sourcePoint=required;
    if(clocked)sourcePoint.push_back(timeInitial);
    const auto& equations=selectedEquations?*selectedEquations:residuals;
    const auto orders=highestRateOrders(source,layout,equations);
    const auto jacobian=rateJacobianAt(source,layout,equations,orders,sourcePoint);
    const auto rank=exactKernel(source,jacobian,layout.states).rank;
    if(!rank)return {};

    std::vector<IndexList> rowChoices,columnChoices;
    IndexList working;
    differential_jet_ring::indexCombinations(equations.size(),rank,working,rowChoices);
    differential_jet_ring::indexCombinations(layout.states,rank,working,columnChoices);
    std::size_t tested=0;
    for(const auto& pivots:columnChoices) {
        IndexList axes;
        for(std::size_t state=0;state<layout.states;++state) {
            const auto base=state*layout.columns;
            for(std::size_t order=0;order<orders[state];++order)axes.push_back(base+order);
            if(!std::binary_search(pivots.begin(),pivots.end(),state))axes.push_back(base+orders[state]);
        }
        const auto independent=axes.size();
        for(const auto state:pivots)axes.push_back(state*layout.columns+orders[state]);
        auto names=std::vector<std::string>{};
        auto initial=std::vector<Rational>{};
        for(const auto axis:axes) {
            names.push_back(layout.jets[axis]);
            initial.push_back(required[axis]);
        }
        if(clocked) {
            names.push_back(layout.time);
            initial.push_back(timeInitial);
        }
        Ring chart(source.context,{{"variables",names},{"order","lex"}});
        ParameterField field{chart};
        const auto coordinate=[&](std::size_t sourceAxis) {
            const auto mapped=std::find(axes.begin(),axes.end(),sourceAxis);
            if(mapped==axes.end())throw Error(4,"A contact jet is missing from the implicit rate chart.");
            Monomial powers{};
            powers[static_cast<std::size_t>(mapped-axes.begin())]=1;
            auto value=chart.zero();
            chart.addTerm(value,powers,1);
            return asFunction(chart,field,value);
        };
        Functions rates,embedding;
        auto chosen=Json::array();
        auto dependentNames=Json::array();
        for(const auto state:pivots)dependentNames.push_back(layout.jets[state*layout.columns+orders[state]]);
        for(std::size_t state=0;state<layout.states;++state)
            embedding.push_back(coordinate(state*layout.columns));
        for(std::size_t i=0;i<independent;++i) {
            const auto axis=axes[i];
            const auto state=axis/layout.columns;
            const auto order=axis%layout.columns;
            if(order<orders[state]) {
                rates.push_back(coordinate(axis+1));
                continue;
            }
            const auto value=order+1<layout.columns?required[axis+1]:Rational(0);
            rates.push_back({value,{}});
            chosen.push_back({{"coordinate",layout.jets[axis]},{"rate",chart.source(chart.constant(value))}});
        }
        for(const auto& rows:rowChoices) {
            ExactRows square;
            for(const auto row:rows) {
                auto& reduced=square.emplace_back();
                for(const auto pivot:pivots)reduced.push_back(jacobian[row][pivot]);
            }
            if(exactKernel(source,std::move(square),rank).rank!=rank)continue;
            if(tested++==16)return {};

            PolynomialList constraints;
            auto sourceRows=Json::array();
            for(const auto row:rows) {
                constraints.push_back(ideal_decomposition::transport(chart,source,equations[row]));
                sourceRows.push_back(row+1);
            }
            const auto method=chosen.empty()?"automatic_implicit_rate_chart":"automatic_free_implicit_rate_chart";
            Chart plan{initial,rates,embedding,std::move(constraints),chart.constant(1),independent,method};
            auto result=certify(source,chart,layout,residuals,std::move(plan),required);
            const bool rejectedHigherJet=selectedEquations&&rank==layout.states&&
                result.at("outcome")=="initial_jet_mismatch";
            if(!rejectedHigherJet&&result.at("outcome")!="verified")continue;

            result["free_chart_rate_count"]=chosen.size();
            auto& certificate=result["chart_certificate"];
            certificate["rate_equation_indices"]=std::move(sourceRows);
            if(selectedEquations)certificate["rate_equation_index_space"]="regularized_equations";
            certificate["implicit_rate_coordinates"]=std::move(dependentNames);
            certificate["highest_rate_orders"]=orders;
            certificate["chosen_constant_free_rates"]=std::move(chosen);
            return result;
        }
    }
    return {};
}
