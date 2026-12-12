    static bool fractionalEquations(const SymbolicData& value) {
        return value.type==Type::SymbolicMatrix && value.metadata.value("fractional_operator",std::string{})=="caputo" &&
               value.columns==1 && value.metadata.value("states",std::vector<std::string>{}).size()==value.rows;
    }

    void validateFractionalEquations(const SymbolicData& value,SourceSpan span) {
        const auto& metadata=value.metadata;
        if(!fractionalEquations(value)||value.complex||metadata.value("fractional_version",0)!=1||
           value.rows==0||value.rows>64||value.entries.size()!=value.rows||
           !metadata.contains("initial_coordinates")||!metadata.at("initial_coordinates").is_array()||
           metadata.at("initial_coordinates").size()!=value.rows||
           !metadata.contains("alpha")||!metadata.at("alpha").is_string()||
           !metadata.contains("lower_terminal")||!metadata.at("lower_terminal").is_string()||
           !metadata.contains("time")||!metadata.at("time").is_string())
            fail("R2560","Malformed common-order Caputo model descriptor.",span);
        const auto& states=metadata.at("states");
        std::set<std::string> ids;
        const auto clock=metadata.at("time").get<std::string>();
        if(!value.names.contains(clock))fail("R2560","The Caputo clock has no declared identity.",span);
        for(const auto& state:states) {
            const auto id=state.get<std::string>();
            if(!value.names.contains(id)||id==clock||!ids.insert(id).second)
                fail("R2560","Caputo state coordinates and clock must be distinct declared symbols.",span);
        }
        for(const auto& entry:metadata.at("initial_coordinates"))
            if(!entry.is_string())fail("R2560","Malformed Caputo initial coordinate.",span);
        auto request=workflowRequest(value,"caputo_parameters");
        request["entries"]=SymbolicJson::array({metadata.at("alpha"),metadata.at("lower_terminal")});
        request["conditions"]=SymbolicJson::array();
        (void)workflowInvoke(std::move(request),span);
        if(metadata.contains("original")&&(!metadata.at("original").is_array()||metadata.at("original").size()>64))
            fail("R2560","Malformed original Caputo equation presentation.",span);
    }

    SymbolicData fractionalModelData(const Value& descriptor,SourceSpan span) {
        const auto* fields=recordFields(descriptor);
        if(!fields||!fields->contains("caputo_descriptor")||!fields->contains("format")||!fields->contains("operator")||
           !fields->contains("equations")||!fields->contains("initial")||
           !fields->contains("alpha")||!fields->contains("lower_terminal"))
            fail("R2560","Expected a versioned Caputo model from fdemodel.",span);
        const auto* marker=std::get_if<std::string>(&fields->at("caputo_descriptor"));
        const auto* format=std::get_if<std::string>(&fields->at("format"));
        const auto* op=std::get_if<std::string>(&fields->at("operator"));
        const auto* alpha=std::get_if<std::string>(&fields->at("alpha"));
        const auto* lower=std::get_if<std::string>(&fields->at("lower_terminal"));
        const auto* equations=std::get_if<SymbolicValue>(&fields->at("equations"));
        if(!marker||*marker!="common_order"||!format||*format!="PentarnionCaputoProblem-v1"||
           !op||*op!="caputo"||!alpha||!lower||
           !equations||!*equations)
            fail("R2560","Invalid version, operator or missing equation data in the Caputo descriptor.",span);
        validateFractionalEquations(**equations,span);
        const auto& metadata=(*equations)->metadata;
        if(metadata.at("alpha")!=*alpha||metadata.at("lower_terminal")!=*lower)
            fail("R2560","Caputo operator fields disagree with the checked equations.",span);
        WorkflowPrecision initialPolicy;
        const auto initial=fractionalInitial(fields->at("initial"),initialPolicy,span);
        if(initial.entries!=metadata.at("initial_coordinates").get<std::vector<std::string>>()||
           initial.complex||!initial.conditions.empty())
            fail("R2560","Caputo initial data disagree with the checked equation descriptor.",span);
        auto result=**equations;
        result.type=Type::SymbolicModel; // Private coordinate lowering, never emitted as a public ODE.
        return result;
    }

    static const Expr& fractionalUngroup(const Expr& expression) {
        auto* current=&expression;
        while(current->kind==ExprKind::Group)current=current->children.at(0).get();
        return *current;
    }

    static std::optional<std::string> fractionalLiteral(const Expr& expression) {
        const auto& inner=fractionalUngroup(expression);
        if(inner.kind==ExprKind::RealLiteral||inner.kind==ExprKind::IntegerLiteral)
            return inner.text;
        if(inner.kind==ExprKind::Unary&&(inner.text=="+"||inner.text=="-")) {
            const auto& operand=fractionalUngroup(*inner.children.at(0));
            if(operand.kind==ExprKind::RealLiteral||operand.kind==ExprKind::IntegerLiteral)
                return inner.text+operand.text;
        }
        return {};
    }

    SymbolicData fractionalScalar(const Value& input,SourceSpan span,const Expr* original=nullptr) {
        if(original) {
            if(auto text=fractionalLiteral(*original)) {
                SymbolicData value;
                value.entries={std::move(*text)};
                return value;
            }
        }
        SymbolicData value;
        if(const auto* text=std::get_if<std::string>(&input)) {
            value.entries={*text};
        } else value=workflowLiftValue(input,span);
        if(value.type!=Type::Symbolic||value.complex||!value.conditions.empty()||value.entries.size()!=1)
            fail("R2560","Caputo order and lower terminal need one fixed real scalar each.",span);
        return value;
    }

    SymbolicData fractionalInitial(const Value& value,WorkflowPrecision& precision,SourceSpan span) {
        if(const auto* tensor=std::get_if<TensorValue>(&value)) {
            if(!*tensor||(*tensor)->shape.size()!=1||!language::precisionScalarType((*tensor)->entryType)||
               language::complexPrecisionType((*tensor)->entryType))
                fail("R2560","Fractional initial precision tensors need real coordinates and rank one.",span);
            SymbolicData result;
            result.type=Type::SymbolicMatrix;
            result.rows=(*tensor)->shape.front();
            for(const auto& item:(*tensor)->precisionValues) {
                tick(span);
                workflowInheritPrecision(precision,*item);
                workflowMerge(result,*item);
                result.entries.push_back(item->entries.at(0));
            }
            return result;
        }
        auto result=std::holds_alternative<std::string>(value)?fractionalScalar(value,span):workflowLiftValue(value,span);
        workflowInheritPrecision(precision,result);
        return result;
    }

    static std::string fractionalLabel(std::string_view name) {
        if(name=="ell")return "\\ell";
        if(name=="pi")return "\\pi";
        if(name.size()==1&&std::isalpha(static_cast<unsigned char>(name.front())))return std::string(name);
        std::string result="\\mathrm{";
        for(const char c:name) {
            if(c=='_')result+="\\_";
            else if(std::isalnum(static_cast<unsigned char>(c)))result+=c;
        }
        return result+"}";
    }

    std::string fractionalOriginalLatex(const Expr& expression,std::size_t depth,SourceSpan span) {
        if(depth>80)fail("R1005","Original fractional RHS exceeds its presentation depth.",span);
        tick(span);
        using Kind=ExprKind;
        switch(expression.kind) {
        case Kind::Group:
            return "\\left("+fractionalOriginalLatex(*expression.children.at(0),depth+1,span)+"\\right)";
        case Kind::Reference:
            return fractionalLabel(expression.text);
        case Kind::IntegerLiteral:case Kind::RealLiteral: {
            const auto exponent=expression.text.find_first_of("eE");
            return exponent==std::string::npos?expression.text:
                expression.text.substr(0,exponent)+"\\times 10^{"+expression.text.substr(exponent+1)+"}";
        }
        case Kind::Member:
            return fractionalOriginalLatex(*expression.children.at(0),depth+1,span)+"."+fractionalLabel(expression.text);
        case Kind::Unary: {
            const auto operand=fractionalOriginalLatex(*expression.children.at(0),depth+1,span);
            return expression.text+operand;
        }
        case Kind::Binary: {
            const auto& a=*expression.children.at(0);
            const auto& b=*expression.children.at(1);
            auto left=fractionalOriginalLatex(a,depth+1,span);
            auto right=fractionalOriginalLatex(b,depth+1,span);
            const auto& operation=expression.text;
            if(operation=="/")return "\\frac{"+left+"}{"+right+"}";
            if(operation=="^")return "{"+left+"}^{"+right+"}";
            if(operation=="*") {
                // Group nodes reproduce explicit parentheses. Nested ungrouped
                // products also need brackets to make their ordering unambiguous.
                if(a.kind==Kind::Binary)left="\\left("+left+"\\right)";
                if(b.kind==Kind::Binary)right="\\left("+right+"\\right)";
                return left+"\\,\\cdot\\,"+right;
            }
            if(operation=="-"&&b.kind==Kind::Binary&&b.text=="+")
                right="\\left("+right+"\\right)";
            return left+" "+operation+" "+right;
        }
        case Kind::Call:case Kind::PentConstructor: {
            auto result=fractionalLabel(expression.kind==Kind::Call?expression.text:"pentarnion")+"\\left(";
            for(std::size_t i=0;i<expression.children.size();++i) {
                if(i)result+=",\\,";
                result+=fractionalOriginalLatex(*expression.children[i],depth+1,span);
            }
            return result+"\\right)";
        }
        default:
            return "\\text{expanded in coordinate equations}";
        }
    }

    Value makeFractionalModel(const Expr& expression,std::size_t depth) {
        const auto span=expression.span;
        const auto& arguments=expression.children;
        const auto count=arguments.size();
        if(count!=3&&count!=5)
            fail("R2560","Use fdemodel(typed_model,initial,options) or fdemodel(rhs,states,time,initial,options).",span);
        const auto supplied=evaluate(*arguments.back(),depth+1);
        const auto* options=recordFields(supplied);
        if(!options||!options->contains("alpha")||!options->contains("t0"))
            fail("R2560","A Caputo descriptor requires options(alpha=...,t0=...).",span);
        for(const auto& [key,item]:*options) {
            (void)item;
            if(key!="alpha"&&key!="t0"&&key!="original_source")
                fail("R2560","Unknown Caputo model option: "+key,span);
        }

        auto call=expression;
        call.children.resize(count==3?1:3);
        auto model=workflowModel(call,depth);
        if(model.complex||model.rows==0||model.rows>64)
            fail("R2560","Use real-coordinate Caputo equations with between one and 64 scalar coordinates.",span);
        const auto& properties=fractionalUngroup(*arguments.back());
        const auto originalOption=[&](std::string_view name)->const Expr* {
            if(properties.kind!=ExprKind::Call||properties.text!="options")return nullptr;
            const auto position=std::ranges::find(properties.argumentNames,name);
            return position==properties.argumentNames.end()?nullptr:
                properties.children.at(static_cast<std::size_t>(position-properties.argumentNames.begin())).get();
        };
        auto alpha=fractionalScalar(options->at("alpha"),span,originalOption("alpha"));
        auto lower=fractionalScalar(options->at("t0"),span,originalOption("t0"));
        auto fixed=workflowRequest(model,"caputo_parameters");
        fixed["entries"]={alpha.entries.front(),lower.entries.front()};
        fixed["conditions"]=SymbolicJson::array();
        const auto parameters=workflowInvoke(std::move(fixed),span).at("entries").get<std::vector<std::string>>();

        const auto& initialNode=*arguments[count-2];
        const auto initialValue=evaluate(initialNode,depth+1);
        WorkflowPrecision precision;
        auto initial=fractionalInitial(initialValue,precision,span);
        if(initial.complex||initial.entries.size()!=model.rows||
           (initial.rows>1&&initial.columns>1)||!initial.conditions.empty())
            fail("R2560","Supply one defined real initial value per Caputo coordinate.",span);
        const auto initialNames=workflowInvoke(workflowRequest(initial,"variables"),span).at("variables");
        if(!initialNames.empty())fail("R2560","Caputo initial coordinates must be closed numerical values.",span);
        if(model.metadata.value("parameters",std::vector<std::string>{}).empty()) {
            const auto free=workflowInvoke(workflowRequest(model,"variables"),span).at("variables").get<std::vector<std::string>>();
            const auto states=model.metadata.at("states").get<std::vector<std::string>>();
            const auto clock=model.metadata.at("time").get<std::string>();
            std::vector<std::string> inferred;
            for(const auto& id:free)if(id!=clock&&std::ranges::find(states,id)==states.end())inferred.push_back(id);
            model.metadata["parameters"]=inferred;
        }

        SymbolicJson original=SymbolicJson::array(),descriptors=SymbolicJson::array();
        std::string originalSource;
        if(count==3) {
            const auto typed=evaluate(*arguments[0],depth+1);
            const auto* handle=std::get_if<ModelValue>(&typed);
            if(!handle||!handle->definition)fail("R2560","A typed Caputo model needs a declared ODE RHS.",span);
            const auto& definition=*handle->definition;
            if(const auto* suppliedElement=std::get_if<UniversalElement>(&initialValue)) {
                const auto& states=definition.states;
                if(states.size()!=1||states.front().type!=Type::Element||!states.front().schema||
                   !states.front().schema->algebra||
                   states.front().schema->algebra->hash()!=suppliedElement->definition()->hash())
                    fail("R2560","The Caputo initial element uses a different immutable algebra.",span);
            }
            if(const auto* suppliedPentarnion=std::get_if<P>(&initialValue)) {
                if(definition.states.size()!=1||definition.states.front().type!=Type::Pentarnion||
                   suppliedPentarnion->context().gamma()!=context_.gamma())
                    fail("R2560","The Caputo initial element uses a different active Pentarnion context.",span);
            }
            const auto* source=definition.origin&&definition.origin->source?definition.origin->source.get():nullptr;
            const auto slice=[&](SourceSpan region)->std::string {
                if(!source||region.offset>source->size()||region.length>source->size()-region.offset)
                    return {};
                if(region.length>64'000)fail("R1005","Original typed fractional source exceeds its copy limit.",span);
                return source->substr(region.offset,region.length);
            };
            originalSource=slice(definition.span);
            const auto descriptor=[&](const language::OdeVariable& variable) {
                SymbolicJson out={{"name",variable.name},{"type",language::typeName(variable.type)},
                                  {"width",language::coordinateWidth(variable.type,variable.schema)}};
                if(variable.type==Type::Element&&variable.schema&&variable.schema->algebra) {
                    out["algebra_hash"]=variable.schema->algebra->hash();
                    out["basis"]=variable.schema->algebra->basis();
                } else if(variable.type==Type::Pentarnion) {
                    out["algebra_id"]="A_gamma_v1";
                    out["gamma"]=workflowGamma();
                    out["basis"]={"1","i","j","k","ell"};
                }
                return out;
            };
            for(std::size_t i=0;i<definition.states.size();++i) {
                const auto& state=definition.states[i];
                const auto& rhs=*definition.derivatives.at(i);
                original.push_back({{"state",state.name},{"plain",slice(rhs.span)},
                                    {"latex",fractionalOriginalLatex(rhs,0,span)}});
                descriptors.push_back(descriptor(state));
            }
            SymbolicJson parameterGroups=SymbolicJson::array();
            for(const auto& parameter:definition.parameters)parameterGroups.push_back(descriptor(parameter));
            model.metadata["parameter_descriptors"]=std::move(parameterGroups);
        }
        if(const auto it=options->find("original_source");it!=options->end()) {
            const auto* source=std::get_if<std::string>(&it->second);
            if(count==3||!source||source->size()>64'000)
                fail("R2560","Only an expanded Caputo model may carry a bounded display-only original source.",span);
            originalSource=*source;
        }
        model.type=Type::SymbolicMatrix;
        model.metadata["fractional_operator"]="caputo";
        model.metadata["fractional_version"]=1;
        model.metadata["alpha"]=parameters[0];
        model.metadata["lower_terminal"]=parameters[1];
        model.metadata["initial_coordinates"]=initial.entries;
        model.metadata["initial_approximate"]=initial.approximate;
        model.metadata["initial_digits"]=precision.digits;
        WorkflowPrecision operatorPrecision;
        workflowInheritPrecision(operatorPrecision,alpha);
        workflowInheritPrecision(operatorPrecision,lower);
        model.metadata["operator_digits"]=operatorPrecision.digits;
        model.metadata["original"]=std::move(original);
        model.metadata["original_source"]=originalSource;
        model.metadata["state_descriptors"]=std::move(descriptors);
        validateFractionalEquations(model,span);
        const auto dimension=static_cast<I>(model.rows);
        return makeRecord({{"caputo_descriptor",std::string("common_order")},
                           {"format",std::string("PentarnionCaputoProblem-v1")},
                           {"operator",std::string("caputo")},{"alpha",parameters[0]},
                           {"lower_terminal",parameters[1]},{"initial",initialValue},
                           {"equations",workflowStore(std::move(model),span)},{"coordinate_count",dimension},
                           {"original_source",originalSource}},span);
    }

    Value formalCaputo(const Expr& expression,std::size_t depth) {
        const auto span=expression.span;
        const auto& args=expression.children;
        auto value=workflowLift(*args[0],depth+1);
        const auto time=workflowLift(*args[1],depth+1);
        const auto id=workflowBareSymbol(time,span);
        const auto order=fractionalScalar(evaluate(*args[2],depth+1),span,args[2].get());
        const auto lower=fractionalScalar(evaluate(*args[3],depth+1),span,args[3].get());
        if(fractionalEquations(value)||(value.type!=Type::Symbolic&&value.type!=Type::SymbolicMatrix))
            fail("R2560","A formal Caputo derivative requires a scalar expression or coordinate matrix.",span);
        const auto wrap=[&](std::string& entry) {
            entry="caputo(("+entry+"),"+id+",("+order.entries.front()+"),("+lower.entries.front()+"))";
        };
        for(auto& entry:value.entries)wrap(entry);
        workflowMerge(value,time);
        workflowMerge(value,order);
        workflowMerge(value,lower);
        return workflowStore(std::move(value),span);
    }

    OutputEvent renderFractionalEquations(const SymbolicData& value,SourceSpan span,bool includeSource) {
        validateFractionalEquations(value,span);
        const auto& metadata=value.metadata;
        auto request=workflowRequest(value,"latex");
        request["labels"]=metadata.at("states");
        const auto clock=metadata.at("time").get<std::string>();
        request["labels"].push_back(clock);
        for(const auto& init:metadata.at("initial_coordinates"))request["entries"].push_back(init);
        request["entries"].push_back(metadata.at("alpha"));
        request["entries"].push_back(metadata.at("lower_terminal"));
        const auto rendered=workflowInvoke(std::move(request),span);
        const auto tex=rendered.at("latex").get<std::vector<std::string>>();
        const auto plain=rendered.at("plain").get<std::vector<std::string>>();
        const auto labels=rendered.at("label_latex").get<std::vector<std::string>>();
        const auto n=value.rows;
        const auto time=symbolicReplaceNames(clock,value.names);
        const auto& alpha=tex.at(2*n);
        const auto& lower=tex.at(2*n+1);
        const auto derivative="{}^{\\mathrm{C}}D_{"+lower+"}^{"+alpha+"}";
        OutputEvent event;
        event.kind=OutputEvent::Kind::Mathematics;
        event.span=span;
        event.text="Caputo model, alpha="+plain.at(2*n)+", lower terminal="+plain.at(2*n+1);
        event.latex="\\begin{aligned}";
        const auto clockTex=labels.back();
        for(std::size_t i=0;i<n;++i) {
            if(i)event.latex+="\\\\";
            const auto state=symbolicReplaceNames(metadata.at("states").at(i).get<std::string>(),value.names);
            event.text+="\nCaputoD("+state+"("+time+")) = "+plain.at(i);
            event.text+=", "+state+"("+plain.at(2*n+1)+") = "+plain.at(n+i);
            event.latex+=derivative+"\\,"+labels[i]+"\\left("+clockTex+"\\right)&="+tex[i]+
                "\\,,\\quad "+labels[i]+"\\left("+lower+"\\right)="+tex[n+i];
        }
        event.latex+="\\end{aligned}";
        if(const auto original=metadata.find("original");original!=metadata.end()&&!original->empty()) {
            std::string text,math="\\begin{aligned}";
            for(const auto& equation:*original) {
                if(!text.empty()) {text+='\n';math+="\\\\";}
                const auto name=equation.at("state").get<std::string>();
                text+="CaputoD("+name+"("+time+")) = "+equation.at("plain").get<std::string>();
                math+=derivative+"\\,"+fractionalLabel(name)+"\\left("+clockTex+"\\right)&="+
                    equation.at("latex").get<std::string>();
            }
            event.views.push_back({"Original equation",std::move(text),metadata.value("original_source",std::string{}),
                                   math+"\\end{aligned}"});
        } else if(const auto source=metadata.value("original_source",std::string{});!source.empty()) {
            event.views.push_back({"Original source",source,source,{}});
        }
        if(!value.conditions.empty()) {
            std::string text,math="\\begin{aligned}";
            for(std::size_t i=0;i<value.conditions.size();++i) {
                if(i){text+='\n';math+="\\\\";}
                const auto relation=value.conditions.at(i).at("relation").get<std::string>();
                const auto plainRelation=relation=="positive"?" > 0":relation=="nonnegative"?" >= 0":" != 0";
                const auto texRelation=relation=="positive"?"&> 0":relation=="nonnegative"?"&\\geq 0":"&\\neq 0";
                text+=rendered.at("condition_plain").at(i).get<std::string>()+plainRelation;
                math+=rendered.at("condition_latex").at(i).get<std::string>()+texRelation;
            }
            event.views.push_back({"Domain conditions",std::move(text),{},math+"\\end{aligned}"});
        }
        if(value.approximate||metadata.value("initial_approximate",false))
            event.text+="\nContains approximate coefficients or initial values.";
        if(includeSource)event.source=workflowSource(value,span);
        return event;
    }
