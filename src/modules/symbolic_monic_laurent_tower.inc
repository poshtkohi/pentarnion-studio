// Work in the Laurent localization of a monic binomial tower. Its
// normal monomials form a free basis over the free-coordinate ring,
// so localizing at the product of the free coordinates is injective.
using LaurentMonomial=std::pair<Monomial,Monomial>;

std::optional<LaurentMonomial> laurentTorsionCoordinate(Ring& ring,const smith::Form& form,
                                                       std::size_t generator,Json& exponents) {
    using namespace quadratic_field;
    Field rational(ring.context);
    const auto n=ring.ids.size();
    ExactMatrix right(n,n);
    for(std::size_t row=0;row<n;++row)
        for(std::size_t col=0;col<n;++col)right(row,col).scalar=Rational(form.right[row][col]);
    const auto inverse=exactReduce(rational,right);
    checkReduction(rational,right,inverse);
    if(inverse.rref!=exactIdentity<>(n))
        throw Error(4,"The verified Laurent change of exponent basis was not invertible.");
    LaurentMonomial result;
    for(std::size_t axis=0;axis<n;++axis) {
        const auto& value=inverse.transform(generator,axis).scalar;
        if(denominator(value)!=1)
            throw Error(4,"A unimodular Laurent exponent inverse contains a noninteger entry.");
        if(value < -static_cast<int>(maxDegree)||value > maxDegree)return {};
        const auto exponent=value.convert_to<int>();
        if(exponent>=0)result.first[axis]=static_cast<std::uint8_t>(exponent);
        else result.second[axis]=static_cast<std::uint8_t>(-exponent);
        exponents.push_back(exponent);
    }
    if(degree(result.first)>maxDegree||degree(result.second)>maxDegree)return {};
    return result;
}

std::vector<std::pair<unsigned,Polynomial>> cyclotomicFactors(Ring& ring,unsigned order) {
    std::vector<std::pair<unsigned,Polynomial>> factors;
    const auto binomial=[&](unsigned power){
        auto value=ring.constant(-1);
        Monomial exponent{};
        exponent[0]=static_cast<std::uint8_t>(power);
        ring.addTerm(value,exponent,1);
        return value;
    };
    auto product=ring.constant(1);
    for(unsigned divisor=1;divisor<=order;++divisor) {
        if(order%divisor!=0)continue;
        auto factor=binomial(divisor);
        for(const auto& [previous,polynomial]:factors)
            if(divisor%previous==0)factor=ring.exactQuotient(std::move(factor),polynomial);
        if(factor.empty()||constantPolynomial(factor)||factor.rbegin()->second!=1)
            throw Error(4,"An exact cyclotomic factor failed its monic nonconstant check.");
        product=ring.multiply(product,factor);
        factors.emplace_back(divisor,std::move(factor));
    }
    if(product!=binomial(order))
        throw Error(4,"The exact cyclotomic product did not recover the Laurent torsion relation.");
    return factors;
}

using LaurentExponents=std::array<int,maxVariables>;

LaurentExponents signedLaurent(const LaurentMonomial& coordinate) {
    LaurentExponents result{};
    std::transform(coordinate.first.begin(),coordinate.first.end(),coordinate.second.begin(),result.begin(),
                   [](int positive,int negative){return positive-negative;});
    return result;
}

LaurentExponents reduceLaurent(LaurentExponents exponent,const MonicTowerShape& shape) {
    for(const auto& relation:shape.relations) {
        const auto degree=static_cast<int>(relation.degree);
        auto remainder=exponent[relation.axis]%degree;
        if(remainder>degree/2)remainder-=degree;
        if(remainder<-degree/2)remainder+=degree;
        const auto multiples=(exponent[relation.axis]-remainder)/degree;
        exponent[relation.axis]=remainder;
        for(const auto axis:shape.free)exponent[axis]+=multiples*relation.rhs[axis];
    }
    return exponent;
}

