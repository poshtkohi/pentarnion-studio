namespace certified_history_delay {

struct EventCandidate {
    std::string lower,upper;
    int first=0,last=0,orientation=0,outcome=0;
};

int classify(int first,int last,int orientation) {
    if(!orientation)return 0;
    if(first&&first==last)return 2;
    return first==-orientation&&last==orientation?orientation:0;
}

Json certify(ScalarContext& context,const Json& request) {
    auto variables=request.at("variables").get<std::vector<std::string>>();
    const auto delayed=request.at("delayed").get<std::vector<std::string>>();
    const auto clock=request.at("time").get<std::string>();
    const auto& rhs=request.at("entries");
    const auto& history=request.at("history");
    const auto& sourceEntries=request.at("sources");
    const auto n=variables.size();
    const auto bits=static_cast<slong>(request.value("bits",128));
    const auto propagate=request.value("propagate",0);
    const auto& lagInput=request.at("lag");
    const auto lagCount=lagInput.is_array()?lagInput.size():std::size_t{1};
    const auto pieces=request.value("pieces",32u);
    const auto depthLimit=request.value("max_depth",10u);
    const auto stepLimit=request.value("max_steps",std::size_t{512});
    if(context.complex()||context.approximate()||!context.conditions().empty()||
       n<1||n>3||lagCount<1||lagCount>(propagate?3u:1u)||delayed.size()!=n*lagCount||rhs.size()!=n||history.size()!=n||
       !rhs.is_array()||!history.is_array()||!sourceEntries.is_array()||sourceEntries.empty()||
       sourceEntries.size()>8||bits<64||bits>512||pieces<1||pieces>128||depthLimit>16||stepLimit<1||stepLimit>2048||
       (propagate!=0&&propagate!=1))
        throw Error(1,"Use up to three states, up to eight sources and bounded interval settings. Supply one lag in history-only mode or up to three with propagate=1, each with a full vector of delayed symbols.");
    variables.push_back(clock);
    auto distinct=variables;
    distinct.insert(distinct.end(),delayed.begin(),delayed.end());
    std::sort(distinct.begin(),distinct.end());
    if(std::adjacent_find(distinct.begin(),distinct.end())!=distinct.end())
        throw Error(1,"Time, present and delayed state symbols must be independent.");

    Rational lower,upper;
    readRational(context,request.at("history_lower"),lower.value);
    readRational(context,request.at("upper"),upper.value);
    if(fmpq_sgn(lower.value)>=0||fmpq_sgn(upper.value)<=0)
        throw Error(1,"History must begin before zero and the final time must be positive.");
    std::vector<Rational> sources;
    for(const auto& entry:sourceEntries) {
        Rational source;
        readRational(context,entry,source.value);
        if(fmpq_cmp(source.value,lower.value)<0||
           (propagate?fmpq_cmp(source.value,upper.value)>=0:fmpq_sgn(source.value)>0)||
           std::any_of(sources.begin(),sources.end(),[&](const auto& x){return fmpq_equal(x.value,source.value);}))
            throw Error(1,propagate?"Source times must be distinct rational times in [history_lower,upper).":
                "Source times must be distinct rational times in the prescribed history interval.");
        sources.push_back(std::move(source));
    }

    std::size_t remaining=4096;
    const auto parse=[&](const Json& entry) {
        if(!entry.is_string())throw Error(1,"Validated history input requires canonical exact real source.");
        return context.parse(entry.get_ref<const std::string&>());
    };
    const auto interval=[&](const Expr& expression,const std::vector<std::string>& names) {
        return IntervalExpression(expressionGraph(context,expression),names,bits,remaining);
    };
    const auto t=context.variable(clock);
    std::vector<Expr> lags,delayedTimes;
    std::vector<IntervalExpression> delayedArguments;
    for(std::size_t i=0;i<lagCount;++i) {
        lags.push_back(parse(lagInput.is_array()?lagInput.at(i):lagInput));
        delayedTimes.push_back(context.sub(t,lags.back()));
        delayedArguments.push_back(interval(delayedTimes.back(),variables));
    }
    const auto& delayedTime=delayedTimes.front();
    std::optional<IntervalExpression> delayMap;
    std::optional<propagated_delay_flow::Field> retarded;
    std::optional<nonlinear_flow::Field> prescribed;
    std::optional<IntervalExpression> derivative;
    Balls start(n),atZero(1);
    if(propagate) {
        retarded.emplace(context,rhs,history,lags,delayedTimes,variables,delayed,lower,bits);
        if(!retarded->initial(start))throw Error(1,"The history value at zero is not defined.");
    } else {
        delayMap.emplace(interval(lags.front(),variables));
        Substitutions substitutions;
        for(std::size_t i=0;i<n;++i) {
            const auto formula=parse(history.at(i));
            const auto historical=interval(formula,{clock});
            if(!historical.evaluate(context,atZero,start[i].value,bits))
                throw Error(1,"The history value at zero is not defined.");
            substitutions.emplace(delayed[i],context.substitute(formula,{{clock,delayedTime}}));
        }
        auto fieldEntries=Json::array();
        auto delayedDerivative=context.diff(delayedTime,clock);
        for(std::size_t i=0;i<n;++i) {
            const auto expression=context.substitute(parse(rhs.at(i)),substitutions);
            fieldEntries.push_back(context.source(expression));
            delayedDerivative=context.add(delayedDerivative,context.mul(context.diff(delayedTime,variables[i]),expression));
        }
        if(!context.conditions().empty()||context.approximate())
            throw Error(1,"This history-phase solver requires unconditional exact real polynomials.");
        derivative.emplace(interval(delayedDerivative,variables));
        prescribed.emplace(context,fieldEntries,variables,true,bits);
    }

    const auto point=[&](const Balls& state,arb_srcptr time) {
        Balls input(n+1);
        for(std::size_t i=0;i<n;++i)arb_set(input[i].value,state[i].value);
        arb_set(input.back().value,time);
        return input;
    };
    Ball historyLower;
    arb_set_fmpq(historyLower.value,lower.value,bits);
    Balls sourceBounds(sources.size());
    for(std::size_t i=0;i<sources.size();++i)arb_set_fmpq(sourceBounds[i].value,sources[i].value,bits);
    const auto sign=[](arb_srcptr a,arb_srcptr b) {return arb_gt(a,b)?1:arb_lt(a,b)?-1:0;};
    std::size_t attempted=0,accepted=0,excluded=0,postZero=0;
    std::string coveredThrough="0";
    std::string termination="completed";
    auto events=Json::array(),unresolved=Json::array(),entries=Json::array();
    const auto trackCount=lagCount*sources.size();
    std::vector<std::vector<EventCandidate>> candidates(retarded?trackCount:0);
    const auto report=[&](const EventCandidate& candidate,std::size_t trackIndex) {
        if(candidate.outcome==2){++excluded;return;}
        const auto source=nonlinear_flow::rationalSource(sources[trackIndex%sources.size()]);
        Json evidence={{"lower",candidate.lower},{"upper",candidate.upper},{"source",source}};
        if(lagCount>1)evidence["lag"]=trackIndex/sources.size()+1;
        if(!candidate.outcome) {
            evidence["reason"]="unique_crossing_or_exclusion_unproved";
            unresolved.push_back(std::move(evidence));
            return;
        }
        evidence["direction"]=candidate.outcome;
        events.push_back(std::move(evidence));
    };
    const auto scan=[&](auto&& self,Balls& state,const Rational& begin,const Rational& end,unsigned depth)->bool {
        if(attempted==stepLimit) {
            termination="step_budget_exhausted";
            return false;
        }
        ++attempted;
        context.tick();
        Rational step;
        fmpq_sub(step.value,end.value,begin.value);
        Balls endpoint(n),tube(n),velocity(retarded?n:0),directions(lagCount);
        Endpoint contraction;
        Ball fromTime,toTime,timeRange,lagRange,argumentRange,startArgument,endArgument;
        bool usesPostZero=false;
        const auto failure=retarded?
            retarded->step(state,begin,end,endpoint,tube,velocity,directions,usesPostZero):
            prescribed->step(state,begin,step,endpoint,tube,contraction.value);
        arb_set_fmpq(fromTime.value,begin.value,bits);
        arb_set_fmpq(toTime.value,end.value,bits);
        arb_union(timeRange.value,fromTime.value,toTime.value,bits);
        bool valid=failure==nonlinear_flow::StepFailure::none;
        std::vector<EventCandidate> outcomes(trackCount);
        if(valid) {
            const auto swept=point(tube,timeRange.value),first=point(state,fromTime.value),last=point(endpoint,toTime.value);
            for(std::size_t k=0;k<lagCount&&valid;++k) {
                const auto& argument=delayedArguments[k];
                valid=argument.evaluate(context,swept,argumentRange.value,bits)&&
                    argument.evaluate(context,first,startArgument.value,bits)&&
                    argument.evaluate(context,last,endArgument.value,bits);
                if(!retarded)
                    valid=valid&&delayMap->evaluate(context,swept,lagRange.value,bits)&&arb_is_positive(lagRange.value)&&
                        arb_ge(argumentRange.value,historyLower.value)&&arb_is_nonpositive(argumentRange.value);
                const auto slope=directions[k].value;
                const bool evaluated=valid&&(retarded||derivative->evaluate(context,swept,slope,bits));
                const int orientation=evaluated&&arb_is_positive(slope)?1:evaluated&&arb_is_negative(slope)?-1:0;
                if(valid)for(std::size_t i=0;i<sources.size();++i) {
                    const auto source=sourceBounds[i].value;
                    auto& outcome=outcomes[k*sources.size()+i];
                    outcome.first=sign(startArgument.value,source);
                    outcome.last=sign(endArgument.value,source);
                    outcome.orientation=orientation;
                    outcome.outcome=sign(argumentRange.value,source)?2:classify(outcome.first,outcome.last,orientation);
                }
            }
        }
        const bool refineEvents=std::any_of(outcomes.begin(),outcomes.end(),
            [&](const auto& value){return value.outcome==0&&(!retarded||!value.orientation);});
        const bool split=depth<depthLimit&&attempted+2<=stepLimit&&(!valid||refineEvents);
        if(split) {
            Rational center;
            fmpq_add(center.value,begin.value,end.value);
            fmpq_div_2exp(center.value,center.value,1);
            return self(self,state,begin,center,depth+1)&&self(self,state,center,end,depth+1);
        }
        if(!valid) {
            termination=failure==nonlinear_flow::StepFailure::none?
                "delayed_argument_domain_unproved":nonlinear_flow::label(failure);
            return false;
        }
        const auto left=nonlinear_flow::rationalSource(begin),right=nonlinear_flow::rationalSource(end);
        for(std::size_t i=0;i<trackCount;++i) {
            auto& candidate=outcomes[i];
            candidate.lower=left;
            candidate.upper=right;
            if(retarded)candidates[i].push_back(std::move(candidate));
            else report(candidate,i);
        }
        if(retarded) {
            retarded->accept(begin,end,state,endpoint,std::move(tube),std::move(velocity));
            if(usesPostZero)++postZero;
        }
        ++accepted;
        coveredThrough=right;
        state.swap(endpoint);
        return true;
    };
    // A starting mesh limits accumulated endpoint uncertainty even when
    // a coarse slab can exclude every source without further subdivision.
    Rational from,to,fraction;
    bool integrated=true;
    for(unsigned panel=1;panel<=pieces;++panel) {
        fmpq_set_ui(fraction.value,panel,pieces);
        fmpq_mul(to.value,upper.value,fraction.value);
        if(!scan(scan,start,from,to,0)) {
            integrated=false;
            break;
        }
        fmpq_set(from.value,to.value);
    }
    if(retarded)for(std::size_t i=0;i<trackCount;++i) {
        // A crossing on an interior mesh boundary can have ambiguous endpoint
        // signs in both adjacent slabs. The same strict derivative sign over
        // their union and strict signs at its outer edges are sufficient.
        auto& track=candidates[i];
        for(std::size_t j=0;j<track.size();) {
            auto candidate=std::move(track[j++]);
            if(!candidate.outcome&&candidate.orientation) {
                while(j<track.size()&&!track[j].outcome&&track[j].orientation==candidate.orientation) {
                    candidate.upper=std::move(track[j].upper);
                    candidate.last=track[j++].last;
                }
                candidate.outcome=classify(candidate.first,candidate.last,candidate.orientation);
            }
            report(candidate,i);
        }
    }
    for(const auto& event:events) {
        entries.push_back(event.at("lower"));
        entries.push_back(event.at("upper"));
        entries.push_back(event.at("source"));
        entries.push_back(std::to_string(event.at("direction").get<int>()));
        if(lagCount>1)entries.push_back(std::to_string(event.at("lag").get<unsigned>()));
    }
    const bool complete=integrated&&unresolved.empty();
    const auto scope=retarded?"certified_propagated_state_dependent_delay_events":
                              "certified_history_phase_state_dependent_delay_events";
    auto out=base(scope,complete?(retarded?"complete_for_verified_interval_and_sources":
                                           "complete_for_supplied_history_phase"):"partial");
    out["execution"]=integrated?"completed":"partial";
    out["verification"]=complete?"interval_certified":"partial";
    out["trajectory_complete"]=integrated?1:0;
    out["coverage_complete"]=complete?1:0;
    out["event_count"]=events.size();
    out["unresolved_count"]=unresolved.size();
    out["excluded_slab_source_pairs"]=excluded;
    out["steps_attempted"]=attempted;
    out["entries"]=std::move(entries);
    out["rows"]=events.size();
    out["columns"]=lagCount>1?5:4;
    out["lag_count"]=lagCount;
    out["post_zero_slabs"]=postZero;
    out["evidence"]=retarded?"interval_method_of_steps_with_verified_past_and_strict_crossings":
                             "history_substitution_picard_enclosure_and_strict_crossing";
    out["proof_report"]=Json{{"events",std::move(events)},{"unresolved",std::move(unresolved)},
        {"remaining_interval_unproved",!integrated},{"covered_through",coveredThrough},{"accepted_slabs",accepted},
        {"history_lower",request.at("history_lower")},{"upper_requested",request.at("upper")},
        {"post_zero_slabs",postZero},{"termination",std::move(termination)},{"last_state_bounds",bounds(start,bits)}}.dump();
    out["text"]=std::to_string(out["event_count"].get<std::size_t>())+" transverse delay crossings certified.";
    return out;
}

} // namespace certified_history_delay