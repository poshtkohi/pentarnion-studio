// Decompose the regular part of a first-order polynomial DAE in its first jet.
namespace dae_decomposition {

using differential_decomposition::Texts;
using differential_elimination::checkJetBudget;
using differential_elimination::liftPolynomial;
using differential_elimination::usesCoordinate;

using Matrix=std::vector<std::vector<Polynomial>>;

Polynomial determinant(Ring& ring,const Matrix& matrix) {
    const auto n=matrix.size();
    if(!n)return ring.constant(1);
    std::vector<std::size_t> order(n);
    std::iota(order.begin(),order.end(),std::size_t{0});
    auto result=ring.zero();
    do {
        auto product=ring.constant(1);
        unsigned inversions=0;
        for(std::size_t row=0;row<n;++row) {
            product=ring.multiply(product,matrix[row][order[row]]);
            for(std::size_t before=0;before<row;++before)
                if(order[before]>order[row])++inversions;
        }
        ring.addScaled(result,product,{},inversions%2?-1:1);
    } while(std::next_permutation(order.begin(),order.end()));
    checkJetBudget(result);
    return result;
}

std::string uniqueCoordinate(const std::vector<std::string>& variables,std::string name) {
    while(std::find(variables.begin(),variables.end(),name)!=variables.end())name+='_';
    return name;
}

std::optional<differential_decomposition::SeedReplacement> normalizeResidual(
        Ring& ring,const Polynomial& polynomial,std::size_t index,Texts& text) {
    using differential_decomposition::replaceRepeatedSeed;
    if(ring.ids.size()<=4||polynomial.size()<=1)return replaceRepeatedSeed(ring,polynomial,index,text);
    std::vector<std::size_t> axes;
    std::vector<std::string> variables;
    for(std::size_t i=0;i<ring.ids.size();++i)
        if(usesCoordinate(polynomial,i)) {
            axes.push_back(i);
            variables.push_back(ring.ids[i]);
        }
    if(axes.size()>4)return {};
    Ring reduced(ring.context,{{"variables",variables},{"order","lex"}});
    auto compact=reduced.zero();
    for(const auto& [powers,coefficient]:polynomial) {
        Monomial term{};
        for(std::size_t i=0;i<axes.size();++i)term[i]=powers[axes[i]];
        reduced.addTerm(compact,term,coefficient);
    }
    auto normalized=replaceRepeatedSeed(reduced,compact,index,text);
    if(normalized) {
        auto lifted=ring.zero();
        for(const auto& [powers,coefficient]:normalized->equation) {
            Monomial term{};
            for(std::size_t i=0;i<axes.size();++i)term[axes[i]]=powers[i];
            ring.addTerm(lifted,term,coefficient);
        }
        normalized->equation=std::move(lifted);
    }
    return normalized;
}

#include "symbolic_dae_jet_graph.inc"

struct Singular {
    bool excluded=false,accelerationChecked=false;
    Json proof=Json::object();
    std::vector<Polynomial> projected;
};

Singular singularConsistency(Ring& base,const std::vector<Polynomial>& equations,
                             const Polynomial& delta,const Polynomial& guard,
                             const Matrix& jacobian,const std::vector<Polynomial>& horizontal,
                             const std::vector<Polynomial>& cramer,Texts& text) {
    const auto count=base.ids.size();
    const auto localizers=static_cast<std::size_t>(guard!=base.constant(1));
    const auto accelerations=count+localizers+jacobian.size()<=maxVariables?jacobian.size():0;
    std::vector<std::string> variables=base.ids;
    for(std::size_t i=0;i<accelerations;++i)
        variables.push_back(uniqueCoordinate(variables,"__dae_acceleration_"+std::to_string(i+1)));
    if(localizers)variables.push_back(uniqueCoordinate(variables,"__dae_inverse"));
    std::rotate(variables.begin(),variables.begin()+static_cast<std::ptrdiff_t>(count),variables.end());
    auto offset=localizers+accelerations;
    Ring lifted(base.context,{{"variables",variables},{"order","lex"}});
    const auto lift=[&](const Polynomial& value){return liftPolynomial(lifted,value,offset,count);};
    std::vector<Polynomial> seeds;
    for(const auto& equation:equations)seeds.push_back(lift(equation));
    if(!delta.empty())seeds.push_back(lift(delta));
    if(localizers) {
        auto inverseEquation=lifted.constant(-1);
        Monomial inverse{};
        inverse[accelerations]=1;
        lifted.addScaled(inverseEquation,lift(guard),inverse,1);
        seeds.push_back(std::move(inverseEquation));
    }
    if(accelerations) {
        for(std::size_t row=0;row<jacobian.size();++row) {
            auto equation=lift(horizontal[row]);
            for(std::size_t col=0;col<accelerations;++col) {
                Monomial acceleration{};
                acceleration[col]=1;
                lifted.addScaled(equation,lift(jacobian[row][col]),acceleration,1);
            }
            checkJetBudget(equation);
            seeds.push_back(std::move(equation));
        }
    } else {
        // A solvable singular linear system makes every square Cramer minor zero.
        for(const auto& minor:cramer)
            if(!minor.empty())seeds.push_back(lift(minor));
    }
    const auto basis=groebner(lifted,seeds);
    const auto one=lifted.constant(1);
    const auto unit=lifted.divide(one,basis.generators);
    verifyCombination(lifted,one,unit.remainder,basis.generators,unit.quotients);

    Singular result;
    result.excluded=unit.remainder.empty();
    result.accelerationChecked=accelerations!=0;
    result.proof={{"variables",variables},{"generators",text.list(lifted,seeds)},
        {"localized_basis",text.list(lifted,basis.generators)},
        {"test",accelerations?"explicit_acceleration_equations":"necessary_cramer_minors"}};
    auto membership=Json::array();
    for(const auto& row:basis.certificates)membership.push_back(text.list(lifted,row));
    result.proof["localized_basis_membership"]=std::move(membership);
    if(result.excluded) {
        result.proof["unit_membership"]=text.list(lifted,unit.quotients);
    } else {
        std::vector<Polynomial> projected;
        for(const auto& g:basis.generators) {
            bool retained=true;
            for(std::size_t i=0;i<offset&&retained;++i)retained=!usesCoordinate(g,i);
            if(retained)projected.push_back(differential_decomposition::project(base,g,offset));
        }
        result.proof["necessary_projected_equations"]=text.list(base,projected);
        result.projected=std::move(projected);
    }
    return result;
}

#include "symbolic_dae_singular_strata.inc"

Json compute(ScalarContext& context,const Json& request) {
    const auto states=request.at("variables").get<std::vector<std::string>>();
    const auto velocities=request.at("velocities").get<std::vector<std::string>>();
    const auto time=request.value("time",std::string{});
    const auto parameters=request.value("parameters",std::vector<std::string>{});
    auto coordinates=states;
    coordinates.insert(coordinates.end(),velocities.begin(),velocities.end());
    if(!time.empty())coordinates.push_back(time);
    coordinates.insert(coordinates.end(),parameters.begin(),parameters.end());
    const auto n=states.size();
    const auto& entries=request.at("entries");
    if(context.complex()||context.approximate()||!n||velocities.size()!=n||coordinates.size()>=maxVariables||
       !entries.is_array()||entries.empty()||entries.size()>12||
       std::set<std::string>(coordinates.begin(),coordinates.end()).size()!=coordinates.size())
        throw Error(1,"Supply one to twelve polynomial residuals, distinct first-derivative symbols, and at most seven state, velocity, clock and parameter symbols in total.");

    Ring base(context,{{"variables",coordinates},{"order","lex"}});
    const auto original=base.polynomials(entries,12);
    const auto nonzero=base.polynomials(request.value("nonzero",Json::array()),4);
    for(const auto& equation:original)checkJetBudget(equation);
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"Use unconditional exact rational polynomial residuals and give domain restrictions separately with nonzero.");

