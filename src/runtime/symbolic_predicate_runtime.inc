    static const algebra::universal::Property& conditionalAlgebraProperty(
            const algebra::universal::Definition& definition,std::string_view name) {
        const auto& properties=definition.properties();
        if(name=="unital")return properties.unital;
        if(name=="commutative")return properties.commutative;
        if(name=="associative")return properties.associative;
        if(name=="alternative")return properties.alternative;
        if(name=="power_associative")return properties.powerAssociative;
        if(name=="conjugation")return properties.conjugation;
        if(name=="positive_metric")return properties.positiveMetric;
        if(name=="division")return properties.division;
        throw std::logic_error("Invalid checked algebra property name.");
    }

    static std::optional<bool> exactConditionalProperty(
            const algebra::universal::Definition& definition,const algebra::universal::Property& property) {
        using algebra::universal::Evidence;
        if(property.evidence==Evidence::ProvedExact)return property.value;
        // A failed identity over an exact coefficient field has an exact
        // counterexample. A floating check cannot establish that verdict.
        if(property.evidence==Evidence::Failed&&
           (definition.coefficientDomain()=="rational"||definition.coefficientDomain()=="quadratic"))return false;
        return {};
    }

    struct ConditionalRecord {
        SymbolicJson tree;
        std::map<std::string,std::string> names;
        std::string text;
    };

    ConditionalRecord readConditionalRecord(const Value& value,const char* format,SourceSpan span) {
        const auto* fields=recordFields(value);
        if(!fields||!fields->contains("format")||!fields->contains("data")||!fields->contains("text"))
            fail("R2560","Expected a symbolic condition or piecewise record.",span);
        const auto* marker=std::get_if<std::string>(&fields->at("format"));
        const auto* payload=std::get_if<std::string>(&fields->at("data"));
        const auto* description=std::get_if<std::string>(&fields->at("text"));
        if(!marker||*marker!=format||!payload||!description)
            fail("R2560",std::string("Expected a ")+format+" record.",span);
        if(payload->size()>symbolic::predicate::maximumBytes||description->size()>symbolic::predicate::maximumBytes)
            fail("R1005","Symbolic conditional record exceeds 256 KiB.",span);
        try {
            auto parsed=SymbolicJson::parse(*payload,[](int depth,SymbolicJson::parse_event_t,SymbolicJson&){
                if(depth>40)throw std::length_error("Conditional record JSON depth exceeds its allowance.");
                return true;
            });
            auto names=parsed.at("names").get<std::map<std::string,std::string>>();
            if(names.size()>symbolic::predicate::maximumNames)
                fail("R1005","Symbolic conditional record has more than 128 named symbols.",span);
            return {std::move(parsed.at("tree")),std::move(names),*description};
        } catch(const SymbolicJson::exception&) {
            fail("R2560","Invalid symbolic conditional record payload.",span);
        } catch(const std::length_error& error) {
            fail("R1005",error.what(),span);
        }
    }

    Value writeConditionalRecord(ConditionalRecord record,const char* format,
                                 const char* treeField,const char* validation,SourceSpan span) {
        if(record.names.size()>symbolic::predicate::maximumNames)
            fail("R1005","Symbolic conditional record has more than 128 named symbols.",span);
        auto payload=SymbolicJson{{"tree",record.tree},{"names",record.names}}.dump();
        if(payload.size()>symbolic::predicate::maximumBytes||record.text.size()>symbolic::predicate::maximumBytes)
            fail("R1005","Symbolic conditional record exceeds 256 KiB.",span);
        (void)workflowInvoke({{"action",validation},{treeField,std::move(record.tree)}},span);
        return makeRecord({{"format",std::string(format)},{"data",std::move(payload)},
                           {"text",std::move(record.text)}},span);
    }

    std::string conditionalBindingId(const std::map<std::string,std::string>& names,
                                    const std::string& label,SourceSpan span) {
        std::optional<std::string> matched;
        for(const auto& [id,name]:names)if(name==label) {
            if(matched)fail("R2560","A conditional binding name matches multiple independent symbols.",span);
            matched=id;
        }
        if(!matched)fail("R2560","The conditional record has no symbol named "+label+'.',span);
        return *matched;
    }

    SymbolicJson conditionalBindingValue(const Value& value,SourceSpan span) {
        if(const auto* exact=std::get_if<I>(&value))return *exact;
        if(const auto* stored=std::get_if<double>(&value))return *stored;
        if(const auto* exactText=std::get_if<std::string>(&value))return *exactText;
        const auto data=workflowLiftValue(value,span);
        if(data.type!=Type::Symbolic||data.complex||data.approximate||!data.conditions.empty()||data.entries.size()!=1)
            fail("R2560","Use closed exact real scalars or ordinary real values for conditional bindings.",span);
        return data.entries.front();
    }

    SymbolicJson conditionalBindings(const std::map<std::string,std::string>& names,
                                     const Value& input,SourceSpan span) {
        const auto* fields=recordFields(input);
        if(!fields||fields->size()>symbolic::predicate::maximumNames)
            fail("R2560","Symbolic conditional bindings require a names-and-values options record.",span);
        SymbolicJson bindings=SymbolicJson::object();
        for(const auto& [label,value]:*fields)
            bindings[conditionalBindingId(names,label,span)]=conditionalBindingValue(value,span);
        return bindings;
    }

    SymbolicJson conditionalBoxSettings(const std::map<std::string,std::string>& names,
                                         const Value& input,SourceSpan span) {
        const auto* settings=recordFields(input);
        if(!settings||!settings->contains("box"))fail("R2560","Supply options(box=...) for finite-box feasibility.",span);
        SymbolicJson request=SymbolicJson::object();
        for(const auto& [key,setting]:*settings) {
            if(key=="max_boxes"||key=="max_depth") {
                request[key]=integer(setting,span);
                continue;
            }
            if(key!="box")fail("R2560","Unknown finite-box feasibility option: "+key,span);
            const auto* coordinates=recordFields(setting);
            if(!coordinates||coordinates->empty()||coordinates->size()>4)
                fail("R2560","Supply box bounds for each of one to four free symbols.",span);
            auto& box=request["box"]=SymbolicJson::object();
            for(const auto& [label,axis]:*coordinates) {
                const auto* bounds=recordFields(axis);
                if(!bounds||bounds->size()!=2||!bounds->contains("lower")||!bounds->contains("upper"))
                    fail("R2560","Each box coordinate needs options(lower=...,upper=...).",span);
                box[conditionalBindingId(names,label,span)]=SymbolicJson::array({
                    conditionalBindingValue(bounds->at("lower"),span),
                    conditionalBindingValue(bounds->at("upper"),span)});
            }
        }
        return request;
    }

    SymbolicJson conditionalProjectionSettings(ConditionalRecord& record,
                                                const std::map<std::string,Value>& options,SourceSpan span) {
        if(options.contains("parameter")==options.contains("parameters"))
            fail("R2560","Supply parameter=x or a vector parameters=[x;y] for projection.",span);
        const auto coordinate=[&](const Value& value) {
            const auto data=workflowLiftValue(value,span);
            if(data.complex||data.approximate||!data.conditions.empty())
                fail("R2560","Quantification requires declared exact real coordinates.",span);
            const auto id=workflowBareSymbol(data,span);
            record.names.insert(data.names.begin(),data.names.end());
            return id;
        };
        const auto quantifier=[&](const std::map<std::string,Value>& axis)->SymbolicJson {
            if(axis.contains("exists")&&!axis.contains("forall"))
                return {{"kind","exists"},{"variable",coordinate(axis.at("exists"))}};
            if(axis.contains("forall")&&!axis.contains("exists"))
                return {{"kind","forall"},{"variable",coordinate(axis.at("forall"))}};
            fail("R2560","Give exactly one exists or forall declaration per quantified coordinate.",span);
        };
        std::vector<std::string> parameters;
        if(options.contains("parameter"))parameters.push_back(coordinate(options.at("parameter")));
        else {
            const auto data=workflowLiftValue(options.at("parameters"),span);
            if(data.type!=Type::SymbolicMatrix||data.complex||data.approximate||!data.conditions.empty()||
               data.entries.size()!=2||(data.rows>1&&data.columns>1))
                fail("R2560","Use a two-coordinate exact real symbolic vector for the parameter plane.",span);
            parameters=workflowSymbols(data,span);
            record.names.insert(data.names.begin(),data.names.end());
        }
        auto prefix=SymbolicJson::array();
        if(options.size()==2)prefix.push_back(quantifier(options));
        else if(options.size()==3&&options.contains("outer")&&options.contains("inner")) {
            for(const auto* key:{"outer","inner"}) {
                const auto* declaration=recordFields(options.at(key));
                if(!declaration||declaration->size()!=1)
                    fail("R2560","Use nested options(exists=y) or options(forall=y) to declare each quantified coordinate.",span);
                prefix.push_back(quantifier(*declaration));
            }
        } else fail("R2560","Use options(parameter=x,exists=y), options(parameter=x,forall=y) or ordered outer and inner declarations.",span);
        if(parameters.size()+prefix.size()>3)
            fail("R2560","Use only one quantified coordinate with two free parameters.",span);
        std::set<std::string> seen(parameters.begin(),parameters.end());
        for(const auto& axis:prefix)
            if(!seen.insert(axis.at("variable").get<std::string>()).second)
                fail("R2560","The free and quantified coordinates must be distinct.",span);
        return {{"projection",{{"parameters",std::move(parameters)},{"prefix",std::move(prefix)}}}};
    }

    std::string conditionalRegionText(const SymbolicJson& result,
                                      const std::map<std::string,std::string>& names) {
        const auto found=result.find("regions");
        if(found==result.end())return {};
        if(result.value("parameter_dimension",1)==2) {
            const auto complete=result.value("region_connectivity_complete",false);
            return std::to_string(found->size())+
                (complete?" connected components. Exact cells in data.":" proved connected pieces. Global connectivity unresolved.");
        }
        const auto boundary=[&](const SymbolicJson& point,std::string_view infinity) {
            if(point.is_null())return std::string(infinity);
            if(point.contains("sample"))return point.at("sample").get<std::string>();
            return "root("+symbolicReplaceNames(point.at("polynomial").get<std::string>(),names)+
                ", ["+point.at("lower").get<std::string>()+", "+point.at("upper").get<std::string>()+"])";
        };
        std::string description;
        for(const auto& region:*found) {
            if(!description.empty())description+=" U ";
            const auto lower=boundary(region.at("lower"),"-inf");
            if(region.at("kind")=="point")description+='{'+lower+'}';
            else description+=(region.at("lower_closed")==true?"[":"(")+lower+", "+
                boundary(region.at("upper"),"+inf")+(region.at("upper_closed")==true?"]":")");
        }
        return description.empty()?"{}":description;
    }

    SymbolicJson conditionalSlot(const SymbolicData& data,SourceSpan span) {
        if(data.type!=Type::Symbolic||data.complex||data.approximate||data.entries.size()!=1)
            fail("R2560","Symbolic conditional operands currently require exact real scalars.",span);
        auto canonical=workflowStore(data,span);
        if(canonical->approximate)
            fail("R2560","Symbolic conditional operands currently require exact real scalars.",span);
        return {{"entry",canonical->entries.front()},{"guards",canonical->conditions}};
    }

    std::optional<Value> conditionalWorkflow(const Expr& expression,std::size_t depth) {
        const auto& name=expression.text;
        if(name!="sympredicate"&&name!="symtruth"&&name!="sympiecewise"&&name!="symselect"&&name!="symfeasible")return {};
        const auto span=expression.span;
        const auto& args=expression.children;
        using namespace symbolic::predicate;
        const auto evaluated=[&](std::size_t index){return evaluate(*args.at(index),depth+1);};
        const auto lifted=[&](std::size_t index){return workflowLift(*args.at(index),depth+1);};
        if(name=="sympredicate") {
            const auto operation=std::get<std::string>(evaluated(0));
            ConditionalRecord record;
            record.tree={{"op",operation}};
            if(relation(operation)) {
                auto left=lifted(1);
                if(args.size()==3) {
                    const auto right=lifted(2);
                    if(left.type!=Type::Symbolic||right.type!=Type::Symbolic||
                       left.entries.size()!=1||right.entries.size()!=1)
                        fail("R2560","A symbolic comparison takes scalar operands.",span);
                    workflowMerge(left,right);
                    left.entries={workflowOperation("-",left.entries.front(),right.entries.front())};
                }
                record.tree["slot"]=conditionalSlot(left,span);
                record.names=left.names;
                const auto relationText=operation=="eq"?" = ":operation=="ne"?" != ":operation=="lt"?" < ":
                    operation=="le"?" <= ":operation=="gt"?" > ":" >= ";
                record.text=symbolicReplaceNames(record.tree.at("slot").at("entry").get<std::string>(),record.names)+relationText+"0";
            } else if(operation=="defined") {
                const auto value=lifted(1);
                record.tree["slot"]=conditionalSlot(value,span);
                record.names=value.names;
                record.text="defined("+symbolicReplaceNames(
                    record.tree.at("slot").at("entry").get<std::string>(),record.names)+')';
            } else if(operation=="algebra_property") {
                const auto value=evaluated(1);
                const auto property=std::get<std::string>(evaluated(2));
                UniversalDefinition definition;
                if(args[1]->type==Type::SymbolicElement)definition=workflowLiftValue(value,span).algebra;
                else definition=universalDefinitionValue(value,span);
                if(!definition)fail("R2560","An algebra property requires an immutable algebra definition.",span);
                const auto& proof=conditionalAlgebraProperty(*definition,property);
                const auto truth=exactConditionalProperty(*definition,proof);
                const auto* evidence=!truth?"unproved":proof.evidence==algebra::universal::Evidence::ProvedExact?
                    "proved_exact":"exact_counterexample";
                record.tree.update(SymbolicJson{{"property",property},{"algebra_hash",definition->hash()},
                    {"truth",truth?(*truth?"true":"false"):"unknown"},{"evidence",evidence},{"detail",proof.detail}});
                record.text=definition->name()+" property "+property;
            } else if(operation=="algebra_property_family") {
                const auto table=lifted(1);
                const auto parameter=lifted(2);
                const auto id=workflowBareSymbol(parameter,span);
                if(table.type!=Type::SymbolicMatrix||table.complex||table.approximate||parameter.complex||
                   parameter.approximate||table.rows<1||table.rows>5||table.columns!=table.rows*table.rows)
                    fail("R2560","Use an exact real d-by-d² multiplication table with 1 to 5 basis vectors and a declared real parameter.",span);
                const auto property=std::get<std::string>(evaluated(3));
                auto request=workflowRequest(table,"symbolic_algebra_property_family");
                request["dimension"]=table.rows;
                request["parameter"]=id;
                request["property"]=property;
                record.tree=workflowInvoke(std::move(request),span).at("condition");
                record.names=table.names;
                record.names.insert(parameter.names.begin(),parameter.names.end());
                record.text="The table family in "+record.names.at(id)+" is "+property+" when "+
                    symbolicReplaceNames(record.tree.at("slot").at("entry").get<std::string>(),record.names)+" = 0";
            } else if(operation=="not") {
                auto operand=readConditionalRecord(evaluated(1),conditionFormat,span);
                record.tree["operand"]=std::move(operand.tree);
                record.names=std::move(operand.names);
                record.text="not ("+operand.text+')';
            } else {
                record.tree["operands"]=SymbolicJson::array();
                for(std::size_t i=1;i<args.size();++i) {
                    auto operand=readConditionalRecord(evaluated(i),conditionFormat,span);
                    record.tree["operands"].push_back(std::move(operand.tree));
                    record.names.insert(operand.names.begin(),operand.names.end());
                    if(i>1)record.text+=" "+operation+" ";
                    record.text+='('+operand.text+')';
                }
            }
            return writeConditionalRecord(std::move(record),conditionFormat,"condition","symbolic_condition_validate",span);
        }
        if(name=="sympiecewise") {
            ConditionalRecord piecewise;
            piecewise.tree={{"branches",SymbolicJson::array()}};
            const bool hasOtherwise=args.size()%2!=0;
            const auto pairs=args.size()/2;
            for(std::size_t i=0;i<pairs;++i) {
                auto condition=readConditionalRecord(evaluated(2*i),conditionFormat,span);
                const auto data=lifted(2*i+1);
                auto value=conditionalSlot(data,span);
                piecewise.tree["branches"].push_back({{"condition",std::move(condition.tree)},{"value",value}});
                piecewise.names.insert(condition.names.begin(),condition.names.end());
                piecewise.names.insert(data.names.begin(),data.names.end());
                piecewise.text+=symbolicReplaceNames(value.at("entry").get<std::string>(),data.names)+
                    " when "+condition.text+'\n';
            }
            if(hasOtherwise) {
                const auto data=lifted(args.size()-1);
                auto value=conditionalSlot(data,span);
                piecewise.names.insert(data.names.begin(),data.names.end());
                piecewise.text+=symbolicReplaceNames(value.at("entry").get<std::string>(),data.names)+" otherwise";
                piecewise.tree["otherwise"]=std::move(value);
            }
            return writeConditionalRecord(std::move(piecewise),piecewiseFormat,"piecewise","symbolic_piecewise_validate",span);
        }
        const bool selecting=name=="symselect";
        auto record=readConditionalRecord(evaluated(0),selecting?piecewiseFormat:conditionFormat,span);
        auto bindings=args.size()>=2?conditionalBindings(record.names,evaluated(1),span):SymbolicJson::object();
        if(name=="symfeasible") {
            SymbolicJson request={{"action","symbolic_condition_feasibility"},{"condition",record.tree},{"bindings",bindings}};
            if(args.size()==3) {
                const auto settings=evaluated(2);
                const auto* fields=recordFields(settings);
                const bool quantified=fields&&(fields->contains("parameter")||fields->contains("parameters")||fields->contains("exists")||
                    fields->contains("forall")||fields->contains("outer")||fields->contains("inner"));
                if(quantified)request.update(conditionalProjectionSettings(record,*fields,span));
                else request.update(conditionalBoxSettings(record.names,settings,span));
            }
            auto result=workflowInvoke(std::move(request),span);
            result["condition"]=std::move(record.tree);
            result["bindings"]=std::move(bindings);
            result["names"]=record.names;
            const auto status=result.at("status").get<std::string>();
            const auto id=result.at("variable").get<std::string>();
            const auto found=record.names.find(id);
            const auto label=found==record.names.end()?id:found->second;
            const auto& witnessData=result.at("witness");
            const auto witnessKind=witnessData.value("kind",std::string("none"));
            std::string witness;
            if(witnessKind=="closed") witness="Closed condition is true.";
            else if(witnessKind=="rational") witness=label+" = "+witnessData.at("sample").get<std::string>();
            else if(witnessKind=="rational_tuple") {
                for(const auto& [symbol,value]:witnessData.at("assignment").items()) {
                    const auto named=record.names.find(symbol);
                    if(!witness.empty())witness+=", ";
                    witness+=(named==record.names.end()?symbol:named->second)+" = "+value.get<std::string>();
                }
            } else if(witnessKind=="isolated_algebraic_tuple") {
                const auto polynomial=symbolicReplaceNames(witnessData.at("polynomial").get<std::string>(),record.names);
                witness=label+" is the unique root of "+polynomial+" in ("+
                    witnessData.at("lower").get<std::string>()+", "+witnessData.at("upper").get<std::string>()+").";
                for(const auto& [symbol,value]:witnessData.at("coordinate_polynomials").items()) {
                    if(symbol==id)continue;
                    const auto named=record.names.find(symbol);
                    witness+=" "+(named==record.names.end()?symbol:named->second)+" = "+
                        symbolicReplaceNames(value.get<std::string>(),record.names)+".";
                }
            } else if(witnessKind=="separable_tuple") {
                witness="Exact component witnesses retained in the proof data for ";
                std::string listed;
                for(const auto& symbol:result.at("variables")) {
                    const auto id=symbol.get<std::string>();
                    const auto named=record.names.find(id);
                    if(!listed.empty())listed+=", ";
                    listed+=(named==record.names.end()?id:named->second);
                }
                witness+=listed+".";
            } else if(witnessKind=="bivariate_algebraic_tuple"||witnessKind=="trivariate_algebraic_tuple") {
                for(const auto& [symbol,coordinate]:witnessData.at("coordinates").items()) {
                    const auto named=record.names.find(symbol);
                    const auto& name=named==record.names.end()?symbol:named->second;
                    if(!witness.empty())witness+=". ";
                    if(coordinate.contains("sample")) {
                        witness+=name+" = "+coordinate.at("sample").get<std::string>();
                    } else {
                        const auto polynomial=symbolicReplaceNames(coordinate.at("polynomial").get<std::string>(),record.names);
                        witness+=name+" is the unique root of "+polynomial+" in ("+
                            coordinate.at("lower").get<std::string>()+", "+coordinate.at("upper").get<std::string>()+")";
                    }
                }
                witness+=".";
            } else if(witnessKind=="isolated_real_root") {
                const auto polynomial=symbolicReplaceNames(result.at("polynomial").get<std::string>(),record.names);
                witness=label+" is the unique root of "+polynomial+" in ("+
                    witnessData.at("lower").get<std::string>()+", "+witnessData.at("upper").get<std::string>()+").";
            }
            const auto diagnostic=result.at("diagnostic").get<std::string>();
            const auto contradictionText=result.at("evidence")=="exact_undefined_box"?diagnostic:
                result.contains("domain")?std::string("No admissible assignment satisfies the condition in the supplied box."):
                std::string("No admissible real assignment satisfies the condition.");
            const auto text=status=="feasible"?"Feasible. "+witness:
                status=="contradictory"?contradictionText:"Feasibility is unknown. "+diagnostic;
            std::vector<double> samples;
            const auto plot=result.find("region_samples");
            const auto parameterDimension=result.value("parameter_dimension",I(0));
            const std::size_t columns=parameterDimension==2?3:2;
            if(plot!=result.end())
                for(const auto& row:*plot)
                    for(std::size_t column=0;column<columns;++column)
                        samples.push_back(row.at(column).get<double>());
            auto plotMatrix=numericResult(samples,samples.size()/columns,columns,1,span);
            return makeRecord({{"status",status},{"execution",result.at("execution").get<std::string>()},
                {"evidence",result.at("evidence").get<std::string>()},{"coverage",result.at("coverage").get<std::string>()},
                {"diagnostic",diagnostic},{"variable",label},{"witness_kind",witnessKind},{"witness",std::move(witness)},
                {"cells",result.value("cartesian_cell_count",I(result.at("cells").size()))},{"satisfying_cells",result.at("satisfying_cells").get<I>()},
                {"undefined_cells",result.at("undefined_cells").get<I>()},
                {"unresolved_cells",result.at("unresolved_cells").get<I>()},{"text",text},{"data",result.dump()},
                {"projection_complete",I(result.value("projection_complete",false))},{"region_count",result.value("region_count",I(0))},
                {"parameter_dimension",parameterDimension},
                {"region_connectivity_complete",I(result.value("region_connectivity_complete",false))},
                {"regions",conditionalRegionText(result,record.names)},{"region_samples",std::move(plotMatrix)}},span);
        }
        const auto result=workflowInvoke({{"action",selecting?"symbolic_piecewise_select":"symbolic_condition_truth"},
            {selecting?"piecewise":"condition",std::move(record.tree)},{"bindings",std::move(bindings)}},span);
        if(!selecting)return Value(result.at("truth").get<std::string>());
        const auto hasValue=result.at("has_value").get<bool>();
        SymbolicData data;
        if(hasValue) {
            data.entries={result.at("entry").get<std::string>()};
            data.names=std::move(record.names);
        } else {
            data.columns=0;
            data.metadata["advanced_value_state"]="unavailable";
        }
        return makeRecord({{"status",result.at("status").get<std::string>()},
                           {"branch",result.at("branch").get<I>()},{"has_value",I(hasValue)},
                           {"value",workflowStore(std::move(data),span,false)}},span);
    }

