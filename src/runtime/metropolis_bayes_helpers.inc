    struct MetropolisCallback {
        native_functions::Callback native;
        std::vector<double> point;
        double gamma=1;
        void evaluate(std::span<const double> input,std::span<double> output) {
            std::copy(input.begin(),input.end(),point.begin());
            native.evaluateValues(gamma,point,output);
        }
    };

    MetropolisCallback prepareMetropolisCallback(const Value& function,std::size_t coordinates,
        const Value* parameters,const native_functions::Options& native,SourceSpan span) {
        const auto* handle=std::get_if<FunctionValue>(&function);
        if(!handle||!handle->definition||handle->definition->parameters.size()<coordinates)
            fail("R2664","Metropolis requires a declared callback with one leading real argument per coordinate.",span);
        for(std::size_t i=0;i<coordinates;++i)
            if(handle->definition->parameters[i].type!=Type::Real)
                fail("R2664","Leading Metropolis callback arguments must be real scalars.",span);
        std::map<std::string,Value> bindings;
        if(parameters)bindings.emplace("parameters",*parameters);
        const auto zero=numericResult(std::vector<double>(coordinates),1,coordinates,1,span);
        auto input=derivativeInput(function,zero,&bindings,span);
        return {native_functions::Callback(*input.definition,native),std::move(input.flat),context_.gamma()};
    }

    std::function<std::optional<double>(std::span<const double>,std::span<double>)>
    prepareHierarchicalHamiltonian(const std::vector<Value>& arguments,const std::map<std::string,Value>* fields,
        std::size_t width,std::size_t& groupCount,std::size_t& noiseColumns,
        const std::function<void(std::size_t)>& charge,SourceSpan span) {
        const auto observations=numericVector(arguments[0],span,false);
        const auto rawGroups=numericVector(arguments[1],span,false);
        if(observations.size()<2||observations.size()>64||rawGroups.size()!=observations.size())
            fail("R2664","Supply 2 to 64 observations and one group label per observation.",span);
        std::vector<std::size_t> groups;
        for(const auto value:rawGroups) {
            if(!std::isfinite(value)||value<1||value>observations.size()||value!=std::trunc(value))
                fail("R2664","Use consecutive integer group labels starting at one.",span);
            groups.push_back(static_cast<std::size_t>(value)-1);
            groupCount=std::max(groupCount,groups.back()+1);
        }
        noiseColumns=1;
        std::vector<double> design(observations.size(),1),correlation;
        if(const auto* value=chaosOption(fields,"noise_design")) {
            const auto data=numericArray(*value,span);
            if(data.logical||data.components!=1||data.rows!=observations.size()||data.columns<1||data.columns>13)
                fail("R2664","Use one nonempty real noise design row per observation.",span);
            noiseColumns=data.columns;
            design=data.values;
        }
        if(width!=2+noiseColumns+groupCount)
            fail("R2664","Provide starts in [location, log group scale, noise coefficients, group latents] order.",span);
        if(const auto* value=chaosOption(fields,"noise_correlation")) {
            const auto data=numericArray(*value,span);
            if(data.logical||data.components!=1||data.rows!=observations.size()||data.columns!=observations.size())
                fail("R2664","The noise correlation must be square in observation order.",span);
            correlation=data.values;
        }
        auto priorMean=std::vector<double>(2+noiseColumns,0);
        auto priorScales=std::vector<double>(2+noiseColumns,1);
        priorScales.front()=10;
        if(const auto* value=chaosOption(fields,"prior_mean"))priorMean=numericVector(*value,span,false);
        if(const auto* value=chaosOption(fields,"prior_scales"))priorScales=numericVector(*value,span,false);
        return inference::bayes::gaussianHierarchicalScore(
            {observations,design,correlation,priorMean,priorScales,groups,groupCount,noiseColumns,charge});
    }

    Value metropolisBayesCall(const Expr& expression,const std::vector<Value>& arguments) {
        const auto span=expression.span;
        const bool slice=expression.text=="bayes_slice";
        const bool hierarchical=expression.text=="bayes_hierarchical_hmc";
        const bool hamiltonian=hierarchical||expression.text=="bayes_hmc";
        const auto required=hierarchical?3u:2u;
        requireOutsideIterationObserver(span);
        const auto* fields=chaosFields(arguments,required,{"draws","seed","warmup","thin","adapt","scales",
            "proposal_factor","proposal_covariance","proposal_scatter","proposal_df","proposal_center","lower","upper","parameters",
            "predictive","predictive_parameters","predictive_normals",
            "diagnostics_lag","max_seconds","max_native_operations","max_steps_out","max_shrinks",
            "step_size","leapfrog_steps","mass","target_acceptance","noise_design","noise_correlation",
            "prior_mean","prior_scales"},span);
        if(fields)for(const auto& [key,value]:*fields) {
            (void)value;
            const bool sliceOnly=key=="max_steps_out"||key=="max_shrinks";
            const bool metropolisOnly=key=="adapt"||key=="proposal_factor"||key=="proposal_covariance"||
                key=="proposal_scatter"||key=="proposal_df"||key=="proposal_center";
            const bool hmcOnly=key=="step_size"||key=="leapfrog_steps"||key=="mass"||key=="target_acceptance";
            const bool hierarchyOnly=key=="noise_design"||key=="noise_correlation"||
                key=="prior_mean"||key=="prior_scales";
            const bool proposalOnly=(metropolisOnly&&key!="adapt")||key=="scales";
            if((slice&&metropolisOnly)||(!slice&&sliceOnly)||(!hamiltonian&&hmcOnly)||
               (!hierarchical&&hierarchyOnly)||(hamiltonian&&proposalOnly)||(hierarchical&&key=="parameters"))
                fail("R2664","The option is incompatible with this sampler: "+key,span);
        }

        const auto starts=numericArray(arguments[required-1],span);
        const auto n=starts.columns;
        if(starts.components!=1||starts.logical||starts.rows<2||starts.rows>16||n<1||n>16)
            fail("R2664","Provide 2 to 16 initial rows with 1 to 16 real coordinates each.",span);
        using inference::bayes::MetropolisRequest;
        MetropolisRequest request;
        request.slice=slice;
        request.sliceStepsOut=static_cast<std::size_t>(chaosInteger(fields,"max_steps_out",32,1,4096,span));
        request.sliceMaximumShrinks=static_cast<std::size_t>(chaosInteger(fields,"max_shrinks",1024,1,65536,span));
        request.dimension=n;
        request.chains=starts.rows;
        request.starts=starts.values;
        request.draws=static_cast<std::size_t>(chaosInteger(fields,"draws",2000,16,16384,span));
        request.warmup=static_cast<std::size_t>(chaosInteger(fields,"warmup",500,0,100000,span));
        request.thin=static_cast<std::size_t>(chaosInteger(fields,"thin",1,1,32,span));
        request.seed=static_cast<std::uint64_t>(chaosInteger(fields,"seed",0,0,std::numeric_limits<I>::max(),span));
        const auto* centerOption=chaosOption(fields,"proposal_center");
        const auto center=centerOption?numericVector(*centerOption,span,false):std::vector<double>{};
        if(centerOption&&center.size()!=n)
            fail("R2664","An independence proposal needs a center with one entry per sampled coordinate.",span);
        request.proposalCenter=center;
        request.adapt=slice?false:chaosInteger(fields,"adapt",centerOption?0:1,0,1,span)!=0;
        if(centerOption&&request.adapt)
            fail("R2664","An independence proposal requires adapt=0.",span);
        if(chaosOption(fields,"proposal_df"))
            request.proposalDegrees=static_cast<std::size_t>(chaosInteger(fields,"proposal_df",0,1,64,span));
        request.diagnosticsLag=static_cast<std::size_t>(chaosInteger(fields,"diagnostics_lag",128,3,1023,span));
        request.predictiveNormals=static_cast<std::size_t>(chaosInteger(fields,"predictive_normals",0,0,8,span));
        request.maximumSeconds=chaosNumber(fields,"max_seconds",45,span);
        const I hostLimit=static_cast<I>(std::min<std::uint64_t>(options_.maxNativeOperations,std::numeric_limits<I>::max()));
        if(hostLimit<1)fail("R1005","No native work is available for Metropolis sampling.",span);
        request.maximumWork=static_cast<std::uint64_t>(chaosInteger(fields,"max_native_operations",
            std::min<I>(50'000'000,hostLimit),1,hostLimit,span));
        const auto* proposal=chaosOption(fields,"proposal_factor");
        const auto* covarianceOption=chaosOption(fields,"proposal_covariance");
        const auto* scatterOption=chaosOption(fields,"proposal_scatter");
        if((request.proposalDegrees&&covarianceOption)||(!request.proposalDegrees&&scatterOption))
            fail("R2664","Use proposal_scatter for a Student t proposal and proposal_covariance for a Gaussian proposal.",span);
        const auto* proposalMatrix=scatterOption?scatterOption:covarianceOption;
        const auto* scales=chaosOption(fields,"scales");
        if(static_cast<int>(proposal!=nullptr)+static_cast<int>(proposalMatrix!=nullptr)+
           static_cast<int>(scales!=nullptr)>1)
            fail("R2664","Specify one proposal matrix, lower triangular factor, or diagonal scales.",span);
        std::vector<double> factor,covariance,mass;
        if(hamiltonian) {
            const auto* value=chaosOption(fields,"mass");
            mass=value?numericVector(*value,span,false):std::vector<double>(n,1);
            request.hmcMass=mass;
            request.hmcStepSize=chaosNumber(fields,"step_size",.1,span);
            request.hmcTargetAcceptance=chaosNumber(fields,"target_acceptance",.8,span);
            request.hmcLeapfrogSteps=static_cast<std::size_t>(chaosInteger(fields,"leapfrog_steps",12,1,128,span));
        } else if(proposalMatrix) {
            const auto data=numericArray(*proposalMatrix,span);
            if(data.components!=1||data.logical||data.rows!=n||data.columns!=n)
                fail("R2664","The proposal matrix must be square real and use sampled coordinate order.",span);
            covariance=data.values;
        } else if(proposal) {
            const auto data=numericArray(*proposal,span);
            if(data.components!=1||data.logical||data.rows!=n||data.columns!=n)
                fail("R2664","The proposal factor must be a square lower-triangular real matrix.",span);
            factor=data.values;
        } else {
            const auto sigmas=scales?numericVector(*scales,span,false):std::vector<double>(n,1);
            if(sigmas.size()!=n)fail("R2664","Each sampled coordinate needs a diagonal proposal scale.",span);
            factor.resize(n*n);
            for(std::size_t i=0;i<n;++i)factor[i*n+i]=sigmas[i];
        }
        request.proposalFactor=factor;
        request.proposalCovariance=covariance;
        const auto* low=chaosOption(fields,"lower");
        const auto* high=chaosOption(fields,"upper");
        if(bool(low)!=bool(high))fail("R2664","Supply both lower and upper support limits.",span);
        const auto lower=low?numericVector(*low,span,false):std::vector<double>{};
        const auto upper=high?numericVector(*high,span,false):std::vector<double>{};
        request.lower=lower;
        request.upper=upper;
        std::uint64_t used=0;
        const auto charge=[&](std::size_t work) {
            if(work>request.maximumWork-used)fail("R1005","Metropolis callbacks and sampling exceeded their shared work allowance.",span);
            used+=work;
            if(work)chargeNumericWork(1+(work-1)/64,span);
        };
        request.charge=charge;
        request.cancelled=[this]{return options_.cancellation&&options_.cancellation->load(std::memory_order_relaxed);};

        try {
            auto native=derivativeNativeOptions(span);
            native.chargeOperations=charge;
            std::optional<MetropolisCallback> density;
            std::size_t groupCount=0,noiseColumns=0,outputs=0;
            native_functions::DerivativeRequest derivative;
            const auto inSupport=[&](double flag) {
                if(flag!=0&&flag!=1)fail("R2664","A native density support flag must be 0 or 1.",span);
                return flag==1;
            };
            if(hierarchical) {
                request.logDensityGradient=prepareHierarchicalHamiltonian(arguments,fields,n,groupCount,noiseColumns,charge,span);
            } else {
                density=prepareMetropolisCallback(arguments[0],n,chaosOption(fields,"parameters"),native,span);
                const auto& resultTypes=density->native.outputTypes();
                if(resultTypes!=std::vector<Type>{Type::Real}&&resultTypes!=std::vector<Type>{Type::Real,Type::Real})
                    fail("R2664","The compiled density must return a real log density or (real log density, real support flag).",span);
                outputs=resultTypes.size();
                if(hamiltonian) {
                    for(std::size_t j=0;j<n;++j)derivative.active.push_back(j);
                    request.logDensityGradient=[&](std::span<const double> point,std::span<double> gradient)->std::optional<double> {
                        if(outputs==2) {
                            std::array<double,2> values{};
                            density->evaluate(point,values);
                            if(!inSupport(values[1]))return {};
                        } else std::copy(point.begin(),point.end(),density->point.begin());
                        const auto evaluated=density->native.evaluate(density->gamma,density->point,derivative);
                        std::copy_n(evaluated.jacobian.begin(),n,gradient.begin());
                        return evaluated.values[0];
                    };
                } else request.logDensity=[&](std::span<const double> point)->std::optional<double> {
                    std::array<double,2> values{};
                    density->evaluate(point,std::span<double>(values).first(outputs));
                    if(outputs==2&&!inSupport(values[1]))return {};
                    return values[0];
                };
            }
            std::optional<MetropolisCallback> predictive;
            const auto* parameters=chaosOption(fields,"predictive_parameters");
            if(const auto* predict=chaosOption(fields,"predictive")) {
                predictive=prepareMetropolisCallback(*predict,n+request.predictiveNormals,parameters,native,span);
                const auto& outputs=predictive->native.outputTypes();
                if(outputs.empty()||outputs.size()>16||std::any_of(outputs.begin(),outputs.end(),[](auto t){return t!=Type::Real;}))
                    fail("R2664","Native predictive callbacks must return 1 to 16 real values.",span);
                request.predictionSize=outputs.size();
                request.predict=[&](auto input,auto output){predictive->evaluate(input,output);};
            } else if(parameters||request.predictiveNormals)
                fail("R2664","Predictive settings require a native predictive callback.",span);

            const auto total=request.chains*request.draws,p=request.predictionSize,c=request.chains;
            if(total>65'536||total*std::max(n,p)>options_.maxMatrixElements||
               total*(n+p+2)+n*n+p*p+12*n+c*n+lower.size()+upper.size()+
                   ((centerOption||proposalMatrix||slice)?n*n:0)+(hamiltonian?3*c+n:0)>options_.maxMatrixCoordinates)
                fail("R1005","The retained Metropolis output exceeds the configured array budget.",span);
            const auto answer=inference::bayes::metropolis(request);
            const auto column=[&](const std::vector<double>& data){return numericResult(data,data.size(),1,1,span);};
            return makeRecord({
                {"samples",numericResult(answer.samples,total,n,1,span)},{"log_density",column(answer.logDensity)},
                {"chain",column(answer.chain)},{"mean",column(answer.mean)},
                {"covariance",numericResult(answer.covariance,n,n,1,span)},
                {"quantiles",numericResult(answer.quantiles,n,3,1,span)},
                {"acceptance",column(answer.acceptance)},{"warmup_acceptance",column(answer.warmupAcceptance)},
                {"proposal_multiplier",column(answer.proposalMultiplier)},
                {"proposal_factor",(centerOption||proposalMatrix)?numericResult(answer.proposalFactor,n,n,1,span):
                                   numericResult({},0,0,1,span)},{"rhat",column(answer.rhat)},
                {"bulk_ess",column(answer.bulkEss)},{"tail_ess",column(answer.tailEss)},
                {"diagnostics_available",column(answer.diagnosticsAvailable)},{"ess_lag_limited",column(answer.essLagLimited)},
                {"predictive_samples",numericResult(answer.predictiveSamples,p?total:0,p,1,span)},
                {"predictive_mean",column(answer.predictiveMean)},
                {"predictive_covariance",numericResult(answer.predictiveCovariance,p,p,1,span)},
                {"initial_states",numericResult(starts.values,c,n,1,span)},
                {"lower_bounds",column(lower)},{"upper_bounds",column(upper)},
                {"initial_widths",slice?numericResult(factor,n,n,1,span):numericResult({},0,0,1,span)},
                {"max_steps_out",I(slice?request.sliceStepsOut:0)},
                {"max_shrinks",I(slice?request.sliceMaximumShrinks:0)},
                {"diagnostics_lag",I(request.diagnosticsLag)},
                {"chains",I(c)},{"draws_per_chain",I(request.draws)},{"warmup",I(request.warmup)},
                {"thin",I(request.thin)},{"seed",I(request.seed)},{"native_operations",I(used)},
                {"density_evaluations",I(answer.evaluations)},{"support_rejections",I(answer.outsideSupport)},
                {"prediction_dimension",I(p)},{"proposal_df",I(request.proposalDegrees)},
                {"gradient_evaluations",I(answer.gradientEvaluations)},
                {"hmc_step_size",column(answer.hmcStepSize)},{"hmc_divergences",column(answer.hmcDivergences)},
                {"hmc_warmup_divergences",column(answer.hmcWarmupDivergences)},{"hmc_mass",column(mass)},
                {"group_count",I(groupCount)},{"noise_coefficients",I(noiseColumns)},
                {"method",std::string(hierarchical?"hierarchical_heteroscedastic_hamiltonian_split_rank":
                    hamiltonian?"hamiltonian_leapfrog_split_rank":slice?"coordinate_slice_stepping_out_split_rank":request.proposalDegrees?
                    (centerOption?"student_t_independence_metropolis_hastings_split_rank":"student_t_random_walk_metropolis_split_rank"):
                    (centerOption?"independence_metropolis_hastings_split_rank":"random_walk_metropolis_split_rank"))},
                {"density_cache_key",density?density->native.key():std::string{}},
                {"predictive_cache_key",predictive?predictive->native.key():std::string{}}
            },span);
        } catch(const inference::bayes::Error& error) {
            using Kind=inference::bayes::ErrorKind;
            fail(error.kind==Kind::Resource?"R1005":error.kind==Kind::Cancelled?"R1006":"R2664",error.what(),span);
        } catch(const ode::OdeError& error) {
            fail(options_.cancellation&&options_.cancellation->load()?"R1006":error.code,error.what(),span);
        }
    }