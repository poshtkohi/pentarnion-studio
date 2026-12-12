    std::optional<Type> checkSpecialStructureCall(const ExprPtr& expression) {
        const auto& name=expression->text;
        if(!specialStructureBuiltin(name))return {};
        const auto& args=expression->children;
        bool valid=true;
        const auto reject=[&](const char* message) {
            add("E2821",message,expression->span);
            valid=false;
        };
        if(m_options.languageVersion!="0.2"||hasNamedArguments(expression))
            reject("Data structure functions require language 0.2 and positional arguments.");
        const auto count=[&](std::size_t minimum,std::size_t maximum) {
            if(args.size()<minimum||args.size()>maximum)reject("Incorrect number of data structure arguments.");
        };
        const auto is=[&](std::size_t index,std::initializer_list<Type> choices) {
            if(index>=args.size())return;
            if(std::find(choices.begin(),choices.end(),args[index]->type)==choices.end())
                reject("A data structure argument has an incompatible type.");
        };
        const auto object=[&] {is(0,{Type::Record});};
        const auto id=[&](std::size_t index) {is(index,{Type::Integer});};
        const auto realNumber=[&](std::size_t index) {is(index,{Type::Integer,Type::Real});};
        const auto vector=[&](std::size_t index) {
            is(index,{Type::Integer,Type::Real,Type::RealMatrix,Type::LogicalMatrix,Type::IntegerRange,Type::RealRange});
        };
        const auto string=[&](std::size_t index) {is(index,{Type::String});};
        const auto publish=[&](std::initializer_list<std::pair<const char*,Type>> fields) {
            auto schema=std::make_shared<ValueSchema>();
            schema->fields.push_back({"format",Type::String,{}});
            for(const auto& [key,type]:fields)schema->fields.push_back({key,type,{}});
            expression->schema=std::move(schema);
        };
        Type result=Type::Record;
        if(name=="table_column"){
            count(2,3);string(0);
            is(1,{Type::Integer,Type::Real,Type::Boolean,Type::String,Type::Pentarnion,
                Type::RealMatrix,Type::LogicalMatrix,Type::PentarnionMatrix,Type::IntegerRange,Type::RealRange,Type::Tuple});
            vector(2);
            publish({{"type",Type::String},{"rows",Type::Integer}});
        }else if(name=="table_create"){
            count(1,1);object();
            if(!args.empty()&&args[0]->schema&&std::any_of(args[0]->schema->fields.begin(),args[0]->schema->fields.end(),
                [](const auto& field){return field.type!=Type::Record;}))
                reject("Each named table column must be created with table_column.");
            publish({{"rows",Type::Integer},{"columns",Type::Integer}});
        }else if(name=="table_get"||name=="table_set"){
            count(name=="table_get"?3:4,name=="table_get"?3:5);
            object();string(1);id(2);
            if(name=="table_set"){
                is(3,{Type::Integer,Type::Real,Type::Boolean,Type::String,Type::Pentarnion});is(4,{Type::Integer,Type::Boolean});
                publish({{"rows",Type::Integer},{"columns",Type::Integer}});
            }else publish({{"type",Type::String},{"missing",Type::Boolean},{"real_value",Type::Real},
                {"integer_value",Type::Integer},{"boolean_value",Type::Boolean},{"text_value",Type::String},
                {"pentarnion_value",Type::Pentarnion}});
        }else if(name=="table_rows"){
            count(2,2);object();vector(1);
            publish({{"rows",Type::Integer},{"columns",Type::Integer}});
        }else if(name=="tree_create"||name=="tree_add"||name=="tree_set_parent"||name=="tree_set_value"){
            if(name=="tree_create"){count(1,2);vector(0);vector(1);}
            else {
                object();id(1);
                if(name=="tree_add"){count(2,3);realNumber(2);}
                else if(name=="tree_set_value"){count(3,3);realNumber(2);}
                else {count(3,3);id(2);}
            }
            publish({{"size",Type::Integer},{"root",Type::Integer}});
        }else if(name=="tree_children"||name=="tree_parent"||name=="tree_subtree"||name=="tree_value"){
            count(2,2);object();id(1);
            result=name=="tree_parent"?Type::Integer:name=="tree_value"?Type::Real:Type::RealMatrix;
        }else if(name=="trie_create"||name=="trie_insert"||name=="trie_remove"){
            if(name=="trie_create")count(0,0);
            else {count(2,2);object();string(1);}
            publish({{"size",Type::Integer}});
        }else if(name=="trie_contains"){
            count(2,2);object();string(1);result=Type::Boolean;
        }else if(name=="trie_prefix"){
            count(2,3);object();string(1);id(2);
            publish({{"count",Type::Integer},{"truncated",Type::Boolean}});
        }else if(name=="trie_key"){
            count(2,2);object();id(1);result=Type::String;
        }else if(name=="interval_index"||name=="interval_insert"||name=="interval_remove"){
            if(name=="interval_index"){count(1,1);is(0,{Type::RealMatrix});}
            else {
                object();
                if(name=="interval_insert"){count(3,3);realNumber(1);realNumber(2);}
                else {count(2,2);id(1);}
            }
            publish({{"size",Type::Integer},{"last_id",Type::Integer}});
        }else if(name=="interval_query"){
            count(2,3);object();realNumber(1);realNumber(2);result=Type::RealMatrix;
        }else if(name=="spatial_index"||name=="spatial_insert"||name=="spatial_remove"){
            if(name=="spatial_index"){count(1,1);is(0,{Type::RealMatrix});}
            else {
                count(2,2);object();
                if(name=="spatial_insert")vector(1);else id(1);
            }
            publish({{"size",Type::Integer},{"dimension",Type::Integer},{"last_id",Type::Integer}});
        }else if(name=="spatial_query"||name=="spatial_nearest"||name=="spatial_box"){
            count(name=="spatial_nearest"?2:3,3);object();vector(1);
            if(name=="spatial_query")realNumber(2);
            else if(name=="spatial_nearest")id(2);
            else vector(2);
            if(name=="spatial_box")result=Type::RealMatrix;
            else publish({{"count",Type::Integer},{"ids",Type::RealMatrix},{"distances",Type::RealMatrix}});
        }else if(name=="disjoint_set"||name=="disjoint_union"){
            if(name=="disjoint_set"){count(1,1);id(0);}
            else {count(3,3);object();id(1);id(2);}
            publish({{"size",Type::Integer},{"components",Type::Integer}});
        }else if(name=="disjoint_groups"){
            count(1,1);object();result=Type::RealMatrix;
        }else {
            count(name=="disjoint_find"?2:3,name=="disjoint_find"?2:3);
            object();id(1);id(2);result=name=="disjoint_find"?Type::Integer:Type::Boolean;
        }
        return valid?result:Type::Invalid;
    }
