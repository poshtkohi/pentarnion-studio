// Characteristic separant splitting for one ordinary differential indeterminate.
namespace differential_characteristic {
using differential_decomposition::Texts;
using ideal_decomposition::transport;
using Equations=std::vector<Polynomial>;

struct Problem {
    Ring& full;
    const std::vector<std::string>& jets;
    const std::string& time;
    const unsigned closureLimit, chartLimit;
    Texts text{};
    Json components=Json::array(), splits=Json::array(), unresolved=Json::array();
    Json values=Json::array();
    unsigned visited=0, singularCount=0, discarded=0;

    int order(const Polynomial& p) const {
        for(std::size_t j=jets.size();j>0;--j)
            if(differential_elimination::usesCoordinate(p,j-1))return static_cast<int>(j-1);
        return -1;
    }

    void append(Equations& target,Polynomial item) const {
        if(item.empty())return;
        item=full.monic(item);
        if(std::ranges::find(target,item)==target.end())target.push_back(std::move(item));
    }

    std::vector<PolynomialFactor> splitFactors(const Polynomial& source) {
        requireBoundedFactorInput(full,source,6,24);
        const auto monic=full.monic(source);
        auto factors=factorWithFlint(full,monic,false,24);
        auto check=full.constant(1);
        for(const auto& factor:factors)
            check=full.multiply(check,full.power(factor.value,factor.multiplicity));
        if(check!=monic)throw Error(4,"The differential factor product did not reconstruct its seed.");
        return factors;
    }

    void addRegular(const Equations& equations,const Polynomial& p,const Polynomial& s,std::size_t r) {
        ScalarContext chartContext(false,[&](std::size_t work){full.context.tick(work);});
        const auto states=std::vector<std::string>(jets.begin(),jets.begin()+static_cast<std::ptrdiff_t>(r+1));
        auto names=states;
        if(!time.empty())names.push_back(time);
        Ring ring(chartContext,{{"variables",names},{"order","lex"}});
        const auto implicit=transport(ring,full,p), separant=transport(ring,full,s);
        ParameterField field{ring};
        const auto rational=[&](Polynomial value) {
            return field.fromFraction({std::move(value),ring.constant(1)});
        };
        Equations coordinates;
        for(std::size_t j=0;j<names.size();++j) {
            Monomial monomial{};
            monomial[j]=1;
            auto coordinate=ring.zero();
            ring.addTerm(coordinate,monomial,1);
            coordinates.push_back(std::move(coordinate));
        }
        auto differentiated=time.empty()?ring.zero():ring.derivative(implicit,r+1);
        for(std::size_t j=0;j<r;++j)
            ring.addScaled(differentiated,ring.multiply(ring.derivative(implicit,j),coordinates[j+1]),{},1);
        auto negative=ring.zero();
        ring.addScaled(negative,differentiated,{},-1);
        const auto top=field.fromFraction(canonicalRationalFunction(ring,{negative,separant}));
        const auto identity=field.add(rational(differentiated),field.multiply(rational(separant),top));
        if(identity!=RationalFunction{})throw Error(4,"The regular differential chart failed its chain rule.");
        std::vector<RationalFunction> dynamics,jetsOnChart;
        for(std::size_t j=0;j<=r;++j)jetsOnChart.push_back(rational(coordinates[j]));
        for(std::size_t j=0;j<r;++j)dynamics.push_back(jetsOnChart[j+1]);
        dynamics.push_back(top);
        const auto differentiate=[&](const RationalFunction& value) {
            auto result=time.empty()?RationalFunction{}:metric_geometry::derivative(field,value,r+1);
            for(std::size_t j=0;j<=r;++j)
                result=field.add(result,field.multiply(metric_geometry::derivative(field,value,j),dynamics[j]));
            const auto fraction=field.toFraction(result);
            differential_elimination::checkJetBudget(fraction.numerator);
            differential_elimination::checkJetBudget(fraction.denominator);
            return result;
        };
        if(jetsOnChart.size()<jets.size())jetsOnChart.push_back(top);
        while(jetsOnChart.size()<jets.size())jetsOnChart.push_back(differentiate(jetsOnChart.back()));

        Equations seeds{implicit};
        for(const auto& equation:equations) {
            RationalFunction substituted;
            for(const auto& [powers,coefficient]:equation) {
                RationalFunction term{coefficient,{}};
                for(std::size_t j=0;j<jets.size();++j)
                    if(powers[j])term=field.multiply(term,differential_elimination::power(field,jetsOnChart[j],powers[j]));
                if(!time.empty()&&powers[jets.size()])
                    term=field.multiply(term,rational(ring.power(coordinates.back(),powers[jets.size()])));
                substituted=field.add(substituted,term);
            }
            auto numerator=field.toFraction(substituted).numerator;
            differential_elimination::checkJetBudget(numerator);
            if(!numerator.empty()) {
                numerator=ring.monic(numerator);
                if(std::ranges::find(seeds,numerator)==seeds.end())seeds.push_back(std::move(numerator));
            }
        }
        auto rhs=Json::array(), formulas=Json::array();
        for(const auto& rate:dynamics)rhs.push_back(field.source(rate));
        for(const auto& jet:jetsOnChart)formulas.push_back(field.source(jet));
        Json chartRequest={{"variables",states},{"entries",std::move(rhs)},
            {"constraints",ring.sources(seeds)},{"nonzero",{ring.source(separant)}},{"max_closure",closureLimit}};
        if(!time.empty())chartRequest["time"]=time;
        auto result=differential_decomposition::compute(chartContext,chartRequest);
        const auto regular=full.source(p), guard=full.source(s);
        text.account(result.dump().size()+formulas.dump().size());
        if(result.at("complete")==0)unresolved.push_back({{"kind","incomplete_regular_chart"},
            {"equation",regular},{"separant",guard},{"details",result}});
        for(const auto& component:result.at("components")) {
            const auto index=components.size()+1;
            components.push_back({{"index",index},{"leader_order",r},{"seed",regular},{"separant",guard},
                {"domain_factor",result.at("domain_factor")},{"jet_formulas",formulas},
                {"equations",component.at("equations")},{"chart_proof",component.at("origin")}});
            for(const auto& equation:component.at("equations")) {
                values.push_back(std::to_string(index));
                values.push_back(equation);
            }
        }
        discarded+=result.at("discarded_count").get<unsigned>();
        splits.push_back({{"kind","regular_chart"},{"seed",regular},{"separant",guard},{"leader_order",r},
            {"substituted_numerators",text.list(ring,seeds)},{"jet_formulas",std::move(formulas)},
            {"differential_proof",std::move(result.at("branches"))}});
    }

