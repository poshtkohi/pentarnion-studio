#include "gaussian_bayes_helpers.inc"
#include "metropolis_bayes_helpers.inc"
#include "trajectory_design_helpers.inc"
    std::optional<Value> discreteBayesCall(const Expr& expression,const std::vector<Value>& arguments) {
        if(expression.text=="bayes_trajectory_design")return trajectoryDesignCall(expression,arguments);
        if(expression.text=="bayes_metropolis"||expression.text=="bayes_slice"||expression.text=="bayes_hmc"||
           expression.text=="bayes_hierarchical_hmc")return metropolisBayesCall(expression,arguments);
        if(expression.text=="bayes_linear_gaussian"||expression.text=="bayes_gaussian_design"||
           expression.text=="bayes_gaussian_hierarchical"||
           expression.text=="shapley_gaussian"||expression.text=="shapley_gaussian_quadratic"||
           expression.text=="bayes_gaussian_schedule")
            return gaussianBayesCall(expression,arguments);
        if(expression.text=="bayes_design"||expression.text=="bayes_adaptive_design") {
            const auto span=expression.span;
            requireOutsideIterationObserver(span);
            const bool adaptive=expression.text=="bayes_adaptive_design";
            const auto count=arguments.size();
            if((!adaptive&&count!=3)||(adaptive&&(count!=4&&count!=5)))
                fail("R2662",adaptive?
                    "Use bayes_adaptive_design(prior,likelihoods,outcomes,horizon[,options]).":
                    "Use bayes_design(prior,likelihoods,outcomes).",span);
            const auto prior=numericArray(arguments[0],span), likelihoods=numericArray(arguments[1],span);
            const auto outcomes=integer(arguments[2],span);
            if(prior.components!=1||prior.logical||prior.values.empty()||
               (prior.rows!=1&&prior.columns!=1)||likelihoods.components!=1||likelihoods.logical||
               likelihoods.rows!=prior.values.size()||outcomes<1||outcomes>32||
               likelihoods.columns%static_cast<std::size_t>(outcomes)!=0)
                fail("R2662","Use a real prior vector and one likelihood row per hypothesis, grouped by design.",span);
            inference::bayes::DesignRequest request;
            request.prior=prior.values;
            request.likelihoods=likelihoods.values;
            request.outcomes=static_cast<std::size_t>(outcomes);
            request.designs=likelihoods.columns/request.outcomes;
            request.maximumWork=std::min<std::uint64_t>(options_.maxNativeOperations,INT64_MAX);
            request.cancelled=[&]{return options_.cancellation&&options_.cancellation->load(std::memory_order_relaxed);};
            request.charge=[&](std::size_t units){chargeNumericWork(units,span);};
            try {
                if(adaptive) {
                    inference::bayes::AdaptiveDesignRequest policy;
                    policy.design=request;
                    const auto horizon=integer(arguments[3],span);
                    if(horizon<1||horizon>6)fail("R2662","Adaptive design horizon must be 1 to 6.",span);
                    policy.horizon=static_cast<std::size_t>(horizon);
                    const auto hostNodes=std::min<std::size_t>({16384,options_.maxMatrixElements/8,
                        options_.maxMatrixCoordinates/8});
                    if(hostNodes==0)fail("R1005","No matrix output storage is available for adaptive design.",span);
                    policy.maximumPolicyNodes=std::min(policy.maximumPolicyNodes,hostNodes);
                    if(count==5) {
                        const auto* settings=recordFields(arguments[4]);
                        if(!settings)fail("R2662","Adaptive design settings require an options record.",span);
                        for(const auto& [key,value]:*settings) {
                            const auto limit=integer(value,span);
                            if(key=="repeat"&&(limit==0||limit==1))policy.repeat=limit!=0;
                            else if(key=="max_policy_nodes"&&limit>=1&&static_cast<std::size_t>(limit)<=hostNodes)
                                policy.maximumPolicyNodes=static_cast<std::size_t>(limit);
                            else if(key=="max_native_operations"&&limit>=1&&static_cast<std::uint64_t>(limit)<=request.maximumWork)
                                policy.design.maximumWork=static_cast<std::uint64_t>(limit);
                            else fail("R2662","Invalid or unsupported adaptive design option: "+key,span);
                        }
                    }
                    const auto result=inference::bayes::adaptiveDesign(policy);
                    return makeRecord({
                        {"policy",numericResult(result.policy,result.nodeCount,8,1,span)},
                        {"root_information",numericResult(result.rootInformation,request.designs,1,1,span)},
                        {"information_gain",result.information},{"expected_entropy",result.expectedEntropy},
                        {"prior_entropy",result.priorEntropy},{"best_index",I(result.bestIndex)},
                        {"node_count",I(result.nodeCount)},{"native_operations",I(result.work)}
                    },span);
                }
                const auto result=inference::bayes::design(request);
                return makeRecord({
                    {"information_gain",numericResult(result.information,request.designs,1,1,span)},
                    {"expected_entropy",numericResult(result.expectedEntropy,request.designs,1,1,span)},
                    {"predictive",numericResult(result.predictive,request.designs,request.outcomes,1,span)},
                    {"prior_entropy",result.priorEntropy},{"best_index",I(result.bestIndex)},
                    {"native_operations",I(result.work)}
                },span);
            } catch(const inference::bayes::Error& error) {
                using Kind=inference::bayes::ErrorKind;
                fail(error.kind==Kind::Resource?"R1005":error.kind==Kind::Cancelled?"R1006":"R2662",error.what(),span);
            }
        }
        if(expression.text!="bayes_discrete")return {};
        const auto span=expression.span;
        requireOutsideIterationObserver(span);
        if(arguments.size()<2||arguments.size()>4)
            fail("R2662","Use bayes_discrete(prior, log_likelihood [,candidates] [,options]).",span);

        const auto a=numericArray(arguments[0],span), b=numericArray(arguments[1],span);
        const auto vector=[](const NumericArray& input) {
            return input.components==1&&!input.values.empty()&&(input.rows==1||input.columns==1);
        };
        if(!vector(a)||!vector(b)||a.logical||b.logical||a.values.size()!=b.values.size())
            fail("R2662","Prior weights and log-likelihoods must be matching real vectors.",span);
        const auto* options=arguments.size()>2?recordFields(arguments.back()):nullptr;
        if(arguments.size()==4&&!options)
            fail("R2662","Bayesian options require a record.",span);
        const auto n=a.values.size();
        NumericArray candidates, impossible;
        const bool withCandidates=arguments.size()>(options?3:2);
        if(withCandidates) {
            candidates=numericArray(arguments[2],span);
            if(candidates.components!=1||candidates.logical||candidates.rows!=n||!candidates.columns||candidates.columns>32)
                fail("R2662","Use one real candidate row per prior weight and up to 32 coordinate columns.",span);
        }

        const auto hostWork=std::min<std::uint64_t>(options_.maxNativeOperations,INT64_MAX);
        inference::bayes::Request request;
        request.prior=a.values;
        request.logLikelihood=b.values;
        request.candidates=candidates.values;
        request.candidateColumns=candidates.columns;
        request.maximumWork=hostWork;
        if(options)for(const auto& [name,value]:*options) {
            if(name=="impossible") {
                impossible=numericArray(value,span);
                if(!vector(impossible)||impossible.values.size()!=n)
                    fail("R2662","The impossible mask must have one zero or one per prior weight.",span);
                request.impossible=impossible.values;
            } else if(name=="max_native_operations") {
                const auto limit=integer(value,span);
                if(limit<1||std::uint64_t(limit)>hostWork)
                    fail("R2662","The requested Bayesian work limit exceeds the host allowance.",span);
                request.maximumWork=static_cast<std::uint64_t>(limit);
            } else fail("R2662","Unsupported Bayesian update option "+name+'.',span);
        }
        request.cancelled=[&] {return options_.cancellation&&options_.cancellation->load(std::memory_order_relaxed);};
        request.charge=[&](std::size_t units){chargeNumericWork(units,span);};
        try {
            const auto result=inference::bayes::update(request);
            const auto d=request.candidateColumns;
            return makeRecord({
                {"prior",numericResult(result.prior,n,1,1,span)},
                {"posterior",numericResult(result.posterior,n,1,1,span)},
                {"mean",numericResult(result.mean,d?1:0,d,1,span)},
                {"covariance",numericResult(result.covariance,d,d,1,span)},
                {"log_evidence",result.logEvidence},{"entropy",result.entropy},
                {"effective_count",result.effectiveCount},{"normalization_error",result.normalizationError},
                {"map_index",I(result.mapIndex)},{"candidate_count",I(n)},{"eligible_count",I(result.eligible)},
                {"rounded_zero_count",I(result.roundedZero)},{"native_operations",I(result.work)},
                {"status",std::string("completed")},{"method",std::string("finite_support_log_sum_exp")}
            },span);
        } catch(const inference::bayes::Error& error) {
            using Kind=inference::bayes::ErrorKind;
            fail(error.kind==Kind::Resource?"R1005":error.kind==Kind::Cancelled?"R1006":"R2662",error.what(),span);
        }
    }