// Find a monomial whose value is a primitive root on this character.
// Reachability of residue 1 is checked in the cyclic image itself.
LaurentExponents primitiveLaurentCoordinate(Ring& ring,const std::vector<LaurentExponents>& coordinates,
                                            const std::vector<unsigned>& character,unsigned order) {
    std::vector<std::optional<LaurentExponents>> reached(order);
    std::vector<unsigned> queue{0};
    reached[0]=LaurentExponents{};
    for(std::size_t head=0;head<queue.size();++head) {
        const auto residue=queue[head];
        for(std::size_t j=0;j<character.size();++j) {
            for(const int direction:{1,-1}) {
                ring.context.tick();
                const auto increment=direction>0?character[j]:order-character[j];
                const auto next=(residue+increment)%order;
                if(reached[next])continue;
                auto exponent=*reached[residue];
                for(std::size_t axis=0;axis<exponent.size();++axis)
                    exponent[axis]+=direction*coordinates[j][axis];
                if(next==1)return exponent;
                reached[next]=exponent;
                queue.push_back(next);
            }
        }
    }
    throw Error(4,"The Laurent character does not generate its computed cyclic image.");
}

Polynomial clearLaurentPowers(Ring& ring,const std::vector<std::pair<LaurentExponents,Rational>>& terms) {
    auto minimum=terms.front().first;
    for(const auto& [exponent,coefficient]:terms) {
        (void)coefficient;
        for(std::size_t axis=0;axis<minimum.size();++axis)minimum[axis]=std::min(minimum[axis],exponent[axis]);
    }
    // Every coordinate is invertible in the Laurent ring. Remove
    // all common powers to keep the exact saturation small.
    auto result=ring.zero();
    for(const auto& [exponent,coefficient]:terms) {
        Monomial term{};
        for(std::size_t axis=0;axis<term.size();++axis) {
            const auto power=exponent[axis]-minimum[axis];
            if(power>static_cast<int>(maxDegree))throw Error(7,"Cleared Laurent exponent exceeds the polynomial limit.");
            term[axis]=static_cast<std::uint8_t>(power);
        }
        if(degree(term)>maxDegree)throw Error(7,"Cleared Laurent degree exceeds the polynomial limit.");
        ring.addTerm(result,term,coefficient);
    }
    return result;
}

