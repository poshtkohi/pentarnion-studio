    Value linalgGalerkin(const std::vector<Value>& args,SourceSpan span) {
        requireOutsideIterationObserver(span);
        if(args.size()!=4&&args.size()!=5)
            fail("R1961","Use galerkin_reduce(A,B,C,basis[,options]).",span);
        const auto realData=[&](const Value& value) {
            auto data=numericArray(value,span);
            if(data.components!=1||data.logical||!data.rows||!data.columns||data.rows>32||data.columns>32)
                fail("R1961","Galerkin reduction requires finite real nonempty arrays of order at most 32.",span);
            return data;
        };
        const auto A=realData(args[0]),B=realData(args[1]),C=realData(args[2]),basis=realData(args[3]);
        const auto n=A.rows,m=B.columns,p=C.rows,r=basis.columns;
        if(A.columns!=n||B.rows!=n||C.columns!=n||basis.rows!=n||r>n)
            fail("R1961","The Galerkin system and basis dimensions do not match.",span);
        reduction::GalerkinRequest request;
        request.states=n;
        request.inputs=m;
        request.outputs=p;
        request.rank=r;
        request.A=A.values;
        request.B=B.values;
        request.C=C.values;
        request.basis=basis.values;
        NumericArray metric,constraints;
        std::vector<double> anchor,forcing,values,scales;
        if(args.size()==5) {
            const auto* options=recordFields(args[4]);
            if(!options)fail("R1961","Galerkin settings require an options record.",span);
            auto readVector=[&](const Value& value) {
                auto data=realData(value);
                if(data.rows>1&&data.columns>1)fail("R1961","The Galerkin model expects a real vector here.",span);
                return data.values;
            };
            for(const auto& [key,value]:*options) {
                if(key=="metric")metric=realData(value);
                else if(key=="constraints")constraints=realData(value);
                else if(key=="constraint_values")values=readVector(value);
                else if(key=="anchor")anchor=readVector(value);
                else if(key=="forcing")forcing=readVector(value);
                else if(key=="state_scales")scales=readVector(value);
                else if(key=="tolerance")request.tolerance=real(value,span);
                else fail("R1961","Unknown Galerkin option: "+key,span);
            }
        }
        if((metric.rows&&(metric.rows!=n||metric.columns!=n))||
           (constraints.rows&&constraints.columns!=n)||constraints.rows!=values.size()||
           (!anchor.empty()&&anchor.size()!=n)||(!forcing.empty()&&forcing.size()!=n)||
           (!scales.empty()&&scales.size()!=n))
            fail("R1961","The Galerkin metric, constraints, offsets or scales have incompatible dimensions.",span);
        request.metric=metric.values;
        request.constraints=constraints.rows;
        request.constraintMatrix=constraints.values;
        request.constraintValues=values;
        request.anchor=anchor;
        request.forcing=forcing;
        request.stateScales=scales;
        request.maximumWork=static_cast<std::size_t>(std::min<std::uint64_t>(10'000'000,options_.maxNativeOperations));
        request.cancelled=[&]{return options_.cancellation&&options_.cancellation->load(std::memory_order_relaxed);};
        request.charge=[&](std::size_t amount){chargeNumericWork(amount,span);};
        try {
            const auto answer=reduction::galerkin(request);
            return makeRecord({
                {"A",numericResult(answer.A,r,r,1,span)},{"B",numericResult(answer.B,r,m,1,span)},
                {"C",numericResult(answer.C,p,r,1,span)},{"metric",numericResult(answer.metric,r,r,1,span)},
                {"lift",numericResult(answer.lift,n,r,1,span)},{"project",numericResult(answer.project,r,n,1,span)},
                {"anchor",numericResult(answer.anchor,n,1,1,span)},{"forcing",numericResult(answer.forcing,r,1,1,span)},
                {"output_offset",numericResult(answer.outputOffset,p,1,1,span)},
                {"state_scales",numericResult(answer.stateScales,n,1,1,span)},
                {"rank",I(r)},{"constraint_count",I(request.constraints)},{"native_operations",I(answer.work)},
                {"constraint_error",answer.constraintError},{"projection_error",answer.projectionError},
                {"energy_identity_error",answer.energyError},{"reduced_metric_rcond",answer.metricRcond},
                {"generator_residual",answer.generatorResidual},{"input_residual",answer.inputResidual},
                {"forcing_residual",answer.forcingResidual},{"closed_subspace",I(answer.closedSubspace)},
                {"verification",std::string("galerkin_identities_numerically_checked")}
            },span);
        } catch(const reduction::Error& error) {
            using Kind=reduction::ErrorKind;
            const auto code=error.kind==Kind::Resource?"R1005":error.kind==Kind::Cancelled?"R1006":
                error.kind==Kind::Arithmetic?"R1962":"R1961";
            fail(code,error.what(),span);
        }
    }
