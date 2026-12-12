namespace regular_chains {

using namespace ideal_decomposition;
using Basis=std::vector<Polynomial>;

constexpr std::size_t choicesPerIdeal=64;
constexpr std::size_t splitLimit=24;
constexpr std::size_t chainLimit=24;

struct Equation {
    Polynomial polynomial,initial;
    unsigned degree;
};

struct Chain {
    Basis equations,initials,saturated;
    Polynomial initialProduct;
};

struct Partition {
    std::vector<Chain> chains;
    std::vector<Basis> unresolved;
};

using Candidates=std::vector<std::vector<Equation>>;

Candidates equationsByVariable(Ring& ring,const Basis& basis) {
    Candidates result(ring.ids.size());
    for(const auto& polynomial:basis) {
        if(polynomial.empty()||constantPolynomial(polynomial))continue;
        const auto axis=static_cast<std::size_t>(std::ranges::find_if(
            polynomial.rbegin()->first,[](auto power){return power!=0;})-polynomial.rbegin()->first.begin());
        const unsigned degree=polynomial.rbegin()->first[axis];
        auto initial=ring.zero();
        for(const auto& [powers,coefficient]:polynomial) {
            ring.context.tick();
            if(powers[axis]!=degree)continue;
            auto exponent=powers;
            exponent[axis]=0;
            ring.addTerm(initial,exponent,coefficient);
        }
        result[axis].push_back({polynomial,std::move(initial),degree});
    }
    for(auto& choices:result)
        std::ranges::stable_sort(choices,[](const Equation& a,const Equation& b){
            return std::pair{a.degree,a.polynomial.size()}<std::pair{b.degree,b.polynomial.size()};
        });
    return result;
}

std::optional<Chain> extend(Ring& ring,const Basis& target,const Chain& prefix,const Equation& equation) {
    if(!constantPolynomial(equation.initial)&&!prefix.saturated.empty()&&
       !sameIdeal(ring,prefix.saturated,saturation(ring,prefix.saturated,equation.initial)))return {};
    Chain next=prefix;
    next.equations.push_back(equation.polynomial);
    next.initials.push_back(equation.initial);
    next.initialProduct=ring.multiply(prefix.initialProduct,equation.initial);
    next.saturated=compactBasis(ring,groebner(ring,next.equations).generators);
    next.saturated=saturation(ring,next.saturated,next.initialProduct);
    if(unitIdeal(next.saturated)||!containsIdeal(ring,target,next.saturated))return {};
    return next;
}

std::optional<Chain> select(Ring& ring,const Basis& target,const Candidates& candidates,
                            std::size_t axes,const Chain& prefix,std::size_t& remaining) {
    if(sameIdeal(ring,target,prefix.saturated))return prefix;
    if(axes==0||remaining==0)return {};
    for(const auto& equation:candidates[axes-1]) {
        if(remaining==0)return {};
        --remaining;
        ring.context.tick();
        if(auto next=extend(ring,target,prefix,equation))
            if(auto match=select(ring,target,candidates,axes-1,*next,remaining))return match;
    }
    return select(ring,target,candidates,axes-1,prefix,remaining);
}

// A staircase can be expressed as an intersection of pure-coordinate power
// ideals. Allow a verified translation first to retain coupled thick points.
std::optional<Partition> staircaseChains(Ring& ring,const Basis& basis) {
    if(basis.size()<2)return {};
    Basis staircase=basis;
    std::vector<Rational> centers(ring.ids.size(),0);
    const auto isMonomial=[](const auto& polynomial){return polynomial.size()==1;};
    if(!std::ranges::all_of(staircase,isMonomial)) {
        if(ring.ids.size()>4||std::ranges::any_of(basis,[](const auto& polynomial){
            return polynomial.size()>64||std::ranges::any_of(polynomial,[](const auto& term) {
                return degree(term.first)>12;
            });
        }))return {};
        for(const auto& polynomial:basis) {
            const auto leading=polynomial.rbegin()->first;
            if(support(leading)!=1)continue;
            const auto axis=static_cast<std::size_t>(std::ranges::find_if(leading,[](auto power){return power>0;})-
                                                     leading.begin());
            if(std::ranges::any_of(polynomial,[&](const auto& term) {
                return degree(term.first)!=term.first[axis];
            }))continue;
            auto lower=leading;
            --lower[axis];
            const auto found=polynomial.find(lower);
            if(found==polynomial.end())continue;
            const Rational center=-found->second/leading[axis];
            Monomial axisPower{};
            axisPower[axis]=1;
            auto linear=ring.constant(-center);
            ring.addTerm(linear,axisPower,1);
            if(ring.power(linear,leading[axis])==polynomial)centers[axis]=center;
        }
        if(std::ranges::all_of(centers,[](const auto& center){return center==0;}))return {};
        Basis shifted;
        for(std::size_t axis=0;axis<centers.size();++axis) {
            Monomial exponent{};
            exponent[axis]=1;
            auto coordinate=ring.constant(centers[axis]);
            ring.addTerm(coordinate,exponent,1);
            shifted.push_back(std::move(coordinate));
        }
        staircase.clear();
        for(const auto& polynomial:basis) {
            auto translated=ring.zero();
            for(const auto& [exponents,coefficient]:polynomial) {
                auto term=ring.constant(coefficient);
                for(std::size_t axis=0;axis<centers.size();++axis)
                    if(exponents[axis])term=ring.multiply(term,ring.power(shifted[axis],exponents[axis]));
                ring.addScaled(translated,term,{},1);
            }
            if(!isMonomial(translated))return {};
            staircase.push_back(std::move(translated));
        }
    }
    MonomialIdeal diagram;
    for(const auto& polynomial:staircase)adjoinMonomial(ring,diagram,polynomial.begin()->first);
    const auto split=monomialComponents(ring,diagram);
    if(!split.complete)return {};
    Partition result;
    for(const auto& component:split.components) {
        Chain chain{{},{},{},ring.constant(1)};
        for(std::size_t axis=centers.size();axis-->0;) {
            for(const auto& generator:component.primary) {
                if(generator.empty()||!generator.begin()->first[axis])continue;
                const auto& exponents=generator.begin()->first;
                if(support(exponents)!=1)throw Error(4,"A staircase chain leaf retained coupled powers.");
                Monomial exponent{};
                exponent[axis]=1;
                auto coordinate=ring.constant(-centers[axis]);
                ring.addTerm(coordinate,exponent,1);
                chain.equations.push_back(ring.power(coordinate,exponents[axis]));
                chain.initials.push_back(ring.constant(1));
            }
        }
        // Distinct leading variables give a Gröbner basis, and every initial is one.
        chain.saturated=chain.equations;
        result.chains.push_back(std::move(chain));
    }
    return result;
}

Partition decompose(Ring& ring,const Basis& basis,std::size_t depth,std::size_t& splits) {
    if(unitIdeal(basis))return {};
    const auto candidates=equationsByVariable(ring,basis);
    std::size_t choices=choicesPerIdeal;
    const Chain empty{{},{},{},ring.constant(1)};
    if(auto chain=select(ring,basis,candidates,candidates.size(),empty,choices))
        return {{std::move(*chain)},{}};

    if(auto staircase=staircaseChains(ring,basis))return std::move(*staircase);

    // An exact open/closed partition by an initial may make each branch triangular.
    if(depth<6&&splits<splitLimit) {
        Basis tried;
        for(const auto& group:candidates) {
            for(const auto& equation:group) {
                if(splits==splitLimit)break;
                if(constantPolynomial(equation.initial)||
                   std::ranges::find(tried,equation.initial)!=tried.end())continue;
                tried.push_back(equation.initial);
                ++splits;
                const auto branches=partition(ring,basis,equation.initial);
                if(!branches||branches->exponent==0)continue;
                auto open=decompose(ring,branches->open,depth+1,splits);
                auto closed=decompose(ring,branches->closed,depth+1,splits);
                if(open.chains.size()+closed.chains.size()>chainLimit)break;
                for(auto& chain:closed.chains)open.chains.push_back(std::move(chain));
                for(auto& unresolved:closed.unresolved)open.unresolved.push_back(std::move(unresolved));
                return open;
            }
        }
    }
    return {{},{basis}};
}

Json indexedRows(Ring& ring,const std::vector<Basis>& lists,const Polynomial& emptyValue) {
    auto entries=Json::array();
    for(std::size_t i=0;i<lists.size();++i) {
        const auto append=[&](const Polynomial& p) {
            entries.push_back(std::to_string(i+1));
            entries.push_back(ring.source(p));
        };
        if(lists[i].empty())append(emptyValue);
        for(const auto& p:lists[i])append(p);
    }
    const auto rows=entries.size()/2;
    return {{"entries",std::move(entries)},{"rows",rows},{"columns",2}};
}

Json compute(Ring& ring,const Json& request) {
    if(ring.order!=Order::lex||ring.ids.size()>=maxVariables||ring.context.complex()||ring.context.approximate())
        throw Error(1,"Regular chains require exact rational polynomial generators and one to seven lexicographic variables.");
    const auto originals=ring.polynomials(request.at("entries"),8);
    if(originals.empty()||ring.context.approximate()||!ring.context.conditions().empty())
        throw Error(1,"Supply one to eight unconditional exact polynomial generators for regular chains.");
    const auto input=compactBasis(ring,groebner(ring,originals).generators);
    std::size_t splits=0;
    const auto result=decompose(ring,input,0,splits);

    Basis reconstructed{ring.constant(1)};
    std::vector<Basis> equations,initials,saturated;
    for(const auto& chain:result.chains) {
        equations.push_back(chain.equations);
        initials.push_back(chain.initials);
        saturated.push_back(chain.saturated);
        reconstructed=intersection(ring,reconstructed,chain.saturated);
    }
    for(const auto& outstanding:result.unresolved)
        reconstructed=intersection(ring,reconstructed,outstanding);
    if(!sameIdeal(ring,input,reconstructed))
        throw Error(4,"The exact intersection of saturated chains and unresolved ideals failed reconstruction.");

    const bool complete=result.unresolved.empty();
    auto report=status("exact_regular_chain_intersection_checked",
        complete?"complete_for_declared_scope":"unresolved_regular_chains");
    report.update(indexedRows(ring,equations,ring.zero()));
    report.update(Json{{"initials",indexedRows(ring,initials,ring.constant(1))},
        {"saturated_ideals",indexedRows(ring,saturated,ring.zero())},
        {"unresolved_ideals",indexedRows(ring,result.unresolved,ring.zero())},
        {"complete",complete?1:0},{"chain_count",result.chains.size()},
        {"unresolved_count",result.unresolved.size()},{"split_attempts",splits},
        {"representation","exact_regular_chain_decomposition"},
        {"outcome",complete?"regular_chains_certified":"regular_chains_partial"},
        {"text",complete?"The saturated regular chains reconstruct the input ideal.":
                          "The saturated chains and unresolved ideals reconstruct the input ideal."}});
    if(!complete)report["execution"]="partial";
    return report;
}

} // namespace regular_chains
