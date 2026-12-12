// Included after the rational-function helpers in the exact polynomial kernel.
namespace differential_elimination {

bool usesCoordinate(const Polynomial& value,std::size_t coordinate) {
    return std::any_of(value.begin(),value.end(),[coordinate](const auto& term) {
        return term.first[coordinate]!=0;
    });
}

void checkJetBudget(const Polynomial& value) {
    if(value.size()>256||std::any_of(value.begin(),value.end(),[](const auto& term) {
        return degree(term.first)>24;
    }))throw Error(7,"A differential jet exceeds degree 24 or 256 terms.");
}

void retainNonzero(Ring& ring,Polynomial& product,const Polynomial& factor) {
    if(factor.empty())throw Error(2,"An exact source guard has an identically zero nonzero factor.");
    if(degree(factor.rbegin()->first)==0)return;
    const auto monic=ring.monic(factor);
    if(ring.divide(product,{monic}).remainder.empty())return;
    if(ring.divide(monic,{product}).remainder.empty())product=monic;
    else product=ring.multiply(product,monic);
    checkJetBudget(product);
}

Polynomial liftPolynomial(Ring& target,const Polynomial& source,std::size_t before,std::size_t count) {
    auto lifted=target.zero();
    for(const auto& [powers,coefficient]:source) {
        Monomial result{};
        std::copy_n(powers.begin(),count,result.begin()+static_cast<std::ptrdiff_t>(before));
        target.addTerm(lifted,result,coefficient);
    }
    return lifted;
}

RationalFunction power(ParameterField& field,RationalFunction base,unsigned exponent) {
    RationalFunction result{1,{}};
    for(;exponent;exponent/=2) {
        if(exponent%2)result=field.multiply(result,base);
        if(exponent>1)base=field.multiply(base,base);
    }
    return result;
}

Polynomial localizationEquation(Ring& target,const Polynomial& excluded,std::size_t coordinateCount) {
    auto relation=target.constant(-1);
    Monomial localizer{};
    localizer[0]=1;
    target.addScaled(relation,liftPolynomial(target,excluded,1,coordinateCount),localizer,1);
    return relation;
}

struct BranchIdeal {
    Ring ring;
    std::size_t offset,coordinateCount;
    std::vector<Polynomial> generators;
    Groebner basis;

    BranchIdeal(ScalarContext& context,std::vector<std::string> coordinates,std::size_t localizerOffset,
                const std::vector<Polynomial>& constraints,const Polynomial& excluded)
        :ring(context,{{"variables",coordinates},{"order","lex"}}),
         offset(localizerOffset),coordinateCount(coordinates.size()-offset) {
        for(const auto& constraint:constraints)
            generators.push_back(liftPolynomial(ring,constraint,offset,coordinateCount));
        if(offset)generators.push_back(localizationEquation(ring,excluded,coordinateCount));
        basis=groebner(ring,generators);
    }

