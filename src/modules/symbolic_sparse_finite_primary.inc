// Exact finite primary factorization by lifting projectors from the radical.
#ifdef PENTA_HAVE_FLINT
const Polynomial* univariateAnnihilator(const Groebner& basis,std::size_t axis) {
    const Polynomial* candidate=nullptr;
    for(const auto& generator:basis.generators) {
        const auto exponent=generator.rbegin()->first[axis];
        if(!exponent||(candidate&&exponent>=candidate->rbegin()->first[axis]))continue;
        const auto univariate=std::ranges::all_of(generator,[&](const auto& term) {
            return degree(term.first)==term.first[axis];
        });
        if(univariate)candidate=&generator;
    }
    return candidate;
}

Polynomial coordinateAnnihilator(Ring& ring,const Groebner& basis,std::size_t axis) {
    if(const auto* univariate=univariateAnnihilator(basis,axis))return *univariate;
    auto names=ring.ids;
    std::rotate(names.begin()+axis,names.begin()+axis+1,names.end());
    Ring ordered(ring.context,{{"variables",names},{"order","lex"}});
    const auto reordered=groebner(ordered,transport(ordered,ring,basis.generators));
    const auto* univariate=univariateAnnihilator(reordered,names.size()-1);
    if(!univariate)throw Error(4,"A finite quotient failed univariate elimination.");
    auto result=transport(ring,ordered,*univariate);
    if(!inIdeal(ring,result,basis.generators))
        throw Error(4,"A univariate annihilator failed exact ideal membership.");
    return result;
}

// Count standard monomials by splitting their finite bounding box only
// at exponents of leading generators. Every resulting cell has the same
// divisibility test throughout and contributes its volume or zero.
std::uint64_t countStandardBoxes(Ring& ring,const std::vector<unsigned>& powers,
                                 const MonomialIdeal& leading,std::size_t axis) {
    ring.context.tick(1+leading.size());
    if(leading.empty()) {
        std::uint64_t volume=1;
        for(std::size_t i=axis;i<powers.size();++i)volume*=powers[i];
        return volume;
    }
    if(axis==powers.size())return 0;
    std::vector<unsigned> ends{0,powers[axis]};
    for(const auto& monomial:leading)
        if(monomial[axis]<powers[axis])ends.push_back(monomial[axis]);
    std::ranges::sort(ends);
    ends.erase(std::unique(ends.begin(),ends.end()),ends.end());
    std::uint64_t count=0;
    for(std::size_t i=1;i<ends.size();++i) {
        MonomialIdeal active;
        for(const auto& monomial:leading)
            if(monomial[axis]<=ends[i-1])active.push_back(monomial);
        count+=(ends[i]-ends[i-1])*countStandardBoxes(ring,powers,active,axis+1);
    }
    return count;
}

std::uint64_t sparseQuotientDimension(Ring& ring,const Groebner& basis,const std::vector<unsigned>& powers) {
    MonomialIdeal mixed;
    for(const auto& generator:basis.generators) {
        const auto& monomial=generator.rbegin()->first;
        bool meetsBox=true;
        for(std::size_t i=0;i<powers.size();++i)if(monomial[i]>=powers[i])meetsBox=false;
        if(meetsBox)adjoinMonomial(ring,mixed,monomial);
    }
    return countStandardBoxes(ring,powers,mixed,0);
}

