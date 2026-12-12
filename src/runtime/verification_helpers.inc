    std::optional<Value> verificationCall(const Expr& expression,const std::vector<Value>& arguments){
        const auto& name=expression.text;const auto span=expression.span;
        if(name!="verifyexperiment"&&name!="verifyrun")return {};
        if(name=="verifyrun"){
            if(arguments.size()!=3)fail("R2052","Use verifyrun(model,verification,one_based_evidence_row).",span);
            const auto* verification=recordFields(arguments[1]);
            if(!verification||chaosText(verification,"format","",span)!="PentarnionVerification"||!verification->contains("source_experiment"))fail("R2052","Replay requires a versioned verification evidence record.",span);
            const auto selected=integer(arguments[2],span);const auto rows=chaosInteger(verification,"rows",0,1,2048,span);
            if(selected<1||selected>rows)fail("R2052","Verification evidence row is outside its one-based range.",span);
            auto stored=[&](const char* key){const auto found=verification->find(key);if(found==verification->end())fail("R2052",std::string("Missing verification replay field: ")+key,span);auto a=numericArray(found->second,span);if(a.components!=1||a.values.size()!=static_cast<std::size_t>(rows))fail("R2052","Invalid verification replay table.",span);return a.values[static_cast<std::size_t>(selected-1)];};
            const auto run=stored("run_ids");if(run<1||run!=std::trunc(run))fail("R2052","Invalid original verification run ID.",span);
            const auto* source=recordFields(verification->at("source_experiment"));
            if(!source||chaosText(source,"request_hash","",span)!=chaosText(verification,"source_request_hash","",span))fail("R2052","Verification source experiment identity changed.",span);
            const auto settingsEntry=verification->find("settings");const auto* settings=settingsEntry==verification->end()?nullptr:recordFields(settingsEntry->second);if(!settings)fail("R2052","Verification solver replay settings are missing.",span);
            std::map<std::string,Value> replayFields{{"t0",stored("t0")},{"t1",stored("t1")},{"sample_step",stored("sample_steps")},{"rtol",stored("rtols")},{"atol",stored("atols")}};
            for(const auto* key:{"method","jacobian","max_steps","max_samples","max_seconds"}){const auto found=settings->find(key);if(found==settings->end())fail("R2052","Verification solver replay settings are incomplete.",span);replayFields.emplace(key,found->second);}
            const Value overrides=makeRecord(std::move(replayFields),span);
            Expr replay=expression;replay.text="experimentrun";
            return discoveryReplay(replay,{arguments[0],verification->at("source_experiment"),I(run),overrides});
        }
        const auto* overrides=discoveryFields(arguments,3,{"horizons","rtol","atol","tightening","sample_step","method","jacobian","max_steps","max_samples","max_seconds","transient","return_tolerance","equilibrium_tolerance","min_return_time","escape_radius","threads","maximum_bytes","max_wall_seconds","max_native_operations","lyapunov","compare_method","qr_step","max_intervals","lyapunov_tolerance","minimum_positive","minimum_observation","refine_periodic","periodic_tolerance","stability_tolerance","periodic_iterations","checkpoint","resume","overwrite_checkpoint","report_progress","chaos_search","allow_empty","batch_size","spare_workers"},span);
        const auto* callable=std::get_if<ModelValue>(&arguments[0]);const auto* experiment=recordFields(arguments[1]);
        if(!callable||!callable->definition||!experiment||chaosText(experiment,"format","",span)!="PentarnionExperiment")fail("R2052","Verification requires the original checked ODE model and an executed experiment record.",span);
        auto field=[&](const char* key)->const Value&{const auto found=experiment->find(key);if(found==experiment->end())fail("R2052",std::string("Experiment is missing field: ")+key,span);return found->second;};
        const auto total=static_cast<std::size_t>(integer(field("runs"),span)),n=static_cast<std::size_t>(integer(field("coordinates"),span)),np=static_cast<std::size_t>(integer(field("parameter_count"),span));
        if(total<1||total>100000||n<1||n>128||np>128||!experiment->contains("request_hash")||!experiment->contains("cache_key"))fail("R2052","Verification requires bounded completed experiment metadata.",span);
        auto array=[&](const char* key,std::size_t columns){const auto a=numericArray(field(key),span);if(a.components!=1||a.values.size()!=total*columns||(columns&&a.columns!=columns))fail("R2052",std::string("Invalid experiment table: ")+key,span);return a.values;};
        const auto initials=array("initials",n),parameters=array("parameters",np),gammas=array("gammas",1),codes=array("status_codes",1);
        discovery::verification::Options verify;
        verify.allowEmpty=chaosInteger(overrides,"allow_empty",0,0,1,span)!=0;
        const auto selected=numericVector(arguments[2],span,true);
        if((selected.empty()&&!verify.allowEmpty)||selected.size()>256)fail("R2052","Select1..256 explicit original run IDs for verification.",span);
        const auto batchSize=static_cast<std::size_t>(chaosInteger(overrides,"batch_size",256,1,256,span));
        const bool partitioned=selected.size()>batchSize;
        std::set<std::size_t> unique;
        discovery::Options input;input.runs=selected.size();input.physicalCoordinates=static_cast<std::size_t>(integer(field("physical_coordinates"),span));input.batchSize=std::min<std::size_t>(16,input.runs);
        if(input.physicalCoordinates<1||input.physicalCoordinates>n)fail("R2052","Verification requires valid physical coordinate metadata.",span);
        input.spareWorkers=chaosInteger(overrides,"spare_workers",0,0,1,span)!=0;
        for(const auto id:selected){if(id<1||id>total||id!=std::trunc(id)||!unique.insert(static_cast<std::size_t>(id)).second)fail("R2052","Verification IDs must be unique original one-based run IDs.",span);const auto row=static_cast<std::size_t>(id)-1;if(codes[row]<1||codes[row]>8||codes[row]!=std::trunc(codes[row]))fail("R2052","Select completed numerical experiment tasks; pending/cancelled rows require resume first.",span);verify.runIds.push_back(row+1);input.gamma.push_back(gammas[row]);input.initial.insert(input.initial.end(),initials.begin()+static_cast<std::ptrdiff_t>(row*n),initials.begin()+static_cast<std::ptrdiff_t>((row+1)*n));input.parameters.insert(input.parameters.end(),parameters.begin()+static_cast<std::ptrdiff_t>(row*np),parameters.begin()+static_cast<std::ptrdiff_t>((row+1)*np));}
        const auto* original=recordFields(field("settings"));if(!original)fail("R2052","Experiment solver settings must be a typed record.",span);DiscoveryFields settings=*original;
        const std::set<std::string> solverNames{"rtol","atol","sample_step","method","jacobian","max_steps","max_samples","max_seconds","transient","return_tolerance","equilibrium_tolerance","min_return_time","escape_radius"};
        if(overrides)for(const auto& [key,value]:*overrides)if(solverNames.contains(key))settings.insert_or_assign(key,value);
        input.solver=discoverySolver(&settings,span);const auto baseline=discoverySolver(original,span);
        if(input.solver.rtol>baseline.rtol||input.solver.atol>baseline.atol)fail("R2052","Verification tolerances cannot be looser than the original experiment.",span);
        input.transient=chaosNumber(&settings,"transient",0,span);input.returnTolerance=chaosNumber(&settings,"return_tolerance",1e-3,span);input.equilibriumTolerance=chaosNumber(&settings,"equilibrium_tolerance",1e-7,span);input.minReturnTime=chaosNumber(&settings,"min_return_time",.1,span);input.escapeRadius=chaosNumber(&settings,"escape_radius",0,span);
        input.threads=static_cast<std::size_t>(chaosInteger(overrides,"threads",I(legacyWorkerRequest(parallel_.settings.threads)),0,64,span));input.maximumBytes=static_cast<std::size_t>(chaosInteger(overrides,"maximum_bytes",256*1024*1024,1024,1024ll*1024*1024,span));input.maximumWallSeconds=chaosNumber(overrides,"max_wall_seconds",300,span);
        if(const auto* horizons=chaosOption(overrides,"horizons"))verify.horizons=numericVector(*horizons,span,true);else verify.horizons={2*(baseline.t1-baseline.t0),4*(baseline.t1-baseline.t0)};
        verify.tightening=chaosNumber(overrides,"tightening",.1,span);verify.minimumObservation=chaosNumber(overrides,"minimum_observation",20,span);verify.qrStep=chaosNumber(overrides,"qr_step",.5,span);verify.lyapunovTolerance=chaosNumber(overrides,"lyapunov_tolerance",.05,span);verify.minimumPositive=chaosNumber(overrides,"minimum_positive",.02,span);verify.periodicTolerance=chaosNumber(overrides,"periodic_tolerance",1e-8,span);verify.stabilityTolerance=chaosNumber(overrides,"stability_tolerance",1e-5,span);verify.maximumIntervals=static_cast<std::size_t>(chaosInteger(overrides,"max_intervals",4096,2,16384,span));verify.periodicIterations=static_cast<std::size_t>(chaosInteger(overrides,"periodic_iterations",20,1,100,span));verify.lyapunov=chaosInteger(overrides,"lyapunov",0,0,1,span)!=0;verify.compareMethod=chaosInteger(overrides,"compare_method",1,0,1,span)!=0;verify.refinePeriodic=chaosInteger(overrides,"refine_periodic",0,0,1,span)!=0;verify.maximumSeconds=input.maximumWallSeconds;verify.resume=chaosInteger(overrides,"resume",0,0,1,span)!=0;verify.overwriteCheckpoint=chaosInteger(overrides,"overwrite_checkpoint",0,0,1,span)!=0;if(const auto* path=chaosOption(overrides,"checkpoint")){const auto* name=std::get_if<std::string>(path);if(!name)fail("R2052","Verification checkpoint path must be a string.",span);verify.checkpoint=dataPath(*name,span);}else if(verify.resume||verify.overwriteCheckpoint)fail("R2052","Verification resume/overwrite requires a checkpoint path.",span);
        verify.chaosSearch=chaosInteger(overrides,"chaos_search",0,0,1,span)!=0;
        if((selected.empty()||partitioned)&&chaosOption(overrides,"checkpoint"))fail("R2052","Empty or partitioned verification cannot use a checkpoint.",span);
        const bool reportProgress=chaosInteger(overrides,"report_progress",0,0,1,span)!=0;
        const auto batches=(input.runs+batchSize-1)/batchSize;
        if(reportProgress&&batches){
            verify.tierCompleted=solverConsoleObserver("Validation horizons completed",span);
            verify.tierCompleted(0,batches*verify.horizons.size());
        }
        const auto rows=input.runs*verify.horizons.size();if(rows>2048||rows*n>options_.maxMatrixElements||rows*std::max<std::size_t>(n,3*input.physicalCoordinates)>options_.maxMatrixCoordinates)fail("R2052","Verification evidence exceeds configured array bounds.",span);
        try{
            const auto maximum=static_cast<std::uint64_t>(chaosInteger(overrides,"max_native_operations",I(options_.maxNativeOperations),1,I(options_.maxNativeOperations),span));
            const auto native=chaosOdeNativeOptions(span);
            const ode::PreparedModel prepared(*callable->definition,native);if(prepared.coordinateCount()!=n||prepared.parameterCount()!=np||prepared.key()!=chaosText(experiment,"cache_key","",span))fail("R2052","Verification model structure differs from the original experiment.",span);
            const auto runRows=[&](discovery::Options group,const discovery::verification::Options& selection){
                const auto work=std::make_shared<std::atomic_uint64_t>(0);
                const auto exhausted=std::make_shared<std::atomic_bool>(false);
                auto boundedNative=native;
                boundedNative.chargeOperations=[work,exhausted,maximum](std::size_t count){
                    const auto previous=work->fetch_add(count,std::memory_order_relaxed);
                    if(previous>maximum||count>maximum-previous){
                        exhausted->store(true,std::memory_order_relaxed);
                        throw std::runtime_error("Verification native operation budget reached.");
                    }
                };
                group.stopRequested=[exhausted]{return exhausted->load(std::memory_order_relaxed);};
                auto evidence=discovery::verification::run(*callable->definition,group,selection,boundedNative,options_.numericModuleDirectory);
                if(exhausted->load(std::memory_order_relaxed))fail("R1005","Verification native work budget reached; the original experiment was retained.",span);
                if(evidence.cancelled)fail("R1006","Verification cancelled; the original experiment was retained.",span);
                return evidence;
            };
            discovery::verification::Result solved;
            if(!partitioned)solved=runRows(input,verify);
            else{
                // Reserve aggregate evidence storage while each group keeps its own time and work limits.
                const auto rowBytes=2048+8*(n+3*input.physicalCoordinates);
                const auto retainedPerRun=verify.horizons.size()*rowBytes;
                if(input.runs*retainedPerRun>=input.maximumBytes)fail("R2052","Partitioned verification evidence exceeds maximum_bytes.",span);
                const auto tiers=verify.horizons.size();
                std::vector<std::vector<discovery::verification::Row>> evidenceByTier(tiers);
                auto group=input;
                auto selection=verify;
                std::string identity="verification_partition_v1|"+std::to_string(batchSize)+"|"+chaosText(experiment,"request_hash","",span);
                for(const auto id:verify.runIds)identity+='|'+std::to_string(id);
                solved.parallel.effectiveThreads=0;
                solved.parallel.threadsUsed=0;
                solved.parallel.peakActiveThreads=0;
                for(std::size_t begin=0;begin<input.runs;begin+=batchSize){
                    const auto end=begin+std::min(batchSize,input.runs-begin);
                    const auto copyRows=[&](auto& target,const auto& source,std::size_t width){
                        target.assign(source.begin()+static_cast<std::ptrdiff_t>(begin*width),
                            source.begin()+static_cast<std::ptrdiff_t>(end*width));
                    };
                    group.runs=end-begin;
                    group.batchSize=std::min<std::size_t>(16,group.runs);
                    group.maximumBytes=input.maximumBytes-(input.runs-group.runs)*retainedPerRun;
                    copyRows(group.initial,input.initial,n);
                    copyRows(group.parameters,input.parameters,np);
                    copyRows(group.gamma,input.gamma,1);
                    copyRows(selection.runIds,verify.runIds,1);
                    if(verify.tierCompleted){
                        const auto priorTiers=(begin/batchSize)*tiers;
                        selection.tierCompleted=[&,priorTiers](std::size_t tier,std::size_t){
                            verify.tierCompleted(priorTiers+tier,batches*tiers);
                        };
                    }
                    auto evidence=runRows(group,selection);
                    if(begin==0){
                        solved.originalKey=evidence.originalKey;
                        solved.physicalKey=evidence.physicalKey;
                        solved.physicalCoordinates=evidence.physicalCoordinates;
                        solved.cacheHit=evidence.cacheHit;
                    }
                    solved.completed+=evidence.completed;
                    solved.elapsedSeconds+=evidence.elapsedSeconds;
                    solved.parallel.threadsUsed=std::max(solved.parallel.threadsUsed,evidence.parallel.threadsUsed);
                    identity+='|'+evidence.fingerprint;
                    for(auto& row:evidence.rows)evidenceByTier[row.tierId-1].push_back(std::move(row));
                    if(evidence.completed!=group.runs*tiers)break;
                }
                solved.fingerprint=ode::detail::sha256(identity);
                for(auto& tier:evidenceByTier)for(auto& row:tier)solved.rows.push_back(std::move(row));
            }
            chargeNumericWork(selected.size(),span);const auto count=solved.rows.size();std::map<std::string,Value> output{{"restored_tiers",I(solved.restoredTiers)},{"checkpoint_ok",I(solved.checkpointOkay)},{"checkpoint_message",solved.checkpointMessage}};
            auto numbers=[&](const char* key,auto getter){std::vector<double> values;values.reserve(count);for(const auto& row:solved.rows)values.push_back(static_cast<double>(getter(row)));output.emplace(key,numericResult(values,count,1,1,span));};
            numbers("failure_reason_codes",[](const auto& r){return r.failureReason;});numbers("near_zero_exponents",[](const auto& r){return r.nearZeroExponents;});numbers("quasiperiodic_candidate",[](const auto& r){return r.quasiperiodicCandidate;});numbers("run_ids",[](const auto& r){return r.runId;});numbers("tier_ids",[](const auto& r){return r.tierId;});numbers("status_codes",[](const auto& r){return r.status;});numbers("screen_codes",[](const auto& r){return r.screenStatus;});numbers("gammas",[](const auto& r){return r.gamma;});numbers("t0",[](const auto& r){return r.settings.t0;});numbers("t1",[](const auto& r){return r.settings.t1;});numbers("rtols",[](const auto& r){return r.settings.rtol;});numbers("atols",[](const auto& r){return r.settings.atol;});numbers("sample_steps",[](const auto& r){return r.settings.sampleStep;});numbers("stop_times",[](const auto& r){return r.stopTime;});numbers("maximum_norm",[](const auto& r){return r.maximumNorm;});numbers("return_error",[](const auto& r){return r.returnError;});numbers("periods",[](const auto& r){return r.period;});numbers("rhs_norm",[](const auto& r){return r.rhsNorm;});numbers("steps",[](const auto& r){return r.steps;});numbers("evaluations",[](const auto& r){return r.evaluations;});numbers("largest_lyapunov",[](const auto& r){return r.largest;});numbers("window_drift",[](const auto& r){return r.windowDrift;});numbers("settings_drift",[](const auto& r){return r.settingDrift;});numbers("tier_drift",[](const auto& r){return r.tierDrift;});numbers("orthogonality_error",[](const auto& r){return r.orthogonality;});numbers("lyapunov_available",[](const auto& r){return r.lyapunovAvailable;});numbers("window_converged",[](const auto& r){return r.windowConverged;});numbers("settings_converged",[](const auto& r){return r.settingsConverged;});numbers("tier_converged",[](const auto& r){return r.tierConverged;});numbers("positive",[](const auto& r){return r.positive;});numbers("periodic_converged",[](const auto& r){return r.periodicConverged;});numbers("closure_residuals",[](const auto& r){return r.closureResidual;});numbers("neutral_errors",[](const auto& r){return r.neutralError;});numbers("stable",[](const auto& r){return r.stable;});numbers("unstable",[](const auto& r){return r.unstable;});numbers("qr_intervals",[](const auto& r){return r.qrIntervals;});
            numbers("persistent_lyapunov",[](const auto& row){return row.persistentLyapunov;});
            numbers("shooting_periods",[](const auto& row){return row.shootingPeriod;});
            numbers("shooting_seed_distances",[](const auto& row){return row.shootingSeedDistance;});
            numbers("shooting_matches_trajectory",[](const auto& row){return row.shootingMatchesTrajectory;});
            auto matrix=[&](const char* key,auto getter,std::size_t columns){std::vector<double> values;values.reserve(count*columns);for(const auto& row:solved.rows){const auto& data=getter(row);values.insert(values.end(),data.begin(),data.end());}output.emplace(key,numericResult(values,count,columns,1,span));};
            matrix("states",[](const auto& r)->const auto&{return r.state;},n);matrix("exponents",[](const auto& r)->const auto&{return r.exponents;},input.physicalCoordinates);matrix("reference_exponents",[](const auto& r)->const auto&{return r.referenceExponents;},input.physicalCoordinates);matrix("floquet_moduli",[](const auto& r)->const auto&{return r.floquetModuli;},input.physicalCoordinates);
            std::string labels,messages,diagnosticStatuses;for(std::size_t index=0;index<count;++index){const auto& row=solved.rows[index];const auto prefix="Row "+std::to_string(index+1)+"; run "+std::to_string(row.runId)+"; tier "+std::to_string(row.tierId)+": ";labels+=prefix+row.label+"\n";diagnosticStatuses+=prefix+row.diagnosticStatus+"\n";if(!row.message.empty()&&messages.size()+row.message.size()+prefix.size()<65536)messages+=prefix+row.message+"\n";}
            output.emplace("format",std::string("PentarnionVerification"));output.emplace("version",I(1));output.emplace("rows",I(count));output.emplace("completed",I(solved.completed));output.emplace("selected",I(input.runs));output.emplace("tiers",I(verify.horizons.size()));output.emplace("physical_coordinates",I(input.physicalCoordinates));output.emplace("coordinates",I(n));output.emplace("cache_hit",I(solved.cacheHit));output.emplace("cache_key",solved.originalKey);output.emplace("physical_cache_key",solved.physicalKey);output.emplace("request_hash",solved.fingerprint);output.emplace("source_request_hash",field("request_hash"));output.emplace("source_experiment",arguments[1]);output.emplace("source_hash",result_.sourceHash);output.emplace("requested_threads",I(input.threads));output.emplace("threads_used",I(solved.parallel.threadsUsed));output.emplace("elapsed_seconds",solved.elapsedSeconds);output.emplace("labels",labels);output.emplace("diagnostic_statuses",diagnosticStatuses);output.emplace("messages",messages);output.emplace("status",std::string(solved.completed==rows?"completed":"partial"));output.emplace("notice",std::string(verify.chaosSearch?
                "Finite-time numerical evidence. A chaotic candidate has bounded, nonstationary replay and positive growth across both late windows of each solver in two successive horizons. Autonomous evidence includes a near-zero flow exponent. Shooting diagnostics describe a separate orbit unless the original trajectory follows it."
                :"Finite-time numerical evidence only. Code10=chaotic_candidate requires full-state recurrence and two longer-horizon, positive window/method/QR-converged estimates; Code11=quasiperiodic_candidate requires an autonomous recurrent trajectory and at least two converged near-zero exponents, but cannot exclude long periods/resonance; neither chaos, a torus nor global boundedness is certified. Unavailable diagnostics have zero placeholders and availability flags."));
            const auto method=input.solver.method==ode::Method::Bdf?"bdf":input.solver.method==ode::Method::Adams?"adams":input.solver.method==ode::Method::Erk?"erk":"esdirk";
            output.emplace("settings",makeRecord({{"method",std::string(method)},{"jacobian",input.solver.jacobian},{"tightening",verify.tightening},{"transient",input.transient},{"return_tolerance",input.returnTolerance},{"equilibrium_tolerance",input.equilibriumTolerance},{"min_return_time",input.minReturnTime},{"escape_radius",input.escapeRadius},{"qr_step",verify.qrStep},{"reference_qr_step",verify.qrStep/2},{"compare_method",I(verify.compareMethod)},{"lyapunov",I(verify.lyapunov)},{"refine_periodic",I(verify.refinePeriodic)},{"chaos_search",I(verify.chaosSearch)},{"minimum_observation",verify.minimumObservation},{"lyapunov_tolerance",verify.lyapunovTolerance},{"minimum_positive",verify.minimumPositive},{"periodic_tolerance",verify.periodicTolerance},{"stability_tolerance",verify.stabilityTolerance},{"max_intervals",I(verify.maximumIntervals)},{"periodic_iterations",I(verify.periodicIterations)},{"max_steps",I(input.solver.maxSteps)},{"max_samples",I(input.solver.maxSamples)},{"max_seconds",input.solver.maximumWallSeconds}},span));
            return makeRecord(std::move(output),span);
        }catch(const Failure&){throw;}catch(const ode::OdeError& error){fail(options_.cancellation&&options_.cancellation->load()?"R1006":"R2052",error.what(),span);}catch(const std::exception& error){fail(options_.cancellation&&options_.cancellation->load()?"R1006":"R2052",error.what(),span);}
    }
