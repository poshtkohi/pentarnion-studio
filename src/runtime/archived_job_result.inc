    static bool inertArchivedValue(const Value& value,std::size_t depth=0) {
        if(depth>16||std::holds_alternative<FunctionValue>(value)||
           std::holds_alternative<ModelValue>(value)||std::holds_alternative<ParallelValue>(value)||
           std::holds_alternative<MlModelValue>(value)||std::holds_alternative<MlTensorValue>(value))return false;
        if(const auto* tuple=std::get_if<TupleValue>(&value))
            return std::all_of((*tuple)->values.begin(),(*tuple)->values.end(),
                [&](const auto& child){return inertArchivedValue(child,depth+1);});
        if(const auto* record=std::get_if<RecordValue>(&value))
            return !(*record)->objectClass&&std::all_of((*record)->fields.begin(),(*record)->fields.end(),
                [&](const auto& field){return inertArchivedValue(field.second,depth+1);});
        return true;
    }

    static bool inertTypedArchive(const nlohmann::json& value,std::size_t depth=0) {
        if(depth>16||!value.is_object())return false;
        const auto type=value.at("type").get<std::string>();
        if(type=="callback"||type=="function")return false;
        const auto& payload=value.at("value");
        if(type=="tuple"||type=="record"||type=="options")
            return std::all_of(payload.begin(),payload.end(),[&](const auto& child){
                return inertTypedArchive(child,depth+1);
            });
        if(type=="array series"||type=="algebra element series")return inertTypedArchive(payload,depth+1);
        if(type=="tensor"&&payload.is_array())
            return std::all_of(payload.begin(),payload.end(),[&](const auto& child){
                return !child.is_object()||inertTypedArchive(child,depth+1);
            });
        return true;
    }

    std::shared_ptr<const std::string> encodeArchivedJobResult(const Value& value,SourceSpan span) {
        if(!inertArchivedValue(value))return {};
        nlohmann::json document={{"format","PentarnionWorkspace"},{"version",1},
            {"algebra",result_.analysis.program.algebraId},{"gamma",context_.gamma()},
            {"variables",{{"job_result",encodeWorkspaceValue(value,span)}}}};
        auto bytes=document.dump();
        if(bytes.size()>maxArchivedJobResultBytes)return {};
        return std::make_shared<const std::string>(std::move(bytes));
    }

    void restoreArchivedBinding(std::string_view bytes,std::string_view name,SourceSpan span) {
        tick(span);
        const std::string binding(name);
        if(binding.size()>128||!validSavedName(binding))fail("R2721","Invalid worksheet result name.",span);
        if(variables_.contains(binding))fail("R2721","The worksheet already has a variable called "+binding+".",span);
        if(variables_.size()>=options_.maxWorkspaceVariables)
            fail("R1005","The worksheet has reached its workspace variable limit.",span);
        if(bytes.empty()||bytes.size()>maxArchivedJobResultBytes)
            fail("R2721","The typed job result is missing or exceeds the worksheet archive limit.",span);
        try {
            const auto document=nlohmann::json::parse(bytes,[&](int depth,nlohmann::json::parse_event_t,nlohmann::json&) {
                if(depth>=48)fail("R2721","The typed job result is nested too deeply.",span);
                return true;
            });
            if(document.at("format")!="PentarnionWorkspace"||document.at("version")!=1)
                fail("R2721","The job archive format or version is unsupported.",span);
            if(document.at("algebra")!=result_.analysis.program.algebraId||
               document.at("gamma").get<double>()!=context_.gamma())
                fail("R2721","The job result uses a different algebra or gamma from this worksheet.",span);
            const auto& table=document.at("variables");
            if(!table.is_object()||table.size()!=1||!table.contains("job_result")||
               !inertTypedArchive(table["job_result"]))
                fail("R2721","The job archive must contain one inert typed value.",span);
            auto value=decodeWorkspaceValue(table["job_result"],span);
            if(!inertArchivedValue(value))fail("R2721","Only inert typed data can be restored from a job.",span);
            checkMatrixWorkspace(binding,value,span);
            checkFoundationWorkspace(binding,value,span);
            tick(span);
            variables_.emplace(binding,std::move(value));
        } catch(const nlohmann::json::exception&) {
            fail("R2721","Invalid typed job result archive.",span);
        }
    }
