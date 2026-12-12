    std::optional<Type> checkItoSystemCall(const ExprPtr& value) {
        if(value->text!="sdesolve_ito_system")return {};
        const auto numeric=[](Type type){return scalarType(type)||type==Type::RealMatrix||rangeType(type);};
        const auto count=value->children.size();
        const auto good=[&] {
            if(m_options.languageVersion!="0.2"||hasNamedArguments(value)||count!=4)return false;
            const auto a=value->children[0]->type,b=value->children[1]->type,
                       state=value->children[2]->type;
            return value->children[3]->type==Type::Record&&
                (a==Type::Function?((b==Type::Function||b==Type::Tuple)&&
                    (numeric(state)||state==Type::Pentarnion||state==Type::Complex||state==Type::Element)):
                    (numeric(a)&&numeric(b)&&numeric(state)&&state!=Type::Pentarnion&&state!=Type::Complex&&state!=Type::Element));
        };
        if(!good()) {
            add("E2664","Use sdesolve_ito_system(drift,diffusion,initial,options(...)) in language 0.2.",value->span);
            return Type::Invalid;
        }
        auto schema=std::make_shared<ValueSchema>();
        for(const auto* key:{"terminal_coarse","terminal_middle","terminal_fine","brownian_terminal","mean",
                             "fine_covariance","paired_rms","paired_bias","paired_standard_error","paired_norm",
                             "event_summary","event_brackets","bridge_summary","grid_steps"})
            schema->fields.push_back({key,Type::RealMatrix,{}});
        for(const auto* key:{"coordinates","drivers","paths","native_operations","seed","first_path","sample_variance_available","paired_order_available"})
            schema->fields.push_back({key,Type::Integer,{}});
        for(const auto* key:{"method","interpretation","event_evidence","state_kind"})schema->fields.push_back({key,Type::String,{}});
        schema->fields.push_back({"duration",Type::Real,{}});
        schema->fields.push_back({"paired_order",Type::Real,{}});
        const auto& initial=value->children[2];
        if(initial->type==Type::Pentarnion)schema->fields.push_back({"terminal_algebra",Type::PentarnionMatrix,{}});
        else if(initial->type==Type::Element)
            schema->fields.push_back({"terminal_algebra",Type::ElementMatrix,initial->schema});
        value->schema=std::move(schema);
        return Type::Record;
    }
