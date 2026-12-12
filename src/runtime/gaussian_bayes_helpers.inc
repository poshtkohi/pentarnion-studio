    Value gaussianBayesCall(const Expr& expression,const std::vector<Value>& arguments) {
        const auto span=expression.span;
        requireOutsideIterationObserver(span);
        const auto realArray=[&](const Value& value) {
            auto result=numericArray(value,span);
            if(!result.rows||!result.columns||result.rows>64||result.columns>64||result.components!=1||result.logical)
                fail("R2663","Gaussian inference expects real arrays with 1 to 64 rows and columns.",span);
            return result;
        };
        const auto vector=[&](const Value& value) {
            auto result=realArray(value);
            if(result.rows!=1&&result.columns!=1)
                fail("R2663","Gaussian means and observations must be real vectors.",span);
            return result.values;
        };
        inference::bayes::GaussianControl control;
        control.maximumWork=options_.maxNativeOperations;
        control.cancelled=[this]{return options_.cancellation&&options_.cancellation->load(std::memory_order_relaxed);};
        control.charge=[this,span](std::size_t units){chargeNumericWork(units,span);};
        try {
            if(expression.text=="bayes_gaussian_hierarchical") {
                if(arguments.size()!=4&&arguments.size()!=5)
                    fail("R2663","Supply shared mean, shared covariance, local covariance, experiments and optional prediction.",span);
                const auto mean=vector(arguments[0]);
                const auto prior=realArray(arguments[1]),local=realArray(arguments[2]);
                const auto* groups=std::get_if<TupleValue>(&arguments[3]);
                if(prior.rows!=mean.size()||prior.columns!=prior.rows||local.rows!=local.columns||
                   !groups||(*groups)->values.empty()||(*groups)->values.size()>32)
                    fail("R2663","Supply matching prior dimensions and a tuple of up to 32 experiment records.",span);
                struct Experiment {
                    NumericArray sharedDesign,localDesign,noise;
                    std::vector<double> data;
                    inference::bayes::GaussianGroupedDesign design()const {
                        return {sharedDesign.values,localDesign.values,noise.values,sharedDesign.rows};
                    }
                };
                const auto parse=[&](const Value& value,bool prediction) {
                    const auto* fields=recordFields(value);
                    if(!fields||!fields->contains("shared_design")||!fields->contains("local_design")||
                       (!prediction&&(!fields->contains("observations")||!fields->contains("noise")))||
                       fields->size()!=(prediction?2+static_cast<std::size_t>(fields->contains("noise")):4))
                        fail("R2663","Each experiment needs shared_design and local_design. Training records also need observations and noise.",span);
                    Experiment parsed;
                    parsed.sharedDesign=realArray(fields->at("shared_design"));
                    parsed.localDesign=realArray(fields->at("local_design"));
                    if(fields->contains("noise"))parsed.noise=realArray(fields->at("noise"));
                    if(!prediction)parsed.data=vector(fields->at("observations"));
                    const auto rows=parsed.sharedDesign.rows;
                    if(parsed.sharedDesign.columns!=mean.size()||parsed.localDesign.rows!=rows||
                       parsed.localDesign.columns!=local.rows||(!prediction&&parsed.data.size()!=rows)||
                       (!parsed.noise.values.empty()&&(parsed.noise.rows!=rows||parsed.noise.columns!=rows)))
                        fail("R2663","A hierarchical design, observations or covariance have incompatible dimensions.",span);
                    return parsed;
                };
                std::vector<Experiment> stored;
                stored.reserve((*groups)->values.size());
                for(const auto& group:(*groups)->values)stored.push_back(parse(group,false));
                std::vector<inference::bayes::GaussianExperiment> experiments;
                experiments.reserve(stored.size());
                for(const auto& entry:stored)experiments.push_back({entry.design(),entry.data});
                Experiment prediction;
                if(arguments.size()==5) {
                    const auto* fields=recordFields(arguments[4]);
                    if(!fields||fields->size()!=1||!fields->contains("prediction"))
                        fail("R2663","Use options(prediction=options(shared_design=H,local_design=Z[,noise=R])).",span);
                    prediction=parse(fields->at("prediction"),true);
                }
                const auto result=inference::bayes::gaussianHierarchy(
                    {mean,prior.values,local.values,local.rows,experiments,prediction.design(),control});
                const auto& model=result.posterior;
                const auto joint=model.mean.size(),predict=model.predictiveMean.size();
                const auto localBegin=model.mean.begin()+static_cast<std::ptrdiff_t>(mean.size());
                const std::vector<double> sharedMeans(model.mean.begin(),localBegin),localMeans(localBegin,model.mean.end());
                const std::vector<double> offsets(result.experimentOffsets.begin(),result.experimentOffsets.end());
                return makeRecord({
                    {"shared_mean",numericResult(sharedMeans,mean.size(),1,1,span)},
                    {"shared_covariance",numericResult(result.sharedCovariance,mean.size(),mean.size(),1,span)},
                    {"local_means",numericResult(localMeans,experiments.size(),local.rows,1,span)},
                    {"joint_mean",numericResult(model.mean,joint,1,1,span)},
                    {"joint_covariance",numericResult(model.covariance,joint,joint,1,span)},
                    {"predictive_mean",numericResult(model.predictiveMean,predict,1,1,span)},
                    {"predictive_covariance",numericResult(model.predictiveCovariance,predict,predict,1,span)},
                    {"experiment_offsets",numericResult(offsets,offsets.size(),1,1,span)},
                    {"experiment_count",I(experiments.size())},{"native_operations",I(model.work)},
                    {"log_evidence",model.logEvidence},{"information_gain",model.informationGain},
                    {"whitened_data_residual",model.whitenedDataResidual},
                    {"prediction_scope",std::string(prediction.sharedDesign.rows?"new_experiment":"repeat_observed_experiments")},
                    {"method",std::string("conjugate_hierarchical_gaussian")}},span);
            }
            if(expression.text=="bayes_gaussian_schedule") {
                if(arguments.size()!=4)
                    fail("R2663","Use bayes_gaussian_schedule(prior_covariance,H,noise,observation_count).",span);
                const auto prior=realArray(arguments[0]),design=realArray(arguments[1]),noise=realArray(arguments[2]);
                const auto count=integer(arguments[3],span);
                if(prior.rows!=prior.columns||design.columns!=prior.rows||noise.rows!=design.rows||
                   noise.columns!=noise.rows||count<1||static_cast<std::size_t>(count)>design.rows)
                    fail("R2663","Schedule dimensions must agree and the observation count must fit the available rows.",span);
                const auto result=inference::bayes::gaussianSchedule(prior.values,prior.rows,
                    {design.values,noise.values,design.rows},static_cast<std::size_t>(count),control);
                const std::vector<double> indices(result.indices.begin(),result.indices.end());
                return makeRecord({{"best_indices",numericResult(indices,indices.size(),1,1,span)},
                    {"information_gain",result.information},{"runner_up_information",result.runnerUpInformation},
                    {"has_runner_up",I(result.schedulesChecked>1)},{"schedules_checked",I(result.schedulesChecked)},
                    {"native_operations",I(result.work)},{"method",std::string("exhaustive_linear_gaussian_schedule")}},span);
            }
            if(expression.text=="shapley_gaussian"||expression.text=="shapley_gaussian_quadratic") {
                const bool quadratic=expression.text=="shapley_gaussian_quadratic";
                if(arguments.size()!=(quadratic?4u:2u))
                    fail("R2663",quadratic?"Use shapley_gaussian_quadratic(mean,covariance,linear,quadratic).":
                         "Use shapley_gaussian(real_coefficients, real_covariance).",span);
                const auto coordinates=vector(arguments[0]);
                const auto covariance=realArray(arguments[1]);
                const auto dimension=coordinates.size();
                if(covariance.rows!=covariance.columns||covariance.rows!=dimension)
                    fail("R2663","The Gaussian Shapley covariance must match the input dimension.",span);
                inference::bayes::GaussianShapleyResult result;
                if(quadratic) {
                    const auto linear=vector(arguments[2]);
                    const auto interaction=realArray(arguments[3]);
                    if(linear.size()!=dimension||interaction.rows!=dimension||interaction.columns!=dimension)
                        fail("R2663","The linear and quadratic coefficients must match the Gaussian input dimension.",span);
                    result=inference::bayes::gaussianShapleyQuadratic(coordinates,covariance.values,linear,
                        interaction.values,control);
                } else result=inference::bayes::gaussianShapley(coordinates,covariance.values,control);
                return makeRecord({{"effects",numericResult(result.effects,dimension,1,1,span)},
                    {"variance_contributions",numericResult(result.varianceContributions,dimension,1,1,span)},
                    {"response_variance",result.responseVariance},{"efficiency_residual",result.efficiencyResidual},
                    {"monotonicity_defect",result.monotonicityDefect},{"subsets",I(result.subsets)},
                    {"dimension",I(dimension)},{"native_operations",I(result.work)},
                    {"method",std::string(quadratic?"quadratic_gaussian_conditional_variance_shapley":
                        "linear_gaussian_conditional_variance_shapley")}},span);
            }
            if(expression.text=="bayes_gaussian_design") {
                const auto covariance=realArray(arguments.at(0));
                const auto* candidates=std::get_if<TupleValue>(&arguments.at(1));
                if(covariance.rows!=covariance.columns||!candidates||(*candidates)->values.empty()||
                   (*candidates)->values.size()>64)
                    fail("R2663","Use a square prior covariance and a tuple of up to 64 Gaussian designs.",span);
                struct Candidate {
                    NumericArray observation, noise;
                };
                std::vector<Candidate> stored;
                for(const auto& candidate:(*candidates)->values) {
                    const auto* fields=recordFields(candidate);
                    if(!fields||fields->size()!=2||!fields->contains("H")||!fields->contains("noise"))
                        fail("R2663","Each candidate is options(H=observation_matrix,noise=observation_covariance).",span);
                    auto observation=realArray(fields->at("H"));
                    auto noise=realArray(fields->at("noise"));
                    if(observation.columns!=covariance.rows||noise.rows!=observation.rows||noise.columns!=noise.rows)
                        fail("R2663","One Gaussian design has incompatible observation or covariance dimensions.",span);
                    stored.push_back({std::move(observation),std::move(noise)});
                }
                std::vector<inference::bayes::GaussianObservation> designs;
                for(const auto& entry:stored)designs.push_back({entry.observation.values,entry.noise.values,entry.observation.rows});
                const auto result=inference::bayes::gaussianDesign(covariance.values,covariance.rows,designs,control);
                return makeRecord({{"information_gain",numericResult(result.information,designs.size(),1,1,span)},
                    {"best_index",I(result.bestIndex)},{"native_operations",I(result.work)},
                    {"method",std::string("linear_gaussian_information_gain")}},span);
            }
            const auto priorMean=vector(arguments.at(0)), observations=vector(arguments.at(3));
            const auto prior=realArray(arguments.at(1)), design=realArray(arguments.at(2)), noise=realArray(arguments.at(4));
            if(prior.rows!=priorMean.size()||prior.columns!=prior.rows||design.columns!=prior.rows||
               design.rows!=observations.size()||noise.rows!=design.rows||noise.columns!=noise.rows)
                fail("R2663","Gaussian prior, observation and covariance dimensions do not agree.",span);
            NumericArray predict,predictNoise;
            if(arguments.size()==6) {
                const auto* fields=recordFields(arguments[5]);
                if(!fields||!fields->contains("prediction")||fields->size()>2||
                   (fields->size()==2&&!fields->contains("prediction_noise")))
                    fail("R2663","Use options(prediction=H_new[,prediction_noise=R_new]).",span);
                predict=realArray(fields->at("prediction"));
                if(predict.columns!=prior.rows)
                    fail("R2663","A Gaussian prediction row needs one column per parameter.",span);
                if(const auto entry=fields->find("prediction_noise");entry!=fields->end()) {
                    predictNoise=realArray(entry->second);
                    if(predictNoise.rows!=predict.rows||predictNoise.columns!=predict.rows)
                        fail("R2663","Gaussian prediction noise must be a square matrix matching the prediction rows.",span);
                }
            }
            const inference::bayes::GaussianRequest input{priorMean,prior.values,observations,
                {design.values,noise.values,design.rows},{predict.values,predictNoise.values,predict.rows},control};
            const auto result=inference::bayes::gaussianUpdate(input);
            const auto p=predict.rows?predict.rows:design.rows;
            return makeRecord({{"mean",numericResult(result.mean,prior.rows,1,1,span)},
                {"covariance",numericResult(result.covariance,prior.rows,prior.rows,1,span)},
                {"predictive_mean",numericResult(result.predictiveMean,p,1,1,span)},
                {"predictive_covariance",numericResult(result.predictiveCovariance,p,p,1,span)},
                {"log_evidence",result.logEvidence},{"information_gain",result.informationGain},
                {"whitened_data_residual",result.whitenedDataResidual},{"native_operations",I(result.work)},
                {"method",std::string("conjugate_linear_gaussian")}},span);
        } catch(const inference::bayes::Error& error) {
            using Kind=inference::bayes::ErrorKind;
            fail(error.kind==Kind::Resource?"R1005":error.kind==Kind::Cancelled?"R1006":"R2663",error.what(),span);
        }
    }