namespace certified_polynomial_delay {

Polynomial compose(Ring& target,const Polynomial& source,std::span<const Polynomial> images) {
    auto result=target.zero();
    for(const auto& [powers,coefficient]:source) {
        auto term=target.constant(coefficient);
        for(std::size_t i=0;i<images.size();++i)
            if(powers[i]!=0)term=target.multiply(term,target.power(images[i],powers[i]));
        target.addScaled(result,term,{},1);
    }
    return result;
}

enum SignRange : unsigned {negative=1,positive=2};

unsigned signsOnInterval(Ring& ring,const Polynomial& polynomial,
                         const Rational& lower,const Rational& upper) {
    using namespace certified_delay_events;
    if(polynomial.empty())return 0;
    if(polynomialDegree(polynomial)>0) {
        const auto decomposition=squareFree(ring,ring.monic(polynomial));
        const auto& factors=decomposition.at("entries");
        const auto& multiplicities=decomposition.at("multiplicities");
        for(std::size_t i=0;i<factors.size();++i) {
            if(multiplicities.at(i).get<unsigned>()%2==0)continue;
            const auto factor=ring.polynomial(factors.at(i));
            const auto sequence=sturmSequence(ring,factor);
            // These variations count (lower, upper]. Only a strict interior odd root
            // creates both signs in the open interval.
            const auto left=variations(ring,sequence,lower);
            const auto right=variations(ring,sequence,upper);
            if(left>right+static_cast<std::size_t>(atPoint(ring,factor,upper)==0))
                return negative|positive;
        }
    }
    return sideSign(ring,polynomial,lower,1)<0?negative:positive;
}

// A rational sample from each exact open sign cell proves which lag
// blocks use the same history branch at the same physical time.
std::map<unsigned,Rational> branchSamples(Ring& ring,const std::vector<Polynomial>& arguments,
                                          const Polynomial& time,const Rational& upper) {
    auto last=time;
    ring.addScaled(last,ring.constant(upper),{},-1);
    auto events=ring.multiply(time,last);
    for(const auto& argument:arguments) {
        const auto simple=ring.exactQuotient(argument,ring.gcd(argument,ring.derivative(argument,0)));
        const auto fresh=ring.exactQuotient(simple,ring.gcd(simple,events));
        events=ring.monic(ring.multiply(events,fresh));
        if(degree(events.rbegin()->first)>32)
            throw Error(7,"Joint delayed arguments and endpoints exceed degree 32.");
    }
    const auto roots=isolateReal(ring,events,8).at("root_intervals");
    std::map<unsigned,Rational> patterns;
    std::optional<Rational> previousUpper;
    for(const auto& root:roots) {
        const Rational left(root.at("left").get<std::string>()),right(root.at("right").get<std::string>());
        if(left<upper&&upper<right) {
            if(!previousUpper)throw Error(4,"There is no certified initial endpoint in the sign partition.");
        } else if(left<0&&0<right) {
            previousUpper=right;
            continue;
        } else if(!previousUpper)continue;
        if(*previousUpper>left)throw Error(4,"Joint delay sign boxes overlap.");
        const Rational sample=(*previousUpper+left)/2;
        if(!(sample>0&&sample<upper))throw Error(4,"Joint branch sample lies outside the time interval.");
        unsigned mask=0;
        for(std::size_t i=0;i<arguments.size();++i) {
            const auto sign=atPoint(ring,arguments[i],sample);
            if(sign==0)throw Error(4,"A joint branch sample equals a delayed-history junction.");
            if(sign>0)mask|=1u<<i;
        }
        patterns.try_emplace(mask,sample);
        previousUpper=right;
        if(left<upper&&upper<right)return patterns;
    }
    throw Error(4,"There is no certified final endpoint in the sign partition.");
}

Json verify(ScalarContext& context,const Json& request) {
    using namespace certified_delay_events;
    auto present=request.at("variables").get<std::vector<std::string>>();
    const auto delayed=request.at("delayed").get<std::vector<std::string>>();
    const auto neutral=request.contains("delayed_derivatives");
    const auto slopes=request.value("delayed_derivatives",std::vector<std::string>{});
    const auto clock=request.at("time").get<std::string>();
    const auto n=present.size();
    const auto& lagInput=request.at("lag");
    const auto lagCount=lagInput.is_array()?lagInput.size():std::size_t{1};
    const auto& rhs=request.at("entries");
    const auto& history=request.at("history");
    const auto& continuation=request.at("continuation");
    if(context.complex()||context.approximate()||!context.conditions().empty()||
       n<1||n>3||lagCount<1||lagCount>3||delayed.size()!=n*lagCount||
       (neutral&&slopes.size()!=delayed.size())||n+1+delayed.size()+slopes.size()>maxVariables||
       !rhs.is_array()||rhs.size()!=n||!history.is_array()||history.size()!=n||
       !continuation.is_array()||continuation.size()!=n)
        throw Error(1,"Use one to three states and lags, one delayed block per lag and matching history and continuation columns within eight symbols.");

    present.push_back(clock);
    auto all=present;
    all.insert(all.end(),delayed.begin(),delayed.end());
    all.insert(all.end(),slopes.begin(),slopes.end());
    Ring timeRing(context,{{"variables",{clock}}});
    Ring lagRing(context,{{"variables",present}});
    Ring fieldRing(context,{{"variables",all}});
    const auto historyLower=exactConstant(timeRing,request.at("history_lower"));
    const auto upper=exactConstant(timeRing,request.at("upper"));
    if(historyLower>=0||upper<=0)
        throw Error(1,"The history must start before zero and the final time must be positive.");
    const auto historical=timeRing.polynomials(history);
    const auto solution=timeRing.polynomials(continuation);
    const auto field=fieldRing.polynomials(rhs);
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"Delay witnesses require unconditional exact rational polynomials.");

