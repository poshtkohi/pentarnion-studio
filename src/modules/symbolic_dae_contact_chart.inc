// Build graph coordinates in a suitable elimination order, then verify
// contact equations before reusing the analytic chart certificate.
std::optional<Ring::Fraction> projectedGraph(Ring& ordered,Ring& chart,const Polynomial& equation,
                                             std::size_t solved,const std::vector<std::size_t>& axes) {
    auto constantPart=chart.zero(),coefficient=chart.zero();
    for(const auto& [powers,value]:equation) {
        if(powers[solved]>1)return {};
        Monomial retained{};
        for(std::size_t i=0;i<ordered.ids.size();++i) {
            if(i==solved||!powers[i])continue;
            if(axes[i]==chart.ids.size())return {};
            retained[axes[i]]=powers[i];
        }
        if(powers[solved])chart.addTerm(coefficient,retained,value);
        else chart.addTerm(constantPart,retained,-value);
    }
    if(coefficient.empty())return {};
    return Ring::Fraction{std::move(constantPart),std::move(coefficient)};
}

bool prolongContactSeeds(Ring& source,const differential_jet_ring::Layout& layout,
                         PolynomialList& seeds,const std::vector<Rational>& initial,
                         Json& certificate,differential_decomposition::Texts& text) {
    const differential_jet_ring::JetDerivation derivation(layout,source);
    for(unsigned round=0;round<4&&seeds.size()<24;++round) {
        const auto input=seeds;
        const auto basis=groebner(source,input);
        auto consequences=Json::array();
        bool accepted=true;
        for(std::size_t i=0;i<basis.generators.size()&&accepted&&seeds.size()<24;++i) {
            const auto& generator=basis.generators[i];
            for(const auto& derivative:derivation.prolong(source,{generator})) {
                if(seeds.size()>=24)break;
                if(source.divide(derivative,basis.generators).remainder.empty()||
                   !differential_jet_ring::exactMonicInsert(source,seeds,derivative,24))continue;
                verifyCombination(source,generator,source.zero(),input,basis.certificates[i]);
                accepted=exactAt(source,derivative,initial)==0;
                consequences.push_back({{"generator",text.encode(source,generator)},
                    {"membership",text.list(source,basis.certificates[i])},
                    {"available_total_derivative",text.encode(source,derivative)},
                    {"vanishes_at_initial_jet",accepted}});
                if(!accepted)break;
            }
        }
        if(consequences.empty())break;
        certificate.push_back({{"generators",text.list(source,input)},{"consequences",std::move(consequences)}});
        if(!accepted)return false;
    }
    return true;
}

