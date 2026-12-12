    Value refinementRows(const std::vector<Value>& arguments,SourceSpan span) {
        const auto* fields=discoveryFields(arguments,4,
            {"samples","explore","ids","seed","round","minimum_distance","include_unresolved"},span);
        const auto points=numericArray(arguments[0],span);
        if(points.components!=1||!points.rows||!points.columns)
            fail("R2050","Adaptive refinement requires a complete, nonempty real candidate matrix.",span);
        const auto classes=numericVector(arguments[1],span,false);
        const auto lower=numericVector(arguments[2],span,false),upper=numericVector(arguments[3],span,false);
        if(classes.size()!=points.rows||lower.size()!=points.columns||upper.size()!=points.columns)
            fail("R2050","Provide one class per candidate row and one bound pair per column.",span);
        std::vector<double> ids;
        if(const auto* supplied=chaosOption(fields,"ids")) {
            ids=numericVector(*supplied,span,false);
            if(ids.size()!=points.rows)fail("R2050","Provide exactly one stable candidate ID per input row.",span);
        }
        discovery::AdaptiveSearchSettings settings;
        settings.samples=static_cast<std::size_t>(chaosInteger(fields,"samples",16,1,512,span));
        settings.exploration=static_cast<std::size_t>(chaosInteger(fields,"explore",0,0,512,span));
        settings.seed=static_cast<std::uint64_t>(chaosInteger(fields,"seed",0,0,4294967295LL,span));
        settings.round=static_cast<std::uint64_t>(chaosInteger(fields,"round",0,0,4294967295LL,span));
        settings.includeUnresolved=chaosInteger(fields,"include_unresolved",1,0,1,span)!=0;
        settings.minimumDistance=chaosNumber(fields,"minimum_distance",0,span);
        settings.maximumElements=options_.maxMatrixElements;
        try {
            const auto result=discovery::adaptiveParameterRows(points.values,classes,lower,upper,ids,settings,
                [&](std::size_t amount){if(amount)chargeNumericWork(amount,span);});
            const auto count=result.candidateIds.size();
            const auto matrix=[&](const std::vector<double>& values,std::size_t columns) {
                return values.empty()?numericResult({},0,0,1,span):numericResult(values,count,columns,1,span);
            };
            return makeRecord({{"format",std::string("PentarnionAdaptiveParameterRows")},
                {"method",std::string("normalized_nearest_unlike_v1")},{"version",I(1)},
                {"count",I(count)},{"source_count",I(points.rows)},{"seed",I(settings.seed)},{"round",I(settings.round)},
                {"exploration_requested",I(settings.exploration)},{"include_unresolved",I(settings.includeUnresolved)},
                {"minimum_distance",settings.minimumDistance},
                {"lower",numericResult(lower,1,lower.size(),1,span)},{"upper",numericResult(upper,1,upper.size(),1,span)},
                {"parameter_rows",matrix(result.rows,points.columns)},{"candidate_ids",matrix(result.candidateIds,1)},
                {"parent_ids",matrix(result.parentIds,2)},{"distances",matrix(result.distances,1)},
                {"proposal_codes",matrix(result.proposalCodes,1)}},span);
        } catch(const std::invalid_argument& error) {
            fail("R2050",error.what(),span);
        }
    }
