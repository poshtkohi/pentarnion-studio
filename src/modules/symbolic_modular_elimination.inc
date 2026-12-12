bool avoidsVariables(const ModularPolynomial& value,std::size_t count) {
    return std::ranges::all_of(value,[count](const auto& term){
        return std::all_of(term.first.begin(),term.first.begin()+count,[](auto power){return power==0;});
    });
}

void storeProjection(Json& answer,ModularRing& ring,const Basis& basis) {
    answer["entries"]=ring.sources(basis.generators);
    answer["rows"]=basis.generators.size();
    answer["is_reduced_basis"]=true;
    auto certificates=Json::array();
    for(const auto& row:basis.certificates)certificates.push_back(ring.sources(row));
    answer["membership_certificates"]=std::move(certificates);
}

Json eliminate(Ring& source,ModularRing& ring,const std::vector<ModularPolynomial>& originals,
               const Basis& basis,const Json& request,Json answer) {
    const auto& selected=request.at("eliminate");
    if(!selected.is_number_integer()||selected<1||selected>source.ids.size())
        throw Error(1,"Choose from one through all declared leading variables for prime-field elimination.");
    const auto count=selected.get<std::size_t>();
    Basis result;
    for(std::size_t i=0;i<basis.generators.size();++i) {
        if(!avoidsVariables(basis.generators[i],count))continue;
        verifyCombination(ring,basis.generators[i],ring.zero(),originals,basis.certificates[i]);
        result.generators.push_back(basis.generators[i]);
        result.certificates.push_back(basis.certificates[i]);
    }
    storeProjection(answer,ring,result);
    answer["eliminated_count"]=count;
    answer["retained_variables"]=std::vector<std::string>(source.ids.begin()+count,source.ids.end());
    answer["certificate_scope"]="Verified lex elimination basis and combinations in the supplied prime-field ideal.";
    return answer;
}

ModularPolynomial withLeadingAuxiliary(ModularRing& target,const ModularPolynomial& value) {
    auto result=target.zero();
    for(const auto& [monomial,coefficient]:value) {
        Monomial exponent{};
        std::copy_n(monomial.begin(),monomial.size()-1,exponent.begin()+1);
        target.addScaled(result,target.constant(coefficient),exponent,1);
    }
    return result;
}

ModularPolynomial clearAuxiliary(ModularRing& target,const ModularPolynomial& value,
                                 const std::vector<ModularPolynomial>& powers) {
    auto result=target.zero();
    const auto maximum=powers.size()-1;
    for(const auto& [monomial,coefficient]:value) {
        Monomial exponent{};
        std::copy(monomial.begin()+1,monomial.end(),exponent.begin());
        target.addScaled(result,powers[maximum-monomial[0]],exponent,coefficient);
    }
    return result;
}

Json saturate(Ring& source,ModularRing& ring,Residue prime,const std::vector<ModularPolynomial>& originals,
              const Json& request,Json answer) {
    const auto factor=ring.read(request.at("factor"));
    auto extendedSource=ideal_decomposition::withAuxiliary(source);
    ModularRing extended(extendedSource,prime);
    std::vector<ModularPolynomial> auxiliary;
    auxiliary.reserve(originals.size()+1);
    for(const auto& value:originals)auxiliary.push_back(withLeadingAuxiliary(extended,value));
    auto relation=extended.constant(prime-1);
    Monomial auxiliaryExponent{};
    auxiliaryExponent[0]=1;
    extended.addScaled(relation,withLeadingAuxiliary(extended,factor),auxiliaryExponent,1);
    auxiliary.push_back(std::move(relation));

    const auto augmentedBasis=reducedBasis(extended,auxiliary);
    Basis projected;
    auto exponents=Json::array();
    for(std::size_t i=0;i<augmentedBasis.generators.size();++i) {
        if(!avoidsVariables(augmentedBasis.generators[i],1))continue;
        const auto& certificate=augmentedBasis.certificates[i];
        unsigned power=0;
        for(std::size_t j=0;j<certificate.size();++j)
            for(const auto& [monomial,coefficient]:certificate[j]) {
                source.context.tick();
                (void)coefficient;
                power=std::max(power,static_cast<unsigned>(monomial[0])+(j==originals.size()?1u:0u));
            }
        if(power>32)throw Error(7,"A prime-field saturation clearing exponent exceeds 32.");
        std::vector<ModularPolynomial> powers{ring.constant(1)};
        for(unsigned k=1;k<=power;++k)powers.push_back(ring.multiply(powers.back(),factor));

        auto value=clearAuxiliary(ring,augmentedBasis.generators[i],{ring.constant(1)});
        std::vector<ModularPolynomial> cleared;
        for(std::size_t j=0;j<originals.size();++j)
            cleared.push_back(clearAuxiliary(ring,certificate[j],powers));
        verifyCombination(ring,ring.multiply(value,powers.back()),ring.zero(),originals,cleared);
        projected.generators.push_back(std::move(value));
        projected.certificates.push_back(std::move(cleared));
        exponents.push_back(std::to_string(power));
    }
    for(const auto& value:originals)
        if(!ring.divide(value,projected.generators).remainder.empty())
            throw Error(4,"A supplied source generator failed the prime-field saturation inclusion.");
    storeProjection(answer,ring,projected);
    answer["saturation_exponents"]=std::move(exponents);
    answer["saturation_factor"]=ring.sources({factor}).front();
    answer["auxiliary_variable"]=extendedSource.ids.front();
    answer["certificate_scope"]="Verified elimination of the auxiliary inverse relation and cleared combinations in the supplied prime-field ideal.";
    return answer;
}
