constexpr std::size_t maxGraphClosureRounds=8;

Polynomial swapStateAndVelocity(Ring& target,const Polynomial& source,std::size_t n) {
    auto result=target.zero();
    for(const auto& [powers,coefficient]:source) {
        auto mapped=powers;
        for(std::size_t i=0;i<n;++i)std::swap(mapped[i],mapped[n+i]);
        target.addTerm(result,mapped,coefficient);
    }
    return result;
}

bool usesJet(const Polynomial& value,std::size_t count) {
    return std::any_of(value.begin(),value.end(),[&](const auto& term) {
        return std::any_of(term.first.begin(),term.first.begin()+static_cast<std::ptrdiff_t>(count),
                           [](auto power){return power!=0;});
    });
}

std::vector<Polynomial> clockCoefficients(Ring& ring,const Polynomial& equation,std::size_t clock) {
    std::map<unsigned,Polynomial> grouped;
    for(const auto& [powers,coefficient]:equation) {
        auto exponents=powers;
        const auto power=std::exchange(exponents[clock],0);
        auto& group=grouped.try_emplace(power,ring.zero()).first->second;
        ring.addTerm(group,exponents,coefficient);
    }
    std::vector<Polynomial> coefficients;
    for(auto& [power,value]:grouped) {
        (void)power;
        coefficients.push_back(std::move(value));
    }
    return coefficients;
}

std::optional<std::vector<bool>> graphPivots(Ring& ring,const Groebner& basis,
                                            std::optional<std::size_t> clock) {
    std::vector<bool> pivot(ring.ids.size(),false);
    std::vector<std::size_t> leadingAxes;
    for(const auto& equation:basis.generators) {
        const auto& [powers,coefficient]=*equation.rbegin();
        if(degree(powers)!=1||coefficient!=1)return {};
        const auto leading=static_cast<std::size_t>(std::find(powers.begin(),powers.end(),1)-powers.begin());
        if(pivot[leading]||(clock&&leading==*clock))return {};
        pivot[leading]=true;
        leadingAxes.push_back(leading);
    }
    for(std::size_t row=0;row<basis.generators.size();++row)
        for(auto term=std::next(basis.generators[row].rbegin());term!=basis.generators[row].rend();++term) {
            for(std::size_t axis=0;axis<pivot.size();++axis)
                if(pivot[axis]&&term->first[axis])return {};
            // A fixed-parameter relation must be independent of advancing time.
            if(clock&&leadingAxes[row]>*clock&&term->first[*clock])return {};
        }
    return pivot;
}

Groebner reducedJetBasis(Ring& ring,const std::vector<Polynomial>& seeds) {
    const auto raw=groebner(ring,seeds);
    std::vector<std::size_t> minimal;
    for(std::size_t i=0;i<raw.generators.size();++i) {
        const auto lead=raw.generators[i].rbegin()->first;
        bool redundant=false;
        for(std::size_t j=0;j<raw.generators.size()&&!redundant;++j) {
            const auto other=raw.generators[j].rbegin()->first;
            redundant=i!=j&&divides(other,lead)&&(other!=lead||j<i);
        }
        if(!redundant)minimal.push_back(i);
    }
    Groebner reduced;
    for(const auto index:minimal) {
        std::vector<Polynomial> divisors;
        for(const auto other:minimal)
            if(index!=other)divisors.push_back(raw.generators[other]);
        auto division=ring.divide(raw.generators[index],divisors);
        verifyCombination(ring,raw.generators[index],division.remainder,divisors,division.quotients);
        if(division.remainder.empty()||division.remainder.rbegin()->first!=raw.generators[index].rbegin()->first||
           division.remainder.rbegin()->second!=1)
            throw Error(4,"Reduced DAE jet basis did not preserve its leading monomial.");
        auto certificate=raw.certificates[index];
        std::size_t next=0;
        for(const auto other:minimal) {
            if(index==other)continue;
            const auto& quotient=division.quotients[next++];
            for(std::size_t i=0;i<certificate.size();++i)
                ring.addScaled(certificate[i],ring.multiply(quotient,raw.certificates[other][i]),{},-1);
        }
        verifyCombination(ring,division.remainder,ring.zero(),seeds,certificate);
        reduced.generators.push_back(std::move(division.remainder));
        reduced.certificates.push_back(std::move(certificate));
    }
    if(!differential_decomposition::included(ring,seeds,reduced))
        throw Error(4,"Reduced DAE jet basis did not generate every seed.");
    return reduced;
}

#include "symbolic_dae_rational_jet_graph.inc"

struct GraphClosure {
    std::vector<Polynomial> equations;
    Json certificate;
    bool complete=false,empty=false,rational=false,coupled=false;
    std::size_t rounds=0,freeVelocities=0;
};

