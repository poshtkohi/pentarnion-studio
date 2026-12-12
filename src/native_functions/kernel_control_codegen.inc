    static const language::SchemaField* kernelField(const Schema& schema,std::string_view name){
        if(schema)for(const auto& field:schema->fields)if(field.name==name)return &field;
        return nullptr;
    }
    static const language::SchemaField* kernelSequenceSample(const Schema& schema){
        if(!kernelField(schema,"format")||!kernelField(schema,"kind")||!kernelField(schema,"size")||!kernelField(schema,"capacity"))return nullptr;
        return kernelField(schema,"sample");
    }
    static std::vector<const language::SchemaField*> kernelFields(const Schema& schema){
        std::vector<const language::SchemaField*> fields;
        if(schema)for(const auto& field:schema->fields)fields.push_back(&field);
        std::sort(fields.begin(),fields.end(),[](const auto* a,const auto* b){return a->name<b->name;});
        return fields;
    }
    std::string kernelRecordType(const Schema& schema)const{
        if(!schema||schema->objectValue||schema->objectTypeName)invalid("Native records require statically typed data fields.");
        if(const auto* sample=kernelSequenceSample(schema))
            return "KernelSequence<"+typeName(sample->type,sample->schema)+">";
        std::string type="std::tuple<";
        bool comma=false;
        for(const auto* field:kernelFields(schema)){
            if(comma)type+=",";
            comma=true;
            type+=typeName(field->type,field->schema);
        }
        return type+">";
    }
    std::string kernelMember(const Expr& e,const std::string& base){
        extended_=true;
        const auto schema=e.children.front()->schema;
        if(kernelSequenceSample(schema)){
            if(e.text=="size")return "S(("+base+").values.size())";
            if(e.text=="capacity")return "S(("+base+").capacity)";
            invalid("Use typed sequence accessors in a native function.",e.span);
        }
        const auto fields=kernelFields(schema);
        const auto item=std::find_if(fields.begin(),fields.end(),[&](const auto* field){return field->name==e.text;});
        if(item==fields.end())invalid("Unknown checked native record field.",e.span);
        return "std::get<"+std::to_string(item-fields.begin())+">("+base+")";
    }
    std::string kernelRecordCall(const Expr& e,std::size_t depth){
        extended_=true;
        const auto arg=[&](std::size_t index){return expr(e.children.at(index),depth+1);};
        const auto& name=e.text;
        if(name=="options"){
            if(kernelSequenceSample(e.schema))invalid("Use sequence(...) to construct a native sequence.",e.span);
            auto code=kernelRecordType(e.schema)+"{";
            bool comma=false;
            for(const auto* field:kernelFields(e.schema)){
                const auto it=std::find(e.argumentNames.begin(),e.argumentNames.end(),field->name);
                if(it==e.argumentNames.end())invalid("Missing native record initializer.",e.span);
                const auto n=static_cast<std::size_t>(it-e.argumentNames.begin());
                if(comma)code+=",";
                comma=true;
                code+=promoted(field->type,field->schema,*e.children.at(n),arg(n));
            }
            return code+"}";
        }
        if(name=="sequence"){
            const auto& kind=*e.children.at(0);
            const std::map<std::string,std::string> kinds{{"list","List"},{"queue","Queue"},{"stack","Stack"},
                {"deque","Deque"},{"ring","Ring"},{"array","Array"}};
            if(kind.kind!=language::ExprKind::StringLiteral||!kinds.contains(kind.text))invalid("Native sequence kind must be a supported literal.",kind.span);
            result.normalized+="sequence:"+kind.text+";";
            const auto* sample=kernelSequenceSample(e.schema);
            if(!sample)invalid("Native sequence needs a checked prototype.",e.span);
            if(!scalar(sample->type)&&sample->type!=Type::Complex&&sample->type!=Type::Pentarnion)
                invalid("Native sequence elements must be real, integer, boolean, complex or pentarnion values.",e.children[1]->span);
            sequences_=true;
            const auto value=promoted(sample->type,sample->schema,*e.children.at(1),arg(1));
            const auto capacity=e.children.size()==3?arg(2):"S(16384)";
            return "kernel_sequence(KernelSequenceKind::"+kinds.at(kind.text)+","+value+","+capacity+",sequence_memory)";
        }
        const auto* sample=kernelSequenceSample(e.children.front()->schema);
        if(!sample)invalid("Native collection calls require a typed sequence.",e.span);
        const auto base=arg(0);
        if(name=="seq_size")return "S(("+base+").values.size())";
        if(name=="seq_peek")return "kernel_peek("+base+")";
        if(name=="seq_get")return "kernel_get("+base+","+arg(1)+")";
        if(name=="seq_set")return "kernel_set("+base+","+arg(1)+","+promoted(sample->type,sample->schema,*e.children[2],arg(2))+")";
        if(name=="seq_push"||name=="seq_push_front")return "kernel_push("+base+","+
            promoted(sample->type,sample->schema,*e.children[1],arg(1))+","+(name=="seq_push"?"false":"true")+")";
        if(name=="seq_pop"||name=="seq_pop_back")return "kernel_pop("+base+","+(name=="seq_pop"?"false":"true")+")";
        invalid("Unsupported native sequence operation.",e.span);
    }
    std::string kernelSubscript(const ExprPtr& index,std::size_t extent){
        if(index->kind==language::ExprKind::EndIndex)return std::to_string(extent-1);
        if(ode_){const auto n=literal(index,extent);if(n<1)invalid("Native ODE array indices must be positive literals.",index->span);return std::to_string(n-1);}
        extended_=true;
        return "kernel_subscript("+expr(index)+","+std::to_string(extent)+")";
    }
    std::string kernelHelper(const Expr& e,std::size_t depth){
        const auto& helper=*e.function;
        if(ode_||helper.body.empty()||e.children.size()!=helper.parameters.size()||
           (helper.result!=Type::Real&&helper.result!=Type::Pentarnion)||nestedHelpers_>=16)
            invalid("A native helper requires a checked numeric signature and bounded call depth.",e.span);
        ++nestedHelpers_;
        result.normalized+="helper:"+helper.name+"{";
        auto code="([&](){\n"+std::string{};
        std::map<std::string,Binding> args;
        for(std::size_t n=0;n<helper.parameters.size();++n){
            const auto& parameter=helper.parameters[n];
            const auto variable="a"+std::to_string(serial_++);
            code+=typeName(parameter.type,parameter.schema)+" "+variable+"="+
                promoted(parameter.type,parameter.schema,*e.children[n],expr(e.children[n],depth+1))+";\n";
            args.emplace(parameter.name,Binding{parameter.type,parameter.schema,variable});
        }
        auto previousBindings=std::move(bindings_);
        auto previousOutputs=std::move(outputs_);
        auto previousSchemas=std::move(outputSchemas_);
        bindings_=std::move(args);
        outputs_={helper.result};
        outputSchemas_={helper.resultSchema};
        const auto values="h"+std::to_string(serial_++);
        code+="const auto "+values+"=([&]()->std::array<S,"+(helper.result==Type::Real?"1":"5")+"> {\n"+
            statements(helper.body)+"throw std::logic_error(\"Native helper reached its end without returning.\");\n})();\nreturn ";
        if(helper.result==Type::Real)code+=values+"[0]";
        else{
            code+="pent<S>(";
            for(unsigned n=0;n<5;++n){if(n)code+=",";code+=values+"["+std::to_string(n)+"]";}
            code+=")";
        }
        bindings_=std::move(previousBindings);
        outputs_=std::move(previousOutputs);
        outputSchemas_=std::move(previousSchemas);
        --nestedHelpers_;
        result.normalized+="};";
        return code+";\n})()";
    }
    std::string kernelLoop(const Statement& statement){
        using language::ExprKind;
        using language::StatementKind;
        if(ode_)invalid("Native ODE expressions cannot contain statement loops.",statement.span);
        extended_=true;
        loops_=true;
        std::string header;
        std::string iteration;
        const auto before=bindings_;
        const auto costs=work_+nodes_;
        if(statement.kind==StatementKind::While){
            header="while ("+expr(statement.expression)+") {\n";
        }else{
            auto range=statement.expression;
            while(range&&range->kind==ExprKind::Group)range=range->children.front();
            if(!range||range->kind!=ExprKind::Range||range->type!=Type::IntegerRange)
                invalid("Native for loops require an explicit integer range.",statement.span);
            const auto first=expr(range->children[0]),step=expr(range->children[1]),last=expr(range->children[2]);
            const auto state="range"+std::to_string(serial_++),value="v"+std::to_string(serial_++);
            header="for (KernelRange "+state+"{kernel_integer("+first+"),kernel_integer("+step+"),kernel_integer("+last+")}; "+
                state+".active; "+state+".advance()) {\n";
            iteration="S "+value+" = S("+state+".current);\n";
            bindings_.insert_or_assign(statement.name,Binding{Type::Integer,{},value});
        }
        const auto body=statements(statement.body);
        bindings_=before;
        const auto perIteration=1+work_+nodes_-costs;
        return header+"if (!native_loop_budget--) throw std::domain_error(\"Native loop iteration limit reached.\");\n"
            "host_charge(host,"+std::to_string(perIteration)+");\n"+iteration+body+"}\n";
    }
