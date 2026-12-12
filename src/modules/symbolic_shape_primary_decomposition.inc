namespace shape_primary_decomposition {

Json compute(Ring& ring,const Json& request) {
    const auto shape=shape_position::compute(ring,request);
    auto report=status("exact_shape_certificate_checked","complete_within_stated_domain_or_search_class");
    const auto shapeOutcome=shape.at("outcome").get<std::string>();
    report["representation"]="lexicographic_shape_primary_decomposition";
    report["variables"]=ring.ids;
    report["shape_outcome"]=shapeOutcome;
    report["outcome"]=shapeOutcome;
    report["has_components"]=0;
    report["quotient_dimension"]=shape.value("quotient_dimension",-1);
    report["component_count"]=0;
    report["nilpotent_component_count"]=0;
    report["text"]=shape.at("text");
    if(shapeOutcome!="shape_position") {
        report["coverage"]=shape.value("coverage",std::string("dimension_verified_only"));
        if(shape.contains("unit_certificate"))report["unit_certificate"]=shape.at("unit_certificate");
        return report;
    }

    if(shape.at("quotient_dimension").get<std::size_t>()>shape_position::maxParameterDegree) {
        report["execution"]="partial";
        report["coverage"]="shape_verified_only";
        report["outcome"]="parameter_degree_limit";
        report["text"]="The shape ideal is verified. The primary factorization degree is limited to 32.";
        return report;
    }

#if !defined(PENTA_HAVE_FLINT)
    report["execution"]="partial";
    report["coverage"]="shape_verified_only";
    report["outcome"]="factorization_unavailable";
    report["text"]="The shape ideal is verified. Primary components require optional native FLINT factorization.";
    return report;
#else
    Ring parameterRing(ring.context,{{"variables",{ring.ids.back()}}});
    const auto parameterSource=shape.at("parameter_polynomial").get<std::string>();
    const auto primary=univariate_primary::compute(parameterRing,{{"entries",{parameterSource}}});
    const auto componentCount=primary.at("rows").get<std::size_t>();
    const auto multiplicities=primary.at("multiplicities").get<std::vector<unsigned>>();
    if(!componentCount||componentCount!=multiplicities.size())
        throw Error(4,"The shape parameter did not yield a nonempty primary power partition.");
    if(componentCount>12) {
        report["execution"]="partial";
        report["coverage"]="shape_verified_only";
        report["outcome"]="component_limit";
        report["text"]="The shape ideal is verified. The lifted primary decomposition is limited to 12 components.";
        return report;
    }
    const auto parameters=ring.polynomials(primary.at("entries"),36);
    auto triangular=ring.polynomials(shape.at("entries"),5);
    const auto original=ring.polynomials(request.at("entries"),8);
    if(parameters.size()!=3*componentCount||triangular.size()!=ring.ids.size())
        throw Error(4,"The verified univariate or shape result has an unexpected layout.");
    const auto parameter=std::move(triangular.back());
    triangular.pop_back();
    const auto appendSources=[&](Json& target,const std::vector<Polynomial>& polynomials) {
        for(const auto& polynomial:polynomials)target.push_back(ring.source(polynomial));
    };
    auto entries=Json::array(),radicals=Json::array(),dimensions=Json::array();
    auto allMemberships=Json::array(),idempotentChecks=Json::array();
    std::size_t nilpotentComponents=0,totalDimension=0;
    for(std::size_t i=0;i<componentCount;++i) {
        ring.context.tick();
        const auto& factor=parameters[3*i];
        const auto& power=parameters[3*i+1];
        const auto multiplicity=multiplicities[i];
        if(!multiplicity||power!=ring.power(factor,multiplicity))
            throw Error(4,"A lifted primary power does not match its factor and multiplicity.");
        const auto componentDimension=degree(power.rbegin()->first);
        totalDimension+=componentDimension;
        dimensions.push_back(componentDimension);
        auto component=triangular;
        component.push_back(power);
        appendSources(entries,component);
        auto prime=triangular;
        prime.push_back(factor);
        appendSources(radicals,prime);

        auto memberships=Json::array();
        for(const auto& generator:original) {
            const auto division=ring.divide(generator,component);
            if(!division.remainder.empty())
                throw Error(4,"An original polynomial does not vanish in a lifted primary component.");
            verifyCombination(ring,generator,division.remainder,component,division.quotients);
            memberships.push_back(ring.sources(division.quotients));
        }
        allMemberships.push_back(std::move(memberships));

        auto checks=Json::array();
        for(std::size_t j=0;j<componentCount;++j) {
            const auto& projector=parameters[3*j+2];
            const auto expected=ring.constant(i==j?1:0);
            const auto division=ring.divide(projector,component);
            if(division.remainder!=expected)
                throw Error(4,"A lifted CRT projector failed its component residue.");
            verifyCombination(ring,projector,expected,component,division.quotients);
            checks.push_back(ring.sources(division.quotients));
        }
        idempotentChecks.push_back(std::move(checks));

        const auto previousPower=ring.power(factor,multiplicity-1);
        if(ring.divide(previousPower,component).remainder.empty())
            throw Error(4,"A primary component failed the stated exact nilpotence index.");
        if(multiplicity>1)++nilpotentComponents;
    }
    if(totalDimension!=degree(parameter.rbegin()->first))
        throw Error(4,"Lifted primary component dimensions do not sum to the shape quotient dimension.");
    report["verification"]="exact_shape_primary_and_crt_checked";
    report["evidence"]="exact_shape_primary_and_crt_checked";
    report["outcome"]="primary_decomposition_certified";
    report["has_components"]=1;
    report["component_count"]=componentCount;
    report["nilpotent_component_count"]=nilpotentComponents;
    report["multiplicities"]=multiplicities;
    report["component_dimensions"]=std::move(dimensions);
    report["entries"]=std::move(entries);
    report["rows"]=componentCount;
    report["columns"]=ring.ids.size();
    report["radical_components"]={{"entries",std::move(radicals)},{"rows",componentCount},{"columns",ring.ids.size()}};
    report["parameter_components"]={{"entries",primary.at("entries")},{"rows",componentCount},{"columns",3}};
    report["coordinate_relations"]=ring.sources(triangular);
    report["shape_ideal_certificates"]=shape.at("ideal_certificates");
    report["primary_membership_certificates"]=std::move(allMemberships);
    report["crt_residue_certificates"]=std::move(idempotentChecks);
    report["text"]="The lifted primary ideals, prime radicals, CRT residues and exact nilpotence indices were verified.";
    return report;
#endif
}

} // namespace shape_primary_decomposition
