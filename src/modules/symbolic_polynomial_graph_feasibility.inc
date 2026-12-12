// A verified lexicographic graph reduces a multivariate locus to one real parameter.
namespace polynomial_chart {

struct LimitsReached {};

bool onlyParameter(const Polynomial& polynomial,std::size_t parameter) {
    return std::ranges::all_of(polynomial,[&](const auto& term) {
        return degree(term.first)==term.first[parameter];
    });
}

Polynomial asUnivariate(Ring& univariate,const Polynomial& polynomial,std::size_t sourceAxis) {
    auto result=univariate.zero();
    for(const auto& [powers,coefficient]:polynomial) {
        Monomial power{};
        power.front()=powers[sourceAxis];
        univariate.addTerm(result,power,coefficient);
    }
    return result;
}

struct Graph {
    std::vector<Polynomial> relations,coordinates;
    Polynomial parameterEquation;
    Json certificate;
    bool empty=false;
};

std::optional<Graph> verifyGraph(Ring& ring,const std::vector<Polynomial>& originals) {
    const auto basis=groebner(ring,originals);
    const auto axis=ring.ids.size()-1;
    auto parameter=ring.zero();
    for(std::size_t i=0;i<basis.generators.size();++i) {
        const auto& polynomial=basis.generators[i];
        if(constantPolynomial(polynomial))
            return Graph{{},{},ring.constant(1),{{"unit_certificate",ring.sources(basis.certificates[i])}},true};
        if(onlyParameter(polynomial,axis) &&
           (parameter.empty()||degree(polynomial.rbegin()->first)<degree(parameter.rbegin()->first)))
            parameter=polynomial;
    }

    Graph chart{{},{},std::move(parameter),Json::object()};
    for(std::size_t coordinate=0;coordinate<axis;++coordinate) {
        Monomial variable{};
        variable[coordinate]=1;
        auto relation=ring.zero();
        ring.addTerm(relation,variable,1);
        auto value=ring.divide(relation,basis.generators).remainder;
        if(!onlyParameter(value,axis))return {};
        ring.addScaled(relation,value,{},-1);
        chart.relations.push_back(std::move(relation));
        chart.coordinates.push_back(std::move(value));
    }
    auto graphIdeal=chart.relations;
    if(!chart.parameterEquation.empty())graphIdeal.push_back(chart.parameterEquation);
    auto graphInOriginal=Json::array(),originalInGraph=Json::array();
    for(const auto& original:originals) {
        const auto divided=ring.divide(original,graphIdeal);
        if(!divided.remainder.empty())return {};
        verifyCombination(ring,original,divided.remainder,graphIdeal,divided.quotients);
        originalInGraph.push_back(ring.sources(divided.quotients));
    }
    for(const auto& relation:graphIdeal) {
        const auto divided=ring.divide(relation,basis.generators);
        if(!divided.remainder.empty())throw Error(4,"A proposed condition graph relation did not reduce to zero.");
        std::vector<Polynomial> combination(originals.size(),ring.zero());
        for(std::size_t i=0;i<divided.quotients.size();++i) {
            if(divided.quotients[i].empty())continue;
            for(std::size_t j=0;j<originals.size();++j)
                ring.addScaled(combination[j],ring.multiply(divided.quotients[i],basis.certificates[i][j]),{},1);
        }
        verifyCombination(ring,relation,ring.zero(),originals,combination);
        graphInOriginal.push_back(ring.sources(combination));
    }
    chart.certificate={{"relations",ring.sources(graphIdeal)},{"original_in_graph",std::move(originalInGraph)},
                       {"graph_in_original",std::move(graphInOriginal)}};
    return chart;
}

// Only a positive equality that all satisfying paths must pass through
// can restrict the search. The original Boolean predicate is evaluated
// after reduction, including the source domain of each selected equality.
void necessaryEqualities(const Json& node,const std::vector<SourceAtom>& atoms,std::size_t& index,
                         bool necessary,std::vector<Json>& equalities) {
    const auto& operation=conditional::text(node.at("op"));
    if(predicate::scalarTest(operation)) {
        const auto& atom=atoms.at(index++);
        if(necessary&&operation=="eq"&&!atom.undefined)
            equalities.push_back(atom.tests.back().second);
    } else if(operation=="not") {
        necessaryEqualities(node.at("operand"),atoms,index,false,equalities);
    } else if(operation!="algebra_property") {
        for(const auto& child:node.at("operands"))
            necessaryEqualities(child,atoms,index,necessary&&operation=="and",equalities);
    }
}

Json verifySigns(Ring& original,const std::vector<Polynomial>& originals,const Graph& chart,
                 const Json& condition,const std::vector<SourceAtom>& sources) {
    auto& context=original.context;
    const auto& parameter=original.ids.back();
    Json report={{"execution","completed"},{"coverage","complete_polynomial_graph_real"},
                 {"evidence","exact_polynomial_graph_and_sturm_signs"},{"diagnostic",""},
                 {"variable",parameter},{"variables",original.ids},{"polynomial",""},
                 {"witness",Json::object()},{"cells",Json::array()},
                 {"source_equalities",original.sources(originals)},{"graph_certificate",chart.certificate}};
    if(chart.empty) {
        report["evidence"]="exact_polynomial_unit_ideal";
        completeReport(report,0,0,0,"partial_polynomial_graph_real");
        return report;
    }

    Ring ring(context,{{"variables",{parameter}}});
    SignTable signs(ring);
    const auto axis=original.ids.size()-1;
    auto defining=asUnivariate(ring,chart.parameterEquation,axis);
    std::optional<std::size_t> requiredRoot;
    if(!defining.empty())requiredRoot=signs.addPolynomial(defining);
    const auto restrictToGraph=[&](const Polynomial& poly) {
        const auto reduced=original.divide(poly,chart.relations);
        if(!onlyParameter(reduced.remainder,axis))
            throw Error(4,"A polynomial retained an eliminated coordinate after graph restriction.");
        auto view=asUnivariate(ring,reduced.remainder,axis);
        return defining.empty()?view:ring.divide(view,{defining}).remainder;
    };
    std::vector<Atom> atoms;
    for(const auto& source:sources) {
        // Preserve the original denominator test even if numerator and
        // denominator become identical after substitution.
        atoms.push_back(compileAtom(original,source,[&](Ring::Fraction fraction) {
            return FractionSign{signs.addPolynomial(restrictToGraph(fraction.numerator)),
                                signs.addPolynomial(restrictToGraph(fraction.denominator))};
        }));
    }

    Json coordinateSources=Json::object();
    std::vector<Polynomial> coordinates;
    for(std::size_t i=0;i<chart.coordinates.size();++i) {
        coordinates.push_back(asUnivariate(ring,chart.coordinates[i],axis));
        coordinateSources[original.ids[i]]=ring.source(coordinates.back());
    }
    coordinateSources[parameter]=parameter;
    report["coordinate_polynomials"]=coordinateSources;
    report["parameter_equation"]=defining.empty()?std::string{}:ring.source(defining);
    report["polynomial"]=signs.isolatingPolynomial();

    std::size_t satisfying=0,undefined=0,unresolved=0;
    signs.visitCells([&](Json cell,const std::vector<int>& cellSigns) {
        if(requiredRoot&&cellSigns[*requiredRoot]!=0)return;
        std::size_t index=0;
        const auto truth=evaluateTree(context,condition,atoms,cellSigns,index);
        cell["truth"]=cellTruthLabel(truth);
        if(truth==CellTruth::True&&satisfying++==0) {
            auto witness=cell;
            witness["parameter"]=parameter;
            if(cell.at("kind")=="rational") {
                const Rational sample(cell.at("sample").get<std::string>());
                auto assignment=Json::object();
                for(std::size_t i=0;i<coordinates.size();++i)
                    assignment[original.ids[i]]=atPoint(ring,coordinates[i],sample).str();
                assignment[parameter]=sample.str();
                witness["kind"]="rational_tuple";
                witness["assignment"]=std::move(assignment);
            } else {
                witness["kind"]="isolated_algebraic_tuple";
                witness["polynomial"]=report.at("polynomial");
                witness["coordinate_polynomials"]=coordinateSources;
            }
            report["witness"]=std::move(witness);
        }
        if(truth==CellTruth::Undefined)++undefined;
        if(truth==CellTruth::Unproved)++unresolved;
        report["cells"].push_back(std::move(cell));
    });
    completeReport(report,satisfying,undefined,unresolved,"partial_polynomial_graph_real");
    return report;
}

std::optional<Json> assess(ScalarContext& budget,const Json& condition,const std::vector<SourceAtom>& sources,
                           const std::set<std::string>& names,std::size_t& allowance) {
    if(names.size()<2||names.size()>5||allowance==0)return {};
    std::vector<Json> required;
    std::size_t atom=0;
    necessaryEqualities(condition,sources,atom,true,required);
    if(required.empty()||required.size()>8)return {};
    const std::vector<std::string> originalOrder(names.begin(),names.end());
    bool callerBudgetExceeded=false;
    try {
        ScalarContext context(false,[&](std::size_t units) {
            if(units>allowance)throw LimitsReached{};
            allowance-=units;
            try {budget.tick(units);}
            catch(const Error& failure){callerBudgetExceeded=failure.status==7;throw;}
        });
        for(std::size_t i=originalOrder.size();i-->0;) {
            auto order=originalOrder;
            std::rotate(order.begin()+static_cast<std::ptrdiff_t>(i),
                order.begin()+static_cast<std::ptrdiff_t>(i+1),order.end());
            Ring ring(context,{{"variables",order}});
            std::vector<Polynomial> equations;
            for(const auto& expression:required) {
                auto numerator=ring.fraction(expression).numerator;
                if(!numerator.empty()&&
                   std::none_of(equations.begin(),equations.end(),[&](const auto& p){return p==numerator;}))
                    equations.push_back(std::move(numerator));
            }
            if(equations.empty())return {};
            if(auto chart=verifyGraph(ring,equations))return verifySigns(ring,equations,*chart,condition,sources);
        }
    } catch(const LimitsReached&) {
        return {};
    } catch(const Error& failure) {
        if(failure.status!=PENTA_NUMERIC_ARGUMENT&&(failure.status!=7||callerBudgetExceeded))throw;
    }
    return {};
}

} // namespace polynomial_chart
