    std::optional<Type> checkCoreStructureCall(const ExprPtr& value) {
        const auto& name=value->text;
        if(!coreStructureBuiltin(name))return {};
        const auto& args=value->children;
        bool okay=m_options.languageVersion=="0.2"&&!hasNamedArguments(value);
        const auto require=[&](bool condition,std::string message){
            if(!condition){add("E2790",std::move(message),value->span);okay=false;}
        };
        require(okay,"Collection functions use positional arguments in language 0.2.");
        const auto count=[&](std::size_t first,std::size_t last){
            require(args.size()>=first&&args.size()<=last,
                    "Wrong argument count for "+name+". See its Core Programming help topic.");
            return args.size()>=first&&args.size()<=last;
        };
        const auto type=[&](std::size_t index){return args[index]->type;};
        const auto field=[](const std::shared_ptr<const ValueSchema>& schema,std::string_view key)->const SchemaField*{
            if(schema)for(const auto& item:schema->fields)if(item.name==key)return &item;
            return nullptr;
        };
        const auto typed=[&](std::size_t i,Type expected){require(type(i)==expected,"An argument has the wrong type for "+name+".");};
        const auto hasFields=[&](std::size_t i,std::initializer_list<const char*> keys){
            typed(i,Type::Record);
            for(const auto* key:keys)require(field(args[i]->schema,key)!=nullptr,"Use a checked structure created by its constructor.");
        };
        const auto checkEntry=[&](std::size_t i,const SchemaField* entry){
            if(entry)require(type(i)==entry->type&&compatibleSchema(entry->schema,args[i]->schema),
                             "The value differs from the collection prototype type.");
        };
        const auto result=[&](Type t){return okay?t:Type::Invalid;};
        const auto fieldResult=[&](const SchemaField* member){
            if(!member)return Type::Invalid;
            value->schema=member->schema;
            return result(member->type);
        };
        const auto record=[&](std::initializer_list<SchemaField> fields){
            auto schema=std::make_shared<ValueSchema>();
            schema->fields=fields;
            value->schema=std::move(schema);
            return result(Type::Record);
        };
        const auto sequenceResult=[&](Type entry,std::shared_ptr<const ValueSchema> schema){
            return record({{"format",Type::String,{}},{"kind",Type::String,{}},
                           {"sample",entry,std::move(schema)},{"size",Type::Integer,{}},{"capacity",Type::Integer,{}}});
        };
        if(name=="sequence"){
            if(!count(2,3))return Type::Invalid;
            typed(0,Type::String);
            if(args.size()==3)typed(2,Type::Integer);
            require(type(1)!=Type::Void,"A sequence requires a data prototype.");
            return sequenceResult(type(1),args[1]->schema);
        }
        if(name=="bytes_from_hex"){
            if(!count(1,1))return Type::Invalid;
            typed(0,Type::String);
            return sequenceResult(Type::Integer,{});
        }
        if(name.starts_with("seq_")||name=="bytes_hex"){
            const bool read=name=="seq_get";
            const bool set=name=="seq_set";
            const bool push=name=="seq_push"||name=="seq_push_front";
            if(!count(set?3:read||push?2:1,set||name=="seq_push"?3:read||push?2:1))return Type::Invalid;
            hasFields(0,{"sample","size","capacity"});
            const auto* sample=field(args[0]->schema,"sample");
            if(read||set)typed(1,Type::Integer);
            if(set||push)checkEntry(set?2:1,sample);
            if(name=="seq_push"&&args.size()==3)require(scalarType(type(2)),"Priority must be real.");
            if(name=="seq_size")return result(Type::Integer);
            if(name=="bytes_hex")return result(Type::String);
            if(read||name=="seq_peek")return fieldResult(sample);
            value->schema=args[0]->schema;
            return result(Type::Record);
        }
        if(name=="keyed"){
            if(!count(2,3))return Type::Invalid;
            typed(0,Type::String);
            require(type(1)==Type::Integer||type(1)==Type::String,"A key prototype must be integer or string.");
            const auto& entry=args.back();
            return record({{"format",Type::String,{}},{"kind",Type::String,{}},{"size",Type::Integer,{}},
                           {"key_sample",type(1),args[1]->schema},{"sample",entry->type,entry->schema}});
        }
        if(name.starts_with("keyed_")||name=="set_combine"){
            const std::size_t n=name=="keyed_keys"?1:name=="keyed_put"||name=="keyed_range"||name=="set_combine"?3:2;
            if(!count(n,n))return Type::Invalid;
            hasFields(0,{"key_sample","sample","size"});
            const auto* key=field(args[0]->schema,"key_sample");
            const auto* item=field(args[0]->schema,"sample");
            if(name=="set_combine"){
                hasFields(1,{"key_sample","sample","size"});
                require(compatibleSchema(args[0]->schema,args[1]->schema),"Set key prototypes differ.");
                typed(2,Type::String);
            }else if(n>=2)checkEntry(1,key);
            if(name=="keyed_put")checkEntry(2,item);
            if(name=="keyed_range")checkEntry(2,key);
            if(name=="keyed_get")return fieldResult(item);
            if(name=="keyed_contains")return result(Type::Boolean);
            if(name=="keyed_count")return result(Type::Integer);
            if(name=="keyed_keys"||name=="keyed_range"||name=="keyed_values"){
                const auto* entry=name=="keyed_values"?item:key;
                return entry?sequenceResult(entry->type,entry->schema):Type::Invalid;
            }
            value->schema=args[0]->schema;
            return result(Type::Record);
        }
        if(name.starts_with("bitset_")){
            const std::size_t n=name=="bitset_new"||name=="bitset_count"?1:name=="bitset_get"?2:3;
            if(!count(n,n))return Type::Invalid;
            if(name=="bitset_new")typed(0,Type::Integer);
            else hasFields(0,{"bit_count"});
            if(name=="bitset_get"||name=="bitset_set")typed(1,Type::Integer);
            if(name=="bitset_set")typed(2,Type::Boolean);
            if(name=="bitset_combine"){hasFields(1,{"bit_count"});typed(2,Type::String);}
            if(name=="bitset_get")return result(Type::Boolean);
            if(name=="bitset_count")return result(Type::Integer);
            return record({{"format",Type::String,{}},{"bit_count",Type::Integer,{}}});
        }
        if(name=="struct_schema"||name=="variant_schema"||name=="enum_schema"){
            if(!count(2,2))return Type::Invalid;
            typed(0,Type::String);typed(1,Type::Record);
            const auto fieldName=name=="struct_schema"?"prototype":"cases";
            return record({{"format",Type::String,{}},{"type_name",Type::String,{}},
                           {fieldName,Type::Record,args[1]->schema}});
        }
        if(name=="struct_new"||name=="struct_set"){
            if(!count(2,2))return Type::Invalid;
            hasFields(0,{"type_name",name=="struct_new"?"prototype":"value"});
            typed(1,Type::Record);
            const auto* prototype=field(args[0]->schema,name=="struct_new"?"prototype":"value");
            if(prototype&&name=="struct_new")checkEntry(1,prototype);
            if(prototype&&name=="struct_set"&&args[1]->schema)
                for(const auto& patch:args[1]->schema->fields){
                    const auto* member=field(prototype->schema,patch.name);
                    require(member&&member->type==patch.type&&compatibleSchema(member->schema,patch.schema),
                            "A record update must name a field of the same checked type.");
                }
            return record({{"format",Type::String,{}},{"type_name",Type::String,{}},
                           {"value",Type::Record,prototype?prototype->schema:nullptr}});
        }
        if(name=="variant_new"||name=="enum_value"){
            if(!count(name=="variant_new"?3:2,name=="variant_new"?3:2))return Type::Invalid;
            hasFields(0,{"cases","type_name"});typed(1,Type::String);
            const auto* cases=field(args[0]->schema,"cases");
            if(cases&&args[1]->kind==ExprKind::StringLiteral){
                const auto* alternative=field(cases->schema,args[1]->text);
                require(alternative!=nullptr,"The case is absent from the declared alternatives.");
                if(name=="variant_new"&&alternative)checkEntry(2,alternative);
            }
            return record({{"format",Type::String,{}},{"type_name",Type::String,{}},{"tag",Type::String,{}},
                           {"cases",Type::Record,cases?cases->schema:nullptr}});
        }
        if(name=="variant_tag"||name=="variant_get"||name=="enum_label"){
            if(!count(name=="variant_get"?2:1,name=="variant_get"?2:1))return Type::Invalid;
            hasFields(0,{"tag","cases"});
            if(name!="variant_get")return result(Type::String);
            require(args[1]->kind==ExprKind::StringLiteral,"Variant extraction must specify a literal case to determine its result type.");
            const auto* cases=field(args[0]->schema,"cases");
            const auto* alternative=cases?field(cases->schema,args[1]->text):nullptr;
            require(alternative!=nullptr,"The requested case is absent from the declared alternatives.");
            return fieldResult(alternative);
        }
        if(name=="option_some"||name=="option_none"){
            if(!count(1,1))return Type::Invalid;
            return record({{"format",Type::String,{}},{"has",Type::Boolean,{}},{"sample",type(0),args[0]->schema}});
        }
        if(name=="option_has"||name=="option_get"){
            if(!count(1,1))return Type::Invalid;
            hasFields(0,{"has","sample"});
            return name=="option_has"?result(Type::Boolean):fieldResult(field(args[0]->schema,"sample"));
        }
        if(name=="result_ok"||name=="result_error"){
            if(!count(2,2))return Type::Invalid;
            return record({{"format",Type::String,{}},{"success",Type::Boolean,{}},
                           {"ok_sample",type(0),args[0]->schema},{"error_sample",type(1),args[1]->schema}});
        }
        if(!count(1,1))return Type::Invalid;
        hasFields(0,{"success","ok_sample","error_sample"});
        if(name=="result_is_ok")return result(Type::Boolean);
        return fieldResult(field(args[0]->schema,name=="result_get"?"ok_sample":"error_sample"));
    }