std::optional<Decomposition> noncyclicLaurentComponents(
    Ring& ring,const std::vector<Polynomial>& compact,const MonicTowerShape& shape,
    const smith::Form& form,const std::vector<unsigned>& orders,unsigned groupSize) {
    const auto modulus=orders.back();
    std::vector<unsigned> automorphisms;
    unsigned fixedSum=0;
    for(unsigned unit=1;unit<modulus;++unit) {
        ring.context.tick();
        if(std::gcd(unit,modulus)!=1)continue;
        automorphisms.push_back(unit);
        unsigned fixed=1;
        for(const auto order:orders)fixed*=std::gcd(order,unit-1);
        fixedSum+=fixed;
    }
    if(fixedSum%automorphisms.size()!=0)
        throw Error(4,"The Laurent character orbit count is not integral.");
    const auto orbitCount=fixedSum/automorphisms.size();
    if(orbitCount>componentLimit)return {};
    const auto rank=shape.relations.size();
    std::vector<LaurentExponents> coordinates;
    auto coordinateEvidence=Json::array();
    for(std::size_t i=rank-orders.size();i<rank;++i) {
        auto exponents=Json::array();
        const auto coordinate=laurentTorsionCoordinate(ring,form,i,exponents);
        if(!coordinate)return {};
        coordinates.push_back(reduceLaurent(signedLaurent(*coordinate),shape));
        coordinateEvidence.push_back(std::vector<int>(coordinates.back().begin(),
                                                       coordinates.back().begin()+ring.ids.size()));
    }

    Ring univariate(ring.context,{{"variables",{"penta_laurent_character"}}});
    const auto factors=cyclotomicFactors(univariate,modulus);
    Monomial localizer{};
    for(const auto axis:shape.free)localizer[axis]=1;
    const auto freeProduct=monomial(ring,localizer);
    std::set<std::vector<unsigned>> visited;
    auto orbitEvidence=Json::array();
    Decomposition result;
    for(unsigned index=0;index<groupSize;++index) {
        ring.context.tick();
        auto code=index;
        std::vector<unsigned> character;
        for(const auto order:orders) {
            character.push_back((code%order)*(modulus/order));
            code/=order;
        }
        if(visited.contains(character))continue;
        const auto divisor=std::accumulate(character.begin(),character.end(),modulus,
            [](unsigned left,unsigned right){return std::gcd(left,right);});
        const auto order=modulus/divisor;
        const auto factor=std::ranges::find_if(factors,[&](const auto& row){return row.first==order;});
        if(factor==factors.end())throw Error(4,"An expected cyclotomic polynomial is missing.");
        const auto previous=visited.size();
        for(const auto automorphism:automorphisms) {
            ring.context.tick();
            auto conjugate=character;
            for(auto& phase:conjugate)phase=(phase*automorphism)%modulus;
            visited.insert(std::move(conjugate));
        }
        const auto orbitSize=visited.size()-previous;
        if(orbitSize!=degree(factor->second.rbegin()->first))
            throw Error(4,"Laurent character orbit size disagrees with its cyclotomic degree.");

        auto reducedCharacter=character;
        for(auto& phase:reducedCharacter)phase/=divisor;
        LaurentExponents primitive{};
        auto generators=compact;
        if(order>1) {
            primitive=reduceLaurent(primitiveLaurentCoordinate(ring,coordinates,reducedCharacter,order),shape);
            std::vector<std::pair<LaurentExponents,Rational>> terms;
            for(const auto& [powers,coefficient]:factor->second) {
                auto exponent=primitive;
                for(auto& power:exponent)power*=powers[0];
                terms.emplace_back(reduceLaurent(exponent,shape),coefficient);
            }
            auto cleared=clearLaurentPowers(ring,terms);
            if(cleared.empty())throw Error(4,"A Laurent primitive coordinate collapsed in the exponent lattice.");
            generators.push_back(std::move(cleared));
        }
        for(std::size_t j=0;j<coordinates.size();++j) {
            auto exponent=primitive;
            auto power=static_cast<int>(reducedCharacter[j]);
            if(reducedCharacter[j]>order/2)power-=static_cast<int>(order);
            for(auto& entry:exponent)entry*=power;
            auto relation=clearLaurentPowers(ring,{{coordinates[j],1},{reduceLaurent(exponent,shape),-1}});
            if(!relation.empty())generators.push_back(std::move(relation));
        }
        const auto basis=compactBasis(ring,groebner(ring,generators).generators);
        auto contracted=saturation(ring,basis,freeProduct);
        if(unitIdeal(contracted))throw Error(4,"A Laurent character prime contracted to the unit ideal.");
        result.components.push_back({contracted,std::move(contracted)});
        orbitEvidence.push_back({{"phase_numerators",character},{"primitive_order",order},{"orbit_size",orbitSize},
                                 {"primitive_exponents",std::vector<int>(primitive.begin(),primitive.begin()+ring.ids.size())}});
    }
    if(visited.size()!=groupSize||result.components.size()!=orbitCount)
        throw Error(4,"Laurent character enumeration did not cover the torsion group.");
    verifyPrimaryIntersection(ring,compact,result.components);
    result.method="monic_laurent_abelian_torsion";
    result.text="The rational Galois orbits of Laurent characters give verified prime contractions.";
    result.details={{"laurent_certificate","smith_lattice_and_galois_orbits"},
        {"laurent_torsion_order",groupSize},{"laurent_torsion_exponent",modulus},
        {"laurent_torsion_coordinates",std::move(coordinateEvidence)},
        {"laurent_character_orbits",std::move(orbitEvidence)},{"laurent_localizer",ring.source(freeProduct)}};
    return result;
}