GraphClosure closeJetGraph(Ring& base,const std::vector<Polynomial>& residuals,
                           const Polynomial& guard,std::size_t n,bool clocked,Texts& text) {
    auto coordinates=base.ids;
    for(std::size_t i=0;i<n;++i)std::swap(coordinates[i],coordinates[n+i]);
    Ring ring(base.context,{{"variables",coordinates},{"order","lex"}});
    const std::optional<std::size_t> clock=clocked?std::optional<std::size_t>(2*n):std::nullopt;
    auto field=std::vector<Polynomial>(coordinates.size(),ring.zero());
    for(std::size_t i=0;i<n;++i) {
        Monomial velocity{};
        velocity[i]=1;
        ring.addTerm(field[n+i],velocity,1);
    }
    if(clock)field[*clock]=ring.constant(1);
    auto seeds=std::vector<Polynomial>();
    for(const auto& equation:residuals)seeds.push_back(swapStateAndVelocity(ring,equation,n));
    const auto domain=swapStateAndVelocity(ring,guard,n);
    auto iterations=Json::array();
    GraphClosure result;
    const auto finish=[&](const char* outcome,bool complete) {
        result.complete=complete;
        result.certificate["status"]=outcome;
        result.certificate["jet_order"]=coordinates;
        result.certificate["rounds"]=std::move(iterations);
        return std::move(result);
    };
    for(;;++result.rounds) {
        auto localization=guardedJetBasis(ring,seeds,domain,text);
        const auto& generators=localization?localization->equations:seeds;
        const auto basis=reducedJetBasis(ring,generators);
        auto step=Json{{"generators",text.list(ring,generators)},{"basis",text.list(ring,basis.generators)}};
        if(localization) {
            if(!differential_decomposition::included(ring,seeds,basis))
                throw Error(4,"The guarded DAE jet basis does not retain every current seed.");
            step["domain_localization"]=std::move(localization->proof);
        }
        auto memberships=Json::array();
        for(const auto& row:basis.certificates)memberships.push_back(text.list(ring,row));
        step["basis_membership"]=std::move(memberships);
        const auto one=ring.constant(1);
        const auto unit=ring.divide(one,basis.generators);
        verifyCombination(ring,one,unit.remainder,basis.generators,unit.quotients);
        if(unit.remainder.empty()) {
            step["unit_membership"]=text.list(ring,unit.quotients);
            iterations.push_back(std::move(step));
            result.empty=true;
            return finish(localization?"empty_declared_domain":"inconsistent_prolongation",true);
        }

        std::vector<Polynomial> additions;
        auto checks=Json::array();
        const auto retain=[&](const Polynomial& equation,const Polynomial& consequence,const char* method) {
            checkJetBudget(consequence);
            const auto reduced=ring.divide(consequence,basis.generators);
            verifyCombination(ring,consequence,reduced.remainder,basis.generators,reduced.quotients);
            if(!reduced.remainder.empty()) {
                auto remainder=ring.monic(reduced.remainder);
                if(std::find(additions.begin(),additions.end(),remainder)==additions.end())
                    additions.push_back(std::move(remainder));
            }
            checks.push_back({{"method",method},{"equation",text.encode(ring,equation)},
                {"consequence",text.encode(ring,consequence)},{"remainder",text.encode(ring,reduced.remainder)},
                {"quotients",text.list(ring,reduced.quotients)}});
        };
        for(const auto& equation:basis.generators) {
            if(usesJet(equation,n))continue;
            retain(equation,lieDerivative(ring,equation,field),"state_tangency");
            if(clock&&!usesJet(equation,2*n)&&usesCoordinate(equation,*clock))
                for(const auto& coefficient:clockCoefficients(ring,equation,*clock))
                    retain(equation,coefficient,"fixed_parameter_clock_coefficient");
        }
        if(additions.empty()) {
            auto squareFree=Json::array();
            for(std::size_t row=0;row<basis.generators.size();++row) {
                const auto& equation=basis.generators[row];
                if(degree(equation.rbegin()->first)<2)continue;
                auto normalization=normalizeResidual(ring,equation,row,text);
                if(!normalization)continue;
                retain(equation,normalization->equation,"verified_square_free_consequence");
                squareFree.push_back(std::move(normalization->proof));
            }
            if(!squareFree.empty())step["square_free_basis_consequences"]=std::move(squareFree);
        }
        step["necessary_consequences"]=std::move(checks);
        if(!additions.empty()) {
            step["adjoined_remainders"]=text.list(ring,additions);
            iterations.push_back(std::move(step));
            if(result.rounds>=maxGraphClosureRounds||basis.generators.size()+additions.size()>maxGenerators)
                return finish("prolongation_limit",false);
            seeds=basis.generators;
            seeds.insert(seeds.end(),std::make_move_iterator(additions.begin()),std::make_move_iterator(additions.end()));
            continue;
        }
        const auto reducedGuard=ring.divide(domain,basis.generators);
        verifyCombination(ring,domain,reducedGuard.remainder,basis.generators,reducedGuard.quotients);
        step["domain_remainder"]=text.encode(ring,reducedGuard.remainder);
        step["domain_membership"]=text.list(ring,reducedGuard.quotients);
        iterations.push_back(std::move(step));
        if(reducedGuard.remainder.empty()) {
            result.empty=true;
            return finish("empty_declared_domain",true);
        }
        auto pivots=graphPivots(ring,basis,clock);
        if(!pivots) {
            auto proof=text;
            if(auto rationalGraph=rationalJetGraph(ring,basis,domain,clock,proof)) {
                result.certificate["rational_pivot_formulas"]=std::move(rationalGraph->formulas);
                pivots=std::move(rationalGraph->pivots);
                text=proof;
            } else if(auto coupled=coupledJetGraph(ring,basis,domain,n,clock,text)) {
                result.coupled=true;
                result.certificate["rational_pivot_formulas"]=std::move(coupled->stateFormulas);
                result.certificate["coupled_velocity_block"]=std::move(coupled->block);
                pivots=std::move(coupled->pivots);
            } else return finish("stabilized_basis_requires_nongraph_realization",false);
            result.rational=true;
        }

        for(const auto& equation:basis.generators)
            result.equations.push_back(swapStateAndVelocity(base,equation,n));
        auto free=Json::array();
        for(std::size_t i=0;i<n;++i)
            if(!(*pivots)[i]) {
                ++result.freeVelocities;
                free.push_back(ring.ids[i]);
            }
        result.certificate["free_velocity_symbols"]=std::move(free);
        result.certificate["realization"]=result.coupled?"coupled_rational_velocity_block":
            result.rational?"rational_graph_with_free_smooth_velocity_controls":
            "polynomial_graph_with_free_smooth_velocity_controls";
        return finish("stabilized_graph_verified",true);
    }
}

