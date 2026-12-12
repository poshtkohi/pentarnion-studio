    Value boundaryValueCall(const Expr& expression,const std::vector<Value>& arguments) {
        const auto span=expression.span;
        requireOutsideIterationObserver(span);
        const auto* fields=chaosFields(arguments,2,{"knots","left","right","node_constraints","target","node_guess","parameters",
            "tolerance","rtol","atol","method","max_iterations","max_steps","max_seconds","samples_per_interval",
            "defect_tolerance","max_knots","max_refinements","max_rhs_evaluations"},span);
        const auto required=[&](const char* key)->const Value& {
            if(const auto* value=chaosOption(fields,key))return *value;
            fail("C2021",std::string("Missing boundary-value option: ")+key,span);
        };
        const auto input=chaosOdeInput(arguments[0],arguments[1],fields,span);
        const auto n=input.initial.size();
        orbits::BoundaryValueOptions settings;
        settings.knots=numericVector(required("knots"),span,false);
        const auto knots=settings.knots.size();
        const auto method=chaosText(fields,"method","bdf",span);
        settings.collocation=method=="collocation";
        if(method!="bdf"&&method!="adams"&&!settings.collocation)
            fail("C2021","Boundary-value methods are bdf, adams and collocation.",span);
        if(n==0||n>16||knots<2||knots>(settings.collocation?65u:13u)||knots*n>128)
            fail("C2021","Boundary-value problems require 1 to 16 coordinates, 2 to 13 shooting knots or 2 to 65 collocation knots, and at most 128 unknowns.",span);
        const auto realMatrix=[&](const Value& value,std::size_t rows,std::size_t columns,const char* key) {
            const auto data=numericArray(value,span);
            if(data.rows!=rows||data.columns!=columns||data.components!=1)
                fail("C2021",std::string("Incorrect real matrix shape for boundary-value option ")+key+".",span);
            return data.values;
        };
        if(const auto* constraints=chaosOption(fields,"node_constraints")) {
            if(chaosOption(fields,"left")||chaosOption(fields,"right"))
                fail("C2021","Use either node_constraints or left and right boundary operators.",span);
            settings.nodeConstraints=realMatrix(*constraints,n,knots*n,"node_constraints");
        } else {
            settings.left=realMatrix(required("left"),n,n,"left");
            settings.right=realMatrix(required("right"),n,n,"right");
        }
        settings.target=numericVector(required("target"),span,false);
        if(const auto* guess=chaosOption(fields,"node_guess"))
            settings.nodeGuess=realMatrix(*guess,knots,n,"node_guess");
        settings.tolerance=chaosNumber(fields,"tolerance",1e-7,span);
        settings.maximumSeconds=chaosNumber(fields,"max_seconds",45,span);
        settings.maxIterations=static_cast<std::size_t>(chaosInteger(fields,"max_iterations",20,1,80,span));
        settings.samplesPerInterval=static_cast<std::size_t>(chaosInteger(fields,"samples_per_interval",8,1,200,span));
        settings.solver.maxSteps=static_cast<std::size_t>(chaosInteger(fields,"max_steps",100000,1,10000000,span));
        settings.solver.rtol=chaosNumber(fields,"rtol",1e-9,span);
        settings.solver.atol=chaosNumber(fields,"atol",1e-11,span);
        settings.solver.maxRetainedCoordinates=options_.maxMatrixCoordinates;
        settings.solver.method=method=="adams"?ode::Method::Adams:ode::Method::Bdf;
        if(settings.collocation) {
            for(const auto* option:{"rtol","atol","max_steps"})
                if(chaosOption(fields,option))
                    fail("C2021","Collocation uses tolerance, defect_tolerance and max_rhs_evaluations in place of IVP options.",span);
            const auto allowed=std::min<std::size_t>(65,128/n);
            settings.maxKnots=static_cast<std::size_t>(chaosInteger(fields,"max_knots",allowed,knots,allowed,span));
            settings.maxRefinements=static_cast<std::size_t>(chaosInteger(fields,"max_refinements",6,0,16,span));
            settings.maxRhsEvaluations=static_cast<std::size_t>(chaosInteger(fields,"max_rhs_evaluations",50000,1,1000000,span));
            settings.defectTolerance=chaosNumber(fields,"defect_tolerance",1e-5,span);
        } else for(const auto* option:{"defect_tolerance","max_knots","max_refinements","max_rhs_evaluations"}) {
            if(chaosOption(fields,option))
                fail("C2021","Defect and refinement options require method=\"collocation\".",span);
        }
        const auto outputKnots=settings.collocation?settings.maxKnots:knots;
        const auto samples=(outputKnots-1)*settings.samplesPerInterval+1;
        if(samples*n>options_.maxMatrixElements||samples*(n+1)>options_.maxMatrixCoordinates)
            fail("R1005","Boundary-value output exceeds the configured array allowance.",span);
        chargeTaskOdeSolve(span);
        auto native=chaosOdeNativeOptions(span);
        native.chargeOperations=[this,span,account=native.chargeOperations](std::size_t work){if(account)account(work);chargeNumericWork(work,span);};
        try {
            const auto answer=orbits::solveBoundaryValue(*input.model,context_.gamma(),input.initial,input.parameters,settings,native);
            return makeRecord({
                {"t",numericResult(answer.times,answer.times.size(),1,1,span)},
                {"states",numericResult(answer.states,answer.times.size(),n,1,span)},
                {"knots",numericResult(answer.knots,answer.knots.size(),1,1,span)},
                {"node_states",numericResult(answer.nodes,answer.knots.size(),n,1,span)},
                {"interval_defects",numericResult(answer.intervalDefects,answer.intervalDefects.size(),1,1,span)},
                {"mesh_history",numericResult(answer.meshHistory,answer.meshHistory.size()/4,4,1,span)},
                {"defect_checked",I(answer.defectChecked)},{"refinements",I(answer.refinements)},
                {"rhs_evaluations",I(answer.rhsEvaluations)},{"collocation_residual",answer.collocationResidual},
                {"defect_residual",answer.defectResidual},
                {"history",numericResult(answer.history,answer.history.size()/3,3,1,span)},
                {"converged",I(answer.converged)},{"verified",I(answer.verified)},
                {"iterations",I(answer.iterations)},{"flow_evaluations",I(answer.flowEvaluations)},
                {"steps",I(answer.steps)},{"cache_hit",I(answer.cacheHit)},
                {"boundary_residual",answer.boundaryResidual},{"continuity_residual",answer.continuityResidual},
                {"shooting_residual",answer.shootingResidual},{"rcond",answer.rcond},
                {"status",answer.status},{"cache_key",answer.cacheKey},{"method",method}
            },span);
        } catch(const orbits::Error& error) {
            fail(error.status==3?"R1006":error.status==7?"R1005":"C2021",error.what(),span);
        } catch(const ode::OdeError& error) {
            fail(options_.cancellation&&options_.cancellation->load()?"R1006":error.code,
                 std::string("In native boundary-value integration: ")+error.what(),span);
        }
    }