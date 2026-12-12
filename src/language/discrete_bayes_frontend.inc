    std::optional<Type> checkDiscreteBayesCall(const ExprPtr& value) {
        if(value->text=="bayes_trajectory_design") {
            const auto count=value->children.size();
            const auto numeric=[](Type type){return scalarType(type)||type==Type::RealMatrix||rangeType(type);};
            if(m_options.languageVersion!="0.2"||hasNamedArguments(value)||(count!=5&&count!=6)||
               value->children[0]->type!=Type::Function||value->children[1]->type!=Type::Function||
               !numeric(value->children[2]->type)||!numeric(value->children[3]->type)||
               value->children[4]->type!=Type::Tuple||(count==6&&value->children[5]->type!=Type::Record)) {
                add("E2663","Use bayes_trajectory_design(@transition,@observation,nominal,prior_covariance,candidates[,options]).",value->span);
                return Type::Invalid;
            }
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* key:{"information_gain","best_schedule","best_mean","best_sensitivity"})
                schema->fields.push_back({key,Type::RealMatrix,{}});
            for(const auto* key:{"best_index","native_operations"})
                schema->fields.push_back({key,Type::Integer,{}});
            schema->fields.push_back({"method",Type::String,{}});
            value->schema=std::move(schema);
            return Type::Record;
        }
        if(value->text=="bayes_metropolis"||value->text=="bayes_slice"||value->text=="bayes_hmc"||
           value->text=="bayes_hierarchical_hmc") {
            const auto count=value->children.size();
            const bool hierarchical=value->text=="bayes_hierarchical_hmc";
            const auto required=hierarchical?3u:2u;
            const auto numeric=[](Type type){return scalarType(type)||type==Type::RealMatrix||rangeType(type);};
            if(m_options.languageVersion!="0.2"||hasNamedArguments(value)||(count!=required&&count!=required+1)||
               (hierarchical?(!numeric(value->children[0]->type)||!numeric(value->children[1]->type)):
                    value->children[0]->type!=Type::Function)||
               value->children[required-1]->type!=Type::RealMatrix||
               (count==required+1&&value->children[required]->type!=Type::Record)) {
                add("E2664",hierarchical?"Use bayes_hierarchical_hmc(observations,groups,start_rows[,options]).":
                    "Use a native log density callback, starting rows and optional sampler settings.",value->span);
                return Type::Invalid;
            }
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* key:{"samples","log_density","chain","mean","covariance","quantiles",
                                 "acceptance","warmup_acceptance","proposal_multiplier","proposal_factor","rhat","bulk_ess","tail_ess",
                                 "diagnostics_available","ess_lag_limited","predictive_samples","predictive_mean",
                                 "predictive_covariance","initial_states","lower_bounds","upper_bounds","initial_widths",
                                 "hmc_step_size","hmc_divergences","hmc_warmup_divergences","hmc_mass"})
                schema->fields.push_back({key,Type::RealMatrix,{}});
            for(const auto* key:{"chains","draws_per_chain","warmup","thin","density_evaluations","support_rejections",
                                 "native_operations","prediction_dimension","seed","proposal_df","max_steps_out","max_shrinks",
                                 "diagnostics_lag","gradient_evaluations","group_count","noise_coefficients"})
                schema->fields.push_back({key,Type::Integer,{}});
            for(const auto* key:{"method","density_cache_key","predictive_cache_key"})
                schema->fields.push_back({key,Type::String,{}});
            value->schema=std::move(schema);
            return Type::Record;
        }
        if(value->text=="bayes_gaussian_hierarchical") {
            const auto count=value->children.size();
            const auto numeric=[](Type type){return scalarType(type)||type==Type::RealMatrix||rangeType(type);};
            if(m_options.languageVersion!="0.2"||hasNamedArguments(value)||(count!=4&&count!=5)||
               !numeric(value->children[0]->type)||!numeric(value->children[1]->type)||
               !numeric(value->children[2]->type)||value->children[3]->type!=Type::Tuple||
               (count==5&&value->children[4]->type!=Type::Record)) {
                add("E2663","Use bayes_gaussian_hierarchical(mean,shared_covariance,local_covariance,experiments[,options]).",value->span);
                return Type::Invalid;
            }
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* key:{"shared_mean","shared_covariance","local_means","joint_mean","joint_covariance",
                                 "predictive_mean","predictive_covariance","experiment_offsets"})
                schema->fields.push_back({key,Type::RealMatrix,{}});
            for(const auto* key:{"experiment_count","native_operations"})
                schema->fields.push_back({key,Type::Integer,{}});
            for(const auto* key:{"log_evidence","information_gain","whitened_data_residual"})
                schema->fields.push_back({key,Type::Real,{}});
            for(const auto* key:{"prediction_scope","method"})schema->fields.push_back({key,Type::String,{}});
            value->schema=std::move(schema);
            return Type::Record;
        }
        if(value->text=="bayes_gaussian_schedule") {
            const auto numeric=[](Type type){return scalarType(type)||type==Type::RealMatrix||rangeType(type);};
            if(m_options.languageVersion!="0.2"||hasNamedArguments(value)||value->children.size()!=4||
               !numeric(value->children[0]->type)||!numeric(value->children[1]->type)||
               !numeric(value->children[2]->type)||value->children[3]->type!=Type::Integer) {
                add("E2663","Use bayes_gaussian_schedule(prior_covariance,H,noise,observation_count).",value->span);
                return Type::Invalid;
            }
            auto schema=std::make_shared<ValueSchema>();
            schema->fields={{"best_indices",Type::RealMatrix,{}},{"information_gain",Type::Real,{}},
                {"runner_up_information",Type::Real,{}},{"has_runner_up",Type::Integer,{}},
                {"schedules_checked",Type::Integer,{}},{"native_operations",Type::Integer,{}},
                {"method",Type::String,{}}};
            value->schema=std::move(schema);
            return Type::Record;
        }
        if(value->text=="shapley_gaussian"||value->text=="shapley_gaussian_quadratic") {
            const bool quadratic=value->text=="shapley_gaussian_quadratic";
            const auto isRealData=[](const ExprPtr& argument) {
                const auto type=argument->type;
                return scalarType(type)||type==Type::RealMatrix||rangeType(type);
            };
            if(m_options.languageVersion!="0.2"||hasNamedArguments(value)||
               value->children.size()!=(quadratic?4u:2u)||!std::ranges::all_of(value->children,isRealData)) {
                add("E2663",quadratic?"Use shapley_gaussian_quadratic(mean,covariance,linear,quadratic).":
                    "Use shapley_gaussian(real_coefficients, real_covariance).",value->span);
                return Type::Invalid;
            }
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* key:{"effects","variance_contributions"})
                schema->fields.push_back({key,Type::RealMatrix,{}});
            for(const auto* key:{"response_variance","efficiency_residual","monotonicity_defect"})
                schema->fields.push_back({key,Type::Real,{}});
            for(const auto* key:{"dimension","subsets","native_operations"})
                schema->fields.push_back({key,Type::Integer,{}});
            schema->fields.push_back({"method",Type::String,{}});
            value->schema=std::move(schema);
            return Type::Record;
        }
        if(value->text=="bayes_linear_gaussian"||value->text=="bayes_gaussian_design") {
            const auto design=value->text=="bayes_gaussian_design";
            const auto count=value->children.size();
            bool valid=m_options.languageVersion=="0.2"&&!hasNamedArguments(value)&&
                (design?count==2:(count==5||count==6));
            if(valid) {
                const auto numeric=[&](std::size_t i){
                    const auto t=value->children[i]->type;
                    return scalarType(t)||t==Type::RealMatrix||rangeType(t);
                };
                if(design)valid=numeric(0)&&value->children[1]->type==Type::Tuple;
                else {
                    for(std::size_t i=0;i<5;++i)valid=valid&&numeric(i);
                    if(count==6)valid=valid&&value->children[5]->type==Type::Record;
                }
            }
            if(!valid) {
                add("E2663",design?"Use bayes_gaussian_design(prior_covariance,(options(H=...,noise=...),...)).":
                    "Use bayes_linear_gaussian(mean,covariance,H,observations,noise[,options]).",value->span);
                return Type::Invalid;
            }
            auto schema=std::make_shared<ValueSchema>();
            schema->fields.push_back({"method",Type::String,{}});
            schema->fields.push_back({"native_operations",Type::Integer,{}});
            if(design) {
                schema->fields.push_back({"information_gain",Type::RealMatrix,{}});
                schema->fields.push_back({"best_index",Type::Integer,{}});
            } else {
                for(const auto* key:{"mean","covariance","predictive_mean","predictive_covariance"})
                    schema->fields.push_back({key,Type::RealMatrix,{}});
                for(const auto* key:{"log_evidence","information_gain","whitened_data_residual"})
                    schema->fields.push_back({key,Type::Real,{}});
            }
            value->schema=std::move(schema);
            return Type::Record;
        }
        if(value->text=="bayes_adaptive_design") {
            const auto count=value->children.size();
            if(m_options.languageVersion!="0.2"||hasNamedArguments(value)||(count!=4&&count!=5)||
               (!scalarType(value->children[0]->type)&&value->children[0]->type!=Type::RealMatrix&&
                !rangeType(value->children[0]->type))||value->children[1]->type!=Type::RealMatrix||
               value->children[2]->type!=Type::Integer||value->children[3]->type!=Type::Integer||
               (count==5&&value->children[4]->type!=Type::Record)) {
                add("E2662","Use bayes_adaptive_design(prior,likelihoods,outcomes,horizon[,options]).",value->span);
                return Type::Invalid;
            }
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* field:{"policy","root_information"})
                schema->fields.push_back({field,Type::RealMatrix,{}});
            for(const auto* field:{"information_gain","expected_entropy","prior_entropy"})
                schema->fields.push_back({field,Type::Real,{}});
            for(const auto* field:{"best_index","node_count","native_operations"})
                schema->fields.push_back({field,Type::Integer,{}});
            value->schema=std::move(schema);
            return Type::Record;
        }
        if(value->text=="bayes_design") {
            if(m_options.languageVersion!="0.2"||hasNamedArguments(value)||value->children.size()!=3||
               (!scalarType(value->children[0]->type)&&value->children[0]->type!=Type::RealMatrix&&
                !rangeType(value->children[0]->type))||value->children[1]->type!=Type::RealMatrix||
               value->children[2]->type!=Type::Integer) {
                add("E2662","Use bayes_design(prior,likelihoods,outcomes) with real data and an integer outcome count.",value->span);
                return Type::Invalid;
            }
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* field:{"information_gain","expected_entropy","predictive"})
                schema->fields.push_back({field,Type::RealMatrix,{}});
            schema->fields.push_back({"prior_entropy",Type::Real,{}});
            for(const auto* field:{"best_index","native_operations"})
                schema->fields.push_back({field,Type::Integer,{}});
            value->schema=std::move(schema);
            return Type::Record;
        }
        if(value->text!="bayes_discrete")return {};
        const auto invalid=[&](const char* message){add("E2662",message,value->span);return Type::Invalid;};
        const auto count=value->children.size();
        if(m_options.languageVersion!="0.2"||hasNamedArguments(value)||count<2||count>4)
            return invalid("Use bayes_discrete(prior, log_likelihood [,candidates] [,options]) in language 0.2.");
        for(std::size_t i=0;i<2;++i) {
            const auto type=value->children[i]->type;
            if(!scalarType(type)&&type!=Type::RealMatrix&&!rangeType(type))
                return invalid("Prior weights and log-likelihoods require real vectors.");
        }
        if(count>=3) {
            const auto type=value->children[2]->type;
            if((type!=Type::RealMatrix&&(count!=3||type!=Type::Record))||
               (count==4&&value->children[3]->type!=Type::Record))
                return invalid("Candidate values require a real matrix and settings require an options record.");
        }
        auto schema=std::make_shared<ValueSchema>();
        for(const auto* field:{"prior","posterior","mean","covariance"})schema->fields.push_back({field,Type::RealMatrix,{}});
        for(const auto* field:{"log_evidence","entropy","effective_count","normalization_error"})
            schema->fields.push_back({field,Type::Real,{}});
        for(const auto* field:{"map_index","candidate_count","eligible_count","rounded_zero_count","native_operations"})
            schema->fields.push_back({field,Type::Integer,{}});
        for(const auto* field:{"method","status"})schema->fields.push_back({field,Type::String,{}});
        value->schema=std::move(schema);
        return Type::Record;
    }

