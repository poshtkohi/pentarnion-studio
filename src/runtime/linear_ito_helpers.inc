    std::optional<Value> linearItoCall(const Expr& expression,const std::vector<Value>& arguments) {
        if(expression.text!="sdesolve_linear")return {};
        const auto span=expression.span;
        requireOutsideIterationObserver(span);
        if(arguments.size()!=5)
            fail("R2664","Use sdesolve_linear(rate,offset,diffusion,initial,options(...)).",span);
        const auto* settings=recordFields(arguments[4]);
        if(!settings||settings->size()!=4||!settings->contains("duration")||
           !settings->contains("steps")||!settings->contains("paths")||!settings->contains("seed"))
            fail("R2664","Linear Itô simulation requires duration, steps, paths and seed.",span);
        const auto steps=integer(settings->at("steps"),span);
        const auto paths=integer(settings->at("paths"),span);
        const auto seed=integer(settings->at("seed"),span);
        if(steps<2||steps>250000||steps%2!=0||paths<1||paths>100000||seed<0)
            fail("R2664","Use even steps in 2..250000, paths in 1..100000 and a nonnegative integer seed.",span);
        const auto pathCount=static_cast<std::size_t>(paths);
        if(pathCount>options_.maxMatrixElements||pathCount>options_.maxMatrixCoordinates/2)
            fail("R1902","Linear Itô terminal samples exceed the array allocation limit.",span);

        ode::ito::LinearRequest request;
        request.rate=real(arguments[0],span);
        request.offset=real(arguments[1],span);
        request.diffusion=real(arguments[2],span);
        request.initial=real(arguments[3],span);
        request.duration=real(settings->at("duration"),span);
        request.steps=static_cast<std::size_t>(steps);
        request.paths=pathCount;
        request.seed=static_cast<std::uint64_t>(seed);
        request.maximumUpdates=static_cast<std::size_t>(std::min<uint64_t>(10'000'000,options_.maxNativeOperations));
        request.cancelled=[&] {return options_.cancellation&&options_.cancellation->load(std::memory_order_relaxed);};
        request.charge=[&](std::size_t amount){chargeNumericWork(amount,span);};
        try {
            const auto answer=ode::ito::solve(request);
            return makeRecord({
                {"terminal",numericResult(answer.terminal,pathCount,1,1,span)},
                {"coarse_terminal",numericResult(answer.coarseTerminal,pathCount,1,1,span)},
                {"seed",seed},{"paths",paths},{"steps",steps},{"time_updates",I(answer.updates)},
                {"sample_variance_available",I(pathCount>1)},
                {"duration",request.duration},{"step_size",answer.step},
                {"sample_mean",answer.mean},{"sample_variance",answer.sampleVariance},
                {"analytical_mean",answer.exactMean},{"analytical_variance",answer.exactVariance},
                {"euler_population_mean",answer.eulerMean},{"euler_population_variance",answer.eulerVariance},
                {"coarse_fine_rms",answer.coarseFineRms},
                {"fine_amplification",answer.fineAmplification},{"coarse_amplification",answer.coarseAmplification},
                {"method",std::string("coupled_euler_maruyama")},{"status",std::string("completed")}
            },span);
        } catch(const ode::ito::Error& error) {
            using Kind=ode::ito::ErrorKind;
            fail(error.kind==Kind::Resource?"R1005":error.kind==Kind::Cancelled?"R1006":
                 error.kind==Kind::Arithmetic?"R2665":"R2664",error.what(),span);
        }
    }

