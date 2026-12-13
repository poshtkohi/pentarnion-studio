    static bool explicitOdeMethod(const Expr& value){
        if(value.kind!=ExprKind::OdeSolve)return false;
        const auto found=std::find(value.argumentNames.begin(),value.argumentNames.end(),"method");
        if(found==value.argumentNames.end())return false;
        const auto& method=value.children.at(static_cast<std::size_t>(found-value.argumentNames.begin()));
        return method->kind==ExprKind::StringLiteral&&method->text=="erk";
    }

    static bool containsExplicitOde(const ExprPtr& value){
        return value&&(explicitOdeMethod(*value)
            ||std::any_of(value->children.begin(),value->children.end(),containsExplicitOde));
    }

    static bool statementUsesExplicitOde(const Statement& statement){
        return containsExplicitOde(statement.expression)
            ||std::any_of(statement.arguments.begin(),statement.arguments.end(),containsExplicitOde)
            ||std::any_of(statement.body.begin(),statement.body.end(),statementUsesExplicitOde)
            ||std::any_of(statement.alternative.begin(),statement.alternative.end(),statementUsesExplicitOde);
    }

    std::string odeConstructor(const OdeVariable& state){
        if(state.type==Type::Real)return python()?"None":"[]";
        if(state.type==Type::Pentarnion)
            return python()?"lambda p_row: Penta(p_row)":"@(p_row) struct('c',reshape(p_row,1,5))";
        if(state.type==Type::Element){
            return std::string(python()?"lambda p_row: ":"@(p_row) ")
                +generic("element",{genericTable(state.schema,state.span),"p_row"});
        }
        unsupported("The explicit ODE adapter requires real or checked scalar algebra states.",state.span);
    }

    void validateOdeEvents(const ExprPtr& argument,const OdeDefinition& model){
        const auto callback=argument->function?argument->function:argument->schema?argument->schema->function:nullptr;
        std::vector<Type> types{Type::Real};
        for(const auto& state:model.states)types.push_back(state.type);
        for(const auto& parameter:model.parameters)types.push_back(parameter.type);
        if(!callback||!callback->captureNames.empty()||callback->parameters.size()!=types.size())
            unsupported("Event target callback must be closed and match (time, states..., parameters...).",argument->span);
        for(std::size_t k=0;k<types.size();++k){
            if(callback->parameters[k].type!=types[k])
                unsupported("Event target callback coordinate types do not match the ODE.",argument->span);
        }
        const auto outputs=callback->results.empty()?std::vector<Type>{callback->result}:callback->results;
        if(!std::all_of(outputs.begin(),outputs.end(),[](Type type){return type==Type::Real;}))
            unsupported("Target events require real scalar or tuple roots.",argument->span);
    }

    std::string explicitOde(const Expr& value,const OdeDefinition& model,std::map<std::string,ExprPtr> args){
        if(!options_.allowScientificAdapters&&!(python()?options_.allowPythonBdfAdapter:options_.allowMatlabOde15sAdapter))
            unsupported("Explicit Runge–Kutta export requires a target ODE or scientific adapter opt-in.",value.span);
        std::vector<std::string> names,widths,constructors,initial,parameters,settings;
        for(const auto& state:model.states){
            constructors.push_back(odeConstructor(state));
            names.push_back(q(state.name));
            widths.push_back(std::to_string(coordinateWidth(state.type,state.schema)));
            const auto& argument=args.at(state.name);
            initial.push_back(cast(expression(argument),state.type,state.schema,argument->span));
            args.erase(state.name);
        }
        for(const auto& parameter:model.parameters){
            if(parameter.type!=Type::Real&&parameter.type!=Type::Pentarnion&&parameter.type!=Type::Element)
                unsupported("The explicit ODE adapter requires real or checked scalar algebra parameters.",parameter.span);
            const auto& argument=args.at(parameter.name);
            parameters.push_back(cast(expression(argument),parameter.type,parameter.schema,argument->span));
            args.erase(parameter.name);
        }
        args.erase("method");
        static const std::set<std::string> supported{"t0","t1","sample_step","output_times","rtol","atol","events",
            "event_direction","event_terminal","initial_step","max_step","max_evaluations","max_seconds"};
        for(const auto& [key,argument]:args){
            if(!supported.contains(key))unsupported("No explicit ODE export mapping for option "+key+".",argument->span);
            if(key=="events")validateOdeEvents(argument,model);
            settings.push_back(q(key)+(python()?":":",")+expression(argument));
        }
        std::string config=python()?"{":"struct(";
        for(std::size_t n=0;n<settings.size();++n){if(n)config+=",";config+=settings[n];}
        config+=python()?"}":")";
        scipy_=scipy_||python();
        return std::string(python()?"penta_explicit_ode(":"penta_explicit_ode('solve',@")+modelName(value.ode,value.span)+","+
            list(names,true)+","+list(widths)+","+list(constructors,true)+","+list(initial,true)+","+list(parameters,true)+","+config+")";
    }