std::optional<Decomposition> monicLaurentTower(Ring& ring,const std::vector<Polynomial>& compact,
                                              const MonicTowerShape& shape) {
    using integer_matrix::IntegerMatrix;
    const auto n=ring.ids.size(),rank=shape.relations.size();
    IntegerMatrix relations(rank,std::vector<Integer>(n));
    for(std::size_t row=0;row<rank;++row) {
        const auto& relation=shape.relations[row];
        relations[row][relation.axis]=relation.degree;
        for(const auto axis:shape.free)relations[row][axis]=-static_cast<int>(relation.rhs[axis]);
    }
    const auto smithForm=smith::reduce(ring.context,relations);
    smith::verify(ring.context,relations,smithForm);
    if(smithForm.rank!=rank)throw Error(4,"A monic Laurent relation unexpectedly lost lattice rank.");
    auto invariants=Json::array();
    std::vector<unsigned> nonunitInvariants;
    unsigned groupSize=1;
    for(std::size_t row=0;row<rank;++row) {
        const auto& value=smithForm.value[row][row];
        if(value>64/groupSize)return {};
        const auto size=value.convert_to<unsigned>();
        groupSize*=size;
        if(size!=1)nonunitInvariants.push_back(size);
        invariants.push_back(size);
    }
    const auto order=groupSize;
    if(nonunitInvariants.size()>1) {
        if(n>=maxVariables)return {};
        auto result=noncyclicLaurentComponents(ring,compact,shape,smithForm,nonunitInvariants,groupSize);
        if(result)result->details["laurent_smith_invariants"]=std::move(invariants);
        return result;
    }

    Decomposition result;
    result.details={{"laurent_smith_invariants",std::move(invariants)},{"laurent_torsion_order",order},
                    {"laurent_certificate","smith_lattice_and_cyclotomic_contractions"}};
    if(order==1) {
        result.method="monic_laurent_tower_prime";
        result.text="The verified monic Laurent tower has a torsion-free exponent lattice quotient.";
        result.components.push_back({compact,compact});
        return result;
    }
    if(n>=maxVariables)return {};
    auto exponents=Json::array();
    const auto coordinate=laurentTorsionCoordinate(ring,smithForm,rank-1,exponents);
    if(!coordinate)return {};

    Ring univariate(ring.context,{{"variables",{"penta_laurent_torsion"}}});
    const auto factors=cyclotomicFactors(univariate,order);
    if(factors.size()>componentLimit)return {};
    const auto [positive,negative]=*coordinate;
    const auto numerator=monomial(ring,positive),denominator=monomial(ring,negative);
    const auto maximumDegree=std::max(degree(positive),degree(negative));
    Monomial localizer{};
    for(const auto axis:shape.free)localizer[axis]=1;
    const auto freeProduct=monomial(ring,localizer);
    auto orders=Json::array();
    for(const auto& [index,factor]:factors) {
        const auto factorDegree=degree(factor.rbegin()->first);
        if(factorDegree*maximumDegree>maxDegree)return {};
        auto cleared=ring.zero();
        for(const auto& [powers,coefficient]:factor) {
            const auto k=static_cast<unsigned>(powers[0]);
            const auto term=ring.multiply(ring.power(numerator,k),ring.power(denominator,factorDegree-k));
            ring.addScaled(cleared,term,{},coefficient);
        }
        auto generators=compact;
        generators.push_back(std::move(cleared));
        const auto basis=compactBasis(ring,groebner(ring,generators).generators);
        auto contracted=saturation(ring,basis,freeProduct);
        if(unitIdeal(contracted))throw Error(4,"A Laurent cyclotomic component contracted to the unit ideal.");
        result.components.push_back({contracted,std::move(contracted)});
        orders.push_back(index);
    }
    verifyPrimaryIntersection(ring,compact,result.components);
    result.method="monic_laurent_cyclic_torsion";
    result.text="The checked cyclotomic prime contractions reconstruct the monic binomial ideal.";
    result.details["laurent_torsion_exponents"]=std::move(exponents);
    result.details["laurent_cyclotomic_orders"]=std::move(orders);
    result.details["laurent_localizer"]=ring.source(freeProduct);
    return result;
}

std::optional<Decomposition> tryMonicLaurentTower(Ring& ring,const std::vector<Polynomial>& compact,
                                                 const MonicTowerShape& shape) {
    try {
        return monicLaurentTower(ring,compact,shape);
    } catch(const Error& failure) {
        if(failure.status!=7)throw;
        ring.context.tick();
        return {};
    }
}
