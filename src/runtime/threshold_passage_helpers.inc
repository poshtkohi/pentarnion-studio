    std::optional<Value> sampledPassageCall(const Expr& expression,const std::vector<Value>& arguments) {
        if(expression.text!="sde_passage")return {};
        const auto span=expression.span;
        requireOutsideIterationObserver(span);
        if(arguments.size()!=3&&arguments.size()!=4)
            fail("R2666","Use sde_passage(time,paths,threshold[,options(direction=...,confidence=...)]).",span);
        const auto time=numericVector(arguments[0],span,false);
        const auto paths=numericArray(arguments[1],span);
        if(paths.components!=1||paths.rows!=time.size()||paths.columns==0)
            fail("R2666","Use a real path matrix with one row per sample time and one column per path.",span);
        inference::ThresholdPassageRequest request;
        request.time=time;
        request.paths=paths.values;
        request.pathCount=paths.columns;
        request.level=real(arguments[2],span);
        std::string direction="above";
        if(arguments.size()==4){
            const auto* settings=recordFields(arguments[3]);
            if(!settings)fail("R2666","Threshold-passage settings must be an options record.",span);
            for(const auto& [key,entry]:*settings){
                if(key=="confidence")request.confidence=real(entry,span);
                else if(key=="direction"){
                    const auto* text=std::get_if<std::string>(&entry);
                    if(!text||(*text!="above"&&*text!="below"))
                        fail("R2666","The sampled threshold direction is above or below.",span);
                    direction=*text;
                    if(direction=="below")request.direction=inference::PassageDirection::Below;
                } else fail("R2666","Unknown threshold-passage option: "+key,span);
            }
        }
        request.maximumSamples=static_cast<std::size_t>(std::min<std::uint64_t>(8'000'000,options_.maxNativeOperations));
        request.poll=[&]{tick(span);};
        try {
            chargeNumericWork(paths.values.size(),span);
            const auto result=inference::sampledThresholdPassage(request);
            std::vector<double> indices,hit;
            indices.reserve(paths.columns);
            hit.reserve(paths.columns);
            for(const auto index:result.firstHitIndex){
                indices.push_back(static_cast<double>(index));
                hit.push_back(index?1:0);
            }
            return makeRecord({
                {"first_hit_index",numericResult(indices,paths.columns,1,1,span)},
                {"event_or_censor_time",numericResult(result.eventOrCensorTime,paths.columns,1,1,span)},
                {"hit",numericResult(hit,paths.columns,1,1,span,false,true)},
                {"event_count",I(result.events)},{"censored_count",I(paths.columns-result.events)},
                {"path_count",I(paths.columns)},{"sample_count",I(time.size())},
                {"probability",result.probability},{"probability_lower",result.lower},{"probability_upper",result.upper},
                {"confidence",request.confidence},{"threshold",request.level},{"direction",std::move(direction)},
                {"initial_time",time.front()},{"observation_time",time.back()},
                {"interval_method",std::string("wilson_binomial")},
                {"event_contract",std::string("sampled_inclusive_threshold; final_sample_right_censors_unhit_paths")},
                {"independence_assumption",std::string("independent_identically_distributed_path_columns")},
                {"discretization",std::string("common_time_grid_only; no_interpolation_or_between_samples_events")}
            },span);
        }catch(const std::length_error& error){fail("R1005",error.what(),span);}
        catch(const std::invalid_argument& error){fail("R2666",error.what(),span);}
    }