    void search(const Equations& equations) {
        if(visited>=chartLimit) {
            unresolved.push_back({{"kind","chart_limit"},{"equations",text.list(full,equations)}});
            return;
        }
        if(equations.empty()) {
            const auto index=components.size()+1;
            components.push_back({{"index",index},{"kind","free_differential_indeterminate"},{"equations",{"0"}}});
            values.push_back(std::to_string(index));
            values.push_back("0");
            return;
        }
        const auto seed=std::ranges::min_element(equations,{},[&](const auto& value){
            return std::pair{order(value),value.size()};
        });
        const auto r=order(*seed);
        if(r<0) {
            auto constant=*seed;
            unsigned steps=0;
            if(!time.empty())
                while(!constantPolynomial(constant)) {
                    constant=full.derivative(constant,jets.size());
                    ++steps;
                }
            if(constant.empty())throw Error(4,"A nonzero clock-only equation lacked a constant differential consequence.");
            ++discarded;
            splits.push_back({{"kind","unit_differential_consequence"},{"seed",text.encode(full,*seed)},
                {"derivative_order",steps},{"nonzero_constant",text.encode(full,constant)}});
            return;
        }
        const auto factors=splitFactors(*seed);
        for(const auto& factor:factors) {
            if(visited++>=chartLimit) {
                unresolved.push_back({{"kind","chart_limit"},{"seed",text.encode(full,factor.value)}});
                continue;
            }
            const int leader=order(factor.value);
            if(leader<0) {
                search({factor.value});
                continue;
            }
            const auto axis=static_cast<std::size_t>(leader);
            auto separant=full.derivative(factor.value,axis);
            if(separant.empty())throw Error(4,"A characteristic factor has a zero separant in characteristic zero.");
            addRegular(equations,factor.value,separant,axis);

            // On the persistent singular branch both the factor and its
            // separant vanish. A lex elimination basis gives a certified
            // equation of smaller differential order (or a unit).
            if(constantPolynomial(separant)) {
                ++discarded;
                continue;
            }
            ++singularCount;
            auto names=std::vector<std::string>{jets[axis]};
            names.insert(names.end(),jets.begin(),jets.begin()+static_cast<std::ptrdiff_t>(axis));
            if(!time.empty())names.push_back(time);
            Ring elimination(full.context,{{"variables",names},{"order","lex"}});
            Equations generators{transport(elimination,full,factor.value),transport(elimination,full,separant)};
            const auto certified=groebner(elimination,generators);
            Equations lower;
            auto witnesses=Json::array();
            for(std::size_t j=0;j<certified.generators.size();++j) {
                const auto& g=certified.generators[j];
                if(differential_elimination::usesCoordinate(g,0))continue;
                verifyCombination(elimination,g,elimination.zero(),generators,certified.certificates[j]);
                lower.push_back(transport(full,elimination,g));
                witnesses.push_back(text.list(elimination,certified.certificates[j]));
            }
            if(lower.empty())throw Error(4,"An irreducible factor and its separant failed lower-order elimination.");
            splits.push_back({{"kind","singular_separant_split"},{"factor",text.encode(full,factor.value)},
                {"separant",text.encode(full,separant)},{"lower_equations",text.list(full,lower)},
                {"membership",std::move(witnesses)}});
            auto next=equations;
            append(next,factor.value);
            append(next,std::move(separant));
            const auto before=std::ranges::min_element(lower,{},[&](const auto& item){return order(item);});
            if(order(*before)>=leader)throw Error(4,"A singular differential branch did not descend in order.");
            append(next,*before);
            search(next);
        }
    }
};

Json compute(ScalarContext& context,const Json& request) {
    const auto jets=request.at("variables").get<std::vector<std::string>>();
    const auto time=request.value("time",std::string{});
    const auto closure=request.value("max_closure",6u), charts=request.value("max_charts",24u);
    if(jets.empty()||jets.size()>6||jets.size()+!time.empty()>6||closure>6||charts<1||charts>48||
       context.complex()||context.approximate()||!context.conditions().empty())
        throw Error(1,"Supply exact rational equations, one jet column with up to six symbols including the optional clock, max_closure 0..6 and max_charts 1..48.");
    auto names=jets;
    if(!time.empty())names.push_back(time);
    Ring ring(context,{{"variables",names},{"order","lex"}});
    const auto source=ring.polynomials(request.at("entries"),8);
    if(source.empty())throw Error(1,"Supply one to eight differential-polynomial equations.");
    Problem problem{ring,jets,time,closure,charts};
    Equations equations;
    for(const auto& equation:source) {
        differential_elimination::checkJetBudget(equation);
        problem.append(equations,equation);
    }
    problem.search(equations);
    const bool complete=problem.unresolved.empty();
    auto report=status(complete?"algebraic_certificate_verified":"partial",
        "one_ordinary_differential_indeterminate_with_rational_coefficients");
    if(!complete)report["execution"]="partial";
    report["outcome"]=!complete?"partial_decomposition":problem.components.empty()?"no_admissible_branch":"decomposed";
    report["complete"]=complete?1:0;
    report["component_count"]=problem.components.size();
    report["singular_split_count"]=problem.singularCount;
    report["discarded_count"]=problem.discarded;
    report["unresolved_count"]=problem.unresolved.size();
    report["components"]=std::move(problem.components);
    report["splits"]=std::move(problem.splits);
    report["unresolved"]=std::move(problem.unresolved);
    report["variables"]=names;
    report["entries"]=std::move(problem.values);
    report["rows"]=report.at("entries").size()/2;
    report["columns"]=2;
    return report;
}
} // namespace differential_characteristic
