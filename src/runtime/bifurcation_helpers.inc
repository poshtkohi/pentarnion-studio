    Value hopfNormalFormRecord(const orbits::bifurcation::HopfNormalForm& hopf,SourceSpan span){
        const auto row=[&](const auto& values){return numericResult(values,values.empty()?0:1,values.size(),1,span);};
        return makeRecord({
            {"computed",I(hopf.computed)},{"criticality",hopf.criticality},{"message",hopf.message},
            {"evidence",std::string(hopf.computed?"numerical_convergence":"unchecked")},
            {"first_lyapunov_coefficient",hopf.coefficient},{"sign_tolerance",hopf.signTolerance},
            {"phase_difference",hopf.phaseDifference},{"eigenpair_residual",hopf.eigenpairResidual},
            {"eigenpair_condition",hopf.eigenpairCondition},{"minimum_solve_rcond",hopf.minimumSolveRcond},
            {"orbit_parameter_direction",I(hopf.orbitParameterDirection)},{"third_derivative_cache_key",hopf.thirdDerivativeKey},
            {"numerical_domain",std::string("binary64")},
            {"normalization",std::string("coordinate Euclidean unit right eigenvector, Hermitian left/right pairing = 1")},
            {"orbit",makeRecord({{"status",hopf.orbitStatus},{"message",hopf.orbitMessage},
                {"seed_parameter",hopf.orbitSeedParameter},{"seed_state",row(hopf.orbitSeedState)},{"seed_period",hopf.orbitSeedPeriod},
                {"x",row(hopf.orbitState)},{"period",hopf.orbitPeriod},{"closure_residual",hopf.orbitClosureResidual},
                {"neutral_error",hopf.orbitNeutralError},{"multipliers_real",row(hopf.multipliersReal)},
                {"multipliers_imag",row(hopf.multipliersImag)}},span)}
        },span);
    }
    Value bifurcationCurveRecord(const orbits::bifurcation::CurveResult& curve,const std::string& kind,
            const std::string& primary,const std::string& secondary,SourceSpan span){
        const auto col=[&](const auto& values){return numericResult(values,values.size(),1,1,span);};
        const auto data=[&](const auto& values,std::size_t columns){
            return numericResult(values,values.empty()?0:curve.rows,columns,1,span);
        };
        const auto checkpointRow=[&](const auto& values){
            return numericResult(values,values.empty()?0:1,values.size(),1,span);
        };
        const auto& saved=curve.checkpoint;
        const auto checkpoint=makeRecord({
            {"format",std::string("PentarnionBifurcationCurveCheckpoint")},{"version",I(1)},
            {"available",I(!saved.signature.empty())},{"signature",saved.signature},{"checksum",saved.checksum},
            {"point",checkpointRow(saved.point)},{"tangent",checkpointRow(saved.tangent)},
            {"next_step",saved.nextStep}},span);
        return makeRecord({{"format",std::string("PentarnionBifurcationCurve")},{"kind",kind},
            {"resumed",I(curve.resumed)},{"checkpoint",checkpoint},
            {"requested",I(curve.requested)},{"completed",I(curve.completed)},{"rows",I(curve.rows)},
            {"status",curve.status},{"message",curve.message},{"coverage",std::string("candidate_only")},
            {"evidence",std::string(curve.rows?"numerical_convergence":"unchecked")},
            {"primary_parameter_name",primary},{"secondary_parameter_name",secondary},
            {"primary_parameter",col(curve.primary)},{"secondary_parameter",col(curve.secondary)},
            {"frequency",col(curve.frequency)},{"x",data(curve.state,curve.physicalDimension)},
            {"vector_real",data(curve.modeReal,curve.physicalDimension)},{"vector_imag",data(curve.modeImag,curve.physicalDimension)},
            {"tangents",data(curve.tangents,curve.augmentedDimension)},{"residuals",col(curve.residuals)},
            {"step_sizes",col(curve.stepSizes)},{"spectral_check_passed",col(curve.spectrumVerified)},
            {"extra_critical_modes",col(curve.extraCriticalModes)},{"evaluations",I(curve.evaluations)},
            {"iterations",I(curve.iterations)}},span);
    }
    std::optional<Value> bifurcationCall(const Expr& expression,const std::vector<Value>& arguments){
        if(expression.text!="refinebifurcation")return {};
        const auto span=expression.span;const auto* fields=chaosFields(arguments,2,{"kind","parameter","component","parameters","frequency","period","min_frequency","max_frequency","min_period","max_period","min_parameter","max_parameter","tolerance","spectral_tolerance","transversality_tolerance","fd_step","parameter_step","fd_agreement","max_iterations","max_seconds","max_steps","max_bytes","max_native_operations","method","rtol","atol","t0","hopf_seed_step","curve"},span);
        const auto input=chaosOdeInput(arguments[0],arguments[1],fields,span);if(input.initial.size()>8)fail("R2054","Bifurcation refinement currently supports complete1..8 real state coordinates.",span);
        const auto kind=chaosText(fields,"kind","fold",span);if(kind!="fold"&&kind!="hopf"&&kind!="period_doubling")fail("R2054","Bifurcation kind must be fold/hopf/period_doubling.",span);const bool periodic=kind=="period_doubling";
        const double seedStep=chaosNumber(fields,"hopf_seed_step",0,span);
        if(chaosOption(fields,"hopf_seed_step")&&(kind!="hopf"||!std::isfinite(seedStep)||seedStep<=0))
            fail("R2054","hopf_seed_step is a positive parameter displacement for Hopf refinement.",span);
        if(fields)for(const auto& [key,value]:*fields){(void)value;if(!periodic&&(key=="period"||key=="min_period"||key=="max_period"||key=="fd_step"||key=="parameter_step"||key=="fd_agreement"))fail("R2054","Period and finite-difference options apply only to period_doubling refinement.",span);if(!periodic&&seedStep==0&&(key=="method"||key=="rtol"||key=="atol"||key=="max_steps"||key=="t0"))fail("R2054","Flow options require period_doubling refinement or a positive hopf_seed_step.",span);if(kind!="hopf"&&(key=="frequency"||key=="min_frequency"||key=="max_frequency"))fail("R2054","Frequency bounds apply only to Hopf refinement.",span);}
        const auto selected=chaosText(fields,"parameter","",span);
        const auto coordinate=[&](const std::string& name,const ChaosFields* bindings)->std::size_t{
            if(name.empty())fail("R2054","Choose the original declared parameter name explicitly.",span);
            std::size_t offset=0;
            for(const auto& param:input.model->parameters){
                const auto width=param.type==Type::Pentarnion?5u:1u;
                if(param.name==name){
                    if(width==5){
                        if(!chaosOption(bindings,"component"))fail("R2054","A Pentarnion parameter needs an explicit component=0..4.",span);
                        return offset+static_cast<std::size_t>(chaosInteger(bindings,"component",0,0,4,span));
                    }
                    if(chaosOption(bindings,"component"))fail("R2054","A real parameter does not accept a component option.",span);
                    return offset;
                }
                offset+=width;
            }
            fail("R2054","Unknown bifurcation parameter: "+name,span);
        };
        const auto selectedCoordinate=coordinate(selected,fields);
        std::string secondary;
        orbits::bifurcation::Options options;options.kind=kind=="fold"?PENTA_BIFURCATION_FOLD:kind=="hopf"?PENTA_BIFURCATION_HOPF:PENTA_BIFURCATION_FLIP;options.parameter=selectedCoordinate;options.hopfSeedStep=seedStep;options.maximumIterations=static_cast<std::size_t>(chaosInteger(fields,"max_iterations",25,1,100,span));options.maximumBytes=static_cast<std::size_t>(chaosInteger(fields,"max_bytes",64*1024*1024,1024,1024ll*1024*1024,span));options.maximumSeconds=chaosNumber(fields,"max_seconds",120,span);options.minimumParameter=chaosNumber(fields,"min_parameter",-1e6,span);options.maximumParameter=chaosNumber(fields,"max_parameter",1e6,span);options.tolerance=chaosNumber(fields,"tolerance",1e-7,span);options.spectralTolerance=chaosNumber(fields,"spectral_tolerance",1e-5,span);options.transversalityTolerance=chaosNumber(fields,"transversality_tolerance",1e-6,span);
        if(const auto* curveEntry=chaosOption(fields,"curve")){
            const auto* curve=recordFields(*curveEntry);
            if(!curve||periodic)fail("R2054","curve requires a settings record for a fold or Hopf point.",span);
            for(const auto& [key,value]:*curve){
                (void)value;
                if(key!="parameter"&&key!="component"&&key!="points"&&key!="step"&&key!="min_step"&&key!="max_step"&&
                   key!="min_parameter"&&key!="max_parameter"&&key!="resume")fail("R2054","Unknown fold/Hopf curve option: "+key,span);
            }
            secondary=chaosText(curve,"parameter","",span);
            auto& settings=options.curve;
            settings.requested=true;
            settings.parameter=coordinate(secondary,curve);
            settings.points=static_cast<std::size_t>(chaosInteger(curve,"points",21,2,1000,span));
            settings.step=chaosNumber(curve,"step",.05,span);
            settings.minimumStep=chaosNumber(curve,"min_step",.0001,span);
            settings.maximumStep=chaosNumber(curve,"max_step",.05,span);
            settings.minimumParameter=chaosNumber(curve,"min_parameter",-1e6,span);
            settings.maximumParameter=chaosNumber(curve,"max_parameter",1e6,span);
            if(const auto* item=chaosOption(curve,"resume")){
                const auto* saved=recordFields(*item);
                if(!saved||chaosText(saved,"format","",span)!="PentarnionBifurcationCurveCheckpoint"||
                   chaosInteger(saved,"version",0,0,1,span)!=1||chaosInteger(saved,"available",0,0,1,span)!=1)
                    fail("R2054","resume requires an available version-1 bifurcation curve checkpoint.",span);
                auto& checkpoint=settings.resume;
                checkpoint.signature=chaosText(saved,"signature","",span);
                checkpoint.checksum=chaosText(saved,"checksum","",span);
                checkpoint.nextStep=chaosNumber(saved,"next_step",0,span);
                const auto* point=chaosOption(saved,"point");
                const auto* tangent=chaosOption(saved,"tangent");
                if(checkpoint.signature.size()!=64||checkpoint.checksum.size()!=64||!point||!tangent)
                    fail("R2054","The continuation checkpoint has incomplete fingerprints or controller data.",span);
                checkpoint.point=numericVector(*point,span,false);
                checkpoint.tangent=numericVector(*tangent,span,false);
            }
        }
        options.auxiliary=kind=="hopf"?chaosNumber(fields,"frequency",0,span):periodic?chaosNumber(fields,"period",6.283185307179586,span):0;options.minimumAuxiliary=chaosNumber(fields,periodic?"min_period":"min_frequency",1e-4,span);options.maximumAuxiliary=chaosNumber(fields,periodic?"max_period":"max_frequency",1e6,span);options.fdStep=chaosNumber(fields,"fd_step",1e-4,span);options.parameterStep=chaosNumber(fields,"parameter_step",1e-4,span);options.fdAgreement=chaosNumber(fields,"fd_agreement",1e-3,span);
        options.solver.t0=chaosNumber(fields,"t0",0,span);options.solver.rtol=chaosNumber(fields,"rtol",1e-9,span);options.solver.atol=chaosNumber(fields,"atol",1e-11,span);options.solver.maxSteps=static_cast<std::size_t>(chaosInteger(fields,"max_steps",1000000,1,10000000,span));options.solver.maxRetainedCoordinates=options_.maxMatrixCoordinates;options.solver.maximumWallSeconds=options.maximumSeconds;options.solver.denseOutput=false;const auto method=chaosText(fields,"method","bdf",span);if(method!="bdf"&&method!="adams")fail("R2054","Native first-variation flows support CVODES bdf/adams.",span);options.solver.method=method=="bdf"?ode::Method::Bdf:ode::Method::Adams;
        struct Quota{std::atomic_uint64_t used{0};std::atomic_bool exhausted{false};std::uint64_t maximum;void charge(std::size_t work){auto before=used.load(std::memory_order_relaxed);for(;;){if(before>maximum||work>maximum-before){exhausted.store(true,std::memory_order_relaxed);throw std::runtime_error("Bifurcation native work budget reached.");}if(used.compare_exchange_weak(before,before+work,std::memory_order_relaxed))return;}}};auto quota=std::make_shared<Quota>();quota->maximum=static_cast<std::uint64_t>(chaosInteger(fields,"max_native_operations",I(options_.maxNativeOperations),1,I(options_.maxNativeOperations),span));auto native=chaosOdeNativeOptions(span);native.chargeOperations=[quota](std::size_t count){quota->charge(count);};
        try{const auto result=orbits::bifurcation::refine(*input.model,context_.gamma(),input.initial,input.parameters,options,native,options_.numericModuleDirectory);chargeNumericWork(1,span);const auto& r=result.report;const auto n=result.state.size();auto data=[&](const std::vector<double>& values,std::size_t rows,std::size_t columns){return numericResult(values,rows,columns,1,span);};auto parameters=input.parameters;parameters[selectedCoordinate]=r.final_parameter;
            std::string stateNames;std::vector<double> stateWidths;for(const auto& state:input.model->states){if(!stateNames.empty())stateNames+=",";stateNames+=state.name;stateWidths.push_back(state.type==Type::Pentarnion?5:1);}std::map<std::string,Value> parameterLayout;std::size_t offset=0;for(const auto& parameter:input.model->parameters){const auto width=parameter.type==Type::Pentarnion?5u:1u;parameterLayout.emplace(parameter.name,makeRecord({{"offset",I(offset+1)},{"components",I(width)}},span));offset+=width;}
            return makeRecord({{"kind",kind},{"x",data(result.state,1,n)},{"parameter",r.final_parameter},{"parameter_name",selected},{"parameter_coordinate",I(selectedCoordinate+1)},{"parameter_values",data(parameters,1,parameters.size())},{"initial",data(input.initial,1,input.initial.size())},{"initial_parameter_values",data(input.parameters,1,input.parameters.size())},{"frequency",kind=="hopf"?r.final_auxiliary:0.0},{"linear_period",kind=="hopf"?2*std::acos(-1.0)/r.final_auxiliary:0.0},{"period",periodic?r.final_auxiliary:0.0},{"vector_real",data(result.vectorReal,n,1)},{"vector_imag",data(result.vectorImag,n,1)},{"matrix",data(result.matrix,n,n)},{"spectrum_real",data(result.spectrumReal,n,1)},{"spectrum_imag",data(result.spectrumImag,n,1)},{"history",data(result.history,result.history.size()/6,6)},{"hopf_normal_form",hopfNormalFormRecord(result.hopf,span)},{"curve",bifurcationCurveRecord(result.curve,kind,selected,secondary,span)},{"residual",r.residual},{"critical_real",r.critical_real},{"critical_imag",r.critical_imag},{"crossing_derivative",r.crossing},{"quadratic_coefficient",r.quadratic},{"fd_step_difference",r.step_difference},{"neutral_error",r.neutral_error},{"amplitude",r.amplitude},{"converged",I(r.converged)},{"simple",I(r.simple)},{"transverse",I(r.transverse)},{"criticality_computed",I(r.criticality_computed)},{"nondegenerate",I(r.nondegenerate)},{"step_refined",I(r.step_refined)},{"other_critical_modes",I(r.other_critical_modes)},{"iterations",I(r.iterations)},{"evaluations",I(r.evaluations)},{"steps",I(result.steps)},{"rhs_evaluations",I(result.rhsEvaluations)},{"native_operations",I(quota->used.load(std::memory_order_relaxed))},{"cache_hit",I(result.cacheHit)},{"cache_key",result.key},{"derivative_cache_key",result.derivativeKey},{"request_hash",result.fingerprint},{"gamma",context_.gamma()},{"dimension",I(n)},{"state_names",stateNames},{"state_widths",data(stateWidths,1,stateWidths.size())},{"parameter_layout",makeRecord(parameterLayout,span)},{"source_hash",result_.sourceHash},{"history_columns",std::string("iteration,residual,step_size,line_search_alpha,parameter,frequency_or_period")},{"fundamental_period_verified",I(0)},{"threads_used",I(1)},{"corrector_derivatives",std::string(periodic?"centered_differences_of_native_first_variation_flow":"analytic_native_rhs_AD2")},{"crossing_kind",std::string(kind=="fold"?"left_null_parameter_coefficient":kind=="hopf"?"equilibrium_branch_eigenvalue_derivative":"floquet_multiplier_derivative")},{"status",std::string(r.status)},{"message",std::string(r.message)},{"settings",makeRecord({{"tolerance",options.tolerance},{"spectral_tolerance",options.spectralTolerance},{"transversality_tolerance",options.transversalityTolerance},{"fd_step",options.fdStep},{"parameter_step",options.parameterStep},{"hopf_seed_step",options.hopfSeedStep},{"fd_agreement",options.fdAgreement},{"method",method},{"rtol",options.solver.rtol},{"atol",options.solver.atol},{"t0",options.solver.t0},{"max_steps",I(options.solver.maxSteps)},{"max_seconds",options.maximumSeconds},{"max_iterations",I(options.maximumIterations)},{"max_bytes",I(options.maximumBytes)},{"min_parameter",options.minimumParameter},{"max_parameter",options.maximumParameter},{"initial_auxiliary",options.auxiliary},{"min_auxiliary",options.minimumAuxiliary},{"max_auxiliary",options.maximumAuxiliary}},span)}},span);
        }catch(const Failure&){throw;}catch(const std::exception& error){if(quota->exhausted.load(std::memory_order_relaxed))fail("R1005","Bifurcation native work budget reached.",span);fail(options_.cancellation&&options_.cancellation->load(std::memory_order_relaxed)?"R1006":"R2054",error.what(),span);}
    }