Json discoverContactChart(Ring& source,const differential_jet_ring::Layout& layout,const PolynomialList& residuals,
                          const std::vector<Rational>& required,const Rational& timeInitial,
                          bool prolongConstraints=false) {
    if(required.size()!=layout.jets.size())
        throw Error(1,"Automatic analytic lifting requires exactly one initial value for each declared jet.");
    const bool clocked=!layout.time.empty();
    auto sourcePoint=required;
    if(clocked)sourcePoint.push_back(timeInitial);
    for(const auto& equation:residuals)
        if(exactAt(source,equation,sourcePoint)!=0)
            return outcome("initial_jet_mismatch","The requested initial jet fails a source residual exactly.");

    auto seeds=residuals;
    auto seedReductions=Json::array();
    differential_decomposition::Texts factoringText{};
    for(std::size_t i=0;i<seeds.size();++i)
        if(const auto reduced=differential_decomposition::replaceRepeatedSeed(source,seeds[i],i,factoringText)) {
            seeds[i]=reduced->equation;
            seedReductions.push_back(reduced->proof);
        }
    auto prolongation=Json::array();
    if(prolongConstraints) {
        if(!prolongContactSeeds(source,layout,seeds,sourcePoint,prolongation,factoringText)) {
            auto result=outcome("initial_jet_mismatch",
                "The requested initial jet violates an exact total derivative of a polynomial consequence.");
            result["chart_certificate"]={{"contact_prolongation",std::move(prolongation)}};
            return result;
        }
        if(prolongation.empty())
            return outcome("no_supported_chart_found",
                "No rational chart in the bounded coordinate and contact search verified an analytic lift at the requested jet.");
    }
    std::size_t attempts{};
    constexpr std::size_t attemptLimit=48;
    for(std::size_t size=1;size<=std::min(std::size_t(4),layout.jets.size());++size) {
        std::vector<differential_jet_ring::IndexList> choices;
        differential_jet_ring::IndexList working;
        differential_jet_ring::indexCombinations(layout.jets.size(),size,working,choices);
        for(const auto& free:choices) {
            if(attempts++==attemptLimit)break;
            auto low=std::vector<std::string>{};
            auto initial=std::vector<Rational>{};
            for(const auto i:free) {
                low.push_back(layout.jets[i]);
                initial.push_back(required[i]);
            }
            if(clocked) {
                low.push_back(layout.time);
                initial.push_back(timeInitial);
            }
            auto high=std::vector<std::string>{};
            for(std::size_t i=0;i<layout.jets.size();++i)
                if(!std::binary_search(free.begin(),free.end(),i))high.push_back(layout.jets[i]);
            auto orderedNames=high;
            orderedNames.insert(orderedNames.end(),low.begin(),low.end());
            Ring ordered(source.context,{{"variables",orderedNames},{"order","lex"}});
            const auto generators=ideal_decomposition::transport(ordered,source,seeds);
            const auto basis=groebner(ordered,generators);
            Ring chart(source.context,{{"variables",low},{"order","lex"}});
            ParameterField field{chart};
            auto excluded=chart.constant(1);
            std::vector<std::size_t> axes;
            for(const auto& name:orderedNames)
                axes.push_back(static_cast<std::size_t>(std::find(low.begin(),low.end(),name)-low.begin()));
            std::vector<std::optional<RationalFunction>> maps(layout.jets.size());
            std::vector<bool> searched(layout.jets.size(),false);
            const auto select=[&](std::size_t i) -> const std::optional<RationalFunction>& {
                auto& map=maps[i];
                if(searched[i])return map;
                searched[i]=true;
                const auto axis=static_cast<std::size_t>(std::find(low.begin(),low.end(),layout.jets[i])-low.begin());
                if(axis<low.size()) {
                    Monomial exponent{};
                    exponent[axis]=1;
                    auto coordinate=chart.zero();
                    chart.addTerm(coordinate,exponent,1);
                    map=asFunction(chart,field,coordinate);
                    return map;
                }
                const auto isolated=static_cast<std::size_t>(
                    std::find(orderedNames.begin(),orderedNames.end(),layout.jets[i])-orderedNames.begin());
                for(std::size_t j=0;j<basis.generators.size();++j) {
                    auto graph=projectedGraph(ordered,chart,basis.generators[j],isolated,axes);
                    if(!graph||exactAt(chart,graph->denominator,initial)==0)continue;
                    verifyCombination(ordered,basis.generators[j],ordered.zero(),generators,basis.certificates[j]);
                    differential_elimination::retainNonzero(chart,excluded,graph->denominator);
                    map=quotient(chart,field,graph->numerator,graph->denominator);
                    return map;
                }
                return map;
            };

            Functions embeddings,values,differentiated;
            for(std::size_t state=0;state<layout.states;++state) {
                const auto& stateMap=select(state*layout.columns);
                const auto& velocityMap=select(state*layout.columns+1);
                if(!stateMap||!velocityMap)break;
                embeddings.push_back(*stateMap);
                differentiated.push_back(*stateMap);
                values.push_back(*velocityMap);
            }
            if(embeddings.size()!=layout.states)continue;
            for(const auto i:free) {
                const auto derivative=i%layout.columns;
                if(derivative==0||derivative+1==layout.columns)continue;
                const auto& next=select(i+1);
                if(!next)continue;
                differentiated.push_back(*select(i));
                values.push_back(*next);
            }
            dae_decomposition::Matrix coefficients;
            PolynomialList rhs;
            for(std::size_t i=0;i<values.size();++i) {
                auto adjusted=values[i];
                if(clocked)adjusted=field.add(adjusted,field.negate(metric_geometry::derivative(field,differentiated[i],size)));
                std::vector<Ring::Fraction> fractions;
                auto denominator=chart.constant(1);
                for(std::size_t j=0;j<size;++j)
                    fractions.push_back(field.toFraction(metric_geometry::derivative(field,differentiated[i],j)));
                fractions.push_back(field.toFraction(adjusted));
                for(const auto& fraction:fractions)
                    differential_elimination::retainNonzero(chart,denominator,fraction.denominator);
                differential_elimination::retainNonzero(chart,excluded,denominator);
                auto& row=coefficients.emplace_back();
                for(const auto& fraction:fractions)
                    row.push_back(chart.multiply(fraction.numerator,chart.exactQuotient(denominator,fraction.denominator)));
                rhs.push_back(row.back());
                row.pop_back();
            }
            std::size_t tested{};
            constexpr std::size_t pivotBudget=128;
            for(std::size_t rank=std::min(size,values.size());;--rank) {
                if(tested>=pivotBudget)break;
                std::vector<differential_jet_ring::IndexList> rowChoices,columnChoices;
                differential_jet_ring::indexCombinations(values.size(),rank,working,rowChoices);
                differential_jet_ring::indexCombinations(size,rank,working,columnChoices);
                for(const auto& rows:rowChoices)for(const auto& columns:columnChoices) {
                    if(tested++>=pivotBudget)break;
                    dae_decomposition::Matrix square;
                    for(const auto row:rows) {
                        auto& reduced=square.emplace_back();
                        for(const auto column:columns)reduced.push_back(coefficients[row][column]);
                    }
                    const auto determinant=dae_decomposition::determinant(chart,square);
                    if(determinant.empty())continue;
                    Functions rates(size);
                    auto forced=rhs;
                    auto chosen=Json::array();
                    for(std::size_t column=0;column<size;++column) {
                        if(std::binary_search(columns.begin(),columns.end(),column))continue;
                        const auto axis=free[column];
                        const Rational value=axis%layout.columns+1<layout.columns?required[axis+1]:Rational(0);
                        rates[column]={value,{}};
                        chosen.push_back({{"coordinate",low[column]},{"rate",chart.source(chart.constant(value))}});
                        for(std::size_t row=0;row<rhs.size();++row)
                            chart.addScaled(forced[row],coefficients[row][column],{},-value);
                    }
                    for(std::size_t column=0;column<rank;++column) {
                        auto replaced=square;
                        for(std::size_t row=0;row<rank;++row)replaced[row][column]=forced[rows[row]];
                        const auto numerator=dae_decomposition::determinant(chart,replaced);
                        rates[columns[column]]=quotient(chart,field,numerator,determinant);
                    }
                    if(std::ranges::any_of(rates,[&](const auto& rate) {
                           return exactAt(chart,field.toFraction(rate).denominator,initial)==0;
                       }))continue;
                    // The unselected contact equations still have to vanish.
                    bool contact=true;
                    for(std::size_t row=0;row<rhs.size()&&contact;++row) {
                        RationalFunction actual;
                        for(std::size_t column=0;column<size;++column)
                            actual=field.add(actual,field.multiply(asFunction(chart,field,coefficients[row][column]),rates[column]));
                        contact=actual==asFunction(chart,field,rhs[row]);
                    }
                    if(!contact)continue;
                    const auto mode=chosen.empty()?"automatic_coupled_contact_chart":"automatic_free_rate_contact_chart";
                    Chart plan{initial,std::move(rates),embeddings,{},excluded,size,mode};
                    auto result=certify(source,chart,layout,residuals,std::move(plan),required);
                    if(result.at("outcome")=="verified") {
                        result["free_chart_rate_count"]=chosen.size();
                        result["chart_certificate"]["coordinates_selected_from_jets"]=low;
                        result["chart_certificate"]["graph_seed_reductions"]=seedReductions;
                        if(!prolongation.empty())
                            result["chart_certificate"]["contact_prolongation"]=std::move(prolongation);
                        result["chart_certificate"]["contact_pivot"]=chart.source(determinant);
                        result["chart_certificate"]["removable_contact_pivot"]=exactAt(chart,determinant,initial)==0;
                        result["chart_certificate"]["chosen_constant_free_rates"]=std::move(chosen);
                        return result;
                    }
                }
                if(!rank)break;
            }
        }
        if(attempts>=attemptLimit)break;
    }
    bool stationary=true;
    for(std::size_t i=0;i<required.size();++i)
        if(i%layout.columns&&required[i]!=0)stationary=false;
    if(stationary) {
        Ring chart(source.context,{{"variables",clocked?std::vector<std::string>{layout.jets.front(),layout.time}:
                                                       std::vector<std::string>{layout.jets.front()}}});
        Chart plan{{required.front()},{RationalFunction{}},{},{},chart.constant(1),1,"automatic_stationary_lift"};
        if(clocked)plan.initial.push_back(timeInitial);
        for(std::size_t state=0;state<layout.states;++state)
            plan.embedding.push_back({required[state*layout.columns],{}});
        auto result=certify(source,chart,layout,residuals,std::move(plan),required);
        if(result.at("outcome")=="verified")return result;
    }
    if(!prolongConstraints)return discoverContactChart(source,layout,residuals,required,timeInitial,true);
    auto result=outcome("no_supported_chart_found",
        "No rational chart in the bounded coordinate and contact search verified an analytic lift at the requested jet.");
    result["chart_certificate"]={{"contact_prolongation",std::move(prolongation)}};
    return result;
}
