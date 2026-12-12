// A block Gröbner basis in one localized variable generates a principal
// ideal over the fraction field. Recover its primitive contraction by
// coefficient content, then certify it against the exact ambient saturation.
std::optional<Decomposition> resolvePrincipalFibre(Ring& ambient,const std::vector<Polynomial>& basis,
    Ring& block,Ring& parameters,const std::vector<Polynomial>& generators,
    const Coordinates& coordinates,std::size_t trials,PositiveSearch& search) {
    if(generators.empty())return {};
    const auto minimum=std::ranges::min_element(generators,{},[](const Polynomial& p){
        return p.rbegin()->first[0];
    });
    const auto fibreDegree=minimum->rbegin()->first[0];
    if(fibreDegree==0)return {};
    auto content=parameters.zero();
    const auto coefficients=collect(parameters,*minimum,1);
    for(const auto& [power,coefficient]:coefficients) {
        (void)power;
        if(content.empty())content=parameters.monic(coefficient);
        else content=parameters.monic(checkedFlintGcdCofactors(parameters,content,coefficient).common);
        if(constantPolynomial(content))break;
    }
    const auto primitive=block.monic(block.exactQuotient(*minimum,transport(block,parameters,content)));
    requireBoundedFactorInput(block,primitive,wideVariableLimit,wideFactorDegree);
    auto factors=factorWithFlint(block,primitive,false,wideFactorDegree);
    std::sort(factors.begin(),factors.end(),[](const auto& a,const auto& b){return a.value<b.value;});
    if(std::adjacent_find(factors.begin(),factors.end(),[](const auto& a,const auto& b){return a.value==b.value;})!=factors.end())
        throw Error(4,"Generic principal factorization returned duplicate normalized factors.");

    Decomposition open;
    auto reconstructed=block.constant(1);
    auto degrees=Json::array(),exponents=Json::array(),lengths=Json::array(),dimensions=Json::array();
    std::size_t reducedDimension=0,totalDimension=0;
    for(const auto& factor:factors) {
        const auto degree=factor.value.rbegin()->first[0];
        if(degree==0)throw Error(4,"A primitive generic relation retained a parameter-only factor.");
        auto primary=block.power(factor.value,factor.multiplicity);
        reconstructed=block.multiply(reconstructed,primary);
        const auto size=static_cast<std::size_t>(degree)*factor.multiplicity;
        reducedDimension+=degree;
        totalDimension+=size;
        degrees.push_back(degree);
        exponents.push_back(factor.multiplicity);
        lengths.push_back(factor.multiplicity);
        dimensions.push_back(size);
        open.components.push_back({{transport(ambient,block,primary)},{transport(ambient,block,factor.value)}});
    }
    if(reconstructed!=primitive||totalDimension!=fibreDegree)
        throw Error(4,"Generic principal factorization failed its checked product or degree.");
    if(open.components.size()>componentLimit)
        return partial("component_limit","The exact generic principal factors exceed the retained component count.");

    const auto separator=transport(ambient,block,leadingProduct(block,parameters,generators,1));
    const auto split=partition(ambient,basis,separator);
    if(!split)return {};
    if(!sameIdeal(ambient,split->open,{transport(ambient,block,primitive)}))
        throw Error(4,"The primitive generic equation did not reconstruct its open saturation.");
    verifyPrimaryIntersection(ambient,split->open,open.components);
    Decomposition closed;
    if(split->exponent)closed=decomposeExceptional(ambient,split->closed,trials,search);
    auto result=combinePartition(ambient,basis,separator,*split,std::move(open),std::move(closed),
                                 "generic_fibre_primary_decomposition");
    result.details.update(Json{{"generic_parameter_coordinates",coordinates.parameters},
        {"generic_dependent_coordinates",coordinates.dependent},{"generic_dimension",fibreDegree},
        {"generic_radical_dimension",reducedDimension},{"generic_coefficient_field","Q(parameters)"},
        {"generic_certificate","primitive_principal_fibre"},{"generic_residue_degrees",std::move(degrees)},
        {"generic_factor_exponents",std::move(exponents)},{"generic_component_dimensions",std::move(dimensions)},
        {"generic_component_lengths",std::move(lengths)},{"generic_minimal_polynomial",block.source(primitive)},
        {"generic_primitive_variable",coordinates.dependent.front()},
        {"generic_primitive_element",coordinates.dependent.front()},
        {"generic_coefficient_content",parameters.source(content)}});
    if(result.complete)result.text="The exact primitive generic fibre and exceptional closed ideal reconstruct the original input.";
    return result;
}
