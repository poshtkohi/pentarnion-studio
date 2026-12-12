// Exact saturation and graph charts for positive-dimensional decomposition.

bool inIdeal(Ring& ring,const Polynomial& polynomial,const std::vector<Polynomial>& basis) {
    return ring.divide(polynomial,basis).remainder.empty();
}

bool containsIdeal(Ring& ring,const std::vector<Polynomial>& basis,const std::vector<Polynomial>& candidates) {
    return std::ranges::all_of(candidates,[&](const auto& p){return inIdeal(ring,p,basis);});
}

bool sameIdeal(Ring& ring,const std::vector<Polynomial>& left,const std::vector<Polynomial>& right) {
    return containsIdeal(ring,left,right)&&containsIdeal(ring,right,left);
}

bool unitIdeal(const std::vector<Polynomial>& basis) {
    return std::ranges::any_of(basis,[](const auto& p){return !p.empty()&&constantPolynomial(p);});
}

// Retain one Gröbner basis element for each minimal leading monomial.
std::vector<Polynomial> compactBasis(Ring& ring,const std::vector<Polynomial>& basis) {
    std::vector<Polynomial> compact;
    for(std::size_t i=0;i<basis.size();++i) {
        const auto& head=basis[i].rbegin()->first;
        bool redundant=false;
        for(std::size_t j=0;j<basis.size();++j) {
            ring.context.tick();
            const auto& other=basis[j].rbegin()->first;
            if((i>j||head!=other)&&divides(other,head)) {
                redundant=true;
                break;
            }
        }
        if(!redundant)compact.push_back(basis[i]);
    }
    if(!containsIdeal(ring,compact,basis))
        throw Error(4,"The compact Gröbner generators lost an exact basis element.");
    return compact;
}

Polynomial transport(Ring& target,const Ring& old,const Polynomial& input) {
    std::array<std::size_t,maxVariables> axes{};
    axes.fill(maxVariables);
    for(std::size_t axis=0;axis<old.ids.size();++axis)
        axes[axis]=static_cast<std::size_t>(std::find(target.ids.begin(),target.ids.end(),old.ids[axis])-target.ids.begin());
    auto output=target.zero();
    for(const auto& [powers,value]:input) {
        Monomial exponent{};
        for(std::size_t axis=0;axis<old.ids.size();++axis)if(powers[axis]) {
            if(axes[axis]>=target.ids.size())throw Error(4,"A polynomial retained an eliminated coordinate.");
            exponent[axes[axis]]=powers[axis];
        }
        target.addTerm(output,exponent,value);
    }
    return output;
}

std::vector<Polynomial> transport(Ring& target,const Ring& old,const std::vector<Polynomial>& input) {
    std::vector<Polynomial> polynomials;
    polynomials.reserve(input.size());
    for(const auto& p:input)polynomials.push_back(transport(target,old,p));
    return polynomials;
}

bool usesCoordinate(const Polynomial& p,std::size_t axis) {
    return std::ranges::any_of(p,[&](const auto& term){return term.first[axis]!=0;});
}

std::vector<Polynomial> eliminateFirst(Ring& target,Ring& extended,const std::vector<Polynomial>& input) {
    const auto basis=groebner(extended,input);
    std::vector<Polynomial> retained;
    for(const auto& p:basis.generators)if(!usesCoordinate(p,0))
        retained.push_back(transport(target,extended,p));
    return retained;
}

Ring withAuxiliary(Ring& ring) {
    std::string variable="penta_ideal_aux";
    while(std::find(ring.ids.begin(),ring.ids.end(),variable)!=ring.ids.end())variable+="_";
    auto extended=ring.ids;
    extended.insert(extended.begin(),std::move(variable));
    return Ring(ring.context,{{"variables",extended}});
}