Json graphReport(Ring& base,const std::vector<Polynomial>& original,const std::vector<Polynomial>& normalized,
                 const Polynomial& guard,const Json& normalizations,std::size_t n,const std::string& time,
                 bool square,GraphClosure result,Texts& text) {
    auto values=Json::array(),components=Json::array();
    if(result.complete&&!result.empty) {
        auto equations=text.list(base,result.equations);
        if(equations.empty())equations.push_back("0");
        for(const auto& equation:equations) {
            values.push_back("1");
            values.push_back(equation);
        }
        components.push_back({{"index",1},{"equations",std::move(equations)}});
    }
    auto report=status(result.complete?"algebraic_certificate_verified":"partial",
        result.complete?"complete_for_declared_smooth_first_jet":"partial_first_jet_decomposition");
    if(!result.complete)report["execution"]="partial";
    report.update(Json{{"representation","prolonged_implicit_dae_first_jet_decomposition"},
        {"outcome",result.complete?(result.empty?"no_admissible_branch":"decomposed"):"partial_decomposition"},
        {"evidence","exact_jet_elimination_and_graph_tangency"},
        {"complete",result.complete?1:0},{"regular_complete",result.complete?1:0},
        {"component_count",components.size()},{"regular_component_count",0},{"singular_component_count",components.size()},
        {"singular_status",result.complete?(result.empty?"excluded":"resolved_by_jet_closure"):"unresolved"},
        {"singular_acceleration_checked",0},{"jet_graph_verified",result.complete&&!result.empty?1:0},
        {"jet_graph_kind",result.complete&&!result.empty?(result.rational?"rational":"polynomial"):"unavailable"},
        {"prolongation_rounds",result.rounds},{"free_velocity_count",result.freeVelocities},
        {"time_symbol",time},{"variables",base.ids},
        {"state_symbols",std::vector<std::string>(base.ids.begin(),base.ids.begin()+static_cast<std::ptrdiff_t>(n))},
        {"velocity_symbols",std::vector<std::string>(base.ids.begin()+static_cast<std::ptrdiff_t>(n),
                                                   base.ids.begin()+static_cast<std::ptrdiff_t>(2*n))},
        {"original_residuals",text.list(base,original)},{"normalized_residuals",text.list(base,normalized)},
        {"residual_normalizations",normalizations},{"jet_guard",text.encode(base,guard)},
        {"jet_closure_certificate",std::move(result.certificate)},{"components",std::move(components)},
        {"conditions",Json::array()},{"rows",values.size()/2},{"columns",2},{"entries",std::move(values)},
        {"text",result.complete?(result.empty?"Exact prolongations exclude every admissible smooth first jet.":
            "Every admissible first jet admits a local smooth solution on the verified prolonged jet graph."):
            "Exact prolongations give necessary conditions. They have not established a realizable jet graph."}});
    if(square) {
        // The prolongation route is selected for square systems only when the original tangent determinant is zero.
        report["velocity_jacobian_determinant"]="0";
        report["regular_domain_factor"]="0";
    }
    return report;
}
