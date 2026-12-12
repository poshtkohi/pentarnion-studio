// Separate reduced support from large nilpotent generic fibres. Only the
// reduced standard monomials are enumerated.
struct ReducedFibre {
    std::vector<Polynomial> generators;
    std::uint64_t originalDimension;
    unsigned nilpotencePower;
    Json coordinateEvidence;
};

std::uint64_t countMonomialComplement(Ring& ring,const MonomialIdeal& heads,
        std::span<const unsigned> bounds,unsigned axis) {
    ring.context.tick(heads.size()+1);
    if(heads.empty()) {
        std::uint64_t count=1;
        for(;axis<bounds.size();++axis)count*=bounds[axis];
        return count;
    }
    if(std::ranges::find(heads,Monomial{})!=heads.end())return 0;
    if(axis==bounds.size())throw Error(4,"A generic leading monomial retained an invalid coordinate.");
    std::set<unsigned> breaks{0,bounds[axis]};
    for(const auto& head:heads)
        if(head[axis]<bounds[axis])breaks.insert(head[axis]);
    std::uint64_t count=0;
    for(auto lower=breaks.begin(),upper=std::next(lower);upper!=breaks.end();++lower,++upper) {
        MonomialIdeal restricted;
        for(auto head:heads) {
            if(head[axis]>*lower)continue;
            head[axis]=0;
            adjoinMonomial(ring,restricted,head);
        }
        count+=(*upper-*lower)*countMonomialComplement(ring,restricted,bounds,axis+1);
    }
    return count;
}

std::optional<std::uint64_t> genericDimension(Ring& block,Ring& parameters,
        const std::vector<Polynomial>& generators,unsigned dependent) {
    MonomialIdeal heads;
    for(const auto& generator:generators) {
        const auto coefficients=collect(parameters,generator,dependent);
        const auto& head=coefficients.rbegin()->first;
        if(head==Monomial{})return 0;
        adjoinMonomial(block,heads,head);
    }
    std::vector<unsigned> bounds(dependent);
    for(const auto& head:heads)if(support(head)==1)
        for(unsigned axis=0;axis<dependent;++axis)if(head[axis])
            bounds[axis]=head[axis];
    if(std::ranges::find(bounds,0u)!=bounds.end())return {};
    return countMonomialComplement(block,heads,bounds,0);
}

std::optional<Polynomial> coordinateAnnihilator(Ring& block,const std::vector<Polynomial>& generators,
        const Coordinates& coordinates,std::size_t axis) {
    const auto dependent=coordinates.dependent.size();
    const auto choose=[&](const std::vector<Polynomial>& basis,std::size_t position) {
        const Polynomial* best=nullptr;
        for(const auto& generator:basis) {
            const auto order=generator.rbegin()->first[position];
            if(!order||(best&&order>=best->rbegin()->first[position]))continue;
            bool other=false;
            for(std::size_t i=0;i<dependent&&!other;++i)
                if(i!=position)other=usesCoordinate(generator,i);
            if(!other)best=&generator;
        }
        return best;
    };
    if(const auto* best=choose(generators,axis))return *best;
    auto order=coordinates.order();
    std::rotate(order.begin()+static_cast<std::ptrdiff_t>(axis),
                order.begin()+static_cast<std::ptrdiff_t>(axis+1),
                order.begin()+static_cast<std::ptrdiff_t>(dependent));
    Ring elimination(block.context,{{"variables",order}});
    const auto basis=groebner(elimination,transport(elimination,block,generators));
    if(const auto* best=choose(basis.generators,dependent-1))return transport(block,elimination,*best);
    return {};
}

std::optional<ReducedFibre> constructReducedFibre(Ring& block,Ring& parameters,const Coordinates& coordinates,
        const std::vector<Polynomial>& generators) {
    const auto originalDimension=genericDimension(block,parameters,generators,coordinates.dependent.size());
    // Keep the user's configured limit for fibres that the original bounded
    // algorithm could enumerate. This fallback is for a larger class.
    if(!originalDimension||*originalDimension<=fullFibreEnumerationLimit)return {};
    auto lifted=generators;
    auto evidence=Json::array();
    Quotient algebra(parameters);
    auto& field=algebra.field;
    const auto one=parameters.constant(1);
    unsigned nilpotencePower=1;
    for(std::size_t axis=0;axis<coordinates.dependent.size();++axis) {
        const auto annihilator=coordinateAnnihilator(block,generators,coordinates,axis);
        if(!annihilator)return {};
        if(!inIdeal(block,*annihilator,generators))
            throw Error(4,"A coordinate elimination equation failed original ideal membership.");
        auto variableNames=coordinates.parameters;
        variableNames.insert(variableNames.begin(),coordinates.dependent[axis]);
        Ring univariate(block.context,{{"variables",variableNames}});
        const auto equation=transport(univariate,block,*annihilator);
        const auto coefficients=collect(parameters,equation,1);
        const auto inverse=field.reciprocal(field.fromFraction({coefficients.rbegin()->second,one}));
        FibrePolynomial monic;
        for(const auto& [power,coefficient]:coefficients)
            algebra.add(monic,power,field.multiply(field.fromFraction({coefficient,one}),inverse));
        const auto reduced=algebra.squareFreePart(monic);
        const auto exponent=algebra.verifiedMultiplicityBound(monic,reduced);
        if(!exponent)throw Error(4,"A generic coordinate annihilator has degree zero.");
        nilpotencePower+=exponent-1;
        auto liftedReduced=transport(block,univariate,clearDenominators(univariate,field,reduced));
        evidence.push_back({{"coordinate",coordinates.dependent[axis]},
            {"annihilator",block.source(*annihilator)},{"square_free_annihilator",block.source(liftedReduced)},{"multiplicity_bound",exponent}});
        if(reduced!=monic)lifted.push_back(std::move(liftedReduced));
    }
    if(lifted.size()==generators.size())return {};
    // Every added relation is nilpotent modulo the input over Q(parameters).
    // The quotient by all of them is a quotient of a finite tensor product of
    // separable algebras, hence reduced. It is exactly the generic radical.
    auto reducedBasis=compactBasis(block,groebner(block,lifted).generators);
    return ReducedFibre{std::move(reducedBasis),*originalDimension,nilpotencePower,std::move(evidence)};
}

const Polynomial& selectSmallSeparator(Ring& block,const std::vector<std::vector<Polynomial>>& primes,
        std::size_t index,const Polynomial& fallback) {
    const auto weight=[](const Polynomial& polynomial) {
        unsigned totalDegree=0;
        for(const auto& [monomial,coefficient]:polynomial) {
            (void)coefficient;
            totalDegree=std::max(totalDegree,degree(monomial));
        }
        return std::pair{totalDegree,polynomial.size()};
    };
    const auto* chosen=&fallback;
    for(const auto& candidate:primes[index]) {
        block.context.tick();
        if(weight(candidate)>=weight(*chosen))continue;
        bool distinguishes=true;
        for(std::size_t other=0;other<primes.size()&&distinguishes;++other)
            if(other!=index)distinguishes=!inIdeal(block,candidate,primes[other]);
        if(distinguishes)chosen=&candidate;
    }
    return *chosen;
}
