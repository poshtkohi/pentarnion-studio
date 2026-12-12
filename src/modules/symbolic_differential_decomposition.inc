namespace differential_decomposition {

using differential_elimination::checkJetBudget;
using differential_elimination::liftPolynomial;
using differential_elimination::localizationEquation;
using differential_elimination::retainNonzero;
using differential_elimination::usesCoordinate;

constexpr std::size_t maxFactors=12;
constexpr std::size_t maxEquations=12;
constexpr std::size_t maxControlFields=4;
constexpr std::size_t maxCertificateBytes=1'048'576;

struct Texts {
    std::size_t bytes=0;

    void account(std::size_t size) {
        if(size>maxCertificateBytes-bytes)
            throw Error(7,"The differential ideal certificates exceed their size allowance.");
        bytes+=size;
    }

    std::string encode(Ring& ring,const Polynomial& equation) {
        auto value=ring.source(equation);
        account(value.size());
        return value;
    }

    Json list(Ring& ring,const std::vector<Polynomial>& equations) {
        auto result=Json::array();
        for(const auto& equation:equations)result.push_back(encode(ring,equation));
        return result;
    }
};

struct Closure {
    std::vector<Polynomial> projected;
    Json certificate;
    bool closed=false,empty=false;
};

Polynomial project(Ring& base,const Polynomial& value,std::size_t offset) {
    auto result=base.zero();
    for(const auto& [powers,coefficient]:value) {
        Monomial monomial{};
        std::copy_n(powers.begin()+static_cast<std::ptrdiff_t>(offset),base.ids.size(),monomial.begin());
        base.addTerm(result,monomial,coefficient);
    }
    return result;
}

using Derivations=std::span<const std::vector<Polynomial>>;

Closure closeJoint(Ring& base,Ring& localized,std::vector<Polynomial> equations,const Polynomial& excluded,
                   Derivations fields,std::size_t limit,Texts& text) {
    const auto offset=localized.ids.size()-base.ids.size();
    auto prolongations=Json::array();
    for(std::size_t round=0;;++round) {
        std::vector<Polynomial> generators;
        for(const auto& polynomial:equations)
            generators.push_back(liftPolynomial(localized,polynomial,offset,base.ids.size()));
        if(offset)generators.push_back(localizationEquation(localized,excluded,base.ids.size()));
        const auto basis=groebner(localized,generators);
        const auto one=localized.constant(1);
        const auto unit=localized.divide(one,basis.generators);
        verifyCombination(localized,one,unit.remainder,basis.generators,unit.quotients);
        const bool empty=unit.remainder.empty();

        std::vector<Polynomial> additions;
        auto derivatives=Json::array();
        if(!empty)
            for(const auto& equation:equations) {
                if(equation.empty())continue;
                for(std::size_t field=0;field<fields.size();++field) {
                    const auto numerator=lieDerivative(base,equation,fields[field]);
                    checkJetBudget(numerator);
                    const auto lifted=liftPolynomial(localized,numerator,offset,base.ids.size());
                    const auto divided=localized.divide(lifted,basis.generators);
                    verifyCombination(localized,lifted,divided.remainder,basis.generators,divided.quotients);
                    if(!divided.remainder.empty()) {
                        const auto candidate=base.monic(numerator);
                        if(std::find(additions.begin(),additions.end(),candidate)==additions.end()) {
                            additions.push_back(candidate);
                            if(round<limit) {
                                auto trace=Json{{"round",round+1},{"differentiated",text.encode(base,equation)},
                                    {"scaled_derivative",text.encode(base,numerator)},
                                    {"adjoined",text.encode(base,candidate)}};
                                if(fields.size()>1)trace["derivation"]=field+1;
                                prolongations.push_back(std::move(trace));
                            }
                        }
                    }
                    if(additions.empty()||round==limit) {
                        auto trace=Json{{"scaled_derivative",text.encode(localized,lifted)},
                            {"remainder",text.encode(localized,divided.remainder)},
                            {"quotients",text.list(localized,divided.quotients)}};
                        if(fields.size()>1) {
                            trace["derivation"]=field+1;
                            trace["differentiated"]=text.encode(base,equation);
                        }
                        derivatives.push_back(std::move(trace));
                    }
                }
            }
        if(empty||additions.empty()||round==limit) {
            Closure result;
            result.empty=empty;
            result.closed=empty||additions.empty();
            if(!empty)
                for(const auto& generator:basis.generators)
                    if(!offset||!usesCoordinate(generator,0))
                        result.projected.push_back(project(base,generator,offset));
            auto memberships=Json::array();
            for(const auto& row:basis.certificates)memberships.push_back(text.list(localized,row));
            result.certificate={{"rounds",round},{"differentially_closed",result.closed},
                {"defining_generators",text.list(localized,generators)},
                {"localized_basis",text.list(localized,basis.generators)},
                {"localized_basis_membership",std::move(memberships)},
                {"closure_checks",std::move(derivatives)},{"prolongations",std::move(prolongations)}};
            if(empty)result.certificate["unit_membership"]=text.list(localized,unit.quotients);
            return result;
        }
        if(equations.size()+additions.size()>maxEquations)
            throw Error(7,"Differential closure exceeded its generator allowance.");
        equations.insert(equations.end(),std::make_move_iterator(additions.begin()),std::make_move_iterator(additions.end()));
    }
}

struct AffinePrincipal {
    std::vector<Polynomial> linear;
    Polynomial residual;
    bool available=false;
};

AffinePrincipal recognize(Ring& ring,const std::vector<Polynomial>& projected) {
    AffinePrincipal analysis{{},ring.zero(),false};
    for(const auto& equation:projected)
        if(std::all_of(equation.begin(),equation.end(),[](const auto& term){return degree(term.first)<=1;}))
            analysis.linear.push_back(equation);
    const auto linearBasis=groebner(ring,analysis.linear);
    std::vector<Polynomial> residuals;
    for(const auto& equation:projected) {
        const auto reduced=ring.divide(equation,linearBasis.generators);
        verifyCombination(ring,equation,reduced.remainder,linearBasis.generators,reduced.quotients);
        if(!reduced.remainder.empty())residuals.push_back(ring.monic(reduced.remainder));
    }
    if(residuals.empty()) {
        analysis.available=true;
        return analysis;
    }
    // The first reduced polynomial of least degree is the only principal
    // candidate needed for this sufficient test in the free coordinates.
    analysis.residual=*std::min_element(residuals.begin(),residuals.end(),[](const auto& a,const auto& b) {
        return degree(a.rbegin()->first)<degree(b.rbegin()->first);
    });
    if(constantPolynomial(analysis.residual))throw Error(4,"The saturated ideal unexpectedly contains a unit.");
    for(const auto& residual:residuals) {
        const auto reduced=ring.divide(residual,{analysis.residual});
        verifyCombination(ring,residual,reduced.remainder,{analysis.residual},reduced.quotients);
        if(!reduced.remainder.empty())return analysis;
    }
    analysis.available=true;
    return analysis;
}

std::vector<PolynomialFactor> factors(Ring& ring,const Polynomial& polynomial) {
    if(constantPolynomial(polynomial))return {};
    requireBoundedFactorInput(ring,polynomial,6);
    const auto leading=polynomial.rbegin()->second;
    auto parts=factorWithFlint(ring,polynomial,false);
    if(parts.size()>maxFactors)throw Error(7,"Differential decomposition exceeds its factor-count allowance.");
    std::sort(parts.begin(),parts.end(),[](const auto& a,const auto& b){return a.value<b.value;});
    auto rebuilt=ring.constant(leading);
    for(std::size_t i=0;i<parts.size();++i) {
        ring.context.tick();
        if(i&&parts[i].value==parts[i-1].value)
            throw Error(4,"Differential decomposition received duplicate irreducible factors.");
        rebuilt=ring.multiply(rebuilt,ring.power(parts[i].value,parts[i].multiplicity));
    }
    if(rebuilt!=polynomial)throw Error(4,"The exact differential branch factor product disagrees with its source.");
    return parts;
}

struct SeedReplacement {
    Polynomial equation;
    Json proof;
};

std::optional<SeedReplacement> replaceRepeatedSeed(Ring& ring,const Polynomial& source,
                                                     std::size_t index,Texts& text) {
    if(constantPolynomial(source))return {};
    std::vector<PolynomialFactor> parts;
    std::string method;
    if(source.size()==1) {
        const auto& exponents=source.begin()->first;
        if(std::none_of(exponents.begin(),exponents.end(),[](auto power){return power>1;}))return {};
        method="exact_monomial";
        for(std::size_t axis=0;axis<ring.ids.size();++axis)if(exponents[axis]) {
            Monomial variable{};
            variable[axis]=1;
            auto factor=ring.zero();
            ring.addTerm(factor,variable,1);
            parts.push_back({std::move(factor),exponents[axis]});
        }
    } else {
#ifdef PENTA_HAVE_FLINT
        try {
            requireBoundedFactorInput(ring,source,6);
            parts=factorWithFlint(ring,source,true);
            method="verified_square_free_factors";
        } catch(const Error& error) {
            if(error.status!=7)throw;
            return {};
        }
#else
        return {};
#endif
    }
    if(std::none_of(parts.begin(),parts.end(),[](const auto& part){return part.multiplicity>1;}))return {};
    auto replacement=ring.constant(1);
    auto rebuilt=ring.constant(source.rbegin()->second);
    try {
        for(const auto& part:parts) {
            replacement=ring.multiply(replacement,part.value);
            rebuilt=ring.multiply(rebuilt,ring.power(part.value,part.multiplicity));
        }
    } catch(const Error& error) {
        if(error.status!=7)throw;
        return {};
    }
    if(rebuilt!=source)
        throw Error(4,"The exact seed factor powers did not reconstruct the original constraint.");
    auto factors=Json::array();
    for(const auto& part:parts)
        factors.push_back({{"factor",text.encode(ring,part.value)},{"multiplicity",part.multiplicity}});
    auto proof=Json{{"constraint_index",index+1},{"method",std::move(method)},
        {"source",text.encode(ring,source)},{"square_free_seed",text.encode(ring,replacement)},
        {"unit",source.rbegin()->second.str()},{"factor_powers",std::move(factors)}};
    return SeedReplacement{std::move(replacement),std::move(proof)};
}

struct Prime {
    std::vector<Polynomial> equations;
    Json origin;
};

bool included(Ring& ring,const std::vector<Polynomial>& equations,const Groebner& larger) {
    return std::all_of(equations.begin(),equations.end(),[&](const auto& equation) {
        const auto divided=ring.divide(equation,larger.generators);
        verifyCombination(ring,equation,divided.remainder,larger.generators,divided.quotients);
        return divided.remainder.empty();
    });
}

struct OrdinaryRefinement {
    std::vector<Prime> primes;
    bool complete=false;
    std::size_t discarded=0;
    Json certificate;
};

OrdinaryRefinement refineOrdinaryJoint(Ring& base,Ring& localized,const Closure& stabilized,const Polynomial& excluded,
                                       Derivations fields,std::size_t branch,Texts& text,const Json* cover=nullptr) {
    // The contraction is an ordinary polynomial ideal over Q. Its source
    // guards are represented by the explicit localization, not by parser
    // conditions in the ordinary coefficient engine.
    ScalarContext ordinaryContext(false,[&](std::size_t work){base.context.tick(work);});
    Ring ordinaryRing(ordinaryContext,{{"variables",base.ids},{"order","lex"}});
    ideal_decomposition::PositiveSearch settings;
    auto ordinary=cover?ideal_decomposition::parameterizedPrimeCover(ordinaryRing,stabilized.projected,*cover,true):
        ideal_decomposition::decompose(ordinaryRing,stabilized.projected,16,settings);
    OrdinaryRefinement result;
    text.account(ordinary.details.dump().size());
    result.certificate={{"method",ordinary.method},{"outcome",ordinary.outcome},
                         {"basis",text.list(base,stabilized.projected)},{"complete",ordinary.complete},
                         {"ordinary_certificate",std::move(ordinary.details)}};
    if(!ordinary.complete)return result;
    if(ordinary.components.empty())
        throw Error(4,"A nonunit stabilized ideal has no certified ordinary primary components.");

    std::vector<Groebner> bases;
    for(const auto& component:ordinary.components)
        bases.push_back(groebner(base,component.prime));
    auto certificates=Json::array();
    for(std::size_t i=0;i<bases.size();++i) {
        bool redundant=false;
        for(std::size_t j=0;j<bases.size()&&!redundant;++j) {
            if(i==j||!included(base,bases[j].generators,bases[i]))continue;
            // Strictly smaller ideals define the maximal components. Drop
            // equal copies deterministically before checking differential closure.
            redundant=j<i||!included(base,bases[i].generators,bases[j]);
        }
        const auto& primary=ordinary.components[i];
        auto proof=Json{{"primary",text.list(base,primary.primary)},
                        {"radical",text.list(base,primary.prime)},{"minimal",!redundant}};
        if(!redundant) {
            if(!included(base,stabilized.projected,bases[i]))
                throw Error(4,"A certified ordinary radical does not contain the stabilized equations.");
            auto component=closeJoint(base,localized,primary.prime,excluded,fields,0,text);
            if(!component.closed)
                throw Error(4,"An ordinary minimal prime of the stabilized ideal failed differential closure.");
            proof["localized_differential_check"]=std::move(component.certificate);
            proof["status"]=component.empty?"unit_after_localization":"verified_differential_prime";
            if(component.empty)++result.discarded;
            else result.primes.push_back({primary.prime,{{"kind","ordinary_minimal_prime"},{"branch",branch},
                                                         {"ordinary_method",ordinary.method}}});
        }
        certificates.push_back(std::move(proof));
    }
    result.certificate["primary_components"]=std::move(certificates);
    result.complete=true;
    return result;
}

Closure close(Ring& base,Ring& localized,std::vector<Polynomial> equations,const Polynomial& excluded,
              const std::vector<Polynomial>& scaledDynamics,std::size_t limit,Texts& text) {
    return closeJoint(base,localized,std::move(equations),excluded,Derivations(&scaledDynamics,1),limit,text);
}

OrdinaryRefinement refineOrdinary(Ring& base,Ring& localized,const Closure& stabilized,const Polynomial& excluded,
                                  const std::vector<Polynomial>& scaledDynamics,std::size_t branch,Texts& text) {
    return refineOrdinaryJoint(base,localized,stabilized,excluded,Derivations(&scaledDynamics,1),branch,text);
}

Json compute(ScalarContext& context,const Json& request) {
    const auto states=request.at("variables").get<std::vector<std::string>>();
    const auto time=request.value("time",std::string{});
    const auto parameters=request.value("parameters",std::vector<std::string>{});
    auto coordinates=states;
    if(!time.empty())coordinates.push_back(time);
    coordinates.insert(coordinates.end(),parameters.begin(),parameters.end());
    const auto& entries=request.at("entries");
    const auto controls=request.value("control_fields",Json::array());
    if(!controls.is_array()||controls.size()>maxControlFields||
       !std::ranges::all_of(controls,[&](const auto& field){return field.is_array()&&field.size()==states.size();}))
        throw Error(1,"Supply up to four rational control fields with one entry per state.");
    const auto limit=request.value("max_closure",4);
    if(context.complex()||context.approximate()||states.empty()||coordinates.size()>6||
       !entries.is_array()||entries.size()!=states.size()||
       request.contains("constraint")==request.contains("constraints")||limit<0||limit>6||
       std::set<std::string>(coordinates.begin(),coordinates.end()).size()!=coordinates.size())
        throw Error(1,"Use exact rational dynamics, one to twelve polynomial constraints, at most six state, clock and parameter symbols in total, and max_closure from 0 to 6.");

    const bool withCover=request.contains("parameter_maps");
    if(withCover!=request.contains("map_parameters"))
        throw Error(1,"Supply both parameter_maps and map_parameters to verify a radical differential prime cover.");
    Ring base(context,{{"variables",coordinates},{"order","lex"}});
    auto excluded=base.constant(1);
    const auto readField=[&](const Json& field) {
        std::vector<Ring::Fraction> values;
        for(const auto& entry:field) {
            auto value=base.fraction(base.graph(entry));
            checkJetBudget(value.numerator);
            checkJetBudget(value.denominator);
            retainNonzero(base,excluded,value.denominator);
            values.push_back(std::move(value));
        }
        return values;
    };
    std::vector<std::vector<Ring::Fraction>> dynamics;
    dynamics.push_back(readField(entries));
    for(const auto& field:controls)dynamics.push_back(readField(field));
    const auto originalConstraints=request.contains("constraint")?
        std::vector<Polynomial>{base.polynomial(request.at("constraint"))}:base.polynomials(request.at("constraints"),maxEquations);
    if(originalConstraints.empty())throw Error(1,"Supply one to twelve polynomial constraints.");
    for(const auto& constraint:originalConstraints)checkJetBudget(constraint);
    auto constraints=originalConstraints;
    std::erase_if(constraints,[](const auto& equation){return equation.empty();});
    const auto inequations=base.polynomials(request.value("nonzero",Json::array()),4);
    const auto contradictory=std::any_of(inequations.begin(),inequations.end(),
        [](const auto& inequality){return inequality.empty();});
    for(const auto& inequality:inequations)
        if(!inequality.empty())retainNonzero(base,excluded,inequality);
    const auto sourceGuards=context.conditions();
    for(const auto& condition:sourceGuards) {
        if(condition.relation!="nonzero")
            throw Error(1,"Differential ideal decomposition accepts nonzero source guards; ordered and branch restrictions need a different analysis.");
        const auto rational=base.fraction(expressionGraph(context,condition.expression));
        retainNonzero(base,excluded,rational.numerator);
        retainNonzero(base,excluded,rational.denominator);
    }
    if(context.approximate())throw Error(1,"Differential ideal decomposition requires exact rational source coefficients.");
    if(contradictory) {
        auto report=status("algebraic_certificate_verified","complete_for_declared_rational_differential_ideal");
        report.update(Json{{"representation","localized_radical_differential_ideal_decomposition"},
            {"outcome","no_admissible_branch"},{"evidence","identically_zero_explicit_inequation"},
            {"complete",1},{"component_count",0},{"discarded_count",1},{"unresolved_count",0},
            {"constraint_count",originalConstraints.size()},{"control_count",controls.size()},
            {"time_symbol",time},{"domain_factor","0"},{"branches",Json::array()},{"components",Json::array()},
            {"conditions",Json::array()},{"entries",Json::array()},{"rows",0},{"columns",2},
            {"text","An explicit nonzero restriction is identically zero."}});
        return report;
    }

    // In the localization, excluded is a unit. Multiplication by this
    // common denominator preserves the same differential ideals.
    std::vector<std::vector<Polynomial>> scaledFields;
    for(const auto& field:dynamics) {
        auto& scaled=scaledFields.emplace_back();
        for(const auto& value:field) {
            auto derivative=base.multiply(value.numerator,base.exactQuotient(excluded,value.denominator));
            checkJetBudget(derivative);
            scaled.push_back(std::move(derivative));
        }
    }
    // The explicit clock advances under drift alone. Parameters are fixed
    // under every derivation and therefore need no coordinate entries.
    if(!time.empty()) {
        scaledFields.front().push_back(excluded);
        for(std::size_t i=1;i<scaledFields.size();++i)scaledFields[i].push_back(base.zero());
    }
    auto extended=coordinates;
    if(excluded!=base.constant(1)) {
        std::string inverse="__differential_inverse";
        while(std::find(extended.begin(),extended.end(),inverse)!=extended.end())inverse+='_';
        extended.insert(extended.begin(),std::move(inverse));
    }
    Ring localized(context,{{"variables",extended},{"order","lex"}});
    Texts text;
    auto seedReductions=Json::array();
    if(constraints.size()>1||withCover) {
        // Replacing a generator by its radical-equivalent factor product
        // preserves the smallest radical differential ideal of the seed.
        constraints.clear();
        for(std::size_t i=0;i<originalConstraints.size();++i) {
            const auto& source=originalConstraints[i];
            if(source.empty())continue;
            auto reduced=replaceRepeatedSeed(base,source,i,text);
            if(reduced) {
                constraints.push_back(std::move(reduced->equation));
                seedReductions.push_back(std::move(reduced->proof));
            } else constraints.push_back(source);
        }
    }
    std::vector<Prime> primes;
    const auto addPrime=[&](Prime value) {
        if(primes.size()==maxFactors)
            throw Error(7,"Differential decomposition exceeds its component-count allowance.");
        primes.push_back(std::move(value));
    };
    auto attempts=Json::array();
    std::size_t unresolved=0,discarded=0;
    const auto handle=[&](const std::vector<Polynomial>& seeds,std::optional<unsigned> multiplicity) {
        auto closed=closeJoint(base,localized,seeds,excluded,scaledFields,static_cast<std::size_t>(limit),text);
        auto trace=Json{{"certificate",std::move(closed.certificate)}};
        if(multiplicity) {
            trace["initial_factor"]=text.encode(base,seeds.front());
            trace["multiplicity"]=*multiplicity;
        } else trace["initial_generators"]=text.list(base,seeds);
        if(closed.empty) {
            trace["status"]="unit_after_localization_or_differentiation";
            ++discarded;
        } else if(!closed.closed) {
            trace["status"]="differential_closure_limit";
            ++unresolved;
        } else if(withCover) {
            auto verified=refineOrdinaryJoint(base,localized,closed,excluded,scaledFields,
                attempts.size()+1,text,&request);
            trace["ordinary_refinement"]=std::move(verified.certificate);
            trace["status"]=verified.complete?"verified_parametric_radical_cover":"unverified_parametric_radical_cover";
            if(!verified.complete)++unresolved;
            discarded+=verified.discarded;
            for(auto& prime:verified.primes)addPrime(std::move(prime));
        } else if(multiplicity&&trace.at("certificate").at("rounds")==0) {
            trace["status"]="verified_prime";
            addPrime({seeds,{{"kind","invariant_irreducible_factor"},{"branch",attempts.size()+1}}});
        } else {
            auto affine=recognize(base,closed.projected);
            if(!affine.available) {
                auto refinement=refineOrdinaryJoint(base,localized,closed,excluded,scaledFields,attempts.size()+1,text);
                trace["ordinary_refinement"]=std::move(refinement.certificate);
                if(refinement.complete) {
                    trace["status"]="verified_ordinary_primary_refinement";
                    discarded+=refinement.discarded;
                    for(auto& prime:refinement.primes)addPrime(std::move(prime));
                } else {
                    trace["status"]="stable_ideal_with_unresolved_prime_decomposition";
                    ++unresolved;
                }
            } else if(affine.residual.empty()) {
                trace["status"]="verified_prime";
                addPrime({std::move(affine.linear),{{"kind","affine_linear_closure"},{"branch",attempts.size()+1}}});
            } else {
                const auto further=factors(base,affine.residual);

                auto refinements=Json::array();
                for(const auto& part:further) {
                    // Each minimal prime of a derivative-stable ideal here
                    // is a linear quotient plus an irreducible factor. Check
                    // stability directly, including the source localization.
                    auto equations=affine.linear;
                    equations.push_back(part.value);
                    auto component=closeJoint(base,localized,equations,excluded,scaledFields,0,text);
                    if(!component.closed)
                        throw Error(4,"A minimal prime of the stabilized affine-principal ideal failed invariance.");
                    refinements.push_back({{"factor",text.encode(base,part.value)},{"multiplicity",part.multiplicity},
                        {"status",component.empty?"unit_after_localization":"verified_prime"},
                        {"certificate",std::move(component.certificate)}});
                    if(component.empty)++discarded;
                    else addPrime({std::move(equations),{{"kind","affine_principal_prime"},{"branch",attempts.size()+1}}});
                }
                trace["status"]="verified_affine_principal_split";
                trace["stabilized_polynomial"]=text.encode(base,affine.residual);
                trace["refinements"]=std::move(refinements);
            }
        }
        attempts.push_back(std::move(trace));
    };

    Json initialFactors=Json::array();
    if(withCover)handle(constraints,std::nullopt);
    else if(constraints.empty())addPrime({{},{{"kind","ambient_localization"}}});
    else if(constraints.size()>1)handle(constraints,std::nullopt);
    else if(!constantPolynomial(constraints.front())) {
        for(const auto& part:factors(base,constraints.front())) {
            initialFactors.push_back({{"factor",text.encode(base,part.value)},{"multiplicity",part.multiplicity}});
            handle({part.value},part.multiplicity);
        }
    }

    // Keep only maximal varieties. Compare inclusion by exact ideal
    // membership after the same localization, breaking equalities by order.
    std::vector<Groebner> primeBases;
    for(const auto& prime:primes) {
        std::vector<Polynomial> generators;
        for(const auto& equation:prime.equations)
            generators.push_back(liftPolynomial(localized,equation,extended.size()-coordinates.size(),coordinates.size()));
        if(extended.size()!=coordinates.size())generators.push_back(localizationEquation(localized,excluded,coordinates.size()));
        primeBases.push_back(groebner(localized,generators));
    }
    const auto inside=[&](std::size_t p,std::size_t q) {
        // V(P) subset V(Q) iff I(Q) subset I(P), since these ideals are prime.
        return std::all_of(primeBases[q].generators.begin(),primeBases[q].generators.end(),[&](const auto& g) {
            const auto divided=localized.divide(g,primeBases[p].generators);
            verifyCombination(localized,g,divided.remainder,primeBases[p].generators,divided.quotients);
            return divided.remainder.empty();
        });
    };
    Json values=Json::array(),components=Json::array();
    std::size_t retained=0;
    for(std::size_t i=0;i<primes.size();++i) {
        bool redundant=false;
        for(std::size_t j=0;j<primes.size()&&!redundant;++j)
            if(i!=j&&inside(i,j)&&(j<i||!inside(j,i)))redundant=true;
        if(redundant)continue;
        ++retained;
        auto equations=text.list(base,primes[i].equations);
        if(equations.empty())equations.push_back("0");
        for(const auto& equation:equations) {
            values.push_back(std::to_string(retained));
            values.push_back(equation);
        }
        components.push_back({{"index",retained},{"equations",std::move(equations)},
            {"origin",std::move(primes[i].origin)}});
    }

    auto report=status(unresolved?"partial":"algebraic_certificate_verified",
        unresolved?"partial_differential_decomposition":"complete_for_declared_rational_differential_ideal");
    if(unresolved)report["execution"]="partial";
    report["representation"]="localized_radical_differential_ideal_decomposition";
    report["evidence"]=unresolved?"exact_branch_checks_partial":
        controls.empty()?"exact_localized_differential_prime_decomposition":
                         "exact_joint_localized_differential_prime_decomposition";
    report["outcome"]=unresolved?"partial_decomposition":retained?"decomposed":"no_admissible_branch";
    report["complete"]=unresolved?0:1;
    report["component_count"]=retained;
    report["unresolved_count"]=unresolved;
    report["discarded_count"]=discarded;
    report["initial_factors"]=std::move(initialFactors);
    report["constraints"]=text.list(base,originalConstraints);
    if(originalConstraints.size()==1)report["constraint"]=report.at("constraints").front();
    report["constraint_count"]=originalConstraints.size();
    report["seed_reduction_count"]=seedReductions.size();
    report["seed_reductions"]=std::move(seedReductions);
    report["time_symbol"]=time;
    report["variables"]=coordinates;
    report["localized_variables"]=extended;
    report["domain_factor"]=text.encode(base,excluded);
    report["scaled_dynamics"]=text.list(base,scaledFields.front());
    report["control_count"]=controls.size();
    if(!controls.empty()) {
        auto scaledControls=Json::array();
        for(std::size_t i=1;i<scaledFields.size();++i)scaledControls.push_back(text.list(base,scaledFields[i]));
        report["scaled_control_fields"]=std::move(scaledControls);
    }
    report["components"]=std::move(components);
    report["branches"]=std::move(attempts);
    report["rows"]=values.size()/2;
    report["columns"]=2;
    report["entries"]=std::move(values);
    report["conditions"]=Json::array();
    report["text"]=unresolved?
        "Some checked branches exceeded closure or prime-decomposition scope.":
        "Exact prime differential components were verified on the declared nonzero domain over the rationals.";
    return report;
}
} // namespace differential_decomposition