    auto failure=[](const char* reason,const char* diagnostic) {
        auto report=status(reason,"unverified_polynomial_continuation");
        report["execution"]="partial";
        report["diagnostic"]=diagnostic;
        report["witness_verified"]=0;
        return report;
    };
    for(std::size_t i=0;i<n;++i)
        if(atPoint(timeRing,historical[i],0)!=atPoint(timeRing,solution[i],0))
            return failure("history_junction_mismatch","The history and continuation disagree at time zero.");


    std::vector<Polynomial> historySlopes,solutionSlopes;
    if(neutral)for(std::size_t i=0;i<n;++i) {
        historySlopes.push_back(timeRing.derivative(historical[i],0));
        solutionSlopes.push_back(timeRing.derivative(solution[i],0));
        if(atPoint(timeRing,historySlopes.back(),0)!=atPoint(timeRing,solutionSlopes.back(),0))
            return failure("history_derivative_junction_mismatch","The neutral witness must have matching physical derivatives at the history junction.");
    }
    const auto time=timeRing.polynomial(clock);
    auto stateImages=solution;
    stateImages.push_back(time);
    auto entries=Json::array();
    std::vector<Polynomial> arguments;
    for(std::size_t i=0;i<lagCount;++i) {
        const auto lag=lagRing.polynomial(lagInput.is_array()?lagInput[i]:lagInput);
        const auto along=compose(timeRing,lag,stateImages);
        if(polynomialDegree(along)>certified_delay_events::maxDegree)
            throw Error(7,"The lag along the polynomial witness exceeds degree 16.");
        if(!positiveLag(timeRing,along,0,upper))
            return failure("strict_lag_positivity_failed","A lag is zero or negative on the proposed trajectory.");
        auto argument=time;
        timeRing.addScaled(argument,along,{},-1);
        auto margin=argument;
        timeRing.addScaled(margin,timeRing.constant(historyLower),{},-1);
        if(signsOnInterval(timeRing,margin,0,upper)&negative)
            return failure("history_domain_failed","A delayed argument is earlier than the start of the available history.");
        entries.push_back(timeRing.source(along));
        arguments.push_back(std::move(argument));
    }
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"Delayed argument maps require unconditional exact rational polynomials.");

    const auto patterns=branchSamples(timeRing,arguments,time,upper);
    bool usedHistory=false,usedContinuation=false;
    auto evidence=Json::array();
    for(const auto& [mask,sample]:patterns) {
        auto images=stateImages;
        auto branches=Json::array();
        for(std::size_t j=0;j<lagCount;++j) {
            const bool recent=(mask&(1u<<j))!=0;
            usedHistory=usedHistory||!recent;
            usedContinuation=usedContinuation||recent;
            branches.push_back(recent?"continuation":"prescribed_history");
            for(const auto& component:recent?solution:historical)
                images.push_back(compose(timeRing,component,std::span(&arguments[j],1)));
        }
        if(neutral)for(std::size_t j=0;j<lagCount;++j)
            for(const auto& component:(mask&(1u<<j))?solutionSlopes:historySlopes)
                images.push_back(compose(timeRing,component,std::span(&arguments[j],1)));
        for(std::size_t i=0;i<n;++i)
            if(compose(timeRing,field[i],images)!=timeRing.derivative(solution[i],0)) {
                if(lagCount==1)return mask==0?
                    failure("prescribed_history_residual_failed","The differential identity fails on the prescribed-history branch."):
                    failure("continuation_residual_failed","The differential identity fails on the post-zero history branch.");
                auto rejected=failure("joint_branch_residual_failed","The differential identity fails on a reachable joint lag branch.");
                rejected["failed_branches"]=branches;
                rejected["failed_sample"]=sample.str();
                return rejected;
            }
        evidence.push_back({{"rational_time",sample.str()},{"branches",std::move(branches)}});
    }

    const Json eventRequest={{"entries",std::move(entries)},{"lower","0"},
        {"upper",upper.str()},{"sources",request.at("sources")},{"bits",request.value("bits",32u)}};
    auto report=compute(timeRing,eventRequest);
    report["verification"]="trajectory_identity_and_exact_sturm_counts_verified";
    report["coverage"]="complete_for_verified_polynomial_trajectory_and_sources";
    report["scope"]=neutral?"neutral polynomial trajectory with positive lags and matching initial derivatives":
                            "retarded polynomial trajectory with positive lags and a continuous initial junction";
    report["evidence"]="exact_initial_junction_delay_bounds_branch_identities_and_sturm_isolation";
    report["witness_verified"]=1;
    report["prescribed_history_used"]=usedHistory?1:0;
    report["continuation_used"]=usedContinuation?1:0;
    report["lag_count"]=lagCount;
    report["branch_pattern_count"]=evidence.size();
    report["neutral_witness"]=neutral?1:0;
    report["joint_branch_samples"]=std::move(evidence);
    return report;
}

} // namespace certified_polynomial_delay
