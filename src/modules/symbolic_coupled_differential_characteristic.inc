namespace coupled_differential_characteristic {

using Equations=std::vector<Polynomial>;
using differential_decomposition::Texts;
using differential_jet_ring::Layout;
using differential_jet_ring::IndexList;
using ideal_decomposition::transport;

Polynomial coordinate(Ring& ring,std::size_t axis) {
    Monomial exponent{};
    exponent[axis]=1;
    auto polynomial=ring.zero();
    ring.addTerm(polynomial,exponent,1);
    return polynomial;
}

std::vector<IndexList> profiles(const Layout& layout) {
    std::vector<IndexList> out(1,IndexList{});
    for(std::size_t state=0;state<layout.states;++state) {
        std::vector<IndexList> expanded;
        for(const auto& prefix:out)
            for(std::size_t order=0;order<layout.columns;++order) {
                expanded.push_back(prefix);
                expanded.back().push_back(order);
            }
        out=std::move(expanded);
    }
    std::stable_sort(out.begin(),out.end(),[](const auto& left,const auto& right) {
        return std::accumulate(left.begin(),left.end(),std::size_t{})<
               std::accumulate(right.begin(),right.end(),std::size_t{});
    });
    return out;
}

#include "symbolic_free_rate_characteristic.inc"

struct Charts {
    Ring& full;
    const Layout& layout;
    unsigned closureLimit,chartLimit;
    Texts text{};
    Json components=Json::array(),splits=Json::array(),unresolved=Json::array(),values=Json::array();
    std::size_t visited{},discarded{},singularCount{},minorTests{},freeMinorTests{},freeRateComponents{};
    std::size_t compatibilityTests{},compatibilityRounds{};
    Equations remainder{};

    void addUnresolved(std::string_view kind) {
        unresolved.push_back({{"kind",kind},{"equations",text.list(full,remainder)}});
    }

    void chart(const IndexList& profile,const Equations& equations,const Equations& sources,
               const dae_decomposition::Matrix& jacobian,const Polynomial& determinant,
               Ring& chartRing,const IndexList& leaders) {
        ParameterField field{chartRing};
        const auto lift=[&](const Polynomial& p){return field.fromFraction({p,chartRing.constant(1)});};
        std::vector<RationalFunction> rates(leaders.back()+1),jetImages(layout.jets.size());
        for(std::size_t i=0;i<rates.size();++i) {
            const auto leader=std::binary_search(leaders.begin(),leaders.end(),i);
            if(!leader)rates[i]=lift(coordinate(chartRing,i+1));
        }
        Equations rhs;
        for(const auto& equation:equations) {
            auto value=layout.time.empty()?chartRing.zero():chartRing.derivative(equation,rates.size());
            for(std::size_t i=0;i<rates.size();++i)
                if(!std::binary_search(leaders.begin(),leaders.end(),i))
                    chartRing.addScaled(value,chartRing.multiply(chartRing.derivative(equation,i),
                                                               coordinate(chartRing,i+1)),{},1);
            auto negative=chartRing.zero();
            chartRing.addScaled(negative,value,{},-1);
            rhs.push_back(std::move(negative));
        }
        Equations numerators;
        for(std::size_t column=0;column<leaders.size();++column) {
            auto matrix=jacobian;
            for(std::size_t row=0;row<leaders.size();++row)matrix[row][column]=rhs[row];
            auto numerator=dae_decomposition::determinant(chartRing,matrix);
            differential_elimination::checkJetBudget(numerator);
            rates[leaders[column]]=field.fromFraction(canonicalRationalFunction(chartRing,{numerator,determinant}));
            numerators.push_back(std::move(numerator));
        }
        for(std::size_t row=0;row<leaders.size();++row) {
            auto sum=chartRing.zero();
            for(std::size_t column=0;column<leaders.size();++column)
                chartRing.addScaled(sum,chartRing.multiply(jacobian[row][column],numerators[column]),{},1);
            if(sum!=chartRing.multiply(rhs[row],determinant))
                throw Error(4,"Cramer's rule failed the exact coupled characteristic identity.");
        }
        auto derivativeRates=rates;
        if(!layout.time.empty())derivativeRates.push_back(RationalFunction{1,{}});
        std::size_t offset=0;
        for(std::size_t state=0;state<layout.states;++state) {
            const auto leader=profile[state];
            const auto begin=state*layout.columns;
            for(std::size_t order=0;order<=leader;++order)
                jetImages[begin+order]=lift(coordinate(chartRing,offset+order));
            auto next=rates[leaders[state]];
            for(std::size_t order=leader+1;order<layout.columns;++order) {
                jetImages[begin+order]=next;
                if(order+1<layout.columns)next=dae_analytic_lift::derive(field,next,derivativeRates);
            }
            offset+=leader+1;
        }
        if(!layout.time.empty())jetImages.push_back(lift(coordinate(chartRing,rates.size())));
        Equations seeds=equations;
        for(const auto& source:sources) {
            const auto numerator=field.toFraction(dae_analytic_lift::substitute(field,source,jetImages)).numerator;
            differential_jet_ring::exactMonicInsert(chartRing,seeds,numerator,12);
        }

        // Use a fresh context for every chart. Guards from one pivot must never
        // become restrictions on another pivot or its zero branch.
        Json chartRequest{{"variables",std::vector<std::string>(chartRing.ids.begin(),
                                       chartRing.ids.begin()+static_cast<std::ptrdiff_t>(rates.size()))},
                          {"entries",Json::array()},{"constraints",chartRing.sources(seeds)},
                          {"nonzero",{chartRing.source(determinant)}},{"max_closure",closureLimit}};
        if(!layout.time.empty())chartRequest["time"]=layout.time;
        auto formulas=Json::array();
        for(const auto& rate:rates)chartRequest["entries"].push_back(field.source(rate));
        for(const auto& entry:jetImages)formulas.push_back(field.source(entry));
        auto certificate=differential_decomposition::compute(chartRing.context,chartRequest);
        text.account(certificate.dump().size()+formulas.dump().size());
        if(certificate.at("complete")==0)
            unresolved.push_back({{"kind","incomplete_coupled_regular_chart"},{"orders",profile},
                                  {"determinant",chartRing.source(determinant)},
                                  {"details",certificate}});
        for(const auto& branch:certificate.at("components")) {
            const auto index=components.size()+1;
            components.push_back({{"index",index},{"leader_orders",profile},
                {"chart_variables",chartRing.ids},{"equations",branch.at("equations")},
                {"separant",chartRing.source(determinant)},{"domain_factor",certificate.at("domain_factor")},
                {"jet_formulas",formulas},{"chart_proof",branch.at("origin")}});
            for(const auto& equation:branch.at("equations")) {
                values.push_back(std::to_string(index));
                values.push_back(equation);
            }
        }
        discarded+=certificate.at("discarded_count").get<unsigned>();
        splits.push_back({{"kind","coupled_regular_chart"},{"orders",profile},
            {"separant",chartRing.source(determinant)},{"defining_equations",text.list(chartRing,equations)},
            {"determinant_products_verified",true},{"jet_formulas",std::move(formulas)},
            {"differential_proof",std::move(certificate.at("branches"))}});
    }

    bool addFreeRateCompatibility(const IndexList& profile,Ring& elimination,const Equations& sources,
                                  const Groebner& basis,Ring& chartRing,const Polynomial& determinant,
                                  FreeRateProjection& projection,const Json& witnesses) {
        auto products=Json::array();
        const differential_jet_ring::JetDerivation derivation(layout,full);
        for(const auto& projected:projection.constraints) {
            if(remainder.size()>=24)break;
            // Multiplication extends the necessary equation from det!=0 to
            // the entire active locus, retaining the det=0 trajectories.
            const auto product=chartRing.multiply(determinant,projected);
            const auto guarded=transport(full,chartRing,product);
            if(elimination.divide(transport(elimination,full,guarded),basis.generators).remainder.empty()||
               !differential_jet_ring::exactMonicInsert(full,remainder,guarded,24))continue;
            auto prolonged=Json::array();
            for(const auto& equation:derivation.prolong(full,{guarded})) {
                if(remainder.size()>=24)break;
                if(!elimination.divide(transport(elimination,full,equation),basis.generators).remainder.empty()&&
                   differential_jet_ring::exactMonicInsert(full,remainder,equation,24))
                    prolonged.push_back(text.encode(full,equation));
            }
            products.push_back({{"projected",text.encode(chartRing,projected)},
                {"multiplied_by_pivot",text.encode(full,guarded)},{"available_total_derivatives",std::move(prolonged)}});
        }
        if(products.empty())return false;
        ++compatibilityRounds;
        minorTests=0;
        freeMinorTests=0;
        splits.push_back({{"kind","free_rate_compatibility_projection"},{"orders",profile},
            {"pivot",text.encode(chartRing,determinant)},{"globally_necessary_products",std::move(products)},
            {"elimination_generators",text.list(elimination,sources)},{"elimination_witnesses",witnesses},
            {"control_elimination",std::move(projection.certificate)}});
        return true;
    }

    bool tryFreeChart(const IndexList& profile,Ring& elimination,const Equations& sources,
                      const Groebner& basis,Ring& chartRing,const IndexList& leaders,
                      const Equations& constraints,const Json& witnesses,bool discoverCompatibility) {
        if(constraints.size()>12)return false;
        IndexList prefix;
        for(std::size_t rank=std::min(leaders.size()-1,constraints.size());;--rank) {
            std::vector<IndexList> rowChoices,columnChoices;
            differential_jet_ring::indexCombinations(constraints.size(),rank,prefix,rowChoices);
            differential_jet_ring::indexCombinations(leaders.size(),rank,prefix,columnChoices);
            for(const auto& rows:rowChoices)for(const auto& columns:columnChoices) {
                if(!discoverCompatibility&&++freeMinorTests>96) {
                    addUnresolved("free_rate_minor_limit");
                    return true;
                }
                dae_decomposition::Matrix jacobian;
                for(const auto row:rows) {
                    auto& derivatives=jacobian.emplace_back();
                    for(const auto column:columns)
                        derivatives.push_back(chartRing.derivative(constraints[row],leaders[column]));
                }
                const auto determinant=dae_decomposition::determinant(chartRing,jacobian);
                if(determinant.empty())continue;
                const auto lifted=transport(elimination,chartRing,determinant);
                if(elimination.divide(lifted,basis.generators).remainder.empty())continue;
                if(visited>=chartLimit) {
                    addUnresolved("chart_limit");
                    return true;
                }
                if(discoverCompatibility&&++compatibilityTests>24)return false;
                FreeRateProjection projection;
                auto proof=proveFreeRates(chartRing,layout,profile,leaders,constraints,jacobian,
                    determinant,rows,columns,remainder,closureLimit,discoverCompatibility?&projection:nullptr,text);
                if(!proof) {
                    if(addFreeRateCompatibility(profile,elimination,sources,basis,chartRing,determinant,
                                                projection,witnesses))return false;
                    continue;
                }
                ++visited;
                const auto separant=chartRing.source(determinant);
                auto& certificate=proof->decomposition;
                const auto bytes=certificate.dump().size()+proof->identity.dump().size()+proof->jets.dump().size()+
                                 proof->drift.dump().size()+proof->fields.dump().size();
                text.account(bytes);
                if(certificate.at("complete")==0)
                    unresolved.push_back({{"kind","incomplete_free_rate_prime_decomposition"},{"orders",profile},
                                          {"determinant",separant},{"details",certificate}});
                for(const auto& branch:certificate.at("components")) {
                    const auto index=components.size()+1;
                    ++freeRateComponents;
                    components.push_back({{"index",index},{"leader_orders",profile},{"kind","verified_free_rate_chart"},
                        {"chart_variables",chartRing.ids},{"equations",branch.at("equations")},{"separant",separant},
                        {"domain_factor",certificate.at("domain_factor")},{"jet_formulas",proof->jets},
                        {"independent_free_rates",proof->controls},{"drift",proof->drift},{"control_fields",proof->fields},
                        {"chart_proof",branch.at("origin")}});
                    for(const auto& equation:branch.at("equations")) {
                        values.push_back(std::to_string(index));
                        values.push_back(equation);
                    }
                    if(branch.at("equations").empty()) {
                        values.push_back(std::to_string(index));
                        values.push_back("0");
                    }
                }
                discarded+=certificate.at("discarded_count").get<unsigned>();
                splits.push_back({{"kind","coupled_free_rate_chart"},{"orders",profile},{"rank",rank},
                    {"separant",separant},{"defining_equations",text.list(chartRing,constraints)},
                    {"arbitrary_control_jet_identity",std::move(proof->identity)},
                    {"elimination_generators",text.list(elimination,sources)},{"elimination_witnesses",witnesses},
                    {"differential_proof",std::move(certificate.at("branches"))}});
                auto fullMarker=transport(full,chartRing,determinant);
                if(constantPolynomial(fullMarker))return true;
                ++singularCount;
                fullMarker=full.monic(fullMarker);
                differential_jet_ring::exactMonicInsert(full,remainder,fullMarker,24);
                const differential_jet_ring::JetDerivation derivation(layout,full);
                for(const auto& consequence:derivation.prolong(full,{fullMarker}))
                    differential_jet_ring::exactMonicInsert(full,remainder,consequence,24);
                splits.back()["active_zero_pivot"]=text.encode(full,fullMarker);
                return false;
            }
            if(!rank)break;
        }
        return false;
    }

    bool tryProfile(const IndexList& profile,bool allowFree=false,bool discoverCompatibility=false) {
        const auto retained=std::accumulate(profile.begin(),profile.end(),layout.states);
        if(retained+!layout.time.empty()>6)return false;
        IndexList leaders;
        std::vector<std::string> low,high;
        for(std::size_t state=0;state<layout.states;++state) {
            for(std::size_t order=0;order<layout.columns;++order) {
                const auto& name=layout.jets[state*layout.columns+order];
                (order<=profile[state]?low:high).push_back(name);
            }
            leaders.push_back(low.size()-1);
        }
        if(!layout.time.empty())low.push_back(layout.time);
        auto names=high;
        names.insert(names.end(),low.begin(),low.end());
        Ring elimination(full.context,{{"variables",names},{"order","lex"}});
        const auto sources=transport(elimination,full,remainder);
        const auto basis=compatibilityRounds?dae_decomposition::reducedJetBasis(elimination,sources):
                                             groebner(elimination,sources);
        const auto unit=std::ranges::find_if(basis.generators,constantPolynomial);
        if(unit!=basis.generators.end()) {
            const auto i=static_cast<std::size_t>(unit-basis.generators.begin());
            verifyCombination(elimination,*unit,elimination.zero(),sources,basis.certificates[i]);
            ++discarded;
            splits.push_back({{"kind","unit_on_remaining_locus"},
                {"certificate_generators",text.list(elimination,sources)},
                {"certificate",text.list(elimination,basis.certificates[i])}});
            return true;
        }
        Equations constraints;
        Json witnesses=Json::array();
        ScalarContext chartContext(false,[&](std::size_t work){full.context.tick(work);});
        Ring chartRing(chartContext,{{"variables",low},{"order","lex"}});
        for(std::size_t i=0;i<basis.generators.size();++i) {
            const auto& generator=basis.generators[i];
            bool usesHigher=false;
            for(std::size_t j=0;j<high.size()&&!usesHigher;++j)
                usesHigher=differential_elimination::usesCoordinate(generator,j);
            if(usesHigher)continue;
            verifyCombination(elimination,generator,elimination.zero(),sources,basis.certificates[i]);
            constraints.push_back(transport(chartRing,elimination,generator));
            witnesses.push_back({{"equation",elimination.source(generator)},
                                 {"membership",text.list(elimination,basis.certificates[i])}});
        }
        if(allowFree)
            return tryFreeChart(profile,elimination,sources,basis,chartRing,leaders,constraints,witnesses,
                                discoverCompatibility);
        if(constraints.size()<layout.states)return false;
        std::vector<IndexList> rows;
        IndexList prefix;
        differential_jet_ring::indexCombinations(constraints.size(),layout.states,prefix,rows);
        for(const auto& selection:rows) {
            if(++minorTests>96) {
                addUnresolved("minor_limit");
                return true;
            }
            Equations defining;
            dae_decomposition::Matrix jacobian;
            for(const auto row:selection) {
                const auto& equation=constraints[row];
                defining.push_back(equation);
                auto& derivatives=jacobian.emplace_back();
                for(const auto leader:leaders)derivatives.push_back(chartRing.derivative(equation,leader));
            }
            const auto marker=dae_decomposition::determinant(chartRing,jacobian);
            if(marker.empty())continue;
            auto fullMarker=transport(full,chartRing,marker);
            if(!constantPolynomial(fullMarker)) {
                fullMarker=full.monic(fullMarker);
                const auto liftedMarker=transport(elimination,chartRing,marker);
                if(elimination.divide(liftedMarker,basis.generators).remainder.empty())continue;
            }
            if(visited>=chartLimit) {
                addUnresolved("chart_limit");
                return true;
            }
            ++visited;
            chart(profile,defining,remainder,jacobian,marker,chartRing,leaders);
            splits.back()["elimination_generators"]=text.list(elimination,sources);
            splits.back()["elimination_witnesses"]=witnesses;
            if(constantPolynomial(fullMarker))return true;

            ++singularCount;
            differential_jet_ring::exactMonicInsert(full,remainder,fullMarker,24);
            // On the persistent singular locus a pivot vanishes throughout
            // the trajectory. Include its available total derivatives.
            const differential_jet_ring::JetDerivation derivation(layout,full);
            for(const auto& consequence:derivation.prolong(full,{fullMarker}))
                differential_jet_ring::exactMonicInsert(full,remainder,consequence,24);
            splits.back()["active_zero_pivot"]=text.encode(full,fullMarker);
            return false; // Recompute the elimination basis after every split.
        }
        return false;
    }

    void search() {
        const auto choices=profiles(layout);
        for(;;) {
            const auto old=visited;
            for(const auto& profile:choices)
                if(tryProfile(profile))return;
                else if(visited!=old)break;
            if(visited!=old)continue;
            for(const auto& profile:choices)
                if(tryProfile(profile,true))return;
                else if(visited!=old)break;
            if(visited!=old)continue;
            const auto previousCompatibility=compatibilityRounds;
            if(compatibilityRounds<4&&remainder.size()<24) {
                for(const auto& profile:choices) {
                    if(compatibilityTests>=24)break;
                    if(tryProfile(profile,true,true))return;
                    if(visited!=old||compatibilityRounds!=previousCompatibility)break;
                }
            }
            if(visited!=old||compatibilityRounds!=previousCompatibility)continue;
            addUnresolved("no_verified_full_or_free_rate_characteristic_chart");
            return;
        }
    }
};

Json compute(ScalarContext& context,const Json& request) {
    const Layout layout(request,true);
    const auto closure=request.value("max_closure",6u), charts=request.value("max_charts",24u);
    auto names=layout.jets;
    if(!layout.time.empty())names.push_back(layout.time);
    if(!layout.parameters.empty()||layout.states<2||layout.states>4||closure>6||charts<1||charts>48)
        throw Error(1,"Coupled characteristic decomposition expects two to four jet rows and an optional clock.");
    Ring ring(context,{{"variables",names},{"order","lex"}});
    const auto source=ring.polynomials(request.at("entries"),8);
    if(source.empty())throw Error(1,"Supply one to eight exact rational polynomial equations.");
    differential_jet_ring::requireUnconditional(context);
    Charts solver{ring,layout,closure,charts};
    auto seedReductions=Json::array();
    for(std::size_t i=0;i<source.size();++i) {
        const auto& equation=source[i];
        differential_elimination::checkJetBudget(equation);
        if(const auto reduced=differential_decomposition::replaceRepeatedSeed(ring,equation,i,solver.text)) {
            differential_jet_ring::exactMonicInsert(ring,solver.remainder,reduced->equation);
            seedReductions.push_back(reduced->proof);
        } else differential_jet_ring::exactMonicInsert(ring,solver.remainder,equation);
    }
    solver.search();
    const bool complete=solver.unresolved.empty();
    auto report=status(complete?"algebraic_certificate_verified":"partial",
                       "coupled_exact_characteristic_charts_and_persistent_singular_partitions");
    if(!complete)report["execution"]="partial";
    report["outcome"]=!complete?"partial_decomposition":solver.components.empty()?"no_admissible_branch":"decomposed";
    report["complete"]=complete?1:0;
    report["component_count"]=solver.components.size();
    report["free_rate_component_count"]=solver.freeRateComponents;
    report["hidden_constraint_rounds"]=solver.compatibilityRounds;
    report["singular_split_count"]=solver.singularCount;
    report["discarded_count"]=solver.discarded;
    report["unresolved_count"]=solver.unresolved.size();
    report["seed_reductions"]=std::move(seedReductions);
    report["components"]=std::move(solver.components);
    report["splits"]=std::move(solver.splits);
    report["unresolved"]=std::move(solver.unresolved);
    report["variables"]=names;
    report["entries"]=std::move(solver.values);
    report["rows"]=report.at("entries").size()/2;
    report["columns"]=2;
    return report;
}
} // namespace coupled_differential_characteristic
