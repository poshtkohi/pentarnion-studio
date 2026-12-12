    std::optional<Value> itoRefinementCall(const Expr& expression,const std::vector<Value>& arguments) {
        if(expression.text!="sdesolve_ito_refine")return {};
        const auto span=expression.span;
        requireOutsideIterationObserver(span);
        if(arguments.size()!=4)
            fail("R2664","Use sdesolve_ito_refine(drift_coefficients,diffusion_coefficients,initial,options(...)).",span);
        const auto* fields=recordFields(arguments[3]);
        if(!fields||!fields->contains("duration")||!fields->contains("fine_steps")||
           !fields->contains("paths")||!fields->contains("seed"))
            fail("R2664","Coupled Itô refinement needs duration, fine_steps, paths and seed.",span);
        constexpr std::array<std::string_view,8> keys{
            "duration","fine_steps","paths","seed","first_path","threads","method","interpretation"};
        for(const auto& item:*fields)
            if(std::ranges::find(keys,std::string_view(item.first))==keys.end())
                fail("R2664","Unknown coupled Itô option: "+item.first,span);
        const auto count=[&](const char* key,I fallback,I lower,I upper) {
            const auto item=fields->find(key);
            const auto value=item==fields->end()?fallback:integer(item->second,span);
            if(value<lower||value>upper)fail("R2664",std::string(key)+" exceeds its integer bound.",span);
            return value;
        };
        const auto drift=numericVector(arguments[0],span,false),diffusion=numericVector(arguments[1],span,false);
        const auto steps=count("fine_steps",0,4,250000);
        const auto paths=count("paths",0,1,100000);
        const auto seed=integer(fields->at("seed"),span);
        const auto first=count("first_path",1,1,1'000'000'000);
        const auto threads=count("threads",0,0,64);
        const auto textOption=[&](const char* key,const char* fallback) {
            const auto item=fields->find(key);
            if(item==fields->end())return std::string(fallback);
            if(const auto* text=std::get_if<std::string>(&item->second))return *text;
            fail("R2664",std::string(key)+" must be a string.",span);
        };
        const auto method=textOption("method","milstein"),interpretation=textOption("interpretation","ito");
        if(seed<0||(method!="euler"&&method!="milstein")||(interpretation!="ito"&&interpretation!="stratonovich"))
            fail("R2664","Use a nonnegative seed, method euler or milstein, and interpretation ito or stratonovich.",span);
        const auto pathCount=static_cast<std::size_t>(paths);
        if(pathCount>std::min(options_.maxMatrixElements,options_.maxMatrixCoordinates)/3)
            fail("R1902","Coupled Itô terminal samples exceed the array allocation limit.",span);

        ode::ito::RefinementRequest request;
        request.drift=drift;
        request.diffusion=diffusion;
        request.initial=real(arguments[2],span);
        request.duration=real(fields->at("duration"),span);
        request.fineSteps=static_cast<std::size_t>(steps);
        request.paths=pathCount;
        request.firstPath=static_cast<std::size_t>(first);
        request.threads=static_cast<std::size_t>(threads);
        request.maximumWork=static_cast<std::size_t>(std::min<std::uint64_t>(24'000'000,options_.maxNativeOperations));
        request.seed=static_cast<std::uint64_t>(seed);
        request.method=method=="euler"?ode::ito::RefinementMethod::Euler:ode::ito::RefinementMethod::Milstein;
        request.interpretation=interpretation=="ito"?ode::ito::StochasticInterpretation::Ito:
            ode::ito::StochasticInterpretation::Stratonovich;
        request.cancellation=options_.cancellation;
        request.charge=[&](std::size_t amount){chargeNumericWork(amount,span);};
        try {
            const auto answer=ode::ito::refine(request);
            using Reference=ode::ito::ReferenceModel;
            const bool hasReference=answer.reference!=Reference::None;
            const std::vector<double> terminalSummary(answer.summary.begin(),answer.summary.end());
            const std::vector<double> pairedSummary(answer.paired.begin(),answer.paired.end());
            const std::vector<double> grids{static_cast<double>(steps/4),static_cast<double>(steps/2),static_cast<double>(steps)};
            return makeRecord({
                {"terminal",numericResult(answer.terminals,pathCount,3,1,span)},
                {"brownian_terminal",numericResult(answer.brownianTerminal,pathCount,1,1,span)},
                {"summary",numericResult(terminalSummary,3,2,1,span)},{"paired",numericResult(pairedSummary,2,3,1,span)},
                {"grid_steps",numericResult(grids,3,1,1,span)},
                {"reference_terminal",numericResult(answer.referenceTerminal,hasReference?pathCount:0,1,1,span)},
                {"reference_errors",numericResult(answer.referenceErrors,hasReference?3:0,3,1,span)},
                {"drift_coefficients",numericResult(drift,1,drift.size(),1,span)},
                {"ito_drift_coefficients",numericResult(answer.itoDrift,1,answer.itoDrift.size(),1,span)},
                {"diffusion_coefficients",numericResult(diffusion,1,diffusion.size(),1,span)},
                {"initial",request.initial},{"duration",request.duration},
                {"fine_steps",steps},{"paths",paths},{"first_path",first},{"seed",seed},
                {"threads_used",I(answer.threadsUsed)},{"time_updates",I(answer.updates)},{"native_operations",I(answer.work)},
                {"strong_order_available",I(answer.strongOrderAvailable)},{"strong_order",answer.strongOrder},
                {"sample_variance_available",I(paths>1)},{"reference_available",I(hasReference)},
                {"reference_mean",answer.referenceMean},
                {"reference_model",std::string(answer.reference==Reference::Geometric?"geometric":
                    answer.reference==Reference::Constant?"constant_coefficients":"unavailable")},
                {"method",method},{"interpretation",interpretation},
                {"stream_family",std::string("mt19937_64_splitmix64_box_muller_v1")}
            },span);
        } catch(const ode::ito::Error& error) {
            using Kind=ode::ito::ErrorKind;
            fail(error.kind==Kind::Resource?"R1005":error.kind==Kind::Cancelled?"R1006":
                 error.kind==Kind::Arithmetic?"R2665":"R2664",error.what(),span);
        }
    }