    std::vector<Polynomial> horizontalField(2*n,base.zero());
    for(std::size_t i=0;i<n;++i) {
        Monomial velocity{};
        velocity[n+i]=1;
        base.addTerm(horizontalField[i],velocity,1);
    }
    if(!time.empty())horizontalField.push_back(base.constant(1));
    Texts text;
    auto normalized=original;
    auto normalizations=Json::array();
    for(std::size_t row=0;row<original.size();++row) {
        auto replacement=normalizeResidual(base,original[row],row,text);
        if(replacement) {
            normalized[row]=std::move(replacement->equation);
            normalizations.push_back(std::move(replacement->proof));
        }
    }
    auto guard=base.constant(1);
    const bool impossible=std::any_of(nonzero.begin(),nonzero.end(),[](const auto& value){return value.empty();});
    if(!impossible)
        for(const auto& condition:nonzero)
            differential_elimination::retainNonzero(base,guard,condition);
    else guard=base.zero();
    if(original.size()!=n) {
        auto graph=closeJetGraph(base,normalized,guard,n,!time.empty(),text);
        return graphReport(base,original,normalized,guard,normalizations,n,time,false,std::move(graph),text);
    }
    auto seeds=normalized;
    std::vector<Polynomial> tangent;
    auto differentiated=Json::array();
    for(std::size_t row=0;row<n;++row) {
        const auto& equation=normalized[row];
        bool algebraic=true;
        for(std::size_t j=0;j<n&&algebraic;++j)algebraic=!usesCoordinate(equation,n+j);
        if(algebraic) {
            auto derivative=lieDerivative(base,equation,horizontalField);
            checkJetBudget(derivative);
            tangent.push_back(derivative);
            if(std::find(seeds.begin(),seeds.end(),derivative)==seeds.end())seeds.push_back(std::move(derivative));
            differentiated.push_back(row+1);
        } else tangent.push_back(equation);
    }

