// Exact prime covers supplied by polynomial parametrizations.
Decomposition parameterizedPrimeCover(Ring& ring,const std::vector<Polynomial>& originals,const Json& request,
                                     bool radicalCover=false) {
    const auto& suppliedNames=request.at("map_parameters");
    const auto& suppliedMaps=request.at("parameter_maps");
    if(!suppliedNames.is_array()||suppliedNames.empty()||suppliedNames.size()>4||
       suppliedNames.size()+ring.ids.size()>maxVariables||
       !suppliedMaps.is_array()||suppliedMaps.empty()||suppliedMaps.size()>8)
        throw Error(1,"Supply one to eight coordinate maps and one to four fresh parameters within the eight-variable bound.");

    const auto parameters=suppliedNames.get<std::vector<std::string>>();
    auto extendedNames=parameters;
    extendedNames.insert(extendedNames.end(),ring.ids.begin(),ring.ids.end());
    // The extended ring rejects repeated names or overlap with the ideal coordinates.
    Ring extended(ring.context,{{"variables",extendedNames}});
    Ring parameterRing(ring.context,{{"variables",parameters}});
    const auto basis=compactBasis(ring,groebner(ring,originals).generators);
    auto reconstructed=std::vector<Polynomial>{ring.constant(1)};
    std::vector<Component> components;
    auto evidence=Json::array();
    for(const auto& map:suppliedMaps) {
        if(!map.is_array()||map.size()!=ring.ids.size())
            throw Error(1,"Each polynomial map row needs exactly one image per ideal coordinate.");
        const auto parameterImages=parameterRing.polynomials(map,maxVariables);
        if(ring.context.approximate()||!ring.context.conditions().empty())
            throw Error(1,"Parametrization maps require unconditional exact rational polynomials.");
        std::vector<Polynomial> equations;
        for(std::size_t axis=0;axis<ring.ids.size();++axis) {
            Monomial exponent{};
            exponent[parameters.size()+axis]=1;
            auto equation=extended.zero();
            extended.addTerm(equation,exponent,1);
            extended.addScaled(equation,transport(extended,parameterRing,parameterImages[axis]),{},-1);
            equations.push_back(std::move(equation));
        }

        // The graph ideal gives the parameter polynomial ring as a quotient.
        // Its contraction to the original coordinates is the kernel of the map
        // into that domain, so every such contraction is prime over Q.
        const auto graph=groebner(extended,equations);
        std::vector<Polynomial> kernel;
        for(const auto& polynomial:graph.generators)
            if(std::ranges::all_of(polynomial,[&](const auto& term) {
                return std::all_of(term.first.begin(),term.first.begin()+static_cast<std::ptrdiff_t>(parameters.size()),
                                   [](auto power){return power==0;});
            }))kernel.push_back(transport(ring,extended,polynomial));
        kernel=compactBasis(ring,kernel);
        if(unitIdeal(kernel))throw Error(4,"A polynomial parametrization kernel cannot contain one.");
        if(!containsIdeal(ring,kernel,basis)) {
            auto result=partial("parametric_map_not_in_variety",
                "A supplied parametrization does not satisfy every input ideal generator.");
            result.details["invalid_map_number"]=evidence.size()+1;
            return result;
        }
        evidence.push_back({{"coordinate_images",parameterRing.sources(parameterImages)},{"kernel",ring.sources(kernel)}});
        if(std::ranges::any_of(components,[&](const auto& component) {
            const bool zero=component.primary.size()==1&&component.primary.front().empty();
            if(zero||kernel.empty())return zero&&kernel.empty();
            return sameIdeal(ring,component.primary,kernel);
        }))continue;
        reconstructed=intersection(ring,reconstructed,kernel);
        if(kernel.empty())kernel.push_back(ring.zero());
        components.push_back({kernel,std::move(kernel)});
    }
    auto radicalMembership=Json::array();
    bool equal=sameIdeal(ring,basis,reconstructed);
    if(radicalCover&&!equal) {
        equal=true;
        for(const auto& generator:reconstructed) {
            if(inIdeal(ring,generator,basis))continue;
            auto certificate=periodic_lyapunov::radicalMembership(ring,generator,basis);
            if(certificate.is_null()) {
                equal=false;
                break;
            }
            certificate["generator"]=ring.source(generator);
            radicalMembership.push_back(std::move(certificate));
        }
    }
    if(!equal) {
        auto result=partial("parametric_cover_not_equal",
            radicalCover?"The maps do not cover the radical of the input ideal.":
                "Every supplied map satisfies the ideal, but the exact intersection does not recover it.");
        result.details={{"parametrizations",std::move(evidence)},{"map_parameters",parameters},
                        {"reconstructed_ideal",ring.sources(reconstructed)},{"input_basis",ring.sources(basis)}};
        return result;
    }
    Decomposition result;
    result.components=std::move(components);
    result.method=radicalCover?"verified_polynomial_parametric_radical_cover":"verified_polynomial_parametric_cover";
    result.text=radicalCover?
        "Polynomial map kernels are prime and their exact intersection recovers the radical of the input ideal.":
        "Polynomial map kernels are prime and their exact intersection recovers the input ideal.";
    result.details={{"parametrizations",std::move(evidence)},{"map_parameters",parameters},
                    {"component_intersection_verified",true},{"input_basis",ring.sources(basis)}};
    if(radicalCover)result.details["radical_membership"]=std::move(radicalMembership);
    return result;
}
