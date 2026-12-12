    std::optional<Value> geometricItoCall(const Expr& expression,const std::vector<Value>& arguments) {
        if(expression.text!="sdesolve_geometric")return {};
        const auto span=expression.span;
        requireOutsideIterationObserver(span);
        if(arguments.size()!=4)fail("R2664","Use sdesolve_geometric(rate,volatility,initial,options(...)).",span);
        const auto* settings=recordFields(arguments[3]);
        if(!settings||settings->size()!=4||!settings->contains("duration")||
           !settings->contains("steps")||!settings->contains("paths")||!settings->contains("seed"))
            fail("R2664","Geometric Itô simulation requires duration, steps, paths and seed.",span);
        const auto steps=integer(settings->at("steps"),span);
        const auto paths=integer(settings->at("paths"),span);
        const auto seed=integer(settings->at("seed"),span);
        if(steps<1||steps>250000||paths<1||paths>100000||seed<0)
            fail("R2664","Use 1..250000 steps, 1..100000 paths and a nonnegative integer seed.",span);
        const auto pathCount=static_cast<std::size_t>(paths);
        const auto timeCount=static_cast<std::size_t>(steps)+1;
        if(timeCount>std::min(options_.maxMatrixElements,options_.maxMatrixCoordinates)/pathCount)
            fail("R1902","Geometric Itô paths exceed the array allocation limit.",span);

        ode::ito::GeometricRequest request;
        request.rate=real(arguments[0],span);
        request.volatility=real(arguments[1],span);
        request.initial=real(arguments[2],span);
        request.duration=real(settings->at("duration"),span);
        request.steps=timeCount-1;
        request.paths=pathCount;
        request.seed=static_cast<uint64_t>(seed);
        request.maximumUpdates=static_cast<std::size_t>(std::min<uint64_t>(10'000'000,options_.maxNativeOperations));
        request.cancelled=[&] {return options_.cancellation&&options_.cancellation->load(std::memory_order_relaxed);};
        request.charge=[&](std::size_t amount){chargeNumericWork(amount,span);};
        try {
            const auto answer=ode::ito::solveGeometric(request);
            return makeRecord({
                {"t",numericResult(answer.times,timeCount,1,1,span)},
                {"values",numericResult(answer.values,timeCount,pathCount,1,span)},
                {"terminal",numericResult(answer.terminal,pathCount,1,1,span)},
                {"brownian_terminal",numericResult(answer.brownianTerminal,pathCount,1,1,span)},
                {"steps",steps},{"paths",paths},{"seed",seed},{"duration",request.duration},
                {"time_updates",I(answer.updates)},{"sample_variance_available",I(pathCount>1)},
                {"sample_mean",answer.mean},{"sample_variance",answer.sampleVariance},
                {"analytical_mean",answer.exactMean},{"analytical_variance",answer.exactVariance},
                {"method",std::string("exact_geometric_ito_transitions")},{"status",std::string("completed")}
            },span);
        } catch(const ode::ito::Error& error) {
            using Kind=ode::ito::ErrorKind;
            fail(error.kind==Kind::Resource?"R1005":error.kind==Kind::Cancelled?"R1006":
                 error.kind==Kind::Arithmetic?"R2665":"R2664",error.what(),span);
        }
    }