    Matrix jacobian(n);
    std::vector<Polynomial> horizontal;
    for(std::size_t row=0;row<n;++row) {
        for(std::size_t col=0;col<n;++col)
            jacobian[row].push_back(base.derivative(tangent[row],n+col));
        horizontal.push_back(lieDerivative(base,tangent[row],horizontalField));
        checkJetBudget(horizontal.back());
    }
    const auto delta=determinant(base,jacobian);
    if(delta.empty()&&!impossible) {
        // The regular chart is empty. Try the more general elimination proof before returning necessary singular conditions.
        Texts graphText=text;
        try {
            auto graph=closeJetGraph(base,normalized,guard,n,!time.empty(),graphText);
            if(graph.complete)
                return graphReport(base,original,normalized,guard,normalizations,n,time,true,std::move(graph),graphText);
        } catch(const Error& failure) {
            if(failure.status!=7)throw;
        }
    }
    auto regularDomain=base.multiply(guard,delta);
    checkJetBudget(regularDomain);

    // The column-replacement determinants are acceleration numerators on
    // the regular domain, and necessary zero minors on the singular domain.
    const auto minusOne=base.constant(-1);
    std::vector<Polynomial> acceleration;
    for(std::size_t col=0;col<n;++col) {
        auto replaced=jacobian;
        for(std::size_t row=0;row<n;++row)
            replaced[row][col]=base.multiply(minusOne,horizontal[row]);
        acceleration.push_back(determinant(base,replaced));
    }
    auto regular=Json::object();
    std::vector<differential_decomposition::Prime> primes;
    bool regularComplete=true;
    const bool hasRegularDomain=!regularDomain.empty();
    if(hasRegularDomain) {
        for(std::size_t row=0;row<n;++row) {
            auto identity=base.multiply(delta,horizontal[row]);
            for(std::size_t col=0;col<n;++col)
                base.addScaled(identity,base.multiply(jacobian[row][col],acceleration[col]),{},1);
            if(!identity.empty())throw Error(4,"The exact DAE acceleration identity failed verification.");
        }

        auto field=horizontalField;
        for(std::size_t col=0;col<n;++col)field[n+col]=acceleration[col];
        for(std::size_t col=0;col<field.size();++col)
            field[col]=base.multiply(field[col],col>=n&&col<2*n?guard:regularDomain);
        auto extended=coordinates;
        if(regularDomain!=base.constant(1))
            extended.insert(extended.begin(),uniqueCoordinate(coordinates,"__dae_inverse"));
        Ring localized(context,{{"variables",extended},{"order","lex"}});
        try {
            const auto closed=differential_decomposition::close(base,localized,seeds,regularDomain,field,0,text);
            if(!closed.closed)throw Error(4,"The verified regular DAE failed first-jet invariance.");
            regular=closed.certificate;
            if(!closed.empty) {
                const auto refinement=differential_decomposition::refineOrdinary(
                    base,localized,closed,regularDomain,field,1,text);
                regular["primary_refinement"]=refinement.certificate;
                regularComplete=refinement.complete;
                primes=refinement.primes;
            }
        } catch(const Error& failure) {
            if(failure.status!=7)throw;
            regularComplete=false;
            regular={{"status","resource_limit"},{"message",failure.what()}};
        }
    } else regular["status"]="empty_regular_domain";