std::vector<Polynomial> saturation(Ring& ring,const std::vector<Polynomial>& ideal,const Polynomial& factor) {
    if(constantPolynomial(factor))return ideal;
    auto extended=withAuxiliary(ring);
    auto equations=transport(extended,ring,ideal);
    Monomial auxiliary{};
    auxiliary[0]=1;
    auto relation=extended.constant(-1);
    extended.addScaled(relation,transport(extended,ring,factor),auxiliary,1);
    equations.push_back(std::move(relation));
    return compactBasis(ring,eliminateFirst(ring,extended,equations));
}

std::vector<Polynomial> intersection(Ring& ring,const std::vector<Polynomial>& left,const std::vector<Polynomial>& right) {
    if(unitIdeal(left))return right;
    if(unitIdeal(right))return left;
    if(left.empty()||right.empty())return {};
    auto extended=withAuxiliary(ring);
    std::vector<Polynomial> equations;
    Monomial auxiliary{};
    auxiliary[0]=1;
    for(const auto& p:left) {
        auto value=extended.zero();
        extended.addScaled(value,transport(extended,ring,p),auxiliary,1);
        equations.push_back(std::move(value));
    }
    for(const auto& p:right) {
        auto value=transport(extended,ring,p);
        const auto input=value;
        extended.addScaled(value,input,auxiliary,-1);
        equations.push_back(std::move(value));
    }
    return compactBasis(ring,eliminateFirst(ring,extended,equations));
}

struct IdealPartition {
    std::vector<Polynomial> open,closed;
    unsigned exponent=0;
};

std::optional<IdealPartition> partition(Ring& ring,const std::vector<Polynomial>& basis,const Polynomial& factor) {
    if(inIdeal(ring,factor,basis))return {};
    IdealPartition result;
    result.open=saturation(ring,basis,factor);
    if(unitIdeal(result.open))return {};
    if(!containsIdeal(ring,result.open,basis))
        throw Error(4,"A saturation lost an original ideal generator.");
    if(containsIdeal(ring,basis,result.open))return result;

    // Find a common k with f^k times every saturated generator in I.
    auto power=ring.constant(1);
    for(unsigned exponent=1;exponent<=16;++exponent) {
        power=ring.multiply(power,factor);
        if(!std::ranges::all_of(result.open,[&](const auto& g){
            return inIdeal(ring,ring.multiply(power,g),basis);
        }))continue;
        auto closed=basis;
        closed.push_back(std::move(power));
        result.closed=compactBasis(ring,groebner(ring,closed).generators);
        if(!sameIdeal(ring,basis,intersection(ring,result.open,result.closed)))
            throw Error(4,"Saturation and the closed ideal do not reconstruct the original intersection.");
        result.exponent=exponent;
        return result;
    }
    return {};
}

void verifyPrimaryIntersection(Ring& ring,const std::vector<Polynomial>& basis,
                               const std::vector<Component>& components) {
    auto recovered=std::vector<Polynomial>{ring.constant(1)};
    for(const auto& component:components) {
        auto leaf=compactBasis(ring,groebner(ring,component.primary).generators);
        if(unitIdeal(leaf)||!containsIdeal(ring,leaf,basis))
            throw Error(4,"A returned primary leaf does not properly contain the input ideal.");
        recovered=intersection(ring,recovered,leaf);
    }
    if(!sameIdeal(ring,basis,recovered))
        throw Error(4,"The exact intersection of the returned primary leaves differs from the original ideal.");
}

