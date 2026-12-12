    Value workflowMultiprecisionBoundary(const Expr& expression,std::size_t depth) {
        const auto span=expression.span;
        const auto& arguments=expression.children;
        SymbolicData model;
        if(arguments[0]->type==Type::OdeModel) {
            auto call=expression;
            call.children={arguments[0]};
            model=workflowModel(call,depth);
        } else model=workflowLift(*arguments[0],depth+1);
        if(model.complex)fail("R2560","MPFR boundary shooting requires a real coordinate ODE.",span);
        auto request=workflowModelRequest(model,"mp_boundary");
        const auto states=request.at("states").get<std::vector<std::string>>();
        const auto width=states.size();
        WorkflowPrecision precision;
        const auto initial=mpOdeCoordinates(*arguments[1],depth+1,precision);
        const auto knots=mpOdeCoordinates(*arguments[2],depth+1,precision);
        if(initial.complex||knots.complex||initial.entries.size()!=width||
           (initial.rows>1&&initial.columns>1)||(knots.rows>1&&knots.columns>1))
            fail("R2560","Use one real initial seed per coordinate and a real knot vector.",span);
        request["initial"]=initial.entries;
        request["knots"]=knots.entries;
        workflowMerge(model,initial);
        workflowMerge(model,knots);
        const auto options=evaluate(*arguments[3],depth+1);
        const auto* fields=recordFields(options);
        if(!fields||!fields->contains("boundary"))
            fail("R2560","Supply the symbolic boundary residual vector.",span);
        const bool multipoint=fields->contains("node_symbols");
        const bool arclength=fields->contains("arclength_previous");
        if(multipoint?(fields->contains("left_state")||fields->contains("right_state")):
            (!fields->contains("left_state")||!fields->contains("right_state")))
            fail("R2560","Supply node_symbols or both endpoint symbol vectors.",span);
        if(arclength&&width<2)fail("R2560","Pseudo-arclength requires a physical and a continuation coordinate.",span);
        const auto scalar=[&](const Value& v) {
            if(const auto* text=std::get_if<std::string>(&v))return *text;
            const auto data=workflowLiftValue(v,span);
            if(data.complex||data.entries.size()!=1)fail("R2560","Use a real scalar boundary-value setting.",span);
            workflowInheritPrecision(precision,data);
            return data.entries.front();
        };
        const auto residual=workflowLiftValue(fields->at("boundary"),span);
        if(residual.complex||residual.entries.size()!=width-(arclength?1:0)||(residual.rows>1&&residual.columns>1))
            fail("R2560","Use one residual per coordinate, or one fewer when pseudo-arclength supplies the last equation.",span);
        request["boundary"]=residual.entries;
        request["boundary_conditions"]=residual.conditions;
        auto identifiers=model.names;
        identifiers.insert(residual.names.begin(),residual.names.end());
        const auto boundName=[&](const std::string& label) {
            std::optional<std::string> selected;
            for(const auto& [id,display]:identifiers)if(display==label) {
                if(selected)fail("R2560","Ambiguous boundary-value parameter: "+label,span);
                selected=id;
            }
            if(!selected)fail("R2560","Unknown boundary-value parameter: "+label,span);
            return *selected;
        };
        I digits=0;
        request["parameters"]=SymbolicJson::object();
        for(const auto& [key,value]:*fields) {
            if(key=="boundary")continue;
            if(key=="left_state"||key=="right_state"||key=="node_symbols") {
                const auto variables=workflowLiftValue(value,span);
                const bool shape=key=="node_symbols"?variables.rows==knots.entries.size()&&variables.columns==width:
                    variables.entries.size()==width&&(variables.rows<=1||variables.columns<=1);
                if(variables.complex||!shape)
                    fail("R2560","Use real symbols arranged by knot and state for node_symbols, or endpoint symbol vectors in state order.",span);
                request[key]=workflowSymbols(variables,span);
            } else if(key=="parameters") {
                const auto* bindings=recordFields(value);
                if(!bindings)fail("R2560","Supply an options record of named BVP parameters.",span);
                for(const auto& [name,entry]:*bindings)request["parameters"][boundName(name)]=scalar(entry);
            } else if(key=="method"||key=="continuation_parameter") {
                const auto* name=std::get_if<std::string>(&value);
                if(!name)fail("R2560","Use a quoted method or continuation parameter name.",span);
                request[key]=key=="method"?*name:boundName(*name);
            } else if(key=="atol"||key=="rtol"||key=="tolerance"||key=="arclength_step") {
                request[key]=scalar(value);
            } else if(key=="node_guess"||key=="continuation_values"||
                      key=="arclength_previous"||key=="arclength_current") {
                const auto data=workflowMpMatrixValue(value,span,32,&precision);
                const bool shape=key!="continuation_values"?data.rows==knots.entries.size()&&data.columns==width:
                    (data.rows==1||data.columns==1)&&data.entries.size()<=32;
                if(data.complex||!shape||data.entries.empty())
                    fail("R2560","Use one row per node guess, or a real vector of continuation values.",span);
                request[key]=data.entries;
            } else if(key=="digits"||key=="max_iterations"||key=="max_steps"||key=="samples_per_interval"||
                      key=="arclength_coordinate"||key=="arclength_steps") {
                const auto amount=integer(value,span);
                const I maximum=key=="digits"?1000:key=="max_iterations"?80:
                    key=="max_steps"?100000:key=="arclength_coordinate"?I(width):32;
                if(amount<(key=="digits"?2:1)||amount>maximum)
                    fail("R2560","A boundary-value option lies outside its supported range: "+key,span);
                if(key=="digits")digits=amount;
                else request[key]=amount;
            } else fail("R2560","Unknown MPFR BVP option: "+key,span);
        }
        if(digits==0)digits=std::max<I>(50,precision.digits);
        request["digits"]=digits;
        request["conditions"]=model.conditions;
        request["approximate"]=model.approximate||residual.approximate;
        const auto response=workflowInvoke(std::move(request),span,16000000);
        const auto points=[&](std::string_view key,std::size_t columns) {
            SymbolicData data;
            data.type=Type::SymbolicMatrix;
            data.entries=response.at(key).get<std::vector<std::string>>();
            if(!columns||data.entries.size()%columns)
                fail("R2560","The MPFR BVP backend returned invalid output dimensions.",span);
            data.columns=data.entries.empty()?0:columns;
            data.rows=data.entries.size()/columns;
            if(data.entries.empty())data.metadata["advanced_value_state"]="empty";
            data.approximate=true;
            workflowSetPointPolicy(data,digits,"nearest_even","mpfr");
            return workflowStore(std::move(data),span,false);
        };
        const auto scalarPoint=[&](const char* key) {
            SymbolicData data;
            data.type=Type::Symbolic;
            data.entries={response.at(key).get<std::string>()};
            data.approximate=true;
            workflowSetPointPolicy(data,digits,"nearest_even","mpfr");
            return workflowStore(std::move(data),span,false);
        };
        return makeRecord({
            {"outcome",response.at("outcome").get<std::string>()},{"method",response.at("method").get<std::string>()},
            {"verified",response.at("verified").get<I>()},{"digits",digits},
            {"iterations",response.at("iterations").get<I>()},{"flow_evaluations",response.at("flow_evaluations").get<I>()},
            {"steps",response.at("steps").get<I>()},{"field_evaluations",response.at("field_evaluations").get<I>()},
            {"t",points("times",1)},{"states",points("entries",width)},{"knots",points("knots",1)},
            {"node_states",points("node_states",width)},{"history",points("history",1)},
            {"boundary_residual",scalarPoint("boundary_residual")},{"continuity_residual",scalarPoint("continuity_residual")},
            {"continuation_completed",response.at("continuation_completed").get<I>()},
            {"continuation_values",points("continuation_values",1)},{"continuation_initial",points("continuation_initial",width)},
            {"arclength_completed",response.at("arclength_completed").get<I>()},
            {"arclength_parameters",points("arclength_parameters",1)},{"arclength_initial",points("arclength_initial",width)},
            {"arclength_seed_outcome",response.value("arclength_seed_outcome",std::string{})}
        },span);
    }