    bool contains(const Polynomial& polynomial) {
        return ring.divide(liftPolynomial(ring,polynomial,offset,coordinateCount),basis.generators).remainder.empty();
    }
};

Json eliminate(ScalarContext& context,const Json& request) {
    const auto states=request.at("variables").get<std::vector<std::string>>();
    const auto time=request.value("time",std::string{});
    const auto parameters=request.value("parameters",std::vector<std::string>{});
    const auto inputs=request.value("input_jets",std::vector<std::string>{});
    const auto outputs=request.at("jets").get<std::vector<std::string>>();
    const auto columns=request.value("jet_columns",std::size_t{});
    const auto& entries=request.at("entries");
    if(context.complex()||context.approximate()||states.empty()||states.size()>5||columns<1||columns>4||
       outputs.empty()||outputs.size()>maxVariables||outputs.size()%columns!=0||outputs.size()/columns>2||
       inputs.size()>maxVariables||inputs.size()%columns!=0||inputs.size()/columns>2||
       parameters.size()>maxVariables||
       states.size()+static_cast<std::size_t>(!time.empty())+parameters.size()+inputs.size()+outputs.size()>maxVariables||
       !entries.is_array()||entries.size()!=states.size()+outputs.size()/columns)
        throw Error(1,"Supply 1..5 exact states, 1..2 observations, derivative orders 0..3 and at most eight total symbols.");
    std::vector<std::string> retained;
    if(!time.empty())retained.push_back(time);
    retained.insert(retained.end(),parameters.begin(),parameters.end());
    retained.insert(retained.end(),inputs.begin(),inputs.end());
    retained.insert(retained.end(),outputs.begin(),outputs.end());
    auto all=states;
    all.insert(all.end(),retained.begin(),retained.end());
    if(std::set<std::string>(all.begin(),all.end()).size()!=all.size())
        throw Error(1,"States, time, parameters, input jets and output jets must be distinct declared symbols.");

    auto baseIds=states;
    if(!time.empty())baseIds.push_back(time);
    baseIds.insert(baseIds.end(),parameters.begin(),parameters.end());
    baseIds.insert(baseIds.end(),inputs.begin(),inputs.end());
    Ring base(context,{{"variables",baseIds},{"order","lex"}});
    ParameterField field{base};
    auto excluded=base.constant(1);
    const auto inputStart=baseIds.size()-inputs.size();
    const auto checkBaseSupport=[&](const Polynomial& polynomial) {
        for(std::size_t i=0;i<inputs.size();++i)
            if(i%columns!=0&&usesCoordinate(polynomial,inputStart+i))
                throw Error(1,"Source equations and guards may use the input values but must not mention supplied input derivatives.");
    };
    std::vector<RationalFunction> dynamics, observations;
    for(std::size_t i=0;i<entries.size();++i) {
        const auto formula=base.fraction(base.graph(entries.at(i)));
        checkJetBudget(formula.numerator);
        checkJetBudget(formula.denominator);
        checkBaseSupport(formula.numerator);
        checkBaseSupport(formula.denominator);
        retainNonzero(base,excluded,formula.denominator);
        auto value=field.fromFraction(canonicalRationalFunction(base,formula));
        (i<states.size()?dynamics:observations).push_back(std::move(value));
    }

    std::vector<Polynomial> branchConstraints;
    if(request.contains("branch")) {
        const auto& supplied=request.at("branch");
        if(!supplied.is_array()||supplied.empty()||supplied.size()>4)
            throw Error(1,"Supply one to four polynomial branch equations written as expressions equal to zero.");
        branchConstraints=base.polynomials(supplied,4);
        for(const auto& polynomial:branchConstraints) {
            checkJetBudget(polynomial);
            for(std::size_t i=0;i<inputs.size();++i)
                if(usesCoordinate(polynomial,inputStart+i))
                    throw Error(1,"Invariant branch equations may depend on states, the clock and parameters only.");
        }
    }

    // Conditions created while parsing the original source are retained even
    // if a cancellation removes their factors from every jet denominator.
    auto domain=Json::array();
    const auto sourceConditions=context.conditions();
    for(const auto& condition:sourceConditions) {
        const auto source=context.source(condition.expression);
        const auto guard=base.fraction(expressionGraph(context,condition.expression));
        checkBaseSupport(guard.numerator);
        checkBaseSupport(guard.denominator);
        retainNonzero(base,excluded,guard.denominator);
        if(condition.relation=="nonzero"||condition.relation=="positive"||condition.relation=="branch")
            retainNonzero(base,excluded,guard.numerator);
        domain.push_back({{"relation",condition.relation},{"expression",source}});
    }
    if(context.approximate())throw Error(1,"Differential elimination requires exact rational source and guards.");

    std::vector<RationalFunction> inputDerivatives(inputs.size());
    for(std::size_t i=0;i<inputs.size();++i) {
        if(i%columns==columns-1)continue;
        Monomial x{};
        x[inputStart+i+1]=1;
        auto polynomial=base.zero();
        base.addTerm(polynomial,x,1);
        inputDerivatives[i]=field.fromFraction({std::move(polynomial),base.constant(1)});
    }
    const auto differentiate=[&](const RationalFunction& value) {
        auto result=time.empty()?RationalFunction{}:metric_geometry::derivative(field,value,states.size());
        for(std::size_t state=0;state<states.size();++state)
            result=field.add(result,field.multiply(metric_geometry::derivative(field,value,state),dynamics[state]));
        for(std::size_t i=0;i<inputs.size();++i)
            if(i%columns!=columns-1)
                result=field.add(result,field.multiply(metric_geometry::derivative(field,value,inputStart+i),inputDerivatives[i]));
        return result;
    };

    std::vector<RationalFunction> jetValues;
    for(auto value:observations) {
        for(std::size_t order=0;order<columns;++order) {
            const auto fraction=field.toFraction(value);
            checkJetBudget(fraction.numerator);
            checkJetBudget(fraction.denominator);
            retainNonzero(base,excluded,fraction.denominator);
            jetValues.push_back(value);
            if(order+1<columns)value=differentiate(value);
        }
    }

    std::vector<Polynomial> branchTangency;
    for(const auto& constraint:branchConstraints) {
        const auto expression=field.fromFraction({constraint,base.constant(1)});
        auto derivative=field.toFraction(differentiate(expression));
        checkJetBudget(derivative.numerator);
        checkJetBudget(derivative.denominator);
        retainNonzero(base,excluded,derivative.denominator);
        branchTangency.push_back(std::move(derivative.numerator));
    }

    const bool saturate=excluded!=base.constant(1);
    const std::size_t offset=saturate?1:0;
    if(all.size()+offset>maxVariables)
        throw Error(7,"Rational differential elimination needs one extra symbol for denominator localization.");
    if(saturate) {
        std::string auxiliary="__jet_localizer";
        while(std::find(all.begin(),all.end(),auxiliary)!=all.end())auxiliary+='_';
        all.insert(all.begin(),std::move(auxiliary));
    }
    std::optional<BranchIdeal> branch;
    bool emptyBranch=false;
    if(!branchConstraints.empty()) {
        const auto end=all.begin()+static_cast<std::ptrdiff_t>(offset+baseIds.size());
        branch.emplace(context,std::vector<std::string>(all.begin(),end),offset,branchConstraints,excluded);
        emptyBranch=branch->contains(base.constant(1));
        if(!emptyBranch)
            for(const auto& numerator:branchTangency)
                if(!branch->contains(numerator))
                    throw Error(1,"The supplied polynomial ideal did not pass exact branch invariance verification.");
    }
    Ring target(context,{{"variables",all},{"order","lex"}});
    const auto outputStart=offset+baseIds.size();
    std::vector<Polynomial> defining;
    for(std::size_t i=0;i<jetValues.size();++i) {
        const auto fraction=field.toFraction(jetValues[i]);
        auto relation=target.zero();
        Monomial output{};
        output[outputStart+i]=1;
        target.addScaled(relation,liftPolynomial(target,fraction.denominator,offset,baseIds.size()),output,1);
        target.addScaled(relation,liftPolynomial(target,fraction.numerator,offset,baseIds.size()),{},-1);
        defining.push_back(std::move(relation));
    }
    for(const auto& polynomial:branchConstraints)
        defining.push_back(liftPolynomial(target,polynomial,offset,baseIds.size()));
    if(saturate)defining.push_back(localizationEquation(target,excluded,baseIds.size()));
    const auto basis=emptyBranch?Groebner{}:groebner(target,defining);
    const auto eliminated=states.size()+offset;
    const auto substituteJets=[&](const Polynomial& relation) {
        RationalFunction residual;
        for(const auto& [powers,coefficient]:relation) {
            Monomial baseMonomial{};
            std::copy_n(powers.begin()+static_cast<std::ptrdiff_t>(offset),baseIds.size(),baseMonomial.begin());
            auto monomial=base.zero();
            base.addTerm(monomial,baseMonomial,coefficient);
            auto term=field.fromFraction({std::move(monomial),base.constant(1)});
            for(std::size_t j=0;j<jetValues.size();++j) {
                if(powers[outputStart+j]==0)continue;
                term=field.multiply(term,power(field,jetValues[j],powers[outputStart+j]));
            }
            residual=field.add(residual,term);
        }
        return residual;
    };
    const auto vanishesOnDeclaredDomain=[&](const auto& residual) {
        return residual.numerator.empty()||(branch&&branch->contains(residual.numerator));
    };

    std::vector<Polynomial> relations;
    auto certificates=Json::array();
    std::size_t bytes=0;
    const auto pack=[&](const std::vector<Polynomial>& polynomials) {
        auto packed=Json::array();
        for(const auto& polynomial:polynomials) {
            auto text=target.source(polynomial);
            bytes+=text.size();
            if(bytes>1048576)throw Error(7,"The differential elimination certificate exceeds its size allowance.");
            packed.push_back(std::move(text));
        }
        return packed;
    };
    for(std::size_t row=0;row<basis.generators.size();++row) {
        const auto& polynomial=basis.generators[row];
        bool hidden=false;
        for(std::size_t i=0;i<eliminated&&!hidden;++i)hidden=usesCoordinate(polynomial,i);
        if(hidden||std::find(relations.begin(),relations.end(),polynomial)!=relations.end())continue;
        if(!vanishesOnDeclaredDomain(field.toFraction(substituteJets(polynomial))))
            throw Error(4,"A projected jet identity failed exact substitution on the specified domain.");
        relations.push_back(polynomial);
        certificates.push_back(pack(basis.certificates[row]));
    }
    auto report=status("algebraic_certificate_verified","complete_for_declared_finite_jet_ideal");
    report["entries"]=pack(relations);
    report["rows"]=relations.size();
    report["columns"]=1;
    report["outcome"]=emptyBranch?"no_admissible_branch":
        (relations.empty()?"no_relation_at_declared_order":"certified_relations");
    report["evidence"]=!branch?"exact_substitution_checked":
        (emptyBranch?"exact_localized_unit_ideal":"exact_branch_invariance_and_substitution_checked");
    report["branch_status"]=!branch?"full_domain":
        (emptyBranch?"incompatible_domain":"verified_invariant_branch");
    report["branch_constraint_count"]=branchConstraints.size();
    report["branch_conditions"]=Json::array();
    if(branch) {
        for(const auto& constraint:branchConstraints)
            report["branch_conditions"].push_back({{"relation","zero"},{"expression",base.source(constraint)}});
        report["localized_branch_generators"]=pack(branch->generators);
        report["localized_branch_basis"]=pack(branch->basis.generators);
        auto proof=Json::array();
        for(const auto& membership:branch->basis.certificates)proof.push_back(pack(membership));
        report["localized_branch_basis_membership"]=std::move(proof);
        std::vector<Polynomial> liftedTangency;
        for(const auto& derivative:branchTangency)
            liftedTangency.push_back(liftPolynomial(target,derivative,offset,baseIds.size()));
        report["branch_lie_derivative_numerators"]=pack(liftedTangency);
    }
    auto checked=Json::array();
    std::size_t verifiedCount=0,nonzeroCount=0;
    if(request.contains("verify_relations")) {
        const auto& proposed=request.at("verify_relations");
        if(!proposed.is_array()||proposed.empty()||proposed.size()>4)
            throw Error(1,"Supply one to four exact polynomial output relations to check.");
        const auto originalConditions=context.conditions().size();
        const auto candidates=target.polynomials(proposed,4);
        if(context.approximate()||context.complex()||context.conditions().size()!=originalConditions)
            throw Error(1,"A proposed relation must be an exact real polynomial without new domain restrictions.");
        for(const auto& candidate:candidates) {
            checkJetBudget(candidate);
            for(std::size_t coordinate=0;coordinate<eliminated;++coordinate)
                if(usesCoordinate(candidate,coordinate))
                    throw Error(1,"A proposed relation may use the retained clock, parameters and input/output jets only.");
            auto record=Json{{"relation",pack({candidate}).at(0)}};
            if(emptyBranch) {
                record["status"]="no_admissible_branch";
            } else {
                const auto residual=field.toFraction(substituteJets(candidate));
                checkJetBudget(residual.numerator);
                checkJetBudget(residual.denominator);
                const bool zero=vanishesOnDeclaredDomain(residual);
                if(zero)++verifiedCount;
                else ++nonzeroCount;
                record["status"]=zero?"verified_identity":"nonzero_algebraic_residual";
                record["residual_numerator"]=pack({liftPolynomial(target,residual.numerator,offset,baseIds.size())}).at(0);
                record["residual_denominator"]=pack({liftPolynomial(target,residual.denominator,offset,baseIds.size())}).at(0);
            }
            checked.push_back(std::move(record));
        }
    }
    report["time_symbol"]=time;
    report["checked_relations"]=std::move(checked);
    report["verified_relation_count"]=verifiedCount;
    report["nonzero_residual_count"]=nonzeroCount;
    report["derivative_order"]=columns-1;
    report["relation_count"]=relations.size();
    report["retained_variables"]=std::move(retained);
    report["jet_variables"]=outputs;
    report["input_jets"]=inputs;
    report["domain_conditions"]=std::move(domain);
    report["localization_factor"]=base.source(excluded);
    report["defining_generators"]=pack(defining);
    report["membership_certificates"]=std::move(certificates);
    report["conditions"]=Json::array();
    report["projection_scope"]="The projected finite jet ideal describes algebraic equalities. A jet satisfying these equalities need not be realized by an admissible real trajectory.";
    if(saturate)report["localizer_variable"]=all.front();
    return report;
}
} // namespace differential_elimination
