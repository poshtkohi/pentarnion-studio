    reduction::DiffusionControl diffusionControl(SourceSpan span) {
        reduction::DiffusionControl control;
        control.maximumWork=static_cast<std::size_t>(std::min<std::uint64_t>(150'000'000,options_.maxNativeOperations));
        control.cancelled=[this]{return options_.cancellation&&options_.cancellation->load(std::memory_order_relaxed);};
        control.charge=[this,span](std::size_t amount){chargeNumericWork(amount,span);};
        return control;
    }

    [[noreturn]] void diffusionError(const reduction::Error& error,SourceSpan span) {
        using Kind=reduction::ErrorKind;
        const auto code=error.kind==Kind::Cancelled?"R1006":error.kind==Kind::Resource?"R1005":
            error.kind==Kind::Arithmetic?"R1962":"R1961";
        fail(code,error.what(),span);
    }

    Value linalgPdeDiscretize(const std::vector<Value>& args,SourceSpan span) {
        requireOutsideIterationObserver(span);
        if(args.size()!=3)fail("R1961","Use pde_discretize(coordinate,faces,options(...)).",span);
        const auto* settings=recordFields(args[2]);
        if(!settings||!settings->contains("diffusion"))
            fail("R1961","PDE discretization requires a symbolic diffusion polynomial.",span);
        for(const auto& [key,entry]:*settings) {
            (void)entry;
            if(key!="diffusion"&&key!="storage"&&key!="reaction"&&key!="source"&&key!="left"&&key!="right"&&
               key!="left_leakage"&&key!="right_leakage")
                fail("R1961","Unknown PDE discretization option: "+key,span);
        }
        const auto coordinate=workflowLiftValue(args[0],span);
        if(coordinate.type!=Type::Symbolic||coordinate.complex||coordinate.approximate||!coordinate.conditions.empty())
            fail("R1961","PDE discretization needs one declared real symbolic coordinate.",span);
        const auto symbols=workflowSymbols(coordinate,span);
        if(symbols.size()!=1)fail("R1961","PDE discretization needs one declared real symbolic coordinate.",span);
        const auto faces=numericVector(args[1],span,false);
        if(faces.size()<2||faces.size()>reduction::diffusionCellLimit+1)
            fail("R1961","Use a finite-volume face vector for 1 to 32768 cells.",span);

        const auto readBoundary=[&](const char* side,const char* leakage) {
            reduction::Boundary answer;
            if(const auto found=settings->find(side);found!=settings->end()) {
                const auto* kind=std::get_if<std::string>(&found->second);
                if(!kind)fail("R1961","Choose a boundary using a string.",span);
                if(*kind=="dirichlet")answer.kind=reduction::BoundaryKind::Dirichlet;
                else if(*kind=="robin")answer.kind=reduction::BoundaryKind::Robin;
                else if(*kind!="neumann")fail("R1961","Choose dirichlet, neumann or robin.",span);
            }
            const auto found=settings->find(leakage);
            if((found!=settings->end())!=(answer.kind==reduction::BoundaryKind::Robin))
                fail("R1961","Supply a leakage coefficient for each Robin boundary only.",span);
            if(found!=settings->end())answer.leakage=real(found->second,span);
            return answer;
        };

        SymbolicData exact=coordinate;
        exact.entries.clear();
        for(const auto& [key,fallback]:{std::pair{"storage","1"},std::pair{"diffusion","1"},
                                       std::pair{"reaction","0"},std::pair{"source","0"}}) {
            if(const auto found=settings->find(key);found!=settings->end()) {
                const auto value=workflowLiftValue(found->second,span);
                if(value.type!=Type::Symbolic||value.complex||value.approximate||!value.conditions.empty()||
                   value.entries.size()!=1)
                    fail("R1961","Each PDE coefficient must be an unconditional exact scalar polynomial.",span);
                exact.entries.push_back(value.entries.front());
                workflowMerge(exact,value);
            } else exact.entries.emplace_back(fallback);
        }
        auto request=workflowRequest(exact,"polynomial_info");
        request["variables"]=symbols;
        const auto lowered=workflowInvoke(std::move(request),span);
        SymbolicData constants;
        std::array<std::vector<double>,4> polynomials;
        std::vector<std::pair<std::size_t,std::size_t>> locations;
        for(std::size_t block=0;block<polynomials.size();++block) {
            auto& dense=polynomials[block];
            dense.resize(1);
            for(const auto& term:lowered.at("polynomials").at(block).at("terms")) {
                const auto degree=term.at("exponents").at(0).get<std::size_t>();
                if(degree>32)fail("R1961","The degree of each PDE coefficient is limited to 32.",span);
                if(degree>=dense.size())dense.resize(degree+1);
                constants.entries.push_back(term.at("coefficient").get<std::string>());
                locations.emplace_back(block,degree);
            }
        }
        if(!constants.entries.empty()) {
            const auto numeric=workflowInvoke(workflowRequest(constants,"numeric"),span).at("values");
            for(std::size_t i=0;i<locations.size();++i) {
                const auto [block,degree]=locations[i];
                const auto coefficient=numeric.at(i).get<double>();
                if(!std::isfinite(coefficient)||(coefficient==0&&constants.entries[i]!="0"))
                    fail("R1962","An exact PDE coefficient cannot be represented in finite binary64 arithmetic.",span);
                polynomials[block][degree]=coefficient;
            }
        }
        try {
            const auto answer=reduction::discretizeDiffusion(faces,polynomials[0],polynomials[1],polynomials[2],polynomials[3],
                readBoundary("left","left_leakage"),readBoundary("right","right_leakage"),diffusionControl(span));
            const auto n=answer.mass.size();
            return makeRecord({{"format",std::string("DiffusionFV-v1")},{"cells",I(n)},
                {"coordinates",numericResult(answer.coordinates,n,1,1,span)},{"mass",numericResult(answer.mass,n,1,1,span)},
                {"grounding",numericResult(answer.grounding,n,1,1,span)},{"conductance",numericResult(answer.conductance,n-1,1,1,span)},
                {"load",numericResult(answer.load,n,1,1,span)},{"native_operations",I(answer.work)},
                {"evidence",std::string("exact_polynomial_lowering_numeric_conservative_flux")}},span);
        } catch(const reduction::Error& error) { diffusionError(error,span); }
    }

    Value linalgPdeKrylov(const std::vector<Value>& args,SourceSpan span) {
        requireOutsideIterationObserver(span);
        if(args.size()!=3&&args.size()!=4)fail("R1961","Use pde_krylov_reduce(model,ports,rank[,options(...)]).",span);
        const auto* model=recordFields(args[0]);
        if(!model||!model->contains("format")||!model->contains("mass")||!model->contains("grounding")||
           !model->contains("conductance"))
            fail("R1961","Use a conservative DiffusionFV-v1 descriptor from pde_discretize.",span);
        const auto* format=std::get_if<std::string>(&model->at("format"));
        if(!format||*format!="DiffusionFV-v1")fail("R1961","The model is not a DiffusionFV-v1 descriptor.",span);
        const auto mass=numericVector(model->at("mass"),span,false);
        const auto grounding=numericVector(model->at("grounding"),span,false);
        const auto conductance=numericVector(model->at("conductance"),span,true);
        const auto ports=numericArray(args[1],span);
        const auto rank=integer(args[2],span);
        const auto n=mass.size(), m=ports.columns;
        if(rank<1||rank>32||n>reduction::diffusionCellLimit||ports.rows!=n||ports.components!=1||ports.logical||m<1||m>8||
           n*static_cast<std::size_t>(rank)>options_.maxMatrixElements||
           2*n*static_cast<std::size_t>(rank)>options_.maxMatrixCoordinates)
            fail("R1961","Ports and retained rank do not fit the bounded diffusion descriptor or output allowance.",span);
        reduction::DiffusionKrylovRequest request{mass,grounding,conductance,ports.values,m,static_cast<std::size_t>(rank),
                                                  1,1e-10,false,diffusionControl(span)};
        if(args.size()==4) {
            const auto* settings=recordFields(args[3]);
            if(!settings)fail("R1961","Diffusion Krylov settings require an options record.",span);
            for(const auto& [key,value]:*settings) {
                if(key=="shift")request.shift=real(value,span);
                else if(key=="tolerance")request.tolerance=real(value,span);
                else if(key=="preserve_mean") {
                    const auto flag=integer(value,span);
                    if(flag!=0&&flag!=1)fail("R1961","Set preserve_mean to 0 or 1.",span);
                    request.preserveMean=flag==1;
                } else fail("R1961","Unknown diffusion Krylov option: "+key,span);
            }
        }
        try {
            const auto answer=reduction::reduceDiffusion(request);
            const auto r=answer.rank;
            return makeRecord({{"A",numericResult(answer.A,r,r,1,span)},{"B",numericResult(answer.B,r,m,1,span)},
                {"C",numericResult(answer.C,m,r,1,span)},{"mass",numericResult(answer.mass,r,r,1,span)},
                {"stiffness",numericResult(answer.stiffness,r,r,1,span)},{"input",numericResult(answer.input,r,m,1,span)},
                {"lift",numericResult(answer.lift,n,r,1,span)},{"project",numericResult(answer.project,r,n,1,span)},
                {"storage_output",numericResult(answer.storageOutput,1,r,1,span)},{"rank",I(r)},
                {"cells",I(n)},{"mean_preserved",I(answer.meanPreserved)},{"native_operations",I(answer.work)},
                {"projection_error",answer.projectionError},{"shift_backward_error",answer.shiftResidual},
                {"evidence",std::string("congruence_preserves_discrete_dissipation_and_collocation")}},span);
        } catch(const reduction::Error& error) { diffusionError(error,span); }
    }
