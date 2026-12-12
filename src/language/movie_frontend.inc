    std::optional<Type> checkMovieCall(const ExprPtr& call) {
        const auto& name=call->text;
        const bool create=name=="moviecreate";
        const bool camera=name=="figcamera";
        const bool capture=name=="moviecapture";
        const bool inspect=name=="movieinfo";
        const bool seek=name=="movieseek";
        const bool output=name=="movieexport";
        const bool transport=name=="movieplay"||name=="moviepause"||name=="movieclose";
        if(!create&&!camera&&!capture&&!inspect&&!seek&&!output&&!transport)return {};
        const auto require=[&](bool ok,const char* message){
            if(!ok)add("E2018",message,call->span);
            return ok;
        };
        bool valid=require(m_options.languageVersion=="0.2","Figure recording requires language 0.2.");
        valid=require(!hasNamedArguments(call),"Use positional arguments and a final typed options record.")&&valid;
        const std::size_t count=call->children.size();
        const std::size_t required=camera?3:output||seek?2:1;
        const bool optional=create||output;
        if(!require(count==required||(optional&&count==required+1),
                    "Incorrect movie argument count. See Help for the command."))return Type::Invalid;
        valid=require(call->children.front()->type==(create||camera?Type::Integer:Type::Record),
            "Expected an integer figure number or a handle returned by moviecreate.")&&valid;
        if(camera||seek)valid=require(call->children[1]->type==Type::Integer,
            "The one-based subplot or movie frame must be an integer.")&&valid;
        if(output)valid=require(call->children[1]->type==Type::String,
            "Movie export requires a destination string.")&&valid;
        if(camera||(optional&&count>required))valid=require(call->children.back()->type==Type::Record,
            "Movie settings must be a typed options record.")&&valid;
        if(!valid)return Type::Invalid;
        if(capture)return Type::Integer;
        if(!create&&!inspect&&!output)return Type::Void;
        auto schema=std::make_shared<ValueSchema>();
        if(create)schema->fields.emplace_back("figure",Type::Integer);
        if(inspect) {
            for(const auto* field:{"frames","position","retained_bytes"})schema->fields.emplace_back(field,Type::Integer);
            for(const auto* field:{"fps","duration_seconds","display_time"})schema->fields.emplace_back(field,Type::Real);
            schema->fields.emplace_back("state",Type::String);
        }
        if(output) {
            for(const auto* field:{"frames","bytes","width","height"})schema->fields.emplace_back(field,Type::Integer);
            for(const auto* field:{"fps","duration_seconds"})schema->fields.emplace_back(field,Type::Real);
            for(const auto* field:{"path","manifest","codec","format","status"})schema->fields.emplace_back(field,Type::String);
        }
        call->schema=std::move(schema);
        return Type::Record;
    }