    Singular singular;
    if(impossible) {
        singular.excluded=true;
        singular.proof["status"]="identically_zero_explicit_inequation";
    } else {
        try {singular=singularConsistency(base,seeds,delta,guard,jacobian,horizontal,acceleration,text);}
        catch(const Error& failure) {
            if(failure.status!=7)throw;
            singular.proof={{"status","resource_limit"},{"message",failure.what()}};
        }
    }
    SingularCover cover;
    if(!singular.excluded) {
        auto coverText=text;
        try {
            cover=coverSingularJets(base,singular,primes,delta,guard,acceleration,horizontalField,!time.empty(),coverText);
            text=coverText;
        } catch(const Error& failure) {
            if(failure.status!=7)throw;
            cover.proof={{"status","resource_limit"},{"message",failure.what()}};
        }
    }
    singular.proof["realization_cover"]=std::move(cover.proof);
    auto values=Json::array();
    auto components=Json::array();
    const auto append=[&](const std::vector<Polynomial>& branch,const char* stratum,std::string_view method) {
        const auto index=components.size()+1;
        auto equations=text.list(base,branch);
        if(equations.empty())equations.push_back("0");
        for(const auto& equation:equations) {
            values.push_back(std::to_string(index));
            values.push_back(equation);
        }
        components.push_back({{"index",index},{"equations",std::move(equations)},
                              {"stratum",stratum},{"realization",method}});
    };
    for(const auto& prime:primes)append(prime.equations,"regular","regular_rational_first_jet");
    for(const auto& leaf:cover.leaves)append(leaf.equations,"singular",leaf.method);
    const bool singularComplete=singular.excluded||cover.complete;
    const bool complete=regularComplete&&singularComplete;
    auto report=status(complete?"algebraic_certificate_verified":"partial",
                       complete?"complete_for_declared_smooth_first_jet":"partial_first_jet_decomposition");
    if(!complete)report["execution"]="partial";
    report.update(Json{{"representation","localized_implicit_dae_first_jet_decomposition"},
        {"outcome",complete?(components.empty()?"no_admissible_branch":"decomposed"):"partial_decomposition"},
        {"evidence","exact_regular_tangency_singular_consistency_and_realization"},
        {"complete",complete?1:0},{"regular_complete",regularComplete?1:0},{"component_count",components.size()},
        {"regular_component_count",primes.size()},{"singular_component_count",cover.leaves.size()},
        {"singular_status",singularComplete?(cover.leaves.empty()?"excluded":"resolved_by_stratification"):"unresolved"},
        {"singular_acceleration_checked",singular.accelerationChecked?1:0},
        {"time_symbol",time},{"variables",coordinates},{"state_symbols",states},{"velocity_symbols",velocities},
        {"original_residuals",text.list(base,original)},{"normalized_residuals",text.list(base,normalized)},
        {"residual_normalizations",std::move(normalizations)},{"tangent_equations",text.list(base,tangent)},
        {"differentiated_residuals",std::move(differentiated)},{"regular_certificate",std::move(regular)},
        {"singular_certificate",std::move(singular.proof)},{"components",std::move(components)},
        {"velocity_jacobian_determinant",text.encode(base,delta)},
        {"regular_domain_factor",text.encode(base,regularDomain)},
        {"acceleration_numerators",hasRegularDomain?text.list(base,acceleration):Json::array()},
        {"conditions",Json::array()},
        {"rows",values.size()/2},{"columns",2},{"entries",std::move(values)},
        {"text",complete?"All admissible smooth first jets are covered by verified local realization certificates.":
            "Resolved regular and singular branches have exact certificates. Other candidate jets remain unresolved."}});
    return report;
}

} // namespace dae_decomposition