std::optional<Decomposition> sparseFiniteComponents(Ring& ring,const std::vector<Polynomial>& originals,
                                                   const Groebner& basis,const std::vector<unsigned>& powers,
                                                   std::size_t trials) {
    using namespace zero_dimensional_radical;
    const auto one=ring.constant(1);
    std::vector<Polynomial> radicalGenerators;
    std::size_t nilpotenceBound=1;
    auto annihilators=Json::array();
    for(std::size_t axis=0;axis<ring.ids.size();++axis) {
        const auto annihilator=coordinateAnnihilator(ring,basis,axis);
        const auto repeated=ring.gcd(annihilator,ring.derivative(annihilator,axis));
        const auto squareFree=ring.exactQuotient(annihilator,repeated);
        if(ring.gcd(squareFree,ring.derivative(squareFree,axis))!=one)
            throw Error(4,"A coordinate's reduced annihilator is not square-free.");
        auto power=norm(ring,basis,squareFree);
        std::size_t exponent=1;
        while(!power.empty()) {
            if(exponent>=maxDegree)
                throw Error(4,"A reduced coordinate annihilator failed its exact nilpotence bound.");
            power=norm(ring,basis,ring.multiply(power,power));
            exponent*=2;
        }
        nilpotenceBound+=exponent-1;
        if(!inIdeal(ring,squareFree,basis.generators))radicalGenerators.push_back(squareFree);
        annihilators.push_back({{"coordinate",ring.ids[axis]},{"annihilator",ring.source(annihilator)},
                               {"square_free",ring.source(squareFree)},{"nilpotence_exponent",exponent}});
    }

    // The appended powers vanish modulo I. Conversely their square-free
    // coordinate equations define a finite tensor product of separable
    // algebras over Q, so every quotient of that algebra is reduced.
    // Thus the new ideal is exactly the radical of I.
    const auto compact=compactBasis(ring,basis.generators);
    for(const auto& polynomial:compact) {
        if(auto remainder=ring.divide(polynomial,radicalGenerators).remainder;!remainder.empty())
            radicalGenerators.push_back(std::move(remainder));
    }
    const auto radical=groebner(ring,radicalGenerators);
    const auto monomials=standardMonomials(ring,radical,leadingPurePowers(ring,radical));
    if(!monomials)return {};
    const auto reduced=finiteComponents(ring,radicalGenerators,radical,*monomials,trials);
    if(!reduced.complete)return {};

    auto dimensions=Json::array(),lengths=Json::array(),lifted=Json::array();
    std::vector<Polynomial> projectors;
    auto sum=ring.zero();
    std::uint64_t total=0;
    Decomposition result;
    for(std::size_t i=0;i<reduced.components.size();++i) {
        const auto reducedProjector=ring.polynomial(reduced.details.at("projectors").at(i));
        auto projector=norm(ring,basis,reducedProjector);
        const auto defectOf=[&](const Polynomial& value) {
            auto defect=ring.multiply(value,value);
            ring.addScaled(defect,value,{},-1);
            return norm(ring,basis,std::move(defect));
        };
        auto defect=defectOf(projector);
        if(!inIdeal(ring,defect,radical.generators))
            throw Error(4,"A CRT projector failed idempotence in the reduced quotient.");
        std::size_t corrections=0;
        for(std::size_t exponent=1;!defect.empty();exponent*=2) {
            if(exponent>=nilpotenceBound)
                throw Error(4,"Idempotent lifting failed its exact nilpotence bound.");
            // Newton's polynomial 3e^2-2e^3 squares the current defect
            // up to a factor and preserves the representative modulo sqrt(I).
            auto multiplier=one;
            ring.addScaled(multiplier,projector,{},-2);
            auto next=ring.multiply(multiplier,defect);
            ring.addScaled(next,projector,{},1);
            projector=norm(ring,basis,std::move(next));
            defect=defectOf(projector);
            ++corrections;
        }
        auto difference=projector;
        ring.addScaled(difference,reducedProjector,{},-1);
        if(projector.empty()||!inIdeal(ring,difference,radical.generators))
            throw Error(4,"A lifted idempotent changed its reduced component.");
        for(const auto& other:projectors)
            if(!inIdeal(ring,ring.multiply(projector,other),basis.generators))
                throw Error(4,"Two lifted finite projectors failed orthogonality.");
        ring.addScaled(sum,projector,{},1);
        projectors.push_back(projector);
        lifted.push_back({{"index",i+1},{"reduced_projector",ring.source(reducedProjector)},
                          {"newton_steps",corrections}});

        auto complement=one;
        ring.addScaled(complement,projector,{},-1);
        auto primaryGenerators=originals;
        primaryGenerators.push_back(complement);
        const auto primaryBasis=groebner(ring,primaryGenerators);
        auto localRadicalGenerators=compactBasis(ring,radical.generators);
        localRadicalGenerators.push_back(std::move(complement));
        const auto localRadical=groebner(ring,localRadicalGenerators);
        const auto expectedPrime=groebner(ring,reduced.components[i].prime);
        if(!sameIdeal(ring,localRadical.generators,expectedPrime.generators))
            throw Error(4,"A lifted primary ideal failed the expected radical check.");
        const auto dimension=sparseQuotientDimension(ring,primaryBasis,leadingPurePowers(ring,primaryBasis));
        const auto residueDegree=reduced.details.at("residue_degrees").at(i).get<std::uint64_t>();
        if(!dimension||!residueDegree||dimension%residueDegree)
            throw Error(4,"A lifted primary dimension disagrees with its residue field degree.");
        total+=dimension;
        dimensions.push_back(dimension);
        lengths.push_back(dimension/residueDegree);
        result.components.push_back({compactBasis(ring,primaryBasis.generators),
                                     compactBasis(ring,expectedPrime.generators)});
    }
    const auto dimension=sparseQuotientDimension(ring,basis,powers);
    if(norm(ring,basis,std::move(sum))!=one||dimension!=total)
        throw Error(4,"Lifted idempotents did not reconstruct the full finite quotient.");

    result.method="sparse_radical_projector_lift";
    result.text="The reduced rational components and the orthogonal idempotents lifting them to the full quotient were verified.";
    result.details={{"quotient_dimension",dimension},{"radical_dimension",monomials->size()},
        {"trials",reduced.details.at("trials")},{"projectors",ring.sources(projectors)},
        {"component_dimensions",std::move(dimensions)},{"component_lengths",std::move(lengths)},
        {"residue_degrees",reduced.details.at("residue_degrees")},{"coordinate_annihilators",std::move(annihilators)},
        {"nilpotent_ideal_exponent_bound",nilpotenceBound},{"projector_lift",std::move(lifted)},
        {"reduced_quotient_certificate",reduced.details}};
    return result;
}

std::optional<Decomposition> trySparseFiniteComponents(Ring& ring,const std::vector<Polynomial>& originals,
                                                      const Groebner& basis,const std::vector<unsigned>& powers,
                                                      std::size_t trials) {
    try {
        return sparseFiniteComponents(ring,originals,basis,powers,trials);
    } catch(const Error& failure) {
        if(failure.status!=7)throw;
        ring.context.tick();
        return {};
    }
}
#endif
