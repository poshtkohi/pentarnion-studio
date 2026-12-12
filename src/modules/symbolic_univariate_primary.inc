// Included after the exact polynomial factorization helpers.
namespace univariate_primary {

struct Bezout {
    Polynomial common,left,right;
};

Bezout extendedGcd(Ring& ring,Polynomial a,Polynomial b) {
    auto sa=ring.constant(1),sb=ring.zero();
    auto ta=ring.zero(),tb=ring.constant(1);
    while(!b.empty()) {
        auto division=ring.divide(a,{b});
        ring.addScaled(sa,ring.multiply(division.quotients[0],sb),{},-1);
        ring.addScaled(ta,ring.multiply(division.quotients[0],tb),{},-1);
        std::swap(sa,sb);
        std::swap(ta,tb);
        a=std::move(b);
        b=std::move(division.remainder);
    }
    if(a.empty())return {ring.zero(),ring.zero(),ring.zero()};
    const auto scale=Rational(1)/a.rbegin()->second;
    auto left=ring.zero(),right=ring.zero();
    ring.addScaled(left,sa,{},scale);
    ring.addScaled(right,ta,{},scale);
    return {ring.monic(a),std::move(left),std::move(right)};
}

Json compute(Ring& ring,const Json& request) {
    if(ring.ids.size()!=1||ring.context.complex()||ring.context.approximate())
        throw Error(1,"Univariate primary decomposition requires Q and one real polynomial coordinate.");
    auto generators=ring.polynomials(request.at("entries"),8);
    if(ring.context.approximate()||!ring.context.conditions().empty())
        throw Error(1,"Univariate ideal generators must be exact polynomials with no unresolved source conditions.");
    for(const auto& f:generators)
        if(!f.empty()&&degree(f.rbegin()->first)>32)
            throw Error(7,"The univariate primary decomposition degree cap is 32.");

    auto g=ring.zero();
    std::vector<Polynomial> multipliers;
    for(const auto& f:generators) {
        auto bezout=extendedGcd(ring,g,f);
        for(auto& h:multipliers)h=ring.multiply(h,bezout.left);
        multipliers.push_back(std::move(bezout.right));
        g=std::move(bezout.common);
    }
    auto combination=ring.zero();
    for(std::size_t i=0;i<generators.size();++i) {
        ring.addScaled(combination,ring.multiply(multipliers[i],generators[i]),{},1);
        if(!g.empty()&&!ring.divide(generators[i],{g}).remainder.empty())
            throw Error(4,"A supplied generator is outside the computed principal ideal.");
    }
    if(combination!=g)throw Error(4,"The univariate ideal generator failed its Bezout identity.");

    const bool zero=g.empty();
    const bool unit=!zero&&constantPolynomial(g);
    auto radical=ring.constant(zero?0:1);
    auto rows=Json::array(),multiplicities=Json::array();
    if(!zero&&!unit) {
        requireBoundedFactorInput(ring,g);
        auto factors=factorWithFlint(ring,g,false);
        std::sort(factors.begin(),factors.end(),[](const auto& a,const auto& b){return a.value<b.value;});
        auto reconstructed=ring.constant(1),sum=ring.zero();
        std::vector<Polynomial> projectors;
        for(const auto& factor:factors) {
            const auto primary=ring.power(factor.value,factor.multiplicity);
            const auto cofactor=ring.exactQuotient(g,primary);
            const auto decomposition=extendedGcd(ring,cofactor,primary);
            if(decomposition.common!=ring.constant(1))
                throw Error(4,"The proposed primary components are not pairwise coprime.");
            auto projector=ring.divide(ring.multiply(decomposition.left,cofactor),{g}).remainder;
            if(ring.divide(projector,{primary}).remainder!=ring.constant(1)||
               !ring.divide(projector,{cofactor}).remainder.empty())
                throw Error(4,"A projected residue failed its primary congruences.");
            auto projectorCheck=ring.multiply(projector,projector);
            ring.addScaled(projectorCheck,projector,{},-1);
            if(!ring.divide(std::move(projectorCheck),{g}).remainder.empty())
                throw Error(4,"A projected residue failed idempotence.");
            for(const auto& earlier:projectors) {
                if(!ring.divide(ring.multiply(earlier,projector),{g}).remainder.empty())
                    throw Error(4,"Two projected residues failed orthogonality.");
            }
            reconstructed=ring.multiply(reconstructed,primary);
            radical=ring.multiply(radical,factor.value);
            ring.addScaled(sum,projector,{},1);
            rows.push_back(ring.source(factor.value));
            rows.push_back(ring.source(primary));
            rows.push_back(ring.source(projector));
            multiplicities.push_back(factor.multiplicity);
            projectors.push_back(std::move(projector));
        }
        if(reconstructed!=g||ring.divide(std::move(sum),{g}).remainder!=ring.constant(1))
            throw Error(4,"The exact primary product or projector partition failed verification.");
    }
    return {{"execution","completed"},{"coverage","complete_for_declared_scope"},
        {"verification","exact_primary_and_crt_checked"},{"evidence","exact_primary_and_crt_checked"},
        {"representation","univariate_primary_ideal_decomposition"},{"outcome",zero?"zero_ideal":unit?"unit_ideal":"decomposed"},
        {"rows",multiplicities.size()},{"columns",3},{"entries",std::move(rows)},{"multiplicities",std::move(multiplicities)},
        {"monic_generator",ring.source(g)},{"radical_generator",ring.source(radical)},{"bezout",ring.sources(multipliers)},
        {"conditions",Json::array()},{"text","Exact univariate primary powers with pairwise orthogonal CRT projectors."}};
}
} // namespace univariate_primary
