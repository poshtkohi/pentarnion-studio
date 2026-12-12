Json searchFlowEquivalence(Ring& ring,const Json& request) {
    const auto dimensions=request.value("state_count",ring.ids.size());
    const auto budget=request.value("max_candidates",std::size_t{512});
    const auto allowSigns=request.value("allow_signs",0);
    if(!dimensions||dimensions>5||dimensions>ring.ids.size()||!budget||budget>4096||
       (allowSigns!=0&&allowSigns!=1))
        throw Error(1,"Flow equivalence search needs 1..5 states, a budget of 1..4096 and allow_signs=0 or 1.");
    const auto fields=ring.polynomials(request.at("entries"));
    if(fields.size()!=2*dimensions)
        throw Error(1,"Provide the two field columns consecutively with state_count entries per field.");
    for(const auto& guard:ring.context.conditions()) {
        const auto names=ring.context.symbols(guard.expression);
        if(std::any_of(ring.ids.begin(),ring.ids.begin()+dimensions,
            [&](const auto& coordinate){return names.contains(coordinate);}))
            throw Error(1,"This exact search requires polynomial fields and parameter-only domain conditions.");
    }

    const auto limit=allowSigns?(std::size_t{1}<<dimensions):1;
    std::vector<std::size_t> permutation(dimensions);
    for(std::size_t i=0;i<dimensions;++i)permutation[i]=i;
    std::size_t visited=0;
    const std::string scope=allowSigns?
        "All requested coordinate permutations and sign reflections with positive rational time scaling.":
        "All requested coordinate permutations with positive rational time scaling.";
    const auto unresolved=[&](bool exhausted) {
        auto answer=result(ring,{}, "exact_coefficient_comparison");
        answer["verified"]=false;
        answer["status"]=exhausted?"completed":"resource_limit";
        answer["coverage"]=exhausted?"complete_for_declared_scope":"partial";
        answer["evidence"]="exact_identity_checked";
        answer["tested_candidates"]=visited;
        answer["text"]=exhausted?
            "No transformation in the declared coordinate family matches both fields.":
            "The candidate budget was reached before completing the declared coordinate family.";
        answer["search_scope"]=scope;
        answer["algebra_equivalence"]="unchecked";
        return answer;
    };

    do {
        for(std::size_t mask=0;mask<limit;++mask) {
            if(visited==budget)return unresolved(false);
            ++visited;
            ring.context.tick();
            std::vector<int> signs(dimensions);
            std::vector<std::map<unsigned, Polynomial>> powers(dimensions);
            for(std::size_t i=0;i<dimensions;++i) {
                signs[i]=(mask&(std::size_t{1}<<i))?-1:1;
                Monomial exponent{};
                exponent[permutation[i]]=1;
                auto coordinate=ring.zero();
                ring.addTerm(coordinate,exponent,signs[i]);
                powers[i].emplace(1,std::move(coordinate));
            }

            bool matches=true;
            std::optional<Rational> clock;
            for(std::size_t i=0;i<dimensions&&matches;++i) {
                auto pulled=affinePullback(ring,fields[i],powers);
                const auto& target=fields[dimensions+permutation[i]];
                if(pulled.size()!=target.size()) { matches=false; break; }
                for(const auto& [exponent,coefficient]:pulled) {
                    const auto value=target.find(exponent);
                    if(value==target.end()) { matches=false; break; }
                    const Rational ratio=signs[i]*value->second/coefficient;
                    if(ratio<=0||(clock&&ratio!=*clock)) { matches=false; break; }
                    clock=ratio;
                }
            }
            if(!matches)continue;

            auto candidate=request;
            const auto positiveClock=clock.value_or(Rational(1));
            auto matrix=Json::array();
            for(std::size_t i=0;i<dimensions;++i)
                for(std::size_t j=0;j<dimensions;++j)
                    matrix.push_back(std::to_string(j==permutation[i]?signs[i]:0));
            candidate["rhs"]=matrix;
            for(std::size_t i=0;i<dimensions;++i)candidate["rhs"].push_back("0");
            candidate["rhs"].push_back(positiveClock.str());
            auto answer=verifyAffineFlow(ring,candidate);
            if(!answer.at("verified").get<bool>())
                throw Error(4,"Exact verification rejected the derived flow transformation.");
            answer["residuals"]=answer.at("entries");
            answer["entries"]=std::move(matrix);
            answer["rows"]=dimensions;
            answer["columns"]=dimensions;
            answer["tested_candidates"]=visited;
            answer["coverage"]="complete_for_declared_scope";
            answer["search_scope"]=scope+" Returns the first verified witness.";
            return answer;
        }
    } while(std::next_permutation(permutation.begin(),permutation.end()));
    return unresolved(true);
}