Decomposition combinePartition(Ring& ring,const std::vector<Polynomial>& basis,
    const Polynomial& factor,const IdealPartition& partitioned,Decomposition open,Decomposition closed,
    std::string_view method,bool intersectionAlreadyVerified=false) {
    const bool complete=open.complete&&closed.complete;
    if(open.components.size()+closed.components.size()>componentLimit)
        return partial("component_limit","The verified branches exceed the retained primary component bound.");
    Json split={{"separator",ring.source(factor)},{"closed_power",partitioned.exponent},
        {"open_ideal",ring.sources(partitioned.open)},{"open_status",open.outcome},
        {"open_evidence",std::move(open.details)},{"closed_status","not_required"}};
    if(partitioned.exponent) {
        split["closed_ideal"]=ring.sources(partitioned.closed);
        split["closed_status"]=closed.outcome;
        split["closed_evidence"]=std::move(closed.details);
    }
    auto combined=std::move(open.components);
    for(auto& component:closed.components)combined.push_back(std::move(component));
    Decomposition result;
    result.complete=complete;
    result.method=method;
    result.components=std::move(combined);
    result.details=std::move(split);
    if(complete) {
        if(!intersectionAlreadyVerified)verifyPrimaryIntersection(ring,basis,result.components);
        result.text="The localized primary leaves reconstruct the input ideal by exact intersection.";
    } else {
        result.outcome="positive_dimensional_unresolved";
        result.text="The exact split retains unresolved ideals alongside the verified primary leaves.";
    }
    return result;
}

std::optional<Decomposition> polynomialExtension(Ring& ring,const std::vector<Polynomial>& basis,
                                                 std::size_t trials,PositiveSearch& search) {
    std::vector<std::string> used;
    for(std::size_t i=0;i<ring.ids.size();++i)
        if(std::ranges::any_of(basis,[&](const auto& p){return usesCoordinate(p,i);}))
            used.push_back(ring.ids[i]);
    if(used.empty()||used.size()==ring.ids.size())return {};
    Ring smaller(ring.context,{{"variables",used}});
    auto result=decompose(smaller,transport(smaller,ring,basis),trials,search);
    for(auto& component:result.components) {
        component.primary=transport(ring,smaller,component.primary);
        component.prime=transport(ring,smaller,component.prime);
    }
    if(result.complete) {
        result.details["contracted_decomposition_method"]=result.method;
        result.method="polynomial_extension";
        result.text="The primary components in the used coordinates extend over the unused variables.";
    }
    result.details["used_coordinates"]=std::move(used);
    return result;
}

std::optional<Decomposition> graphChart(Ring& ring,const std::vector<Polynomial>& basis,const Polynomial& relation,
    std::size_t axis,const Polynomial& divisor,std::size_t trials,PositiveSearch& search) {
    const auto split=partition(ring,basis,divisor);
    if(!split)return {};
    auto remaining=ring.ids;
    remaining.erase(remaining.begin()+static_cast<std::ptrdiff_t>(axis));
    Ring smaller(ring.context,{{"variables",remaining}});
    auto eliminationOrder=remaining;
    eliminationOrder.insert(eliminationOrder.begin(),ring.ids[axis]);
    Ring elimination(ring.context,{{"variables",eliminationOrder}});
    const auto contraction=compactBasis(smaller,eliminateFirst(smaller,elimination,transport(elimination,ring,split->open)));
    auto open=decompose(smaller,contraction,trials,search);

    // On the chart, the variable is a rational graph over the remaining ring.
    // Lift each primary ideal and its radical by localization and contraction.
    for(auto it=open.components.begin();it!=open.components.end();) {
        auto lift=[&](const std::vector<Polynomial>& generators) {
            auto lifted=transport(ring,smaller,generators);
            lifted.push_back(relation);
            return saturation(ring,compactBasis(ring,groebner(ring,lifted).generators),divisor);
        };
        it->primary=lift(it->primary);
        if(unitIdeal(it->primary))it=open.components.erase(it);
        else {
            it->prime=lift(it->prime);
            ++it;
        }
    }
    open.details["linear_relation"]=ring.source(relation);
    open.details["eliminated_coordinate"]=ring.ids[axis];
    open.details["elimination_ideal"]=smaller.sources(contraction);
    if(split->exponent&&open.complete)verifyPrimaryIntersection(ring,split->open,open.components);
    Decomposition closed;
    if(split->exponent)closed=decompose(ring,split->closed,trials,search);
    return combinePartition(ring,basis,divisor,*split,std::move(open),std::move(closed),"localized_linear_chart");
}

