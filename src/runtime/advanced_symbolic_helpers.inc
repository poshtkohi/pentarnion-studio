    struct AdvancedInput {
        SymbolicData symbols;
        SymbolicJson descriptions=SymbolicJson::object();
        SymbolicJson conditions=SymbolicJson::array();
    };

    void advancedInputMetadata(AdvancedInput& input,const SymbolicData& value,const SymbolicJson& exported) {
        workflowMerge(input.symbols,value);
        for(const auto& [id,name]:value.names) {
            auto& info=input.descriptions[id];
            const bool real=!value.complex || (info.is_object() && info.at("assumptions").value("real",false));
            info={{"id",id},{"name",name},{"assumptions",real?SymbolicJson{{"real",true}}:SymbolicJson::object()}};
        }
        for(const auto& guard:exported.at("guards"))
            if(std::find(input.conditions.begin(),input.conditions.end(),guard)==input.conditions.end())
                input.conditions.push_back(guard);
    }

    SymbolicJson advanceOperand(const Expr& argument,std::size_t depth,AdvancedInput& input,SourceSpan span) {
        if(argument.kind==ExprKind::TupleLiteral) {
            auto items=SymbolicJson::array();
            for(const auto& item:argument.children)items.push_back(advanceOperand(*item,depth+1,input,span));
            return {{"kind","list"},{"items",std::move(items)}};
        }
        if(argument.type==Type::String) {
            const auto text=std::get<std::string>(evaluate(argument,depth+1));
            return {{"kind","constant"},{"name",text}};
        }
        if(argument.type==Type::Record) {
            const auto value=evaluate(argument,depth+1);
            const auto* fields=recordFields(value);
            if(!fields||!fields->contains("graph")||!fields->contains("data"))
                fail("R2560","Pass options as the final argument. Other record operands must be advanced symbolic reports.",span);
            const auto graph=SymbolicJson::parse(std::get<std::string>(fields->at("graph")));
            const auto metadata=SymbolicJson::parse(std::get<std::string>(fields->at("data")));
            if(graph.is_null())fail("R2560","This advanced report has no mathematical object to reuse.",span);
            for(const auto& symbol:metadata.value("symbols",SymbolicJson::array())) {
                const auto id=symbol.at("id").get<std::string>();
                const auto name=symbol.at("name").get<std::string>();
                if(input.descriptions.contains(id)&&input.descriptions[id].at("name")!=name)
                    fail("R2560","Conflicting advanced symbol identities.",span);
                input.descriptions[id]=symbol;
                input.symbols.names.emplace(id,name);
            }
            for(const auto& guard:metadata.value("conditions",SymbolicJson::array()))
                if(std::find(input.conditions.begin(),input.conditions.end(),guard)==input.conditions.end())
                    input.conditions.push_back(guard);
            input.symbols.complex=input.symbols.complex||metadata.value("domain",std::string{})=="complex";
            return graph;
        }
        const auto value=workflowLift(argument,depth+1);
        const auto exported=workflowInvoke(workflowRequest(value,"graph_export"),span);
        advancedInputMetadata(input,value,exported);
        const auto& graph=exported.at("graph");
        if(value.type==Type::Symbolic)return graph.at(0);
        if(value.type==Type::SymbolicEquation)
            return {{"kind","call"},{"name","eq"},{"args",graph}};
        if(value.type==Type::SymbolicMatrix) {
            auto rows=SymbolicJson::array();
            for(std::size_t row=0;row<value.rows;++row) {
                auto entries=SymbolicJson::array();
                for(std::size_t col=0;col<value.columns;++col)
                    entries.push_back(graph.at(row*value.columns+col));
                rows.push_back(std::move(entries));
            }
            return {{"kind","matrix"},{"rows",std::move(rows)}};
        }
        fail("R2560","Use symcomponents explicitly for provider calculations on algebra-valued expressions.",span);
    }

    SymbolicJson advancedOptions(const std::map<std::string,Value>& fields,SourceSpan span,
                                 bool native, SymbolicData* source=nullptr) {
        auto result=SymbolicJson::object();
        for(const auto& [key,value]:fields) {
            if(native&&(key=="initial"||key=="tolerance")&&source) {
                if(const auto* text=std::get_if<std::string>(&value))
                    result[key]=SymbolicJson::array({*text});
                else {
                    const auto data=workflowLiftValue(value,span);
                    if(data.type!=Type::Symbolic||data.complex||data.approximate||data.entries.size()!=1)
                        fail("R2560","This option requires one exact real scalar: "+key,span);
                    workflowMerge(*source,data);
                    result[key]=data.entries;
                }
            } else if(const auto* s=std::get_if<std::string>(&value))result[key]=*s;
            else if(const auto* n=std::get_if<I>(&value)) {
                if(!native&&key=="cases"&&(*n==0||*n==1))result[key]=*n==1;
                else result[key]=*n;
            }
            else if(const auto* d=std::get_if<double>(&value))result[key]=*d;
            else if(native&&(key=="rhs"||key=="lower"||key=="upper"||key=="lyapunov_p")&&source) {
                const auto data=workflowLiftValue(value,span);
                workflowMerge(*source,data);
                result[key]=data.entries;
            } else fail("R2560","Unsupported advanced option: "+key,span);
        }
        return result;
    }

    SymbolicJson algebraicFieldOptions(const std::map<std::string,Value>* options,SymbolicData& model,
                                       std::string_view operation,std::size_t dimension,SourceSpan span) {
        if(!options||!options->contains("modulus"))
            fail("R2560","Supply exact modulus coefficients in an options record.",span);
        auto settings=SymbolicJson::object();
        for(const auto& [key,value]:*options) {
            if(key=="generator"&&operation=="algebraic_basis_change")continue;
            if(operation=="field_ideal") {
                if(key=="mode"||key=="order") {
                    const auto* name=std::get_if<std::string>(&value);
                    if(!name)fail("R2560","The polynomial mode and monomial order must be text.",span);
                    settings[key]=*name;
                    continue;
                }
                if(key=="prime"||key=="eliminate_count") {
                    const auto* number=std::get_if<I>(&value);
                    if(!number||*number<1)fail("R2560","Use a positive integer for "+key+".",span);
                    settings[key]=*number;
                    continue;
                }
                if(key=="query"||key=="other"||key=="saturator") {
                    const auto data=workflowLiftValue(value,span);
                    if((data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix)||
                       data.approximate||data.complex||data.entries.empty()||
                       (data.rows>1&&data.columns>1)||(key=="saturator"&&data.entries.size()!=1))
                        fail("R2560","Supply an exact symbolic vector or scalar for "+key+".",span);
                    if(key=="saturator")settings[key]=data.entries.front();
                    else settings[key]=data.entries;
                    workflowMerge(model,data);
                    continue;
                }
            }
            if(operation=="algebraic_tensor") {
                if(key=="mode") {
                    const auto* mode=std::get_if<std::string>(&value);
                    if(!mode)fail("R2560","The exact algebraic tensor mode must be text.",span);
                    settings[key]=*mode;
                    continue;
                }
                if(key=="shape"||key=="right_shape"||key=="axes"||key=="right_axes"||key=="right") {
                    const bool shape=key!="right";
                    const auto inputKind=valueType(value);
                    if(shape&&(inputKind==Type::Integer||inputKind==Type::Real||inputKind==Type::RealMatrix||
                               inputKind==Type::IntegerRange||inputKind==Type::RealRange)) {
                        const auto entries=numericVector(value,span,false);
                        if(entries.empty()||entries.size()>8)
                            fail("R2560","An exact algebraic tensor shape or axis list needs one to eight entries.",span);
                        auto integers=SymbolicJson::array();
                        for(const auto entry:entries) {
                            if(!std::isfinite(entry)||entry<1||entry>256||std::floor(entry)!=entry)
                                fail("R2560","An exact algebraic tensor shape or axis entry must be a positive integer.",span);
                            integers.push_back(static_cast<I>(entry));
                        }
                        settings[key]=std::move(integers);
                        continue;
                    }
                    const auto input=workflowLiftValue(value,span);
                    const bool vector=input.type==Type::Symbolic||input.type==Type::SymbolicMatrix;
                    if(!vector||input.complex||input.approximate||input.entries.empty()||
                       (shape?(input.rows>1&&input.columns>1)||!input.names.empty()||!input.conditions.empty():
                              input.columns!=1))
                        fail("R2560","Supply an exact tensor column or a closed shape/axis vector for "+key+".",span);
                    settings[key]=input.entries;
                    if(!shape)workflowMerge(model,input);
                    continue;
                }
            }
            if(operation=="algebraic_system_cases"&&key=="parameter_intervals") {
                const auto box=workflowLiftValue(value,span);
                if(box.type!=Type::SymbolicMatrix||!box.rows||box.rows>4||box.columns!=2||
                   box.complex||box.approximate||!box.conditions.empty())
                    fail("R2560","Supply an exact two-column matrix of open parameter intervals.",span);
                settings[key]=box.entries;
                workflowMerge(model,box);
                continue;
            }
            if((operation=="algebraic_system_cases"&&(key=="parameters"||key=="point"))||
               (operation=="field_ideal"&&key=="parameters")) {
                const auto vector=workflowLiftValue(value,span);
                if((vector.type!=Type::Symbolic&&vector.type!=Type::SymbolicMatrix)||
                   (vector.rows>1&&vector.columns>1)||vector.complex||vector.approximate||vector.entries.empty())
                    fail("R2560","Supply exact real coordinates as a symbolic scalar or vector: "+key,span);
                if(key=="parameters")settings[key]=workflowSymbols(vector,span);
                else settings[key]=vector.entries;
                if(key=="point"&&options->contains("specialization_field")) {
                    settings["point_conditions"]=vector.conditions;
                    model.names.insert(vector.names.begin(),vector.names.end());
                } else workflowMerge(model,vector);
                continue;
            }
            if((key=="target"&&(operation=="algebraic_embed"||operation=="algebraic_compositum"))||
               (key=="specialization_field"&&operation=="algebraic_system_cases")) {
                const auto* target=recordFields(value);
                if(!target||!target->contains("generator"))
                    fail("R2560","Supply "+key+"=options(generator=b,modulus=g[,image=p]).",span);
                auto targetOptions=*target;
                const auto generator=targetOptions.extract("generator");
                const auto image=targetOptions.extract("image");
                SymbolicData targetModel;
                auto field=algebraicFieldOptions(&targetOptions,targetModel,"algebraic_embedding_target",0,span);
                if(targetModel.complex||targetModel.approximate||!targetModel.conditions.empty())
                    fail("R2560","The target modulus and root selector must be unconditional and exact.",span);
                const auto variable=workflowLiftValue(generator.mapped(),span);
                field["generator"]=workflowBareSymbol(variable,span);
                workflowMerge(targetModel,variable);
                if(image) {
                    if(operation=="algebraic_compositum")
                        fail("R2560","Select both roots to construct a compositum without a supplied image.",span);
                    const auto element=workflowLiftValue(image.mapped(),span);
                    if(element.type!=Type::Symbolic||element.complex||element.approximate||
                       !element.conditions.empty()||element.entries.size()!=1)
                        fail("R2560","Supply an unconditional exact scalar for the target generator image.",span);
                    field["image"]=element.entries.front();
                    workflowMerge(targetModel,element);
                }
                workflowMerge(model,targetModel);
                settings[key]=std::move(field);
                continue;
            }
            if(key=="complex_box") {
                const auto box=workflowLiftValue(value,span);
                if(box.type!=Type::SymbolicMatrix||box.rows!=2||box.columns!=2||box.complex||
                   box.approximate||!box.conditions.empty())
                    fail("R2560","Use a closed exact 2 by 2 complex isolating rectangle for complex_box.",span);
                settings[key]=box.entries;
                continue;
            }
            if(key=="lower"||key=="upper") {
                if(const auto* text=std::get_if<std::string>(&value))settings[key]=*text;
                else {
                    const auto limit=workflowLiftValue(value,span);
                    if(limit.type!=Type::Symbolic||limit.entries.size()!=1)
                        fail("R2560","An isolating interval endpoint must be an exact rational scalar.",span);
                    settings[key]=limit.entries.front();
                    workflowMerge(model,limit);
                }
                continue;
            }

            const bool table=operation=="algebraic_table";
            const bool product=symbolic::algebraicTableOperation(operation)&&(key=="left"||key=="right");
            const bool vector=product||(table&&key=="unit")||(key=="rhs"&&(operation=="algebraic_matrix"||operation=="algebraic_system_cases"));
            const bool matrix=table&&(key=="basis"||key=="conjugation"||key=="metric");
            if(key!="modulus"&&!vector&&!matrix)
                fail("R2560","Unsupported algebraic field option: "+key,span);
            const auto data=workflowLiftValue(value,span);
            const auto rows=key=="rhs"?model.rows:dimension;
            if((data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix)||
               data.columns!=(matrix?dimension:1)||(key!="modulus"&&data.rows!=rows))
                fail("R2560","The exact matrix or column vector has the wrong shape for option: "+key,span);
            settings[key]=data.entries;
            workflowMerge(model,data);
        }
        return settings;
    }

    static SymbolicJson advancedStatus(std::string status,std::string diagnostic={}) {
        return {{"status",std::move(status)},{"diagnostic",std::move(diagnostic)}};
    }

    Value makeAdvancedReport(std::string operation,SymbolicJson response,SymbolicData model,
                             symbolic::AdvancedShape shape, SourceSpan span,const SymbolicJson& original={}) {
        const auto state=response.value("status",response.value("execution",std::string("completed")));
        if(state=="cancelled")fail("R1006","Execution cancelled.",span);
        const auto kind=shape==symbolic::AdvancedShape::Element?Type::SymbolicElement:
            shape==symbolic::AdvancedShape::Matrix?Type::SymbolicMatrix:Type::Symbolic;
        model.type=kind;
        if(!response.contains("entries")&&response.contains("symbols")) {
            for(const auto& info:response.at("symbols"))
                model.names.emplace(info.at("id").get<std::string>(),info.at("name").get<std::string>());
        }
        bool materialized=false;
        auto plain=response.value("text",std::string{}),latex=response.value("latex",std::string{});
        if(response.contains("entries")) {
            model.rows=response.value("rows",std::size_t{1});
            model.columns=response.value("columns",std::size_t{1});
            workflowApply(model,response);
            const auto pointDigits=response.value("working_digits",I(0));
            const auto representation=response.value("representation",std::string{});
            const bool complexPoint=representation.starts_with("mpc_");
            if((complexPoint||representation.starts_with("mpfr_"))&&pointDigits>=2&&pointDigits<=1000)
                workflowSetPointPolicy(model,pointDigits,"nearest_even",complexPoint?"mpc":"mpfr");
            materialized=kind==Type::SymbolicMatrix||model.entries.size()==1;
        } else {
            model.entries.clear();
            const auto& graph=response.contains("value")?response.at("value"):SymbolicJson();
            auto entries=SymbolicJson::array();
            const bool usable=state=="completed"||state=="partial";
            if(kind==Type::Symbolic && !graph.is_null() && usable)
                entries.push_back(graph);
            else if(kind!=Type::Symbolic && graph.is_object() && usable) {
                if(graph.value("kind",std::string{})=="matrix") {
                    const auto& rows=graph.at("rows");
                    model.rows=rows.size();
                    model.columns=rows.empty()?0:rows.front().size();
                    for(const auto& row:rows) {
                        if(row.size()!=model.columns)fail("R2560","Provider returned a ragged matrix.",span);
                        for(const auto& entry:row)entries.push_back(entry);
                    }
                } else if(graph.value("kind",std::string{})=="list") {
                    const auto& items=graph.at("items");
                    model.rows=items.size();
                    model.columns=1;
                    entries=items;
                }
            }
            if(kind==Type::SymbolicElement&&entries.size()!=(model.algebra?model.algebra->dimension():5))
                entries.clear();
            if(!entries.empty()) {
                try {
                    auto request=workflowRequest(model,"graph_import");
                    request["graph"]=std::move(entries);
                    request["graph_conditions"]=response.value("conditions",SymbolicJson::array());
                    auto imported=workflowInvoke(std::move(request),span);
                    workflowApply(model,imported);
                    materialized=true;
                } catch(const Failure& error) {
                    if(error.code=="R1006")throw;
                }
            }
        }
        response["domain"]=model.complex?"complex":"real";
        if(materialized&&!model.entries.empty()&&(plain.empty()||latex.empty()||kind==Type::SymbolicElement)) {
            const auto view=workflowRender(model,span,false);
            if(plain.empty()||kind==Type::SymbolicElement)plain=view.text;
            if(latex.empty()||kind==Type::SymbolicElement)latex=view.latex;
        }
        if(materialized&&model.entries.empty()&&plain.empty())plain="Empty mathematical result.";
        if(plain.empty())plain=response.value("diagnostic",state);
        auto provider=response.value("provider",SymbolicJson{{"name","studio_native"},{"version","1"}});
        const auto graph=response.value("value",SymbolicJson());
        const auto guards=response.value("conditions",SymbolicJson::array());
        if(model.entries.empty()) {
            model.metadata["advanced_value_state"]=materialized?"empty":"unavailable";
            if(!materialized&&kind!=Type::SymbolicElement){model.rows=1;model.columns=0;}
            if(!materialized&&kind==Type::SymbolicElement){
                model.rows=model.algebra?model.algebra->dimension():5;
                model.columns=0;
            }
        }
        std::map<std::string,Value> fields{
            {"execution",state},{"representation",response.value("representation",std::string("exact_expression"))},
            {"evidence",response.value("evidence",std::string("unchecked"))},
            {"verification",response.value("verification",std::string("unchecked"))},
            {"coverage",response.value("coverage",std::string("unresolved_cases_remain"))},
            {"diagnostic",response.value("diagnostic",std::string{})},
            {"provider",provider.value("name",std::string{})},{"provider_version",provider.value("version",std::string{})},
            {"operation",operation},{"text",std::move(plain)},{"latex",std::move(latex)},
            {"graph",graph.dump()},{"conditions",guards.dump()},{"data",response.dump()},
            {"input_graph",original.dump()},{"has_value",I(materialized)}
        };
        if(operation=="multilinear_words") {
            for(const auto* key:{"degree","word_count","identity_count","identity_rank","quotient_dimension"})
                fields.emplace(key,response.value(key,I(-1)));
            for(const auto* key:{"permutations","word_labels"})
                fields.emplace(key,response.value(key,std::string{}));
            SymbolicData projection;
            projection.type=Type::SymbolicMatrix;
            const auto matrix=response.find("projection");
            fields.emplace("has_projection",I(matrix!=response.end()));
            if(matrix!=response.end()) {
                projection.rows=matrix->at("rows").get<std::size_t>();
                projection.columns=matrix->at("columns").get<std::size_t>();
                workflowApply(projection,*matrix);
                if(projection.entries.empty())projection.metadata["advanced_value_state"]="empty";
            } else {
                projection.rows=projection.columns=0;
                projection.metadata["advanced_value_state"]="unavailable";
            }
            fields.emplace("projection",workflowStore(std::move(projection),span,false));
        }
        if(symbolic::planarMultiplierOperation(operation)) {
            for(const auto* key:{"degree","basis_count","potential_count"})
                fields.emplace(key,response.value(key,I(-1)));
            SymbolicData potentials;
            potentials.type=Type::SymbolicMatrix;
            potentials.names=model.names;
            if(response.contains("potentials")) {
                const auto& output=response.at("potentials");
                potentials.rows=output.at("rows").get<std::size_t>();
                potentials.columns=output.at("columns").get<std::size_t>();
                workflowApply(potentials,output);
                if(potentials.entries.empty())potentials.metadata["advanced_value_state"]="empty";
            } else {
                potentials.rows=0;
                potentials.columns=0;
                potentials.metadata["advanced_value_state"]="unavailable";
            }
            fields.emplace("potentials",workflowStore(std::move(potentials),span,false));
        }
        if(operation=="certify_planar_hopf") {
            for(const auto* key:{"hopf_certified","cycle_parameter_direction"})
                fields.emplace(key,response.value(key,I(0)));
            for(const auto* key:{"hopf_status","criticality","cycle_stability"})
                fields.emplace(key,response.value(key,std::string("unresolved")));
        }
        if(operation=="search_affine_sdp"||operation=="search_sos") {
            for(const auto* key:{"iterations_used","certificate_rank"})
                fields.emplace(key,response.value(key,I(0)));
            for(const auto* key:{"outcome","certificate_pivots","primal_point","gram_basis"})
                fields.emplace(key,symbolicReplaceNames(response.value(key,std::string{}),model.names));
        }
        if(operation=="search_dynamics_sos") {
            for(const auto* key:{"iterations_used","certificate_rank"})
                fields.emplace(key,response.value(key,I(0)));
            fields.emplace("periodic_exclusion",response.value("periodic_exclusion",std::string("unresolved")));
            for(const auto* key:{"outcome","margin","level","radius"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"barrier","lie_derivative"}) {
                SymbolicData certificate;
                certificate.names=model.names;
                if(const auto item=response.find(key);item!=response.end())
                    workflowApply(certificate,{{"entries",SymbolicJson::array({*item})}});
                else certificate.metadata["advanced_value_state"]="unavailable";
                fields.emplace(key,workflowStore(std::move(certificate),span,false));
            }
            for(const auto* key:{"lyapunov_gram","decay_gram","ball_multiplier_gram"}) {
                SymbolicData gram;
                gram.type=Type::SymbolicMatrix;
                gram.names=model.names;
                std::string basis;
                if(const auto item=response.find(key);item!=response.end()) {
                    workflowApply(gram,*item);
                    basis=symbolicReplaceNames(item->value("basis",SymbolicJson::array()).dump(),model.names);
                } else gram.metadata["advanced_value_state"]="unavailable";
                fields.emplace(std::string(key)+"_basis",std::move(basis));
                fields.emplace(key,workflowStore(std::move(gram),span,false));
            }
        }
        if(operation=="quartic_sos") {
            for(const auto* key:{"coverage_complete","rational_gram"})
                fields.emplace(key,response.value(key,I(0)));
            for(const auto* key:{"sos_status","gram_feasible_kind"})
                fields.emplace(key,response.value(key,std::string("unresolved")));
        }
        if(operation=="affine_sdp_line") {
            for(const auto* key:{"feasible","coverage_complete","has_lower","has_upper","has_optimal_interval"})
                fields.emplace(key,response.value(key,I(0)));
            for(const auto* key:{"feasible_kind","solution_status"})
                fields.emplace(key,response.value(key,std::string("unresolved")));
        }
        if(operation=="certified_history_delay_events") {
            for(const auto* key:{"event_count","unresolved_count","excluded_slab_source_pairs","steps_attempted",
                                 "trajectory_complete","coverage_complete","post_zero_slabs","lag_count"})
                fields.emplace(key,response.value(key,I(0)));
            fields.emplace("proof_report",symbolicReplaceNames(response.value("proof_report",std::string{}),model.names));
        }
        if(operation=="certify_neutral_delay"||operation=="certify_retarded_delay") {
            for(const auto* key:{"trajectory_complete","slab_count","lag_count","failed_attempts","state_count","history_piece_count","dense_expression_count","analytic","symbolic_startup","post_zero_slabs","value_truncated",
                "event_count","event_crossing_count","event_grazing_count","event_jet_count","event_one_sided_count","event_invariants_verified","event_excluded_pairs","event_unresolved_pairs","event_coverage_complete","event_report_truncated"})
                fields.emplace(key,response.value(key,I(0)));
            fields.emplace("proved_until",response.value("proved_until",std::string{}));
            fields.emplace("scope",response.value("scope",std::string{}));
        }
        if(operation=="certified_polynomial_delay_events") {
            for(const auto* key:{"witness_verified","prescribed_history_used","continuation_used","lag_count","branch_pattern_count","neutral_witness"})
                fields.emplace(key,response.value(key,I(0)));
        }
        if(operation=="certified_delay_events"||operation=="certified_polynomial_delay_events") {
            fields.emplace("scope",response.value("scope",std::string{}));
            for(const auto* key:{"event_count","continuous_contact_count","ordering_groups","overlap_groups","invalid_lag_count"})
                fields.emplace(key,response.value(key,I(-1)));
        }
        if(operation=="geodesic_field") {
            for(const auto* key:{"state_count","metric_speed_verified"})
                fields.emplace(key,response.value(key,I(0)));
            fields.emplace("speed_squared",symbolicReplaceNames(response.value("speed_squared",std::string{}),model.names));
        }
        if(operation=="discover_polynomial_connections"||operation=="certify_generalized_hopf"||operation=="certify_double_hopf"||
           operation=="certify_directional_escape") {
            fields.emplace("outcome",response.value("outcome",std::string{}));
            const bool connection=operation=="discover_polynomial_connections";
            const bool doubleHopf=operation=="certify_double_hopf";
            const bool hopf=doubleHopf||operation=="certify_generalized_hopf";
            const std::vector<const char*> integers=connection?std::vector<const char*>{"connection_count","axis"}:
                hopf?std::vector<const char*>{"hopf_certified","transverse_dimension"}:
                std::vector<const char*>{"invariant_box_verified","clock_power","failed_face"};
            for(const auto* name:integers)fields.emplace(name,response.value(name,I(0)));
            if(connection) {
                fields.emplace("connection_type",response.value("connection_type",std::string{}));
                fields.emplace("connections",response.value("connections",SymbolicJson::array()).dump());
            } else if(doubleHopf) {
                fields.emplace("torus_stability",response.value("torus_stability",std::string{}));
            } else if(hopf) {
                for(const auto* name:{"stable_branch","unstable_branch"})fields.emplace(name,response.value(name,std::string{}));
            } else {
                for(const auto* name:{"chart_rhs","face_certificates"})
                    fields.emplace(name,response.value(name,SymbolicJson::array()).dump());
            }
            const std::vector<const char*> matrices=doubleHopf?std::vector<const char*>{"modal_frequencies_squared",
                "torus_radial_jacobian","pure_mode_transition_parameters"}:
                hopf?std::vector<const char*>{"switch_parameters","cycle_radii_squared"}:
                connection?std::vector<const char*>{}:std::vector<const char*>{"radial_bounds"};
            for(const auto* name:matrices) {
                SymbolicData value;
                value.type=Type::SymbolicMatrix;
                value.names=model.names;
                if(const auto result=response.find(name);result!=response.end()) {
                    value.rows=result->at("rows").get<std::size_t>();
                    value.columns=result->at("columns").get<std::size_t>();
                    workflowApply(value,*result);
                } else {
                    value.rows=value.columns=0;
                    value.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(name,workflowStore(std::move(value),span,false));
            }
        }
        if(operation=="certify_affine_connection") {
            fields.emplace("outcome",response.value("outcome",std::string("unresolved")));
            fields.emplace("connection_type",response.value("connection_type",std::string("unproved")));
            fields.emplace("segment_parameter",symbolicReplaceNames(
                response.value("parameter_id",std::string{}),model.names));
            for(const auto* key:{"endpoint_equilibria_verified","path_identity_verified","direction"})
                fields.emplace(key,response.value(key,I(0)));
            for(const auto* key:{"interior_equilibria","start_vanishing_order","finish_vanishing_order"})
                fields.emplace(key,response.value(key,I(-1)));
            SymbolicData path;
            path.type=Type::SymbolicMatrix;
            path.names=model.names;
            SymbolicData speed;
            speed.type=Type::Symbolic;
            speed.names=model.names;
            if(const auto result=response.find("segment_path");result!=response.end()) {
                path.rows=result->at("rows").get<std::size_t>();
                path.columns=1;
                workflowApply(path,*result);
                speed.entries.push_back(response.at("segment_speed").get<std::string>());
            } else {
                path.rows=path.columns=0;
                path.metadata["advanced_value_state"]="unavailable";
                speed.metadata["advanced_value_state"]="unavailable";
            }
            fields.emplace("segment_path",workflowStore(std::move(path),span,false));
            fields.emplace("segment_speed",workflowStore(std::move(speed),span,false));
        }
        if(operation=="verify_rational_connection") {
            fields.emplace("outcome",response.value("outcome",std::string("unresolved")));
            fields.emplace("connection_type",response.value("connection_type",std::string("unproved")));
            for(const auto* key:{"path_domain_verified","path_identity_verified","endpoint_equilibria_verified"})
                fields.emplace(key,response.value(key,I(0)));
            for(const auto* key:{"start_planar_saddle","end_planar_saddle"})
                fields.emplace(key,response.value(key,I(-1)));
        }
        if(operation=="match_rational_ansatz") {
            fields.emplace("outcome",response.value("outcome",std::string("unresolved")));
            for(const auto* key:{"rank","free_count","coefficient_count"})
                fields.emplace(key,response.value(key,I(-1)));
            for(const auto* key:{"domain_conditions","word_labels"})
                fields.emplace(key,symbolicReplaceNames(response.value(key,SymbolicJson::array()).dump(),model.names));
        }
        if(operation=="hypergeometric_series") {
            for(const auto* key:{"outcome","equation","recurrence","compatibility_residual","convergence"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"order","resonance_count","obstruction_index","free_count","polynomial_degree","verified_orders"})
                fields.emplace(key,response.value(key,I(-1)));
        }
        if(operation=="fuchsian_monodromy"||operation=="fuchsian_matrix_monodromy") {
            fields.emplace("outcome",response.value("outcome",std::string{}));
            for(const auto* key:{"pole_count","edge_count","bad_pole","bad_edge"})
                fields.emplace(key,response.value(key,I(0)));
            if(operation=="fuchsian_matrix_monodromy") {
                for(const auto* key:{"matrix_order","nilpotence_index"})
                    fields.emplace(key,response.value(key,I(0)));
                SymbolicData imaginary;
                imaginary.type=Type::SymbolicMatrix;
                if(const auto found=response.find("imaginary_value");found!=response.end()) {
                    imaginary.rows=found->at("rows").get<std::size_t>();
                    imaginary.columns=found->at("columns").get<std::size_t>();
                    workflowApply(imaginary,*found);
                } else {
                    imaginary.rows=0;
                    imaginary.columns=0;
                    imaginary.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace("imaginary_value",workflowStore(std::move(imaginary),span,false));
            } else {
                fields.emplace("multiplier",response.value("multiplier",std::string{}));
                for(const auto* key:{"total_turns","multiplier_order"}) {
                    SymbolicData scalar;
                    scalar.type=Type::Symbolic;
                    if(response.contains(key))scalar.entries={response.at(key).get<std::string>()};
                    else scalar.metadata["advanced_value_state"]="unavailable";
                    fields.emplace(key,workflowStore(std::move(scalar),span,false));
                }
            }
            SymbolicData windings;
            windings.type=Type::SymbolicMatrix;
            if(response.contains("winding_numbers")) {
                const auto& scores=response.at("winding_numbers");
                windings.rows=scores.at("rows").get<std::size_t>();
                windings.columns=1;
                workflowApply(windings,scores);
            } else {
                windings.rows=0;
                windings.columns=0;
                windings.metadata["advanced_value_state"]="unavailable";
            }
            fields.emplace("winding_numbers",workflowStore(std::move(windings),span,false));
        }
        if(operation=="gauss_series") {
            for(const auto* key:{"outcome","equation","recurrence","compatibility_residual"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"order","resonance_index","free_starts_at","polynomial_degree","free_polynomial_degree","verified_orders"})
                fields.emplace(key,response.value(key,I(-1)));
        }
        if(operation=="certify_periodic_curve") {
            for(const auto* key:{"outcome","method","direction","time_direction","stability","proof_report"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"orbit_exists","invariance_verified","nonplanar_proved","ambient_dimension",
                                 "transverse_certified","visited_cells","working_precision_bits","has_binary64_period"})
                fields.emplace(key,response.value(key,I(0)));
            for(const auto* key:{"period_lower","period_upper"})
                fields.emplace(key,response.value(key,0.0));
        }
        if(operation=="classify_affine_linear_orbits") {
            for(const auto* key:{"outcome","entry_order"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"state_count","coverage_complete","orbit_excluded","frequency_count",
                                 "resonance_class_count","periodic_support_count","equilibrium_exists","equilibrium_dimension"})
                fields.emplace(key,response.value(key,I(0)));
            const auto proof=response.find("proof_report");
            fields.emplace("proof_report",proof==response.end()?std::string{}:
                symbolicReplaceNames(proof->dump(),model.names));
            SymbolicData equilibrium;
            equilibrium.type=Type::SymbolicMatrix;
            if(const auto item=response.find("equilibrium");item!=response.end()) {
                equilibrium.rows=item->at("rows").get<std::size_t>();
                equilibrium.columns=item->at("columns").get<std::size_t>();
                workflowApply(equilibrium,*item);
            } else {
                equilibrium.rows=equilibrium.columns=0;
                equilibrium.metadata["advanced_value_state"]="unavailable";
            }
            fields.emplace("equilibrium",workflowStore(std::move(equilibrium),span,false));
        }
        if(operation=="classify_radial_orbits") {
            for(const auto* key:{"outcome","angular_rate","period_over_pi","radial_polynomial","radius_squared_variable",
                                 "angular_polynomial","least_period_over_pi_formula"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"coverage_complete","orbit_excluded","continuum","least_period_verified","state_count",
                                 "chart_verified","transverse_hyperbolicity_verified","stationary_continuum",
                                 "orbit_embedding_materialized"})
                fields.emplace(key,response.value(key,I(0)));
            fields.emplace("orbit_count",response.value("orbit_count",I(-2)));
            const std::array<std::pair<const char*,std::size_t>,3> radialTables{{
                {"radius_squared_intervals",3},{"stationary_radius_squared_intervals",3},{"period_over_pi_intervals",2}}};
            for(const auto& [key,columns]:radialTables) {
                SymbolicData table;
                table.type=Type::SymbolicMatrix;
                table.rows=0;
                table.columns=columns;
                if(const auto data=response.find(key);data!=response.end()) {
                    table.rows=data->at("rows").get<std::size_t>();
                    workflowApply(table,*data);
                    if(table.entries.empty())table.metadata["advanced_value_state"]="empty";
                } else table.metadata["advanced_value_state"]="unavailable";
                fields.emplace(key,workflowStore(std::move(table),span,false));
            }
            SymbolicData embedding;
            embedding.type=Type::SymbolicMatrix;
            embedding.names=model.names;
            if(const auto table=response.find("orbit_embedding");table!=response.end()) {
                embedding.rows=table->at("rows").get<std::size_t>();
                embedding.columns=1;
                workflowApply(embedding,*table);
            } else {
                embedding.rows=0;
                embedding.columns=0;
                embedding.metadata["advanced_value_state"]="unavailable";
            }
            fields.emplace("orbit_embedding",workflowStore(std::move(embedding),span,false));
        }
        if(operation=="scan_spatial_orbits") {
            for(const auto* key:{"outcome","method","proof_report","pilot_status"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"coverage_complete","orbit_excluded","sections_generated","sections_complete",
                                 "region_boxes_examined","unresolved_region_boxes","steps_attempted","root_count",
                                 "least_period_verified_count","contained_returns","outside_returns","unresolved_containment",
                                 "same_orbit_pairs","distinct_orbit_pairs","unresolved_identity_pairs","probes_attempted",
                                 "probes_certified","lyapunov_exclusion_proved","state_count","automatic_region_proposed",
                                 "return_map_verified_count"})
                fields.emplace(key,response.value(key,I(0)));
        }
        if(operation=="search_spatial_orbits") {
            for(const auto* key:{"outcome","method","proof_report"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"coverage_complete","root_count","excluded_boxes","unresolved_boxes",
                                 "boxes_examined","steps_attempted","least_period_verified_count",
                                 "state_count","working_precision_bits","return_map_verified_count"})
                fields.emplace(key,response.value(key,I(0)));
        }
        if(operation=="discover_spatial_orbit") {
            for(const auto* key:{"outcome","method","proof_report","return_map_status"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"orbit_exists","unique_in_shooting_box","section_transverse","steps_attempted",
                                 "working_precision_bits","has_binary64_period","state_count","segments","least_period_verified","return_map_verified"})
                fields.emplace(key,response.value(key,I(0)));
            for(const auto* key:{"period_lower","period_upper"})
                fields.emplace(key,response.value(key,0.0));
        }
        if(operation=="discover_periodic_orbit") {
            for(const auto* key:{"outcome","method","direction","stability","proof_report"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"orbit_exists","unique_on_section","steps_attempted","refinements_accepted",
                                 "working_precision_bits","has_binary64_period","has_binary64_radius"})
                fields.emplace(key,response.value(key,I(0)));
            for(const auto* key:{"period_lower","period_upper","radius_lower","radius_upper"})
                fields.emplace(key,response.value(key,0.0));
        }
        if(operation=="certify_periodic_orbit") {
            for(const auto* key:{"outcome","method","direction","time_direction","stability","proof_report"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"orbit_exists","unique_in_annulus","visited_cells","working_precision_bits","has_binary64_period"})
                fields.emplace(key,response.value(key,I(0)));
            for(const auto* key:{"period_lower","period_upper"})
                fields.emplace(key,response.value(key,0.0));
        }
        if(operation=="exclude_periodic_orbits") {
            for(const auto* key:{"outcome","proof_report"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"orbit_excluded","sign","boxes_attempted","classified_boxes","unresolved_boxes"})
                fields.emplace(key,response.value(key,I(0)));
        }
        if(operation=="certify_trapping_region") {
            for(const auto* key:{"outcome","method","domain_status","face_report"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"working_precision_bits","state_count","visited_cells","certified_faces","outward_faces"})
                fields.emplace(key,response.value(key,I(0)));
        }
        if(operation=="certify_nonlinear_flow") {
            for(const auto* key:{"outcome","method","termination","target_time","certified_time"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"working_precision_bits","state_count","steps_attempted","certified_steps","variational_verified"})
                fields.emplace(key,response.value(key,I(0)));
            SymbolicData variation;
            variation.type=Type::SymbolicMatrix;
            variation.entries=response.value("variation_entries",std::vector<std::string>{});
            variation.rows=response.value("variation_rows",std::size_t{});
            variation.columns=response.value("variation_columns",std::size_t{});
            if(variation.entries.empty())variation.metadata["advanced_value_state"]="unavailable";
            fields.emplace("variation",workflowStore(std::move(variation),span,false));
        }
        if(operation=="certify_exponential_integral") {
            for(const auto* key:{"outcome","method","exponential_rate","tail_bound","tail_cutoff"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"tail_target_met","tail_doublings"})
                fields.emplace(key,response.value(key,I(0)));
            fields.emplace("exponential_tail_data",
                symbolicReplaceNames(response.value("exponential_tail_data",SymbolicJson::object()).dump(),model.names));
        }
        if(operation=="certify_weighted_improper_integral") {
            for(const auto* key:{"outcome","method"})fields.emplace(key,response.value(key,std::string{}));
            fields.emplace("weighted_endpoint_data",
                symbolicReplaceNames(response.value("weighted_endpoint_data",SymbolicJson::object()).dump(),model.names));
        }
        if(operation=="certify_integral"||operation=="certify_improper_integral") {
            for(const auto* key:{"outcome","method"})fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"working_precision_bits","panels_requested","panels_certified","midpoint_panels"})
                fields.emplace(key,response.value(key,I(0)));
        }
        if(operation=="certify_root") {
            for(const auto* key:{"outcome","proof","method","derivative_sign"})
                fields.emplace(key,response.value(key,std::string{}));
            fields.emplace("root_count",response.value("root_count",I(-1)));
            for(const auto* key:{"minimum_roots","working_precision_bits","refinements"})
                fields.emplace(key,response.value(key,I(0)));
        }
        if(operation=="complex_spectrum") {
            for(const auto* key:{"outcome","method","eigenvector_status"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"working_precision_bits","matrix_order","cluster_count"})
                fields.emplace(key,response.value(key,I(0)));
            fields.emplace("precision_escalated",I(response.value("precision_escalated",false)));
            const bool hasVectors=response.contains("left_eigenvectors")&&response.contains("right_eigenvectors");
            fields.emplace("has_eigenvectors",I(hasVectors));
            for(const auto* key:{"left_eigenvectors","right_eigenvectors"}) {
                SymbolicData bounds;
                bounds.type=Type::SymbolicMatrix;
                if(hasVectors) {
                    const auto& encoded=response.at(key);
                    bounds.rows=encoded.at("rows").get<std::size_t>();
                    bounds.columns=encoded.at("columns").get<std::size_t>();
                    workflowApply(bounds,encoded);
                } else {
                    bounds.rows=0;
                    bounds.columns=0;
                    bounds.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(key,workflowStore(std::move(bounds),span,false));
            }
        }
        if(operation=="complex_matrix_function") {
            for(const auto* key:{"function","outcome","method"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"matrix_order","working_precision_bits"})
                fields.emplace(key,response.value(key,I(0)));
        }
        if(operation=="certify_linear_flow") {
            for(const auto* key:{"outcome","method"})fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"working_precision_bits","state_count"})fields.emplace(key,response.value(key,I(0)));
        }
        if(operation=="irregular_auto_connection") {
            for(const auto* field:{"outcome","normal_form_outcome","method"})
                fields.emplace(field,response.value(field,std::string{}));
            fields.emplace("tail_certificates",response.value("tail_certificates",SymbolicJson::array()).dump());
            for(const auto* field:{"matrix_order","block_count","min_power","working_precision_bits",
                                   "common_pullback_degree","transport_steps","longest_coupling_chain"})
                fields.emplace(field,response.value(field,I(0)));
            for(const auto* field:{"gauge_real","gauge_imaginary","normal_form_real","normal_form_imaginary"}) {
                SymbolicData exact;
                exact.type=Type::SymbolicMatrix;
                exact.names=model.names;
                if(const auto value=response.find(field);value!=response.end()) {
                    exact.rows=value->at("rows").get<std::size_t>();
                    exact.columns=value->at("columns").get<std::size_t>();
                    workflowApply(exact,*value);
                } else {
                    exact.rows=exact.columns=0;
                    exact.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(field,workflowStore(std::move(exact),span,false));
            }
        }
        if(operation=="irregular_polynomial_connection") {
            for(const auto* field:{"outcome","method"})fields.emplace(field,response.value(field,std::string{}));
            fields.emplace("tail_certificates",response.value("tail_certificates",SymbolicJson::array()).dump());
            for(const auto* field:{"matrix_order","working_precision_bits","common_pullback_degree",
                                   "strict_upper","transport_steps","longest_coupling_chain"})
                fields.emplace(field,response.value(field,I(0)));
        }
        if(operation=="irregular_stokes_connection") {
            for(const auto* field:{"outcome","method"})fields.emplace(field,response.value(field,std::string{}));
            for(const auto* field:{"borel_poles","pulled_back_ray"})
                fields.emplace(field,response.value(field,SymbolicJson::array()).dump());
            for(const auto* field:{"pole_rank","matrix_order","orientation","active_entries","working_precision_bits"})
                fields.emplace(field,response.value(field,I(0)));
            for(const auto* field:{"jump_real","jump_imaginary"}) {
                SymbolicData exact;
                exact.type=Type::SymbolicMatrix;
                exact.names=model.names;
                if(const auto value=response.find(field); value!=response.end()) {
                    exact.rows=value->at("rows").get<std::size_t>();
                    exact.columns=value->at("columns").get<std::size_t>();
                    workflowApply(exact,*value);
                } else {
                    exact.rows=exact.columns=0;
                    exact.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(field,workflowStore(std::move(exact),span,false));
            }
        }
        if(operation=="irregular_riccati_connection") {
            for(const auto* field:{"outcome","method","normalization_method"})
                fields.emplace(field,response.value(field,std::string{}));
            for(const auto* field:{"matrix_order","normalization_verified","basis_swapped","graph_degree","working_precision_bits","vector_degree"})
                fields.emplace(field,response.value(field,I(0)));
            for(const auto* field:{"gauge_coordinates","gauge_basis"}) {
                SymbolicData gauge;
                gauge.type=Type::SymbolicMatrix;
                gauge.names=model.names;
                if(const auto data=response.find(field);data!=response.end()) {
                    gauge.rows=data->at("rows").get<std::size_t>();
                    gauge.columns=data->at("columns").get<std::size_t>();
                    workflowApply(gauge,*data);
                } else {
                    gauge.rows=gauge.columns=0;
                    gauge.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(field,workflowStore(std::move(gauge),span,false));
            }
        }
        if(operation=="coupled_stokes_connection") {
            for(const auto* field:{"outcome","method"})fields.emplace(field,response.value(field,std::string{}));
            for(const auto* field:{"borel_certificate","pulled_back_ray"})
                fields.emplace(field,response.value(field,SymbolicJson::array()).dump());
            for(const auto* field:{"pole_rank","matrix_order","orientation","working_precision_bits"})
                fields.emplace(field,response.value(field,I(0)));
        }
        if(operation=="special_function_enclosure") {
            for(const auto* key:{"outcome","branch","method","function"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"working_precision_bits","derivative_order","derivative_parameter","regularized","asymptotic_terms"})
                fields.emplace(key,response.value(key,I(0)));
            fields.emplace("derivative_multi_index",response.value("derivative_multi_index",SymbolicJson::array()).dump());
        }
        if(operation=="fuchsian_matrix_transport"||operation=="fuchsian_singular_connection") {
            for(const auto* key:{"outcome","path_kind","method"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"matrix_order","pole_count","edge_count","working_precision_bits",
                                 "requested_tail_bits","step_count","taylor_order","bad_edge","bad_pole"})
                fields.emplace(key,response.value(key,I(0)));
            if(operation=="fuchsian_singular_connection")
                for(const auto* key:{"left_index","right_index","left_cut_side","right_cut_side",
                                     "left_series_order","right_series_order","left_commuting_resonance","right_commuting_resonance",
                                                   "left_logarithmic_normal_form","right_logarithmic_normal_form",
                                                   "left_jordan_index","right_jordan_index"})
                    fields.emplace(key,response.value(key,I(0)));
        }
        if(operation=="complex_enclosure") {
            for(const auto* key:{"outcome","branch","method"})fields.emplace(key,response.value(key,std::string{}));
            fields.emplace("working_precision_bits",response.value("working_precision_bits",I(0)));
        }
        if(operation=="search_isomorphism") {
            fields.emplace("search_scope",response.value("search_scope",std::string{}));
            for(const auto* key:{"tested_nodes","max_nodes"})fields.emplace(key,response.value(key,I(0)));
        }
        if(symbolic::isomorphismOperation(operation)) {
            for(const auto* key:{"outcome","determinant","unit_check","source_algebra_id","target_algebra_id"})
                fields.emplace(key,response.value(key,std::string{}));
            fields.emplace("invertible",I(response.value("invertible",false)));
            for(const auto* key:{"products_verified","first_failed_left","first_failed_right"})
                fields.emplace(key,response.value(key,I(0)));
            for(const auto* key:{"inverse","witness"}) {
                SymbolicData data;
                data.type=Type::SymbolicMatrix;
                if(response.contains(key)) {
                    const auto& matrix=response.at(key);
                    data.rows=matrix.at("rows").get<std::size_t>();
                    data.columns=matrix.at("columns").get<std::size_t>();
                    workflowApply(data,matrix);
                } else {
                    data.rows=0;
                    data.columns=0;
                    data.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(key,workflowStore(std::move(data),span,false));
            }
        }
        if(symbolic::orderedStructureSolve(operation)) {
            fields.emplace("has_solution",response.value("has_solution",I(0)));
            for(const auto* field:{"rank","nullity"})fields.emplace(field,response.value(field,I(-1)));
            for(const auto* field:{"solve_kind","side","algebra_id"})
                fields.emplace(field,response.value(field,std::string{}));
            for(const auto* field:{"operator_matrix","nullspace","left_witness"}) {
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                if(response.contains(field)) {
                    const auto& encoded=response.at(field);
                    matrix.rows=encoded.at("rows").get<std::size_t>();
                    matrix.columns=encoded.at("columns").get<std::size_t>();
                    workflowApply(matrix,encoded);
                } else {
                    matrix.rows=matrix.columns=0;
                    matrix.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(field,workflowStore(std::move(matrix),span,false));
            }
            SymbolicData pairing;
            if(response.contains("witness_pairing"))pairing.entries={response.at("witness_pairing").get<std::string>()};
            else pairing.metadata["advanced_value_state"]="unavailable";
            fields.emplace("witness_pairing",workflowStore(std::move(pairing),span,false));
        }
        if(operation=="basis_dimensions") {
            for(const auto* key:{"structure_terms_checked","non_dimensionless_terms","dimensionless_compatible"})
                fields.emplace(key,response.value(key,I(0)));
        }
        if(operation=="polynomial_multiplication_family") {
            for(const auto* key:{"dimension","family_degree","first_nonzero_associator_order","associative_root_count"})
                fields.emplace(key,response.value(key,I(-1)));
            for(const auto* key:{"associativity_status","commutativity_status","unit_status","joint_status"})
                fields.emplace(key,response.value(key,std::string{}));
        }
        if(operation=="associative_deformation") {
            for(const auto* key:{"dimension","linear_rank","has_correction","obstruction_verified"})
                fields.emplace(key,response.value(key,I(-1)));
            for(const auto* key:{"outcome","algebra_id"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"base_defect","first_order_defect","second_order_defect","left_witness"}) {
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                const auto encoded=response.find(key);
                if(encoded!=response.end()) {
                    matrix.rows=encoded->at("rows").get<std::size_t>();
                    matrix.columns=encoded->at("columns").get<std::size_t>();
                    workflowApply(matrix,*encoded);
                } else {
                    matrix.rows=matrix.columns=0;
                    matrix.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(key,workflowStore(std::move(matrix),span,false));
            }
            SymbolicData pairing;
            if(response.contains("witness_pairing"))
                pairing.entries={response.at("witness_pairing").get<std::string>()};
            else pairing.metadata["advanced_value_state"]="unavailable";
            fields.emplace("witness_pairing",workflowStore(std::move(pairing),span,false));
        }
        if(operation=="subspace_closure") {
            for(const auto* key:{"ambient_dimension","subspace_dimension"})
                fields.emplace(key,response.value(key,I(-1)));
            for(const auto* key:{"algebra_id","space_kind","closure_status"})
                fields.emplace(key,response.value(key,std::string{}));
        }
        if(operation=="coordinate_spaces") {
            for(const auto* key:{"ambient_dimension","subspace_dimension","candidate_count","space_count","excluded_count"})
                fields.emplace(key,response.value(key,I(-1)));
            for(const auto* key:{"algebra_id","space_kind"})
                fields.emplace(key,response.value(key,std::string{}));
        }
        if(symbolic::algebraTensorOperation(operation)) {
            for(const auto* key:symbolic::algebraTensorCounts) {
                const auto count=response.contains(key)&&response.at(key).is_boolean()?
                    I(response.at(key).get<bool>()):response.value(key,I(0));
                fields.emplace(key,count);
            }
            for(const auto* key:symbolic::algebraTensorLabels)
                fields.emplace(key,response.value(key,std::string{}));
        }
        if(operation=="quadratic_basis_change"||symbolic::algebraicTableOperation(operation)) {
            for(const auto* key:{"outcome","coefficient_domain","generator_embedding"})
                fields.emplace(key,response.value(key,std::string{}));
            if(operation=="quadratic_basis_change")
                fields.emplace("radicand",response.value("radicand",std::string{}));
            else {
                fields.emplace("field_degree",response.value("field_degree",I(-1)));
                fields.emplace("irreducibility",response.value("irreducibility",std::string{}));
            }
            fields.emplace("invertible",I(response.value("invertible",false)));
            fields.emplace("rank",response.value("rank",I(-1)));
            fields.emplace("products_verified",response.value("products_verified",I(0)));
            const auto matrices=response.value("matrices",SymbolicJson::object());
            const auto storeMatrix=[&](const char* key) {
                SymbolicData value;
                value.type=Type::SymbolicMatrix;
                value.names=model.names;
                if(matrices.contains(key)) {
                    const auto& matrix=matrices.at(key);
                    value.rows=matrix.at("rows").get<std::size_t>();
                    value.columns=matrix.at("columns").get<std::size_t>();
                    workflowApply(value,matrix);
                } else {
                    value.rows=0;
                    value.columns=0;
                    value.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(key,workflowStore(std::move(value),span,false));
            };
            for(const auto* key:symbolic::quadraticBasisFields)storeMatrix(key);
            if(symbolic::algebraicTableOperation(operation))storeMatrix("product");
        }
        if(operation=="metric_geometry"||operation=="surface_geometry"||operation=="curve_geometry"||operation=="poisson_structure"||operation=="poisson_synthesize"||operation=="variational_jets") {
            const auto matrices=response.value("matrices",SymbolicJson::object());
            const auto storeGeometryValue=[&](const char* key,Type type,const SymbolicJson* geometry) {
                SymbolicData data;
                data.type=type;
                data.names=model.names;
                data.conditions=guards;
                if(geometry) {
                    if(type==Type::Symbolic) {
                        data.rows=1;
                        data.columns=1;
                        data.entries={geometry->get<std::string>()};
                    } else {
                        data.rows=geometry->at("rows").get<std::size_t>();
                        data.columns=geometry->at("columns").get<std::size_t>();
                        workflowApply(data,*geometry);
                    }
                } else {
                    data.rows=0;
                    data.columns=0;
                    data.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(key,workflowStore(std::move(data),span,false));
            };
            if(operation=="poisson_structure"||operation=="poisson_synthesize") {
                if(operation=="poisson_synthesize") {
                    fields.emplace("synthesis_status",response.value("synthesis_status",std::string("unavailable")));
                    for(const auto* key:{"unique_in_family","free_multiplier","constant_family_dimension","potential_family_dimension"})
                        fields.emplace(key,response.value(key,I(0)));
                    storeGeometryValue("multiplier",Type::Symbolic,
                        response.contains("multiplier")?&response.at("multiplier"):nullptr);
                    for(const auto* key:{"constant_directions","potential_directions","rank_two_frame"})
                        storeGeometryValue(key,Type::SymbolicMatrix,matrices.contains(key)?&matrices.at(key):nullptr);
                    for(const auto* key:{"searched_frames","searched_hamiltonians","block_count","generic_rank","failed_block"})
                        fields.emplace(key,response.value(key,I(0)));
                    storeGeometryValue("normalization_guard",Type::Symbolic,
                        response.contains("normalization_guard")?&response.at("normalization_guard"):nullptr);
                    storeGeometryValue("casimir_potential",Type::Symbolic,
                        response.contains("casimir_potential")?&response.at("casimir_potential"):nullptr);
                }
                for(const auto* key:symbolic::poissonMatrices)
                    storeGeometryValue(key,Type::SymbolicMatrix,matrices.contains(key)?&matrices.at(key):nullptr);
                storeGeometryValue("hamiltonian",Type::Symbolic,
                    response.contains("hamiltonian")?&response.at("hamiltonian"):nullptr);
                for(const auto* key:symbolic::poissonStatuses)fields.emplace(key,response.value(key,std::string("unavailable")));
                for(const auto* key:symbolic::poissonCounts)fields.emplace(key,response.value(key,I(0)));
            } else if(operation=="variational_jets") {
                for(const auto* key:{"momenta","highest_derivative_hessian",
                               "constraint_values","constraint_tangent","constraint_acceleration",
                               "constraint_jacobian","constraint_kkt_matrix","constraint_kkt_right",
                               "constraint_acceleration_numerators","constraint_multiplier_numerators","constraint_reaction_numerators",
                               "constraint_prolongations","constraint_highest_jet_numerators","constraint_anchor_residuals",
                               "constraint_anchor_highest_jets","constraint_anchor_multipliers","denominator_guards"})
                    storeGeometryValue(key,Type::SymbolicMatrix,matrices.contains(key)?&matrices.at(key):nullptr);
                for(const auto* key:{"energy","explicit_time_derivative","energy_identity_residual","noether_charge","noether_defect",
                               "constraint_determinant","constraint_reaction_power_numerator",
                               "constraint_time_power_numerator","constrained_energy_rate_numerator",
                               "constraint_work_identity_residual","constraint_energy_balance_residual","constraint_determinant_at_anchor",
                               "lagrangian_denominator"})
                    storeGeometryValue(key,Type::Symbolic,response.contains(key)?&response.at(key):nullptr);
                fields.emplace("noether_status",response.value("noether_status",std::string("not_requested")));
                fields.emplace("constraint_status",response.value("constraint_status",std::string("not_requested")));
                fields.emplace("constraint_anchor_status",response.value("constraint_anchor_status",std::string("not_requested")));
                for(const auto* key:{"derivative_order","coordinate_count","time_translation_invariant","noether_verified",
                               "constraint_count","constraint_verified","noether_constraint_tangency_verified",
                               "constraint_highest_order","constraint_anchor_verified","rational_action"})
                    fields.emplace(key,response.value(key,I(0)));
            } else if(operation=="curve_geometry") {
                for(const auto* key:symbolic::curveGeometryMatrices)
                    storeGeometryValue(key,Type::SymbolicMatrix,matrices.contains(key)?&matrices.at(key):nullptr);
                for(const auto* key:symbolic::curveGeometryScalars)
                    storeGeometryValue(key,Type::Symbolic,response.contains(key)?&response.at(key):nullptr);
                fields.emplace("curve_status",response.value("curve_status",std::string("unavailable")));
            } else if(operation=="surface_geometry") {
                for(const auto* key:symbolic::surfaceGeometryMatrices)
                    storeGeometryValue(key,Type::SymbolicMatrix,matrices.contains(key)?&matrices.at(key):nullptr);
                for(const auto* key:symbolic::surfaceGeometryScalars)
                    storeGeometryValue(key,Type::Symbolic,response.contains(key)?&response.at(key):nullptr);
                fields.emplace("surface_status",response.value("surface_status",std::string("unavailable")));
            } else {
                for(const auto* key:symbolic::metricGeometryMatrices)
                    storeGeometryValue(key,Type::SymbolicMatrix,matrices.contains(key)?&matrices.at(key):nullptr);
                for(const auto* key:{"determinant","scalar_curvature"})
                    storeGeometryValue(key,Type::Symbolic,response.contains(key)?&response.at(key):nullptr);
                fields.emplace("dimension",response.value("dimension",I(0)));
                fields.emplace("flat",I(response.value("flat",false)));
                fields.emplace("transport_verified",response.value("transport_verified",I(0)));
                fields.emplace("chart_inverse_verified",response.value("chart_inverse_verified",I(0)));
            }
        }
        if(symbolic::parametricRootPartition(operation)) {
            fields.emplace("sample_checks",response.value("sample_checks",I(0)));
            fields.emplace("parameter_count",response.value("parameter_count",I(1)));
            fields.emplace("unresolved_regions",response.value("unresolved_regions",I(0)));
            fields.emplace("feasibility_complete",I(response.value("feasibility_complete",response.contains("cells"))));
            SymbolicData samples;
            samples.type=Type::SymbolicMatrix;
            if(response.contains("rational_samples")) {
                const auto& entry=response.at("rational_samples");
                samples.rows=entry.at("rows").get<std::size_t>();
                samples.columns=entry.at("columns").get<std::size_t>();
                workflowApply(samples,entry);
            } else {
                samples.rows=0;
                samples.columns=0;
                samples.metadata["advanced_value_state"]="unavailable";
            }
            fields.emplace("rational_samples",workflowStore(std::move(samples),span,false));
            fields.emplace("specialized",I(response.value("specialized",false)));
            fields.emplace("cell_count",I(response.value("cells",SymbolicJson::array()).size()));
        }
        if(symbolic::exactMatrixOperation(operation)) {
            const auto* matrices=response.contains("matrices")?&response.at("matrices"):nullptr;
            for(const auto* key:symbolic::exactMatrixFields) {
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                matrix.names=model.names;
                if(matrices) {
                    const auto& entry=matrices->at(key);
                    matrix.rows=entry.at("rows").get<std::size_t>();
                    matrix.columns=entry.at("columns").get<std::size_t>();
                    workflowApply(matrix,entry);
                } else {
                    matrix.rows=0;
                    matrix.columns=0;
                }
                if(matrix.entries.empty())matrix.metadata["advanced_value_state"]=matrices?"empty":"unavailable";
                fields.emplace(key,workflowStore(std::move(matrix),span,false));
            }
            for(const auto* key:{"rank","nullity","left_nullity"})fields.emplace(key,response.value(key,I(-1)));
            for(const auto* key:{"solution_kind","coefficient_domain","radicand","generator_embedding"})
                fields.emplace(key,response.value(key,std::string{}));
        }
        if(operation=="rational_system_cases"||operation=="algebraic_system_cases") {
            SymbolicData multipliers;
            multipliers.type=Type::SymbolicMatrix;
            multipliers.names=model.names;
            if(response.contains("row_multipliers")) {
                const auto& entry=response.at("row_multipliers");
                multipliers.rows=entry.at("rows").get<std::size_t>();
                multipliers.columns=1;
                workflowApply(multipliers,entry);
            } else {
                multipliers.rows=0;
                multipliers.columns=0;
                multipliers.metadata["advanced_value_state"]="unavailable";
            }
            fields.emplace("row_multipliers",workflowStore(std::move(multipliers),span,false));
            for(const auto* key:{"generic_rank","specialized_rank"})
                fields.emplace(key,response.value(key,I(-1)));
            for(const auto* key:{"case_count","unresolved_feasibility_count"})
                fields.emplace(key,response.value(key,I(0)));
            for(const auto* key:{"domain_status","coefficient_domain"})
                fields.emplace(key,response.value(key,std::string{}));
            if(operation=="algebraic_system_cases") {
                fields.emplace("field_degree",response.value("field_degree",I(-1)));
                fields.emplace("generator_embedding",response.value("generator_embedding",std::string{}));
                fields.emplace("specialized_system",response.value("specialized_system",std::string{}));
                for(const auto* field:{"source_field_degree","specialization_field_degree"})
                    fields.emplace(field,response.value(field,I(-1)));
                fields.emplace("specialization_embedding_status",
                    response.value("specialization_embedding_status",std::string{}));
                SymbolicData image;
                image.type=Type::SymbolicMatrix;
                const auto embedding=response.value("specialization_embedding",SymbolicJson::object());
                if(const auto row=embedding.find("generator_image");row!=embedding.end()) {
                    image.rows=1;
                    image.columns=row->at("columns").get<std::size_t>();
                    workflowApply(image,*row);
                } else {
                    image.rows=image.columns=0;
                    image.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace("specialization_generator_image",workflowStore(std::move(image),span,false));
            }
        }
        if(operation=="squarefree"||(operation=="factor"&&original.value("action",std::string{})=="polynomial_factor")) {
            SymbolicData unit;
            unit.type=Type::Symbolic;
            SymbolicData multiplicities;
            multiplicities.type=Type::SymbolicMatrix;
            multiplicities.columns=1;
            if(response.contains("unit")) {
                unit.entries={response.at("unit").get<std::string>()};
                for(const auto& count:response.at("multiplicities"))multiplicities.entries.push_back(count.dump());
            } else {
                unit.metadata["advanced_value_state"]="unavailable";
                multiplicities.metadata["advanced_value_state"]="unavailable";
            }
            multiplicities.rows=multiplicities.entries.size();
            fields.emplace("unit",workflowStore(std::move(unit),span,false));
            fields.emplace("multiplicities",workflowStore(std::move(multiplicities),span,false));
            fields.emplace("factor_count",response.value("factor_count",I(0)));
            fields.emplace("method",response.value("method",std::string{}));
        }
        if(operation=="algebraic_embed"||operation=="algebraic_invariants"||operation=="algebraic_compositum") {
            const auto putMatrix=[&](const char* key) {
                SymbolicData value;
                value.type=Type::SymbolicMatrix;
                if(const auto data=response.find(key);data!=response.end()) {
                    value.rows=data->at("rows").get<std::size_t>();
                    value.columns=data->at("columns").get<std::size_t>();
                    workflowApply(value,*data);
                } else {
                    value.rows=0;
                    value.columns=0;
                    value.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(key,workflowStore(std::move(value),span,false));
            };
            fields.emplace("field_degree",response.value("field_degree",I(-1)));
            if(operation=="algebraic_embed") {
                fields.emplace("target_field_degree",response.value("target_field_degree",I(-1)));
                fields.emplace("embedding_status",response.value("embedding_status",std::string("unresolved")));
                fields.emplace("embedding_method",response.value("embedding_method",std::string{}));
                putMatrix("generator_image");
            } else if(operation=="algebraic_compositum") {
                putMatrix("modulus");
                putMatrix("source_image");
                putMatrix("target_image");
                fields.emplace("primitive_multiplier",response.value("primitive_multiplier",I(0)));
                const auto selector=response.value("root_selector",SymbolicJson::object());
                fields.emplace("lower",selector.value("lower",std::string{}));
                fields.emplace("upper",selector.value("upper",std::string{}));
                fields.emplace("root_kind",selector.contains("complex_box")?std::string("isolated_complex"):
                    selector.contains("lower")?std::string("isolated_real"):std::string{});
                SymbolicData box;
                box.type=Type::SymbolicMatrix;
                if(const auto endpoints=selector.find("complex_box");endpoints!=selector.end()) {
                    box.rows=box.columns=2;
                    workflowApply(box,SymbolicJson{{"entries",*endpoints}});
                } else {
                    box.rows=box.columns=0;
                    box.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace("complex_box",workflowStore(std::move(box),span,false));
            } else {
                putMatrix("minimal_polynomials");
                putMatrix("characteristic_polynomials");
            }
        }
        if(operation=="field_ideal") {
            for(const auto* key:{"field_degree","prime","basis_count","membership_count"})
                fields.emplace(key,response.value(key,I(0)));
            fields.emplace("mode",response.value("mode",std::string{}));
            fields.emplace("coefficient_domain",response.value("coefficient_domain",std::string{}));
            SymbolicData basis=model;
            basis.type=Type::SymbolicMatrix;
            basis.conditions.clear();
            basis.rows=basis.columns=0;
            basis.entries.clear();
            if(const auto item=response.find("basis");item!=response.end()) {
                basis.rows=item->at("rows").get<std::size_t>();
                basis.columns=1;
                workflowApply(basis,*item);
            }
            fields.emplace("basis",workflowStore(std::move(basis),span,false));
            SymbolicData multiplicities;
            multiplicities.type=Type::SymbolicMatrix;
            if(const auto counts=response.find("multiplicities");counts!=response.end())
                for(const auto& count:*counts)multiplicities.entries.push_back(count.dump());
            multiplicities.rows=multiplicities.entries.size();
            multiplicities.columns=1;
            fields.emplace("multiplicities",workflowStore(std::move(multiplicities),span,false));
            SymbolicData unit=model;
            unit.type=Type::Symbolic;
            unit.conditions.clear();
            unit.rows=unit.columns=1;
            unit.entries={response.value("unit",std::string("1"))};
            fields.emplace("unit",workflowStore(std::move(unit),span,false));
        }
        if(operation=="algebraic_tensor") {
            for(const auto* key:{"tensor_shape","coefficients"}) {
                SymbolicData table;
                table.type=Type::SymbolicMatrix;
                if(const auto item=response.find(key); item!=response.end()) {
                    table.rows=item->at("rows").get<std::size_t>();
                    table.columns=item->at("columns").get<std::size_t>();
                    workflowApply(table,*item);
                } else {
                    table.rows=table.columns=0;
                    table.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(key,workflowStore(std::move(table),span,false));
            }
            fields.emplace("field_degree",response.value("field_degree",I(0)));
            fields.emplace("group_size",response.value("group_size",I(0)));
            fields.emplace("generator_embedding",response.value("generator_embedding",std::string{}));
            fields.emplace("mode",response.value("mode",std::string{}));
        }
        if(operation=="algebraic_field"||operation=="algebraic_matrix") {
            fields.emplace("complex_root_index",response.value("complex_root_index",I(0)));
            fields.emplace("field_degree",response.value("field_degree",I(-1)));
            fields.emplace("irreducibility",response.value("irreducibility",std::string{}));
            if(operation=="algebraic_field") {
                fields.emplace("coefficient_domain",response.value("coefficient_domain",std::string{}));
                fields.emplace("generator_embedding",response.value("generator_embedding",std::string{}));
            }
        }
        if(operation=="rational_canonical") {
            for(const auto* key:symbolic::rationalCanonicalMatrices) {
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                if(response.contains(key)) {
                    const auto& entry=response.at(key);
                    matrix.rows=entry.at("rows").get<std::size_t>();
                    matrix.columns=entry.at("columns").get<std::size_t>();
                    workflowApply(matrix,entry);
                } else {
                    matrix.rows=0;
                    matrix.columns=0;
                    matrix.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(key,workflowStore(std::move(matrix),span,false));
            }
            fields.emplace("block_count",response.value("block_count",I(0)));
            fields.emplace("coefficient_domain",response.value("coefficient_domain",std::string{}));
        }
        if(operation=="smith_form") {
            for(const auto* key:symbolic::smithFormMatrices) {
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                if(response.contains(key)) {
                    const auto& entry=response.at(key);
                    matrix.rows=entry.at("rows").get<std::size_t>();
                    matrix.columns=entry.at("columns").get<std::size_t>();
                    workflowApply(matrix,entry);
                    if(matrix.entries.empty())matrix.metadata["advanced_value_state"]="empty";
                } else {
                    matrix.rows=0;
                    matrix.columns=0;
                    matrix.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(key,workflowStore(std::move(matrix),span,false));
            }
            fields.emplace("rank",response.value("rank",I(-1)));
            for(const auto* key:{"left_transform_determinant","right_transform_determinant"})
                fields.emplace(key,response.value(key,I(0)));
            fields.emplace("coefficient_domain",response.value("coefficient_domain",std::string{}));
        }
        if(operation=="hermite_form") {
            SymbolicData transform;
            transform.type=Type::SymbolicMatrix;
            if(response.contains("transform")) {
                const auto& entry=response.at("transform");
                transform.rows=entry.at("rows").get<std::size_t>();
                transform.columns=entry.at("columns").get<std::size_t>();
                workflowApply(transform,entry);
            } else {
                transform.rows=0;
                transform.columns=0;
                transform.metadata["advanced_value_state"]="unavailable";
            }
            fields.emplace("transform",workflowStore(std::move(transform),span,false));
            fields.emplace("rank",response.value("rank",I(-1)));
            fields.emplace("transform_determinant",response.value("transform_determinant",I(0)));
            fields.emplace("coefficient_domain",response.value("coefficient_domain",std::string{}));
        }
        if(operation=="modular_groebner"||operation=="modular_normal_form"||symbolic::modularIdealProjection(operation)) {
            fields.emplace("prime",response.value("prime",I(0)));
            fields.emplace("member",I(response.value("member",false)));
            fields.emplace("is_reduced_basis",I(response.value("is_reduced_basis",false)));
            for(const auto* key:{"coefficient_domain","order"})
                fields.emplace(key,response.value(key,std::string{}));
            auto certificate=model;
            certificate.type=Type::SymbolicMatrix;
            certificate.metadata=SymbolicJson::object();
            certificate.entries.clear();
            auto encoded=SymbolicJson::array();
            if(response.contains("membership_certificates"))encoded=response.at("membership_certificates");
            else if(response.contains("quotients"))encoded.push_back(response.at("quotients"));
            certificate.rows=encoded.size();
            certificate.columns=encoded.empty()?0:encoded.front().size();
            for(const auto& row:encoded)
                for(const auto& entry:row)certificate.entries.push_back(entry.get<std::string>());
            if(certificate.entries.empty())certificate.metadata["advanced_value_state"]="empty";
            fields.emplace("certificate",workflowStore(std::move(certificate),span,false));
            if(operation=="modular_eliminate")fields.emplace("eliminated_count",response.value("eliminated_count",I(0)));
            if(operation=="modular_saturate") {
                auto powers=model;
                powers.type=Type::SymbolicMatrix;
                powers.entries=response.value("saturation_exponents",std::vector<std::string>{});
                powers.rows=powers.entries.size();
                powers.columns=1;
                if(powers.entries.empty())powers.metadata["advanced_value_state"]="empty";
                fields.emplace("saturation_exponents",workflowStore(std::move(powers),span,false));
                SymbolicData factor;
                factor.names=model.names;
                if(response.contains("saturation_factor"))
                    factor.entries={response.at("saturation_factor").get<std::string>()};
                else factor.metadata["advanced_value_state"]="unavailable";
                fields.emplace("saturation_factor",workflowStore(std::move(factor),span,false));
            }
        }
        if(operation=="modular_primary_decompose") {
            for(const auto* field:{"prime","complete","component_count","quotient_dimension","radical_dimension","frobenius_iterations"})
                fields.emplace(field,response.value(field,I(0)));
            for(const auto* field:{"krull_dimension","fibre_dimension","fibre_radical_dimension"})
                fields.emplace(field,response.value(field,I(-1)));
            for(const auto* field:{"outcome","coefficient_domain","decomposition_method"})
                fields.emplace(field,response.value(field,std::string{}));
            for(const auto* field:{"radical_components","projectors","component_dimensions","component_lengths","residue_degrees"}) {
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                matrix.names=model.names;
                const auto data=response.value(field,SymbolicJson());
                if(data.is_object()) {
                    matrix.entries=data.at("entries").get<std::vector<std::string>>();
                    matrix.rows=data.at("rows").get<std::size_t>();
                    matrix.columns=data.at("columns").get<std::size_t>();
                } else if(data.is_array()) {
                    for(const auto& item:data)
                        matrix.entries.push_back(item.is_string()?item.get<std::string>():item.dump());
                    matrix.rows=matrix.entries.size();
                    matrix.columns=1;
                }
                if(matrix.entries.empty())matrix.metadata["advanced_value_state"]="unavailable";
                fields.emplace(field,workflowStore(std::move(matrix),span,false));
            }
        }
        if(operation=="modular_matrix") {
            for(const auto* key:symbolic::modularMatrixFields) {
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                if(response.contains(key)) {
                    const auto& entry=response.at(key);
                    matrix.rows=entry.at("rows").get<std::size_t>();
                    matrix.columns=entry.at("columns").get<std::size_t>();
                    workflowApply(matrix,entry);
                    if(matrix.entries.empty())matrix.metadata["advanced_value_state"]="empty";
                } else {
                    matrix.rows=0;
                    matrix.columns=0;
                    matrix.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(key,workflowStore(std::move(matrix),span,false));
            }
            fields.emplace("prime",response.value("prime",original.value("prime",I(0))));
            fields.emplace("rank",response.value("rank",I(-1)));
            fields.emplace("nullity",response.value("nullity",I(-1)));
            fields.emplace("coefficient_domain",response.value("coefficient_domain",std::string{}));
        }
        if(operation=="common_linear_lyapunov") {
            for(const auto* field:{"vertices","tested_candidates","verified_vertices","failure_vertex"})
                fields.emplace(field,response.value(field,I(0)));
            for(const auto* field:{"outcome","requested_rate"})
                fields.emplace(field,response.value(field,std::string{}));
        }
        if(operation=="linear_state_space") {
            for(const auto* field:{"stability","gramian_status","frequency_status","angular_frequency"})
                fields.emplace(field,response.value(field,std::string{}));
            for(const auto* field:{"state_count","input_count","output_count","controllability_rank","observability_rank","minimal"})
                fields.emplace(field,response.value(field,I(0)));
            for(const auto* field:{"state_matrix","input_matrix","output_matrix","feedthrough","observability_matrix",
                                   "controllability_gramian","observability_gramian","stability_metric",
                                   "frequency_real","frequency_imaginary"}) {
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                if(const auto item=response.find(field);item!=response.end()) {
                    matrix.rows=item->at("rows").get<std::size_t>();
                    matrix.columns=item->at("columns").get<std::size_t>();
                    workflowApply(matrix,*item);
                } else {
                    matrix.rows=0;
                    matrix.columns=0;
                    matrix.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(field,workflowStore(std::move(matrix),span,false));
            }
        }
        if(operation=="verify_affine_sdp") {
            for(const auto* key:{"outcome","primal_status","dual_status"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"primal_negative_minor","dual_negative_minor"})
                fields.emplace(key,response.value(key,SymbolicJson::object()).dump());
            for(const auto* key:{"variable_count","matrix_order","primal_feasible","dual_feasible",
                                 "primal_minors_checked","dual_minors_checked","complementary"})
                fields.emplace(key,response.value(key,I(0)));
            for(const auto* key:{"upper_bound","lower_bound","duality_gap"}) {
                SymbolicData scalar;
                if(const auto item=response.find(key);item!=response.end())scalar.entries={item->get<std::string>()};
                else scalar.metadata["advanced_value_state"]="unavailable";
                fields.emplace(key,workflowStore(std::move(scalar),span,false));
            }
            for(const auto* key:{"primal_slack","dual_matrix","dual_residual","complementarity_product"}) {
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                if(const auto item=response.find(key);item!=response.end()) {
                    matrix.rows=item->at("rows").get<std::size_t>();
                    matrix.columns=item->at("columns").get<std::size_t>();
                    workflowApply(matrix,*item);
                } else {
                    matrix.rows=0;
                    matrix.columns=0;
                    matrix.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(key,workflowStore(std::move(matrix),span,false));
            }
        }
        if(operation=="strict_convex_qp") {
            fields.emplace("outcome",response.value("outcome",std::string{}));
            for(const auto* field:{"working_set","tight_indices"})
                fields.emplace(field,response.value(field,SymbolicJson::array()).dump());
            for(const auto* field:{"tested_candidates","variable_count","inequality_count","kkt_verified",
                                   "search_complete","hessian_positive_definite"})
                fields.emplace(field,response.value(field,I(0)));
            for(const auto* field:{"multipliers","slacks","stationarity_residual"}) {
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                if(const auto item=response.find(field);item!=response.end()) {
                    matrix.rows=item->at("rows").get<std::size_t>();
                    matrix.columns=item->at("columns").get<std::size_t>();
                    workflowApply(matrix,*item);
                    if(matrix.entries.empty())matrix.metadata["advanced_value_state"]="empty";
                } else {
                    matrix.rows=0;
                    matrix.columns=0;
                    matrix.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(field,workflowStore(std::move(matrix),span,false));
            }
            SymbolicData objective;
            if(const auto item=response.find("objective");item!=response.end())
                objective.entries={item->get<std::string>()};
            else objective.metadata["advanced_value_state"]="unavailable";
            fields.emplace("objective",workflowStore(std::move(objective),span,false));
        }
        if(operation=="sylvester"||operation=="verify_continuous_riccati") {
            const auto matrixField=[&](const char* key) {
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                if(const auto item=response.find(key);item!=response.end()) {
                    matrix.rows=item->at("rows").get<std::size_t>();
                    matrix.columns=item->at("columns").get<std::size_t>();
                    workflowApply(matrix,*item);
                    if(matrix.entries.empty())matrix.metadata["advanced_value_state"]="empty";
                } else {
                    matrix.rows=0;
                    matrix.columns=0;
                    matrix.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(key,workflowStore(std::move(matrix),span,false));
            };
            if(operation=="sylvester") {
                fields.emplace("solution_kind",response.value("solution_kind",std::string{}));
                for(const auto* key:{"operator_rank","free_count"})
                    fields.emplace(key,response.value(key,I(-1)));
                for(const auto* key:{"directions","inconsistency_witness"})matrixField(key);
                SymbolicData pairing;
                if(response.contains("witness_pairing"))
                    pairing.entries={response.at("witness_pairing").get<std::string>()};
                else pairing.metadata["advanced_value_state"]="unavailable";
                fields.emplace("witness_pairing",workflowStore(std::move(pairing),span,false));
            } else {
                for(const auto* key:{"outcome","stability"})
                    fields.emplace(key,response.value(key,std::string{}));
                for(const auto* key:{"gain","closed_loop","lyapunov"})matrixField(key);
                fields.emplace("solution_verified",response.value("solution_verified",I(0)));
            }
        }
        if(operation=="linear_lyapunov") {
            fields.emplace("operator_rank",response.value("operator_rank",I(-1)));
            fields.emplace("outcome",response.value("outcome",std::string{}));
            fields.emplace("solution_kind",response.value("solution_kind",std::string{}));
        }
        if(operation=="exclude_periodic_lyapunov") {
            for(const auto* key:{"outcome","entry_order"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"orbit_excluded","sign_certificate_verified",
                                 "zero_set_stationarity_verified","prolongation_rounds"})
                fields.emplace(key,response.value(key,I(0)));
            const auto proof=response.find("proof_report");
            fields.emplace("proof_report",proof==response.end()?std::string{}:
                symbolicReplaceNames(proof->dump(),model.names));
        }
        if(operation=="verify_regional_lyapunov"||operation=="search_diagonal_lyapunov") {
            if(operation=="search_diagonal_lyapunov") {
                for(const auto* key:{"selected_candidate","candidates_tested","candidates_total"})
                    fields.emplace(key,response.value(key,I(0)));
                for(const auto* key:{"search_log","certificate_options"}) {
                    const auto detail=response.find(key);
                    fields.emplace(key,detail==response.end()?std::string{}:symbolicReplaceNames(detail->dump(),model.names));
                }
            }
            for(const auto* key:{"outcome","entry_order"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"equilibrium_verified","normalization_verified","positive_identity_verified",
                                 "decrease_identity_verified","level_inside_box"})
                fields.emplace(key,I(response.value(key,false)));
            SymbolicData bound;
            if(response.contains("boundary_lower_bound"))
                bound.entries={response.at("boundary_lower_bound").get<std::string>()};
            else bound.metadata["advanced_value_state"]="unavailable";
            fields.emplace("boundary_lower_bound",workflowStore(std::move(bound),span,false));
        }
        if(operation=="ito_transform") {
            const auto matrices=response.value("matrices",SymbolicJson::object());
            for(const auto* field:{"drift","diffusion","covariance","source_covariance","jacobian","ito_correction"}) {
                SymbolicData data;
                data.type=Type::SymbolicMatrix;
                data.names=model.names;
                if(const auto item=matrices.find(field);item!=matrices.end()) {
                    data.rows=item->at("rows").get<std::size_t>();
                    data.columns=item->at("columns").get<std::size_t>();
                    workflowApply(data,*item);
                } else {
                    data.rows=0;
                    data.columns=0;
                    data.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(field,workflowStore(std::move(data),span,false));
            }
            for(const auto* field:{"interpretation","coefficient_coordinates"})
                fields.emplace(field,response.value(field,std::string{}));
            for(const auto* field:{"source_state_count","target_state_count","noise_count"})
                fields.emplace(field,response.value(field,I(0)));
        }
        if(operation=="nondimensional_ode") {
            for(const auto* field:{"state_scales","initial_state","observations","boundary_residuals","boundary_times"}) {
                SymbolicData value;
                value.type=Type::SymbolicMatrix;
                value.names=model.names;
                value.rows=0;
                value.columns=1;
                if(response.contains(field)) {
                    const auto& column=response.at(field);
                    value.rows=column.at("rows").get<std::size_t>();
                    workflowApply(value,column);
                    if(std::string_view(field)=="observations")value.conditions=model.conditions;
                } else value.metadata["advanced_value_state"]="unavailable";
                fields.emplace(field,workflowStore(std::move(value),span,false));
            }
            SymbolicData timeScale;
            if(response.contains("time_scale"))timeScale.entries={response.at("time_scale").get<std::string>()};
            else timeScale.metadata["advanced_value_state"]="unavailable";
            fields.emplace("time_scale",workflowStore(std::move(timeScale),span,false));
            fields.emplace("transform",response.value("transform",std::string{}));
            fields.emplace("initial_domain_status",response.value("initial_domain_status",std::string{}));
            fields.emplace("boundary_evidence",response.value("boundary_evidence",std::string{}));
        }
        if(operation=="zero_dimensional_radical") {
            fields.emplace("outcome",response.value("outcome",std::string{}));
            for(const auto* field:{"quotient_dimension","radical_dimension","distinct_complex_points",
                                   "distinct_real_points","distinct_nonreal_points","is_radical",
                                   "positive_points","negative_points","zero_points"})
                fields.emplace(field,response.value(field,I(-1)));
            for(const auto* field:{"has_point_counts","has_sign_counts"})
                fields.emplace(field,response.value(field,I(0)));
            const auto trace=response.value("trace_certificate",SymbolicJson::object());
            for(const auto* field:{"quotient_basis","nilpotent_generators","trace_form","trace_congruence","trace_diagonal"}) {
                const auto name=std::string_view(field);
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                matrix.names=model.names;
                if(name=="trace_form"||name=="trace_congruence") {
                    const auto data=trace.value(name=="trace_form"?"form":"change",SymbolicJson::object());
                    matrix.entries=data.value("entries",std::vector<std::string>{});
                    matrix.rows=data.value("rows",std::size_t{0});
                    matrix.columns=data.value("columns",std::size_t{0});
                } else {
                    matrix.entries=name=="trace_diagonal"?
                        trace.value("diagonal",std::vector<std::string>{}):
                        response.value(field,std::vector<std::string>{});
                    matrix.rows=matrix.entries.size();
                    matrix.columns=1;
                }
                if(matrix.entries.empty())matrix.metadata["advanced_value_state"]="unavailable";
                fields.emplace(field,workflowStore(std::move(matrix),span,false));
            }
        }
        if(operation=="regular_chains") {
            for(const auto* field:{"complete","chain_count","unresolved_count","split_attempts"})
                fields.emplace(field,response.value(field,I(0)));
            fields.emplace("outcome",response.value("outcome",std::string{}));
            for(const auto* field:{"initials","saturated_ideals","unresolved_ideals"}) {
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                matrix.names=model.names;
                if(response.contains(field)) {
                    const auto& data=response.at(field);
                    matrix.rows=data.at("rows").get<std::size_t>();
                    matrix.columns=data.at("columns").get<std::size_t>();
                    workflowApply(matrix,data);
                }
                if(matrix.entries.empty())matrix.metadata["advanced_value_state"]="unavailable";
                fields.emplace(field,workflowStore(std::move(matrix),span,false));
            }
        }
        if(operation=="ideal_decompose") {
            for(const auto* field:{"outcome","decomposition_method","generic_certificate"})
                fields.emplace(field,response.value(field,std::string{}));
            for(const auto* field:{"complete","component_count","trials"})
                fields.emplace(field,response.value(field,I(0)));
            for(const auto* field:{"quotient_dimension","radical_dimension","generic_dimension","generic_radical_dimension"})
                fields.emplace(field,response.value(field,I(-1)));
            for(const auto* field:{"primitive_element","primitive_relation"}) {
                SymbolicData scalar;
                scalar.names=model.names;
                if(response.contains(field))scalar.entries={response.at(field).get<std::string>()};
                else scalar.metadata["advanced_value_state"]="unavailable";
                fields.emplace(field,workflowStore(std::move(scalar),span,false));
            }
            for(const auto* field:{"radical_components","projectors","component_dimensions",
                                   "component_lengths","residue_degrees","factor_exponents"}) {
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                matrix.names=model.names;
                const auto data=response.value(field,SymbolicJson());
                if(data.is_object()) {
                    matrix.entries=data.at("entries").get<std::vector<std::string>>();
                    matrix.rows=data.at("rows").get<std::size_t>();
                    matrix.columns=data.at("columns").get<std::size_t>();
                } else if(data.is_array()) {
                    for(const auto& item:data)
                        matrix.entries.push_back(item.is_string()?item.get<std::string>():item.dump());
                    matrix.rows=matrix.entries.size();
                    matrix.columns=1;
                }
                if(matrix.entries.empty())matrix.metadata["advanced_value_state"]="unavailable";
                fields.emplace(field,workflowStore(std::move(matrix),span,false));
            }
        }
        if(operation=="shape_primary_decomposition") {
            for(const auto* field:{"outcome","shape_outcome"})
                fields.emplace(field,response.value(field,std::string{}));
            for(const auto* field:{"has_components","component_count","nilpotent_component_count"})
                fields.emplace(field,response.value(field,I(0)));
            fields.emplace("quotient_dimension",response.value("quotient_dimension",I(-1)));
            for(const auto* field:{"parameter_components","radical_components","coordinate_relations",
                                   "multiplicities","component_dimensions"}) {
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                matrix.names=model.names;
                const auto encoded=response.value(field,SymbolicJson());
                if(encoded.is_object()) {
                    matrix.entries=encoded.at("entries").get<std::vector<std::string>>();
                    matrix.rows=encoded.at("rows").get<std::size_t>();
                    matrix.columns=encoded.at("columns").get<std::size_t>();
                } else if(encoded.is_array()) {
                    for(const auto& item:encoded)
                        matrix.entries.push_back(item.is_string()?item.get<std::string>():item.dump());
                    matrix.rows=matrix.entries.size();
                    matrix.columns=1;
                }
                if(matrix.entries.empty())matrix.metadata["advanced_value_state"]="unavailable";
                fields.emplace(field,workflowStore(std::move(matrix),span,false));
            }
        }
        if(operation=="shape_position") {
            for(const auto* field:{"outcome","dimension_status","parameter_coordinate"})
                fields.emplace(field,symbolicReplaceNames(response.value(field,std::string{}),model.names));
            for(const auto* field:{"quotient_dimension","distinct_complex_points","distinct_real_points",
                                   "distinct_nonreal_points","is_radical"})
                fields.emplace(field,response.value(field,I(-1)));
            fields.emplace("has_point_counts",response.value("has_point_counts",I(0)));
            for(const auto* field:{"parameter_polynomial","squarefree_polynomial"}) {
                SymbolicData scalar;
                scalar.names=model.names;
                if(response.contains(field))scalar.entries={response.at(field).get<std::string>()};
                else scalar.metadata["advanced_value_state"]="unavailable";
                fields.emplace(field,workflowStore(std::move(scalar),span,false));
            }
            SymbolicData coordinates;
            coordinates.type=Type::SymbolicMatrix;
            coordinates.names=model.names;
            coordinates.entries=response.value("coordinate_polynomials",std::vector<std::string>{});
            coordinates.rows=coordinates.entries.size();
            if(coordinates.entries.empty())coordinates.metadata["advanced_value_state"]="unavailable";
            fields.emplace("coordinate_polynomials",workflowStore(std::move(coordinates),span,false));
        }
        if(operation=="primary_univariate"||operation=="principal_primary") {
            const bool principal=operation=="principal_primary";
            fields.emplace("outcome",response.value("outcome",std::string{}));
            if(principal)
                for(const auto* field:{"component_count","is_radical"})
                    fields.emplace(field,response.value(field,I(0)));
            for(const auto* key:{"monic_generator","radical_generator","generator_scale"}) {
                if(!principal&&std::string_view(key)=="generator_scale")continue;
                SymbolicData value;
                if(response.contains(key)) {
                    value.entries={response.at(key).get<std::string>()};
                    value.names=model.names;
                } else {
                    value.rows=value.columns=0;
                    value.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(key,workflowStore(std::move(value),span,false));
            }
            for(const auto* key:{"bezout","multiplicities"}) {
                if(principal&&std::string_view(key)=="bezout")continue;
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                matrix.columns=1;
                matrix.rows=0;
                if(response.contains(key)) {
                    for(const auto& item:response.at(key))
                        matrix.entries.push_back(item.is_string()?item.get<std::string>():item.dump());
                    matrix.rows=matrix.entries.size();
                    matrix.names=model.names;
                } else matrix.metadata["advanced_value_state"]="unavailable";
                fields.emplace(key,workflowStore(std::move(matrix),span,false));
            }
        }
        if(operation=="ode_taylor") {
            for(const auto* key:{"outcome","coefficient_order","compatibility"})
                fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"degree","verified_orders","first_failed_constraint"})
                fields.emplace(key,response.value(key,I(0)));
            fields.emplace("first_failure_order",response.value("first_failure_order",I(-1)));
            SymbolicData residuals;
            residuals.type=Type::SymbolicMatrix;
            if(const auto item=response.find("constraint_residuals");item!=response.end()) {
                residuals.rows=item->at("rows").get<std::size_t>();
                residuals.columns=item->at("columns").get<std::size_t>();
                workflowApply(residuals,*item);
            } else {
                residuals.rows=0;
                residuals.columns=0;
                residuals.metadata["advanced_value_state"]="unavailable";
            }
            fields.emplace("constraint_residuals",workflowStore(std::move(residuals),span,false));
        }
        if(symbolic::trajectoryOperation(operation)) {
            for(const auto* field:symbolic::trajectoryCounts)
                fields.emplace(field,response.value(field,I(0)));
            for(const auto* field:symbolic::trajectoryDescriptions) {
                const auto item=response.find(field);
                fields.emplace(field,item==response.end()?std::string{}:
                    symbolicReplaceNames(item->is_string()?item->get<std::string>():item->dump(),model.names));
            }
            fields.emplace("closure",I(response.value("closure",false)));
            SymbolicData guard;
            guard.names=model.names;
            if(const auto item=response.find("input_regularity_guard");item!=response.end())
                guard.entries={item->get<std::string>()};
            else guard.metadata["advanced_value_state"]="unavailable";
            fields.emplace("input_regularity_guard",workflowStore(std::move(guard),span,false));
            SymbolicData law;
            law.type=Type::SymbolicMatrix;
            law.names=model.names;
            if(const auto item=response.find("input_derivative_graph");item!=response.end()) {
                law.rows=item->at("rows").get<std::size_t>();
                law.columns=item->at("columns").get<std::size_t>();
                workflowApply(law,*item);
            } else {
                law.rows=0;
                law.columns=0;
                law.metadata["advanced_value_state"]="unavailable";
            }
            fields.emplace("input_derivative_graph",workflowStore(std::move(law),span,false));
        }
        if(operation=="differential_identifiability") {
            for(const auto* field:symbolic::differentialIdentifiabilityCounts)
                fields.emplace(field,response.value(field,I(0)));
            for(const auto* field:symbolic::differentialIdentifiabilityDescriptions) {
                const auto item=response.find(field);
                fields.emplace(field,item==response.end()?std::string{}:
                    (item->is_string()?item->get<std::string>():symbolicReplaceNames(item->dump(),model.names)));
            }
            fields.emplace("closure",I(response.value("closure",false)));
        }
        if(operation=="ideal_syzygies") {
            for(const auto* key:{"generator_count","critical_pairs_verified","groebner_basis_size"})
                fields.emplace(key,response.value(key,I(0)));
        }
        if(operation=="reconstruct_recurrence"||operation=="operator_series_recurrence") {
            fields.emplace("outcome",response.value("outcome",std::string{}));
            for(const auto* key:{"recurrence_order","coefficient_degree"})
                fields.emplace(key,response.value(key,I(-1)));
            if(operation=="reconstruct_recurrence") {
                for(const auto* key:{"training_equations","holdout_equations_checked","first_failed_index"})
                    fields.emplace(key,response.value(key,I(-1)));
                fields.emplace("holdout_residual",response.value("holdout_residual",std::string{}));
            } else {
                fields.emplace("equation_offset",response.value("equation_offset",I(-1)));
                SymbolicData initial;
                initial.type=Type::SymbolicMatrix;
                initial.names=model.names;
                if(const auto entry=response.find("initial_constraints");entry!=response.end()) {
                    initial.rows=entry->at("rows").get<std::size_t>();
                    initial.columns=entry->at("columns").get<std::size_t>();
                    workflowApply(initial,*entry);
                } else {
                    initial.rows=0;
                    initial.columns=0;
                    initial.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace("initial_constraints",workflowStore(std::move(initial),span,false));
            }
        }
        if(operation=="ramified_series") {
            for(const auto* key:{"outcome","at"})fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"matching_branches","valuation","ramification","residual_order","branch_count",
                                 "selected_branch","unresolved_count","exact_branch","field_degree"})
                fields.emplace(key,response.value(key,I(0)));
            fields.emplace("branches",symbolicReplaceNames(response.value("branches",SymbolicJson::array()).dump(),model.names));
            SymbolicData modulus,isolator;
            modulus.type=Type::Symbolic;
            modulus.names=model.names;
            isolator.type=Type::SymbolicMatrix;
            isolator.names=model.names;
            if(const auto item=response.find("field_polynomial");item!=response.end()) {
                modulus.entries={item->get<std::string>()};
                const auto& box=response.at("field_isolator");
                isolator.rows=2;
                isolator.columns=1;
                workflowApply(isolator,box);
            } else {
                modulus.metadata["advanced_value_state"]="unavailable";
                isolator.rows=0;
                isolator.columns=0;
                isolator.metadata["advanced_value_state"]="unavailable";
            }
            fields.emplace("field_polynomial",workflowStore(std::move(modulus),span,false));
            fields.emplace("field_isolator",workflowStore(std::move(isolator),span,false));
        }
        if(operation=="operator_factor"||operation=="operator_closure") {
            const bool factor=operation=="operator_factor";
            static constexpr std::array factorNames{"right_factor","remainder","exterior_vector"};
            static constexpr std::array closureNames{"left_multiplier","right_multiplier","left_bezout","right_bezout"};
            const auto names=factor?std::span<const char* const>{factorNames}:std::span<const char* const>{closureNames};
            for(const auto* key:names) {
                SymbolicData data;
                data.type=Type::SymbolicMatrix;
                data.names=model.names;
                if(const auto item=response.find(key);item!=response.end()) {
                    data.rows=item->at("rows").get<std::size_t>();
                    data.columns=item->at("columns").get<std::size_t>();
                    workflowApply(data,*item);
                } else {
                    data.rows=0;
                    data.columns=0;
                    data.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(key,workflowStore(std::move(data),span,false));
            }
            if(factor) {
                SymbolicData witness;
                witness.type=Type::Symbolic;
                witness.names=model.names;
                if(const auto item=response.find("solution_witness");item!=response.end()) {
                    workflowApply(witness,{{"entries",SymbolicJson::array({*item})},
                        {"conditions",response.value("solution_witness_conditions",SymbolicJson::array())}});
                } else witness.metadata["advanced_value_state"]="unavailable";
                fields.emplace("solution_witness",workflowStore(std::move(witness),span,false));
                SymbolicData wronskian;
                wronskian.names=model.names;
                if(const auto item=response.find("wronskian_witness");item!=response.end()) {
                    workflowApply(wronskian,{{"entries",SymbolicJson::array({*item})},
                        {"conditions",response.value("conditions",SymbolicJson::array())}});
                } else wronskian.metadata["advanced_value_state"]="unavailable";
                fields.emplace("wronskian_witness",workflowStore(std::move(wronskian),span,false));
                fields.emplace("verification_method",response.value("verification_method",std::string{}));
                fields.emplace("exterior_attempts",response.value("exterior_attempts",SymbolicJson::array()).dump());
                for(const auto* key:{"exterior_dimension","exterior_kernel_dimension","exterior_search_complete",
                                     "rank_one_search_complete","rank_one_families_tested","rank_one_residue_tuples"})
                    fields.emplace(key,response.value(key,I(0)));
                fields.emplace("gauge_mode",response.value("gauge_mode",std::string{}));
                fields.emplace("fuchsian_data",response.value("fuchsian_data",SymbolicJson::object()).dump());
                for(const auto* key:{"fuchsian_gauge","polynomial_witness","logarithmic_derivative","exterior_logarithmic_gauge"}) {
                    SymbolicData certificate;
                    certificate.names=model.names;
                    if(const auto item=response.find(key);item!=response.end()) {
                        workflowApply(certificate,{{"entries",SymbolicJson::array({*item})},
                            {"conditions",response.value("conditions",SymbolicJson::array())}});
                    } else certificate.metadata["advanced_value_state"]="unavailable";
                    fields.emplace(key,workflowStore(std::move(certificate),span,false));
                }
                fields.emplace("outcome",response.value("outcome",std::string{}));
                for(const auto* key:{"left_order","right_order","result_order"})
                    fields.emplace(key,response.value(key,I(-1)));
            }
        }
        if(operation=="operator_adjoint") {
            for(const auto* key:{"left_order","result_order"})
                fields.emplace(key,response.value(key,I(-1)));
            fields.emplace("self_adjoint",response.value("self_adjoint",I(0)));
            for(const auto* key:{"coefficient_order","verification_method"})
                fields.emplace(key,response.value(key,std::string{}));
        }
        if(operation=="operator_transform") {
            for(const auto* key:{"left_order","result_order","state_dimension"})
                fields.emplace(key,response.value(key,I(0)));
            for(const auto* key:{"transform","coefficient_order","verification_method"})
                fields.emplace(key,response.value(key,std::string{}));
        }
        if(symbolic::differentialOperatorOperation(operation)) {
            fields.emplace("left_order",response.value("left_order",I(-1)));
            fields.emplace("verification_method",response.value("verification_method",std::string{}));
            if(operation=="operator_closure") {
                fields.emplace("state_dimension",response.value("state_dimension",I(0)));
                fields.emplace("closure",response.value("closure",std::string{}));
            }
            if(operation!="operator_apply") {
                fields.emplace("right_order",response.value("right_order",I(-1)));
                fields.emplace("result_order",response.value("result_order",I(-1)));
                fields.emplace("coefficient_order",response.value("coefficient_order",std::string{}));
            }
        }
        if(operation=="dae_analytic_lift") {
            for(const auto* key:{"outcome","chart_method"})
                fields.emplace(key,response.value(key,std::string{}));
            fields.emplace("chart_certificate",
                           symbolicReplaceNames(response.value("chart_certificate",SymbolicJson::object()).dump(),model.names));
            for(const auto* key:{"source_jet_rank","source_jet_singular","unique_in_chart","jet_order",
                                 "independent_coordinates","algebraic_coordinates","free_chart_rate_count",
                                 "regularized_branch_count","stationary_alternative_verified"})
                fields.emplace(key,response.value(key,I(0)));
            for(const auto* key:{"chart_determinant","determinant_at_anchor","initial_jet","chart_rates"}) {
                SymbolicData data;
                data.names=model.names;
                const bool jet=std::string_view(key)=="initial_jet";
                const bool rates=std::string_view(key)=="chart_rates";
                if(jet||rates)data.type=Type::SymbolicMatrix;
                if(const auto item=response.find(key);item!=response.end()) {
                    data.entries=jet||rates?item->get<std::vector<std::string>>():
                                             std::vector<std::string>{item->get<std::string>()};
                    data.columns=jet?model.columns:1;
                    data.rows=data.entries.size()/data.columns;
                    if(rates&&response.contains("conditions"))data.conditions=response.at("conditions");
                } else {
                    data.rows=0;
                    data.columns=0;
                    data.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(key,workflowStore(std::move(data),span,false));
            }
        }
        if(symbolic::differentialJetRingOperation(operation)) {
            fields.emplace("verification_scope",response.value("verification_scope",std::string{}));
            const auto putMatrix=[&](const char* field,const char* key,bool rectangular=false) {
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                matrix.names=model.names;
                const auto encoded=response.value(key,SymbolicJson::array());
                matrix.rows=encoded.size();
                matrix.columns=encoded.empty()?0:rectangular?encoded.front().size():1;
                for(const auto& row:encoded) {
                    if(rectangular) {
                        for(const auto& item:row)matrix.entries.push_back(item.get<std::string>());
                    } else {
                        matrix.entries.push_back(row.get<std::string>());
                    }
                }
                if(matrix.entries.empty())matrix.metadata["advanced_value_state"]="empty";
                fields.emplace(field,workflowStore(std::move(matrix),span,false));
            };
            const auto putBranches=[&](const char* key) {
                fields.emplace(key,symbolicReplaceNames(response.value(key,SymbolicJson::array()).dump(),model.names));
            };
            if(operation=="discover_invariant_branches") {
                for(const auto* field:{"component_count","candidate_count","factored_seed_count"})
                    fields.emplace(field,response.value(field,I(0)));
                putBranches("components");
                putMatrix("cofactors","cofactors");
            } else {
                for(const auto* field:{"jet_order","prolonged_count"})
                    fields.emplace(field,response.value(field,I(0)));
                putMatrix("prolonged_generators","prolonged_generators");
                if(operation=="differential_normal_form") {
                    fields.emplace("ranking",response.value("ranking",std::string{}));
                    putMatrix("basis","basis");
                    putMatrix("basis_certificates","basis_certificates",true);
                    putMatrix("query_certificates","query_certificates",true);
                } else {
                    for(const auto* field:{"keep_order","component_count","excluded_component_count",
                                           "unsaturated_count","persistent_rank"})
                        fields.emplace(field,response.value(field,I(0)));
                    putBranches("components");
                    putBranches("excluded_components");
                    fields.emplace("projection_scope",response.value("projection_scope",std::string{}));
                    putMatrix("projection_certificates","membership_certificates",true);
                }
            }
        }
        if(operation=="dae_decompose") {
            for(const auto* field:{"outcome","singular_status"})
                fields.emplace(field,response.value(field,std::string{}));
            fields.emplace("jet_graph_kind",response.value("jet_graph_kind",std::string("unavailable")));
            fields.emplace("time_symbol",symbolicReplaceNames(response.value("time_symbol",std::string{}),model.names));
            fields.emplace("components",symbolicReplaceNames(
                response.value("components",SymbolicJson::array()).dump(),model.names));
            for(const auto* field:{"complete","regular_complete","component_count","singular_acceleration_checked",
                                       "jet_graph_verified","prolongation_rounds","free_velocity_count",
                                       "regular_component_count","singular_component_count"})
                fields.emplace(field,response.value(field,I(0)));
            for(const auto* key:{"velocity_jacobian_determinant","regular_domain_factor","jet_guard"}) {
                SymbolicData factor;
                factor.names=model.names;
                if(response.contains(key))factor.entries={response.at(key).get<std::string>()};
                else factor.metadata["advanced_value_state"]="unavailable";
                fields.emplace(key,workflowStore(std::move(factor),span,false));
            }
            SymbolicData acceleration;
            acceleration.type=Type::SymbolicMatrix;
            acceleration.names=model.names;
            acceleration.entries=response.value("acceleration_numerators",std::vector<std::string>{});
            acceleration.rows=acceleration.entries.size();
            acceleration.columns=acceleration.rows?1:0;
            if(acceleration.entries.empty())acceleration.metadata["advanced_value_state"]="unavailable";
            fields.emplace("acceleration_numerators",workflowStore(std::move(acceleration),span,false));
        }
        if(operation=="differential_characteristic_decompose") {
            fields.emplace("outcome",response.value("outcome",std::string{}));
            for(const auto* key:{"complete","component_count","singular_split_count","discarded_count","unresolved_count",
                                     "free_rate_component_count","hidden_constraint_rounds"})
                fields.emplace(key,response.value(key,I(0)));
            for(const auto* key:{"components","splits","unresolved"})
                fields.emplace(key,symbolicReplaceNames(response.value(key,SymbolicJson::array()).dump(),model.names));
        }
        if(operation=="differential_decompose") {
            fields.emplace("outcome",response.value("outcome",std::string{}));
            fields.emplace("time_symbol",symbolicReplaceNames(response.value("time_symbol",std::string{}),model.names));
            for(const auto* field:{"component_count","discarded_count","unresolved_count","complete",
                                   "constraint_count","seed_reduction_count","control_count"})
                fields.emplace(field,response.value(field,I(0)));
            fields.emplace("seed_reductions",
                symbolicReplaceNames(response.value("seed_reductions",SymbolicJson::array()).dump(),model.names));
            fields.emplace("components",symbolicReplaceNames(response.value("components",SymbolicJson::array()).dump(),model.names));
            SymbolicData domain;
            domain.names=model.names;
            if(response.contains("domain_factor"))domain.entries={response.at("domain_factor").get<std::string>()};
            else domain.metadata["advanced_value_state"]="unavailable";
            fields.emplace("domain_factor",workflowStore(std::move(domain),span,false));
        }
        if(operation=="differential_jet_fiber") {
            fields.emplace("outcome",response.value("outcome",std::string{}));
            auto domain=response.value("domain_conditions",SymbolicJson::array());
            for(auto& condition:domain)
                condition["expression"]=symbolicReplaceNames(condition.at("expression").get<std::string>(),model.names);
            fields.emplace("domain_conditions",domain.dump());
            for(const auto* key:{"quotient_dimension","distinct_real_points","distinct_complex_points"})
                fields.emplace(key,response.value(key,I(-1)));
            fields.emplace("has_point_counts",response.value("has_point_counts",I(0)));
            SymbolicData formulas,guard;
            formulas.type=Type::SymbolicMatrix;
            formulas.names=guard.names=model.names;
            const auto encoded=response.value("jet_formulas",SymbolicJson::object());
            formulas.entries=encoded.value("entries",std::vector<std::string>{});
            formulas.rows=encoded.value("rows",std::size_t{0});
            formulas.columns=encoded.value("columns",std::size_t{0});
            if(formulas.entries.empty())formulas.metadata["advanced_value_state"]="unavailable";
            if(response.contains("localization_guard"))
                guard.entries={response.at("localization_guard").get<std::string>()};
            else guard.metadata["advanced_value_state"]="unavailable";
            fields.emplace("jet_formulas",workflowStore(std::move(formulas),span,false));
            fields.emplace("localization_guard",workflowStore(std::move(guard),span,false));
        }
        if(operation=="verify_lie_symmetry") {
            fields.emplace("outcome",response.value("outcome",std::string{}));
            fields.emplace("time_symbol",symbolicReplaceNames(response.value("time_symbol",std::string{}),model.names));
            fields.emplace("domain_conditions",
                symbolicReplaceNames(response.value("domain_conditions",SymbolicJson::array()).dump(),model.names));
            for(const auto* key:{"symmetry_verified","nontrivial_generator","nonzero_characteristic"})
                fields.emplace(key,response.value(key,I(0)));
            SymbolicData characteristic;
            characteristic.type=Type::SymbolicMatrix;
            characteristic.names=model.names;
            if(const auto item=response.find("characteristic");item!=response.end()) {
                characteristic.rows=item->at("rows").get<std::size_t>();
                characteristic.columns=item->at("columns").get<std::size_t>();
                workflowApply(characteristic,*item);
            } else {
                characteristic.rows=0;
                characteristic.columns=0;
                characteristic.metadata["advanced_value_state"]="unavailable";
            }
            fields.emplace("characteristic",workflowStore(std::move(characteristic),span,false));
        }
        if(operation=="discover_rational_integrals") {
            fields.emplace("outcome",response.value("outcome",std::string{}));
            fields.emplace("factor_count",response.value("factor_count",I(0)));
        }
        if(operation=="restrict_polynomial_flow") {
            fields.emplace("outcome",response.value("outcome",std::string{}));
            for(const auto* key:{"inverse_verified","invariance_verified"})
                fields.emplace(key,response.value(key,I(0)));
            SymbolicData residual;
            residual.type=Type::SymbolicMatrix;
            residual.names=model.names;
            if(const auto found=response.find("tangency");found!=response.end()) {
                residual.rows=found->at("rows").get<std::size_t>();
                residual.columns=found->at("columns").get<std::size_t>();
                workflowApply(residual,*found);
            } else residual.metadata["advanced_value_state"]="unavailable";
            fields.emplace("tangency",workflowStore(std::move(residual),span,false));
        }
        if(operation=="integrability_test") {
            for(const auto* key:{"basis_dimension","degree","generic_functional_rank","full_local_reduction"})
                fields.emplace(key,response.value(key,I(0)));
            SymbolicData minor;
            minor.names=model.names;
            if(const auto value=response.find("nonzero_rank_minor");value!=response.end())
                minor.entries={value->get<std::string>()};
            else minor.metadata["advanced_value_state"]="unavailable";
            fields.emplace("nonzero_rank_minor",workflowStore(std::move(minor),span,false));
        }
        if(operation=="search_time_symmetries") {
            for(const auto* key:{"basis_dimension","degree","determining_rank"})
                fields.emplace(key,response.value(key,I(0)));
            SymbolicData denominator;
            denominator.names=model.names;
            if(const auto found=response.find("denominator");found!=response.end())
                denominator.entries={found->get<std::string>()};
            else denominator.metadata["advanced_value_state"]="unavailable";
            fields.emplace("denominator",workflowStore(std::move(denominator),span,false));
        }
        if(operation=="reduce_integral_level") {
            fields.emplace("outcome",response.value("outcome",std::string{}));
            fields.emplace("coordinate",response.value("coordinate",I(0)));
            for(const auto* key:{"level_graph","tangency_residual"}) {
                SymbolicData data;
                data.names=model.names;
                if(const auto found=response.find(key);found!=response.end()) {
                    data.entries={found->get<std::string>()};
                    if(response.contains("conditions"))data.conditions=response.at("conditions");
                } else data.metadata["advanced_value_state"]="unavailable";
                fields.emplace(key,workflowStore(std::move(data),span,false));
            }
        }
        if(operation=="restrict_affine_flow") {
            fields.emplace("outcome",response.value("outcome",std::string{}));
            fields.emplace("parameter_conditions",
                symbolicReplaceNames(response.value("parameter_conditions",SymbolicJson::array()).dump(),model.names));
            for(const auto* key:{"ambient_dimension","reduced_dimension","chart_rank","inverse_verified","invariance_verified"})
                fields.emplace(key,response.value(key,I(0)));
            for(const auto* key:{"embedding_map","coordinate_map","invariance_residual"}) {
                SymbolicData value;
                value.type=Type::SymbolicMatrix;
                value.names=model.names;
                if(const auto item=response.find(key);item!=response.end()) {
                    value.rows=item->at("rows").get<std::size_t>();
                    value.columns=item->at("columns").get<std::size_t>();
                    workflowApply(value,*item);
                } else {
                    value.rows=0;
                    value.columns=0;
                    value.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(key,workflowStore(std::move(value),span,false));
            }
        }
        if(operation=="differential_eliminate") {
            fields.emplace("outcome",response.value("outcome",std::string{}));
            auto domain=response.value("domain_conditions",SymbolicJson::array());
            for(auto& guard:domain)
                guard["expression"]=symbolicReplaceNames(guard.at("expression").get<std::string>(),model.names);
            fields.emplace("domain_conditions",domain.dump());
            fields.emplace("branch_status",response.value("branch_status",std::string{}));
            auto branch=response.value("branch_conditions",SymbolicJson::array());
            for(auto& equality:branch)
                equality["expression"]=symbolicReplaceNames(equality.at("expression").get<std::string>(),model.names);
            fields.emplace("branch_conditions",branch.dump());
            fields.emplace("time_symbol",symbolicReplaceNames(response.value("time_symbol",std::string{}),model.names));
            fields.emplace("checked_relations",
                symbolicReplaceNames(response.value("checked_relations",SymbolicJson::array()).dump(),model.names));
            for(const auto* field:{"derivative_order","relation_count","branch_constraint_count",
                                   "verified_relation_count","nonzero_residual_count"})
                fields.emplace(field,response.value(field,I(0)));
        }
        if(operation=="observable_ode") {
            for(const auto* field:{"derivative_order","searched_order"})
                fields.emplace(field,response.value(field,I(-1)));
            fields.emplace("outcome",response.value("outcome",std::string{}));
        }
        if(operation=="shapley_finite"||operation=="shapley_gaussian_polynomial"||operation=="shapley_student_t"||
           operation=="shapley_polynomial_density") {
            for(const auto* field:{"has_effects","input_count","subset_count","subsets_evaluated"})
                fields.emplace(field,response.value(field,I(0)));
            if(operation=="shapley_finite")for(const auto* field:{"support_size","zero_weight_rows"})
                fields.emplace(field,response.value(field,I(0)));
            for(const auto* field:{"outcome","coefficient_domain"})fields.emplace(field,response.value(field,std::string{}));
            for(const auto* field:{"response_mean","response_variance"}) {
                SymbolicData scalar;
                if(response.contains(field))scalar.entries={response.at(field).get<std::string>()};
                else scalar.metadata["advanced_value_state"]="unavailable";
                fields.emplace(field,workflowStore(std::move(scalar),span,false));
            }
            const auto matrixField=[&](const char* name) {
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                const auto data=response.find(name);
                if(data!=response.end()) {
                    matrix.rows=data->at("rows").get<std::size_t>();
                    matrix.columns=data->at("columns").get<std::size_t>();
                    workflowApply(matrix,*data);
                } else {
                    matrix.rows=matrix.columns=0;
                    matrix.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(name,workflowStore(std::move(matrix),span,false));
            };
            matrixField("variance_contributions");
            if(operation=="shapley_polynomial_density") {
                for(const auto* key:{"certified_density_boxes","exact_subset_count"})
                    fields.emplace(key,response.value(key,I(0)));
                fields.emplace("subset_variances",response.value("subset_variances",SymbolicJson::array()).dump());
                SymbolicData mass;
                if(response.contains("density_mass"))mass.entries={response.at("density_mass").get<std::string>()};
                else mass.metadata["advanced_value_state"]="unavailable";
                fields.emplace("density_mass",workflowStore(std::move(mass),span,false));
            }
            if(operation=="shapley_student_t") {
                matrixField("explained_variances");
                SymbolicData dof;
                if(response.contains("degrees_of_freedom"))
                    dof.entries={response.at("degrees_of_freedom").get<std::string>()};
                else dof.metadata["advanced_value_state"]="unavailable";
                fields.emplace("degrees_of_freedom",workflowStore(std::move(dof),span,false));
            }
        }
        if(operation=="certify_rational_dimension_scales") {
            for(const auto* key:{"boxes_checked","root_bits"})fields.emplace(key,response.value(key,I(0)));
            fields.emplace("outcome",response.value("outcome",std::string{}));
            fields.emplace("scale_certificate",
                symbolicReplaceNames(response.value("scale_certificate",SymbolicJson::array()).dump(),model.names));
            for(const auto* key:{"anchor_exponents","anchor_intervals","reciprocal_scales"}) {
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                if(const auto entry=response.find(key);entry!=response.end()) {
                    matrix.rows=entry->at("rows").get<std::size_t>();
                    matrix.columns=entry->at("columns").get<std::size_t>();
                    workflowApply(matrix,*entry);
                } else {
                    matrix.rows=matrix.columns=0;
                    matrix.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(key,workflowStore(std::move(matrix),span,false));
            }
        }
        if(operation=="dimension_scales") {
            for(const auto* key:{"dimension_rank","quantities","problem_column","root_degree","root_bits"})
                fields.emplace(key,response.value(key,I(0)));
            for(const auto* key:{"outcome","radicand","anchor_mode"})fields.emplace(key,response.value(key,std::string{}));
            for(const auto* key:{"anchor_exponents","anchor_columns","reciprocal_scales","latent_exponents"}) {
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                if(response.contains(key)) {
                    const auto& entry=response.at(key);
                    matrix.rows=entry.at("rows").get<std::size_t>();
                    matrix.columns=entry.at("columns").get<std::size_t>();
                    workflowApply(matrix,entry);
                } else {
                    matrix.rows=matrix.columns=0;
                    matrix.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(key,workflowStore(std::move(matrix),span,false));
            }
        }
        if(operation=="reduce_dimensionless_search") {
            for(const auto* key:{"dimension_rank","groups","candidate_count","class_count","discarded_count"})
                fields.emplace(key,response.value(key,I(-1)));
            fields.emplace("basis_scope",response.value("basis_scope",std::string{}));
            for(const auto* key:{"group_exponents","group_values"}) {
                SymbolicData matrix;
                matrix.type=Type::SymbolicMatrix;
                if(response.contains(key)) {
                    const auto& entry=response.at(key);
                    matrix.rows=entry.at("rows").get<std::size_t>();
                    matrix.columns=entry.at("columns").get<std::size_t>();
                    workflowApply(matrix,entry);
                } else {
                    matrix.rows=matrix.columns=0;
                    matrix.metadata["advanced_value_state"]="unavailable";
                }
                fields.emplace(key,workflowStore(std::move(matrix),span,false));
            }
        }
        if(operation=="dimensionless_groups") {
            for(const auto* key:symbolic::dimensionlessGroupCounts)fields.emplace(key,response.value(key,I(-1)));
            fields.emplace("basis_scope",response.value("basis_scope",std::string{}));
        }
        fields.emplace("value",workflowStore(std::move(model),span,false));
        if(operation=="shapley_finite"||operation=="shapley_gaussian_polynomial"||operation=="shapley_student_t"||
           operation=="shapley_polynomial_density")
            fields.emplace("effects",fields.at("value"));
        return makeRecord(std::move(fields),span);
    }

    std::optional<OutputEvent> advancedDisplay(const Value& value,SourceSpan span) {
        const auto* fields=recordFields(value);
        if(fields&&fields->contains("caputo_descriptor")&&fields->contains("equations")) {
            (void)fractionalModelData(value,span);
            return workflowRender(**std::get_if<SymbolicValue>(&fields->at("equations")),span);
        }
        if(!fields||!fields->contains("has_value")||!fields->contains("provider")||
           !fields->contains("graph")||!fields->contains("conditions"))return {};
        const auto field=[&](const char* key) -> const std::string* {
            const auto it=fields->find(key);
            return it==fields->end()?nullptr:std::get_if<std::string>(&it->second);
        };
        const auto* s=field("execution"),*text=field("text"),*latex=field("latex");
        const auto* verification=field("verification"),*coverage=field("coverage");
        if(!s||!text||!latex||!verification||!coverage)return {};
        OutputEvent out;
        out.kind=OutputEvent::Kind::Mathematics;
        out.span=span;
        out.text=*text;
        out.latex=*latex;
        if(const auto native=fields->find("value");native!=fields->end())
            if(const auto* item=std::get_if<SymbolicValue>(&native->second);item&&!(*item)->entries.empty()) {
                auto rendered=workflowRender(**item,span);
                out.source=std::move(rendered.source);
                out.views=std::move(rendered.views);
            }
        const auto* humanConditions=field("data");
        if(humanConditions) {
            const auto data=SymbolicJson::parse(*humanConditions,nullptr,false);
            if(data.is_object()&&data.contains("condition_text")&&data["condition_text"].is_string()) {
                const auto conditions=data["condition_text"].get<std::string>();
                if(!conditions.empty()&&out.views.empty())
                    out.views.push_back({"Conditions",conditions,{},data.value("condition_latex",std::string{})});
            }
        }
        if(*s!="completed"||*verification!="unchecked")
            out.views.push_back({"Calculation details",*s+" | "+*verification+" | "+*coverage,{},{}});
        return out;
    }

    Value advancedSymbolic(const Expr& expression,std::size_t depth) {
        const auto span=expression.span;
        const auto& args=expression.children;
        const auto lift=[&](std::size_t i){return workflowLift(*args.at(i),depth+1);};
        if(expression.text=="symform") {
            const auto operation=std::get<std::string>(evaluate(*args[0],depth+1));
            const bool vectorAction=operation=="interior"||operation=="lie";
            if(operation!="exterior"&&operation!="wedge"&&!vectorAction)
                fail("R2560","Use exterior, wedge, interior, or lie for the form operation.",span);
            auto model=lift(1);
            auto variables=lift(2);
            const auto ids=workflowSymbols(variables,span);
            workflowMerge(model,variables);
            const auto settings=evaluate(*args[3],depth+1);
            const auto* fields=recordFields(settings);
            if(!fields||!fields->contains("degree"))
                fail("R2560","Form options must specify degree.",span);
            auto request=workflowRequest(model,operation);
            request["variables"]=ids;
            request["degree"]=integer(fields->at("degree"),span);
            if(operation=="wedge") {
                if(!fields->contains("other_degree")||!fields->contains("other"))
                    fail("R2560","Wedge options require other and other_degree.",span);
                const auto other=workflowLiftValue(fields->at("other"),span);
                workflowMerge(model,other);
                request["other_degree"]=integer(fields->at("other_degree"),span);
                request["other_entries"]=other.entries;
                request["conditions"]=model.conditions;
                request["domain"]=model.complex?"complex":"real";
                request["approximate"]=model.approximate;
            }
            if(vectorAction) {
                if(!fields->contains("vector")||fields->size()!=2)
                    fail("R2560","An interior or Lie derivative needs options(degree=...,vector=column).",span);
                const auto vector=workflowLiftValue(fields->at("vector"),span);
                if((vector.type!=Type::Symbolic&&vector.type!=Type::SymbolicMatrix)||
                   vector.columns!=1||vector.rows!=ids.size()||vector.complex||vector.approximate)
                    fail("R2560","Supply an exact real vector field with one component per coordinate.",span);
                workflowMerge(model,vector);
                request["vector_entries"]=vector.entries;
                request["conditions"]=model.conditions;
                request["domain"]=model.complex?"complex":"real";
                request["approximate"]=model.approximate;
            }
            const auto result=workflowInvoke(std::move(request),span);
            workflowApply(model,result);
            model.type=Type::SymbolicMatrix;
            model.rows=result.at("rows").get<std::size_t>();
            model.columns=1;
            model.metadata={{"form_degree",result.at("degree")},{"form_indices",result.at("indices")}};
            if(model.entries.empty())model.metadata["advanced_value_state"]="empty";
            return workflowStore(std::move(model),span,false);
        }
        if(expression.text=="symeulerlagrange") {
            auto model=lift(0);
            auto request=SymbolicJson::object();
            for(std::size_t i=1;i<4;++i) {
                auto value=lift(i);
                static constexpr const char* keys[]{"coordinates","velocities","accelerations"};
                request[keys[i-1]]=workflowSymbols(value,span);
                workflowMerge(model,value);
            }
            if(args.size()==5) {
                auto time=lift(4);
                request["time"]=workflowBareSymbol(time,span);
                workflowMerge(model,time);
            }
            request.update(workflowRequest(model,"euler_lagrange"));
            const auto solved=workflowInvoke(std::move(request),span);
            workflowApply(model,solved);
            model.type=Type::SymbolicMatrix;
            model.rows=solved.at("rows").get<std::size_t>();
            model.columns=1;
            return workflowStore(std::move(model),span,false);
        }
        if(expression.text=="symfrechet") {
            auto data=lift(0);
            auto variables=lift(1);
            const auto coordinates=workflowSymbols(variables,span);
            workflowMerge(data,variables);
            SymbolicJson options=SymbolicJson::object();
            bool tensor=false;
            if(args[2]->type==Type::Record) {
                const auto supplied=evaluate(*args[2],depth+1);
                const auto* fields=recordFields(supplied);
                if(args.size()!=3||!fields)fail("R2560","Use one differential settings record.",span);
                if(fields->contains("directions")) {
                    if(fields->size()!=1+static_cast<std::size_t>(fields->contains("repeats")))
                        fail("R2560","Use a direction matrix and optional positive repetition counts for a contraction.",span);
                    const auto matrix=workflowLiftValue(fields->at("directions"),span);
                    if((matrix.type!=Type::SymbolicMatrix&&matrix.type!=Type::Symbolic)||
                       !matrix.rows||matrix.rows>256||matrix.columns!=coordinates.size()||
                       matrix.entries.size()!=matrix.rows*matrix.columns)
                        fail("R2560","A direction matrix has 1 to 256 rows and one column per coordinate.",span);
                    workflowMerge(data,matrix);
                    auto rows=SymbolicJson::array();
                    for(std::size_t row=0;row<matrix.rows;++row) {
                        const auto begin=matrix.entries.begin()+row*matrix.columns;
                        rows.push_back(std::vector<std::string>(begin,begin+matrix.columns));
                    }
                    options["directions"]=std::move(rows);
                    if(fields->contains("repeats")) {
                        const auto counts=numericVector(fields->at("repeats"),span,false);
                        if(counts.size()!=matrix.rows)
                            fail("R2560","Give one repetition count per direction row.",span);
                        auto repeats=SymbolicJson::array();
                        I total=0;
                        for(const auto count:counts) {
                            if(!std::isfinite(count)||count<1||count>256-total||std::floor(count)!=count)
                                fail("R2560","Direction repetitions must be positive integers and total at most 256.",span);
                            total+=static_cast<I>(count);
                            repeats.push_back(static_cast<I>(count));
                        }
                        options["direction_repeats"]=std::move(repeats);
                    }
                } else {
                    tensor=true;
                    if(!fields->contains("order")||
                       fields->size()!=1+static_cast<std::size_t>(fields->contains("indices")||fields->contains("symmetric")))
                        fail("R2560","Supply differential order with either indices or symmetric storage.",span);
                    if(fields->contains("symmetric")) {
                        const auto* flag=std::get_if<I>(&fields->at("symmetric"));
                        if(!flag||*flag!=1)fail("R2560","Use symmetric=1 to select unique mixed partials.",span);
                        options["symmetric_tensor"]=true;
                    }
                    const auto* order=std::get_if<I>(&fields->at("order"));
                    if(!order||*order<1||*order>256)
                        fail("R2560","Differential tensor order must be an integer from 1 to 256.",span);
                    options["tensor_order"]=*order;
                    if(fields->contains("indices")) {
                        const auto matrix=numericArray(fields->at("indices"),span);
                        if(matrix.components!=1||matrix.columns!=coordinates.size()||
                           !matrix.rows||data.entries.empty()||matrix.rows>4096/data.entries.size())
                            fail("R2560","Use a nonempty real multi-index matrix with one column per coordinate.",span);
                        auto rows=SymbolicJson::array();
                        for(std::size_t row=0;row<matrix.rows;++row) {
                            auto counts=SymbolicJson::array();
                            for(std::size_t j=0;j<matrix.columns;++j) {
                                const auto count=matrix.values[row*matrix.columns+j];
                                if(!std::isfinite(count)||count<0||count>*order||std::floor(count)!=count)
                                    fail("R2560","Multi-index entries must be nonnegative integers within the derivative order.",span);
                                counts.push_back(static_cast<I>(count));
                            }
                            rows.push_back(std::move(counts));
                        }
                        options["tensor_indices"]=std::move(rows);
                    }
                }
            } else {
                if(args.size()>18)fail("R2560","Use at most 16 fixed derivative directions.",span);
                for(std::size_t slot=2;slot<args.size();++slot) {
                    const auto direction=lift(slot);
                    if(direction.entries.size()!=coordinates.size())
                        fail("R2560","Each Fréchet direction must match the number of variables.",span);
                    workflowMerge(data,direction);
                    options[slot==2?"direction":"direction"+std::to_string(slot-1)]=direction.entries;
                }
            }
            auto request=workflowRequest(data,"directional");
            request["variables"]=coordinates;
            request.update(options);
            const auto computed=workflowInvoke(std::move(request),span);
            if(tensor||options.contains("directions")||args.size()>=5) {
                auto provenance=SymbolicJson{{"coordinates",coordinates},
                    {"derivative_order",computed.at("differential_order").get<I>()},
                    {"source_rows",data.rows},{"source_columns",data.columns},
                    {"coefficient_order",options.contains("tensor_indices")?"specified_multi_indices":"last_input_index_fastest"}};
                if(options.contains("tensor_indices"))provenance["indices"]=options.at("tensor_indices");
                if(computed.contains("symmetric_indices")) {
                    provenance["coefficient_order"]="symmetric_multi_indices";
                    provenance["indices"]=computed.at("symmetric_indices");
                }
                if(options.contains("direction_repeats"))provenance["direction_repeats"]=options.at("direction_repeats");
                if(data.metadata.contains("ordered"))
                    provenance["source_ordered"]=data.metadata.at("ordered");
                if(data.algebra)provenance["source_algebra_hash"]=data.algebra->hash();
                if(!data.gamma.empty())provenance["source_gamma"]=data.gamma;
                data.metadata["differential"]=std::move(provenance);
            }
            workflowApply(data,computed);
            if(tensor) {
                data.type=Type::SymbolicMatrix;
                data.rows=computed.at("rows").get<std::size_t>();
                data.columns=computed.at("columns").get<std::size_t>();
                data.algebra.reset();
                data.gamma.clear();
            }
            data.metadata.erase("ordered");
            data.metadata.erase("operand_name");
            return workflowStore(std::move(data),span,false);
        }

        const auto operation=std::get<std::string>(evaluate(*args.at(0),depth+1));
        auto shape=symbolic::advancedShape(expression.text,operation).value();
        SymbolicData model;
        if(expression.text=="symstructure") {
            const auto algebra=std::get<UniversalDefinition>(evaluate(*args[1],depth+1));
            if(symbolic::isomorphismOperation(operation)) {
                const auto target=std::get<UniversalDefinition>(evaluate(*args[2],depth+1));
                if(algebra->dimension()>8||target->dimension()>8)
                    return makeAdvancedReport(operation,advancedStatus("resource_limit",
                        "Exact isomorphism verification supports dimensions 1 through 8."),model,shape,span);
                if(algebra->coefficientDomain()!="rational"||target->coefficientDomain()!="rational")
                    return makeAdvancedReport(operation,advancedStatus("unsupported",
                        "Isomorphism certificates require two exact rational source tables."),model,shape,span);
                const auto describe=[&](const UniversalDefinition& definition) {
                    const auto canonical=SymbolicJson::parse(definition->json());
                    auto table=SymbolicJson{{"dimension",definition->dimension()},{"algebra_id",definition->hash()},
                        {"coefficient_domain",definition->coefficientDomain()},{"terms",SymbolicJson::array()},
                        {"unit",canonical.at("unit")}};
                    for(const auto& product:definition->terms())
                        table["terms"].push_back({product.left,product.right,product.output,product.exact});
                    return table;
                };
                auto request=workflowRequest(model,"algebra_structure");
                if(operation=="search_isomorphism") {
                    const auto supplied=evaluate(*args[3],depth+1);
                    const auto* options=recordFields(supplied);
                    if(!options||!options->contains("scope"))
                        fail("R2560","Supply an explicit isomorphism scope in an options record.",span);
                    const auto* scope=std::get_if<std::string>(&options->at("scope"));
                    if(!scope||(*scope!="signed_permutation"&&*scope!="rational_unital_2d"&&
                                *scope!="rational_split_monogenic"&&*scope!="rational_quadratic_etale"))
                        fail("R2560","Select signed_permutation, rational_unital_2d, rational_split_monogenic or rational_quadratic_etale.",span);
                    request["search_scope"]=*scope;
                    const bool split=*scope=="rational_split_monogenic";
                    const bool etale=*scope=="rational_quadratic_etale";
                    for(const auto& [key,setting]:*options) {
                        if(key=="scope"||key=="max_nodes")continue;
                        if((split||etale)&&key=="factor_order") {
                            const auto indices=numericVector(setting,span,false);
                            if(indices.empty()||indices.size()>8)
                                fail("R2560","Factor order needs one to eight indices.",span);
                            auto order=SymbolicJson::array();
                            for(const auto index:indices) {
                                if(!std::isfinite(index)||index<1||index>8||index!=std::floor(index))
                                    fail("R2560","Factor order requires one-based integer indices.",span);
                                order.push_back(static_cast<I>(index));
                            }
                            request["factor_order"]=std::move(order);
                        } else if(etale&&key=="conjugate_factors") {
                            const auto flags=numericVector(setting,span,false);
                            if(flags.empty()||flags.size()>8)
                                fail("R2560","Supply one conjugation flag per target factor.",span);
                            auto encoded=SymbolicJson::array();
                            for(const auto flag:flags) {
                                if(flag!=0&&flag!=1)fail("R2560","Conjugation flags are zero or one.",span);
                                encoded.push_back(static_cast<I>(flag));
                            }
                            request["conjugate_factors"]=std::move(encoded);
                        } else if(split&&key=="local_jets") {
                            const auto jets=workflowLiftValue(setting,span);
                            if(jets.type!=Type::SymbolicMatrix||jets.approximate||jets.complex||
                               !jets.conditions.empty()||!jets.rows||jets.rows>8||!jets.columns||jets.columns>7)
                                fail("R2560","Supply an unconditional exact rational local-jet matrix.",span);
                            request["local_jets"]=jets.entries;
                            request["local_jet_rows"]=jets.rows;
                            request["local_jet_columns"]=jets.columns;
                        } else fail("R2560","Unsupported option for the selected isomorphism scope: "+key,span);
                    }
                    if(options->contains("max_nodes")) {
                        if(*scope!="signed_permutation")
                            fail("R2560","max_nodes applies to the signed_permutation scope.",span);
                        const auto* limit=std::get_if<I>(&options->at("max_nodes"));
                        if(!limit||*limit<1||*limit>100000)
                            fail("R2560","Isomorphism search max_nodes must be an integer from 1 through 100000.",span);
                        request["max_nodes"]=*limit;
                    }
                } else {
                    auto point=lift(3);
                    if(point.type!=Type::SymbolicMatrix||point.rows!=target->dimension()||point.columns!=algebra->dimension())
                        fail("R2560","Map rows must match the target dimension and columns must match the source dimension.",span);
                    workflowMerge(model,point);
                    request=workflowRequest(model,"algebra_structure");
                    request["point"]=point.entries;
                }
                request["operation_name"]=operation;
                request["source"]=describe(algebra);
                request["target"]=describe(target);
                try {
                    return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
                } catch(const Failure& error) {
                    if(error.code=="R1006")throw;
                    return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                        error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
                }
            }
            const bool quadraticBasis=operation=="quadratic_basis_change";
            const bool algebraicBasis=operation=="algebraic_basis_change";
            const bool basisChange=operation=="basis_change"||quadraticBasis||algebraicBasis;
            const bool generatedSpace=symbolic::generatedStructureSpace(operation);
            const bool deformation=operation=="associative_deformation";
            const bool dimensionConvention=operation=="basis_dimensions";
            if(dimensionConvention&&args.size()!=3)
                fail("R2560","Supply the exact SI exponent matrix for the algebra basis.",span);
            if(deformation&&args.size()!=3)
                fail("R2560","Supply one exact rational bilinear deformation direction.",span);
            if((basisChange||generatedSpace)&&algebra->dimension()>8)
                return makeAdvancedReport(operation,advancedStatus("resource_limit",
                    "Exact basis changes and generated algebra spaces support dimensions 1 through 8."),model,shape,span);
            auto request=SymbolicJson{{"action","algebra_structure"},{"operation_name",operation},
                {"dimension",algebra->dimension()},{"algebra_id",algebra->hash()},{"terms",SymbolicJson::array()},
                {"coefficient_domain",algebra->coefficientDomain()}};
            if((quadraticBasis||algebraicBasis)&&algebra->coefficientDomain()!="rational")
                return makeAdvancedReport(operation,advancedStatus("unsupported",
                    "An exact basis certificate requires an exact rational source algebra table."),model,shape,span);
            if(basisChange&&algebra->coefficientDomain()=="rational") {
                const auto descriptor=SymbolicJson::parse(algebra->json());
                if(algebraicBasis) {
                    request["action"]=operation;
                    if(!descriptor.at("unit").is_null())request["unit"]=descriptor.at("unit");
                    for(const auto* key:{"metric","conjugation"}) {
                        const auto& matrix=descriptor.at(key);
                        if(matrix.is_null())continue;
                        auto entries=SymbolicJson::array();
                        for(const auto& row:matrix)
                            for(const auto& entry:row)entries.push_back(entry);
                        request[key]=std::move(entries);
                    }
                } else request["basis_metadata"]={{"unit",descriptor.at("unit")},{"metric",descriptor.at("metric")},
                    {"conjugation",descriptor.at("conjugation")}};
            }
            for(const auto& product:algebra->terms()) {
                if(product.exact.empty())
                    return makeAdvancedReport(operation,advancedStatus("unsupported","Structure certificates require exact rational coefficients."),model,shape,span);
                request["terms"].push_back({product.left,product.right,product.output,product.exact});
            }
            const bool tensor=symbolic::algebraTensorOperation(operation);
            if(symbolic::orderedStructureSolve(operation)) {
                if(args.size()!=3)fail("R2560","Supply exact multiplier and target coordinates.",span);
                const auto supplied=evaluate(*args[2],depth+1);
                const auto* options=recordFields(supplied);
                if(!options||options->size()!=2||!options->contains("multiplier")||!options->contains("rhs"))
                    fail("R2560","Use options(multiplier=p,rhs=b) for an exact ordered multiplication solve.",span);
                for(const auto* key:{"multiplier","rhs"}) {
                    const auto data=workflowLiftValue(options->at(key),span);
                    const bool element=data.type==Type::SymbolicElement&&data.algebra&&
                        data.algebra->hash()==algebra->hash();
                    const bool column=(data.type==Type::SymbolicMatrix||data.type==Type::Symbolic)&&
                        data.rows==algebra->dimension()&&data.columns==1;
                    if((!element&&!column)||data.entries.size()!=algebra->dimension()||data.approximate||
                       data.complex||!data.conditions.empty())
                        fail("R2560","Supply unconditional exact elements of the named algebra or exact coordinate columns.",span);
                    request[key==std::string_view("multiplier")?"point":"rhs"]=data.entries;
                }
            } else if(operation=="polynomial_multiplication_family") {
                if(args.size()!=3)fail("R2560","Supply a parameter and exact multiplication directions.",span);
                const auto supplied=evaluate(*args[2],depth+1);
                const auto* options=recordFields(supplied);
                if(!options||options->size()<2||options->size()>3||!options->contains("parameter")||
                   !options->contains("first")||(options->size()==3&&!options->contains("second")))
                    fail("R2560","Use options(parameter=t, first=P[, second=Q]).",span);
                const auto parameter=workflowLiftValue(options->at("parameter"),span);
                request["parameter"]=workflowBareSymbol(parameter,span);
                if(parameter.complex||parameter.approximate||!parameter.conditions.empty())
                    fail("R2560","The multiplication family requires one declared exact real parameter.",span);
                workflowMerge(model,parameter);
                const auto n=algebra->dimension();
                for(const auto& [key,tag]:std::array{
                        std::pair{"first","first_direction"},std::pair{"second","second_direction"}}) {
                    const auto item=options->find(key);
                    if(item==options->end())continue;
                    const auto direction=workflowLiftValue(item->second,span);
                    if(direction.type!=Type::SymbolicMatrix||direction.rows!=n||direction.columns!=n*n||
                       direction.complex||direction.approximate||!direction.conditions.empty())
                        fail("R2560","Directions need exact rational n-by-n squared multiplication matrices.",span);
                    request[tag]=direction.entries;
                }
                const auto descriptor=SymbolicJson::parse(algebra->json());
                request["unit"]=descriptor.at("unit");
                request["names"]=model.names;
            } else if(operation=="subspace_closure") {
                if(args.size()!=3)fail("R2560","Supply a chart, pivot rows and closure kind.",span);
                const auto supplied=evaluate(*args[2],depth+1);
                const auto* options=recordFields(supplied);
                if(!options||options->size()!=3||!options->contains("chart")||
                    !options->contains("pivots")||!options->contains("kind"))
                    fail("R2560","Use options(chart=...,pivots=...,kind=...).",span);
                const auto* kind=std::get_if<std::string>(&options->at("kind"));
                if(!kind)fail("R2560","Supply a string closure kind.",span);
                model=workflowLiftValue(options->at("chart"),span);
                const auto pivots=workflowLiftValue(options->at("pivots"),span);
                if(model.type!=Type::SymbolicMatrix||model.rows!=algebra->dimension()||
                    !model.columns||model.columns>=model.rows||model.approximate||model.complex)
                    fail("R2560","Use an exact real n-by-k chart with 1 <= k < n.",span);
                if((pivots.rows!=1&&pivots.columns!=1)||pivots.entries.size()!=model.columns||
                    pivots.approximate||pivots.complex||!pivots.conditions.empty())
                    fail("R2560","Pivot rows require an exact integer vector of length k.",span);
                request["space_kind"]=*kind;
                request["chart_columns"]=model.columns;
                request["point"]=model.entries;
                request["pivot_rows"]=pivots.entries;
                request["conditions"]=model.conditions;
                request["names"]=model.names;
                request["domain"]="real";
            } else if(operation=="coordinate_spaces") {
                if(args.size()!=3)fail("R2560","Supply the coordinate space dimension and closure kind.",span);
                const auto supplied=evaluate(*args[2],depth+1);
                const auto* options=recordFields(supplied);
                if(!options||options->size()!=2||!options->contains("dimension")||!options->contains("kind"))
                    fail("R2560","Use options(dimension=k,kind=\"subalgebra\", \"left_ideal\", \"right_ideal\" or \"two_sided_ideal\").",span);
                const auto* dimension=std::get_if<I>(&options->at("dimension"));
                const auto* kind=std::get_if<std::string>(&options->at("kind"));
                if(!dimension||!kind)fail("R2560","Coordinate space dimension must be an integer and kind a string.",span);
                request["space_kind"]=*kind;
                request["subspace_dimension"]=*dimension;
            } else if(tensor&&args.size()==3) {
                const bool ternary=operation=="associator_tensor";
                const auto supplied=evaluate(*args[2],depth+1);
                const auto* options=recordFields(supplied);
                if(!options||options->size()!=(ternary?3:2))
                    fail("R2560","Supply left and right tensor arguments, and middle for an associator.",span);
                auto coordinates=SymbolicJson::array();
                for(const auto* key:{"left","middle","right"}) {
                    if(!ternary&&std::string_view(key)=="middle")continue;
                    if(!options->contains(key))fail("R2560","Missing tensor argument: "+std::string(key),span);
                    auto point=workflowLiftValue(options->at(key),span);
                    if(point.type!=Type::SymbolicElement||!point.algebra||point.algebra->hash()!=algebra->hash()||
                       point.approximate||point.complex||point.entries.size()!=algebra->dimension())
                        fail("R2560","Each tensor argument must be an exact symbolic element of the same immutable algebra.",span);
                    workflowMerge(model,point);
                    coordinates.push_back(std::move(point.entries));
                }
                request["tensor_arguments"]=std::move(coordinates);
                request["conditions"]=model.conditions;
                request["names"]=model.names;
                request["domain"]="real";
                request["approximate"]=false;
            } else if(args.size()>=3) {
                auto point=lift(2);
                const bool mapping=basisChange||operation=="automorphism_equations"||operation=="verify_automorphism";
                if(dimensionConvention) {
                    if(point.type!=Type::SymbolicMatrix||point.rows!=algebra->dimension()||point.columns!=7||
                       point.approximate||point.complex||!point.conditions.empty())
                        fail("R2560","Use one unconditional exact seven-component SI exponent row per basis element.",span);
                } else if(deformation) {
                    if(point.type!=Type::SymbolicMatrix||point.rows!=algebra->dimension()||
                       point.columns!=algebra->dimension()*algebra->dimension()||point.approximate||
                       point.complex||!point.conditions.empty())
                        fail("R2560","Use an unconditional exact rational n-by-n² bilinear direction.",span);
                } else if(generatedSpace) {
                    if(point.type!=Type::SymbolicMatrix||point.rows!=algebra->dimension()||point.columns<1||point.columns>16)
                        fail("R2560","Use a seed matrix with one row per ambient basis vector and 1 through 16 columns.",span);
                    request["point_columns"]=point.columns;
                } else if(mapping) {
                    if(point.type!=Type::SymbolicMatrix||point.rows!=algebra->dimension()||point.columns!=point.rows)
                        fail("R2560","The transformation matrix must have one row and column for each basis vector.",span);
                } else if(point.type!=Type::SymbolicElement||!point.algebra||point.algebra->hash()!=algebra->hash())
                    fail("R2560","The point must belong to the same immutable algebra.",span);
                workflowMerge(model,point);
                request["point"]=point.entries;
                if(algebraicBasis) {
                    const auto supplied=evaluate(*args[3],depth+1);
                    const auto* options=recordFields(supplied);
                    if(!options||!options->contains("generator"))
                        fail("R2560","Specify the declared generator in the algebraic basis options.",span);
                    const auto generator=workflowLiftValue(options->at("generator"),span);
                    request["variables"]={workflowBareSymbol(generator,span)};
                    workflowMerge(model,generator);
                    request.update(algebraicFieldOptions(options,model,operation,algebra->dimension(),span));
                }
                if(quadraticBasis) {
                    const auto supplied=evaluate(*args[3],depth+1);
                    const auto* options=recordFields(supplied);
                    if(!options||!options->contains("radicand")||!options->contains("embedding"))
                        fail("R2560","Quadratic basis changes require radicand and embedding options.",span);
                    for(const auto& [key,setting]:*options) {
                        if(key=="radicand") {
                            if(const auto* source=std::get_if<std::string>(&setting))request[key]=*source;
                            else if(const auto* number=std::get_if<I>(&setting))request[key]=*number;
                            else fail("R2560","Use an exact integer or source string for the radicand.",span);
                        } else if(key=="embedding") {
                            if(const auto* label=std::get_if<std::string>(&setting))request[key]=*label;
                            else fail("R2560","Use positive_real or negative_real for the embedding.",span);
                        } else if(key=="generator") {
                            const auto generator=workflowLiftValue(setting,span);
                            request[key]=workflowBareSymbol(generator,span);
                            workflowMerge(model,generator);
                        } else fail("R2560","Unsupported quadratic basis change option: "+key,span);
                    }
                }
                request["conditions"]=model.conditions;
                request["domain"]=model.complex?"complex":"real";
                request["approximate"]=model.approximate;
            }
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="multilinear_words") {
            if(args.size()<2||args.size()>3)
                fail("R2560","Use symadvanced(\"multilinear_words\", degree[, options(...) ]).",span);
            const auto value=evaluate(*args[1],depth+1);
            const auto* degree=std::get_if<I>(&value);
            if(!degree||*degree<1||*degree>5)
                fail("R2560","Multilinear word enumeration supports integer degrees 1 through 5.",span);
            SymbolicJson settings{{"degree",*degree}};
            if(args.size()==3) {
                const auto supplied=evaluate(*args[2],depth+1);
                const auto* options=recordFields(supplied);
                if(!options)fail("R2560","Multilinear word options require a typed record.",span);
                for(const auto& [key,entry]:*options) {
                    if(key=="permutations") {
                        const auto* mode=std::get_if<std::string>(&entry);
                        if(!mode||(*mode!="all"&&*mode!="fixed"))
                            fail("R2560","The permutations option accepts \"all\" or \"fixed\".",span);
                        settings[key]=*mode;
                    } else if(key=="identities") {
                        model=workflowLiftValue(entry,span);
                        if(model.type!=Type::SymbolicMatrix||model.entries.empty()||
                           model.approximate||model.complex||!model.conditions.empty())
                            fail("R2560","Use an exact rational identity coefficient matrix, for example symexactmatrix(\"[1,-1]\").",span);
                        settings["identity_rows"]=model.rows;
                        settings["identity_columns"]=model.columns;
                    } else fail("R2560","Unknown multilinear word option: "+key,span);
                }
            }
            auto request=workflowRequest(model,operation);
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="hermite_form"||operation=="smith_form"||operation=="rational_canonical") {
            const bool rational=operation=="rational_canonical";
            if(args.size()!=2)
                fail("R2560","Use symadvanced(\""+operation+"\", exact_"+(rational?"rational":"integer")+"_matrix).",span);
            model=lift(1);
            if(model.type!=Type::Symbolic&&model.type!=Type::SymbolicMatrix)
                fail("R2560",rational?"Rational canonical form accepts exact rational matrix entries only.":
                     "Integer normal forms accept exact integer matrix entries only.",span);
            auto request=workflowRequest(model,operation);
            request["matrix_rows"]=model.rows;
            request["matrix_columns"]=model.columns;
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="modular_matrix") {
            if(args.size()!=3)
                fail("R2560","Use symadvanced(\"modular_matrix\", exact_integer_matrix,options(prime=p)).",span);
            model=lift(1);
            if(model.type!=Type::Symbolic&&model.type!=Type::SymbolicMatrix)
                fail("R2560","Modular matrix analysis accepts exact integer matrix entries only.",span);
            const auto supplied=evaluate(*args[2],depth+1);
            const auto* options=recordFields(supplied);
            if(!options||options->size()!=1||!options->contains("prime"))
                fail("R2560","Expected exactly the prime option for modular matrix analysis.",span);
            const auto* prime=std::get_if<I>(&options->at("prime"));
            if(!prime)fail("R2560","The prime modulus must be an exact integer.",span);
            auto request=workflowRequest(model,operation);
            request["matrix_rows"]=model.rows;
            request["matrix_columns"]=model.columns;
            request["prime"]=*prime;
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="algebraic_field"||operation=="algebraic_matrix"||operation=="algebraic_table"||
           operation=="algebraic_embed"||operation=="algebraic_invariants"||operation=="algebraic_compositum"||
           operation=="algebraic_system_cases"||operation=="algebraic_tensor"||operation=="field_ideal") {
            if(args.size()!=4)
                fail("R2560","Supply the exact input, a generator, and options containing the modulus coefficients.",span);
            model=lift(1);
            const auto scalarMatrix=[](const SymbolicData& data) {
                return data.type==Type::Symbolic||data.type==Type::SymbolicMatrix;
            };
            if(!scalarMatrix(model))
                fail("R2560","Algebraic field operations expect exact scalar or matrix entries.",span);
            if(operation=="algebraic_tensor"&&(model.complex||model.approximate||model.columns!=1))
                fail("R2560","An exact algebraic tensor needs a column of field expressions.",span);
            if(operation=="field_ideal"&&(model.complex||model.approximate||(model.rows>1&&model.columns>1)))
                fail("R2560","Coefficient-field ideals require an exact polynomial vector or scalar.",span);
            const auto generator=lift(2);
            const auto name=workflowBareSymbol(generator,span);
            workflowMerge(model,generator);
            const auto supplied=evaluate(*args[3],depth+1);
            const auto settings=algebraicFieldOptions(recordFields(supplied),model,operation,model.columns,span);
            if((operation=="algebraic_embed"||operation=="algebraic_compositum")&&!settings.contains("target"))
                fail("R2560","Supply a target field descriptor in options(target=...).",span);
            if((operation=="algebraic_system_cases"||operation=="field_ideal")&&!settings.contains("parameters"))
                fail("R2560","Declare the polynomial coordinates in options(parameters=X).",span);
            auto request=workflowRequest(model,operation);
            request["variables"]={name};
            request["matrix_rows"]=model.rows;
            request["matrix_columns"]=model.columns;
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="common_linear_lyapunov") {
            model=lift(1);
            if((model.type!=Type::Symbolic&&model.type!=Type::SymbolicMatrix)||model.approximate||model.complex||
               !model.columns||model.rows%model.columns||model.rows<model.columns)
                fail("R2560","Stack real exact square vertex matrices vertically for common Lyapunov testing.",span);
            auto request=workflowRequest(model,operation);
            request["matrix_rows"]=model.rows;
            request["matrix_columns"]=model.columns;
            if(args.size()==3) {
                const auto supplied=evaluate(*args[2],depth+1);
                const auto* fields=recordFields(supplied);
                if(!fields)fail("R2560","Common Lyapunov options need a typed record.",span);
                for(const auto& [key,entry]:*fields) {
                    if(key=="rate") {
                        if(const auto* source=std::get_if<std::string>(&entry))request[key]=*source;
                        else {
                            const auto data=workflowLiftValue(entry,span);
                            if(data.complex||data.approximate||data.entries.size()!=1||!data.conditions.empty())
                                fail("R2560","Supply the requested decay rate as an exact rational scalar.",span);
                            request[key]=data.entries.front();
                        }
                    } else if(key=="metric") {
                        const auto data=workflowLiftValue(entry,span);
                        if(data.complex||data.approximate||data.rows!=model.columns||data.columns!=model.columns||
                           !data.conditions.empty())
                            fail("R2560","The metric must be an exact real matrix of the vertex order.",span);
                        request[key]=data.entries;
                    } else fail("R2560","Unsupported common Lyapunov option: "+key,span);
                }
            }
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="linear_state_space") {
            if(args.size()!=4&&args.size()!=5)
                fail("R2560","Supply exact A, B and C matrices, with optional feedthrough and angular frequency.",span);
            const auto exact=[](const SymbolicData& data,std::size_t rows,std::size_t columns) {
                return (data.type==Type::Symbolic||data.type==Type::SymbolicMatrix)&&!data.complex&&
                    !data.approximate&&data.conditions.empty()&&data.rows==rows&&data.columns==columns&&
                    data.entries.size()==rows*columns;
            };
            model=lift(1);
            const auto in=lift(2),out=lift(3);
            const auto n=model.rows,m=in.columns,p=out.rows;
            if(n<1||n>4||m<1||m>4||p<1||p>4||!exact(model,n,n)||!exact(in,n,m)||!exact(out,p,n))
                fail("R2560","Use compatible unconditional exact real matrices of dimensions 1..4.",span);
            workflowMerge(model,in);
            workflowMerge(model,out);
            auto request=workflowRequest(model,operation);
            request["matrix_rows"]=n;
            request["matrix_columns"]=n;
            request["input_count"]=m;
            request["output_count"]=p;
            request["input_matrix"]=in.entries;
            request["output_matrix"]=out.entries;
            if(args.size()==5) {
                const auto supplied=evaluate(*args[4],depth+1);
                const auto* options=recordFields(supplied);
                if(!options)fail("R2560","State-space options must be a record.",span);
                for(const auto& [key,entry]:*options) {
                    if(key=="frequency") {
                        if(const auto* source=std::get_if<std::string>(&entry)) {
                            request[key]=*source;
                            continue;
                        }
                        const auto omega=workflowLiftValue(entry,span);
                        if(!exact(omega,1,1))fail("R2560","Use an exact rational angular frequency.",span);
                        request[key]=omega.entries.front();
                    } else if(key=="feedthrough") {
                        const auto d=workflowLiftValue(entry,span);
                        if(!exact(d,p,m))fail("R2560","Feedthrough must be an exact output-by-input matrix.",span);
                        request[key]=d.entries;
                    } else fail("R2560","Unsupported state-space option "+key+".",span);
                }
            }
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="verify_affine_sdp") {
            if(args.size()!=4)
                fail("R2560","Supply the affine SDP coefficient stack, the objective column and witness options.",span);
            const auto exact=[](const SymbolicData& data,std::size_t rows,std::size_t columns) {
                return (data.type==Type::Symbolic||data.type==Type::SymbolicMatrix)&&!data.complex&&
                    !data.approximate&&data.conditions.empty()&&data.rows==rows&&data.columns==columns&&
                    data.entries.size()==rows*columns;
            };
            model=lift(1);
            const auto objective=lift(2);
            const auto n=objective.rows,m=model.columns;
            if(n<1||n>4||m<1||m>4||!exact(model,(n+1)*m,m)||!exact(objective,n,1))
                fail("R2560","Use unconditional exact rational data with 1..4 variables and a stack of compatible symmetric coefficient blocks.",span);
            workflowMerge(model,objective);
            auto request=workflowRequest(model,operation);
            request["matrix_rows"]=model.rows;
            request["matrix_columns"]=m;
            request["variable_count"]=n;
            request["objective"]=objective.entries;
            const auto supplied=evaluate(*args[3],depth+1);
            const auto* options=recordFields(supplied);
            if(!options||(!options->contains("primal")&&!options->contains("dual")))
                fail("R2560","Supply at least one of options(primal=x,dual=Z).",span);
            for(const auto& [key,entry]:*options) {
                if(key!="primal"&&key!="dual")fail("R2560","Unknown affine SDP witness option "+key+".",span);
                const auto data=workflowLiftValue(entry,span);
                if(key=="primal"? !exact(data,n,1):!exact(data,m,m))
                    fail("R2560","Use an exact primal column or an exact square dual matrix of the declared size.",span);
                request[key]=data.entries;
            }
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="strict_convex_qp") {
            if(args.size()!=3&&args.size()!=4)
                fail("R2560","Supply an exact Hessian, linear column and optional QP constraints.",span);
            const auto exact=[](const SymbolicData& data,std::size_t rows,std::size_t columns) {
                return (data.type==Type::Symbolic||data.type==Type::SymbolicMatrix)&&!data.complex&&
                    !data.approximate&&data.conditions.empty()&&data.rows==rows&&data.columns==columns&&
                    data.entries.size()==rows*columns;
            };
            model=lift(1);
            const auto linear=lift(2);
            const auto n=model.rows;
            if(n<1||n>4||!exact(model,n,n)||!exact(linear,n,1))
                fail("R2560","Use an unconditional exact real Hessian and matching linear column of order 1..4.",span);
            workflowMerge(model,linear);
            auto request=workflowRequest(model,operation);
            request["matrix_rows"]=n;
            request["matrix_columns"]=n;
            request["linear"]=linear.entries;
            if(args.size()==4) {
                const auto supplied=evaluate(*args[3],depth+1);
                const auto* options=recordFields(supplied);
                if(!options||options->contains("inequalities")!=options->contains("bounds"))
                    fail("R2560","Use an options record and supply inequalities and bounds together.",span);
                if(options->contains("inequalities")) {
                    const auto inequalities=workflowLiftValue(options->at("inequalities"),span);
                    const auto bounds=workflowLiftValue(options->at("bounds"),span);
                    const auto m=inequalities.rows;
                    if(m==0||m>8||!exact(inequalities,m,n)||!exact(bounds,m,1))
                        fail("R2560","Use up to eight exact inequality rows and a matching exact bound column.",span);
                    request["inequality_count"]=m;
                    request["inequalities"]=inequalities.entries;
                    request["bounds"]=bounds.entries;
                }
                for(const auto& [key,entry]:*options) {
                    if(key=="max_candidates")request[key]=integer(entry,span);
                    else if(key!="inequalities"&&key!="bounds")
                        fail("R2560","Unsupported exact QP option "+key+".",span);
                }
            }
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="sylvester"||operation=="verify_continuous_riccati") {
            const bool riccati=operation=="verify_continuous_riccati";
            if(args.size()!=4)
                fail("R2560","Supply two coefficient matrices and the target matrix or Riccati options.",span);
            model=lift(1);
            const auto second=lift(2);
            const auto n=model.rows,m=second.columns;
            const auto exact=[](const SymbolicData& data,std::size_t rows,std::size_t columns) {
                return (data.type==Type::Symbolic||data.type==Type::SymbolicMatrix)&&data.rows==rows&&
                    data.columns==columns&&data.entries.size()==rows*columns&&
                    !data.approximate&&!data.complex&&data.conditions.empty();
            };
            if(n<1||n>4||m<1||m>4||!exact(model,n,n)||!exact(second,riccati?n:m,m))
                fail("R2560","Use unconditional exact real coefficient matrices with compatible dimensions in 1..4.",span);
            workflowMerge(model,second);
            auto settings=SymbolicJson::object();
            if(riccati) {
                const auto supplied=evaluate(*args[3],depth+1);
                const auto* fields=recordFields(supplied);
                if(!fields||fields->size()!=3||!fields->contains("weight")||!fields->contains("control_weight")||
                   !fields->contains("candidate"))
                    fail("R2560","Supply options(weight=Q,control_weight=R,candidate=P).",span);
                for(const auto* key:{"weight","control_weight","candidate"}) {
                    const auto data=workflowLiftValue(fields->at(key),span);
                    const auto order=std::string_view(key)=="control_weight"?m:n;
                    if(!exact(data,order,order))
                        fail("R2560",std::string("Incorrect exact square matrix for Riccati option ")+key+".",span);
                    workflowMerge(model,data);
                    settings[key]=data.entries;
                }
                settings["control"]=second.entries;
                settings["control_count"]=m;
            } else {
                const auto target=lift(3);
                if(!exact(target,n,m))
                    fail("R2560","The exact real Sylvester target must have n rows and m columns.",span);
                workflowMerge(model,target);
                settings["right"]=second.entries;
                settings["right_order"]=m;
                settings["target"]=target.entries;
            }
            auto request=workflowRequest(model,operation);
            request["matrix_rows"]=n;
            request["matrix_columns"]=n;
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="linear_lyapunov") {
            model=lift(1);
            if((model.type!=Type::Symbolic&&model.type!=Type::SymbolicMatrix)||
               model.approximate||model.complex||model.rows==0||model.rows!=model.columns)
                fail("R2560","The Lyapunov system requires a real exact square matrix.",span);
            auto settings=SymbolicJson::object();
            if(args.size()==3) {
                const auto supplied=evaluate(*args[2],depth+1);
                const auto* fields=recordFields(supplied);
                if(!fields||fields->size()!=1||!fields->contains("weight"))
                    fail("R2560","Use options(weight=Q) for the exact Lyapunov weight.",span);
                const auto weight=workflowLiftValue(fields->at("weight"),span);
                if((weight.type!=Type::Symbolic&&weight.type!=Type::SymbolicMatrix)||
                   weight.approximate||weight.complex||weight.rows!=model.rows||weight.columns!=model.columns)
                    fail("R2560","The Lyapunov weight must be an exact real matrix of the same shape.",span);
                workflowMerge(model,weight);
                settings["weight"]=weight.entries;
            }
            auto request=workflowRequest(model,operation);
            request["matrix_rows"]=model.rows;
            request["matrix_columns"]=model.columns;
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="certify_improper_integral"||operation=="certify_weighted_improper_integral"||operation=="certify_exponential_integral") {
            const bool weighted=operation=="certify_weighted_improper_integral";
            const bool exponential=operation=="certify_exponential_integral";
            if(args.size()!=4)fail("R2560","Improper quadrature requires a body, variable and options with lower.",span);
            model=lift(1);
            const auto coordinate=lift(2);
            const auto variable=workflowBareSymbol(coordinate,span);
            workflowMerge(model,coordinate);
            const auto supplied=evaluate(*args[3],depth+1);
            const auto* fields=recordFields(supplied);
            if(model.type!=Type::Symbolic||model.entries.size()!=1||!fields||!fields->contains("lower")||
               (exponential&&!fields->contains("rate")))
                fail("R2560",exponential?"Exponential quadrature also needs an exact positive rate.":
                    "Improper quadrature requires one exact real rational integrand and a finite lower bound.",span);
            auto request=workflowRequest(model,operation);
            request["variables"]={variable};
            for(const auto& [key,entry]:*fields) {
                if(key=="bits"||key=="panels"||(exponential&&key=="max_tail_doublings"))
                    request[key]=integer(entry,span);
                else if(key=="lower"||key=="tolerance"||(exponential&&key=="rate")||
                   (weighted&&(key=="upper"||key=="lower_exponent"||key=="upper_exponent"))) {
                    if(const auto* source=std::get_if<std::string>(&entry))request[key]=*source;
                    else {
                        const auto data=workflowLiftValue(entry,span);
                        if(data.type!=Type::Symbolic||data.entries.size()!=1||data.approximate||
                           data.complex||!data.conditions.empty()||!data.names.empty())
                            fail("R2560","Improper quadrature bounds and tolerance require closed exact rational scalars.",span);
                        request[key]=data.entries.front();
                    }
                } else fail("R2560","Unsupported improper quadrature option: "+key,span);
            }
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="reduce_dimensionless_search") {
            if(args.size()!=3)
                fail("R2560","Use symadvanced(\"reduce_dimensionless_search\",D,C) with exact matrices.",span);
            model=lift(1);
            const auto candidates=lift(2);
            const auto matrix=[](const SymbolicData& data) {
                return (data.type==Type::Symbolic||data.type==Type::SymbolicMatrix)&&
                    !data.complex&&!data.approximate&&data.rows!=0&&data.columns!=0;
            };
            if(!matrix(model)||!matrix(candidates)||model.columns!=candidates.columns)
                fail("R2560","The exact candidate matrix needs the same quantity columns as the dimension matrix.",span);
            workflowMerge(model,candidates);
            auto request=workflowRequest(model,operation);
            request["matrix_rows"]=model.rows;
            request["matrix_columns"]=model.columns;
            request["candidate_rows"]=candidates.rows;
            request["candidates"]=candidates.entries;
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="shapley_finite") {
            if(args.size()!=3)
                fail("R2560","Use symadvanced(\"shapley_finite\",X,options(weights=w,response=y)).",span);
            model=lift(1);
            const auto isExactMatrix=[](const SymbolicData& data) {
                return (data.type==Type::Symbolic||data.type==Type::SymbolicMatrix)&&
                    !data.complex&&!data.approximate&&data.conditions.empty()&&data.rows&&data.columns;
            };
            if(!isExactMatrix(model)||model.rows>256||model.columns>12)
                fail("R2560","Use unconditional exact support data with 1 to 256 rows and 1 to 12 inputs.",span);
            const auto supplied=evaluate(*args[2],depth+1);
            const auto* options=recordFields(supplied);
            if(!options||options->size()!=2||!options->contains("weights")||!options->contains("response"))
                fail("R2560","Supply exact weights and response columns for the joint support.",span);
            auto settings=SymbolicJson::object();
            for(const auto* field:{"weights","response"}) {
                const auto column=workflowLiftValue(options->at(field),span);
                if(!isExactMatrix(column)||column.rows!=model.rows||column.columns!=1)
                    fail("R2560","Finite Shapley weights and response must be exact columns matching the support rows.",span);
                settings[field]=column.entries;
            }
            auto request=workflowRequest(model,operation);
            request["rows"]=model.rows;
            request["columns"]=model.columns;
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span,32000000),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="dimension_scales") {
            if(args.size()!=3)
                fail("R2560","Use symadvanced(\"dimension_scales\",D,options(anchors=...,anchor_scales=...)).",span);
            model=lift(1);
            if((model.type!=Type::Symbolic&&model.type!=Type::SymbolicMatrix)||model.complex||model.approximate)
                fail("R2560","Dimension scales need an exact real dimension matrix.",span);
            const auto supplied=evaluate(*args.at(2),depth+1);
            const auto* options=recordFields(supplied);
            if(!options||!options->contains("anchors"))
                fail("R2560","Provide exact anchors and point scales or interval bounds.",span);
            const bool interval=options->contains("anchor_lower")||options->contains("anchor_upper");
            const bool hasBits=options->contains("root_bits");
            const bool dependent=options->contains("anchor_dependence");
            if(dependent&&!interval)fail("R2560","Shared anchor dependence requires interval bounds.",span);
            if(interval?(!options->contains("anchor_lower")||!options->contains("anchor_upper")||
                         options->size()!=(hasBits?4u:3u)+static_cast<unsigned>(dependent)):
                        (!options->contains("anchor_scales")||options->size()!=2))
                fail("R2560","Provide anchor_scales or both anchor_lower and anchor_upper, optionally with root_bits.",span);
            SymbolicJson settings=SymbolicJson::object();
            for(const auto& [key,setting]:*options) {
                if(key=="root_bits") {
                    const auto* bits=std::get_if<I>(&setting);
                    if(!bits||*bits<8||*bits>96)fail("R2560","Scale root_bits must be in 8..96.",span);
                    settings[key]=*bits;
                    continue;
                }
                if(const auto* literal=std::get_if<std::string>(&setting)) {
                    settings[key]=SymbolicJson::array({*literal});
                    continue;
                }
                const auto column=workflowLiftValue(setting,span);
                if((column.type!=Type::Symbolic&&column.type!=Type::SymbolicMatrix)||
                   (key!="anchor_dependence"&&column.rows!=1&&column.columns!=1)||column.entries.empty()||
                   column.complex||column.approximate||!column.conditions.empty())
                    fail("R2560","Use exact integer indices, rational dependence matrices and positive rational interval bounds.",span);
                if(key=="anchor_dependence") {
                    settings["dependence_columns"]=column.columns;
                    const auto anchors=options->find("anchors");
                    const auto anchorCount=std::holds_alternative<std::string>(anchors->second)?std::size_t(1):
                        workflowLiftValue(anchors->second,span).entries.size();
                    if(column.rows!=anchorCount)
                        fail("R2560","Dependence matrix rows must match the selected anchors.",span);
                }
                settings[key]=column.entries;
            }
            auto request=workflowRequest(model,operation);
            request["matrix_rows"]=model.rows;
            request["matrix_columns"]=model.columns;
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if((symbolic::exactMatrixOperation(operation)&&operation!="rational_matrix")||operation=="dimensionless_groups") {
            const bool quadratic=operation=="quadratic_matrix";

            const auto required=quadratic?3u:2u;
            if(args.size()<required || args.size()>required+1 || (quadratic&&args.size()!=4))
                fail("R2560",quadratic?"Use sympoly(\"quadratic_matrix\",A,generator,options(radicand=...,embedding=...[,rhs=b])).":
                    "Use symadvanced(\"exact_matrix\",A[,options(rhs=b)]).",span);
            model=lift(1);
            const auto scalarMatrix=[](const SymbolicData& data) {
                return data.type==Type::Symbolic || data.type==Type::SymbolicMatrix;
            };
            if(!scalarMatrix(model))
                fail("R2560","Exact matrix analysis accepts real rational or declared quadratic coefficients only.",span);
            auto coordinates=std::vector<std::string>{};
            if(quadratic) {
                auto generator=lift(2);
                coordinates={workflowBareSymbol(generator,span)};
                workflowMerge(model,generator);
            }
            auto settings=SymbolicJson::object();
            if(args.size()==required+1) {
                const auto value=evaluate(*args.back(),depth+1);
                const auto* options=recordFields(value);
                if(!options)fail("R2560","Exact matrix analysis expects a final options record.",span);
                for(const auto& [key,setting]:*options) {
                    if(operation=="dimensionless_groups") {
                        const auto* flag=std::get_if<I>(&setting);
                        if(key!="lattice"||!flag||(*flag!=0&&*flag!=1))
                            fail("R2560","The dimensionless group option is lattice=0 or lattice=1.",span);
                        settings[key]=*flag==1;
                    } else if(key=="rhs") {
                        const auto rhs=workflowLiftValue(setting,span);
                        if(!scalarMatrix(rhs)||rhs.rows!=model.rows||rhs.columns!=1)
                            fail("R2560","The exact matrix right-hand side must be a matching column vector.",span);
                        settings[key]=rhs.entries;
                        workflowMerge(model,rhs);
                    } else if(quadratic&&(key=="radicand"||key=="embedding")) {
                        if(const auto* text=std::get_if<std::string>(&setting))settings[key]=*text;
                        else if(const auto* number=std::get_if<I>(&setting); number&&key=="radicand")settings[key]=*number;
                        else fail("R2560","Use an exact integer or source string for radicand and a string for embedding.",span);
                    } else fail("R2560","Unsupported exact matrix option: "+key,span);
                }
            }
            if(quadratic&&(!settings.contains("radicand")||!settings.contains("embedding")))
                fail("R2560","Quadratic matrix analysis requires both radicand and embedding.",span);
            auto request=workflowRequest(model,operation);
            request["matrix_rows"]=model.rows;
            request["matrix_columns"]=model.columns;
            if(quadratic)request["variables"]=std::move(coordinates);
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(symbolic::trajectoryOperation(operation)) {
            if(args.size()!=4)
                fail("R2560","Use sympoly(operation,[F;H],X,options(...)) for trajectory analysis.",span);
            const bool identify=operation=="trajectory_identifiability";
            model=lift(1);
            const auto states=lift(2);
            if(model.type!=Type::SymbolicMatrix||model.columns!=1||model.complex||model.approximate||
               (states.type!=Type::Symbolic&&states.type!=Type::SymbolicMatrix)||states.columns!=1||
               states.complex||states.approximate||!states.conditions.empty())
                fail("R2560","Use an exact real column of dynamics and observations and a column of declared states.",span);
            auto coordinates=workflowSymbols(states,span);
            workflowMerge(model,states);
            const auto supplied=evaluate(*args[3],depth+1);
            const auto* fields=recordFields(supplied);
            if(!fields||(identify&&!fields->contains("replica"))||(!identify&&!fields->contains("jets")))
                fail("R2560","Supply replica=R for trajectory identification or jets=Y for constrained output elimination.",span);
            auto settings=SymbolicJson::object();
            for(const auto& [key,argument]:*fields) {
                if(key=="input_index_depth") {
                    const auto depthValue=integer(argument,span);
                    if(depthValue<0||depthValue>3)fail("R2560","Implicit input prolongation depth must be in 0..3.",span);
                    settings[key]=depthValue;
                    continue;
                }
                if(key=="real_projection"&&identify) {
                    const auto value=integer(argument,span);
                    if(value!=0&&value!=1)fail("R2560","Use real_projection=0 or 1.",span);
                    settings[key]=value;
                    continue;
                }
                if(key=="witness_search"&&identify) {
                    const auto requested=integer(argument,span);
                    if(requested<0||requested>4096)fail("R2560","Use a witness search budget in 0..4096.",span);
                    settings[key]=requested;
                    continue;
                }
                if(key=="max_order"&&identify) {
                    const auto order=integer(argument,span);
                    if(order<0||order>8)fail("R2560","Trajectory max_order must be from 0 to 8.",span);
                    settings[key]=order;
                    continue;
                }
                const bool namedColumn=key=="parameters"||key=="inputs"||key=="input_derivatives"||
                    (key=="replica"&&identify);
                const bool namedJets=key=="jets"&&!identify;
                const bool witness=key=="witness"&&identify;
                const bool scalar=key=="time"||key=="time_initial";
                const bool implicitPart=key=="input_residuals"||key=="input_branch";
                const bool column=implicitPart||key=="input_law"||key=="input_initial"||key=="input_constraints"||
                    (identify&&(key=="initial_equalities"||key=="initial_nonzero"||key=="initial_positive"||key=="witness_grid"));
                if(!namedColumn&&!namedJets&&!witness&&!scalar&&!column)
                    fail("R2560","Unknown option for this trajectory operation: "+key,span);
                const auto data=workflowLiftValue(argument,span);
                if((data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix)||data.entries.empty()||
                   data.complex||data.approximate||(scalar&&data.entries.size()!=1)||(witness&&data.rows!=2)||
                   (!witness&&!namedJets&&data.columns!=1)||
                   ((namedColumn||namedJets||key=="time"||key=="time_initial"||key=="input_initial"||witness)&&
                    !data.conditions.empty()))
                    fail("R2560","Trajectory options need exact real columns, scalar clock settings and consistently shaped jet or witness matrices.",span);
                if(key=="time")settings[key]=workflowBareSymbol(data,span);
                else if(key=="time_initial")settings[key]=data.entries.front();
                else if(namedColumn||namedJets)settings[key]=workflowSymbols(data,span);
                else settings[key]=data.entries;
                if(namedJets)settings["jet_columns"]=data.columns;
                if(key=="input_law")settings["input_law_conditions"]=data.conditions;
                if(key=="input_constraints")settings["input_constraint_conditions"]=data.conditions;
                if(implicitPart) {
                    settings[key=="input_residuals"?"input_residual_conditions":"input_branch_conditions"]=data.conditions;
                    model.names.insert(data.names.begin(),data.names.end());
                } else workflowMerge(model,data);
            }
            auto request=workflowRequest(model,operation);
            request["variables"]=std::move(coordinates);
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="differential_identifiability") {
            if(args.size()!=3&&args.size()!=4)
                fail("R2560","Use sympoly(\"differential_identifiability\",[F;H],X[,options(...) ]).",span);
            model=lift(1);
            const auto states=lift(2);
            if(model.type!=Type::SymbolicMatrix||model.columns!=1||model.complex||model.approximate||
               (states.type!=Type::Symbolic&&states.type!=Type::SymbolicMatrix)||states.columns!=1||
               states.complex||states.approximate||!states.conditions.empty())
                fail("R2560","Use an exact real column of dynamics and observations and a column of declared states.",span);
            auto coordinates=workflowSymbols(states,span);
            workflowMerge(model,states);
            SymbolicJson settings=SymbolicJson::object();
            if(args.size()==4) {
                const auto supplied=evaluate(*args.at(3),depth+1);
                const auto* fields=recordFields(supplied);
                if(!fields)fail("R2560","Differential identifiability options must be supplied as a record.",span);
                for(const auto& [key,value]:*fields) {
                    if(key=="max_order") {
                        const auto limit=integer(value,span);
                        if(limit<0||limit>8)fail("R2560","Differential identifiability max_order must be from 0 to 8.",span);
                        settings[key]=limit;
                    } else if(key=="parameters"||key=="combinations"||key=="input_jets"||key=="time") {
                        const auto data=workflowLiftValue(value,span);
                        if((data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix)||
                           data.entries.empty()||(key!="input_jets"&&data.columns!=1)||
                           data.complex||data.approximate||(key!="combinations"&&!data.conditions.empty()))
                            fail("R2560","Use exact real parameter and combination columns, an optional clock symbol and one input-jet row per known input.",span);
                        if(key=="time")settings[key]=workflowBareSymbol(data,span);
                        else if(key=="combinations")settings[key]=data.entries;
                        else settings[key]=workflowSymbols(data,span);
                        if(key=="input_jets")settings["input_jet_columns"]=data.columns;
                        workflowMerge(model,data);
                    } else fail("R2560","Unknown differential identifiability option: "+key,span);
                }
            }
            auto request=workflowRequest(model,operation);
            request["variables"]=std::move(coordinates);
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="dae_analytic_lift") {
            if(args.size()!=4)fail("R2560","Use sympoly(\"dae_analytic_lift\",R,J,options(...)).",span);
            model=lift(1);
            const auto jets=lift(2);
            const auto exact=[](const SymbolicData& data) {
                return (data.type==Type::Symbolic||data.type==Type::SymbolicMatrix)&&
                       !data.entries.empty()&&!data.complex&&!data.approximate;
            };
            if(!exact(model)||model.columns!=1||!model.conditions.empty()||
               !exact(jets)||jets.type!=Type::SymbolicMatrix||jets.columns<2||!jets.conditions.empty())
                fail("R2560","Supply exact unconditional residuals and a matrix of declared real jet symbols.",span);
            workflowMerge(model,jets);
            auto settings=SymbolicJson{{"variables",workflowSymbols(jets,span)},{"jet_columns",jets.columns},
                                       {"chart_conditions",SymbolicJson::array()}};
            const auto supplied=evaluate(*args[3],depth+1);
            const auto* options=recordFields(supplied);
            if(!options)fail("R2560","Supply an analytic chart or an exact initial jet in an options record.",span);
            const bool suppliedChart=options->contains("chart");
            const auto automaticOptionCount=1u+options->contains("time")+options->contains("time_initial");
            if((!suppliedChart&&(options->size()!=automaticOptionCount||!options->contains("initial_jet")))||
               (suppliedChart&&(!options->contains("initial")||!options->contains("rates")||
                                !options->contains("embedding")))||
               (options->contains("time_initial")&&!options->contains("time")))
                fail("R2560","Use initial_jet for automatic search, or supply chart, initial, rates and embedding. Both accept an optional clock.",span);
            for(const auto& [key,argument]:*options) {
                if(key!="chart"&&key!="initial"&&key!="rates"&&key!="embedding"&&key!="constraints"&&
                   key!="time"&&key!="time_initial"&&key!="initial_jet")
                    fail("R2560","Unknown analytic DAE chart option: "+key,span);
                const auto data=workflowLiftValue(argument,span);
                const bool rational=key=="rates"||key=="embedding";
                const bool matrix=key=="initial_jet"||key=="initial";
                if(!exact(data)||(!matrix&&data.columns!=1)||(!rational&&!data.conditions.empty())||
                   (key=="initial_jet"&&(data.rows!=jets.rows||data.columns!=jets.columns)))
                    fail("R2560","Use exact real chart columns and an optional initial jet matching the source jet matrix.",span);
                model.names.insert(data.names.begin(),data.names.end());
                if(key=="chart")settings[key]=workflowSymbols(data,span);
                else if(key=="time")settings[key]=workflowBareSymbol(data,span);
                else if(key=="time_initial") {
                    if(data.entries.size()!=1)fail("R2560","The clock initial value must be scalar.",span);
                    settings[key]=data.entries.front();
                } else settings[key]=data.entries;
                if(rational)
                    for(const auto& condition:data.conditions)
                        if(std::ranges::find(settings["chart_conditions"],condition)==settings["chart_conditions"].end())
                            settings["chart_conditions"].push_back(condition);
            }
            auto request=workflowRequest(model,operation);
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(symbolic::differentialJetRingOperation(operation)) {
            const bool discovery=operation=="discover_invariant_branches";
            const bool normal=operation=="differential_normal_form";
            const auto exactReal=[](const SymbolicData& data) {
                return (data.type==Type::Symbolic||data.type==Type::SymbolicMatrix)&&
                    !data.complex&&!data.approximate&&data.conditions.empty()&&!data.entries.empty();
            };
            model=lift(1);
            const auto variables=lift(2);
            if(!exactReal(model)||model.columns!=1||!exactReal(variables)||(discovery&&variables.columns!=1))
                fail("R2560","Use exact polynomial equations in a column and independent real symbols in the state or jet layout.",span);
            auto settings=SymbolicJson{{"variables",workflowSymbols(variables,span)}};
            if(!discovery)settings["jet_columns"]=variables.columns;
            workflowMerge(model,variables);
            if(args.size()==4) {
                const auto supplied=evaluate(*args.at(3),depth+1);
                const auto* fields=recordFields(supplied);
                if(!fields)fail("R2560","Differential jet settings require an options record.",span);
                for(const auto& [key,value]:*fields) {
                    if(normal&&key=="ranking_weights") {
                        const auto weights=numericVector(value,span,false);
                        if(weights.size()!=variables.rows)
                            fail("R2560","Supply one weight per differential state.",span);
                        auto values=SymbolicJson::array();
                        for(const auto weight:weights) {
                            if(!std::isfinite(weight)||std::trunc(weight)!=weight||weight < -64 || weight > 64)
                                fail("R2560","Differential ranking weights must be integers in -64..64.",span);
                            values.push_back(static_cast<int>(weight));
                        }
                        settings[key]=std::move(values);
                        continue;
                    }
                    if(normal&&key=="ranking") {
                        const auto* ranking=std::get_if<std::string>(&value);
                        if(!ranking)fail("R2560","Use orderly, elimination, or weighted_orderly as a derivative ranking string.",span);
                        settings[key]=*ranking;
                        continue;
                    }
                    if(!normal&&!discovery&&(key=="keep_order"||key=="persistent_rank")) {
                        const auto flag=integer(value,span);
                        if(flag<0||(key=="persistent_rank"&&flag>1))
                            fail("R2560","Use a nonnegative retained order and persistent_rank of zero or one.",span);
                        settings[key]=key=="persistent_rank"?SymbolicJson(flag==1):SymbolicJson(flag);
                        continue;
                    }
                    if(key!="time"&&key!="parameters"&&!(normal&&key=="query")&&!(discovery&&key=="candidates"))
                        fail("R2560","Unsupported differential jet option: "+key,span);
                    const auto data=workflowLiftValue(value,span);
                    if(!exactReal(data)||data.columns!=1)
                        fail("R2560","Differential jet parameters, equations and tests require exact real columns.",span);
                    if(key=="time")settings[key]=workflowBareSymbol(data,span);
                    else if(key=="parameters")settings[key]=workflowSymbols(data,span);
                    else settings[key=="query"?"queries":key]=data.entries;
                    workflowMerge(model,data);
                }
            }
            if(normal&&!settings.contains("queries"))
                fail("R2560","Differential normal form requires options(query=Q).",span);
            auto request=workflowRequest(model,operation);
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="dae_decompose") {
            if(args.size()!=4)fail("R2560","Use sympoly(\"dae_decompose\",F,X,options(velocities=V)).",span);
            model=lift(1);
            const auto states=lift(2);
            if((model.type!=Type::Symbolic&&model.type!=Type::SymbolicMatrix)||model.columns!=1||
               (states.type!=Type::Symbolic&&states.type!=Type::SymbolicMatrix)||states.columns!=1||
               model.complex||model.approximate||states.complex||states.approximate||
               !model.conditions.empty()||!states.conditions.empty())
                fail("R2560","Use an unconditional exact real polynomial residual column and a column of declared states.",span);
            const auto coordinates=workflowSymbols(states,span);
            workflowMerge(model,states);
            const auto options=evaluate(*args[3],depth+1);
            const auto* fields=recordFields(options);
            if(!fields||!fields->contains("velocities"))fail("R2560","Supply velocities=V in the DAE options.",span);
            auto settings=SymbolicJson::object();
            for(const auto& [key,entry]:*fields) {
                if(key!="time"&&key!="velocities"&&key!="parameters"&&key!="nonzero")
                    fail("R2560","Unsupported DAE decomposition option: "+key,span);
                const auto data=workflowLiftValue(entry,span);
                if((data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix)||data.columns!=1||
                   data.complex||data.approximate||!data.conditions.empty())
                    fail("R2560","Use exact time, velocity and parameter symbols and unconditional polynomial nonzero restrictions.",span);
                if(key=="time")settings[key]=workflowBareSymbol(data,span);
                else if(key=="nonzero")settings[key]=data.entries;
                else settings[key]=workflowSymbols(data,span);
                workflowMerge(model,data);
            }
            auto request=workflowRequest(model,operation);
            request["variables"]=coordinates;
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="differential_characteristic_decompose") {
            if(args.size()!=3&&args.size()!=4)
                fail("R2560","Supply exact polynomial equations, consecutive jet symbols, and optional settings.",span);
            model=lift(1);
            const auto jets=lift(2);
            if((model.type!=Type::Symbolic&&model.type!=Type::SymbolicMatrix)||model.columns!=1||
               model.complex||model.approximate||!model.conditions.empty()||
               jets.complex||jets.approximate||!jets.conditions.empty())
                fail("R2560","Use unconditional exact rational polynomials and declared real jet symbols.",span);
            auto settings=SymbolicJson{{"variables",workflowSymbols(jets,span)},
                                      {"jet_columns",jets.columns},{"jet_rows",jets.rows}};
            workflowMerge(model,jets);
            if(args.size()==4) {
                const auto options=evaluate(*args.at(3),depth+1);
                const auto* fields=recordFields(options);
                if(!fields)fail("R2560","Use a typed options record.",span);
                for(const auto& [key,entry]:*fields) {
                    if(key=="time") {
                        const auto clock=workflowLiftValue(entry,span);
                        if(clock.complex||clock.approximate||!clock.conditions.empty())
                            fail("R2560","The clock must be a declared real symbol.",span);
                        settings[key]=workflowBareSymbol(clock,span);
                        workflowMerge(model,clock);
                    } else if(key=="max_closure"||key=="max_charts") {
                        const auto limit=integer(entry,span);
                        const bool charts=key=="max_charts";
                        if(limit<(charts?1:0)||limit>(charts?48:6))
                            fail("R2560","Use max_closure in 0..6 and max_charts in 1..48.",span);
                        settings[key]=limit;
                    } else fail("R2560","Unknown differential characteristic setting: "+key,span);
                }
            }
            auto request=workflowRequest(model,operation);
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="differential_decompose") {
            if(args.size()!=4)fail("R2560","Use sympoly(\"differential_decompose\",F,X,options(constraint=C)).",span);
            model=lift(1);
            const auto states=lift(2);
            if((model.type!=Type::Symbolic&&model.type!=Type::SymbolicMatrix)||model.columns!=1||
               (states.type!=Type::Symbolic&&states.type!=Type::SymbolicMatrix)||states.columns!=1||
               model.complex||model.approximate||states.complex||states.approximate||!states.conditions.empty())
                fail("R2560","Use exact real rational dynamics and a column of declared state symbols.",span);
            const auto coordinates=workflowSymbols(states,span);
            workflowMerge(model,states);
            const auto options=evaluate(*args[3],depth+1);
            const auto* fields=recordFields(options);
            if(!fields||fields->contains("constraint")==fields->contains("constraints"))
                fail("R2560","Supply either scalar constraint=C or the constraints column.",span);
            auto settings=SymbolicJson::object();
            for(const auto& [key,entry]:*fields) {
                if(key=="max_closure") {
                    const auto limit=integer(entry,span);
                    if(limit<0||limit>6)fail("R2560","Differential decomposition max_closure must be from 0 to 6.",span);
                    settings[key]=limit;
                    continue;
                }
                if(key=="control_fields") {
                    const auto value=workflowLiftValue(entry,span);
                    if((value.type!=Type::Symbolic&&value.type!=Type::SymbolicMatrix)||
                       value.complex||value.approximate||value.rows!=coordinates.size()||
                       value.columns<1||value.columns>4||value.entries.size()!=value.rows*value.columns)
                        fail("R2560","Use an exact rational control_fields matrix with one row per state and one to four columns.",span);
                    auto controls=SymbolicJson::array();
                    for(std::size_t column=0;column<value.columns;++column) {
                        auto field=SymbolicJson::array();
                        for(std::size_t row=0;row<value.rows;++row)
                            field.push_back(value.entries[row*value.columns+column]);
                        controls.push_back(std::move(field));
                    }
                    settings[key]=std::move(controls);
                    workflowMerge(model,value);
                    continue;
                }
                if(key=="parameter_maps") {
                    const auto maps=workflowLiftValue(entry,span);
                    if((maps.type!=Type::Symbolic&&maps.type!=Type::SymbolicMatrix)||maps.rows<1||maps.rows>8||
                       maps.columns<1||maps.columns>6||maps.complex||maps.approximate||!maps.conditions.empty())
                        fail("R2560","Supply up to eight unconditional polynomial map rows.",span);
                    auto images=SymbolicJson::array();
                    for(std::size_t row=0;row<maps.rows;++row) {
                        const auto first=maps.entries.begin()+row*maps.columns;
                        images.push_back(std::vector<std::string>(first,first+maps.columns));
                    }
                    settings[key]=std::move(images);
                    workflowMerge(model,maps);
                    continue;
                }
                if(key!="constraint"&&key!="constraints"&&key!="time"&&key!="parameters"&&key!="nonzero"&&key!="map_parameters")
                    fail("R2560","Unsupported differential decomposition option: "+key,span);
                const auto value=workflowLiftValue(entry,span);
                if((value.type!=Type::Symbolic&&value.type!=Type::SymbolicMatrix)||value.columns!=1||
                   value.complex||value.approximate||
                   ((key=="parameters"||key=="map_parameters"||key=="time")&&!value.conditions.empty())||
                   (key=="constraint"&&value.entries.size()!=1)||
                   (key=="constraints"&&(value.entries.empty()||value.entries.size()>12)))
                    fail("R2560","Use up to twelve exact polynomial constraints, exact inequations and distinct parameter or clock symbols.",span);
                if(key=="constraint")settings[key]=value.entries.front();
                else if(key=="parameters"||key=="map_parameters")settings[key]=workflowSymbols(value,span);
                else if(key=="time")settings[key]=workflowBareSymbol(value,span);
                else settings[key]=value.entries;
                workflowMerge(model,value);
            }
            auto request=workflowRequest(model,operation);
            request["variables"]=coordinates;
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="differential_jet_fiber") {
            if(args.size()!=4)
                fail("R2560","Supply exact model equations, states and measured observation jets.",span);
            model=lift(1);
            const auto states=lift(2);
            const auto stateNames=workflowSymbols(states,span);
            if(model.columns!=1||states.columns!=1||
               (model.type!=Type::Symbolic&&model.type!=Type::SymbolicMatrix)||model.complex||model.approximate)
                fail("R2560","Use exact real model and state columns for the measured jet analysis.",span);
            workflowMerge(model,states);
            const auto options=evaluate(*args[3],depth+1);
            const auto* fields=recordFields(options);
            if(!fields||!fields->contains("measured"))
                fail("R2560","Supply measured=Y in the jet fiber options.",span);
            SymbolicJson settings;
            for(const auto& [key,entry]:*fields) {
                if(key!="measured"&&key!="parameters")
                    fail("R2560","Unsupported measured jet fiber option: "+key,span);
                const auto value=workflowLiftValue(entry,span);
                if(value.complex||value.approximate||!value.conditions.empty()||
                   (value.type!=Type::Symbolic&&value.type!=Type::SymbolicMatrix))
                    fail("R2560","Measured jets require exact rational entries and declared real parameters.",span);
                if(key=="parameters") {
                    if(value.columns!=1)fail("R2560","Use a column of constant parameter symbols.",span);
                    settings[key]=workflowSymbols(value,span);
                    workflowMerge(model,value);
                } else {
                    settings[key]=value.entries;
                    settings["observed_rows"]=value.rows;
                    settings["observed_columns"]=value.columns;
                }
            }
            auto request=workflowRequest(model,operation);
            request["variables"]=stateNames;
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="verify_lie_symmetry") {
            if(args.size()!=4)
                fail("R2560","Use sympoly(\"verify_lie_symmetry\",F,X,options(time=t,generator=Xi)).",span);
            const auto exact=[](const SymbolicData& data) {
                return (data.type==Type::Symbolic||data.type==Type::SymbolicMatrix)&&!data.complex&&!data.approximate;
            };
            model=lift(1);
            const auto states=lift(2);
            if(!exact(model)||!exact(states)||model.columns!=1||states.columns!=1||
               model.entries.size()!=states.entries.size())
                fail("R2560","Use matching columns for the exact real field and its declared states.",span);
            const auto coordinates=workflowSymbols(states,span);
            workflowMerge(model,states);
            const auto supplied=evaluate(*args[3],depth+1);
            const auto* options=recordFields(supplied);
            if(!options||!options->contains("time")||!options->contains("generator"))
                fail("R2560","Provide a declared clock and one spatial generator component per state.",span);
            auto settings=SymbolicJson::object();
            for(const auto& [key,entry]:*options) {
                const auto data=workflowLiftValue(entry,span);
                if(!exact(data)||data.columns!=1)
                    fail("R2560","Lie symmetry settings need exact real scalar or column data.",span);
                if(key=="time")settings[key]=workflowBareSymbol(data,span);
                else if(key=="parameters")settings[key]=workflowSymbols(data,span);
                else if(key=="time_component") {
                    if(data.entries.size()!=1)fail("R2560","Supply one scalar time-generator component.",span);
                    settings[key]=data.entries.front();
                } else if(key=="generator") {
                    if(data.entries.size()!=coordinates.size())
                        fail("R2560","The generator column must have one spatial component per state.",span);
                    settings[key]=data.entries;
                } else fail("R2560","Unsupported Lie symmetry option "+key+".",span);
                workflowMerge(model,data);
            }
            auto request=workflowRequest(model,operation);
            request["variables"]=coordinates;
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="discover_rational_integrals"||operation=="restrict_polynomial_flow") {
            const bool restrictFlow=operation=="restrict_polynomial_flow";
            if((args.size()!=3&&args.size()!=4)||(restrictFlow&&args.size()!=4))
                fail("R2560","Supply exact field and coordinate columns and an options record for the chart.",span);
            model=lift(1);
            const auto coordinates=lift(2);
            const auto exact=[](const SymbolicData& data) {
                return (data.type==Type::Symbolic||data.type==Type::SymbolicMatrix)&&data.columns==1&&
                    !data.complex&&!data.approximate&&data.conditions.empty();
            };
            if(model.type!=Type::SymbolicMatrix||!exact(model)||!exact(coordinates)||model.rows!=coordinates.rows)
                fail("R2560","Supply matching unconditional real field and coordinate columns.",span);
            auto settings=SymbolicJson{{"variables",workflowSymbols(coordinates,span)}};
            workflowMerge(model,coordinates);
            if(args.size()==4) {
                const auto supplied=evaluate(*args[3],depth+1);
                const auto* options=recordFields(supplied);
                if(!options||(restrictFlow&&options->size()!=3))
                    fail("R2560","Use options(chart=U,embedding=E,projection=P) for exact flow restriction.",span);
                for(const auto& [key,entry]:*options) {
                    if((restrictFlow&&key!="chart"&&key!="embedding"&&key!="projection")||
                       (!restrictFlow&&key!="factors"))
                        fail("R2560","Unknown exact flow option: "+key,span);
                    const auto data=workflowLiftValue(entry,span);
                    if(!exact(data))fail("R2560","Use unconditional real exact columns for the flow options.",span);
                    if(key=="chart")settings[key]=workflowSymbols(data,span);
                    else settings[key]=data.entries;
                    workflowMerge(model,data);
                }
            }
            auto request=workflowRequest(model,operation);
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="search_time_symmetries"||operation=="integrability_test"||operation=="reduce_integral_level") {
            if(args.size()!=4)
                fail("R2560","Use an exact polynomial field, its coordinates, and a typed options record.",span);
            model=lift(1);
            const auto coordinates=lift(2);
            if(model.type!=Type::SymbolicMatrix||model.columns!=1||model.rows!=coordinates.rows||
               model.complex||model.approximate||!model.conditions.empty())
                fail("R2560","Use exact unconditional field and coordinate columns of equal height.",span);
            auto ids=workflowSymbols(coordinates,span);
            const auto supplied=evaluate(*args[3],depth+1);
            const auto* options=recordFields(supplied);
            if(!options)fail("R2560","Use a typed options record.",span);
            auto settings=SymbolicJson::object();
            workflowMerge(model,coordinates);
            if(operation=="integrability_test") {
                if(options->size()!=1||!options->contains("degree"))
                    fail("R2560","Use options(degree=2) for the first-integral rank search.",span);
                const auto degree=integer(options->at("degree"),span);
                if(degree<1||degree>4)fail("R2560","First integral search supports degree 1..4.",span);
                settings["degree"]=degree;
            } else if(operation=="search_time_symmetries") {
                if(!options->contains("time")||
                   options->size()!=1u+options->contains("degree")+options->contains("denominator"))
                    fail("R2560","Use options(time=t[,degree=2][,denominator=Q]).",span);
                if(options->contains("denominator")) {
                    const auto data=workflowLiftValue(options->at("denominator"),span);
                    if(data.type!=Type::Symbolic||data.complex||data.approximate||!data.conditions.empty())
                        fail("R2560","Use one unconditional exact polynomial denominator.",span);
                    settings["denominator"]=data.entries.front();
                    workflowMerge(model,data);
                }
                const auto time=workflowLiftValue(options->at("time"),span);
                ids.insert(ids.begin(),workflowBareSymbol(time,span));
                workflowMerge(model,time);
                if(options->contains("degree")) {
                    const auto degree=integer(options->at("degree"),span);
                    if(degree<0||degree>3)fail("R2560","Point symmetry search supports degree 0..3.",span);
                    settings["degree"]=degree;
                }
            } else {
                if(options->size()!=3||!options->contains("integral")||!options->contains("level")||
                   !options->contains("coordinate"))
                    fail("R2560","Use options(integral=I,level=c,coordinate=j).",span);
                const auto coordinate=integer(options->at("coordinate"),span);
                if(coordinate<1||coordinate>static_cast<I>(ids.size()))
                    fail("R2560","Choose a one-based elimination coordinate within the state column.",span);
                settings["coordinate"]=coordinate;
                for(const auto* key:{"integral","level"}) {
                    const auto data=workflowLiftValue(options->at(key),span);
                    if(data.type!=Type::Symbolic||data.approximate||data.complex||!data.conditions.empty())
                        fail("R2560","The integral and level must be unconditional exact real scalars.",span);
                    settings[key]=data.entries.front();
                    workflowMerge(model,data);
                }
            }
            auto request=workflowRequest(model,operation);
            request["variables"]=ids;
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="restrict_affine_flow") {
            if(args.size()!=4)
                fail("R2560","Use sympoly(\"restrict_affine_flow\",F,X,options(...)).",span);
            model=lift(1);
            const auto states=lift(2);
            const auto exact=[](const SymbolicData& data) {
                return (data.type==Type::Symbolic||data.type==Type::SymbolicMatrix)&&!data.approximate&&!data.complex;
            };
            if(!exact(model)||!exact(states)||states.columns!=1||model.columns!=1||
               states.entries.size()!=model.entries.size())
                fail("R2560","Supply matching exact real field and state columns.",span);
            const auto stateIds=workflowSymbols(states,span);
            workflowMerge(model,states);
            const auto supplied=evaluate(*args.at(3),depth+1);
            const auto* options=recordFields(supplied);
            if(!options||!options->contains("coordinates")||!options->contains("embedding")||
               !options->contains("offset")||!options->contains("projection"))
                fail("R2560","Affine reduction needs coordinates, embedding, offset and projection options.",span);
            const auto chart=workflowLiftValue(options->at("coordinates"),span);
            if(!exact(chart)||!chart.conditions.empty()||chart.columns!=1)
                fail("R2560","The reduced coordinates must be a column of distinct real symbols.",span);
            const auto reducedIds=workflowSymbols(chart,span);
            const auto n=stateIds.size(),k=reducedIds.size();
            workflowMerge(model,chart);
            auto settings=SymbolicJson{{"coordinates",reducedIds}};
            for(const auto& [key,entry]:*options) {
                if(key=="coordinates")continue;
                const auto data=workflowLiftValue(entry,span);
                if(!exact(data)||!data.conditions.empty())
                    fail("R2560","Affine chart options require exact real values without source restrictions.",span);
                if(key=="parameters") {
                    if(data.columns!=1)fail("R2560","Use an exact column of parameter symbols.",span);
                    settings[key]=workflowSymbols(data,span);
                } else {
                    if(key!="embedding"&&key!="offset"&&key!="projection")
                        fail("R2560","Unknown affine restriction option: "+key,span);
                    if(data.rows!=(key=="projection"?k:n)||data.columns!=(key=="embedding"?k:key=="offset"?1:n))
                        fail("R2560","Incorrect affine restriction matrix shape for "+key+".",span);
                    settings[key]=data.entries;
                }
                workflowMerge(model,data);
            }
            auto request=workflowRequest(model,operation);
            request["variables"]=stateIds;
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="differential_eliminate") {
            if(args.size()!=4)
                fail("R2560","Use sympoly(\"differential_eliminate\",[F;H],X,options(jets=J)).",span);
            model=lift(1);
            const auto states=lift(2);
            if(model.type!=Type::SymbolicMatrix||model.columns!=1||model.complex||model.approximate||
               (states.type!=Type::Symbolic&&states.columns!=1)||states.complex||states.approximate)
                fail("R2560","Use an exact real column of dynamics and observations and a column of declared states.",span);
            const auto coordinates=workflowSymbols(states,span);
            workflowMerge(model,states);

            const auto supplied=evaluate(*args.at(3),depth+1);
            const auto* options=recordFields(supplied);
            if(!options||!options->contains("jets"))
                fail("R2560","Differential elimination requires a declared output jet matrix in options.",span);
            const auto read=[&](const Value& value){
                auto data=workflowLiftValue(value,span);
                if((data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix)||
                   data.complex||data.approximate||!data.conditions.empty())
                    fail("R2560","Jet and parameter entries must be independent declared real symbols.",span);
                return data;
            };
            const auto jets=read(options->at("jets"));
            auto settings=SymbolicJson{{"jets",workflowSymbols(jets,span)},{"jet_columns",jets.columns}};
            workflowMerge(model,jets);
            for(const auto& [key,value]:*options) {
                if(key=="jets")continue;
                if(key=="branch") {
                    const auto expressions=workflowLiftValue(value,span);
                    if((expressions.type!=Type::Symbolic&&expressions.type!=Type::SymbolicMatrix)||
                       expressions.columns!=1||expressions.complex||expressions.approximate||expressions.entries.empty())
                        fail("R2560","Supply an exact real column of branch expressions to set equal to zero.",span);
                    settings[key]=expressions.entries;
                    workflowMerge(model,expressions);
                    continue;
                }
                if(key=="time") {
                    const auto clock=read(value);
                    settings[key]=workflowBareSymbol(clock,span);
                    workflowMerge(model,clock);
                    continue;
                }
                if(key=="verify_relations") {
                    const auto candidate=workflowLiftValue(value,span);
                    if((candidate.type!=Type::Symbolic&&candidate.type!=Type::SymbolicMatrix)||
                       candidate.columns!=1||candidate.entries.empty()||candidate.entries.size()>4||
                       candidate.approximate||candidate.complex||!candidate.conditions.empty())
                        fail("R2560","Supply one to four exact polynomial relations without new source guards.",span);
                    settings[key]=candidate.entries;
                    workflowMerge(model,candidate);
                    continue;
                }
                if(key!="input_jets"&&key!="parameters")
                    fail("R2560","Unknown differential elimination option: "+key,span);
                const auto data=read(value);
                if((key=="input_jets"&&data.columns!=jets.columns)||(key=="parameters"&&data.columns!=1))
                    fail("R2560","Use matching orders in both jet matrices and a column of parameters.",span);
                settings[key]=workflowSymbols(data,span);
                workflowMerge(model,data);
            }
            auto request=workflowRequest(model,operation);
            request["variables"]=coordinates;
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="discover_polynomial_connections"||operation=="certify_generalized_hopf"||operation=="certify_double_hopf"||
           operation=="certify_directional_escape") {
            const bool connection=operation=="discover_polynomial_connections";
            const bool doubleHopf=operation=="certify_double_hopf";
            const bool hopf=doubleHopf||operation=="certify_generalized_hopf";
            if(args.size()!=4&&(!connection||args.size()!=3))
                fail("R2560","Supply an exact vector field, state column and certificate options.",span);
            model=lift(1);
            const auto coordinates=lift(2);
            const auto exact=[](const SymbolicData& data) {
                return !data.complex&&!data.approximate&&data.conditions.empty();
            };
            if(!exact(model)||!exact(coordinates)||model.columns!=1||coordinates.columns!=1||
               model.rows!=coordinates.rows||model.rows>(hopf?6u:5u)||model.rows<((connection||hopf)?2u:1u))
                fail("R2560","Use matching unconditional exact field and state columns.",span);
            auto variables=workflowSymbols(coordinates,span);
            const auto stateCount=variables.size();
            workflowMerge(model,coordinates);
            auto request=workflowRequest(model,operation);
            if(args.size()==4) {
                const auto supplied=evaluate(*args.at(3),depth+1);
                const auto* options=recordFields(supplied);
                if(!options||(!connection&&!options->contains(hopf?"parameters":"box")))
                    fail("R2560","Supply certificate options with parameters for Hopf or a chart box for escape.",span);
                for(const auto& [name,value]:*options) {
                    if(hopf&&!doubleHopf&&name=="mode") {
                        const auto* method=std::get_if<std::string>(&value);
                        if(!method||(*method!="radial"&&*method!="focus"))
                            fail("R2560","Select the radial or focus generalized Hopf certificate.",span);
                        request[name]=*method;
                        continue;
                    }
                    if(connection&&name=="kind") {
                        const auto* kind=std::get_if<std::string>(&value);
                        if(!kind||(*kind!="auto"&&*kind!="homoclinic"&&*kind!="heteroclinic"))
                            fail("R2560","Use auto, homoclinic or heteroclinic connection search.",span);
                        request[name]=*kind;
                        continue;
                    }
                    if(!hopf&&(name=="axis"||(connection&&name=="graph_degree")||
                        (!connection&&(name=="direction"||name=="subdivision_depth")))) {
                        const auto number=integer(value,span);
                        if((name=="axis"&&(number<(connection?0:1)||number>static_cast<I>(stateCount)))||
                           ((name=="graph_degree"||name=="subdivision_depth")&&(number<0||number>8))||
                           (name=="direction"&&number!=-1&&number!=1))
                            fail("R2560","Choose a valid axis, direction or degree/subdivision bound.",span);
                        request[name]=number;
                        continue;
                    }
                    if(connection)fail("R2560","Unknown polynomial connection option: "+name,span);
                    const auto data=workflowLiftValue(value,span);
                    if(!exact(data))fail("R2560","Use unconditional exact certificate options.",span);
                    if(hopf&&name=="parameters") {
                        if(data.rows!=2||data.columns!=1)fail("R2560","Use a column of two unfolding symbols.",span);
                        for(const auto& parameter:workflowSymbols(data,span)) {
                            if(std::ranges::find(variables,parameter)!=variables.end())
                                fail("R2560","Unfolding parameters must be independent of the state coordinates.",span);
                            variables.push_back(parameter);
                        }
                    } else if(doubleHopf&&name=="radii_squared") {
                        if(data.rows!=2||data.columns!=1)
                            fail("R2560","Use positive exact radii squared in a two-entry column.",span);
                        request[name]=data.entries;
                    } else if(hopf&&!doubleHopf&&name=="parameter_point") {
                        if(data.rows!=2||data.columns!=1)
                            fail("R2560","The focus parameter candidate must be an exact two-entry column.",span);
                        request[name]=data.entries;
                    } else if(!hopf&&name=="weights") {
                        if(data.rows!=stateCount||data.columns!=1)
                            fail("R2560","Use one exact directional weight per state.",span);
                        request[name]=data.entries;
                    } else if(!hopf&&name=="box") {
                        if(data.rows!=stateCount||data.columns!=2)
                            fail("R2560","Use one [lower, upper] row per chart coordinate, starting with the radial coordinate.",span);
                        request[name]=data.entries;
                    } else if((hopf&&!doubleHopf&&name=="switch_radius2")||(!hopf&&(name=="initial_radius"||name=="target_radius"))) {
                        if(data.entries.size()!=1)fail("R2560","The radius option must be an exact scalar.",span);
                        request[name]=data.entries.front();
                    } else fail("R2560","Unknown certificate option: "+name,span);
                    workflowMerge(model,data);
                }
            }
            request["variables"]=std::move(variables);
            if(hopf) {
                request["state_count"]=stateCount;
                const bool focus=request.value("mode",std::string("radial"))=="focus";
                if((focus&&request.contains("switch_radius2"))||(!focus&&request.contains("parameter_point")))
                    fail("R2560","Use parameter_point in focus mode and switch_radius2 in radial mode.",span);
            }
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span,12000000u),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="certify_planar_hopf") {
            if(args.size()!=4)
                fail("R2560","Use sympoly(\"certify_planar_hopf\",F,X,options(parameter=mu,point=x0,parameter_value=a)).",span);
            model=lift(1);
            const auto coordinates=lift(2);
            const auto supplied=evaluate(*args.at(3),depth+1);
            const auto* options=recordFields(supplied);
            const auto exact=[](const SymbolicData& value) {
                return !value.complex&&!value.approximate&&value.conditions.empty();
            };
            if(!options||options->size()!=3||!options->contains("parameter")||
               !options->contains("point")||!options->contains("parameter_value"))
                fail("R2560","Supply exactly parameter, point and parameter_value for the planar Hopf certificate.",span);
            const auto parameter=workflowLiftValue(options->at("parameter"),span);
            const auto point=workflowLiftValue(options->at("point"),span);
            const auto location=workflowLiftValue(options->at("parameter_value"),span);
            if(model.type!=Type::SymbolicMatrix||model.rows!=2||model.columns!=1||!exact(model)||
               coordinates.type!=Type::SymbolicMatrix||coordinates.rows!=2||coordinates.columns!=1||!exact(coordinates)||
               parameter.type!=Type::Symbolic||!exact(parameter)||point.type!=Type::SymbolicMatrix||point.rows!=2||
               point.columns!=1||!exact(point)||location.type!=Type::Symbolic||!exact(location))
                fail("R2560","Use exact real two-entry field, coordinate and candidate columns, plus an exact parameter and value.",span);
            auto variables=workflowSymbols(coordinates,span);
            const auto parameterId=workflowSymbols(parameter,span).front();
            if(std::ranges::find(variables,parameterId)!=variables.end())
                fail("R2560","The Hopf parameter must differ from both state coordinates.",span);
            variables.push_back(parameterId);
            workflowMerge(model,coordinates);
            workflowMerge(model,parameter);
            auto request=workflowRequest(model,operation);
            request["variables"]=std::move(variables);
            request["point"]=point.entries;
            request["parameter_value"]=location.entries.front();
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="search_dynamics_sos") {
            if(args.size()!=3&&args.size()!=4)
                fail("R2560","Use sympoly(\"search_dynamics_sos\",F,X[,options(...)]) with an exact polynomial field.",span);
            model=lift(1);
            const auto coordinates=lift(2);
            const auto exactColumn=[](const SymbolicData& data) {
                return (data.type==Type::Symbolic||data.type==Type::SymbolicMatrix)&&data.columns==1&&
                    !data.complex&&!data.approximate&&data.conditions.empty();
            };
            if(!exactColumn(model)||!exactColumn(coordinates)||model.rows!=coordinates.rows||model.rows>3)
                fail("R2560","Use equal columns of 1..3 exact real field components and declared coordinates.",span);
            workflowMerge(model,coordinates);
            auto request=workflowRequest(model,operation);
            request["variables"]=workflowSymbols(coordinates,span);
            if(args.size()==4) {
                const auto supplied=evaluate(*args.at(3),depth+1);
                const auto* options=recordFields(supplied);
                if(!options)fail("R2560","Dynamics SOS settings require an options record.",span);
                for(const auto& [key,entry]:*options) {
                    if(key=="iterations"||key=="degree")request[key]=integer(entry,span);
                    else if(key=="radius"||key=="margin"||key=="level") {
                        if(const auto* source=std::get_if<std::string>(&entry))request[key]=*source;
                        else {
                            const auto exact=workflowLiftValue(entry,span);
                            if(exact.type!=Type::Symbolic||!exactColumn(exact)||exact.entries.size()!=1||!exact.names.empty())
                                fail("R2560","Dynamics SOS radius, margin and level require closed exact rationals.",span);
                            request[key]=exact.entries.front();
                        }
                    } else fail("R2560","Unknown dynamics SOS option: "+key,span);
                }
            }
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span,32000000),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }

        if(operation=="search_affine_sdp"||operation=="search_sos") {
            const bool sos=operation=="search_sos";
            if(args.size()!=3&&args.size()!=4)
                fail("R2560","Supply an exact polynomial or affine pencil, coordinates and optional search settings.",span);
            model=lift(1);
            const auto coordinates=lift(2);
            const bool modelShape=sos?model.type==Type::Symbolic:
                model.type==Type::SymbolicMatrix&&model.rows==model.columns;
            if(!modelShape||model.complex||model.approximate||!model.conditions.empty()||
               (coordinates.type!=Type::Symbolic&&coordinates.type!=Type::SymbolicMatrix)||
               coordinates.columns!=1||coordinates.complex||coordinates.approximate||!coordinates.conditions.empty())
                fail("R2560","Use exact real rational data and a column of declared real coordinates.",span);
            workflowMerge(model,coordinates);
            auto request=workflowRequest(model,operation);
            request["variables"]=workflowSymbols(coordinates,span);
            request["rows"]=model.rows;
            request["columns"]=model.columns;
            if(args.size()==4) {
                const auto supplied=evaluate(*args.at(3),depth+1);
                const auto* options=recordFields(supplied);
                if(!options)fail("R2560","Conic search settings require an options record.",span);
                for(const auto& [key,value]:*options) {
                    if(key!="iterations"&&!(sos&&key=="basis_degree"))
                        fail("R2560","Unknown option for "+operation+": "+key,span);
                    request[key]=integer(value,span);
                }
            }
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span,32000000),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }

        if(operation=="affine_sdp_line"||operation=="quartic_sos") {
            const bool sos=operation=="quartic_sos";
            if(args.size()!=3&&args.size()!=4)
                fail("R2560",sos?"Use sympoly(\"quartic_sos\",f,[x],options(bits=32)).":
                    "Use sympoly(\"affine_sdp_line\",pencil,[t],options(objective=c,bits=32)).",span);
            model=lift(1);
            const auto coordinate=lift(2);
            const bool modelShape=sos?model.type==Type::Symbolic:
                model.type==Type::SymbolicMatrix&&model.rows==model.columns;
            if(!modelShape||model.complex||model.approximate||!model.conditions.empty()||
               coordinate.type!=Type::SymbolicMatrix||coordinate.rows!=1||coordinate.columns!=1||
               coordinate.complex||coordinate.approximate||!coordinate.conditions.empty())
                fail("R2560",sos?"Use an exact real scalar polynomial and a symbolic column with one coordinate.":
                    "Use an exact real symmetric matrix and a symbolic column with one coordinate.",span);
            auto settings=SymbolicJson::object();
            if(args.size()==4) {
                const auto supplied=evaluate(*args.at(3),depth+1);
                const auto* options=recordFields(supplied);
                if(!options)fail("R2560","Affine SDP line options require an options record.",span);
                for(const auto& [key,value]:*options) {
                    if(key=="bits")settings[key]=integer(value,span);
                    else if(key=="objective"&&!sos) {
                        const auto data=workflowLiftValue(value,span);
                        if(data.type!=Type::Symbolic||data.entries.size()!=1||data.complex||data.approximate||
                           !data.conditions.empty())
                            fail("R2560","The objective coefficient needs an unconditional exact rational scalar.",span);
                        settings[key]=data.entries.front();
                        workflowMerge(model,data);
                    } else fail("R2560","Unknown option for "+operation+": "+key,span);
                }
            }
            workflowMerge(model,coordinate);
            auto request=workflowRequest(model,operation);
            request["variables"]=workflowSymbols(coordinate,span);
            if(!sos) {
                request["rows"]=model.rows;
                request["columns"]=model.columns;
            }
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }

        if(operation=="certify_rational_dimension_scales"||operation=="shapley_polynomial_density") {
            const bool scales=operation=="certify_rational_dimension_scales";
            if(args.size()!=4)
                fail("R2560","Supply an exact model, declared coordinates and rational support options.",span);
            model=lift(1);
            const auto coordinates=lift(2);
            const auto exact=[](const SymbolicData& data) {
                return (data.type==Type::Symbolic||data.type==Type::SymbolicMatrix)&&
                    !data.complex&&!data.approximate;
            };
            if(!exact(model)||!model.conditions.empty()||(scales?model.type!=Type::SymbolicMatrix:model.type!=Type::Symbolic)||
               !exact(coordinates)||coordinates.columns!=1||coordinates.rows<1||coordinates.rows>4||!coordinates.conditions.empty())
                fail("R2560","Use an exact dimension matrix or scalar polynomial and a column of 1..4 real coordinates.",span);
            const auto supplied=evaluate(*args[3],depth+1);
            const auto* options=recordFields(supplied);
            if(!options||!options->contains("lower")||!options->contains("upper")||
               (scales?(!options->contains("anchors")||!options->contains("anchor_maps")):!options->contains("density")))
                fail("R2560","Supply lower and upper bounds, and either anchor indices and maps or a polynomial density.",span);
            workflowMerge(model,coordinates);
            auto settings=SymbolicJson::object();
            for(const auto& [key,value]:*options) {
                if(key=="box_depth"||(key=="root_bits"&&scales)||(key=="require_exact"&&!scales)) {
                    const auto number=integer(value,span);
                    if(number<0)fail("R2560","Shared box limits and switches must be nonnegative integers.",span);
                    settings[key]=number;
                    continue;
                }
                const auto boxLimit=key=="lower"||key=="upper";
                const auto index=key=="anchors"&&scales;
                const auto map=key=="anchor_maps"&&scales;
                const auto density=key=="density"&&!scales;
                if(!boxLimit&&!index&&!map&&!density)fail("R2560","Unknown option for "+operation+": "+key,span);
                auto data=workflowLiftValue(value,span);
                // Integer columns are commonly entered as ordinary matrices. Accept only
                // safe binary64 integers here and leave nonintegral data to explicit symexact.
                if((boxLimit||index)&&data.approximate) {
                    if(const auto* numeric=std::get_if<MatrixValue>(&value);numeric&&!(*numeric)->pentarnion) {
                        const auto safeInteger=[](const auto& element) {
                            const auto coordinate=element.coefficients()[0];
                            return std::isfinite(coordinate)&&std::abs(coordinate)<9007199254740992.0&&
                                std::trunc(coordinate)==coordinate;
                        };
                        if(std::ranges::all_of((*numeric)->values,safeInteger)) {
                            data.entries.clear();
                            for(const auto& element:(*numeric)->values)
                                data.entries.push_back(std::to_string(static_cast<I>(element.coefficients()[0])));
                            data.approximate=false;
                        }
                    }
                }
                if(!exact(data)||data.columns!=1||data.entries.empty()||
                   ((boxLimit||index)&&(!data.names.empty()||!data.conditions.empty()))||
                   (boxLimit&&data.rows!=coordinates.rows)||(density&&(data.type!=Type::Symbolic||!data.conditions.empty())))
                    fail("R2560","Use exact rational data for option "+key+".",span);
                settings[key]=density?SymbolicJson(data.entries.front()):SymbolicJson(data.entries);
                if(map||density)workflowMerge(model,data);
            }
            auto request=workflowRequest(model,operation);
            request["variables"]=workflowSymbols(coordinates,span);
            request["matrix_rows"]=model.rows;
            request["matrix_columns"]=model.columns;
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span,32000000),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }

        if(operation=="shapley_gaussian_polynomial"||operation=="shapley_student_t") {
            const bool student=operation=="shapley_student_t";
            if(args.size()!=4)
                fail("R2560",student?
                    "Use sympoly(\"shapley_student_t\",f,X,options(scatter=S,dof=nu[,mean=m])).":
                    "Use sympoly(\"shapley_gaussian_polynomial\",f,X,options(covariance=C[,mean=m])).",span);
            model=lift(1);
            const auto coordinates=lift(2);
            const auto exact=[](const SymbolicData& data){
                return !data.complex&&!data.approximate&&data.conditions.empty();
            };
            if(model.type!=Type::Symbolic||!exact(model)||
               (coordinates.type!=Type::Symbolic&&coordinates.type!=Type::SymbolicMatrix)||
               coordinates.columns!=1||coordinates.rows<1||coordinates.rows>5||!exact(coordinates))
                fail("R2560","Use an exact scalar polynomial and a column of 1..5 exact real coordinate symbols.",span);
            const auto supplied=evaluate(*args[3],depth+1);
            const auto* options=recordFields(supplied);
            if(!options||!options->contains(student?"scatter":"covariance")||(student&&!options->contains("dof"))||
               options->size()!=(student?2u:1u)+static_cast<unsigned>(options->contains("mean")))
                fail("R2560",student?"Supply exact scatter, dof and optionally mean.":"Supply exact covariance and optionally mean.",span);
            auto settings=SymbolicJson::object();
            for(const auto& [key,value]:*options) {
                const auto block=workflowLiftValue(value,span);
                const auto expectedRows=key=="dof"?1:coordinates.rows;
                const auto expectedColumns=key=="mean"||key=="dof"?1:coordinates.rows;
                if((block.type!=Type::Symbolic&&block.type!=Type::SymbolicMatrix)||block.rows!=expectedRows||
                   block.columns!=expectedColumns||block.entries.size()!=expectedRows*expectedColumns||!exact(block))
                    fail("R2560","Supply an exact square scatter or covariance, a matching mean column and scalar dof where required.",span);
                if(key=="dof")settings[key]=block.entries.front();
                else settings[key]=block.entries;
            }
            workflowMerge(model,coordinates);
            auto request=workflowRequest(model,operation);
            request["variables"]=workflowSymbols(coordinates,span);
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span,32000000),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }

        if(operation=="poisson_synthesize") {
            if(args.size()!=4)
                fail("R2560","Use sympoly(\"poisson_synthesize\",field,coordinates,options(hamiltonian=H[,casimir=C])).",span);
            model=lift(1);
            const auto coordinates=lift(2);
            const auto exact=[](const SymbolicData& data) {
                return !data.complex&&!data.approximate&&data.conditions.empty();
            };
            if(model.type!=Type::SymbolicMatrix||model.columns!=1||coordinates.type!=Type::SymbolicMatrix||
               coordinates.columns!=1||coordinates.rows!=model.rows||!exact(model)||!exact(coordinates))
                fail("R2560","Poisson synthesis requires exact real field and coordinate columns of the same length.",span);
            const auto supplied=evaluate(*args.at(3),depth+1);
            const auto* settings=recordFields(supplied);
            if(!settings||(!settings->contains("hamiltonian")&&!settings->contains("rank_two")&&!settings->contains("blocks")))
                fail("R2560","Supply an exact Hamiltonian or select rank_two=1 or blocks to search for one.",span);
            auto options=SymbolicJson::object();
            for(const auto& [key,value]:*settings) {
                if(key=="casimir_degree"||key=="multiplier_degree"||key=="planar_polynomial"||
                   key=="rank_two"||key=="hamiltonian_degree"||key=="frame_degree") {
                    options[key]=integer(value,span);
                    continue;
                }
                if(key=="blocks") {
                    const auto data=workflowLiftValue(value,span);
                    if(!exact(data)||data.type!=Type::SymbolicMatrix||data.columns!=1||data.rows!=model.rows)
                        fail("R2560","Supply an exact integer block label for each state as a column.",span);
                    auto labels=SymbolicJson::array();
                    for(const auto& entry:data.entries) {
                        if(entry!="1"&&entry!="2"&&entry!="3")
                            fail("R2560","Use exact block labels 1, 2 or 3.",span);
                        labels.push_back(entry.front()-'0');
                    }
                    options[key]=std::move(labels);
                    continue;
                }
                if(key=="frame") {
                    const auto data=workflowLiftValue(value,span);
                    if(data.type!=Type::SymbolicMatrix||data.columns!=1||data.rows!=model.rows||!exact(data))
                        fail("R2560","The polynomial frame must have one component per state.",span);
                    options[key]=data.entries;
                    workflowMerge(model,data);
                    continue;
                }
                if(key!="hamiltonian"&&key!="casimir")fail("R2560","Unknown Poisson synthesis option: "+key,span);
                const auto data=workflowLiftValue(value,span);
                if(data.type!=Type::Symbolic||data.entries.size()!=1||!exact(data))
                    fail("R2560","Poisson synthesis needs an unconditional exact real scalar Hamiltonian or Casimir.",span);
                options[key]=data.entries.front();
                workflowMerge(model,data);
            }
            workflowMerge(model,coordinates);
            auto request=workflowRequest(model,operation);
            request["variables"]=workflowSymbols(coordinates,span);
            request.update(options);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="poisson_structure") {
            if(args.size()!=3&&args.size()!=4)
                fail("R2560","Use sympoly(\"poisson_structure\", tensor, coordinates, options(...)).",span);
            model=lift(1);
            const auto coordinates=lift(2);
            if(model.type!=Type::SymbolicMatrix||model.rows!=model.columns||
               coordinates.type!=Type::SymbolicMatrix||coordinates.columns!=1||coordinates.rows!=model.rows||
               model.complex||model.approximate||coordinates.complex||coordinates.approximate||
               !coordinates.conditions.empty())
                fail("R2560","A Poisson tensor needs an exact real square matrix and a column of its declared coordinates.",span);
            const auto ids=workflowSymbols(coordinates,span);
            workflowMerge(model,coordinates);
            auto settings=SymbolicJson{{"variables",ids},{"rows",model.rows},{"columns",model.columns}};
            if(args.size()==4) {
                const auto supplied=evaluate(*args.at(3),depth+1);
                const auto* options=recordFields(supplied);
                if(!options)fail("R2560","Poisson structure options must be supplied as a record.",span);
                for(const auto& [key,value]:*options) {
                    if(key=="degree") {
                        const auto limit=integer(value,span);
                        if(limit<1||limit>3)fail("R2560","The Poisson ansatz degree must be 1, 2 or 3.",span);
                        settings[key]=limit;
                        continue;
                    }
                    if(key!="hamiltonian"&&key!="dynamics"&&key!="casimirs")
                        fail("R2560","Unknown Poisson structure option: "+key,span);
                    const auto data=workflowLiftValue(value,span);
                    if((data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix)||data.columns!=1||
                       data.entries.empty()||data.complex||data.approximate||
                       (key=="hamiltonian"&&data.type!=Type::Symbolic))
                        fail("R2560","Supply an exact real Hamiltonian scalar or a column of vector-field or Casimir entries.",span);
                    if(key=="hamiltonian")settings[key]=data.entries.front();
                    else settings[key]=data.entries;
                    workflowMerge(model,data);
                }
            }
            auto request=workflowRequest(model,operation);
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="certified_delay_events") {
            if(args.size()!=4)
                fail("R2560","Use sympoly(\"certified_delay_events\",lag,t,options(lower=...,upper=...,sources=...)).",span);
            model=lift(1);
            const auto time=lift(2);
            const auto exact=[](const SymbolicData& data) {
                return !data.complex&&!data.approximate&&data.conditions.empty();
            };
            const auto vector=[](const SymbolicData& data) {
                return (data.type==Type::Symbolic||data.type==Type::SymbolicMatrix)&&
                    (data.rows==1||data.columns==1)&&!data.entries.empty();
            };
            if(!vector(model)||model.entries.size()>8||!exact(model)||time.type!=Type::Symbolic||!exact(time))
                fail("R2560","Supply one to eight unconditional exact lag polynomials and one declared real time symbol.",span);
            const auto clock=workflowBareSymbol(time,span);
            workflowMerge(model,time);
            const auto supplied=evaluate(*args.at(3),depth+1);
            const auto* fields=recordFields(supplied);
            if(!fields||!fields->contains("lower")||!fields->contains("upper")||!fields->contains("sources"))
                fail("R2560","Certified delay events need lower, upper and sources settings.",span);
            auto settings=SymbolicJson::object();
            for(const auto& [key,value]:*fields) {
                if(key=="bits") {
                    const auto bits=integer(value,span);
                    if(bits<1||bits>48)fail("R2560","Certified delay event bits must be between 1 and 48.",span);
                    settings[key]=bits;
                    continue;
                }
                if(key!="lower"&&key!="upper"&&key!="sources")fail("R2560","Unknown certified delay event option: "+key,span);
                const auto data=workflowLiftValue(value,span);
                if(!exact(data)||!vector(data)||(key=="sources"?data.entries.size()>32:data.type!=Type::Symbolic))
                    fail("R2560","Use exact rational endpoints and a scalar or vector of exact rational source times.",span);
                if(key=="sources")settings[key]=data.entries;
                else settings[key]=data.entries.front();
                workflowMerge(model,data);
            }
            auto request=workflowRequest(model,operation);
            request["variables"]={clock};
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span,8000000),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="ito_transform") {
            if(args.size()!=4)
                fail("R2560","Use sympoly(\"ito_transform\",drift,states,options(diffusion=B,map=Phi)).",span);
            model=lift(1);
            const auto states=lift(2);
            const auto isExactPolynomialInput=[](const SymbolicData& data) {
                return (data.type==Type::Symbolic||data.type==Type::SymbolicMatrix)&&
                    !data.complex&&!data.approximate&&data.conditions.empty()&&!data.entries.empty();
            };
            if(!isExactPolynomialInput(model)||!isExactPolynomialInput(states)||
               model.columns!=1||states.columns!=1||model.rows!=states.rows)
                fail("R2560","Supply matching exact real drift and state columns.",span);
            auto variableIds=workflowSymbols(states,span);
            const auto supplied=evaluate(*args[3],depth+1);
            const auto* settings=recordFields(supplied);
            if(!settings||!settings->contains("diffusion")||!settings->contains("map"))
                fail("R2560","Supply both an exact diffusion factor and a polynomial coordinate map.",span);
            workflowMerge(model,states);
            auto requestOptions=SymbolicJson{{"source_state_count",states.rows}};
            for(const auto& [key,value]:*settings) {
                if(key!="diffusion"&&key!="map"&&key!="parameters")
                    fail("R2560","Unknown Itô transformation option: "+key,span);
                const auto data=workflowLiftValue(value,span);
                if(!isExactPolynomialInput(data)||(key=="diffusion"?data.rows!=states.rows:data.columns!=1))
                    fail("R2560","Use exact real polynomial maps and diffusion factors with one row per state.",span);
                if(key=="parameters") {
                    const auto parameterIds=workflowSymbols(data,span);
                    variableIds.insert(variableIds.end(),parameterIds.begin(),parameterIds.end());
                } else {
                    requestOptions[key]=data.entries;
                    if(key=="diffusion")requestOptions["noise_count"]=data.columns;
                }
                workflowMerge(model,data);
            }
            auto request=workflowRequest(model,operation);
            request["variables"]=variableIds;
            request.update(requestOptions);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="variational_jets") {
            if(args.size()!=3&&args.size()!=4)
                fail("R2560","Use sympoly(\"variational_jets\",L,J[,options(time=t,parameters=P)]).",span);
            model=lift(1);
            const auto jets=lift(2);
            const auto exact=[](const SymbolicData& data) {
                return !data.complex&&!data.approximate&&data.conditions.empty();
            };
            if(model.type!=Type::Symbolic||jets.type!=Type::SymbolicMatrix||
               (jets.columns!=3&&jets.columns!=5&&jets.columns!=7)||model.complex||model.approximate||!exact(jets))
                fail("R2560","Supply an exact real Lagrangian and rows of three, five or seven declared jet symbols.",span);
            auto variables=workflowSymbols(jets,span);
            workflowMerge(model,jets);
            bool hasTime=false;
            auto noether=SymbolicJson::object();
            if(args.size()==4) {
                const auto supplied=evaluate(*args[3],depth+1);
                const auto* settings=recordFields(supplied);
                if(!settings)fail("R2560","Variational settings require a typed options record.",span);
                if(const auto entry=settings->find("time");entry!=settings->end()) {
                    const auto time=workflowLiftValue(entry->second,span);
                    if(!exact(time))fail("R2560","Explicit time must be an independent real variable.",span);
                    variables.push_back(workflowBareSymbol(time,span));
                    workflowMerge(model,time);
                    hasTime=true;
                }
                if(settings->contains("boundary")&&!settings->contains("generator"))
                    fail("R2560","A Noether boundary term requires a generator.",span);
                if(settings->contains("constraint_anchor")&&!settings->contains("constraints"))
                    fail("R2560","A constraint anchor requires holonomic constraints.",span);
                for(const auto& [key,value]:*settings) {
                    if(key=="time")continue;
                    if(key=="rational_action") {
                        const auto enabled=integer(value,span);
                        if(enabled!=0&&enabled!=1)fail("R2560","Use rational_action=0 or 1.",span);
                        noether[key]=enabled;
                        continue;
                    }
                    if(key!="parameters"&&key!="generator"&&key!="boundary"&&key!="constraints"&&key!="constraint_anchor")
                        fail("R2560","Unknown variational option: "+key,span);
                    const auto data=workflowLiftValue(value,span);
                    if(key=="constraints"||key=="constraint_anchor") {
                        if(!exact(data)||data.columns!=1||data.entries.empty()||
                           (key=="constraints"&&data.entries.size()>jets.rows)||
                           (data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix))
                            fail("R2560","Supply an exact constraint column or an exact column of lower-jet anchor values.",span);
                        noether[key]=data.entries;
                        workflowMerge(model,data);
                        continue;
                    }
                    if(key=="generator"||key=="boundary") {
                        const bool generator=key=="generator";
                        const auto components=generator?jets.rows:1;
                        if(!exact(data)||data.columns!=1||data.entries.size()!=components||
                           (data.type!=Type::Symbolic&&(!generator||data.type!=Type::SymbolicMatrix)))
                            fail("R2560","Supply a real exact generator column or scalar boundary term.",span);
                        noether[key]=generator?SymbolicJson(data.entries):SymbolicJson(data.entries.front());
                        workflowMerge(model,data);
                        continue;
                    }
                    if(!exact(data)||data.columns!=1)fail("R2560","Variational parameters require real declared symbols.",span);
                    const auto ids=workflowSymbols(data,span);
                    variables.insert(variables.end(),ids.begin(),ids.end());
                    workflowMerge(model,data);
                }
            }
            const bool rationalAction=noether.value("rational_action",I(0))==1;
            if(!rationalAction&&!model.conditions.empty())
                fail("R2560","A guarded rational Lagrangian requires options(rational_action=1).",span);
            if(rationalAction&&(noether.contains("constraints")||noether.contains("generator")))
                fail("R2560","Rational variational jets currently support unconstrained actions without a Noether generator.",span);
            auto request=workflowRequest(model,operation);
            request.update(SymbolicJson{{"variables",variables},{"jet_rows",jets.rows},
                {"jet_columns",jets.columns},{"has_time",hasTime}});
            request.update(noether);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="match_rational_ansatz") {
            if(args.size()!=4)
                fail("R2560","Use sympoly(\"match_rational_ansatz\",A,variables,options(target=...)).",span);
            model=lift(1);
            const auto coordinates=lift(2);
            if(model.type!=Type::SymbolicMatrix||model.rows<1||model.rows>8||
               model.columns<1||model.columns>16||model.approximate||model.complex||
               coordinates.approximate||coordinates.complex||!coordinates.conditions.empty())
                fail("R2560","Ansatz matching needs an exact 1..8 by 1..16 rational column dictionary.",span);
            const auto variables=workflowSymbols(coordinates,span);
            if(variables.empty()||variables.size()>4)
                fail("R2560","Declare one to four auxiliary coordinates.",span);
            workflowMerge(model,coordinates);
            const auto supplied=evaluate(*args[3],depth+1);
            const auto* options=recordFields(supplied);
            if(!options||!options->contains("target"))
                fail("R2560","Supply an exact target column in options(target=...).",span);
            auto settings=SymbolicJson{{"variables",variables},{"rows",model.rows},{"columns",model.columns}};
            for(const auto& [key,entry]:*options) {
                if(key=="word_labels") {
                    const auto* labels=std::get_if<std::string>(&entry);
                    if(!labels||labels->size()>2063)
                        fail("R2560","Use bounded text labels separated by vertical bars.",span);
                    settings[key]=*labels;
                    continue;
                }
                if(key!="target"&&key!="relations")fail("R2560","Unknown rational ansatz option: "+key,span);
                const auto data=workflowLiftValue(entry,span);
                const bool relations=key=="relations";
                if((data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix)||data.columns!=1||
                   data.entries.empty()||data.approximate||data.complex||
                   (relations?(data.rows>6||!data.conditions.empty()):data.rows!=model.rows))
                    fail("R2560",relations?"Supply up to six unguarded polynomial relations as a column.":
                         "Target must be an exact rational column of matching height.",span);
                settings[key]=data.entries;
                workflowMerge(model,data);
            }
            auto request=workflowRequest(model,operation);
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="ramified_series") {
            if(args.size()!=4)
                fail("R2560","Use sympoly(\"ramified_series\",P,[x;y],options(leading=c)).",span);
            model=lift(1);
            const auto variables=lift(2);
            if(model.type!=Type::Symbolic||model.complex||model.approximate||!model.conditions.empty())
                fail("R2560","Use one exact polynomial equation P(x,y)=0.",span);
            const auto ids=workflowSymbols(variables,span);
            if(ids.size()!=2)fail("R2560","Supply independent symbols [x;y].",span);
            const auto supplied=evaluate(*args[3],depth+1);
            const auto* options=recordFields(supplied);
            if(!options||(!options->contains("leading")&&!options->contains("auto_refine")))
                fail("R2560","Supply an exact rational leading coefficient or enable automatic Newton branches.",span);
            auto request=workflowRequest(model,operation);
            request["variables"]=ids;
            for(const auto& [key,option]:*options) {
                if(key=="at") {
                    const auto* location=std::get_if<std::string>(&option);
                    if(!location)fail("R2560","Series location must be zero or infinity.",span);
                    request[key]=*location;
                } else if(key=="leading") {
                    const auto data=workflowLiftValue(option,span);
                    if(data.type!=Type::Symbolic||data.complex||data.approximate||!data.conditions.empty())
                        fail("R2560","Series leading coefficient must be exact and real.",span);
                    request[key]=data.entries.front();
                } else if(key=="refinements") {
                    const auto data=workflowLiftValue(option,span);
                    if((data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix)||data.columns!=1||
                       data.entries.empty()||data.entries.size()>3||data.complex||data.approximate||!data.conditions.empty())
                        fail("R2560","Supply one to three exact real Newton refinement coefficients as a column.",span);
                    request[key]=data.entries;
                } else if(key=="generator") {
                    const auto generator=workflowLiftValue(option,span);
                    if(generator.complex||generator.approximate||!generator.conditions.empty())
                        fail("R2560","Use a fresh real symbolic field generator.",span);
                    request[key]=workflowBareSymbol(generator,span);
                    workflowMerge(model,generator);
                } else if(key=="terms"||key=="valuation"||key=="ramification"||key=="auto_refine"||
                          key=="branch"||key=="max_depth") {
                    const auto value=integer(option,span);
                    if(value<-64||value>64)fail("R2560","Series integer options must be within -64..64.",span);
                    request[key]=value;
                } else fail("R2560","Unknown ramified series option: "+key,span);
            }
            workflowMerge(model,variables);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="operator_transform") {
            if(args.size()!=4)
                fail("R2560","Use sympoly(\"operator_transform\",A,x,options(operation=...)).",span);
            model=lift(1);
            const auto coordinate=lift(2);
            if(model.type!=Type::SymbolicMatrix||model.columns!=1||model.complex||model.approximate||
               !model.conditions.empty()||coordinate.complex||coordinate.approximate||!coordinate.conditions.empty())
                fail("R2560","Use an unconditional exact polynomial coefficient column and a declared real variable.",span);
            const auto variable=workflowBareSymbol(coordinate,span);
            const auto supplied=evaluate(*args[3],depth+1);
            const auto* options=recordFields(supplied);
            const auto* mode=options&&options->contains("operation")?
                std::get_if<std::string>(&options->at("operation")):nullptr;
            if(!mode)
                fail("R2560","Select derivative, antiderivative, or polynomial_pullback.",span);
            const bool pullback=*mode=="polynomial_pullback";
            if((!pullback&&*mode!="derivative"&&*mode!="antiderivative")||
               options->size()!=(pullback?2u:1u)||pullback!=options->contains("map"))
                fail("R2560","Supply one transform and a map only for polynomial_pullback.",span);
            auto settings=SymbolicJson{{"variables",{variable}},{"transform",*mode}};
            if(pullback) {
                const auto data=workflowLiftValue(options->at("map"),span);
                if(data.type!=Type::Symbolic||data.complex||data.approximate||!data.conditions.empty()||data.entries.size()!=1)
                    fail("R2560","Use an unconditional exact scalar polynomial for the pullback map.",span);
                settings["map"]=data.entries.front();
                workflowMerge(model,data);
            }
            workflowMerge(model,coordinate);
            auto request=workflowRequest(model,operation);
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="operator_factor") {
            if(args.size()!=3&&args.size()!=4)
                fail("R2560","Use sympoly(\"operator_factor\",A,x[,options(right=B or search=method)]).",span);
            model=lift(1);
            const auto x=lift(2);
            const auto exact=[](const SymbolicData& data) {
                return (data.type==Type::Symbolic||data.type==Type::SymbolicMatrix)&&data.columns==1&&
                    !data.entries.empty()&&!data.complex&&!data.approximate;
            };
            if(!exact(model)||!exact(x)||x.type!=Type::Symbolic||!x.conditions.empty())
                fail("R2560","Use an exact coefficient column and one unconditional declared real coordinate.",span);
            auto settings=SymbolicJson::object();
            if(args.size()==4) {
                const auto supplied=evaluate(*args[3],depth+1);
                const auto* options=recordFields(supplied);
                if(!options||options->empty())fail("R2560","Supply named options for right division or factor search.",span);
                for(const auto& [key,option]:*options) {
                    if(key=="right"||key=="denominator"||key=="logarithmic_rate") {
                        const auto candidate=workflowLiftValue(option,span);
                        if(!exact(candidate)||(key!="right"&&candidate.type!=Type::Symbolic))
                            fail("R2560","Use exact right coefficients and scalar search parameters.",span);
                        settings[key]=key=="right"?SymbolicJson(candidate.entries):SymbolicJson(candidate.entries.front());
                        workflowMerge(model,candidate);
                    } else if(key=="degree") {
                        const auto degree=integer(option,span);
                        if(degree<0||degree>16)fail("R2560","The factor search degree must be in 0..16.",span);
                        settings[key]=degree;
                    } else if(key=="factor_order") {
                        const auto order=integer(option,span);
                        if(order<1||order>15)fail("R2560","The exterior factor order must lie in 1..15.",span);
                        settings[key]=order;
                    } else if(key=="max_degree"||key=="max_families") {
                        const auto limit=integer(option,span);
                        if((key=="max_degree"&&(limit<0||limit>64))||(key=="max_families"&&(limit<1||limit>4096)))
                            fail("R2560","Choose max_degree in 0..64 and max_families in 1..4096.",span);
                        settings[key]=limit;
                    } else if(key=="search"||key=="coefficient_field") {
                        const auto* name=std::get_if<std::string>(&option);
                        if(!name||(key=="search"?*name!="rational_solution"&&*name!="exterior_power"&&
                            *name!="fuchsian_rank_one"&&*name!="fuchsian_exterior"&&
                            *name!="fuchsian_algebraic_rank_one"&&*name!="fuchsian_algebraic_exterior":*name!="rational"))
                            fail("R2560","Choose rational_solution, exterior_power or a documented Fuchsian search, or the rational coefficient field.",span);
                        settings[key]=*name;
                    } else fail("R2560","Unknown operator factorization option: "+key,span);
                }
            }
            const bool searching=settings.contains("search"),supplied=settings.contains("right");
            const bool rational=settings.contains("coefficient_field")||searching;
            const auto method=settings.value("search",std::string{});
            const bool exterior=method=="exterior_power"||method=="fuchsian_exterior"||method=="fuchsian_algebraic_exterior";
            const bool fuchsian=method=="fuchsian_rank_one"||method=="fuchsian_exterior"||
                method=="fuchsian_algebraic_rank_one"||method=="fuchsian_algebraic_exterior";
            if((supplied&&searching)||(supplied&&settings.contains("degree"))||
               (settings.contains("denominator")&&!searching)||(rational&&!supplied&&!searching))
                fail("R2560","Choose either a supplied divisor or one factor search.",span);
            if(!exterior&&settings.contains("factor_order"))
                fail("R2560","Choose factor order with an exterior search.",span);
            if(!exterior&&!fuchsian&&settings.contains("logarithmic_rate"))
                fail("R2560","Choose a logarithmic rate with an exterior or Fuchsian search.",span);
            if(fuchsian&&(settings.contains("degree")||settings.contains("denominator")))
                fail("R2560","Fuchsian search derives its denominator and degree bounds. Use max_degree to cap computation.",span);
            if(!fuchsian&&(settings.contains("max_degree")||settings.contains("max_families")))
                fail("R2560","Choose max_degree and max_families with a Fuchsian search.",span);
            if(!rational&&(!model.conditions.empty()||settings.value("degree",0)>4))
                fail("R2560","Polynomial factorization requires unconditional coefficients and search degree 0..4.",span);
            workflowMerge(model,x);
            auto request=workflowRequest(model,operation);
            request["variables"]=workflowSymbols(x,span);
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(expression.text=="sympoly"&&symbolic::differentialOperatorOperation(operation)) {
            if(args.size()!=4)fail("R2560","Differential operators require a coefficient column, one real symbol and options.",span);
            model=lift(1);
            const auto coordinate=lift(2);
            const auto exact=[](const SymbolicData& data) {
                return (data.type==Type::Symbolic||data.type==Type::SymbolicMatrix)&&data.columns==1&&
                    !data.entries.empty()&&!data.complex&&!data.approximate;
            };
            if(!exact(model)||!exact(coordinate)||coordinate.type!=Type::Symbolic||!coordinate.conditions.empty())
                fail("R2560","Use an unconditional exact rational coefficient column and one declared real symbol.",span);
            const auto ids=workflowSymbols(coordinate,span);
            const bool closure=operation=="operator_closure";
            const bool twoOperators=operation!="operator_apply";
            const auto* keyword=twoOperators?"right":"argument";
            const auto supplied=evaluate(*args[3],depth+1);
            const auto* options=recordFields(supplied);
            if(!options||options->size()!=(closure?2u:1u)||!options->contains(keyword)||
               (closure&&!options->contains("operation")))
                fail("R2560",closure?"Supply options(right=B,operation=\"sum\" or \"product\").":
                    twoOperators?"Supply options(right=B) with the second operator column.":
                                 "Supply options(argument=f) with the exact polynomial to differentiate.",span);
            const auto* mode=closure?std::get_if<std::string>(&options->at("operation")):nullptr;
            const bool rational=mode&&*mode=="greatest_common_right_divisor";
            const auto operand=workflowLiftValue(options->at(keyword),span);
            if(!exact(operand)||(!rational&&(!model.conditions.empty()||!operand.conditions.empty()))||
               (!twoOperators&&operand.type!=Type::Symbolic))
                fail("R2560",twoOperators?"Supply an exact right coefficient column and use the rational mode for poles.":
                    "Supply one unconditional exact polynomial argument.",span);
            workflowMerge(model,coordinate);
            workflowMerge(model,operand);
            auto request=workflowRequest(model,operation);
            request["variables"]=ids;
            request[keyword]=twoOperators?SymbolicJson(operand.entries):SymbolicJson(operand.entries.front());
            if(closure) {
                if(!mode||(*mode!="sum"&&*mode!="product"&&*mode!="common_left_multiple"&&!rational))
                    fail("R2560","Choose sum, product, common_left_multiple, or greatest_common_right_divisor.",span);
                request["closure"]=*mode;
            }
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(expression.text=="sympoly") {
            model=lift(1);
            if(symbolic::modularIdealProjection(operation)&&((model.rows>1&&model.columns>1)||
               model.entries.empty()||args.size()!=4))
                fail("R2560","Use a scalar or vector of exact prime-field ideal generators and an ordered variable list.",span);
            if(operation=="principal_primary"&&(args.size()!=3||model.type!=Type::Symbolic||model.entries.size()!=1))
                fail("R2560","Supply one exact rational polynomial generator and one to four ordered coordinates.",span);
            if(operation=="ideal_syzygies"&&((model.rows>1&&model.columns>1)||args.size()!=3||!model.conditions.empty()))
                fail("R2560","Supply an unconditional vector of exact rational polynomials and their variables.",span);
            if(operation=="shape_position"&&((model.rows>1&&model.columns>1)||args.size()!=3))
                fail("R2560","Supply a scalar or vector of exact polynomial equations and an ordered coordinate vector.",span);
            if(operation=="regular_chains"&&((model.rows>1&&model.columns>1)||model.entries.empty()||
               args.size()!=3||!model.conditions.empty()))
                fail("R2560","Supply unconditional exact regular-chain generators and an ordered coordinate list.",span);
            if(operation=="ideal_decompose"&&
               ((model.rows>1&&model.columns>1)||model.entries.empty()||(args.size()!=3&&args.size()!=4)))
                fail("R2560","Supply a scalar or vector of exact ideal generators and the ordered coordinate list.",span);
            if(operation=="zero_dimensional_radical"&&
               ((model.rows>1&&model.columns>1)||(args.size()!=3&&args.size()!=4)))
                fail("R2560","Supply polynomial generators in a scalar or vector and an ordered coordinate list.",span);
            if(operation=="shape_primary_decomposition"&&((model.rows>1&&model.columns>1)||args.size()!=3))
                fail("R2560","Supply a scalar or vector of exact polynomial generators and an ordered coordinate vector.",span);
            const bool rootPartition=symbolic::parametricRootPartition(operation);
            const bool cubicPartition=operation=="cubic_root_partition";
            if(rootPartition&&(model.rows!=(cubicPartition?4u:3u)||model.columns!=1||model.type!=Type::SymbolicMatrix))
                fail("R2560",cubicPartition?"Cubic root partition requires the exact column [a;b;c;d].":
                                            "Quadratic root partition requires the exact column [a;b;c].",span);
            const bool rationalFunction=operation=="rational_field"||operation=="rational_matrix";
            if(rationalFunction&&model.type!=Type::Symbolic&&model.type!=Type::SymbolicMatrix)
                fail("R2560","A rational function field accepts an exact real scalar or matrix.",span);
            auto variables=lift(2);
            const auto coordinates=workflowSymbols(variables,span);
            workflowMerge(model,variables);
            if(operation=="classify_affine_linear_orbits"&&
               (args.size()!=3||model.columns!=1||variables.columns!=1||model.entries.size()!=coordinates.size()||
                model.complex||model.approximate||!model.conditions.empty()))
                fail("R2560","Supply unconditional exact real affine-linear field and state columns.",span);
            if(operation=="classify_radial_orbits"&&
               ((args.size()!=3&&args.size()!=4)||model.type!=Type::SymbolicMatrix||model.rows!=coordinates.size()||
                model.columns!=1||variables.type!=Type::SymbolicMatrix||variables.rows!=coordinates.size()||
                variables.columns!=1||coordinates.size()<3||coordinates.size()>8||model.complex||
                model.approximate||!model.conditions.empty()))
                fail("R2560","Supply unconditional exact real field and coordinate columns for three to eight states.",span);
            if(symbolic::planarMultiplierOperation(operation)&&
               (model.type!=Type::SymbolicMatrix||model.rows!=2||model.columns!=1||
                variables.type!=Type::SymbolicMatrix||variables.rows!=2||variables.columns!=1||
                !model.conditions.empty()))
                fail("R2560","Supply an unconditional exact planar polynomial field and two real coordinates as columns.",span);
            if(operation=="operator_adjoint"&&(args.size()!=3||model.type!=Type::SymbolicMatrix||
                model.columns!=1||variables.type!=Type::Symbolic||!model.conditions.empty()))
                fail("R2560","Use an unconditional exact rational coefficient column and one declared real variable.",span);
            if(operation=="operator_series_recurrence"&&(args.size()!=3||model.type!=Type::SymbolicMatrix||
                model.columns!=1||coordinates.size()!=2||!variables.conditions.empty()||!model.conditions.empty()))
                fail("R2560","Use an unconditional exact operator column and [x;n] with independent declared symbols.",span);
            if(operation=="reconstruct_recurrence"&&(args.size()!=4||model.type!=Type::SymbolicMatrix||
                (model.rows>1&&model.columns>1)||variables.type!=Type::Symbolic||!model.conditions.empty()))
                fail("R2560","Use an exact coefficient vector, a declared index, and recurrence options.",span);
            const bool delayWitness=operation=="certified_polynomial_delay_events";
            const bool historyEvents=delayWitness||operation=="certified_history_delay_events";
            const bool retardedBounds=operation=="certify_retarded_delay";
            const bool delayBounds=operation=="certify_neutral_delay"||retardedBounds;
            if((historyEvents||delayBounds)&&(args.size()!=4||model.columns!=1||
                model.rows!=coordinates.size()||model.rows<1||model.rows>(delayBounds?16u:3u)||!model.conditions.empty()))
                fail("R2560","Supply matching unconditional exact RHS components and present state symbols within the operation's state limit.",span);
            if((operation=="verify_rational_connection"||operation=="certify_affine_connection")&&
               (args.size()!=4||model.columns!=1||model.rows!=coordinates.size()||!model.conditions.empty()))
                fail("R2560","Use unconditional exact autonomous equations and matching state symbols.",span);
            if(operation=="curve_geometry"&&(args.size()!=3||model.type!=Type::SymbolicMatrix||
                model.rows!=3||model.columns!=1||variables.type!=Type::Symbolic||!variables.conditions.empty()))
                fail("R2560","Use a three-entry exact rational embedding and one declared parameter.",span);
            if(operation=="surface_geometry"&&(args.size()!=3||model.type!=Type::SymbolicMatrix||
                model.rows!=3||model.columns!=1||variables.type!=Type::SymbolicMatrix||
                variables.rows!=2||variables.columns!=1||!variables.conditions.empty()))
                fail("R2560","Use a three-entry exact rational embedding and a two-entry parameter column.",span);
            if(operation=="geodesic_field"&&(args.size()!=4||model.type!=Type::SymbolicMatrix||
               model.rows!=coordinates.size()||model.columns!=model.rows||model.rows>4))
                fail("R2560","Use an exact square metric with one to four matching coordinate symbols.",span);
            if(operation=="metric_geometry"&&((args.size()!=3&&args.size()!=4)||model.type!=Type::SymbolicMatrix||
               model.rows!=coordinates.size()||model.columns!=model.rows||model.rows>6))
                fail("R2560","Use an exact square metric with 1 to 6 matching ordered coordinates.",span);
            if(model.approximate||model.complex)
                return makeAdvancedReport(operation,advancedStatus("unsupported","Native polynomial certificates need exact rational coefficients."),model,shape,span);
            auto settings=SymbolicJson::object();
            if(args.size()==4) {
                const auto input=evaluate(*args[3],depth+1);
                const auto* fields=recordFields(input);
                if(!fields)fail("R2560","Expected polynomial options.",span);
                if(operation=="ideal_decompose") {
                    for(const auto& [key,entry]:*fields) {
                        if(key=="map_parameters") {
                            const auto parameters=workflowLiftValue(entry,span);
                            if((parameters.type!=Type::Symbolic&&parameters.type!=Type::SymbolicMatrix)||
                               parameters.rows>4||parameters.columns!=1||
                               parameters.complex||parameters.approximate||!parameters.conditions.empty())
                                fail("R2560","Supply map_parameters as a column of one to four fresh exact real symbols.",span);
                            settings[key]=workflowSymbols(parameters,span);
                            workflowMerge(model,parameters);
                            continue;
                        }
                        if(key=="parameter_maps") {
                            const auto maps=workflowLiftValue(entry,span);
                            if((maps.type!=Type::Symbolic&&maps.type!=Type::SymbolicMatrix)||maps.rows<1||
                               maps.rows>8||maps.columns!=coordinates.size()||maps.complex||maps.approximate||
                               !maps.conditions.empty())
                                fail("R2560","Supply one to eight exact polynomial maps with one column per ideal coordinate.",span);
                            auto images=SymbolicJson::array();
                            for(std::size_t row=0;row<maps.rows;++row) {
                                const auto first=maps.entries.begin()+row*maps.columns;
                                images.push_back(std::vector<std::string>(first,first+maps.columns));
                            }
                            settings[key]=std::move(images);
                            workflowMerge(model,maps);
                            continue;
                        }
                        if(key!="max_trials"&&key!="generic_first"&&key!="max_fibre_dimension"&&key!="max_projections")
                            fail("R2560","Unknown ideal decomposition option: "+key,span);
                        const auto value=integer(entry,span);
                        if(key=="max_trials"&&(value<1||value>64))
                            fail("R2560","The separating-form trial limit must be between 1 and 64.",span);
                        if(key=="generic_first"&&(value!=0&&value!=1))
                            fail("R2560","generic_first must be 0 or 1.",span);
                        if(key=="max_fibre_dimension"&&(value<1||value>32))
                            fail("R2560","The generic fibre dimension limit must be between 1 and 32.",span);
                        if(key=="max_projections"&&(value<1||value>16))
                            fail("R2560","The generic projection limit must be between 1 and 16.",span);
                        settings[key]=value;
                    }
                }
                if(operation=="zero_dimensional_radical") {
                    if(fields->size()!=1||!fields->contains("sign"))
                        fail("R2560","The finite radical option is sign=H for one exact real polynomial.",span);
                    const auto weight=workflowLiftValue(fields->at("sign"),span);
                    if(weight.type!=Type::Symbolic||weight.entries.size()!=1||weight.complex||
                        weight.approximate||!weight.conditions.empty())
                        fail("R2560","The sign probe must be one unconditional exact real polynomial.",span);
                    settings["sign"]=weight.entries.front();
                    workflowMerge(model,weight);
                }
                if(operation=="certify_affine_connection") {
                    if(!fields->contains("start")||!fields->contains("finish"))
                        fail("R2560","An affine connection needs exact start and finish coordinates.",span);
                    for(const auto& [key,value]:*fields) {
                        const auto data=workflowLiftValue(value,span);
                        if(data.complex||data.approximate||!data.conditions.empty())
                            fail("R2560","Affine connection settings require unconditional exact real values.",span);
                        if(key=="parameter")settings[key]=workflowBareSymbol(data,span);
                        else if(key=="start"||key=="finish") {
                            if(data.columns!=1||data.rows!=coordinates.size())
                                fail("R2560","Each endpoint must match the state column.",span);
                            settings[key]=data.entries;
                        } else fail("R2560","Unknown affine connection option: "+key,span);
                        workflowMerge(model,data);
                    }
                }
                if(operation=="verify_rational_connection") {
                    if(!fields->contains("parameter")||!fields->contains("path"))
                        fail("R2560","A connection certificate needs an independent parameter and a rational path.",span);
                    for(const auto& [key,value]:*fields) {
                        if(key!="parameter"&&key!="path"&&key!="rate")
                            fail("R2560","Unknown rational connection option: "+key,span);
                        const auto data=workflowLiftValue(value,span);
                        if(data.complex||data.approximate||data.entries.empty()||
                           (data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix))
                            fail("R2560","Rational connection settings must be exact real symbolic entries.",span);
                        if(key=="parameter")settings[key]=workflowBareSymbol(data,span);
                        else if(key=="path") {
                            if(data.columns!=1||data.rows!=coordinates.size())
                                fail("R2560","The connecting path must match the state column.",span);
                            settings[key]=data.entries;
                        } else {
                            if(data.entries.size()!=1||!data.conditions.empty())
                                fail("R2560","Use one unconditional positive rational time-map rate.",span);
                            settings[key]=data.entries.front();
                        }
                        workflowMerge(model,data);
                    }
                }
                if(operation=="metric_geometry") {
                    const auto group=[&](std::initializer_list<const char*> keys) {
                        const auto supplied=std::count_if(keys.begin(),keys.end(),[&](auto key){return fields->contains(key);});
                        if(supplied&&std::size_t(supplied)!=keys.size())
                            fail("R2560","Supply path and parameter together, or chart and target together.",span);
                    };
                    group({"path","parameter"});
                    group({"chart","target"});
                    if(fields->contains("inverse")&&!fields->contains("chart"))
                        fail("R2560","A proposed inverse requires a chart and its target coordinates.",span);
                    for(const auto& [key, entry]:*fields) {
                        if(key!="parameter"&&key!="target"&&key!="path"&&key!="chart"&&key!="inverse")
                            fail("R2560","Unknown exact metric option: "+key,span);
                        const auto data=workflowLiftValue(entry,span);
                        if(data.approximate||data.complex||data.columns!=1||
                           data.rows!=(key=="parameter"?std::size_t(1):coordinates.size()))
                            fail("R2560","Metric options need exact real columns matching the coordinate count.",span);
                        if(key=="parameter"||key=="target") {
                            const auto ids=workflowSymbols(data,span);
                            settings[key]=key=="parameter"?SymbolicJson(ids.front()):SymbolicJson(ids);
                        } else settings[key]=data.entries;
                        workflowMerge(model,data);
                    }
                }
                if(operation=="geodesic_field") {
                    if(fields->size()!=1||!fields->contains("velocities"))
                        fail("R2560","Specify only a matching independent velocity symbol column.",span);
                    const auto data=workflowLiftValue(fields->at("velocities"),span);
                    if(data.approximate||data.complex||!data.conditions.empty()||data.columns!=1||data.rows!=coordinates.size())
                        fail("R2560","The velocity symbols must match the exact real coordinate column.",span);
                    settings["velocities"]=workflowSymbols(data,span);
                    workflowMerge(model,data);
                }
                if(delayBounds) {
                    if(const auto flag=fields->find("analytic");flag!=fields->end()) {
                        const auto mode=integer(flag->second,span);
                        if(mode!=0&&mode!=1)fail("R2560","The analytic mode must be 0 or 1.",span);
                        settings["analytic"]=mode==1;
                    }
                    for(const auto* key:{"time","delayed","history","lag","history_lower","upper","step"})
                        if(!fields->contains(key))fail("R2560",std::string("Missing delay bound option: ")+key,span);
                    if(fields->contains("delayed_derivatives")==retardedBounds)
                        fail("R2560",retardedBounds?"Retarded delay bounds do not take delayed derivatives.":
                            "Supply the delayed_derivatives symbol column for neutral delay bounds.",span);
                    for(const auto& [key,value]:*fields) {
                        if(key=="analytic")continue;
                        if(key=="event_grazing") {
                            const auto mode=integer(value,span);
                            if(mode!=0&&mode!=1)fail("R2560","The neutral event_grazing mode must be 0 or 1.",span);
                            settings[key]=mode==1;
                            continue;
                        }
                        if(key=="event_jet_order") {
                            const auto order=integer(value,span);
                            if(order<0||order==1||order>6)fail("R2560","Use event_jet_order=0 or an order from 2 to 6.",span);
                            settings[key]=order;
                            continue;
                        }
                        if(key=="event_bisections") {
                            const auto depth=integer(value,span);
                            if(depth<0||depth>8)fail("R2560","Neutral event subdivision depth must be in 0..8.",span);
                            settings[key]=depth;
                            continue;
                        }
                        if(key=="bits"||key=="max_steps"||key=="max_halvings") {
                            const auto count=integer(value,span);
                            if((key=="bits"&&(count<16||count>80))||
                               (key=="max_steps"&&(count<1||count>256))||
                               (key=="max_halvings"&&(count<0||count>10)))
                                fail("R2560","Use 16 to 80 bits, 1 to 256 steps and up to ten halvings.",span);
                            settings[key]=count;
                            continue;
                        }
                        const bool historyMatrix=key=="history"||key=="history_denominator";
                        if(!historyMatrix&&key!="time"&&key!="delayed"&&key!="delayed_derivatives"&&
                           key!="lag"&&key!="history_lower"&&key!="upper"&&key!="step"&&
                           key!="rhs_denominator"&&key!="lag_denominator"&&key!="history_knots"&&key!="events"&&key!="event_contact_times"&&key!="event_invariants")
                            fail("R2560","Unknown neutral delay bound option: "+key,span);
                        const auto option=workflowLiftValue(value,span);
                        if((option.type!=Type::Symbolic&&option.type!=Type::SymbolicMatrix)||
                           option.approximate||option.complex||!option.conditions.empty()||
                           option.entries.empty()||(!historyMatrix&&option.columns!=1)||
                           (historyMatrix&&option.rows!=coordinates.size()))
                            fail("R2560","Use exact real columns, or a history matrix with one row per coordinate.",span);
                        if(key=="time")settings[key]=workflowBareSymbol(option,span);
                        else if(key=="delayed"||key=="delayed_derivatives")settings[key]=workflowSymbols(option,span);
                        else if(historyMatrix) {
                            settings[key]=option.entries;
                            settings[key+"_columns"]=option.columns;
                        }
                        else if(key=="lag"||key=="rhs_denominator"||key=="lag_denominator"||key=="history_knots"||key=="events"||key=="event_contact_times"||key=="event_invariants")
                            settings[key]=option.entries;
                        else {
                            if(option.entries.size()!=1)fail("R2560","Use exact scalar times and intervals.",span);
                            settings[key]=option.entries.front();
                        }
                        workflowMerge(model,option);
                    }
                }
                if(historyEvents) {
                    for(const auto* key:{"time","delayed","history","lag","history_lower","upper","sources"})
                        if(!fields->contains(key))fail("R2560",std::string("Missing history event option: ")+key,span);
                    if(delayWitness&&!fields->contains("continuation"))
                        fail("R2560","Supply a polynomial continuation after time zero to verify.",span);
                    for(const auto& [key,value]:*fields) {
                        if(key=="bits"||(!delayWitness&&(key=="pieces"||key=="max_depth"||key=="max_steps"||key=="propagate"))) {
                            settings[key]=integer(value,span);
                            continue;
                        }
                        if(key!="time"&&key!="delayed"&&key!="history"&&key!="lag"&&
                           key!="history_lower"&&key!="upper"&&key!="sources"&&
                           !(delayWitness&&(key=="continuation"||key=="delayed_derivatives")))
                            fail("R2560","Unknown history delay event option: "+key,span);
                        const auto data=workflowLiftValue(value,span);
                        if(data.complex||data.approximate||!data.conditions.empty()||data.entries.empty()||
                           (data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix))
                            fail("R2560","History delay events require unconditional exact real settings.",span);
                        if(key=="time")settings[key]=workflowBareSymbol(data,span);
                        else if(key=="delayed"||key=="delayed_derivatives")settings[key]=workflowSymbols(data,span);
                        else if(key=="history"||key=="sources"||key=="continuation"||(key=="lag"&&data.entries.size()>1)) {
                            if(data.rows>1&&data.columns>1)fail("R2560","Use vectors for lags, history, continuation and source times.",span);
                            settings[key]=data.entries;
                        } else {
                            if(data.entries.size()!=1)fail("R2560","Use scalar lag and time settings.",span);
                            settings[key]=data.entries.front();
                        }
                        workflowMerge(model,data);
                    }
                }
                if(operation=="reconstruct_recurrence") {
                    for(const auto& [key,entry]:*fields) {
                        if(key!="max_order"&&key!="max_degree"&&key!="holdout")
                            fail("R2560","Unknown recurrence reconstruction option: "+key,span);
                        settings[key]=integer(entry,span);
                    }
                }
                if(operation=="ode_taylor") {
                    if(!fields->contains("initial"))fail("R2560","Taylor ODE analysis needs exact initial state values.",span);
                    for(const auto& [key,entry]:*fields) {
                        if(key=="non_autonomous"||key=="degree") {settings[key]=integer(entry,span);continue;}
                        if(key!="initial"&&key!="t0"&&key!="constraints")
                            fail("R2560","Unknown Taylor ODE option: "+key,span);
                        if(key=="t0") {
                            if(const auto* time=std::get_if<std::string>(&entry)) {settings[key]=*time;continue;}
                        }
                        const auto data=workflowLiftValue(entry,span);
                        if((data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix)||
                           data.complex||data.approximate||!data.conditions.empty()||
                           (key=="t0"&&data.entries.size()!=1)||
                           (key!="t0"&&data.columns!=1))
                            fail("R2560","Use exact real data for the initial state column, scalar time and polynomial constraints.",span);
                        if(key=="t0")settings[key]=data.entries.front();
                        else settings[key]=data.entries;
                        if(key=="constraints")workflowMerge(model,data);
                    }
                }
                if(operation=="verify_regional_lyapunov"||operation=="search_diagonal_lyapunov") {
                    if(model.columns!=1||variables.columns!=1||model.entries.size()!=coordinates.size())
                        fail("R2560","Use matching exact real columns for the Lyapunov field and its coordinates.",span);
                    const bool search=operation=="search_diagonal_lyapunov";
                    for(const auto& [key,entry]:*fields) {
                        const bool closedScalar=key=="level"||key=="positive_margin"||key=="decrease_margin";
                        const bool column=key=="equilibrium"||key=="lower"||key=="upper";
                        const bool squares=!search&&(key=="positive_squares"||key=="decrease_squares");
                        const bool weights=search&&key=="weights";
                        const bool candidate=!search&&key=="candidate";
                        if(!closedScalar&&!column&&!squares&&!weights&&!candidate)
                            fail("R2560","Unsupported regional Lyapunov option: "+key,span);
                        if(closedScalar) {
                            if(const auto* value=std::get_if<std::string>(&entry)) {
                                settings[key]=*value;
                                continue;
                            }
                        }
                        const auto data=workflowLiftValue(entry,span);
                        if((data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix)||
                           data.complex||data.approximate||!data.conditions.empty())
                            fail("R2560","Regional Lyapunov witness settings require exact real polynomial or rational data.",span);
                        if(weights) {
                            if(data.columns!=coordinates.size()||data.rows==0||data.rows>32)
                                fail("R2560","Supply 1 to 32 weight rows with one exact rational entry per coordinate.",span);
                            auto rows=SymbolicJson::array();
                            for(std::size_t rowIndex=0;rowIndex<data.rows;++rowIndex) {
                                auto row=SymbolicJson::array();
                                for(std::size_t axis=0;axis<data.columns;++axis)
                                    row.push_back(data.entries.at(rowIndex*data.columns+axis));
                                rows.push_back(std::move(row));
                            }
                            settings[key]=std::move(rows);
                        } else if(squares) {
                            if(data.columns!=3||data.rows>24)
                                fail("R2560","Supply witness rows as [positive weight, box-coordinate index, polynomial].",span);
                            auto rows=SymbolicJson::array();
                            for(std::size_t i=0;i<data.rows;++i)
                                rows.push_back(SymbolicJson::array({data.entries.at(3*i),data.entries.at(3*i+1),
                                                                   data.entries.at(3*i+2)}));
                            settings[key]=std::move(rows);
                        } else if(column) {
                            if(data.columns!=1||data.entries.size()!=coordinates.size())
                                fail("R2560","Provide one box or equilibrium entry per coordinate.",span);
                            settings[key]=data.entries;
                        } else {
                            if(data.entries.size()!=1)
                                fail("R2560","Supply a scalar Lyapunov candidate, level or margin.",span);
                            settings[key]=data.entries.front();
                        }
                        workflowMerge(model,data);
                    }
                }
                if(operation=="nondimensional_ode") {
                    for(const auto& [key,entry]:*fields) {
                        const bool boundarySymbols=key=="boundary_left"||key=="boundary_right"||key=="boundary_clock";
                        const bool boundaryData=key=="boundary_residuals"||key=="boundary_times";
                        if(key!="state_scales"&&key!="time_scale"&&key!="initial_state"&&key!="observations"&&
                           !boundarySymbols&&!boundaryData)
                            fail("R2560","Unsupported nondimensionalization option: "+key,span);
                        if(key=="time_scale") {
                            if(const auto* source=std::get_if<std::string>(&entry)) {
                                settings[key]=SymbolicJson::array({*source});
                                continue;
                            }
                        }
                        const auto option=workflowLiftValue(entry,span);
                        if((option.type!=Type::Symbolic&&option.type!=Type::SymbolicMatrix)||
                           option.complex||option.approximate||option.columns!=1)
                            fail("R2560","Nondimensionalization options require exact real columns.",span);
                        if((boundarySymbols||boundaryData)&&!option.conditions.empty())
                            fail("R2560","Boundary scaling requires unconditional exact values and symbols.",span);
                        settings[key]=boundarySymbols?SymbolicJson(workflowSymbols(option,span)):SymbolicJson(option.entries);
                        workflowMerge(model,option);
                    }
                }
                if(symbolic::modularIdealProjection(operation)) {
                    const bool saturation=operation=="modular_saturate";
                    const auto required=saturation?"factor":"eliminate";
                    if(!fields->contains("prime")||!fields->contains(required))
                        fail("R2560","Prime-field elimination needs prime and eliminate; saturation needs prime and factor.",span);
                    for(const auto& [key,entry]:*fields) {
                        if(key=="prime"||key=="eliminate") {
                            if(key!=required&&key!="prime")fail("R2560","Unsupported prime-field option: "+key,span);
                            settings[key]=integer(entry,span);
                        } else if(key=="order") {
                            const auto* order=std::get_if<std::string>(&entry);
                            if(!order||*order!="lex")fail("R2560","Prime-field projection uses lexicographic order.",span);
                            settings[key]=*order;
                        } else if(key=="factor"&&saturation) {
                            const auto factor=workflowLiftValue(entry,span);
                            if(factor.type!=Type::Symbolic||factor.entries.size()!=1||factor.complex||factor.approximate||
                               !factor.conditions.empty())
                                fail("R2560","Use one unconditional exact saturation factor.",span);
                            settings[key]=factor.entries.front();
                            workflowMerge(model,factor);
                        } else fail("R2560","Unsupported prime-field projection option: "+key,span);
                    }
                }
                if(operation=="modular_groebner"||operation=="modular_normal_form"||operation=="modular_primary_decompose") {
                    const bool normalForm=operation=="modular_normal_form";
                    if(!fields->contains("prime")||!std::holds_alternative<I>(fields->at("prime"))||
                       (normalForm&&!fields->contains("rhs")))
                        fail("R2560","Prime-field ideals require integer prime and normal forms require rhs generators.",span);
                    for(const auto& [key,value]:*fields) {
                        (void)value;
                        if(key!="prime"&&key!="order"&&!(normalForm&&key=="rhs"))
                            fail("R2560","Unsupported prime-field ideal option: "+key,span);
                    }
                }
                if(operation=="classify_radial_orbits") {
                    if(fields->size()!=2||!fields->contains("chart")||!fields->contains("inverse"))
                        fail("R2560","Supply chart and inverse together as exact state columns.",span);
                    for(const auto& [key,entry]:*fields) {
                        const auto column=workflowLiftValue(entry,span);
                        if(column.type!=Type::SymbolicMatrix||column.rows!=coordinates.size()||column.columns!=1||
                           column.approximate||column.complex||!column.conditions.empty())
                            fail("R2560","Use unconditional exact real polynomial chart and inverse columns.",span);
                        settings[key]=column.entries;
                        workflowMerge(model,column);
                    }
                }
                if(operation=="certify_periodic_curve") {
                    const auto n=coordinates.size();
                    if(!fields->contains("graph")||n<3||n>6||model.type!=Type::SymbolicMatrix||
                       model.rows!=n||model.columns!=1||variables.columns!=1||variables.rows!=n)
                        fail("R2560","Use matching 3 to 6 component field and state columns, and graph=G.",span);
                    for(const auto& [key,entry]:*fields) {
                        if(key=="bits"||key=="max_cells"||key=="max_depth"||key=="prove_stability") {
                            settings[key]=integer(entry,span);
                            continue;
                        }
                        if(const auto* source=std::get_if<std::string>(&entry)) {
                            if(key=="time_direction"||key=="radius") {settings[key]=*source;continue;}
                        }
                        if(key!="graph"&&key!="center"&&key!="radius")
                            fail("R2560","Unknown or invalid periodic curve option: "+key,span);
                        const auto data=workflowLiftValue(entry,span);
                        if((data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix)||data.approximate||
                           data.complex||!data.conditions.empty()||data.columns!=1||
                           data.entries.size()!=(key=="center"?2:key=="graph"?n-2:1))
                            fail("R2560","Use exact unguarded polynomial graph entries and rational circle geometry.",span);
                        if(key=="radius")settings[key]=data.entries.front();
                        else settings[key]=data.entries;
                        if(key=="graph")workflowMerge(model,data);
                    }
                }
                if(operation=="scan_spatial_orbits") {
                    const auto dimension=coordinates.size();
                    const bool automatic=fields->contains("seed")||fields->contains("horizon")||fields->contains("pilot_steps");
                    const bool explicitBounds=fields->contains("lower")||fields->contains("upper")||fields->contains("period");
                    const bool complete=automatic?fields->contains("seed")&&fields->contains("horizon")&&!explicitBounds:
                        fields->contains("lower")&&fields->contains("upper")&&fields->contains("period");
                    if(dimension<2||dimension>6||model.type!=Type::SymbolicMatrix||model.rows!=dimension||
                       model.columns!=1||variables.rows!=dimension||variables.columns!=1||!complete)
                        fail("R2560","Use matching field and state columns of length 2 to 6 with exact seed and horizon or explicit region and period bounds.",span);
                    auto lyapunov=SymbolicJson::object();
                    for(const auto& [key,entry]:*fields) {
                        if(key=="lyapunov_sign"||key=="lyapunov_rounds") {
                            lyapunov[key=="lyapunov_sign"?"sign":"max_rounds"]=integer(entry,span);
                            continue;
                        }
                        if(key=="lyapunov"||key=="lyapunov_squares") {
                            const auto data=workflowLiftValue(entry,span);
                            if((data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix)||
                               data.approximate||data.complex||!data.conditions.empty())
                                fail("R2560","Use exact unguarded data in the regional Lyapunov check.",span);
                            if(key=="lyapunov") {
                                if(data.entries.size()!=1)fail("R2560","Supply one scalar Lyapunov observable.",span);
                                lyapunov["observable"]=data.entries.front();
                            } else {
                                if(data.columns!=3||data.rows>24)
                                    fail("R2560","Use Lyapunov square rows [weight, box-coordinate index, polynomial].",span);
                                auto rows=SymbolicJson::array();
                                for(std::size_t i=0;i<data.rows;++i)
                                    rows.push_back(SymbolicJson::array({data.entries.at(3*i),data.entries.at(3*i+1),
                                                                       data.entries.at(3*i+2)}));
                                lyapunov["squares"]=std::move(rows);
                            }
                            workflowMerge(model,data);
                            continue;
                        }
                        if(key=="bits"||key=="segments"||key=="pieces"||key=="order"||key=="max_steps"||
                           key=="least_period_pieces"||key=="region_depth"||key=="initial_depth"||
                           key=="trace_pieces"||key=="section_boxes"||key=="section_depth"||
                           key=="probe_budget"||key=="probe_rk_pieces"||key=="pilot_steps"||key=="return_linearization") {
                            settings[key]=integer(entry,span);
                            continue;
                        }
                        if(key=="probe_radius"||key=="horizon") {
                            if(const auto* source=std::get_if<std::string>(&entry))settings[key]=*source;
                            else {
                                const auto radius=workflowLiftValue(entry,span);
                                if(radius.type!=Type::Symbolic||radius.approximate||radius.complex||!radius.conditions.empty())
                                    fail("R2560","Use an unconditional exact rational probe radius or pilot horizon.",span);
                                settings[key]=radius.entries.front();
                            }
                            continue;
                        }
                        if(key!="lower"&&key!="upper"&&key!="period"&&key!="seed")
                            fail("R2560","Unknown regional orbit setting: "+key,span);
                        const auto data=workflowLiftValue(entry,span);
                        if(data.type!=Type::SymbolicMatrix||data.complex||data.approximate||!data.conditions.empty()||
                           data.columns!=1||data.rows!=(key=="period"?2u:dimension))
                            fail("R2560","Use unconditional exact rational columns for region and period bounds.",span);
                        settings[key]=data.entries;
                    }
                    if(!lyapunov.empty()) {
                        if(!lyapunov.contains("observable"))
                            fail("R2560","Supply lyapunov=V when using its witness or search settings.",span);
                        settings["lyapunov"]=std::move(lyapunov);
                    }
                }
                if(operation=="discover_spatial_orbit"||operation=="search_spatial_orbits") {
                    const bool global=operation=="search_spatial_orbits";
                    const auto dimension=coordinates.size();
                    if(dimension<2||dimension>6||model.type!=Type::SymbolicMatrix||model.rows!=dimension||
                       model.columns!=1||variables.rows!=dimension||variables.columns!=1||
                       !fields->contains("section")||!fields->contains("lower")||!fields->contains("upper"))
                        fail("R2560","Use matching field and state columns of length 2 to 6, a section normal, and lower/upper seed columns.",span);
                    for(const auto& [key,entry]:*fields) {
                        if(key=="bits"||key=="segments"||key=="pieces"||key=="order"||key=="max_steps"||
                           key=="least_period"||key=="least_period_pieces"||key=="return_linearization"||
                           (global&&(key=="max_boxes"||key=="max_depth"))) {
                            settings[key]=integer(entry,span);
                            continue;
                        }
                        const bool scalar=key=="offset"||key=="node_radius";
                        const bool matrix=key=="nodes";
                        if(!scalar&&!matrix&&key!="section"&&key!="lower"&&key!="upper")
                            fail("R2560","Unknown spatial orbit discovery option: "+key,span);
                        if(scalar) {
                            if(const auto* text=std::get_if<std::string>(&entry)) {
                                settings[key]=*text;
                                continue;
                            }
                        }
                        const auto data=workflowLiftValue(entry,span);
                        if(data.type!=(scalar?Type::Symbolic:Type::SymbolicMatrix)||
                           data.approximate||data.complex||!data.conditions.empty()||
                           (scalar&&data.entries.size()!=1)||
                           (matrix&&data.columns!=dimension)||
                           (!scalar&&!matrix&&(data.columns!=1||data.rows!=dimension)))
                            fail("R2560","Use exact rational spatial section and shooting seed entries with the documented dimensions.",span);
                        if(scalar)settings[key]=data.entries.front();
                        else settings[key]=data.entries;
                    }
                }
                if(operation=="discover_periodic_orbit") {
                    if(!fields->contains("inner_radius")||!fields->contains("outer_radius")||
                       model.type!=Type::SymbolicMatrix||model.rows!=2||model.columns!=1||
                       variables.rows!=2||variables.columns!=1)
                        fail("R2560","Use two matching field and coordinate columns and exact section radius bounds.",span);
                    for(const auto& [key,entry]:*fields) {
                        if(key=="bits"||key=="pieces"||key=="max_steps"||key=="refine_rounds") {
                            settings[key]=integer(entry,span);
                            continue;
                        }
                        if(const auto* source=std::get_if<std::string>(&entry)) {
                            if(key=="direction"||key=="inner_radius"||key=="outer_radius") {
                                settings[key]=*source;
                                continue;
                            }
                        }
                        if(key!="inner_radius"&&key!="outer_radius"&&key!="center")
                            fail("R2560","Unknown or invalid periodic discovery option: "+key,span);
                        const auto data=workflowLiftValue(entry,span);
                        const bool center=key=="center";
                        if(data.type!=(center?Type::SymbolicMatrix:Type::Symbolic)||data.approximate||
                           data.complex||!data.conditions.empty()||data.columns!=1||
                           data.entries.size()!=(center?2u:1u))
                            fail("R2560","Use unguarded exact rational radii and a two-entry exact center column.",span);
                        if(center)settings[key]=data.entries;
                        else settings[key]=data.entries.front();
                    }
                }
                if(operation=="certify_periodic_orbit") {
                    if(!fields->contains("inner_radius")||!fields->contains("outer_radius")||
                       model.type!=Type::SymbolicMatrix||model.rows!=2||model.columns!=1||
                       variables.rows!=2||variables.columns!=1)
                        fail("R2560","Use exact two-component field and coordinate columns with inner and outer radii.",span);
                    for(const auto& [key,entry]:*fields) {
                        if(key=="bits"||key=="max_cells"||key=="max_depth"||key=="prove_uniqueness") {
                            settings[key]=integer(entry,span);
                            continue;
                        }
                        if(const auto* source=std::get_if<std::string>(&entry)) {
                            if(key=="direction"||key=="time_direction"||key=="inner_radius"||key=="outer_radius") {
                                settings[key]=*source;
                                continue;
                            }
                        }
                        if(key!="inner_radius"&&key!="outer_radius"&&key!="center")
                            fail("R2560","Unknown or invalid periodic-orbit option: "+key,span);
                        const auto data=workflowLiftValue(entry,span);
                        const bool center=key=="center";
                        if(data.type!=(center?Type::SymbolicMatrix:Type::Symbolic)||data.approximate||
                           data.complex||!data.conditions.empty()||data.columns!=1||
                           data.entries.size()!=(center?2u:1u))
                            fail("R2560","Use unguarded exact rational radii and a two-entry exact center column.",span);
                        if(center)settings[key]=data.entries;
                        else settings[key]=data.entries.front();
                    }
                }
                if(operation=="exclude_periodic_lyapunov") {
                    if(!fields->contains("observable")||model.columns!=1||variables.columns!=1||
                       model.entries.size()!=coordinates.size()||!model.conditions.empty()||
                       fields->contains("lower")!=fields->contains("upper"))
                        fail("R2560","Supply matching exact field and state columns, a scalar observable, and both box bounds if used.",span);
                    for(const auto& [key,entry]:*fields) {
                        if(key=="sign"||key=="max_rounds") {
                            settings[key]=integer(entry,span);
                            continue;
                        }
                        if(key!="observable"&&key!="lower"&&key!="upper"&&key!="squares")
                            fail("R2560","Unsupported periodic Lyapunov option: "+key,span);
                        const auto data=workflowLiftValue(entry,span);
                        if((data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix)||
                           data.complex||data.approximate||!data.conditions.empty())
                            fail("R2560","Use exact real polynomial or rational witness data without domain guards.",span);
                        if(key=="squares") {
                            if(data.columns!=3||data.rows>24)
                                fail("R2560","Supply witness rows as [positive weight, box-coordinate index, polynomial].",span);
                            auto rows=SymbolicJson::array();
                            for(std::size_t i=0;i<data.rows;++i)
                                rows.push_back(SymbolicJson::array({data.entries.at(3*i),data.entries.at(3*i+1),
                                                                   data.entries.at(3*i+2)}));
                            settings[key]=std::move(rows);
                        } else if(key=="observable") {
                            if(data.entries.size()!=1)
                                fail("R2560","The observable must have one scalar entry.",span);
                            settings[key]=data.entries.front();
                        } else {
                            if(data.columns!=1||data.entries.size()!=coordinates.size())
                                fail("R2560","Supply one box bound per state coordinate.",span);
                            settings[key]=data.entries;
                        }
                        workflowMerge(model,data);
                    }
                }
                if(operation=="exclude_periodic_orbits") {
                    std::string method="drift";
                    if(const auto option=fields->find("method");option!=fields->end()) {
                        const auto* text=std::get_if<std::string>(&option->second);
                        if(!text||(*text!="drift"&&*text!="bendixson"))
                            fail("R2560","Orbit exclusion methods are drift or planar bendixson.",span);
                        method=*text;
                    }
                    if(!fields->contains("lower")||!fields->contains("upper")||
                       (method=="drift"&&!fields->contains("weight"))||
                       model.columns!=1||model.rows!=coordinates.size()||!model.conditions.empty())
                        fail("R2560","Orbit exclusion requires an exact autonomous field, box bounds and drift weights where applicable.",span);
                    settings["method"]=method;
                    for(const auto& [key,entry]:*fields) {
                        if(key=="method")continue;
                        if(key=="bits"||key=="max_depth"||key=="max_boxes") {
                            settings[key]=integer(entry,span);
                            continue;
                        }
                        if(key!="lower"&&key!="upper"&&!(method=="drift"&&key=="weight")&&
                           !(method=="bendixson"&&key=="multiplier"))
                            fail("R2560","Unsupported orbit exclusion option: "+key,span);
                        const auto data=workflowLiftValue(entry,span);
                        if(data.approximate||data.complex||!data.conditions.empty()||data.columns!=1||
                           (data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix)||
                           data.entries.size()!=(key=="multiplier"?std::size_t{1}:coordinates.size()))
                            fail("R2560","Use matching exact real columns or a scalar Dulac multiplier.",span);
                        if(key=="multiplier") {
                            settings[key]=data.entries.front();
                            workflowMerge(model,data);
                        } else settings[key]=data.entries;
                    }
                }
                if(operation=="certify_trapping_region") {
                    if(!fields->contains("lower")||!fields->contains("upper")||
                       (model.type!=Type::Symbolic&&model.type!=Type::SymbolicMatrix)||model.columns!=1||
                       variables.columns!=1||model.entries.size()!=coordinates.size())
                        fail("R2560","Trapping-region certification needs matching exact rational field and state columns, and lower and upper bound columns.",span);
                    for(const auto& [key,entry]:*fields) {
                        if(key=="bits"||key=="max_cells"||key=="max_depth") {
                            settings[key]=integer(entry,span);
                            continue;
                        }
                        if(key!="lower"&&key!="upper")
                            fail("R2560","Unsupported trapping-region option: "+key,span);
                        const auto data=workflowLiftValue(entry,span);
                        if((data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix)||
                           data.complex||data.approximate||!data.conditions.empty()||
                           data.columns!=1||data.entries.size()!=coordinates.size())
                            fail("R2560","Trapping-region bounds need matching closed exact rational columns.",span);
                        settings[key]=data.entries;
                    }
                }
                if(operation=="certify_nonlinear_flow") {
                    if(!fields->contains("initial")||!fields->contains("time"))
                        fail("R2560","Validated nonlinear flow needs exact initial and time settings.",span);
                    for(const auto& [key,entry]:*fields) {
                        if(key=="bits"||key=="pieces"||key=="max_steps"||key=="max_halvings"||key=="non_autonomous"||key=="variational") {
                            settings[key]=integer(entry,span);
                            continue;
                        }
                        if(key!="initial"&&key!="time"&&key!="t0")
                            fail("R2560","Unsupported nonlinear flow option: "+key,span);
                        if(key!="initial") {
                            if(const auto* exact=std::get_if<std::string>(&entry)) {
                                settings[key]=*exact;
                                continue;
                            }
                        }
                        const auto data=workflowLiftValue(entry,span);
                        if((data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix)||
                           data.complex||data.approximate||!data.conditions.empty())
                            fail("R2560","Validated nonlinear flow settings require closed exact rational data.",span);
                        if(key=="initial") {
                            if(data.rows!=model.entries.size()||data.columns<1||data.columns>2)
                                fail("R2560","Supply exact initial states as a column or two bounds per row.",span);
                            settings[key]=data.entries;
                            settings["initial_columns"]=data.columns;
                        } else {
                            if(data.entries.size()!=1)
                                fail("R2560","Flow time and t0 require an exact rational scalar.",span);
                            settings[key]=data.entries.front();
                        }
                    }
                }
                if(operation=="certify_integral") {
                    if(!fields->contains("lower")||!fields->contains("upper"))
                        fail("R2560","Quadrature requires exact lower and upper bounds.",span);
                    for(const auto& [key,entry]:*fields) {
                        if(key=="lower"||key=="upper"||key=="tolerance") {
                            if(std::holds_alternative<std::string>(entry))continue;
                            const auto endpoint=workflowLiftValue(entry,span);
                            if(endpoint.type!=Type::Symbolic||endpoint.approximate||endpoint.complex||
                               endpoint.entries.size()!=1||!endpoint.conditions.empty())
                                fail("R2560","Quadrature bounds and tolerance require exact rational scalars.",span);
                        } else if((key!="bits"&&key!="panels")||!std::holds_alternative<I>(entry))
                            fail("R2560","Quadrature supports integer bits and panels options.",span);
                    }
                }
                if(operation=="certify_root") {
                    if(!fields->contains("lower")||!fields->contains("upper"))
                        fail("R2560","Scalar root certification needs exact lower and upper bounds.",span);
                    for(const auto& item:*fields) {
                        const auto& key=item.first;
                        if(key!="lower"&&key!="upper"&&key!="bits"&&key!="bisections")
                            fail("R2560","Unsupported scalar root certification option: "+key,span);
                    }
                }
                if(rootPartition) {
                    if(fields->size()!=1||!fields->contains("rhs"))
                        fail("R2560","Root partition accepts the optional exact parameter point in rhs.",span);
                    const auto point=workflowLiftValue(fields->at("rhs"),span);
                    const bool shape=coordinates.size()==1?point.type==Type::Symbolic:
                        point.type==Type::SymbolicMatrix&&point.columns==1&&point.rows==coordinates.size();
                    if(!shape||point.complex||point.approximate||
                       point.entries.size()!=coordinates.size()||!point.conditions.empty())
                        fail("R2560","Use a closed exact rational scalar or a column matching the ordered parameters.",span);
                    settings["rhs"]=point.entries;
                }
                if(rationalFunction) {
                    for(const auto& [key,setting]:*fields) {
                        (void)setting;
                        if(key!="order"&&(operation!="rational_matrix"||key!="rhs"))
                            fail("R2560","Unsupported rational function field option: "+key,span);
                    }
                }
                if(operation=="rational_matrix"&&fields->contains("rhs")) {
                    const auto rhs=workflowLiftValue(fields->at("rhs"),span);
                    if((rhs.type!=Type::Symbolic&&rhs.type!=Type::SymbolicMatrix)||
                       rhs.rows!=model.rows||rhs.columns!=1||rhs.complex||rhs.approximate)
                        fail("R2560","The rational matrix right-hand side must be an exact real column of matching height.",span);
                }
                if(symbolic::planarMultiplierOperation(operation)) {
                    for(const auto& [key,entry]:*fields) {
                        const auto* degree=std::get_if<I>(&entry);
                        if(key!="degree"||!degree||*degree<0||*degree>6)
                            fail("R2560","The multiplier search accepts integer degree from zero through six.",span);
                    }
                }
                if(!rootPartition&&operation!="nondimensional_ode"&&operation!="ode_taylor"&&
                   operation!="reconstruct_recurrence"&&operation!="verify_rational_connection"&&
                   operation!="certify_affine_connection"&&operation!="metric_geometry"&&operation!="geodesic_field"&&!historyEvents&&!delayBounds&&
                   operation!="scan_spatial_orbits"&&operation!="search_spatial_orbits"&&
                   operation!="discover_spatial_orbit"&&operation!="discover_periodic_orbit"&&
                   operation!="certify_periodic_curve"&&operation!="certify_periodic_orbit"&&
                   operation!="classify_radial_orbits"&&operation!="certify_nonlinear_flow"&&
                   operation!="certify_trapping_region"&&operation!="exclude_periodic_orbits"&&operation!="verify_regional_lyapunov"&&
                   operation!="exclude_periodic_lyapunov"&&
                   operation!="search_diagonal_lyapunov"&&
                   operation!="zero_dimensional_radical"&&operation!="ideal_decompose"&&
                   !symbolic::modularIdealProjection(operation))
                    settings=advancedOptions(*fields,span,true,&model);
            }
            const std::map<std::string,std::string> names{{"info","polynomial_info"},{"divide","polynomial_divide"},
                {"gcd","polynomial_gcd"},{"lcm","polynomial_lcm"},{"squarefree","polynomial_squarefree"},
                {"factor","polynomial_factor"},
                {"normalize","rational_normalize"},{"reduce","ideal_reduce"},{"saturate","ideal_saturate"},
                {"resultant","polynomial_resultant"},{"discriminant","polynomial_discriminant"},{"isolate_real","polynomial_isolate_real"}};
            if(operation=="rational_system_cases") {
                if(model.type!=Type::Symbolic&&model.type!=Type::SymbolicMatrix)
                    fail("R2560","Rational system cases require an exact real scalar or matrix.",span);
                for(const auto& [key,setting]:settings.items()) {
                    (void)setting;
                    if(key!="rows"&&key!="columns"&&key!="rhs"&&key!="augmented"&&key!="order")
                        fail("R2560","Unsupported rational system case option: "+key,span);
                }
                if(auto rhs=settings.find("rhs");rhs!=settings.end()) {
                    if(rhs->is_string())*rhs=SymbolicJson::array({*rhs});
                    else if(rhs->is_number_integer())*rhs=SymbolicJson::array({rhs->dump()});
                    else if(!rhs->is_array())
                        fail("R2560","Rational system specialization requires exact rational coordinates.",span);
                }
                const auto dimension=[&](const char* name) {
                    const auto found=settings.find(name);
                    if(found==settings.end())return I(0);
                    if(!found->is_number_integer())fail("R2560","Rational system dimensions must be integers.",span);
                    return found->get<I>();
                };
                const auto rows=dimension("rows");
                const auto columns=dimension("columns");
                const auto augmented=dimension("augmented");
                if(rows<1||rows>4||columns<1||columns>4||(augmented!=0&&augmented!=1)||
                   std::size_t(rows)!=model.rows||std::size_t(columns+augmented)!=model.columns)
                    fail("R2560","Supply rows and columns in 1..4 matching the rational matrix, including the RHS column when augmented=1.",span);
            }
            const auto found=names.find(operation);
            auto request=workflowRequest(model,found!=names.end()?found->second:operation);
            request["variables"]=coordinates;
            if(rationalFunction||operation=="metric_geometry"||operation=="geodesic_field"||operation=="surface_geometry") {
                request["rows"]=model.rows;
                request["columns"]=model.columns;
            }
            for(const auto& [key,value]:settings.items()) {
                if(key=="action"||key=="entries"||key=="variables"||key=="conditions"||key=="domain")
                    fail("R2560","Reserved polynomial option: "+key,span);
                request[key]=value;
            }
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span,
                    operation=="scan_spatial_orbits"?24000000:
                    operation=="search_spatial_orbits"?8000000:
                    operation=="discover_spatial_orbit"?16000000:
                    (operation=="classify_radial_orbits"||operation=="classify_affine_linear_orbits")?8000000:
                    (operation=="discover_periodic_orbit"||delayWitness||delayBounds||request.value("propagate",0)==1)?8000000:2000000),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }

        if(operation=="hypergeometric_series") {
            const auto upper=lift(1),lower=lift(2);
            const auto valid=[](const SymbolicData& value) {
                if(value.complex||value.approximate||value.entries.size()>6)return false;
                return value.type==Type::Symbolic||
                       (value.type==Type::SymbolicMatrix&&(value.entries.empty()||value.rows==1||value.columns==1));
            };
            if(!valid(upper)||!valid(lower))
                fail("R2560","Use exact rational scalars or row or column vectors with at most six entries each.",span);
            model=upper;
            workflowMerge(model,lower);
            auto request=workflowRequest(model,operation);
            request["upper"]=upper.entries;
            request["lower"]=lower.entries;
            if(args.size()==4) {
                const auto supplied=evaluate(*args[3],depth+1);
                const auto* options=recordFields(supplied);
                if(!options||options->size()!=1||!options->contains("order"))
                    fail("R2560","Hypergeometric series accepts the order option only.",span);
                request["order"]=integer(options->at("order"),span);
            }
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="fuchsian_monodromy"||operation=="fuchsian_matrix_monodromy") {
            const bool matrix=operation=="fuchsian_matrix_monodromy";
            if(args.size()!=(matrix?4u:3u))
                fail("R2560",matrix?"Use symadvanced(\"fuchsian_matrix_monodromy\",path,poles,residue_blocks).":
                    "Use symadvanced(\"fuchsian_monodromy\", exact_path, exact_poles).",span);
            model=lift(1);
            const auto poles=lift(2);
            const auto exact=[](const SymbolicData& value,std::size_t columns) {
                return value.type==Type::SymbolicMatrix&&value.columns==columns&&
                       !value.approximate&&!value.complex&&value.conditions.empty();
            };
            if(!exact(model,2)||!exact(poles,matrix?2u:3u)||model.rows<4||model.rows>257||
               poles.rows<1||poles.rows>16)
                fail("R2560",matrix?"Use exact path and pole coordinates as [real,imaginary] rows.":
                    "Use 4 to 257 exact path rows [real,imaginary] and 1 to 16 exact pole rows [real,imaginary,residue].",span);
            workflowMerge(model,poles);
            SymbolicJson settings=SymbolicJson::object();
            if(matrix) {
                const auto blocks=lift(3);
                const auto order=blocks.columns;
                if(!exact(blocks,order)||order<2||order>4||blocks.rows!=poles.rows*order)
                    fail("R2560","Stack one exact rational square residue matrix of order 2 to 4 for each pole.",span);
                workflowMerge(model,blocks);
                settings["matrix_order"]=order;
                settings["residues"]=blocks.entries;
            }
            auto request=workflowRequest(model,operation);
            request["vertex_count"]=model.rows;
            request["poles"]=poles.entries;
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="gauss_series") {
            auto entries=SymbolicJson::array();
            for(std::size_t i=1;i<4;++i) {
                auto parameter=lift(i);
                if(parameter.type!=Type::Symbolic||parameter.entries.size()!=1||parameter.approximate||parameter.complex)
                    fail("R2560","Gauss series parameters require exact rational scalars.",span);
                if(i==1)model=parameter;
                else workflowMerge(model,parameter);
                entries.push_back(parameter.entries.front());
            }
            auto request=workflowRequest(model,operation);
            request["entries"]=std::move(entries);
            if(args.size()==5) {
                const auto supplied=evaluate(*args[4],depth+1);
                const auto* options=recordFields(supplied);
                if(!options||options->size()!=1||!options->contains("order"))
                    fail("R2560","Gauss Taylor series accepts the order option only.",span);
                request["order"]=integer(options->at("order"),span);
            }
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="complex_spectrum"||operation=="complex_matrix_function") {
            const bool matrixFunction=operation=="complex_matrix_function";
            if((matrixFunction&&args.size()!=3)||(!matrixFunction&&args.size()!=2&&args.size()!=3))
                fail("R2560",matrixFunction
                    ?"Use symadvanced(\"complex_matrix_function\", A, options(function=...,imaginary=B,bits=...))."
                    :"Use symadvanced(\"complex_spectrum\", A[,options(imaginary=B,bits=...,max_bits=...,vectors=1)]).",span);
            model=lift(1);
            const std::size_t maximumOrder=matrixFunction?8:12;
            const auto valid=[maximumOrder](const SymbolicData& value) {
                return value.type==Type::SymbolicMatrix&&!value.complex&&!value.approximate&&
                       value.rows>0&&value.rows==value.columns&&value.rows<=maximumOrder;
            };
            if(!valid(model))fail("R2560",matrixFunction
                ?"Complex matrix functions require a closed rational square matrix of order 1..8."
                :"Complex spectrum accepts a closed rational square matrix of order 1..12.",span);
            auto settings=SymbolicJson::object();
            if(args.size()==3) {
                const auto supplied=evaluate(*args[2],depth+1);
                const auto* fields=recordFields(supplied);
                if(!fields)fail("R2560","Use an options record for complex matrix settings.",span);
                if(matrixFunction&&(!fields->contains("function")||
                   !std::holds_alternative<std::string>(fields->at("function"))))
                    fail("R2560","Supply the matrix function by name in options(function=...).",span);
                for(const auto& [key,value]:*fields) {
                    if(key=="bits"||(!matrixFunction&&key=="max_bits"))settings[key]=integer(value,span);
                    else if(!matrixFunction&&key=="vectors") {
                        const auto takeVectors=integer(value,span);
                        if(takeVectors!=0&&takeVectors!=1)fail("R2560","Complex spectrum vectors must be 0 or 1.",span);
                        settings[key]=takeVectors==1;
                    } else if(matrixFunction&&key=="function")settings[key]=std::get<std::string>(value);
                    else if(key=="imaginary") {
                        const auto imag=workflowLiftValue(value,span);
                        if(!valid(imag)||imag.rows!=model.rows)
                            fail("R2560","The imaginary matrix must have the same shape and exact rational entries.",span);
                        workflowMerge(model,imag);
                        settings[key]=imag.entries;
                    } else fail("R2560","Unsupported "+operation+" option: "+key,span);
                }
            }
            auto request=workflowRequest(model,operation);
            request["rows"]=model.rows;
            request["columns"]=model.columns;
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="certify_linear_flow") {
            if(args.size()!=3)fail("R2560","Use symadvanced(\"certify_linear_flow\", A, options(initial=X,time=t)).",span);
            model=lift(1);
            if(model.type!=Type::SymbolicMatrix||model.rows<1||model.rows>8||model.rows!=model.columns||
               model.complex||model.approximate)
                fail("R2560","Use an exact real square matrix of order 1..8 for the flow generator.",span);
            const auto settings=evaluate(*args.at(2),depth+1);
            const auto* options=recordFields(settings);
            if(!options||!options->contains("initial")||!options->contains("time"))
                fail("R2560","Linear flow needs exact initial and time settings.",span);
            auto request=workflowRequest(model,operation);
            request["rows"]=model.rows;
            request["columns"]=model.columns;
            for(const auto& [key,option]:*options) {
                if(key=="bits") {request[key]=integer(option,span);continue;}
                if(key!="initial"&&key!="time"&&key!="forcing")
                    fail("R2560","Unknown linear flow option: "+key,span);
                if(key=="time") {
                    if(const auto* exact=std::get_if<std::string>(&option)) {
                        request[key]=SymbolicJson::array({*exact});
                        continue;
                    }
                }
                const auto data=workflowLiftValue(option,span);
                if((data.type!=Type::Symbolic&&data.type!=Type::SymbolicMatrix)||
                   data.complex||data.approximate||!data.conditions.empty())
                    fail("R2560","Linear flow operands require closed exact rational entries.",span);
                if(key=="time") {
                    if(data.entries.size()!=1&&(data.entries.size()!=2||(data.rows!=1&&data.columns!=1)))
                        fail("R2560","Use one exact time or a vector of two time bounds.",span);
                } else if(data.rows!=model.rows||data.columns<1||data.columns>(key=="initial"?2:1)) {
                    fail("R2560","Flow initial and forcing data must match the state dimension.",span);
                }
                request[key]=data.entries;
                if(key=="initial")request["initial_columns"]=data.columns;
            }
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="irregular_auto_connection") {
            if(args.size()!=3)
                fail("R2560","Supply exact stacked Laurent coefficient matrices and sector options.",span);
            model=lift(1);
            const auto exactMatrix=[](const SymbolicData& data) {
                return data.type==Type::SymbolicMatrix&&!data.complex&&!data.approximate&&data.conditions.empty();
            };
            const auto order=model.columns;
            if(!exactMatrix(model)||order<2||order>8||!model.rows||model.rows%order||model.rows/order>16)
                fail("R2560","Use one to sixteen stacked exact square coefficient blocks of order 2 to 8.",span);
            const auto supplied=evaluate(*args.at(2),depth+1);
            const auto* options=recordFields(supplied);
            if(!options||(options->contains("bridge")&&!options->contains("rays")))
                fail("R2560","Supply operation options, with two exact rays whenever a bridge is used.",span);
            auto request=workflowRequest(model,operation);
            request.update(SymbolicJson{{"matrix_order",order},{"block_count",model.rows/order}});
            for(const auto& [key,option]:*options) {
                if(key=="bits"||key=="min_power"||key=="max_steps") {
                    const auto value=integer(option,span);
                    if((key=="bits"&&(value<32||value>512))||
                       (key=="min_power"&&(value< -8||value>8))||
                       (key=="max_steps"&&(value<1||value>4096)))
                        fail("R2560","Use bits 32..512, min_power -8..8 and max_steps 1..4096.",span);
                    request[key]=value;
                    continue;
                }
                if(key!="rays"&&key!="bridge"&&key!="imaginary_blocks")
                    fail("R2560","Unknown automatic sector connection option: "+key,span);
                const auto data=workflowLiftValue(option,span);
                const bool correctShape=key=="rays"?data.rows==2&&data.columns==2:
                    key=="bridge"?data.rows>=1&&data.rows<=12&&data.columns==2:
                    data.rows==model.rows&&data.columns==model.columns;
                if(!exactMatrix(data)||!correctShape)
                    fail("R2560","Use exact [real, imaginary] ray or bridge rows and a matching imaginary coefficient matrix.",span);
                request[key]=data.entries;
                workflowMerge(model,data);
            }
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span,16000000),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="irregular_polynomial_connection") {
            if(args.size()!=4)
                fail("R2560","Supply exact mode and coupling matrices followed by polynomial sector connection options.",span);
            model=lift(1);
            const auto coupling=lift(2);
            const auto exactMatrix=[](const SymbolicData& data) {
                return data.type==Type::SymbolicMatrix&&!data.complex&&!data.approximate&&data.conditions.empty();
            };
            if(!exactMatrix(model)||model.rows<2||model.rows>8||model.columns<1||model.columns>8||
               !exactMatrix(coupling)||coupling.columns<1||coupling.columns>16)
                fail("R2560","Use exact polynomial mode coefficients and an exact upper-triangular Laurent coefficient matrix.",span);
            const auto supplied=evaluate(*args.at(3),depth+1);
            const auto* options=recordFields(supplied);
            if(!options||!options->contains("rays"))
                fail("R2560","The polynomial sector connection requires two exact complex rays.",span);
            const auto strict=options->contains("strict_upper")?integer(options->at("strict_upper"),span):I(0);
            if(strict<0||strict>1||(strict?options->contains("split"):!options->contains("split")))
                fail("R2560","Select either a split or strict_upper=1.",span);
            const auto split=strict?I(0):integer(options->at("split"),span);
            if(strict) {
                if(coupling.rows!=model.rows*(model.rows-1)/2)
                    fail("R2560","Supply one coupling row per strict upper-triangular entry.",span);
            } else if(split<1||split>=static_cast<I>(model.rows)||
                      coupling.rows!=static_cast<std::size_t>(split)*(model.rows-static_cast<std::size_t>(split))) {
                fail("R2560","Supply one coupling row per entry in the upper off-diagonal block.",span);
            }
            workflowMerge(model,coupling);
            auto request=workflowRequest(model,operation);
            request.update(SymbolicJson{{"rows",model.rows},{"columns",model.columns},{"split",split},
                {"strict_upper",strict},{"coupling",coupling.entries},{"coupling_columns",coupling.columns}});
            for(const auto& [key,option]:*options) {
                if(key=="split"||key=="strict_upper")continue;
                if(key=="bits"||key=="min_power"||(strict&&key=="max_steps")) {
                    const auto number=integer(option,span);
                    if((key=="bits"&&(number<32||number>512))||(key=="min_power"&&(number< -8||number>8))||
                       (key=="max_steps"&&(number<1||number>4096)))
                        fail("R2560","Use bits 32..512, min_power -8..8 and max_steps 1..4096.",span);
                    request[key]=number;
                    continue;
                }
                if(key!="rays"&&key!="bridge"&&key!="imaginary_modes"&&key!="imaginary_coupling")
                    fail("R2560","Unknown polynomial sector connection option: "+key,span);
                const auto data=workflowLiftValue(option,span);
                const auto& shapeModel=key=="imaginary_modes"?model:coupling;
                const bool correctShape=key=="rays"?data.rows==2&&data.columns==2:
                    key=="bridge"?data.rows>=1&&data.rows<=12&&data.columns==2:
                    data.rows==shapeModel.rows&&data.columns==shapeModel.columns;
                if(!exactMatrix(data)||!correctShape)
                    fail("R2560","Use exact [real, imaginary] ray or bridge rows and matching imaginary coefficient matrices.",span);
                request[key]=data.entries;
                workflowMerge(model,data);
            }
            try {
                const auto limit=strict?16000000u:2000000u;
                return makeAdvancedReport(operation,workflowInvoke(request,span,limit),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="irregular_riccati_connection") {
            if(args.size()!=3)
                fail("R2560","Supply an exact four-row coefficient matrix and Riccati sector connection options.",span);
            model=lift(1);
            const auto exactMatrix=[](const SymbolicData& data) {
                return data.type==Type::SymbolicMatrix&&!data.complex&&!data.approximate&&data.conditions.empty();
            };
            if(!exactMatrix(model)||model.rows!=4||model.columns<1||model.columns>8)
                fail("R2560","Supply four rational coefficient rows for A11, A12, A21 and A22 in ascending powers.",span);
            const auto supplied=evaluate(*args.at(2),depth+1);
            const auto* options=recordFields(supplied);
            if(!options||!options->contains("rays"))
                fail("R2560","Supply two exact complex directions using options(rays=...).",span);
            auto request=workflowRequest(model,operation);
            request.update(SymbolicJson{{"rows",model.rows},{"columns",model.columns}});
            for(const auto& [key,option]:*options) {
                if(key=="bits"||key=="max_steps"||key=="rational_graph") {
                    const auto value=integer(option,span);
                    if((key=="bits"&&(value<32||value>512))||(key=="max_steps"&&(value<1||value>4096))||
                       (key=="rational_graph"&&value!=0&&value!=1))
                        fail("R2560","Use 32..512 bits, max_steps 1..4096 and rational_graph 0 or 1.",span);
                    request[key]=value;
                    continue;
                }
                if(key!="rays"&&key!="bridge")fail("R2560","Unknown Riccati connection option: "+key,span);
                const auto data=workflowLiftValue(option,span);
                if(!exactMatrix(data)||data.columns!=2||(key=="rays"?data.rows!=2:data.rows<1||data.rows>12))
                    fail("R2560","Use two exact [real, imaginary] ray rows and up to twelve exact bridge rows.",span);
                request[key]=data.entries;
                workflowMerge(model,data);
            }
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span,16000000u),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="irregular_stokes_connection"||operation=="coupled_stokes_connection") {
            const bool coupled=operation=="coupled_stokes_connection";
            if(args.size()!=4)
                fail("R2560","Supply exact mode and coupling matrices followed by Stokes connection options.",span);
            model=lift(1);
            const auto coupling=lift(2);
            const auto exactMatrix=[](const SymbolicData& data) {
                return data.type==Type::SymbolicMatrix&&!data.complex&&!data.approximate&&data.conditions.empty();
            };
            if(!exactMatrix(model)||model.columns!=2||model.rows<2||model.rows>8||
               !exactMatrix(coupling)||coupling.columns<1||coupling.columns>16)
                fail("R2560","Supply exact Gaussian-rational mode components and an exact upper-block coefficient matrix.",span);
            const auto supplied=evaluate(*args.at(3),depth+1);
            const auto* options=recordFields(supplied);
            if(!options||!options->contains("direction")||(!coupled&&!options->contains("split")))
                fail("R2560","The Stokes operation requires a nonzero direction and, for a block layout, a split.",span);
            const auto split=coupled?I(0):integer(options->at("split"),span);
            if(coupled) {
                if(coupling.rows!=model.rows*(model.rows-1)/2)
                    fail("R2560","Supply one coupling row for each strict upper-triangular entry.",span);
            } else if(split<1||split>=static_cast<I>(model.rows)||
               coupling.rows!=static_cast<std::size_t>(split)*(model.rows-static_cast<std::size_t>(split))) {
                fail("R2560","Supply one coupling row per entry in the upper off-diagonal block.",span);
            }
            workflowMerge(model,coupling);
            auto request=workflowRequest(model,operation);
            request.update(SymbolicJson{{"coupling",coupling.entries},{"coupling_columns",coupling.columns}});
            if(!coupled)request["split"]=split;
            for(const auto& [key,option]:*options) {
                if(!coupled&&key=="split")continue;
                if(key=="direction"||key=="imaginary_coupling") {
                    const auto data=workflowLiftValue(option,span);
                    const bool correctShape=key=="direction"?
                        data.entries.size()==2&&(data.rows==1||data.columns==1):
                        data.rows==coupling.rows&&data.columns==coupling.columns;
                    if(!exactMatrix(data)||!correctShape)
                        fail("R2560","Use an exact ray vector and a matching imaginary coupling matrix when supplied.",span);
                    request[key]=data.entries;
                    workflowMerge(model,data);
                    continue;
                }
                if(key!="pole_rank"&&key!="bits"&&key!="orientation")
                    fail("R2560","Unknown Stokes connection option: "+key,span);
                const auto number=integer(option,span);
                if((key=="pole_rank"&&(number<1||number>8))||
                   (key=="bits"&&(number<32||number>1024))||(key=="orientation"&&number!=-1&&number!=1))
                    fail("R2560","Use pole rank 1..8, bits 32..1024, and orientation 1 or -1.",span);
                request[key]=number;
            }
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="special_function_enclosure"||operation=="fuchsian_matrix_transport"||
           operation=="fuchsian_singular_connection") {
            const bool singular=operation=="fuchsian_singular_connection";
            const bool transport=singular||operation=="fuchsian_matrix_transport";
            if(singular?args.size()!=5:transport?(args.size()!=4&&args.size()!=5):args.size()!=3)
                fail("R2560",singular?"Use symadvanced(\"fuchsian_singular_connection\", path, poles, residue_blocks, options(...)).":
                    transport?"Use symadvanced(\"fuchsian_matrix_transport\", path, poles, residue_blocks[, options(...)]).":
                    "Use symadvanced(\"special_function_enclosure\", box, options(function=...)).",span);
            const auto exactMatrix=[](const SymbolicData& operand,std::size_t columns) {
                return operand.type==Type::SymbolicMatrix&&operand.columns==columns&&
                       !operand.approximate&&!operand.complex&&operand.conditions.empty();
            };
            model=lift(1);
            if(!exactMatrix(model,2)||(transport?(model.rows<2||model.rows>257):model.rows!=2))
                fail("R2560",transport?"Use 2 to 257 exact [real, imaginary] path vertices.":
                    "Use a 2 by 2 exact rational argument matrix, with rows for real and imaginary endpoint pairs.",span);
            auto settings=SymbolicJson::object();
            std::size_t residueRows=0,matrixOrder=0;
            if(transport) {
                const auto poles=lift(2),residues=lift(3);
                matrixOrder=residues.columns;
                residueRows=residues.rows;
                if(!exactMatrix(poles,2)||poles.rows<1||poles.rows>16||!exactMatrix(residues,matrixOrder)||
                   matrixOrder<1||matrixOrder>8||residueRows!=poles.rows*matrixOrder)
                    fail("R2560","Use exact [real, imaginary] poles and stacked exact square residue matrices of order 1 to 8.",span);
                workflowMerge(model,poles);
                workflowMerge(model,residues);
                settings["poles"]=poles.entries;
                settings["residues"]=residues.entries;
                settings["vertex_count"]=model.rows;
                settings["matrix_order"]=matrixOrder;
            }
            const auto optionIndex=transport?4u:2u;
            if(args.size()>optionIndex) {
                const auto supplied=evaluate(*args[optionIndex],depth+1);
                const auto* fields=recordFields(supplied);
                if(!fields)
                    fail("R2560","Supply a record of enclosure options.",span);
                for(const auto& [key,option]:*fields) {
                    if(key=="bits"||(transport&&key=="max_steps")||
                       (singular&&(key=="left_index"||key=="right_index"||key=="left_cut_side"||key=="right_cut_side"))||
                       (!transport&&(key=="order"||key=="parameter"||key=="regularized"||key=="terms")))
                        settings[key]=integer(option,span);
                    else if(!transport&&key=="function") {
                        const auto* function=std::get_if<std::string>(&option);
                        if(!function) fail("R2560","The function option must be a name in quotes.",span);
                        settings[key]=*function;
                    } else if(!transport&&key=="derivatives") {
                        const auto orders=workflowLiftValue(option,span);
                        if((orders.type!=Type::Symbolic&&orders.type!=Type::SymbolicMatrix)||orders.complex||
                           orders.approximate||!orders.conditions.empty()||orders.entries.empty()||
                           orders.entries.size()>4||(orders.rows!=1&&orders.columns!=1))
                            fail("R2560","Give derivatives as an exact vector of argument and parameter orders.",span);
                        settings[key]=orders.entries;
                    } else if(singular&&(key=="left_basis"||key=="right_basis"||key=="left_basis_imaginary"||
                                                key=="right_basis_imaginary"||key=="left_exponents"||key=="right_exponents"||
                                                key=="left_jordan"||key=="right_jordan"||
                                                key=="left_jordan_imaginary"||key=="right_jordan_imaginary")) {
                        const auto operand=workflowLiftValue(option,span);
                        const bool exponents=key=="left_exponents"||key=="right_exponents";
                        if(operand.rows!=matrixOrder||(exponents?(!exactMatrix(operand,1)&&!exactMatrix(operand,2)):
                                                                !exactMatrix(operand,matrixOrder)))
                            fail("R2560","Endpoint bases and Jordan blocks must be exact square matrices. Give each exponent as an exact real or [real, imaginary] row.",span);
                        settings[key]=operand.entries;
                        if(exponents)settings[key+"_columns"]=operand.columns;
                        workflowMerge(model,operand);
                    } else if((transport&&key=="imaginary_residues")||(!transport&&key=="parameters")) {
                        const auto operand=workflowLiftValue(option,span);
                        if(transport?(!exactMatrix(operand,matrixOrder)||operand.rows!=residueRows):
                            (!exactMatrix(operand,4)||operand.rows<1||operand.rows>3))
                            fail("R2560",transport?"Imaginary residues must match the real residue blocks.":
                                "Give each parameter as one exact row [real lower, real upper, imaginary lower, imaginary upper].",span);
                        settings[key]=operand.entries;
                        workflowMerge(model,operand);
                    } else fail("R2560","Unsupported enclosure option: "+key,span);
                }
            }
            if(singular&&(!settings.contains("left_basis")||!settings.contains("right_basis")||
                          !settings.contains("left_exponents")||!settings.contains("right_exponents")))
                fail("R2560","Supply exact endpoint bases and exponents for both singular endpoints.",span);
            if(!transport&&!settings.contains("function"))
                fail("R2560","A special-function enclosure requires a function name.",span);
            auto request=workflowRequest(model,operation);
            request["rows"]=model.rows;
            request["columns"]=model.columns;
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="complex_enclosure") {
            if(args.size()!=3)
                fail("R2560","Use symadvanced(\"complex_enclosure\", exact_box, options(function=...)).",span);
            model=lift(1);
            const auto exactBox=[](const SymbolicData& value) {
                return value.type==Type::SymbolicMatrix&&value.rows==2&&value.columns==2&&
                       !value.approximate&&!value.complex;
            };
            if(!exactBox(model))
                fail("R2560","Use a 2 by 2 exact real matrix for the complex rectangle's endpoints.",span);
            const auto supplied=evaluate(*args[2],depth+1);
            const auto* fields=recordFields(supplied);
            if(!fields||!fields->contains("function")||!std::holds_alternative<std::string>(fields->at("function")))
                fail("R2560","Complex enclosures need a textual function option.",span);
            auto settings=SymbolicJson::object();
            for(const auto& [key,value]:*fields) {
                if(key=="function")settings[key]=std::get<std::string>(value);
                else if(key=="bits")settings[key]=integer(value,span);
                else if(key=="rhs") {
                    const auto rhs=workflowLiftValue(value,span);
                    if(!exactBox(rhs))
                        fail("R2560","The second complex rectangle also requires a 2 by 2 exact real matrix.",span);
                    workflowMerge(model,rhs);
                    settings[key]=rhs.entries;
                } else fail("R2560","Unsupported complex enclosure option: "+key,span);
            }
            auto request=workflowRequest(model,operation);
            request["rows"]=model.rows;
            request["columns"]=model.columns;
            request.update(settings);
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        if(operation=="flint_determinant"||operation=="flint_sqrt_ball") {
            if(args.size()<2||args.size()>3)fail("R2560","Expected an exact FLINT operand and optional precision settings.",span);
            model=lift(1);
            auto request=workflowRequest(model,operation);
            request["rows"]=model.rows;
            request["columns"]=model.columns;
            if(args.size()==3) {
                const auto supplied=evaluate(*args[2],depth+1);
                const auto* fields=recordFields(supplied);
                if(!fields||fields->size()!=1||!fields->contains("bits"))
                    fail("R2560","FLINT precision options take bits only.",span);
                request["bits"]=integer(fields->at("bits"),span);
            }
            try {
                return makeAdvancedReport(operation,workflowInvoke(request,span),model,shape,span,request);
            } catch(const Failure& error) {
                if(error.code=="R1006")throw;
                return makeAdvancedReport(operation,advancedStatus(error.code=="R1005"?"resource_limit":
                    error.code=="R2562"?"error":"unsupported",error.what()),model,shape,span,request);
            }
        }
        AdvancedInput input;
        auto count=args.size();
        auto settings=SymbolicJson::object();
        if(count>1 && args.back()->type==Type::Record) {
            const auto value=evaluate(*args.back(),depth+1);
            const auto* fields=recordFields(value);
            if(fields && !fields->contains("input_graph")) {
                settings=advancedOptions(*fields,span,false);
                --count;
            }
        }
        auto operands=SymbolicJson::array();
        auto workerOperation=operation=="ode"?std::string("solve_ode"):operation;
        std::size_t first=1;
        if(count>1&&operation=="integrate"&&args[1]->type==Type::SymbolicElement) {
            input.symbols=lift(1);
            const auto prepared=workflowInvoke(workflowRequest(input.symbols,"graph_export"),span);
            advancedInputMetadata(input,input.symbols,prepared);
            operands.push_back({{"kind","list"},{"items",prepared.at("graph")}});
            workerOperation="integrate_components";
            shape=symbolic::AdvancedShape::Element;
            first=2;
        }
        for(std::size_t i=first;i<count;++i)operands.push_back(advanceOperand(*args[i],depth+1,input,span));
        if(operation=="function"||operation=="formal"||operation=="apply") {
            if(operands.size()<2)fail("R2560","A function operation requires a name or function application and at least one argument.",span);
            const auto called=operands.front();
            auto callArgs=SymbolicJson::array();
            std::string function;
            if(operation=="apply") {
                if(called.value("kind",std::string{})!="call"||called.value("name",std::string{})!="apply")
                    fail("R2560","Use a formal symbolic function report as the first apply argument.",span);
                callArgs.push_back(called.at("args").at(0));
                function="apply";
            } else {
                if(args[1]->type!=Type::String)fail("R2560","Pass a literal function name.",span);
                function=called.at("name").get<std::string>();
                if(operation=="formal") {
                    const auto id=symbolicIdentifier();
                    input.descriptions[id]={{"id",id},{"name",function},{"role","function"},{"assumptions",SymbolicJson::object()}};
                    callArgs.push_back({{"kind","symbol"},{"id",id}});
                    function="apply";
                }
            }
            for(std::size_t i=1;i<operands.size();++i)callArgs.push_back(operands[i]);
            operands=SymbolicJson::array({{{"kind","call"},{"name",std::move(function)},{"args",std::move(callArgs)}}});
            workerOperation="identity";
        }
        const auto timeout=settings.value("timeout_ms",I(15000));
        if(timeout<25||timeout>120000)fail("R2560","timeout_ms must be between 25 and 120000.",span);
        settings.erase("timeout_ms");
        const auto domain=settings.value("domain",std::string(input.symbols.complex?"complex":"real"));
        if(domain!="real" && domain!="complex")fail("R2560","The advanced domain must be real or complex.",span);
        settings.erase("domain");
        input.symbols.complex=domain=="complex";
        auto symbols=SymbolicJson::array();
        for(const auto& [id,symbol]:input.descriptions.items())symbols.push_back(symbol);
        if(advancedSession_.empty())advancedSession_=symbolicIdentifier();
        const SymbolicJson request{{"version",1},{"request_id",symbolicIdentifier()},
            {"session_id",advancedSession_},{"generation",std::to_string(++advancedGeneration_)},
            {"revision",result_.sourceHash},{"operation",workerOperation},{"domain",domain},
            {"symbols",std::move(symbols)},{"args",std::move(operands)},{"options",std::move(settings)},
            {"conditions",std::move(input.conditions)}};
        chargeNumericWork(64,span);
        auto reply=advancedStatus("unavailable_provider",
            "This operation has no backend in Studio. Use the documented native symbolic operations.");
        reply["provider"]={{"name","none"},{"version",""}};
        return makeAdvancedReport(operation,std::move(reply),std::move(input.symbols),shape,span,request);
    }

    std::string advancedSession_;
    std::uint64_t advancedGeneration_=0;

