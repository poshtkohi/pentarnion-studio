    static std::string orderedStructureText(const SymbolicJson& entry,const std::map<std::string,std::string>& names,
                                            unsigned depth=0) {
        if(depth>32 || !entry.is_object())return "?";
        if(entry.value("kind",std::string{})=="binary")
            return "("+orderedStructureText(entry.at("left"),names,depth+1)+")"+
                entry.at("operation").get<std::string>()+"("+
                orderedStructureText(entry.at("right"),names,depth+1)+")";
        if(const auto label=entry.value("label",std::string{});!label.empty())return label;
        const auto entries=entry.value("entries",std::vector<std::string>{});
        if(entry.value("kind",std::string{})=="scalar"&&entries.size()==1)
            return symbolicReplaceNames(entries.front(),names);
        std::string text="[";
        for(const auto& coefficient:entries) {
            if(text.size()>1)text+="; ";
            text+=symbolicReplaceNames(coefficient,names);
        }
        return text+"]";
    }

    // Copy Source uses public constructors so the pasted result is checked
    // and evaluated through the same path as an ordinary .p program.
    std::string workflowSource(const SymbolicData& value,SourceSpan span) {
        using Texts=std::vector<std::string>;
        const auto strings=[](const SymbolicJson& object,const char* key) {
            return object.value(key,Texts{});
        };
        const auto conditions=[](const SymbolicJson& object,const char* key) {
            return object.value(key,SymbolicJson::array());
        };
        const auto text=[](const SymbolicJson& object,const char* key) {
            return object.value(key,std::string{});
        };
        const auto quote=[](std::string_view input) { return SymbolicJson(std::string(input)).dump(); };
        if(language::precisionScalarType(value.type)) {
            const std::string typeName(language::typeName(value.type));
            std::string constructor=typeName+"("+quote(value.entries.at(0));
            if(language::pointScalarType(value.type))
                constructor+=", "+std::to_string(value.metadata.at("point_precision_digits").get<I>())+
                    ", "+quote(value.metadata.at("point_rounding").get<std::string>());
            return typeName+" precision_value = "+constructor+");\nprecision_value\n";
        }
        Texts expressions=value.entries;
        if(value.type==Type::SymbolicElement&&value.metadata.contains("ordered")) {
            std::function<void(const SymbolicJson&,unsigned)> collect=[&](const auto& node,unsigned depth) {
                if(depth>32)fail("R2560","Ordered algebra source exceeds its copy limit.",span);
                if(node.value("kind",std::string{})=="binary") {
                    collect(node.at("left"),depth+1);
                    collect(node.at("right"),depth+1);
                } else {
                    const auto coefficients=strings(node,"entries");
                    expressions.insert(expressions.end(),coefficients.begin(),coefficients.end());
                }
            };
            collect(value.metadata.at("ordered"),0);
        }
        std::set<std::string> identifiers;
        const auto collectConditions=[&](const SymbolicJson& list) {
            for(const auto& item:list)expressions.push_back(text(item,"expression"));
        };
        const auto collectRoles=[&](const SymbolicJson& metadata) {
            for(const auto key:{"states","coordinates","parameters","original_states"})
                for(const auto& identifier:strings(metadata,key))identifiers.insert(identifier);
            if(const auto time=text(metadata,"time");!time.empty())identifiers.insert(time);
        };
        const auto collectChart=[&](const SymbolicJson& chart) {
            collectRoles(chart);
            for(const auto key:{"forward","inverse","gram"}) {
                const auto entries=strings(chart,key);
                expressions.insert(expressions.end(),entries.begin(),entries.end());
            }
            collectConditions(conditions(chart,"domain"));
            collectConditions(conditions(chart,"inverse_domain"));
        };
        collectConditions(value.conditions);
        if(!value.gamma.empty())expressions.push_back(value.gamma);
        const bool transformed=value.type==Type::SymbolicModel&&value.metadata.contains("chart")&&
            value.metadata.contains("original_states")&&value.metadata.contains("original_rhs");
        if(value.type==Type::SymbolicModel) {
            collectRoles(value.metadata);
            if(transformed) {
                const auto entries=strings(value.metadata,"original_rhs");
                expressions.insert(expressions.end(),entries.begin(),entries.end());
                collectChart(value.metadata.at("chart"));
                if(const auto rate=text(value.metadata,"clock_rate");!rate.empty())expressions.push_back(rate);
                collectConditions(conditions(value.metadata,"pivot_conditions"));
            }
        }
        if(value.type==Type::SymbolicChart)collectChart(value.metadata);
        if(fractionalEquations(value)) {
            collectRoles(value.metadata);
            const auto initial=strings(value.metadata,"initial_coordinates");
            expressions.insert(expressions.end(),initial.begin(),initial.end());
        }
        // Declarations include every free symbol in the result and conditions,
        // plus required state symbols even when their derivative is constant.
        auto request=workflowRequest(value,"variables");
        request["conditions"]=SymbolicJson::array();
        for(std::size_t first=0;first<expressions.size();first+=256) {
            const auto stop=std::min(expressions.size(),first+256);
            request["entries"]=Texts(expressions.begin()+static_cast<std::ptrdiff_t>(first),
                                     expressions.begin()+static_cast<std::ptrdiff_t>(stop));
            for(const auto& identifier:workflowInvoke(request,span).at("variables").get<Texts>())
                identifiers.insert(identifier);
        }
        std::set<std::string> used;
        std::map<std::string,std::string> aliases;
        const std::set<std::string> scalarTokens{
            "I","pi","sin","cos","tan","exp","log","ln","sinh","cosh","tanh","sqrt",
            "asin","acos","atan","atan2","asinh","acosh","atanh","abs","approx","sign"};
        const auto uniqueName=[&](std::string preferred) {
            const auto base=validSavedName(preferred)&&!scalarTokens.contains(preferred)?preferred:"copied_symbol";
            auto candidate=base;
            for(std::size_t index=2;!used.insert(candidate).second;++index)
                candidate=base+"_"+std::to_string(index);
            return candidate;
        };
        Texts declarations;
        for(const auto& identifier:identifiers) {
            const auto label=value.names.find(identifier);
            auto name=uniqueName(label==value.names.end()?identifier:label->second);
            declarations.push_back(name);
            aliases.emplace(identifier,std::move(name));
        }
        const auto complexAnchor=value.complex?uniqueName("copied_complex_domain"):std::string{};
        if(value.complex)declarations.push_back(complexAnchor);
        std::string source;
        if(!declarations.empty()) {
            source+="syms";
            for(const auto& name:declarations)source+=" "+name;
            source+=value.complex?" complex;\n":" real;\n";
        }
        const auto scalar=[&](std::string_view entry) {
            auto expression=symbolicReplaceNames(entry,aliases);
            // This retains the domain of constant-only complex results and
            // approximation provenance even after a cancellation to zero.
            if(value.complex)expression="("+expression+")+0*"+complexAnchor;
            if(value.approximate)expression="("+expression+")+0*approx(1)";
            return "symexact("+quote(expression)+")";
        };
        const auto matrix=[&](const Texts& entries,std::size_t columns) {
            std::string result="[";
            for(std::size_t i=0;i<entries.size();++i) {
                if(i)result+=columns&&i%columns==0?"; ":", ";
                result+=scalar(entries[i]);
            }
            return result+"]";
        };
        const auto symbolList=[&](const Texts& ids) {
            std::string result="[";
            for(std::size_t i=0;i<ids.size();++i) {
                if(i)result+="; ";
                result+=aliases.at(ids[i]);
            }
            return result+"]";
        };
        const auto declare=[&](std::string_view type,const std::string& name,const std::string& expression,bool echo=false) {
            source+=std::string(type)+" "+name+" = "+expression+(echo?"\n":";\n");
        };
        const auto apply=[&](const std::string& name,const SymbolicJson& list) {
            for(const auto& item:list)
                source+=name+" = symassume("+name+", "+scalar(text(item,"expression"))+", "+
                    quote(text(item,"relation"))+");\n";
        };
        const auto element=[&](const std::string& coefficients) {
            auto result="symfromcomponents("+coefficients;
            if(value.algebra) {
                const auto original=value.algebra->sourceJson();
                result+=", "+quote(original.empty()?value.algebra->json():original);
            }
            else if(!value.gamma.empty())result+=", options(gamma="+scalar(value.gamma)+")";
            return result+")";
        };
        const auto domain=[&](const SymbolicJson& list) {
            std::map<std::string,Texts> grouped;
            for(const auto& item:list)grouped[text(item,"relation")].push_back(text(item,"expression"));
            std::string result="options(";
            bool first=true;
            for(const auto& [relation,entries]:grouped) {
                if(!first)result+=", ";
                result+=relation+"="+matrix(entries,1);
                first=false;
            }
            return result+")";
        };
        const auto coordinateChart=[&](const SymbolicJson& chart) {
            const auto coordinates=strings(chart,"coordinates");
            auto states=strings(chart,"states");
            if(states.empty())states=coordinates;
            auto kind=text(chart,"kind");
            if(kind.empty())kind="custom";
            auto settings="options(coordinates="+symbolList(coordinates);
            if(const auto clock=text(chart,"time");!clock.empty())settings+=", time="+aliases.at(clock);
            if(const auto radius=text(chart,"radius");!radius.empty())settings+=", radius="+quote(radius);
            if(const auto gram=strings(chart,"gram");!gram.empty())settings+=", gram="+matrix(gram,coordinates.size());
            if(chart.value("assume_spd",false))settings+=", assume_spd=1";
            if(kind=="custom") {
                settings+=", forward="+matrix(strings(chart,"forward"),1);
                if(const auto inverse=strings(chart,"inverse");!inverse.empty())settings+=", inverse="+matrix(inverse,1);
                if(const auto branch=text(chart,"branch");!branch.empty())settings+=", branch="+quote(branch);
            }
            if(const auto restrictions=conditions(chart,"domain");!restrictions.empty())
                settings+=", domain="+domain(restrictions);
            if(const auto inverseRestrictions=conditions(chart,"inverse_domain");!inverseRestrictions.empty())
                settings+=", inverse_domain="+domain(inverseRestrictions);
            return "symcoords("+symbolList(states)+", "+quote(kind)+", "+settings+"))";
        };
        const auto result=uniqueName("copied_result");
        if(fractionalEquations(value)) {
            const auto metadata=value.metadata;
            const auto rhs=uniqueName("copied_rhs");
            declare("symbolic_matrix",rhs,matrix(value.entries,1));
            apply(rhs,value.conditions);
            const auto time=aliases.at(text(metadata,"time"));
            const auto states=symbolList(strings(metadata,"states"));
            auto initial=matrix(strings(metadata,"initial_coordinates"),1);
            auto settings="options(alpha="+quote(text(metadata,"alpha"))+", t0="+quote(text(metadata,"lower_terminal"));
            if(const auto original=text(metadata,"original_source");!original.empty()) {
                auto visible=original;
                for(char& c:visible)if(c=='\r'||c=='\n'||c=='\t')c=' ';
                settings+=", original_source="+quote(visible);
            }
            declare("record",result,"fdemodel("+rhs+", "+states+", "+time+", "+initial+", "+settings+"))");
            source+="mathdisplay("+result+");\n";
            return source;
        }
        if(value.type==Type::SymbolicModel) {
            const auto states=strings(value.metadata,transformed?"original_states":"states");
            const auto rhs=transformed?strings(value.metadata,"original_rhs"):value.entries;
            const auto physicalTime=text(value.metadata,"physical_time");
            const auto clock=physicalTime.empty()?text(value.metadata,"time"):physicalTime;
            const auto rhsName=uniqueName("copied_rhs");
            const bool singleAlgebra=value.algebra||!value.gamma.empty();
            declare(singleAlgebra?"symbolic_element":"symbolic_matrix",rhsName,
                    singleAlgebra?element(matrix(rhs,1)):matrix(rhs,1));
            if(!transformed)apply(rhsName,value.conditions);
            const auto model="symode("+rhsName+", "+symbolList(states)+", "+aliases.at(clock)+")";
            if(transformed) {
                const auto original=uniqueName("copied_original");
                const auto chart=uniqueName("copied_chart");
                declare("symbolic_model",original,model);
                declare("symbolic_chart",chart,coordinateChart(value.metadata.at("chart")));
                auto transformedSource="symtransform("+original+", "+chart;
                if(!physicalTime.empty())
                    transformedSource+=", options(clock_rate="+scalar(text(value.metadata,"clock_rate"))+
                        ", time="+aliases.at(text(value.metadata,"time"))+")";
                declare("symbolic_model",result,transformedSource+")");
                apply(result,value.conditions);
                source+=result+"\n";
            } else declare("symbolic_model",result,model,true);
            return source;
        }
        if(value.type==Type::SymbolicChart) {
            declare("symbolic_chart",result,coordinateChart(value.metadata),true);
            return source;
        }

        std::string type="symbolic", expression;
        if(value.type==Type::SymbolicMatrix) {
            type="symbolic_matrix";
            expression=matrix(value.entries,value.columns);
        } else if(value.type==Type::SymbolicElement) {
            type="symbolic_element";
            expression=element(matrix(value.entries,1));
            if(value.metadata.contains("ordered")) {
                std::function<std::string(const SymbolicJson&)> reproduce=[&](const auto& node) {
                    const auto kind=text(node,"kind");
                    if(kind=="binary") {
                        const auto op=text(node,"operation");
                        if(op!="+"&&op!="-"&&op!="*"&&op!="/"&&op!="^")
                            fail("R2560","Invalid ordered algebra operator.",span);
                        const auto left=reproduce(node.at("left"));
                        const auto right=op=="^"?strings(node.at("right"),"entries").at(0):reproduce(node.at("right"));
                        return "("+left+")"+op+"("+right+")";
                    }
                    const auto coefficients=strings(node,"entries");
                    return kind=="scalar"?scalar(coefficients.at(0)):element(matrix(coefficients,1));
                };
                expression=reproduce(value.metadata.at("ordered"));
            }
        } else if(value.type==Type::SymbolicEquation) {
            type="symbolic_equation";
            expression="symeq("+scalar(value.entries.at(0))+", "+scalar(value.entries.at(1))+")";
        } else expression=scalar(value.entries.at(0));
        declare(type,result,expression,value.conditions.empty());
        if(!value.conditions.empty()) {
            apply(result,value.conditions);
            source+=result+"\n";
        }
        return source;
    }

