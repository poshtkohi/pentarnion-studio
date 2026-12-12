    static std::string proofPathText(const std::filesystem::path& path) {
        const auto raw=path.u8string();
        return std::string(raw.begin(),raw.end());
    }

    ordered::VerifyOptions orderedOptions(SourceSpan span) {
        ordered::VerifyOptions limits;
        limits.modules=options_.numericModuleDirectory;
        limits.cancelled=options_.cancellation;
        limits.charge=[this,span](std::size_t count){chargeNumericWork(count,span);};
        return limits;
    }

    static ordered::Json orderedPayload(const Value& value,SourceSpan span) {
        const auto& fields=mlFields(value,span);
        const auto& raw=mlFieldRequired(fields,"payload",span);
        const auto* string=std::get_if<std::string>(&raw);
        if(!string||string->size()>256*1024)fail("R2800","Supply a bounded ordered identity evidence record with a payload.",span);
        return ordered::Json::parse(*string);
    }

    Value orderedEvidence(const ordered::Json& result,SourceSpan span,bool recomputed=true) {
        const auto checked=ordered::readClaim(result);
        const auto& exact=result.at("exact");
        return makeRecord({{"payload",result.dump()},{"claim_id",result.at("claim_id").get<std::string>()},
            {"statement",ordered::wordText(checked)},{"status",exact.at("status").get<std::string>()},
            {"algebra",checked.algebra},{"field",result.at("field").get<std::string>()},
            {"degree",I(checked.degree)},{"basis_tuples",I(exact.at("basis_tuples").get<std::size_t>())},
            {"work",I(exact.at("work").get<std::size_t>())},{"recomputed_here",I(recomputed)},{"reason",exact.at("reason").get<std::string>()},
            {"witness",exact.at("witness").dump()},{"residual",exact.at("residual").dump()}},span);
    }

    dataio::Options orderedFileLimit() const {
        auto limit=dataOptions();
        limit.maxFileBytes=256*1024;
        return limit;
    }

    Value orderedJsonFields(const ordered::Json& fields,SourceSpan span) {
        std::map<std::string,Value> values;
        for(auto it=fields.begin();it!=fields.end();++it) {
            const auto& item=it.value();
            if(item.is_boolean())values.emplace(it.key(),I(item.get<bool>()));
            else if(item.is_number_integer())values.emplace(it.key(),item.get<I>());
            else if(item.is_number_float())values.emplace(it.key(),item.get<double>());
            else if(item.is_string())values.emplace(it.key(),item.get<std::string>());
        }
        return makeRecord(std::move(values),span);
    }

    Value orderedCorpusData(const std::string& target,const std::string& split,SourceSpan span) {
        if(split!="training"&&split!="heldout")fail("R2800","Choose training or heldout for the ranking split.",span);
        const bool held=split=="heldout";
        auto limits=orderedOptions(span);
        limits.expandRepeated=true;
        const auto samples=ordered::corpus(target,held);
        const auto pack=ordered::pack(samples,limits,!held);
        const auto definition=ordered::envelope(samples.front().claim);
        const ordered::Json axes{{"tokens",{"B","N","V"}},{"left",{"B","N","N"}},{"right",{"B","N","N"}},
            {"branches",{"B","N","1"}},{"roots",{"B","1","N"}}};
        const ordered::Json context{{"format","StudioOrderedRankerContext-v1"},{"algebra",target},
            {"basis",definition.at("basis")},{"gamma",definition.at("gamma")},{"field",definition.at("field")},
            {"table_id",definition.at("table_id")},{"vocabulary",{"x","y","z"}},
            {"tree_width",64},{"tree_depth",4},{"feature_axes",axes}};
        const auto vector=[&](const auto& values){return numericResult(values,values.size(),1,1,span);};
        std::map<std::string,Value> fields{
            {"kind",vector(pack.kind)},{"left",vector(pack.left)},{"right",vector(pack.right)},
            {"token",vector(pack.token)},{"offsets",vector(pack.offsets)},{"roots",vector(pack.roots)},
            {"coefficients",vector(pack.coefficients)},{"term_offsets",vector(pack.termOffsets)},
            {"samples",I(samples.size())},{"context",context.dump()}};
        if(!held)fields.emplace("labels",vector(pack.labels));
        return makeRecord(std::move(fields),span);
    }

    Value orderedCompare(const std::vector<Value>& args,SourceSpan span) {
        const auto data=std::get<MatrixValue>(args[1]);
        if(data->pentarnion||(data->rows!=1&&data->columns!=1))
            fail("R2800","Supply the held-out scores as a real row or column vector.",span);
        std::vector<double> scores;
        for(const auto& value:data->values)scores.push_back(value.coefficients()[0]);
        const auto count=integer(args[2],span);
        if(count<1||count>256)fail("R2800","Exact checks need a positive bounded candidate count.",span);
        auto report=ordered::compare(std::get<std::string>(args[0]),scores,static_cast<std::size_t>(count),orderedOptions(span));
        const auto stats=[&](const auto& run){
            auto fields=run.at("counts");
            fields["work"]=run.at("verifier_work");
            fields["basis_tuples"]=run.at("basis_tuples");
            fields["seconds"]=run.at("seconds");
            return orderedJsonFields(fields,span);
        };
        const auto destination=dataPath(std::get<std::string>(args[3]),span);
        dataio::writeBytesAtomic(destination,report.dump(2),orderedFileLimit());
        const auto& ranked=report.at("model").at("checked");
        auto picked=ranked.front();
        for(const auto& candidate:ranked)if(candidate.at("exact").at("status")!="unresolved"){
            picked=candidate;
            break;
        }
        return makeRecord({{"baseline",stats(report.at("baseline"))},{"model",stats(report.at("model"))},
            {"selected",orderedEvidence(picked,span)},{"budget",count},{"path",proofPathText(destination)}},span);
    }

    std::optional<Value> orderedEvidenceCall(const Expr& expression,const std::vector<Value>& args) {
        const auto& name=expression.text;
        if(name!="identity_fixture"&&name!="identity_load"&&name!="identity_save"&&name!="identity_verify"&&
            name!="ranker_data"&&name!="ranker_compare"&&name!="lean_info"&&name!="lean_export"&&name!="lean_check")return {};
        const auto span=expression.span;
        const auto str=[&](std::size_t i)->const std::string&{return std::get<std::string>(args.at(i));};
        try {
            if(name=="ranker_data")return orderedCorpusData(str(0),str(1),span);
            if(name=="ranker_compare")return orderedCompare(args,span);
            if(name=="identity_fixture") {
                auto limits=orderedOptions(span);
                if(str(0)=="A_gamma_v1"&&str(1)=="associator")limits.witness={2,3,3};
                if(str(0)=="quaternion"&&str(1)=="commutator")limits.witness={2,3,1};
                return orderedEvidence(ordered::verify(ordered::fixture(str(0),str(1)),limits),span);
            }
            if(name=="identity_load")
                return orderedEvidence(ordered::Json::parse(dataio::readBytes(dataPath(str(0),span),orderedFileLimit())),span,false);
            if(name=="lean_info")
                return orderedJsonFields(lean::info(lean::bundlePath(detail::nativeModuleDirectory().parent_path()),
                    options_.cancellation),span);
            const auto payload=orderedPayload(args[0],span);
            if(name=="identity_save") {
                (void)ordered::readClaim(payload);
                dataio::writeBytesAtomic(dataPath(str(1),span),payload.dump(2),orderedFileLimit());
                return I(1);
            }
            if(name=="identity_verify") {
                auto limits=orderedOptions(span);
                const auto& named=mlArgsOptions(args,1,span);
                mlOptions(named,{"tuple_limit","expand_repeated"},span);
                limits.tupleLimit=mlCount(named,"tuple_limit",125,0,3125,span);
                limits.expandRepeated=mlCount(named,"expand_repeated",0,0,1,span)!=0;
                return orderedEvidence(ordered::verify(ordered::readClaim(payload),limits),span);
            }
            if(name=="lean_export") {
                const auto proof=lean::render(payload);
                const auto destination=dataPath(str(1),span);
                if(destination.extension()!=".lean")fail("R2800","Give Lean export a .lean destination.",span);
                dataio::writeBytesAtomic(destination,proof.source,orderedFileLimit());
                return makeRecord({{"claim_id",proof.claimId},{"statement",proof.statement},
                    {"polarity",proof.polarity},{"source",proof.source},{"path",proofPathText(destination)},
                    {"replay",std::string("Set LEAN_PATH to tools/lean/proof/lib/lean from the Studio bin directory, then run the private tools/lean/bin/lean executable on the exported source.")}},span);
            }
            const auto& named=mlArgsOptions(args,1,span);
            mlOptions(named,{"timeout","output"},span);
            const auto timeout=mlNumber(named,"timeout",180.0,span);
            if(timeout<=0||timeout>600)fail("R2800","Lean timeout must be in (0,600] seconds.",span);
            const auto result=lean::check(payload,lean::bundlePath(detail::nativeModuleDirectory().parent_path()),
                timeout,options_.cancellation);
            const auto output=mlText(named,"output",{},span);
            if(!output.empty())dataio::writeBytesAtomic(dataPath(output,span),result.dump(2),orderedFileLimit());
            return orderedJsonFields(result,span);
        } catch(const Failure&) {throw;}
          catch(const std::exception& error) {
            if(options_.cancellation&&options_.cancellation->load())fail("R1006","Ordered evidence operation cancelled.",span);
            fail("R2800",error.what(),span);
        }
    }

