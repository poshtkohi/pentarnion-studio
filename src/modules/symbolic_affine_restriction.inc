namespace affine_restriction {

std::vector<Rational> constantEntries(Ring& ring,const Json& request,const char* key,std::size_t count) {
    const auto& entries=request.at(key);
    if(!entries.is_array()||entries.size()!=count)
        throw Error(1,std::string("Incorrect shape for the affine restriction ")+key+".");
    std::vector<Rational> output;
    output.reserve(count);
    for(const auto& entry:entries) {
        const auto polynomial=ring.polynomial(entry);
        if(!constantPolynomial(polynomial))
            throw Error(1,std::string("Affine restriction ")+key+" entries must be closed rationals.");
        output.push_back(constantCoefficient(polynomial));
    }
    return output;
}

Json reduce(ScalarContext& context,const Json& request) {
    const auto states=request.at("variables").get<std::vector<std::string>>();
    const auto reduced=request.at("coordinates").get<std::vector<std::string>>();
    const auto parameters=request.value("parameters",std::vector<std::string>{});
    const auto n=states.size(),k=reduced.size();
    if(n<2||n>5||k==0||k>=n||parameters.size()>maxVariables||n+k+parameters.size()>maxVariables||
       context.approximate()||context.complex())
        throw Error(1,"Use a proper real affine restriction with 2..5 original states and at most eight symbols in total.");
    auto all=states;
    all.insert(all.end(),reduced.begin(),reduced.end());
    all.insert(all.end(),parameters.begin(),parameters.end());
    Ring ring(context,{{"variables",all}});
    const auto domainBeforeMaps=context.conditions().size();
    const auto B=constantEntries(ring,request,"embedding",n*k);
    const auto b=constantEntries(ring,request,"offset",n);
    const auto C=constantEntries(ring,request,"projection",k*n);
    if(context.approximate()||context.conditions().size()!=domainBeforeMaps)
        throw Error(1,"The embedding, offset and projection require unconditional rational coefficients.");
    for(std::size_t row=0;row<k;++row)
        for(std::size_t col=0;col<k;++col) {
            Rational value=0;
            for(std::size_t j=0;j<n;++j) {
                context.tick();
                value+=C[row*n+j]*B[j*k+col];
                checkCoefficient(value);
            }
            if(value!=Rational(row==col?1:0))
                throw Error(1,"The proposed projection is not a left inverse of the affine embedding.");
        }

    const auto field=ring.polynomials(request.at("entries"),5);
    if(field.size()!=n)throw Error(1,"Supply one polynomial field entry per original state.");
    for(const auto& polynomial:field)
        for(const auto& [powers,coefficient]:polynomial) {
            (void)coefficient;
            if(std::any_of(powers.begin()+static_cast<std::ptrdiff_t>(n),
                           powers.begin()+static_cast<std::ptrdiff_t>(n+k),[](auto power){return power!=0;}))
                throw Error(1,"The ambient field may use original states and parameters only.");
        }
    auto guards=Json::array();
    for(const auto& guard:context.conditions()) {
        const auto free=context.symbols(guard.expression);
        if(!std::all_of(free.begin(),free.end(),[&](const auto& name) {
            return std::find(parameters.begin(),parameters.end(),name)!=parameters.end();
        }))
            throw Error(1,"Affine restriction accepts parameter-only source guards.");
        guards.push_back({{"relation",guard.relation},{"expression",context.source(guard.expression)}});
    }
    if(context.approximate())
        throw Error(1,"The affine restriction needs exact rational polynomial coefficients.");

    std::vector<Polynomial> embedding;
    std::vector<std::map<unsigned,Polynomial>> powers(n);
    for(std::size_t i=0;i<n;++i) {
        auto coordinate=ring.constant(b[i]);
        for(std::size_t j=0;j<k;++j) {
            Monomial variable{};
            variable[n+j]=1;
            ring.addTerm(coordinate,variable,B[i*k+j]);
        }
        powers[i].emplace(1,coordinate);
        embedding.push_back(std::move(coordinate));
    }
    std::vector<Polynomial> pulled;
    for(const auto& component:field)pulled.push_back(affinePullback(ring,component,powers));

    std::vector<Polynomial> inverse,reducedField;
    for(std::size_t i=0;i<k;++i) {
        auto coordinate=ring.zero(),component=ring.zero();
        for(std::size_t j=0;j<n;++j) {
            Monomial variable{};
            variable[j]=1;
            ring.addTerm(coordinate,variable,C[i*n+j]);
            ring.addTerm(coordinate,{},-C[i*n+j]*b[j]);
            ring.addScaled(component,pulled[j],{},C[i*n+j]);
        }
        inverse.push_back(std::move(coordinate));
        reducedField.push_back(std::move(component));
    }
    auto residual=pulled;
    for(std::size_t i=0;i<n;++i)
        for(std::size_t j=0;j<k;++j)
            ring.addScaled(residual[i],reducedField[j],{},-B[i*k+j]);
    const bool invariant=std::all_of(residual.begin(),residual.end(),[](const auto& value){return value.empty();});
    const auto matrix=[&](const std::vector<Polynomial>& entries) {
        return Json{{"rows",entries.size()},{"columns",1},{"entries",ring.sources(entries)}};
    };
    auto report=invariant?result(ring,reducedField,"algebraic_certificate_verified"):
        status("exact_identity_checked","complete_within_stated_domain_or_search_class");
    report["outcome"]=invariant?"invariant_affine_reduction":"chart_not_invariant";
    report["evidence"]=invariant?"exact_left_inverse_and_flow_reconstruction":
                                 "exact_nonzero_tangency_residual";
    report["ambient_dimension"]=n;
    report["reduced_dimension"]=k;
    report["chart_rank"]=k;
    report["inverse_verified"]=1;
    report["invariance_verified"]=invariant?1:0;
    report["embedding_map"]=matrix(embedding);
    report["coordinate_map"]=matrix(inverse);
    report["conditions"]=guards;
    report["parameter_conditions"]=guards;
    report["invariance_residual"]=matrix(residual);
    report["invariance_residual"]["conditions"]=std::move(guards);
    report["coordinates"]=reduced;
    return report;
}

}
