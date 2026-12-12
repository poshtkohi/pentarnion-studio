    std::optional<Value> linearDelayCall(const Expr& expression,const std::vector<Value>& arguments) {
        const bool neutral=expression.text=="ddesolve_neutral";
        if(expression.text!="ddesolve_linear"&&!neutral)return {};
        const auto span=expression.span;
        requireOutsideIterationObserver(span);
        if(arguments.size()!=(neutral?6u:4u))
            fail("R2660",neutral?"Use ddesolve_neutral(A,B,C,history,history_derivatives,options(...)).":
                "Use ddesolve_linear(A,B,history,options(...)).",span);
        const auto* options=recordFields(arguments.back());
        if(!options||!options->contains("delay")||!options->contains("steps"))
            fail("R2660","The fixed-grid delay solve needs delay and steps options.",span);
        for(const auto& [name,argument]:*options) {
            (void)argument;
            if(name!="delay"&&name!="steps"&&name!="steps_per_delay"&&name!="t0"&&name!="max_native_operations"&&
               !(neutral&&name=="compatibility_tolerance"))
                fail("R2660","Unsupported linear delay setting "+name+'.',span);
        }
        const auto coefficient=[](const NumericArray& data) {
            return data.components==1&&!data.logical&&data.rows==data.columns&&data.rows>0&&data.rows<=32;
        };
        const auto a=numericArray(arguments[0],span);
        const auto b=numericArray(arguments[1],span);
        const auto history=numericArray(arguments[neutral?3:2],span);
        if(!coefficient(a)||!coefficient(b)||a.rows!=b.rows||history.components!=1||history.logical||
           history.rows<2||history.rows>131073||history.columns!=a.rows)
            fail("R2660","Use square matching real coefficient matrices and real history rows of the same coordinate width.",span);

        const auto hostWork=std::min<std::uint64_t>(options_.maxNativeOperations,INT64_MAX);
        const auto count=[&](const char* name,I defaultValue,I maximum) -> std::uint64_t {
            const auto found=options->find(name);
            const auto value=found==options->end()?defaultValue:integer(found->second,span);
            if(value<1||value>maximum)fail("R2660",std::string(name)+" is outside its supported integer range.",span);
            return static_cast<std::uint64_t>(value);
        };
        const auto intervals=history.rows-1;
        const auto alignedDefault=intervals*((64+intervals-1)/intervals);
        ode::delay::NeutralRequest request;
        NumericArray derivativeHistory,neutralMatrix;
        if(neutral) {
            neutralMatrix=numericArray(arguments[2],span);
            derivativeHistory=numericArray(arguments[4],span);
            if(!coefficient(neutralMatrix)||neutralMatrix.rows!=a.rows||derivativeHistory.components!=1||
               derivativeHistory.logical||derivativeHistory.rows!=history.rows||derivativeHistory.columns!=history.columns)
                fail("R2660","Use a square neutral matrix and derivative rows aligned with every history row.",span);
            request.neutral=neutralMatrix.values;
            request.historyDerivatives=derivativeHistory.values;
            if(const auto at=options->find("compatibility_tolerance");at!=options->end())
                request.compatibilityTolerance=real(at->second,span);
        }
        request.current=a.values;
        request.delayed=b.values;
        request.history=history.values;
        request.dimension=a.rows;
        request.historyRows=history.rows;
        request.stepsPerDelay=count("steps_per_delay",I(alignedDefault),131072);
        request.steps=count("steps",0,99999);
        request.delay=real(options->at("delay"),span);
        request.t0=options->contains("t0")?real(options->at("t0"),span):0;
        request.maximumCoordinates=std::min<std::size_t>({1'000'000,options_.maxMatrixElements,options_.maxMatrixCoordinates});
        request.maximumWork=count("max_native_operations",I(hostWork),I(hostWork));
        request.cancelled=[&] {return options_.cancellation&&options_.cancellation->load(std::memory_order_relaxed);};
        request.charge=[&](std::size_t amount) {chargeNumericWork(amount,span);};
        try {
            ode::delay::LinearResult result;
            double neutralNorm=0;
            if(neutral) {
                auto extended=ode::delay::solveNeutral(request);
                neutralNorm=extended.neutralNorm;
                result=std::move(extended);
            } else result=ode::delay::solveLinear(request);
            const auto samples=result.times.size();
            std::map<std::string,Value> report{
                {"t",numericResult(result.times,samples,1,1,span)},
                {"values",numericResult(result.values,samples,a.rows,1,span)},
                {"derivatives",numericResult(result.derivatives,samples,a.rows,1,span)},
                {"potential_breakpoints",numericResult(result.breakpoints,result.breakpoints.size(),1,1,span)},
                {"initial_derivative_jump",numericResult(result.initialDerivativeJump,1,a.rows,1,span)},
                {"dimension",I(a.rows)},{"history_rows",I(history.rows)},{"steps",I(request.steps)},
                {"steps_per_delay",I(request.stepsPerDelay)},{"native_operations",I(result.work)},
                {"delay",request.delay},{"step_size",result.step},{"step_operator_scale",result.stepOperatorScale},
                {"status",std::string("completed")},
                {"method",std::string(neutral?"neutral_integrated_transform_rk4":"fixed_step_method_of_steps_rk4")},
                {"history_interpolation",std::string(neutral?"cubic_hermite_with_derivatives":"piecewise_linear")},
                {"solution_interpolation",std::string(neutral?"cubic_hermite_with_derivatives":"cubic_hermite_midpoints")}
            };
            if(neutral)report["neutral_norm"]=neutralNorm;
            return makeRecord(std::move(report),span);
        } catch(const ode::delay::Error& error) {
            using Kind=ode::delay::ErrorKind;
            const auto code=error.kind==Kind::Resource?"R1005":
                error.kind==Kind::Cancelled?"R1006":error.kind==Kind::Arithmetic?"R2661":"R2660";
            fail(code,error.what(),span);
        }
    }

