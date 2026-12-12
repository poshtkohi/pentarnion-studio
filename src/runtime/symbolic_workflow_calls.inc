    static std::string workflowBareSymbol(const SymbolicData& data,SourceSpan span) {
        if(data.type!=Type::Symbolic||data.entries.size()!=1||!data.names.contains(data.entries[0]))
            fail("R2560","This argument requires a declared symbolic variable.",span);
        return data.entries[0];
    }

    static std::vector<std::string> workflowSymbols(const SymbolicData& data,SourceSpan span) {
        auto names=data.entries;
        std::set<std::string> seen;
        for(const auto& name:names)
            if(!data.names.contains(name)||!seen.insert(name).second)
                fail("R2560","Use distinct declared variables in the symbolic coordinate list.",span);
        if(names.empty())fail("R2560","The symbolic coordinate list is empty.",span);
        return names;
    }

    std::string workflowVariable(const Expr& argument,const SymbolicData& current,std::size_t depth) {
        if(argument.type==Type::String){
            const auto name=std::get<std::string>(evaluate(argument,depth+1));
            std::optional<std::string> found;
            for(const auto& [id,label]:current.names)if(label==name) {
                if(found)fail("R2560","The displayed name is ambiguous. Pass the declared symbol itself.",argument.span);
                found=id;
            }
            return found.value_or(name);
        }
        return workflowBareSymbol(workflowLift(argument,depth+1),argument.span);
    }

    SymbolicJson workflowBindings(const SymbolicData& data,const Value& options,SourceSpan span,
                                  const std::vector<std::string>& preferred={}) {
        const auto* fields=recordFields(options);
        if(!fields)fail("R2560","Symbolic numeric bindings require an options record.",span);
        SymbolicJson bindings=SymbolicJson::object();
        for(const auto& [label,value]:*fields) {
            std::optional<std::string> selected;
            for(const auto& [id,name]:data.names)if(name==label) {
                if(selected) {
                    const bool thisActive=std::find(preferred.begin(),preferred.end(),id)!=preferred.end();
                    const bool otherActive=std::find(preferred.begin(),preferred.end(),*selected)!=preferred.end();
                    if(thisActive==otherActive)fail("R2560","A numeric binding name matches multiple independent symbols.",span);
                    if(!thisActive)continue;
                }
                selected=id;
            }
            const auto id=selected.value_or(label);
            if(const auto* z=std::get_if<std::complex<double>>(&value))bindings[id]={z->real(),z->imag()};
            else bindings[id]=real(value,span);
        }
        return bindings;
    }

    Value workflowNumbers(const SymbolicData& data,const SymbolicJson& values,Type expected,SourceSpan span,
                          const SymbolicJson& bindings=SymbolicJson::object()) {
        if(data.type==Type::Symbolic) {
            if(values.at(0).is_array()) {
                const auto& entry=values.at(0);
                if(expected==Type::Complex)return std::complex<double>(entry.at(0).get<double>(),entry.at(1).get<double>());
                if(entry.at(1).get<double>()!=0)fail("R2560","Use complex symbolic declarations for a nonreal numeric result.",span);
                return finite(entry.at(0).get<double>(),span);
            }
            if(expected==Type::Complex)return std::complex<double>(values.at(0).get<double>(),0);
            return finite(values.at(0).get<double>(),span);
        }
        if(!values.is_array()||values.size()!=data.entries.size())fail("R2560","Unexpected symbolic result shape.",span);
        const auto coefficients=values.get<std::vector<double>>();
        if(data.type==Type::SymbolicElement) {
            if(data.algebra)return UniversalElement(data.algebra,coefficients);
            if(data.gamma!=workflowGamma()){
                auto gamma=workflowInvoke({{"action","numeric"},{"entries",{data.gamma}},{"bindings",bindings}},span);
                if(gamma.at("values").at(0).get<double>()!=context_.gamma())
                    fail("R2560","The symbolic value's gamma differs from the active numeric context.",span);
            }
            algebra::Coefficients output{};
            std::copy(coefficients.begin(),coefficients.end(),output.begin());
            return P(context_,output);
        }
        auto output=newMatrix(data.rows,data.columns,false,span);
        for(const auto coefficient:coefficients)output->values.push_back(P::scalar(context_,coefficient));
        return MatrixValue(output);
    }

    static Type workflowNumericType(const SymbolicData& data) {
        if(data.type==Type::Symbolic||language::precisionScalarType(data.type))return data.complex?Type::Complex:Type::Real;
        if(data.type==Type::SymbolicMatrix&&!data.complex)return Type::RealMatrix;
        if(data.type==Type::SymbolicElement)return data.algebra?Type::Element:Type::Pentarnion;
        return Type::Invalid;
    }

    std::optional<Value> workflowNumericIfClosed(const SymbolicData& data,SourceSpan span,std::size_t workLimit=2000000) {
        const auto type=workflowNumericType(data);
        if(type==Type::Invalid||data.entries.empty())return {};
        auto request=workflowRequest(data,"numeric");
        request["allow_unbound"]=true;
        const auto response=workflowInvoke(std::move(request),span,workLimit);
        if(response.value("unbound",false))return {};
        return workflowNumbers(data,response.at("values"),type,span);
    }

    static std::string realResultLatex(double value) {
        auto text=realText(value);
        const auto exponent=text.find('e');
        if(exponent==std::string::npos)return text;
        return text.substr(0,exponent)+"\\times 10^{"+std::to_string(std::stoi(text.substr(exponent+1)))+'}';
    }

    OutputEvent workflowNumericResult(const Value& value,SourceSpan span) {
        OutputEvent output;
        output.kind=OutputEvent::Kind::Mathematics;
        output.span=span;
        output.text=valueText(value);
        if(const auto* number=std::get_if<double>(&value))
            output.latex=realResultLatex(*number);
        else if(const auto* integerValue=std::get_if<I>(&value))
            output.latex=integerText(*integerValue);
        else if(const auto* complexValue=std::get_if<std::complex<double>>(&value)) {
            output.latex=realResultLatex(complexValue->real());
            if(complexValue->imag()!=0)
                output.latex+=(complexValue->imag()<0?" - ":" + ")+realResultLatex(std::abs(complexValue->imag()))+"\\mathrm{i}";
        } else if(const auto* matrix=std::get_if<MatrixValue>(&value);
                  matrix&&(*matrix)->values.size()<=4096) {
            output.latex="\\begin{bmatrix}";
            for(std::size_t i=0;i<(*matrix)->values.size();++i) {
                if(i)output.latex+=i%(*matrix)->columns?" & ":"\\\\";
                output.latex+=realResultLatex((*matrix)->values[i].coefficients()[0]);
            }
            output.latex+="\\end{bmatrix}";
        } else if(std::holds_alternative<P>(value)||std::holds_alternative<UniversalElement>(value)) {
            auto data=workflowLiftValue(value,span);
            output.latex=workflowRender(data,span,false).latex;
        }
        return output;
    }

    SymbolicData workflowModel(const Expr& expression,std::size_t depth) {
        const auto span=expression.span;
        const auto& args=expression.children;
        if(args.size()==3) {
            auto rhs=workflowLift(*args[0],depth+1);
            if(rhs.metadata.contains("fractional_operator"))
                fail("R2560","A Caputo equation descriptor cannot be used as an ordinary ODE RHS.",span);
            const auto states=workflowLift(*args[1],depth+1);
            const auto time=workflowLift(*args[2],depth+1);
            const auto variables=workflowSymbols(states,span);
            const auto clock=workflowBareSymbol(time,span);
            if(rhs.entries.size()!=variables.size()||std::find(variables.begin(),variables.end(),clock)!=variables.end())
                fail("R2560","The RHS, distinct ordered states and independent time must have compatible dimensions.",span);
            workflowMerge(rhs,states);
            workflowMerge(rhs,time);
            rhs.type=Type::SymbolicModel;
            rhs.rows=variables.size();rhs.columns=1;
            rhs.metadata={{"states",variables},{"time",clock},{"provenance","checked symbolic RHS"}};
            return rhs;
        }
        const auto boundModel=evaluate(*args[0],depth+1);
        const auto* checked=std::get_if<ModelValue>(&boundModel);
        if(!checked||!checked->definition)fail("R2560","Expected a checked ODE definition.",span);
        const auto& definition=*checked->definition;
        SymbolicData result;
        result.type=Type::SymbolicModel;
        std::vector<std::string> states,parameters;
        Environment local;
        auto declare=[&](const language::OdeVariable& variable,std::vector<std::string>& ordered) {
            SymbolicData data;
            const auto width=language::coordinateWidth(variable.type,variable.schema);
            if(!width||(variable.type!=Type::Real&&variable.type!=Type::Pentarnion&&variable.type!=Type::Element))
                fail("R2560","Symbolic lowering supports real and algebra-valued ODE variables.",variable.span);
            if(variable.type!=Type::Real) {
                data.type=Type::SymbolicElement;
                data.gamma=variable.type==Type::Pentarnion?workflowGamma():"";
                data.algebra=variable.type==Type::Element?variable.schema->algebra:UniversalDefinition{};
            }
            data.rows=width;
            for(std::size_t i=0;i<width;++i) {
                const auto id=workflowSymbol(data,width==1?variable.name:variable.name+"_"+std::to_string(i));
                ordered.push_back(id);
                data.entries.push_back(id);
            }
            workflowMerge(result,data);
            local.emplace(variable.name,std::make_shared<const SymbolicData>(std::move(data)));
        };
        for(const auto& state:definition.states)declare(state,states);
        for(const auto& parameter:definition.parameters)declare(parameter,parameters);
        SymbolicData time;
        const auto clock=workflowSymbol(time,definition.timeName);
        time.entries={clock};
        workflowMerge(result,time);
        local.emplace(definition.timeName,std::make_shared<const SymbolicData>(std::move(time)));
        variables_.swap(local);
        try {
            for(const auto& derivative:definition.derivatives) {
                auto rhs=workflowLift(*derivative,depth+1,definition.name);
                result.entries.insert(result.entries.end(),rhs.entries.begin(),rhs.entries.end());
                workflowMerge(result,rhs);
            }
        } catch(...) {
            variables_.swap(local);
            throw;
        }
        variables_.swap(local);
        if(result.entries.size()!=states.size())fail("R2560","Symbolic lowering changed the checked ODE coordinate width.",span);
        result.rows=states.size();result.columns=1;
        result.metadata={{"states",states},{"time",clock},{"parameters",parameters},{"provenance",definition.name}};
        return result;
    }

    SymbolicJson workflowModelRequest(const SymbolicData& model,std::string action) {
        auto request=workflowRequest(model,std::move(action));
        request["states"]=model.metadata.at("states");
        request["time"]=model.metadata.at("time");
        request["rhs"]=model.entries;
        return request;
    }