#ifdef PENTA_HAVE_FLINT
std::vector<Polynomial> factorCandidates(Ring& ring,const std::vector<Polynomial>& basis) {
    if(ring.ids.size()>4)return {};
    std::vector<Polynomial> candidates;
    for(const auto& p:basis) {
        if(candidates.size()>=16)break;
        if(p.size()>128||std::ranges::any_of(p,[](const auto& term){
            return degree(term.first)>12||
                boost::multiprecision::msb(abs(numerator(term.second)))>=512||
                boost::multiprecision::msb(denominator(term.second))>=512;
        }))continue;
        const auto factors=factorWithFlint(ring,p,false);
        if(factors.size()==1&&factors.front().multiplicity==1)continue;
        auto reconstructed=ring.constant(1);
        for(const auto& factor:factors)reconstructed=ring.multiply(reconstructed,ring.power(factor.value,factor.multiplicity));
        if(reconstructed!=p)throw Error(4,"A splitting factorization failed exact reconstruction.");
        for(const auto& factor:factors)
            if(std::find(candidates.begin(),candidates.end(),factor.value)==candidates.end())
                candidates.push_back(factor.value);
    }
    const auto totalDegree=[](const Polynomial& p) {
        unsigned power=0;
        for(const auto& [monomial,coefficient]:p) {
            (void)coefficient;
            power=std::max(power,degree(monomial));
        }
        return power;
    };
    std::stable_sort(candidates.begin(),candidates.end(),[&](const auto& a,const auto& b){
        return totalDegree(a)>totalDegree(b);
    });
    return candidates;
}
#endif

#include "symbolic_generic_primary.inc"

Decomposition localizedDecomposition(Ring& ring,const Groebner& complete,std::size_t trials,PositiveSearch& search) {
    const auto basis=compactBasis(ring,complete.generators);
    if(const auto extended=polynomialExtension(ring,basis,trials,search))return *extended;
    auto unresolved=partial("positive_dimensional_unresolved",
        "The positive-dimensional ideal is outside the verified factor and graph-chart cases.");
    unresolved.details["unresolved_ideal"]=ring.sources(basis);
    if(ring.ids.size()>=maxVariables)return unresolved;
    auto retain=[&](Decomposition& result) {
        if(result.components.size()>=unresolved.components.size())unresolved=std::move(result);
    };
#ifdef PENTA_HAVE_FLINT
    if(search.genericFirst)
        if(auto result=generic_primary::choose(ring,basis,trials,search)) {
            if(result->complete)return std::move(*result);
            retain(*result);
        }
    for(const auto& candidate:factorCandidates(ring,basis)) {
        if(!search.take())return unresolved;
        const auto split=partition(ring,basis,candidate);
        if(!split||!split->exponent)continue;
        auto open=decompose(ring,split->open,trials,search);
        auto closed=decompose(ring,split->closed,trials,search);
        auto result=combinePartition(ring,basis,candidate,*split,std::move(open),std::move(closed),"factor_saturation_split");
        if(result.complete)return result;
        retain(result);
    }
#endif
    for(const auto& relation:basis)
        for(std::size_t axis=0;axis<ring.ids.size();++axis) {
            if(std::ranges::any_of(relation,[&](const auto& term){return term.first[axis]>1;}))continue;
            const auto divisor=ring.derivative(relation,axis);
            if(divisor.empty())continue;
            if(!search.take())return unresolved;
            auto result=graphChart(ring,basis,relation,axis,divisor,trials,search);
            if(!result)continue;
            if(result->complete)return std::move(*result);
            retain(*result);
        }
#ifdef PENTA_HAVE_FLINT
    if(!search.genericFirst)
        if(auto result=generic_primary::choose(ring,basis,trials,search)) {
            if(result->complete)return std::move(*result);
            retain(*result);
        }
#endif
    return unresolved;
}