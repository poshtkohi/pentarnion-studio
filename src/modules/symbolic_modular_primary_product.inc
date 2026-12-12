// Independently certified finite and monomial blocks over the same prime field.

unsigned variableSupport(const ModularPolynomial& polynomial) {
    unsigned mask=0;
    for(const auto& [monomial,coefficient]:polynomial) {
        (void)coefficient;
        for(std::size_t axis=0;axis<monomial.size();++axis)
            if(monomial[axis])mask|=1u<<axis;
    }
    return mask;
}

ModularPolynomial transferAxes(ModularRing& target,const ModularPolynomial& input,
                               std::span<const std::size_t> read,std::span<const std::size_t> write) {
    auto result=target.zero();
    for(const auto& [powers,value]:input) {
        Monomial exponent{};
        for(std::size_t i=0;i<read.size();++i)exponent[write[i]]=powers[read[i]];
        if(degree(exponent)!=degree(powers))
            throw Error(4,"A prime-field primary block retained an excluded coordinate.");
        target.context.tick();
        result.emplace(exponent,value);
    }
    return result;
}

std::optional<Json> finiteMonomialProduct(Ring& source,ModularRing& ring,Residue prime,
                                           const Basis& basis,Json answer,FinitePrimaryData* retained=nullptr,
                                           std::vector<std::size_t>* retainedDimensions=nullptr) {
    unsigned finiteMask=0;
    std::vector<unsigned> supports;
    for(const auto& polynomial:basis.generators) {
        supports.push_back(variableSupport(polynomial));
        if(polynomial.size()>1)finiteMask|=supports.back();
    }
    // A monomial meeting the polynomial block belongs wholly to it.
    for(unsigned previous=~finiteMask;previous!=finiteMask;) {
        previous=finiteMask;
        for(const auto mask:supports)if(mask&finiteMask)finiteMask|=mask;
    }

    std::vector<std::string> finiteNames;
    std::vector<std::size_t> outerAxes,innerAxes;
    for(std::size_t axis=0;axis<source.ids.size();++axis) {
        if(!(finiteMask&(1u<<axis)))continue;
        innerAxes.push_back(finiteNames.size());
        outerAxes.push_back(axis);
        finiteNames.push_back(source.ids[axis]);
    }
    if(finiteNames.size()==source.ids.size()||(!finiteNames.empty()&&prime>maxPrimaryPrime))return {};

    std::vector<ModularPolynomial> ambientFinite;
    ideal_decomposition::MonomialIdeal monomial;
    for(std::size_t i=0;i<basis.generators.size();++i) {
        const auto& polynomial=basis.generators[i];
        if(supports[i]&finiteMask)ambientFinite.push_back(polynomial);
        else {
            if(polynomial.size()!=1||polynomial.begin()->second!=1)
                throw Error(4,"The reduced prime-field monomial sector was not monic.");
            ideal_decomposition::adjoinMonomial(source,monomial,polynomial.begin()->first);
        }
    }
    const auto monomialSplit=ideal_decomposition::monomialComponents(source,monomial);
    if(!monomialSplit.complete)return {};

    FinitePrimaryData extended{{Basis{}},{Basis{}}};
    Json finiteEvidence=Json::object();
    std::size_t finiteDimension=1,finiteRadicalDimension=1;
    if(!finiteNames.empty()) {
        Ring fibre(source.context,{{"variables",finiteNames},{"order",answer.at("order")}});
        ModularRing core(fibre,prime);
        std::vector<ModularPolynomial> projected;
        for(const auto& polynomial:ambientFinite) {
            auto value=transferAxes(core,polynomial,outerAxes,innerAxes);
            if(transferAxes(ring,value,innerAxes,outerAxes)!=polynomial)
                throw Error(4,"Prime-field fibre projection failed exact round-trip.");
            projected.push_back(std::move(value));
        }
        const auto coreBasis=reducedBasis(core,projected);
        FinitePrimaryData local;
        finiteEvidence=finitePrimary(fibre,core,prime,coreBasis,Json{{"variables",finiteNames}},&local);
        if(!finiteEvidence.at("complete").get<int>())return {};
        if(local.primary.empty()||local.primary.size()!=local.radicals.size())
            throw Error(4,"The proper finite primary block returned no matching components.");
        finiteDimension=finiteEvidence.at("quotient_dimension").get<std::size_t>();
        finiteRadicalDimension=finiteEvidence.at("radical_dimension").get<std::size_t>();
        const auto lift=[&](std::vector<Basis>& bases) {
            for(auto& component:bases) {
                for(auto& polynomial:component.generators)
                    polynomial=transferAxes(ring,polynomial,innerAxes,outerAxes);
                component.certificates.clear();
            }
        };
        lift(local.primary);
        lift(local.radicals);
        extended=std::move(local);
    }
    if(monomialSplit.components.size()>ideal_decomposition::componentLimit/extended.primary.size())return {};

    // Extension and intersection commute over the coefficient field.
    // Each product leaf consists of a finite local algebra, truncated
    // coordinate powers, and free polynomial variables. Modulo its
    // nilpotent maximal coefficient ideal it is a polynomial domain.
    std::vector<Basis> primary,radicals;
    std::size_t krullDimension=0;
    std::vector<std::size_t> dimensions;
    const auto append=[&](auto& target,const auto& powers) {
        for(const auto& polynomial:powers) {
            if(polynomial.empty())continue;
            auto value=ring.zero();
            value.emplace(polynomial.begin()->first,1);
            target.push_back(std::move(value));
        }
    };
    for(std::size_t i=0;i<extended.primary.size();++i)
        for(const auto& branch:monomialSplit.components) {
            auto generators=extended.primary[i].generators;
            auto primes=extended.radicals[i].generators;
            append(generators,branch.primary);
            append(primes,branch.prime);
            const auto dimension=source.ids.size()-finiteNames.size()-
                static_cast<std::size_t>(std::count_if(branch.prime.begin(),branch.prime.end(),
                    [](const auto& polynomial){return !polynomial.empty();}));
            dimensions.push_back(dimension);
            krullDimension=std::max(krullDimension,dimension);
            for(const auto& polynomial:basis.generators)
                if(!ring.divide(polynomial,generators).remainder.empty())
                    throw Error(4,"A prime-field product component lost an original generator.");
            if(generators.empty())generators.push_back(ring.zero());
            if(primes.empty())primes.push_back(ring.zero());
            primary.push_back({std::move(generators),{}});
            radicals.push_back({std::move(primes),{}});
        }

    const bool monomialOnly=finiteNames.empty();
    const auto method=monomialOnly?"monomial_intersection":
        monomial.empty()?"finite_fibre_polynomial_extension":"finite_fibre_monomial_product";
    std::vector<std::string> remaining;
    for(std::size_t i=0;i<source.ids.size();++i)
        if(!(finiteMask&(1u<<i)))remaining.push_back(source.ids[i]);
    answer.update(primaryRows(ring,primary));
    answer.update(Json{{"representation","prime_field_primary_decomposition"},{"complete",1},
        {"outcome",basis.generators.empty()?"zero_ideal":"primary_decomposition_certified"},
        {"evidence","checked_prime_field_product_and_monomial_intersection"},{"decomposition_method",method},
        {"component_count",primary.size()},{"radical_components",primaryRows(ring,radicals)},
        {"quotient_dimension",-1},{"radical_dimension",-1},{"krull_dimension",krullDimension},{"component_krull_dimensions",dimensions},
        {"fibre_dimension",finiteDimension},{"fibre_radical_dimension",finiteRadicalDimension},
        {"finite_coordinates",finiteNames},{"remaining_coordinates",remaining},
        {"finite_primary_evidence",std::move(finiteEvidence)},{"monomial_evidence",monomialSplit.details},
        {"input_basis",ring.sources(basis.generators)}});
    if(retained)*retained={std::move(primary),std::move(radicals)};
    if(retainedDimensions)*retainedDimensions=std::move(dimensions);
    return answer;
}
