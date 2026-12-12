// Exact periodic-orbit exclusion by a weakly monotone polynomial observable.
namespace periodic_lyapunov {

struct SignWitness {
    Polynomial residual;
    std::vector<Polynomial> seeds;
    Json terms = Json::array();
};

SignWitness signWitness(Ring& ring,const Json& request,const Polynomial& signedDerivative,
                        const std::vector<Polynomial>& box) {
    SignWitness witness{signedDerivative,{},Json::array()};
    if(!request.contains("squares")) {
        for(const auto& [powers,weight]:signedDerivative) {
            if(weight<=0||std::any_of(powers.begin(),powers.end(),[](auto power){return power%2!=0;}))
                return {signedDerivative,{},Json::array()};
        }
        for(const auto& [powers,weight]:signedDerivative) {
            auto rootPowers=powers;
            for(auto& power:rootPowers)power/=2;
            auto root=ring.zero();
            ring.addTerm(root,rootPowers,1);
            witness.terms.push_back({{"weight",ring.source(ring.constant(weight))},
                {"box_coordinate",0},{"root",ring.source(root)}});
            witness.seeds.push_back(std::move(root));
        }
        witness.residual=ring.zero();
        return witness;
    }

    const auto& rows=request.at("squares");
    if(!rows.is_array())throw Error(1,"Supply a table of weighted square rows.");
    if(rows.size()>24)throw Error(7,"Use at most 24 weighted square rows.");
    for(const auto& row:rows) {
        if(!row.is_array()||row.size()!=3)
            throw Error(1,"Each witness row needs a weight, box coordinate index and polynomial root.");
        const auto weight=regional_lyapunov::closedRational(ring,row.at(0));
        const auto index=regional_lyapunov::closedRational(ring,row.at(1));
        if(weight<=0||denominator(index)!=1||index<0||index>box.size())
            throw Error(1,"Weights must be positive and indices must select 0 or a declared box coordinate.");
        const auto coordinate=index.convert_to<std::size_t>();
        const auto root=ring.polynomial(row.at(2));
        // On a box boundary the weight can vanish even when the root itself does not.
        const auto seed=coordinate==0?root:ring.multiply(box.at(coordinate-1),root);
        ring.addScaled(witness.residual,ring.multiply(seed,root),{},-weight);
        witness.terms.push_back({{"weight",ring.source(ring.constant(weight))},
            {"box_coordinate",coordinate},{"root",ring.source(root)}});
        witness.seeds.push_back(seed);
    }
    return witness;
}

std::optional<std::vector<Polynomial>> membership(Ring& ring,const Polynomial& target,
                                                  const Groebner& basis,
                                                  const std::vector<Polynomial>& original) {
    const auto division=ring.divide(target,basis.generators);
    if(!division.remainder.empty())return {};
    std::vector<Polynomial> combined(original.size(),ring.zero());
    for(std::size_t i=0;i<basis.generators.size();++i)
        for(std::size_t j=0;j<original.size();++j)
            ring.addScaled(combined[j],ring.multiply(division.quotients.at(i),basis.certificates.at(i).at(j)),{},1);
    verifyCombination(ring,target,ring.zero(),original,combined);
    return combined;
}

Json radicalMembership(Ring& ring,const Polynomial& target,const std::vector<Polynomial>& generators) {
    if(generators.empty())return nullptr;
    std::string auxiliary="penta_periodic_inverse";
    while(std::find(ring.ids.begin(),ring.ids.end(),auxiliary)!=ring.ids.end())auxiliary+="_";
    auto variables=ring.ids;
    variables.insert(variables.begin(),auxiliary);
    Ring lifted(ring.context,Json{{"variables",variables},{"order","grevlex"}});
    const auto embed=[&](const Polynomial& value) {
        auto copy=lifted.zero();
        for(const auto& [powers,coefficient]:value) {
            Monomial shifted{};
            std::copy_n(powers.begin(),ring.ids.size(),shifted.begin()+1);
            lifted.addTerm(copy,shifted,coefficient);
        }
        return copy;
    };
    std::vector<Polynomial> extended;
    for(const auto& generator:generators)extended.push_back(embed(generator));
    auto inverse=lifted.constant(1);
    Monomial inversePower{};
    inversePower[0]=1;
    lifted.addScaled(inverse,embed(target),inversePower,-1);
    extended.push_back(inverse);
    const auto unit=lifted.constant(1);
    const auto proof=membership(lifted,unit,groebner(lifted,extended),extended);
    if(!proof)return nullptr;
    return {{"method","rabinowitsch"},{"auxiliary",auxiliary},
            {"inverse_constraint",lifted.source(inverse)},{"quotients",lifted.sources(*proof)}};
}

Json execute(Ring& ring,const Json& request) {
    if(ring.context.complex()||ring.context.approximate()||ring.ids.size()>6)
        throw Error(1,"Periodic exclusion accepts up to six states over the exact rational coefficient field.");
    const auto field=ring.polynomials(request.at("entries"),6);
    if(field.size()!=ring.ids.size()||!request.contains("observable"))
        throw Error(1,"Supply one field polynomial per state and a scalar polynomial observable.");
    const auto direction=request.value("sign",std::int64_t{-1});
    const auto maxRounds=request.value("max_rounds",std::int64_t{4});
    if((direction!=1&&direction!=-1)||maxRounds<0||maxRounds>8)
        throw Error(1,"Use sign -1 or 1 and max_rounds from 0 to 8.");

    std::vector<Polynomial> box;
    std::vector<Rational> lower,upper;
    if(request.contains("lower")||request.contains("upper")) {
        lower=regional_lyapunov::closedColumn(ring,request,"lower");
        upper=regional_lyapunov::closedColumn(ring,request,"upper");
        for(std::size_t i=0;i<ring.ids.size();++i) {
            if(lower.at(i)>=upper.at(i))throw Error(1,"Every lower bound must be strictly below its upper bound.");
            Monomial linear{};
            linear[i]=1;
            auto left=ring.constant(-lower.at(i));
            auto right=ring.constant(upper.at(i));
            ring.addTerm(left,linear,1);
            ring.addTerm(right,linear,-1);
            box.push_back(ring.multiply(left,right));
        }
    }
    const auto observable=ring.polynomial(request.at("observable"));
    const auto derivative=lieDerivative(ring,observable,field);
    auto signedDerivative=ring.zero();
    ring.addScaled(signedDerivative,derivative,{},direction);
    const auto sign=signWitness(ring,request,signedDerivative,box);
    if(!ring.context.conditions().empty())
        throw Error(1,"The field and witness must be unguarded polynomials throughout the stated domain.");

    const bool signVerified=sign.residual.empty();
    bool excluded=false;
    int rounds=0;
    bool generatorLimit=false;
    auto membershipProofs=Json::array();
    auto origin=Json::array();
    std::vector<Polynomial> generators;
    std::vector<Polynomial> monicSeeds;
    if(signVerified) {
        for(std::size_t i=0;i<sign.seeds.size();++i) {
            if(sign.seeds[i].empty())continue;
            auto normalized=ring.monic(sign.seeds[i]);
            if(std::find(monicSeeds.begin(),monicSeeds.end(),normalized)!=monicSeeds.end())continue;
            if(generators.size()==maxGenerators) {
                generatorLimit=true;
                break;
            }
            generators.push_back(sign.seeds[i]);
            monicSeeds.push_back(std::move(normalized));
            origin.push_back({{"source","sign_term"},{"index",i+1}});
        }
        for(;;) {
            const auto basis=groebner(ring,generators);
            membershipProofs=Json::array();
            for(const auto& f:field) {
                const auto proof=membership(ring,f,basis,generators);
                if(proof)membershipProofs.push_back({{"method","direct"},{"quotients",ring.sources(*proof)}});
                else membershipProofs.push_back(nullptr);
            }
            const auto complete=[&] {
                return std::none_of(membershipProofs.begin(),membershipProofs.end(),
                                    [](const Json& entry){return entry.is_null();});
            };
            if(complete()) {
                excluded=true;
                break;
            }
            std::vector<Polynomial> additions,normalizedAdditions;
            std::vector<std::size_t> parents;
            if(rounds<maxRounds) {
                for(std::size_t i=0;i<generators.size();++i) {
                    auto next=lieDerivative(ring,generators[i],field);
                    if(ring.divide(next,basis.generators).remainder.empty())continue;
                    auto normalized=ring.monic(next);
                    if(std::find(normalizedAdditions.begin(),normalizedAdditions.end(),normalized)!=
                       normalizedAdditions.end())continue;
                    if(generators.size()+additions.size()==maxGenerators) {
                        generatorLimit=true;
                        break;
                    }
                    additions.push_back(std::move(next));
                    normalizedAdditions.push_back(std::move(normalized));
                    parents.push_back(i+1);
                }
            }
            if(additions.empty()) {
                for(std::size_t i=0;i<field.size();++i)
                    if(membershipProofs.at(i).is_null())
                        membershipProofs.at(i)=radicalMembership(ring,field[i],generators);
                excluded=complete();
                break;
            }
            ++rounds;
            for(std::size_t i=0;i<additions.size();++i) {
                generators.push_back(std::move(additions[i]));
                origin.push_back({{"source","lie_derivative"},{"index",parents.at(i)},{"round",rounds}});
            }
        }
    }
    auto report=result(ring,{observable,derivative,sign.residual},
        excluded?"algebraic_certificate_verified":"unchecked",
        excluded?"complete_within_stated_domain_or_search_class":"unresolved_cases_remain");
    report["evidence"]=excluded?"exact_monotone_observable_and_zero_drift_stationarity":
        "no_periodic_exclusion_certificate";
    report["entry_order"]="observable, Lie derivative, sign identity residual";
    report["outcome"]=excluded?"nonstationary_periodic_orbits_excluded":
        (signVerified?"zero_drift_stationarity_unresolved":"sign_identity_not_verified");
    report["orbit_excluded"]=static_cast<int>(excluded);
    report["sign_certificate_verified"]=static_cast<int>(signVerified);
    report["zero_set_stationarity_verified"]=static_cast<int>(excluded);
    report["prolongation_rounds"]=rounds;
    report["diagnostic"]=excluded?
        "The exact signed drift and zero-drift identities exclude every nonstationary periodic orbit wholly in the stated domain.":
        "The supplied observable and bounded algebraic search did not establish periodic orbit exclusion.";
    auto bounds=Json::array();
    for(std::size_t i=0;i<lower.size();++i)
        bounds.push_back(Json::array({ring.source(ring.constant(lower.at(i))),ring.source(ring.constant(upper.at(i)))}));
    report["proof_report"]={{"domain",box.empty()?"all_real_states":"closed_box"},{"variables",ring.ids},
        {"bounds",std::move(bounds)},{"box_generators",ring.sources(box)},{"field",ring.sources(field)},
        {"sign",direction},{"observable",ring.source(observable)},
        {"observed_lie_derivative",ring.source(derivative)},{"sign_terms",sign.terms},
        {"zero_drift_generators",ring.sources(generators)},{"generator_origins",std::move(origin)},
        {"generator_limit_reached",generatorLimit},{"field_membership",std::move(membershipProofs)}};
    return report;
}

} // namespace periodic_lyapunov
