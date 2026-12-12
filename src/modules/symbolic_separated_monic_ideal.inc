#ifdef PENTA_HAVE_FLINT
std::optional<Decomposition> separatedMonicComponents(Ring& ring,const std::vector<Polynomial>& compact) {
    constexpr unsigned factorDegreeLimit=64;
    if(compact.size()<2||ring.ids.size()>7)return {};
    std::vector<std::size_t> axes;
    std::array<bool,maxVariables> dependent{};
    std::uint64_t fibreDimension=1;
    for(const auto& relation:compact) {
        const auto& [leading,coefficient]=*relation.rbegin();
        if(coefficient!=1||support(leading)!=1||degree(leading)<2)return {};
        const auto axis=static_cast<std::size_t>(std::ranges::find_if(leading,[](int e){return e!=0;})-leading.begin());
        if(dependent[axis])return {};
        dependent[axis]=true;
        axes.push_back(axis);
        fibreDimension*=degree(leading);
    }
    // The existing finite and generic quotient paths already enumerate
    // fibres of this size. Keep those paths and their detailed evidence.
    if(fibreDimension<=32)return {};
    for(std::size_t i=0;i<compact.size();++i)
        for(const auto& [monomial,coefficient]:compact[i]) {
            (void)coefficient;
            ring.context.tick();
            for(std::size_t j=0;j<axes.size();++j)
                if(j!=i&&monomial[axes[j]])return {};
        }

    struct FactorPower {
        Polynomial prime;
        Polynomial primary;
        unsigned degree;
        unsigned multiplicity;
    };
    std::vector<std::vector<FactorPower>> choices;
    std::size_t componentCount=1;
    for(std::size_t i=0;i<compact.size();++i) {
        const auto& relation=compact[i];
        requireBoundedFactorInput(ring,relation,7,factorDegreeLimit);
        auto factors=factorWithFlint(ring,relation,false,factorDegreeLimit);
        std::ranges::sort(factors,[](const auto& lhs,const auto& rhs){return lhs.value<rhs.value;});
        if(factors.empty()||std::adjacent_find(factors.begin(),factors.end(),[](const auto& lhs,const auto& rhs){
            return lhs.value==rhs.value;
        })!=factors.end())
            throw Error(4,"Separated monic factorization did not yield distinct factors.");
        if(factors.size()>componentLimit/componentCount)return {};
        componentCount*=factors.size();
        auto product=ring.constant(1);
        auto& powers=choices.emplace_back();
        for(auto& factor:factors) {
            auto primary=ring.power(factor.value,factor.multiplicity);
            product=ring.multiply(product,primary);
            const auto& leading=factor.value.rbegin()->first;
            const auto degree=static_cast<unsigned>(leading[axes[i]]);
            if(degree==0||support(leading)!=1)
                throw Error(4,"A factor of a monic separated equation is not monic in its dependent variable.");
            powers.push_back({std::move(factor.value),std::move(primary),degree,factor.multiplicity});
        }
        if(product!=relation)throw Error(4,"The separated monic factorization did not reconstruct its equation.");
    }

    Decomposition result;
    auto evidence=Json::array();
    for(std::size_t i=0;i<componentCount;++i) {
        auto code=i;
        Component component;
        std::uint64_t residueDegree=1;
        auto degrees=Json::array(),multiplicities=Json::array();
        for(const auto& list:choices) {
            const auto& factor=list[code%list.size()];
            code/=list.size();
            if(std::gcd(residueDegree,static_cast<std::uint64_t>(factor.degree))!=1)return {};
            residueDegree*=factor.degree;
            component.primary.push_back(factor.primary);
            component.prime.push_back(factor.prime);
            degrees.push_back(factor.degree);
            multiplicities.push_back(factor.multiplicity);
        }
        // The coprime field degrees force the separable residue tensor
        // product to be a field. The monic powers make it free over the
        // independent polynomial ring, so contraction introduces no torsion.
        result.components.push_back(std::move(component));
        evidence.push_back({{"degrees",std::move(degrees)},{"multiplicities",std::move(multiplicities)},
                            {"residue_degree",residueDegree}});
    }
    verifyPrimaryIntersection(ring,compact,result.components);
    result.method="separated_monic_coprime_fields";
    result.text="The coprime residue-field tensor products and exact primary intersection are verified.";
    result.details={{"separated_monic_fibre_dimension",fibreDimension},{"separated_monic_components",std::move(evidence)}};
    return result;
}

std::optional<Decomposition> trySeparatedMonicComponents(Ring& ring,const std::vector<Polynomial>& compact) {
    try {
        return separatedMonicComponents(ring,compact);
    } catch(const Error& failure) {
        if(failure.status!=7)throw;
        ring.context.tick();
        return {};
    }
}
#endif
