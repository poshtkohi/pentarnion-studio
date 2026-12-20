static std::shared_ptr<ValueSchema> cadMeshSchema() {
        auto schema=std::make_shared<ValueSchema>();
        auto fields=[&](Type type,std::initializer_list<const char*> keys) {
            for (auto key:keys) schema->fields.push_back({key,type,{}});
        };
        fields(Type::String,{"format"});
        fields(Type::Integer,{"dimension","geometry_order","node_count","cell_count","boundary_count","interface_count"});
        fields(Type::Real,{"measure","min_quality"});
        fields(Type::RealMatrix,{"vertices","cells","boundary","regions","quality","interfaces","midpoints"});
        return schema;
    }

    std::optional<Type> checkCadCall(const ExprPtr& value) {
        const auto& name=value->text;
        const auto* cmd=cadCommand(name);
        if (!cmd) return {};
        auto reject=[&](std::string why) {
            add("E2220",name+": "+why,value->span);
            return Type::Invalid;
        };
        if (m_options.languageVersion!="0.2" || hasNamedArguments(value))
            return reject("use language 0.2 and positional arguments with an optional options record.");
        const auto n=value->children.size();
        const bool optional=name=="cadmesh" || name=="cadplot";
        if (n>cmd->signature.size() || n+optional<cmd->signature.size())
            return reject("incorrect number of arguments. See help("+name+").");
        for (std::size_t index=0;index<n;++index) {
            const auto& arg=value->children[index];
            const auto type=arg->type;
            const char spec=(name=="cadplot" && n==2 && !index)?'s':cmd->signature[index];
            if (spec=='s' || spec=='m' || spec=='o') {
                if (type!=Type::Record) return reject("expected a record at argument "+std::to_string(index+1)+".");
                if (spec!='o' && arg->schema && !arg->schema->fields.empty()) {
                    const auto& fields=arg->schema->fields;
                    if (std::none_of(fields.begin(),fields.end(),[&](const auto& field) {
                        return field.name==(spec=='s'?"brep":"cells");
                    })) return reject(spec=='s'?"expected a CAD shape.":"expected a generated mesh. Use cadplot(shape,h) to preview a shape.");
                }
            } else if (spec=='r' && !scalarType(type)) return reject("expected a real scalar at argument "+std::to_string(index+1)+".");
            else if (spec=='p' && type!=Type::RealMatrix) return reject("expected a real coordinate matrix.");
            else if (spec=='t' && type!=Type::String) return reject("expected a string.");
        }
        if (name=="cadwrite" || name=="cadplot" || name=="cadmeshwrite") return Type::Void;
        if (name=="cadgroups") return Type::RealMatrix;
        auto schema=std::make_shared<ValueSchema>();
        auto fields=[&](Type type,std::initializer_list<const char*> keys) {
            for (auto key:keys) schema->fields.push_back({key,type,{}});
        };
        if (name=="cadmesh") {
            schema=cadMeshSchema();
        } else {
            fields(Type::String,{"format"});
            fields(Type::String,{"brep"});
            fields(Type::Integer,{"dimension","vertices","edges","faces","solids"});
            fields(Type::Real,{"area","volume","length"});
            fields(Type::RealMatrix,{"bounds"});
        }
        value->schema=std::move(schema);
        return Type::Record;
    }