#include "fractional_model_runtime.inc"

    SymbolicData workflowChart(const Expr& expression,const SymbolicData& source,std::size_t depth) {
        const auto span=expression.span;
        const auto& args=expression.children;
        auto result=source;
        result.type=Type::SymbolicChart;
        result.algebra={};result.gamma.clear();
        // An ODE's state-space conditions belong to the ODE. Its chart has
        // separate conditions on the supplied forward and inverse expressions.
        result.conditions=SymbolicJson::array();
        auto forwardDomain=SymbolicJson::array();
        auto inverseDomain=SymbolicJson::array();
        const auto addDomain=[](SymbolicJson& target,const SymbolicJson& additions) {
            for(const auto& condition:additions) target.push_back(condition);
        };
        const auto states=source.type==Type::SymbolicModel?source.metadata.at("states").get<std::vector<std::string>>():workflowSymbols(source,span);
        const auto kind=std::get<std::string>(evaluate(*args[1],depth+1));
        SymbolicJson chart={{"kind",kind},{"states",states},{"dimension",states.size()}};
        if(source.type==Type::SymbolicModel)chart["time"]=source.metadata.at("time");
        std::vector<std::string> names;
        if(kind=="splitpolar5")names={"s","r1","phi1","r2","phi2"};
        else if(kind=="hyperspherical5"||kind=="hyperspherical"){
            names={"r"};
            for(std::size_t i=1;i+1<states.size();++i)names.push_back("theta"+std::to_string(i));
            names.push_back("phi");
        } else if(kind=="cartesian"||kind=="identity") {
            for(const auto& id:states)names.push_back(symbolicReplaceNames(id,source.names));
        }
        std::vector<std::string> coordinates;
        for(const auto& name:names)coordinates.push_back(workflowSymbol(result,name));
        if(!coordinates.empty())chart["coordinates"]=coordinates;
        if(args.size()==3) {
            const auto settings=evaluate(*args[2],depth+1);
            const auto* fields=recordFields(settings);
            if(!fields)fail("R2560","Chart settings require an options record.",span);
            for(const auto& [key,setting]:*fields) {
                if(key=="radius"||key=="branch")chart[key]=std::get<std::string>(setting);
                else if(key=="domain"||key=="inverse_domain") {
                    const auto* assumptions=recordFields(setting);
                    if(!assumptions)fail("R2560","Chart domain conditions require an options record.",span);
                    auto& domain=key=="domain"?forwardDomain:inverseDomain;
                    for(const auto& [relation,arg]:*assumptions) {
                        if(relation!="positive"&&relation!="nonnegative"&&relation!="nonzero")
                            fail("R2560","Unknown chart domain relation: "+relation,span);
                        const auto data=workflowLiftValue(arg,span);
                        if(data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix)
                            fail("R2560","Chart domain conditions take symbolic scalar expressions or vectors.",span);
                        workflowMerge(result,data);
                        addDomain(domain,data.conditions);
                        for(const auto& condition:data.entries)
                            domain.push_back({{"relation",relation},{"expression",condition},{"reason","Specified chart condition."}});
                    }
                }
                else if(key=="assume_spd")chart[key]=integer(setting,span)!=0;
                else if(key=="coordinates"||key=="forward"||key=="inverse"||key=="gram"||key=="time") {
                    const auto data=workflowLiftValue(setting,span);
                    workflowMerge(result,data);
                    if(key=="time") {
                        chart[key]=workflowBareSymbol(data,span);
                        addDomain(forwardDomain,data.conditions);
                        addDomain(inverseDomain,data.conditions);
                    } else {
                        addDomain(key=="inverse"?inverseDomain:forwardDomain,data.conditions);
                        if(key=="coordinates")chart[key]=workflowSymbols(data,span);
                        else chart[key]=data.entries;
                    }
                } else fail("R2560","Unknown symbolic chart setting: "+key,span);
            }
        }
        if(kind=="identity")chart["kind"]="cartesian";
        chart["domain"]=std::move(forwardDomain);
        chart["inverse_domain"]=std::move(inverseDomain);
        result.conditions=SymbolicJson::array();
        auto request=workflowRequest(result,"chart");
        request["chart"]=std::move(chart);
        result.metadata=workflowInvoke(std::move(request),span);
        workflowApply(result,result.metadata);
        result.entries=result.metadata.at("forward").get<std::vector<std::string>>();
        result.conditions=result.metadata.at("domain");
        result.rows=states.size();result.columns=1;
        return result;
    }

    struct WorkflowLowered {
        std::string text,modelName;
        std::vector<std::string> states,parameters,parameterIds,guards;
    };

    WorkflowLowered workflowCode(const SymbolicData& data,std::string modelName,SourceSpan span) {
        if(data.complex)fail("R2560","Native symbolic ODE lowering requires real coordinates.",span);
        if(!validSavedField(modelName))fail("R2560","The generated ODE name must be an identifier.",span);
        WorkflowLowered out;
        out.modelName=std::move(modelName);
        const auto states=data.metadata.at("states").get<std::vector<std::string>>();
        const auto time=data.metadata.at("time").get<std::string>();
        std::map<std::string,std::string> replacements{{time,"penta_time"},{"pi","3.141592653589793238462643383279502884"},{"approx",""}};
        std::set<std::string> used;
        for(std::size_t i=0;i<states.size();++i) {
            auto name="state_"+std::to_string(i+1);
            replacements[states[i]]=name;
            out.states.push_back(std::move(name));
        }
        const auto free=workflowInvoke(workflowRequest(data,"variables"),span).at("variables").get<std::vector<std::string>>();
        for(const auto& id:free)if(!replacements.contains(id))used.insert(id);
        auto parameters=data.metadata.value("parameters",std::vector<std::string>{});
        for(const auto& id:used)
            if(std::find(parameters.begin(),parameters.end(),id)==parameters.end())parameters.push_back(id);
        std::string signature="ode "+out.modelName+"(penta_time";
        for(const auto& state:out.states)signature+=", real "+state;
        for(std::size_t i=0;i<parameters.size();++i) {
            const auto name="parameter_"+std::to_string(i+1);
            signature+=(i?", real ":"; real ")+name;
            replacements[parameters[i]]=name;
            out.parameters.push_back(symbolicReplaceNames(parameters[i],data.names));
            out.parameterIds.push_back(parameters[i]);
        }
        const auto syntax=workflowInvoke(workflowRequest(data,"native_source"),span);
        const auto entries=syntax.at("source").get<std::vector<std::string>>();
        out.text=signature+") {\n";
        for(std::size_t i=0;i<out.states.size();++i)out.text+="    "+out.states[i]+"' = "+symbolicReplaceNames(entries.at(i),replacements)+";\n";
        out.text+="}\n";
        for(const auto& condition:syntax.at("guards"))
            out.guards.push_back(symbolicReplaceNames(condition.get<std::string>(),replacements));
        return out;
    }

    Value workflowSolve(const Expr& expression,const SymbolicData& data,std::size_t depth) {
        const auto span=expression.span;
        const auto lowered=workflowCode(data,"symbolic_rhs",span);
        const auto checked=language::analyse(lowered.text);
        if(!checked.ok()||checked.program.statements.size()!=1||
           !checked.program.statements[0].ode)fail("R2560","The generated scalar ODE is outside the checked native solver subset.",span);
        auto initial=evaluate(*expression.children[1],depth+1);
        auto options=evaluate(*expression.children[2],depth+1);
        const auto* fields=recordFields(options);
        if(!fields)fail("R2560","Symbolic ODE bindings require an options record.",span);
        auto bindings=*fields;
        const auto& array=*std::get<MatrixValue>(initial);
        if((array.rows!=1&&array.columns!=1)||array.values.size()!=lowered.states.size())
            fail("R2560","Initial values must be one ordered real coordinate vector.",span);
        for(std::size_t i=0;i<lowered.states.size();++i)
            bindings[lowered.states[i]]=array.values[i].coefficients()[0];
        for(std::size_t i=0;i<lowered.parameters.size();++i) {
            const auto it=bindings.find(lowered.parameters[i]);
            if(it==bindings.end())fail("R2560","Missing symbolic model parameter: "+lowered.parameters[i],span);
            const auto parameter=it->second;
            bindings["parameter_"+std::to_string(i+1)]=parameter;
        }
        Expr solve;
        solve.kind=ExprKind::OdeSolve;
        solve.type=Type::Solution;
        solve.span=span;
        solve.ode=checked.program.statements[0].ode;
        auto domain=workflowRequest(data,"check_domain");
        domain["entries"]={"0"};
        domain["bindings"]=SymbolicJson::object();
        domain["coordinates"]=data.metadata.at("states");
        domain["coordinates"].push_back(data.metadata.at("time"));
        for(std::size_t i=0;i<lowered.parameterIds.size();++i)
            domain["bindings"][lowered.parameterIds[i]]=real(bindings.at("parameter_"+std::to_string(i+1)),span);
        const auto validDomain=[&](SymbolicJson points) {
            domain["points"]=std::move(points);
            const auto checkedDomain=workflowInvoke(domain,span);
            if(checkedDomain.at("failed").get<bool>())
                fail("R2560","Symbolic ODE left its regular domain: "+checkedDomain.at("message").get<std::string>(),span);
        };
        if(!data.conditions.empty()) {
            auto row=SymbolicJson::array();
            for(const auto& cell:array.values)row.push_back(cell.coefficients()[0]);
            row.push_back(bindings.contains("t0")?real(bindings.at("t0"),span):0);
            validDomain(SymbolicJson::array({row}));
        }
        std::vector<std::size_t> monitored;
        if(!bindings.contains("events")&&!bindings.contains("event_terminal")&&!bindings.contains("event_direction")) {
            std::string signature="(real penta_time";
            for(const auto& state:solve.ode->states)signature+=", real "+state.name;
            for(const auto& parameter:solve.ode->parameters)signature+=", real "+parameter.name;
            signature+=") { return ";
            for(std::size_t index=0;index<lowered.guards.size()&&monitored.size()<16;++index) {
                const auto relation=data.conditions[index].at("relation").get<std::string>();
                if(relation!="nonzero"&&relation!="positive"&&relation!="nonnegative")continue;
                const auto checkedGuard=language::analyse("native function real symbolic_guard"+signature+
                    lowered.guards[index]+"; }");
                if(checkedGuard.ok()&&checkedGuard.program.statements.size()==1)
                    monitored.push_back(index);
            }
            if(!monitored.empty()) {
                std::string types,body;
                for(std::size_t i=0;i<monitored.size();++i) {
                    if(i){types+=", ";body+=", ";}
                    types+="real guard_"+std::to_string(i+1);
                    body+=lowered.guards[monitored[i]];
                }
                const auto type=monitored.size()==1?std::string("real"):"["+types+"]";
                const auto events=language::analyse("native function "+type+" symbolic_guards"+
                    signature+body+"; }");
                if(events.ok()&&events.program.statements.size()==1&&events.program.statements.front().function) {
                    auto directions=newMatrix(1,monitored.size(),false,span);
                    const double t0=bindings.contains("t0")?real(bindings.at("t0"),span):0;
                    const double t1=bindings.contains("t1")?real(bindings.at("t1"),span):1;
                    for(const auto index:monitored) {
                        const bool inclusive=data.conditions[index].at("relation")=="nonnegative";
                        directions->values.push_back(P::scalar(context_,inclusive?(t1>=t0?-1:1):0));
                    }
                    bindings["events"]=FunctionValue{events.program.statements.front().function,{},{}};
                    bindings["event_terminal"]=I(1);
                    bindings["event_direction"]=MatrixValue(directions);
                } else monitored.clear();
            }
        }
        const auto solution=std::get<SolutionValue>(solveOdeBound(solve,bindings));
        const auto& samples=*solution.data;
        if(!monitored.empty()&&samples.stats.terminalEvent&&!samples.eventIndices.empty()) {
            const auto event=samples.eventIndices.back();
            if(event>0&&static_cast<std::size_t>(event)<=monitored.size()) {
                const auto& guard=data.conditions[monitored.at(static_cast<std::size_t>(event-1))];
                const auto location=std::to_string(samples.eventTimes.back());
                fail("R2560","Symbolic domain boundary reached at t="+location+": "+
                    symbolicReplaceNames(guard.at("expression").get<std::string>(),data.names)+
                    " ("+guard.at("relation").get<std::string>()+"). Integration terminated.",span);
            }
        }
        if(!data.conditions.empty()) {
            auto points=SymbolicJson::array();
            for(std::size_t sample=0;sample<samples.times.size();++sample) {
                auto row=SymbolicJson::array();
                for(std::size_t i=0;i<lowered.states.size();++i)
                    row.push_back(samples.values[sample*lowered.states.size()+i]);
                row.push_back(samples.times[sample]);
                points.push_back(std::move(row));
                if(points.size()==256){validDomain(std::move(points));points=SymbolicJson::array();}
            }
            if(!points.empty())validDomain(std::move(points));
        }
        auto matrix=newMatrix(samples.times.size(),lowered.states.size(),false,span);
        for(const auto sample:samples.values)matrix->values.push_back(P::scalar(context_,sample));
        const std::string guardMode=data.conditions.empty()?"unrestricted":
            monitored.empty()?"sampled_only":monitored.size()==data.conditions.size()?
            "root_events_and_samples":"selected_root_events_and_samples";
        return makeRecord({{"t",RealSeries{solution.data,0,true}},{"values",MatrixValue(matrix)},
            {"guard_monitoring",guardMode},{"monitored_guards",I(monitored.size())}},span);
    }

    std::optional<Value> evaluateWorkflow(const Expr& expression,std::size_t depth) {
        const auto span=expression.span;
        if(auto precise=evaluatePrecisionScalar(expression,depth))return precise;
        if(language::symbolicType(expression.type)&&!language::precisionScalarType(expression.type)&&
           (expression.kind==ExprKind::Unary||expression.kind==ExprKind::Binary||
            expression.kind==ExprKind::MatrixLiteral||(expression.kind==ExprKind::Reference&&expression.text=="pi"&&!variables_.contains("pi"))))
            return Value(workflowStore(workflowLift(expression,depth,{},true),span));
        if(expression.kind==ExprKind::Index&&expression.children[0]->type==Type::SymbolicMatrix) {
            auto data=workflowLift(*expression.children[0],depth+1,{},true);
            const auto index=[&](std::size_t slot,std::size_t limit) {
                const auto i=integer(evaluate(*expression.children[slot],depth+1),span);
                if(i<1||static_cast<std::uint64_t>(i)>limit)fail("R2560","Symbolic matrix index is out of range.",span);
                return static_cast<std::size_t>(i-1);
            };
            std::size_t row=0,column=0;
            if(expression.children.size()==3) {row=index(1,data.rows);column=index(2,data.columns);}
            else {const auto i=index(1,data.entries.size());row=i%data.rows;column=i/data.rows;}
            data.entries={data.entries.at(row*data.columns+column)};
            data.type=Type::Symbolic;data.rows=data.columns=1;
            return Value(workflowStore(std::move(data),span,false));
        }
        if(expression.kind==ExprKind::Transpose&&expression.type==Type::SymbolicMatrix) {
            auto data=workflowLift(*expression.children[0],depth+1,{},true);
            const bool adjoint=data.complex&&expression.text=="'";
            const auto input=data.entries;
            for(std::size_t r=0;r<data.rows;++r)
                for(std::size_t c=0;c<data.columns;++c) {
                    const auto& entry=input[r*data.columns+c];
                    data.entries[c*data.rows+r]=adjoint?"conj("+entry+")":entry;
                }
            std::swap(data.rows,data.columns);
            WorkflowPrecision policy;
            if(adjoint)workflowInheritPrecision(policy,data);
            if(policy.digits)workflowPromotePoint(data,policy,span);
            return Value(workflowStore(std::move(data),span,adjoint&&!policy.digits));
        }
        if(expression.kind!=ExprKind::Call||expression.children.empty())return {};
        const auto& n=expression.text;
        const auto& args=expression.children;
        const auto lift=[&](std::size_t i){return workflowLift(*args.at(i),depth+1);};
        const auto evaluateArgument=[&](std::size_t i){return evaluate(*args.at(i),depth+1);};
        if(auto conditional=conditionalWorkflow(expression,depth))return conditional;
        if(auto rewritten=orderedRewriteWorkflow(expression,depth))return rewritten;
        if(n=="symadvanced"||n=="sympoly"||n=="symstructure"||n=="symfrechet"||n=="symeulerlagrange"||n=="symform")
            return advancedSymbolic(expression,depth);
        if(n=="symoriginal") {
            const auto data=lift(0);
            return data.metadata.contains("ordered")?
                orderedStructureText(data.metadata.at("ordered"),data.names):
                std::string("Original ordered expression unavailable.");
        }
        if(n=="mpbvpsolve")return workflowMultiprecisionBoundary(expression,depth);
        if(n=="mpfdesolve"||n=="mpfderesume")return workflowMultiprecisionFractional(expression,depth);
        if(n=="mpodesolve"||n=="mpcomplexodesolve")return workflowMultiprecisionOde(expression,depth);
        if(n=="mpsvd") {
            auto matrix=workflowMpMatrix(*args[0],depth);
            const auto digits=integer(evaluateArgument(1),span);
            if((matrix.type!=Type::SymbolicMatrix&&matrix.type!=Type::Symbolic)||matrix.complex||
               !matrix.rows||matrix.rows>16||!matrix.columns||matrix.columns>16||digits<2||digits>1000)
                fail("R2560","mpsvd accepts a closed real 1..16 by 1..16 matrix and 2 to 1000 working digits.",span);
            auto request=workflowRequest(matrix,"mp_svd");
            request["rows"]=matrix.rows;
            request["columns"]=matrix.columns;
            request["digits"]=digits;
            const auto response=workflowInvoke(request,span,16000000);
            const auto report=makeAdvancedReport(n,response,std::move(matrix),symbolic::AdvancedShape::Matrix,span,request);
            auto fields=*recordFields(report);
            fields["u"]=fields.at("value");
            for(const auto* name:{"singular_values","v"}) {
                const auto& factor=response.at(name);
                SymbolicData result;
                result.type=Type::SymbolicMatrix;
                result.approximate=true;
                result.rows=factor.at("rows").get<std::size_t>();
                result.columns=factor.at("columns").get<std::size_t>();
                result.entries=factor.at("entries").get<std::vector<std::string>>();
                workflowSetPointPolicy(result,digits);
                fields[name]=workflowStore(std::move(result),span,false);
            }
            fields["estimated_numerical_rank"]=response.at("estimated_numerical_rank").get<I>();
            fields["working_digits"]=digits;
            fields["converged"]=I(response.at("converged").get<bool>());
            fields["sweeps"]=response.at("sweeps").get<I>();
            for(const auto* name:{"outcome","method"})fields[name]=response.at(name).get<std::string>();
            for(const auto* name:{"numerical_rank_threshold","quality_threshold","input_norm_inf",
                 "input_residual_inf","relative_residual_inf","u_orthogonality_defect_inf","v_orthogonality_defect_inf",
                 "reciprocal_condition_estimate"}) {
                SymbolicData point;
                point.approximate=true;
                point.entries={response.at(name).get<std::string>()};
                fields[name]=workflowStore(std::move(point),span,false);
            }
            workflowMpTensorResults(fields,expression,digits,{"u","singular_values","v"});
            return makeRecord(std::move(fields),span);
        }
        if(n=="mpqr") {
            auto matrix=workflowMpMatrix(*args[0],depth);
            const auto digits=integer(evaluateArgument(1),span);
            if((matrix.type!=Type::SymbolicMatrix&&matrix.type!=Type::Symbolic)||matrix.complex||
               !matrix.rows||matrix.rows>16||!matrix.columns||matrix.columns>16||digits<2||digits>1000)
                fail("R2560","mpqr accepts a closed real 1..16 by 1..16 matrix and 2 to 1000 working digits.",span);
            auto request=workflowRequest(matrix,"mp_qr");
            request["rows"]=matrix.rows;
            request["columns"]=matrix.columns;
            request["digits"]=digits;
            const auto response=workflowInvoke(request,span);
            const auto report=makeAdvancedReport(n,response,std::move(matrix),symbolic::AdvancedShape::Matrix,span,request);
            auto fields=*recordFields(report);
            fields["q"]=fields.at("value");
            SymbolicData triangular;
            triangular.type=Type::SymbolicMatrix;
            triangular.approximate=true;
            const auto& factor=response.at("r");
            triangular.rows=factor.at("rows").get<std::size_t>();
            triangular.columns=factor.at("columns").get<std::size_t>();
            triangular.entries=factor.at("entries").get<std::vector<std::string>>();
            workflowSetPointPolicy(triangular,digits);
            fields["r"]=workflowStore(std::move(triangular),span,false);
            const auto permutation=response.at("permutation").get<std::vector<double>>();
            fields["permutation"]=numericResult(permutation,1,permutation.size(),1,span);
            fields["estimated_numerical_rank"]=response.at("estimated_numerical_rank").get<I>();
            fields["working_digits"]=digits;
            for(const auto* name:{"outcome","method"})fields[name]=response.at(name).get<std::string>();
            for(const auto* name:{"numerical_rank_threshold","quality_threshold","input_norm_inf",
                 "input_residual_inf","relative_residual_inf","orthogonality_defect_inf"}) {
                SymbolicData point;
                point.approximate=true;
                point.entries={response.at(name).get<std::string>()};
                fields[name]=workflowStore(std::move(point),span,false);
            }
            workflowMpTensorResults(fields,expression,digits,{"q","r"});
            return makeRecord(std::move(fields),span);
        }
        if(n=="mpexpm"||n=="mpmatrixfun") {
            auto matrix=workflowMpMatrix(*args[0],depth);
            const bool entire=n=="mpmatrixfun";
            const auto digits=integer(evaluateArgument(entire?2:1),span);
            if((matrix.type!=Type::SymbolicMatrix&&matrix.type!=Type::Symbolic)||
               !matrix.rows||matrix.rows>8||matrix.rows!=matrix.columns||digits<2||digits>(entire?220:250))
                fail("R2560","Use a closed square matrix of order 1..8 and 2 to 250 digits for real mpexpm or 2 to 220 for other matrix functions. Block limits also apply.",span);
            const auto name=entire?std::get<std::string>(evaluateArgument(1)):std::string{};
            std::map<std::string,std::vector<std::string>> directions;
            for(std::size_t index=3;entire&&index<args.size();++index) {
                auto direction=workflowMpMatrix(*args[index],depth);
                if((direction.type!=Type::SymbolicMatrix&&direction.type!=Type::Symbolic)||
                   direction.rows!=matrix.rows||direction.columns!=matrix.columns)
                    fail("R2560","The matrix-function direction must be a matching closed square matrix.",span);
                workflowMerge(matrix,direction);
                directions.emplace(index==3?"direction":index==4?"second_direction":"third_direction",std::move(direction.entries));
            }
            if(matrix.complex&&digits>220)
                fail("R2560","Complex multiprecision matrix functions use 2 to 220 digits.",span);
            auto request=workflowRequest(matrix,entire?"mp_matrix_function":"mp_matrix_exp");
            if(entire)request["function_name"]=name;
            for(auto& [key,entries]:directions)request[key]=std::move(entries);
            request["rows"]=matrix.rows;
            request["columns"]=matrix.columns;
            request["digits"]=digits;
            const std::size_t workLimit=entire||matrix.complex||matrix.rows>6?20'000'000:2'000'000;
            const auto response=workflowInvoke(request,span,workLimit);
            const auto report=makeAdvancedReport(n,response,std::move(matrix),symbolic::AdvancedShape::Matrix,span,request);
            auto fields=*recordFields(report);
            fields["working_digits"]=digits;
            fields["squarings"]=response.at("squarings").get<I>();
            fields["taylor_terms"]=response.at("taylor_terms").get<I>();
            fields["derivative_order"]=response.value("derivative_order",I(0));
            for(const auto* field:{"outcome","method"})fields[field]=response.at(field).get<std::string>();
            SymbolicData point;
            point.approximate=true;
            point.entries={response.at("relative_refinement_defect").get<std::string>()};
            fields["relative_refinement_defect"]=workflowStore(std::move(point),span,false);
            workflowMpTensorResults(fields,expression,digits,{"value"});
            return makeRecord(std::move(fields),span);
        }
        if(n=="mpeigsym") {
            auto matrix=workflowMpMatrix(*args[0],depth);
            const auto digits=integer(evaluateArgument(1),span);
            if((matrix.type!=Type::SymbolicMatrix&&matrix.type!=Type::Symbolic)||matrix.complex||
               !matrix.rows||matrix.rows>16||matrix.rows!=matrix.columns||digits<2||digits>1000)
                fail("R2560","mpeigsym accepts a closed real symmetric matrix of order 1..16 and 2 to 1000 working digits.",span);
            auto request=workflowRequest(matrix,"mp_eigen_symmetric");
            request["rows"]=matrix.rows;
            request["columns"]=matrix.columns;
            request["digits"]=digits;
            const auto response=workflowInvoke(request,span);
            const auto report=makeAdvancedReport(n,response,std::move(matrix),symbolic::AdvancedShape::Matrix,span,request);
            auto fields=*recordFields(report);
            fields["values"]=fields.at("value");
            SymbolicData vectors;
            vectors.type=Type::SymbolicMatrix;
            vectors.approximate=true;
            const auto& factor=response.at("vectors");
            vectors.rows=factor.at("rows").get<std::size_t>();
            vectors.columns=factor.at("columns").get<std::size_t>();
            vectors.entries=factor.at("entries").get<std::vector<std::string>>();
            workflowSetPointPolicy(vectors,digits);
            fields["vectors"]=workflowStore(std::move(vectors),span,false);
            fields["working_digits"]=digits;
            fields["sweeps"]=response.at("sweeps").get<I>();
            for(const auto* name:{"outcome","method"})fields[name]=response.at(name).get<std::string>();
            for(const auto* name:{"quality_threshold","input_residual_inf","relative_residual_inf","orthogonality_defect_inf"}) {
                SymbolicData point;
                point.approximate=true;
                point.entries={response.at(name).get<std::string>()};
                fields[name]=workflowStore(std::move(point),span,false);
            }
            workflowMpTensorResults(fields,expression,digits,{"values","vectors"});
            return makeRecord(std::move(fields),span);
        }
        if(n=="mpsparsecg"||n=="mpsparsegmres"||n=="mpoperatorgmres"||
           n=="mpsparsebicgstab"||n=="mpoperatorbicgstab") {
            const bool gmres=n!="mpsparsecg";
            const bool operatorInput=n=="mpoperatorgmres"||n=="mpoperatorbicgstab";
            const bool stabilized=n=="mpsparsebicgstab"||n=="mpoperatorbicgstab";
            const unsigned rightIndex=operatorInput?2:3;
            const unsigned optionIndex=operatorInput?4:5;
            auto coefficients=workflowMpMatrix(*args[operatorInput?0:2],depth,12000);
            const auto right=workflowMpMatrix(*args[rightIndex],depth,2048);
            const auto digits=integer(evaluateArgument(optionIndex-1),span);
            if(!right.rows||right.rows>(operatorInput?128u:2048u)||right.columns!=1||coefficients.entries.empty()||
               coefficients.entries.size()>12000||(coefficients.rows!=1&&coefficients.columns!=1)||
               (!gmres&&(coefficients.complex||right.complex))||digits<2||digits>1000)
                fail("R2560","The precision Krylov solver needs a supported coefficient or action vector, an RHS column and 2 to 1000 working digits. CG requires real data.",span);
            const auto indices=[&](std::size_t position) {
                const auto numeric=numericVector(evaluateArgument(position),span,false);
                if(numeric.size()!=coefficients.entries.size())
                    fail("R2560","Sparse index and value vectors must have equal lengths.",span);
                std::vector<std::size_t> result;
                result.reserve(numeric.size());
                for(const auto index:numeric) {
                    tick(span);
                    if(!std::isfinite(index)||index<1||index>static_cast<double>(right.rows)||std::floor(index)!=index)
                        fail("R2560","Sparse coordinates must be one-based integer indices within the RHS order.",span);
                    result.push_back(static_cast<std::size_t>(index));
                }
                return result;
            };
            auto settings=SymbolicJson::object();
            if(operatorInput) {
                const auto coordinates=workflowLift(*args[1],depth+1);
                if((coordinates.rows>1&&coordinates.columns>1)||
                   coordinates.entries.size()!=right.rows||coefficients.entries.size()!=right.rows)
                    fail("R2560","Matrix-free GMRES needs one action expression and coordinate per RHS row.",span);
                settings["coordinates"]=workflowSymbols(coordinates,span);
                workflowMerge(coefficients,coordinates);
            } else {
                settings["row_indices"]=indices(0);
                settings["column_indices"]=indices(1);
            }
            workflowMerge(coefficients,right);
            if(args.size()>optionIndex) {
                const auto supplied=evaluateArgument(optionIndex);
                const auto* options=recordFields(supplied);
                if(!options)fail("R2560","Precision Krylov settings require an options record.",span);
                for(const auto& [key,entry]:*options) {
                    if(key=="max_iterations") {
                        const auto limit=integer(entry,span);
                        if(limit<1||limit>10000)fail("R2560","Precision Krylov iteration limit must be 1 to 10000.",span);
                        settings[key]=limit;
                    } else if(gmres&&key=="restart") {
                        const auto limit=integer(entry,span);
                        if(limit<1||limit>64)fail("R2560","GMRES restart dimension must be 1 to 64.",span);
                        settings[key]=limit;
                    } else if(key=="preconditioner") {
                        const auto* mode=std::get_if<std::string>(&entry);
                        if(!mode||(*mode!="none"&&*mode!="jacobi"))
                            fail("R2560","The Krylov preconditioner must be jacobi or none.",span);
                        settings[key]=*mode;
                    } else if(key=="atol"||key=="rtol") {
                        const auto tolerance=workflowLiftValue(entry,span);
                        if(tolerance.type!=Type::Symbolic||tolerance.complex||tolerance.entries.size()!=1)
                            fail("R2560","Precision Krylov tolerances must be closed real scalars.",span);
                        settings[key]=tolerance.entries.front();
                        workflowMerge(coefficients,tolerance);
                    } else fail("R2560","Unknown precision Krylov option: "+key,span);
                }
            }
            const bool complex=coefficients.complex;
            auto request=workflowRequest(coefficients,gmres?"mp_gmres":"mp_sparse_cg");
            request["rhs"]=right.entries;
            request["digits"]=digits;
            if(stabilized)request["stabilized"]=true;
            request.update(settings);
            const auto response=workflowInvoke(request,span,32000000);
            const auto report=makeAdvancedReport(n,response,std::move(coefficients),symbolic::AdvancedShape::Matrix,span,request);
            auto fields=*recordFields(report);
            for(const auto* field:{"converged","iterations","restarts","working_digits","diagnostic_bit_precision"})
                fields[field]=response.at(field).get<I>();
            if(gmres) {
                fields["operator_kind"]=response.at("operator_kind").get<std::string>();
                fields["diagnostic_norm"]=response.at("diagnostic_norm").get<std::string>();
                fields["restart_dimension"]=response.at("restart_dimension").get<I>();
                const bool typedResult=args[rightIndex]->type==Type::Tensor;
                fields["has_tensor_outputs"]=I(typedResult);
                if(typedResult)
                    fields["value_tensor"]=mpOdeTensor(response.at("entries"),{right.rows,1},digits,span,complex);
            } else fields["nonzeros"]=response.at("nonzeros").get<I>();
            for(const auto* field:{"outcome","method","preconditioner"})
                fields[field]=response.at(field).get<std::string>();
            for(const auto* field:{"input_residual_inf","relative_residual_inf","residual_threshold"}) {
                SymbolicData point;
                point.approximate=true;
                point.entries={response.at(field).get<std::string>()};
                fields[field]=workflowStore(std::move(point),span,false);
            }
            return makeRecord(std::move(fields),span);
        }
        if(n=="mplu") {
            auto coefficients=workflowMpMatrix(*args[0],depth);
            const auto digits=integer(evaluateArgument(1),span);
            if(coefficients.complex||!coefficients.rows||coefficients.rows!=coefficients.columns||
               coefficients.rows>16||digits<2||digits>1000)
                fail("R2560","mplu needs a real square matrix of order 1 to 16 and 2 to 1000 working digits.",span);
            auto request=workflowRequest(coefficients,"mp_lu");
            request["rows"]=coefficients.rows;
            request["digits"]=digits;
            const auto response=workflowInvoke(request,span);
            const auto report=makeAdvancedReport(n,response,std::move(coefficients),symbolic::AdvancedShape::Matrix,span,request);
            auto fields=*recordFields(report);
            fields["l"]=fields.at("value");
            const auto& factor=response.at("u");
            SymbolicData upper;
            upper.type=Type::SymbolicMatrix;
            upper.rows=factor.at("rows").get<std::size_t>();
            upper.columns=factor.at("columns").get<std::size_t>();
            upper.entries=factor.at("entries").get<std::vector<std::string>>();
            workflowSetPointPolicy(upper,digits);
            fields["u"]=workflowStore(std::move(upper),span,false);
            for(const auto* field:{"row_permutation","column_permutation"}) {
                const auto order=response.at(field).get<std::vector<double>>();
                fields[field]=numericResult(order,1,order.size(),1,span);
            }
            for(const auto* field:{"factors_valid","estimated_numerical_rank","nonzero_elimination_pivots",
                 "working_digits","bit_precision","diagnostic_bit_precision"})
                fields[field]=response.at(field).get<I>();
            for(const auto* field:{"outcome","method","rounding"})fields[field]=response.at(field).get<std::string>();
            for(const auto* field:{"input_residual_inf","working_residual_inf","relative_residual_inf","input_norm_inf",
                 "numerical_rank_threshold","quality_threshold"}) {
                SymbolicData point;
                point.approximate=true;
                point.entries={response.at(field).get<std::string>()};
                fields[field]=workflowStore(std::move(point),span,false);
            }
            workflowMpTensorResults(fields,expression,digits,{"l","u"});
            return makeRecord(std::move(fields),span);
        }
        if(n=="mplstsq") {
            auto matrix=workflowMpMatrix(*args[0],depth);
            const auto right=workflowMpMatrix(*args[1],depth);
            const auto digits=integer(evaluateArgument(2),span);
            const auto rowLimit=(matrix.complex||right.complex)?8u:16u;
            if(!matrix.rows||matrix.rows>rowLimit||!matrix.columns||matrix.columns>matrix.rows||
               matrix.rows!=right.rows||!right.columns||right.columns>16||digits<2||digits>1000)
                fail("R2560","mplstsq accepts closed tall or square real (up to 16 rows) or complex (up to 8 rows) inputs, matching RHS and 2 to 1000 digits.",span);
            workflowMerge(matrix,right);
            auto request=workflowRequest(matrix,"mp_least_squares");
            request["rows"]=matrix.rows;
            request["columns"]=matrix.columns;
            request["rhs_columns"]=right.columns;
            request["rhs"]=right.entries;
            request["digits"]=digits;
            const auto response=workflowInvoke(request,span);
            const auto report=makeAdvancedReport(n,response,std::move(matrix),symbolic::AdvancedShape::Matrix,span,request);
            auto fields=*recordFields(report);
            fields["estimated_numerical_rank"]=response.at("estimated_numerical_rank").get<I>();
            fields["embedded_real_numerical_rank"]=response.value("embedded_real_numerical_rank",
                response.at("estimated_numerical_rank").get<I>());
            fields["diagnostic_norm"]=response.value("diagnostic_norm",std::string("infinity_norm"));
            fields["working_digits"]=digits;
            const auto permutation=response.at("permutation").get<std::vector<double>>();
            fields["permutation"]=numericResult(permutation,1,permutation.size(),1,span);
            for(const auto* name:{"outcome","method"})fields[name]=response.at(name).get<std::string>();
            for(const auto* name:{"numerical_rank_threshold","quality_threshold","relative_qr_residual_inf",
                 "orthogonality_defect_inf","fit_residual_inf","stationarity_residual_inf","relative_stationarity_inf"}) {
                SymbolicData point;
                point.approximate=true;
                if(response.contains(name))point.entries={response.at(name).get<std::string>()};
                else {
                    point.columns=0;
                    point.metadata["advanced_value_state"]="unavailable";
                }
                fields[name]=workflowStore(std::move(point),span,false);
            }
            workflowMpTensorResults(fields,expression,digits,{"value"});
            return makeRecord(std::move(fields),span);
        }
        if(n=="mplinsolve") {
            auto matrix=workflowMpMatrix(*args[0],depth);
            const auto right=workflowMpMatrix(*args[1],depth);
            const auto dimensions=matrix.rows;
            const auto digits=integer(evaluateArgument(2),span);
            const auto orderLimit=(matrix.complex||right.complex)?8u:16u;
            if(matrix.rows!=matrix.columns||matrix.rows!=right.rows||
               !dimensions||dimensions>orderLimit||!right.columns||right.columns>16||digits<2||digits>1000)
                fail("R2560","mplinsolve accepts a square real (order 1..16) or complex (order 1..8) matrix, matching RHS and 2 to 1000 working digits.",span);
            workflowMerge(matrix,right);
            auto request=workflowRequest(matrix,"mp_linsolve");
            request["rows"]=dimensions;
            request["rhs_columns"]=right.columns;
            request["rhs"]=right.entries;
            request["digits"]=digits;
            const auto response=workflowInvoke(request,span);
            const auto report=makeAdvancedReport(n,response,std::move(matrix),symbolic::AdvancedShape::Matrix,span,request);
            auto fields=*recordFields(report);
            fields["outcome"]=response.at("outcome").get<std::string>();
            fields["estimated_numerical_rank"]=response.value("estimated_numerical_rank",I{0});
            fields["condition_estimate_reliable"]=I(response.value("condition_estimate_reliable",false));
            for(const auto* name:{"condition_estimate_inf","reciprocal_condition_estimate_inf",
                 "estimated_relative_backward_error","input_residual_inf","working_residual_inf"}) {
                SymbolicData point;
                point.approximate=true;
                if(response.contains(name))point.entries={response.at(name).get<std::string>()};
                else {
                    point.columns=0;
                    point.metadata["advanced_value_state"]="unavailable";
                }
                fields[name]=workflowStore(std::move(point),span,false);
            }
            workflowMpTensorResults(fields,expression,digits,{"value"});
            return makeRecord(std::move(fields),span);
        }
        if(n=="ratapprox") {
            const auto data=args[0]->type==Type::String?lift(0):workflowLiftValue(evaluateArgument(0),span);
            if(data.type!=Type::Symbolic||data.complex)
                fail("R2560","ratapprox requires a real exact rational or finite stored real point.",span);
            auto request=workflowRequest(data,"approximate_rational");
            const auto maximumDenominator=integer(evaluateArgument(1),span);
            request["maximum_denominator"]=maximumDenominator;
            const auto result=workflowInvoke(std::move(request),span);
            const auto fraction=[&](const std::string& source) {
                SymbolicData exact;
                exact.entries={source};
                return workflowStore(std::move(exact),span,false);
            };
            return makeRecord({
                {"value",fraction(result.at("entries").at(0).get<std::string>())},
                {"input_value",fraction(result.at("input_value").get<std::string>())},
                {"absolute_error",fraction(result.at("absolute_error").get<std::string>())},
                {"input_kind",result.at("input_kind").get<std::string>()},
                {"exact_for_input",I(result.at("exact_for_input").get<bool>())},
                {"denominator",result.at("denominator").get<I>()},
                {"maximum_denominator",maximumDenominator}
            },span);
        }
        if(n=="exactbinary") {
            const auto numeric=evaluateArgument(0);
            auto data=workflowLiftValue(numeric,span);
            if(const auto* value=std::get_if<double>(&numeric)) {
                data.approximate=false;
                auto request=workflowRequest(data,"exact_binary64");
                request["value"]=*value;
                workflowApply(data,workflowInvoke(std::move(request),span));
            }
            return Value(workflowStore(std::move(data),span,false));
        }
        if(n=="vpa") {
            struct ExactLiteralScope {
                bool& flag;
                bool previous;
                ~ExactLiteralScope(){flag=previous;}
            } scope{symbolicDecimalLiterals_,symbolicDecimalLiterals_};
            symbolicDecimalLiterals_=false;
            auto data=lift(0);
            const auto digits=integer(evaluateArgument(1),span);
            if(digits<2||digits>1000)fail("R2560","Working precision must be 2 to 1000 decimal digits.",span);
            auto request=workflowRequest(data,"evaluate_point");
            request["digits"]=digits;
            request["bindings"]=SymbolicJson::object();
            if(args.size()>=3) {
                const auto settings=evaluateArgument(2);
                if(const auto* mode=std::get_if<std::string>(&settings)) {
                    request["rounding"]=*mode;
                } else if(const auto* fields=recordFields(settings)) {
                    for(const auto& [label,entry]:*fields) {
                        const auto id=std::find_if(data.names.begin(),data.names.end(),
                            [&](const auto& item){return item.second==label;});
                        if(id!=data.names.end() && std::any_of(std::next(id),data.names.end(),
                            [&](const auto& item){return item.second==label;}))
                            fail("R2560","An MPFR binding name matches multiple independent symbols.",span);
                        const auto& key=id==data.names.end()?label:id->first;
                        if(const auto* source=std::get_if<std::string>(&entry))
                            request["bindings"][key]=*source;
                        else {
                            const auto scalar=workflowLiftValue(entry,span);
                            if(scalar.type!=Type::Symbolic||(!data.complex&&scalar.complex)||!scalar.conditions.empty())
                                fail("R2560","Use a closed scalar in the declared precision domain or an exact source string.",span);
                            request["bindings"][key]=scalar.entries.at(0);
                        }
                    }
                    if(args.size()==4)request["rounding"]=std::get<std::string>(evaluateArgument(3));
                } else fail("R2560","Use options(name=value) for bindings or a string for the rounding policy.",span);
            }
            const auto result=workflowInvoke(std::move(request),span);
            workflowSetPointPolicy(data,digits,result.at("rounding").get<std::string>(),result.at("backend").get<std::string>());
            data.metadata["point_input_approximate"]=result.at("input_approximate");
            data.metadata["point_input_conditions"]=result.at("provenance_conditions");
            if(data.metadata.contains("ordered")) {
                data.metadata["point_input_ordered"]=std::move(data.metadata.at("ordered"));
                data.metadata.erase("ordered");
            }
            workflowApply(data,result);
            return Value(workflowStore(std::move(data),span,false));
        }
        if(n=="symexactmatrix") {
            const auto domain=args.size()==2?std::get<std::string>(evaluateArgument(1)):"real";
            auto request=SymbolicJson{{"action","exact_matrix_source"},{"domain",domain},
                {"source",std::get<std::string>(evaluateArgument(0))}};
            const auto response=workflowInvoke(std::move(request),span);
            SymbolicData matrix;
            matrix.type=Type::SymbolicMatrix;
            matrix.complex=domain=="complex";
            matrix.rows=response.at("rows").get<std::size_t>();
            matrix.columns=response.at("columns").get<std::size_t>();
            workflowApply(matrix,response);
            return Value(workflowStore(std::move(matrix),span,false));
        }
        if(n=="symoperator") {
            auto operand=lift(0);
            const auto side=std::get<std::string>(evaluateArgument(1));
            return Value(workflowExactAlgebraOperator(std::move(operand),side,span));
        }
        if(n=="symexact"||n=="symdecimal"||n=="evalf") {
            struct DecimalScope {
                bool& current;
                bool previous;
                ~DecimalScope(){current=previous;}
            } scope{symbolicDecimalLiterals_,symbolicDecimalLiterals_};
            symbolicDecimalLiterals_=n!="symexact";
            auto data=lift(0);
            if(n!="evalf")return Value(workflowStore(std::move(data),span));
            if(workflowNumericType(data)==Type::Invalid)
                fail("R2560","This value has no supported numerical scalar, algebra element or real matrix representation.",span);
            auto request=workflowRequest(data,"numeric");
            auto bindings=args.size()>1?workflowBindings(data,evaluateArgument(1),span):SymbolicJson::object();
            request["bindings"]=bindings;
            request["allow_unbound"]=true;
            const auto response=workflowInvoke(std::move(request),span);
            if(response.value("unbound",false))
                fail("R2560","Numerical evaluation needs a value for each free symbol. Supply evalf(expression, options(x=...)).",span);
            return workflowNumbers(data,response.at("values"),expression.type,span,bindings);
        }
        if(n=="symelement") {
            SymbolicData value;
            value.type=Type::SymbolicElement;
            value.gamma=workflowGamma();
            const auto prefix=std::get<std::string>(evaluateArgument(0));
            if(!validSavedField(prefix))fail("R2560","A symbolic element prefix must be an identifier.",span);
            if(args.size()==2) {
                const auto parameter=evaluateArgument(1);
                if(const auto* def=std::get_if<UniversalDefinition>(&parameter))value.algebra=*def;
                else if(const auto* settings=recordFields(parameter)) {
                    for(const auto& [name,setting]:*settings) {
                        if(name=="gamma") {
                            const auto gamma=workflowLiftValue(setting,span);
                            if(gamma.type!=Type::Symbolic)fail("R2560","The formal gamma must be a scalar.",span);
                            value.gamma=gamma.entries.at(0);
                            workflowMerge(value,gamma);
                            value.conditions.push_back({{"relation","nonnegative"},{"expression",value.gamma}});
                            value.conditions.push_back({{"relation","nonnegative"},{"expression","1-("+value.gamma+")"}});
                        } else fail("R2560","Unknown symbolic algebra setting: "+name,span);
                    }
                }
            }
            workflowDeclareElementCoefficients(value,prefix);
            return Value(workflowStore(std::move(value),span));
        }
        if(n=="symfromcomponents") {
            auto value=lift(0);
            if(value.complex||(value.rows>1&&value.columns>1))
                fail("R2560","An algebra element requires a vector of real symbolic coefficients.",span);
            value.type=Type::SymbolicElement;
            value.gamma=workflowGamma();
            if(args.size()==2) {
                if(args[1]->type==Type::Algebra)value.algebra=std::get<UniversalDefinition>(evaluateArgument(1));
                else if(args[1]->type==Type::String)value.algebra=expression.schema->algebra;
                else {
                    const auto settings=evaluateArgument(1);
                    const auto* fields=recordFields(settings);
                    if(!fields||fields->size()!=1||!fields->contains("gamma"))
                        fail("R2560","Use options(gamma=exactScalar) for a frozen Pentarnion context.",span);
                    const auto gamma=workflowLiftValue(fields->at("gamma"),span);
                    if(gamma.type!=Type::Symbolic||gamma.complex)
                        fail("R2560","Gamma requires a real symbolic scalar.",span);
                    value.gamma=gamma.entries.at(0);
                    workflowMerge(value,gamma);
                    value.conditions.push_back({{"relation","nonnegative"},{"expression",value.gamma}});
                    value.conditions.push_back({{"relation","nonnegative"},{"expression","1-("+value.gamma+")"}});
                }
            }
            value.rows=value.algebra?value.algebra->dimension():5;
            value.columns=1;
            if(value.entries.size()!=value.rows)fail("R2560","Symbolic coordinate count does not match the algebra.",span);
            return Value(workflowStore(std::move(value),span));
        }
        if(n=="fdemodel")return makeFractionalModel(expression,depth);
        if(n=="caputodiff")return formalCaputo(expression,depth);
        if(n=="symode")return Value(workflowStore(workflowModel(expression,depth),span));
        if(n=="symeq") {
            auto value=lift(0);
            auto right=lift(1);
            if(value.type!=Type::Symbolic||right.type!=Type::Symbolic)fail("R2560","Symbolic equations currently require scalar left and right expressions.",span);
            workflowMerge(value,right);
            value.entries.push_back(right.entries.at(0));value.type=Type::SymbolicEquation;
            return Value(workflowStore(std::move(value),span));
        }
        if(symbolic::jacobiName(n)&&expression.type==Type::Real) {
            const auto data=workflowLift(expression,depth);
            const auto evaluated=workflowInvoke(workflowRequest(data,"numeric"),span);
            return evaluated.at("values").at(0).get<double>();
        }
        if(expression.type==Type::Symbolic&&workflowElementary(n))
            return Value(workflowStore(workflowLift(expression,depth,{},true),span));
        if(!language::symbolicType(args[0]->type))return {};
        static const std::set<std::string_view> operations{"symcomponents","symcoords","symtransform","symcompose","symresidual",
            "symmetric","symmap","symcode","symsolve","symtext","symlatex","symzero","symnumeric","assume","symassume","simplify",
            "symsimplify","diff","symdiff","expand","symexpand","factor","symfactor","collect","symcollect","subs","symsubs",
            "jacobian","symjacobian","linsolve","symlinsolve"};
        if(!operations.contains(n))return {};
        auto value=lift(0);
        if(n=="symcomponents") {
            value.type=Type::SymbolicMatrix;
            value.rows=value.entries.size();value.columns=1;
            return Value(workflowStore(std::move(value),span));
        }
        if(n=="symcoords")return Value(workflowStore(workflowChart(expression,value,depth),span,false));
        if(n=="symtransform") {
            const auto chart=lift(1);
            auto request=workflowModelRequest(value,"transform");
            workflowMerge(value,chart);
            if(args.size()==3) {
                const auto settings=evaluateArgument(2);
                const auto* fields=recordFields(settings);
                if(!fields||fields->size()!=2||!fields->contains("clock_rate")||!fields->contains("time"))
                    fail("R2560","Specify options(clock_rate=..., time=...) together for a time transformation.",span);
                const auto clock=workflowLiftValue(fields->at("clock_rate"),span);
                const auto time=workflowLiftValue(fields->at("time"),span);
                if(clock.type!=Type::Symbolic||clock.complex||clock.entries.size()!=1)
                    fail("R2560","The physical clock rate must be a real scalar expression.",span);
                request["clock_rate"]=clock.entries.front();
                request["transformed_time"]=workflowBareSymbol(time,span);
                request["clock_conditions"]=clock.conditions;
                workflowMerge(value,clock);
                workflowMerge(value,time);
            }
            request["approximate"]=value.approximate;
            request["domain"]=value.complex?"complex":"real";
            request["chart"]=chart.metadata;
            auto transformed=workflowInvoke(std::move(request),span);
            workflowApply(value,transformed);
            value.entries=transformed.at("rhs").get<std::vector<std::string>>();
            value.rows=value.entries.size();
            value.columns=1;
            if(value.metadata.contains("parameters"))transformed["parameters"]=value.metadata.at("parameters");
            value.metadata=std::move(transformed);
            return Value(workflowStore(std::move(value),span,false));
        }
        if(n=="symcompose"&&value.type==Type::SymbolicChart) {
            const auto inner=lift(1);
            auto request=workflowRequest(value,"compose");
            request["outer"]=value.metadata;
            request["inner"]=inner.metadata;
            workflowMerge(value,inner);
            request["conditions"]=SymbolicJson::array();
            request["domain"]=value.complex?"complex":"real";
            request["approximate"]=value.approximate;
            value.metadata=workflowInvoke(std::move(request),span);
            workflowApply(value,value.metadata);
            value.entries=value.metadata.at("forward").get<std::vector<std::string>>();
            value.conditions=value.metadata.at("domain");
            return Value(workflowStore(std::move(value),span,false));
        }
        if(n=="symresidual"||n=="symmetric") {
            SymbolicJson request;
            const auto time=value.metadata.value("time",std::string{});
            if(n=="symresidual") {
                const auto candidate=lift(1);
                request=workflowModelRequest(value,"ode_residual");
                workflowMerge(value,candidate);
                request["candidate"]=candidate.entries;
                request["candidate_conditions"]=candidate.conditions;
                request["approximate"]=value.approximate;
                request["domain"]=value.complex?"complex":"real";
            } else {
                request=workflowRequest(value,"chart_metric");
                request["chart"]=value.metadata;
            }
            const auto response=workflowInvoke(std::move(request),span);
            workflowApply(value,response);
            value.rows=response.at("rows").get<std::size_t>();
            value.columns=response.at("columns").get<std::size_t>();
            value.type=Type::SymbolicMatrix;
            value.metadata=SymbolicJson::object();
            if(n=="symresidual") {
                value.metadata={{"trajectory_verification",response.at("verification")},
                                {"candidate",response.at("candidate")},{"trajectory_time",time}};
            } else if(response.contains("metric_evidence")) {
                value.metadata["metric_evidence"]=response.at("metric_evidence");
            }
            return Value(workflowStore(std::move(value),span,false));
        }
        if(n=="symmap") {
            auto request=workflowRequest(value,"chart_evaluate");
            request["chart"]=value.metadata;
            const bool inverse=args.size()==3&&std::get<std::string>(evaluateArgument(2))=="inverse";
            request["inverse"]=inverse;
            const auto coordinates=value.metadata.at(inverse?"states":"coordinates").get<std::vector<std::string>>();
            const auto bindings=workflowBindings(value,evaluateArgument(1),span,coordinates);
            request["bindings"]=bindings;
            request["point"]=SymbolicJson::array();
            for(const auto& id:value.metadata.at(inverse?"states":"coordinates")) {
                const auto& key=id.get_ref<const std::string&>();
                if(!bindings.contains(key))fail("R2560","Missing chart coordinate: "+symbolicReplaceNames(key,value.names),span);
                request["point"].push_back(bindings.at(key));
            }
            const auto numeric=workflowInvoke(std::move(request),span);
            value.type=Type::SymbolicMatrix;
            return workflowNumbers(value,numeric.at("values"),expression.type,span);
        }
        if(n=="symcode"||n=="symsolve") {
            if(n=="symsolve")return workflowSolve(expression,value,depth);
            const auto name=args.size()==2?std::get<std::string>(evaluateArgument(1)):"symbolic_rhs";
            auto lowered=workflowCode(value,name,span);
            if(!language::analyse(lowered.text).ok())fail("R2560","Generated source did not pass the language checker.",span);
            return Value(std::move(lowered.text));
        }
        if(n=="symtext")return Value(symbolicPlain(value));
        if(n=="symlatex")return Value(workflowRender(value,span,false).latex);
        if(n=="symzero") {
            const auto statuses=workflowInvoke(workflowRequest(value,"zero"),span).at("status");
            bool allProved=true;
            for(const auto& status:statuses) {
                if(status=="disproved")return Value(std::string("disproved"));
                allProved=allProved&&status=="proved";
            }
            return Value(std::string(allProved?"proved":"unknown"));
        }
        if(n=="symnumeric") {
            if(value.type==Type::SymbolicMatrix&&value.complex)
                fail("R2560","Select individual entries before converting a complex symbolic matrix to binary64.",span);
            auto request=workflowRequest(value,"numeric");
            auto bindings=args.size()>1?workflowBindings(value,evaluateArgument(1),span):SymbolicJson::object();
            request["bindings"]=bindings;
            const auto response=workflowInvoke(std::move(request),span);
            return workflowNumbers(value,response.at("values"),expression.type,span,bindings);
        }

        std::string operation=n.starts_with("sym")?n.substr(3):n;
        if(operation=="assume") {
            const auto condition=lift(1);
            workflowMerge(value,condition);
            value.conditions.push_back({{"relation",std::get<std::string>(evaluateArgument(2))},{"expression",condition.entries.at(0)}});
            return Value(workflowStore(std::move(value),span));
        }
        if(operation!="simplify"&&operation!="diff"&&operation!="expand"&&operation!="factor"&&operation!="collect"&&
            operation!="subs"&&operation!="jacobian"&&operation!="linsolve"&&operation!="compose")return {};
        auto request=workflowRequest(value,operation);
        if(operation=="diff"||operation=="collect"||operation=="subs")request["variable"]=workflowVariable(*args[1],value,depth);
        if(operation=="subs") {
            const auto replacement=lift(2);
            workflowMerge(value,replacement);
            request["replacement_conditions"]=replacement.conditions;
            request["substitutions"]={{request.at("variable").get<std::string>(),replacement.entries.at(0)}};
        }
        if(operation=="compose") {
            const auto formals=lift(1);
            const auto actuals=lift(2);
            const auto names=workflowSymbols(formals,span);
            if(names.size()!=actuals.entries.size())fail("R2560","Substitution lists must have the same number of entries.",span);
            operation="subs";request["action"]=operation;request["substitutions"]=SymbolicJson::object();
            for(std::size_t i=0;i<names.size();++i)request["substitutions"][names[i]]=actuals.entries[i];
            workflowMerge(value,actuals);
            request["replacement_conditions"]=actuals.conditions;
        }
        if(operation=="jacobian") {
            if(args.size()==1)request["variables"]=value.metadata.at("states");
            else {
                const auto variables=lift(1);
                request["variables"]=workflowSymbols(variables,span);
                workflowMerge(value,variables);
            }
        }
        if(operation=="linsolve") {
            const auto rhs=lift(1);
            if(value.rows!=value.columns||value.rows!=rhs.rows)fail("R2560","Symbolic solve requires a square matrix and matching right-hand side rows.",span);
            request["matrix"]=value.entries;
            request["rows"]=value.rows;
            request["columns"]=value.columns;
            request["rhs"]=rhs.entries;
            request["rhs_columns"]=rhs.columns;
            workflowMerge(value,rhs);
        }
        request["names"]=value.names;
        if(operation!="subs")request["conditions"]=value.conditions;
        const auto response=workflowInvoke(std::move(request),span);
        workflowApply(value,response);
        if(operation=="diff"||operation=="subs") {
            value.metadata.erase("ordered");
            value.metadata.erase("operand_name");
        }
        if(operation=="jacobian"||operation=="linsolve") {
            value.type=Type::SymbolicMatrix;
            value.rows=response.at("rows").get<std::size_t>();value.columns=response.at("columns").get<std::size_t>();
            value.metadata=SymbolicJson::object();value.algebra={};value.gamma.clear();
        }
        return Value(workflowStore(std::move(value),span,false));
    }

    OutputEvent workflowRender(const SymbolicData& value,SourceSpan span,bool includeSource=true) {
        if(fractionalEquations(value))return renderFractionalEquations(value,span,includeSource);
        OutputEvent event;
        event.kind=OutputEvent::Kind::Mathematics;
        event.span=span;
        if(value.entries.empty()&&value.metadata.contains("advanced_value_state")) {
            event.text=value.metadata.at("advanced_value_state")=="empty"?
                "Empty mathematical result.":"This report has no native expression. Inspect the advanced result.";
            return event;
        }
        auto request=workflowRequest(value,"latex");
        const bool model=value.type==Type::SymbolicModel;
        const bool chart=value.type==Type::SymbolicChart;
        const bool element=value.type==Type::SymbolicElement;
        if(chart)request["entries"]=value.metadata.at("forward");
        if(model) {
            request["labels"]=value.metadata.at("states");
            request["labels"].push_back(value.metadata.at("time"));
        }
        if(element) {
            const auto basis=value.algebra?value.algebra->basis():std::vector<std::string>{"1","i","j","k","ell"};
            if(basis.size()!=value.entries.size())
                fail("R2560","The symbolic element has incomplete basis coordinates.",span);
            // Display-only factors let the scalar renderer group each central
            // coefficient with its basis label. The value remains untouched.
            const std::vector<double> unit=value.algebra?value.algebra->unit():std::vector<double>{1,0,0,0,0};
            const bool unitIsBasis=unit.size()==basis.size()&&std::count(unit.begin(),unit.end(),1.0)==1&&
                std::count(unit.begin(),unit.end(),0.0)+1==static_cast<std::ptrdiff_t>(unit.size());
            for(std::size_t i=0;i<basis.size();++i) {
                if((unitIsBasis&&unit[i]==1.0)||value.entries[i]=="0")continue;
                const auto id="z"+symbolicIdentifier();
                request["names"][id]=basis[i];
                request["entries"][i]="("+value.entries[i]+")*"+id;
            }
        }
        const auto rendered=workflowInvoke(std::move(request),span);
        const auto formulas=rendered.at("latex").get<std::vector<std::string>>();
        const auto plain=rendered.at("plain").get<std::vector<std::string>>();
        if(element) {
            const auto sum=[](const std::vector<std::string>& terms) {
                std::string result;
                for(const auto& term:terms) {
                    if(term=="0")continue;
                    if(result.empty()){result=term;continue;}
                    const auto signLength=term.starts_with('-')?1u:term.starts_with("−")?sizeof("−")-1:0u;
                    if(signLength)result+=" "+term.substr(0,signLength)+" "+term.substr(signLength);
                    else result+=" + "+term;
                }
                return result.empty()?std::string("0"):result;
            };
            event.text=sum(plain);
            event.latex=sum(formulas);
        } else {
            event.text=symbolicValueText(value,plain,true);
        }
        if(value.approximate)event.text+="\n[Contains approximate coefficients]";
        if(value.type==Type::Symbolic||language::precisionScalarType(value.type))event.latex=formulas.at(0);
        else if(value.type==Type::SymbolicEquation)event.latex=formulas.at(0)+" = "+formulas.at(1);
        else if(model||chart) {
            event.latex="\\begin{aligned}";
            const auto clock=model?rendered.at("label_latex").back().get<std::string>():std::string();
            for(std::size_t i=0;i<formulas.size();++i) {
                if(i)event.latex+="\\\\";
                if(model) {
                    const auto state=rendered.at("label_latex").at(i).get<std::string>();
                    event.latex+="\\frac{\\mathrm{d}"+state+"}{\\mathrm{d}"+clock+"}";
                } else {
                    const auto index=std::to_string(i+1);
                    event.latex+="x_{"+index+"}";
                    event.text+="\nx_"+index+" = "+plain.at(i);
                }
                event.latex+=" &= "+formulas[i];
            }
            event.latex+="\\end{aligned}";
        } else if(value.type==Type::SymbolicMatrix) {
            event.latex="\\begin{bmatrix}";
            for(std::size_t i=0;i<formulas.size();++i) {
                if(i)event.latex+=value.columns&&i%value.columns==0?"\\\\":" & ";
                event.latex+=formulas[i];
            }
            event.latex+="\\end{bmatrix}";
        }
        if(!value.conditions.empty()) {
            std::string details,tex="\\begin{aligned}";
            for(std::size_t i=0;i<value.conditions.size();++i) {
                const auto relation=value.conditions.at(i).at("relation").get<std::string>();
                if(i){details+='\n';tex+="\\\\";}
                details+=rendered.at("condition_plain").at(i).get<std::string>();
                tex+=rendered.at("condition_latex").at(i).get<std::string>();
                if(relation=="positive"){details+=" > 0";tex+=" &> 0";}
                else if(relation=="nonnegative"){details+=" ≥ 0";tex+=" &\\geq 0";}
                else if(relation=="branch"){details+=" ∉ (−∞, 0]";tex+=" &\\notin \\left(-\\infty,0\\right]";}
                else {details+=" ≠ 0";tex+=" &\\neq 0";}
            }
            tex+="\\end{aligned}";
            event.views.push_back({"Domain conditions",details,{},std::move(tex)});
            event.text+="\nDomain conditions:\n"+details;
        }
        if(value.metadata.contains("trajectory_verification")) {
            auto candidate=workflowRequest(value,"plain");
            candidate["entries"]=value.metadata.at("candidate");
            const auto proposed=workflowInvoke(std::move(candidate),span).at("plain").get<std::vector<std::string>>();
            const auto time=value.metadata.at("trajectory_time").get<std::string>();
            std::string details="Candidate at "+symbolicReplaceNames(time,value.names)+" = [";
            for(std::size_t j=0;j<proposed.size();++j) {
                if(j) details+=", ";
                details+=proposed[j];
            }
            details+="]\n";
            const auto status=value.metadata.at("trajectory_verification").get<std::string>();
            if(status=="proved") details+="The candidate has exact zero residual.";
            else if(status=="conditional") details+="The candidate has exact zero residual on the retained domain.";
            else if(status=="disproved") details+="A nonzero residual disproves this candidate.";
            else details+="The residual evidence is unresolved.";
            event.views.push_back({"Trajectory verification",details,{},{}});
            event.text+="\nTrajectory verification\n"+details;
        }
        if(includeSource)event.source=workflowSource(value,span);
        if(includeSource&&options_.worksheetNumericPreviews&&!value.approximate&&value.entries.size()<=36&&
           value.conditions.size()<=32&&event.text.size()<=4096&&options_.maxOperations-result_.operations>=8192) {
            try {
                if(auto numeric=workflowNumericIfClosed(value,span,32768)) {
                    auto preview=workflowNumericResult(*numeric,span);
                    event.numericApproximation=std::move(preview.text);
                    event.numericApproximationLatex=std::move(preview.latex);
                }
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                // The optional preview must not change a successful exact display.
            }
        }
        if(value.type==Type::SymbolicElement&&value.metadata.contains("ordered"))
            event.views.push_back({"Ordered algebra expression",
                orderedStructureText(value.metadata.at("ordered"),value.names),event.source,{}});
        return event;
    }

    void emitSymbolic(const SymbolicData& value,SourceSpan span,std::string label) {
        emitMathEvent(workflowRender(value,span),std::move(label));
    }

    void emitMathEvent(OutputEvent event, std::string label) {
        event.label=std::move(label);
        const auto span=event.span;
        const auto plain=outputEventLine(event);
        auto bytes=plain.size()+event.source.size()+event.latex.size()+1;
        for(const auto& detail:event.views)bytes+=detail.title.size()+detail.text.size()+detail.source.size()+detail.latex.size();
        if(bytes>options_.maxOutputBytes||outputBytes_>options_.maxOutputBytes-bytes)
            fail("R1005","Mathematics display exceeds the configured output byte budget.",span);
        const auto previewBytes=event.numericApproximation.size()+event.numericApproximationLatex.size();
        if(previewBytes<=options_.maxOutputBytes-outputBytes_-bytes)bytes+=previewBytes;
        else {
            event.numericApproximation.clear();
            event.numericApproximationLatex.clear();
        }
        chargeTaskOutput(bytes,event.span);
        outputBytes_+=bytes;
        result_.output.push_back(plain);
        result_.outputEvents.push_back(std::move(event));
    }
