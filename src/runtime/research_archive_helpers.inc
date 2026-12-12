    static std::filesystem::path archiveUtf8Path(const std::string& s){return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(s.data()),s.size()));}
    Value archiveInfoValue(const research::archive::Inspection& info,SourceSpan span){return makeRecord({{"format",std::string("PentarnionResearchArchiveInfo")},{"version",I(2)},{"name",info.base.name},{"compatible",I(info.base.compatible)},{"integrity_valid",I(info.base.integrity)},{"scientific_hash",info.scientificHash},{"integrity_hash",info.integrityHash},{"source_hash",info.base.mainHash},{"invocations",I(info.history)},{"calls",I(info.calls)},{"embedded_artifacts",I(info.embedded)},{"history_complete",I(info.historyComplete)},{"calls_complete",I(info.callsComplete)},{"gamma_bound",I(info.gammaBound)}},span);}
    nlohmann::json archiveInvocation(std::string_view source,const detail::ResearchSourceContext& context,
        const std::vector<language::ModuleDependency>& imports,const std::string& initialRandomState) {
        nlohmann::json captured=nlohmann::json::array();
        for(const auto& item:imports)
            captured.push_back({{"source",*item.source},{"sha256",ode::detail::sha256(*item.source)},{"identity",item.identity}});
        return {{"source",source},{"sha256",ode::detail::sha256(source)},{"identity",context.identity},
            {"initial_rng",initialRandomState},{"imports",std::move(captured)},{"source_directory",context.directory},
            {"mode",detail::researchInvocationModeName(context.mode)},
            {"context",{{"algebra",context.algebra},{"gamma",context.gamma},{"gamma_source",context.gammaSource},
                        {"language",context.language}}}};
    }
    nlohmann::json archivePlotMetadata(){nlohmann::json plots=nlohmann::json::array();for(const auto& action:result_.figureActions){nlohmann::json axes=nlohmann::json::array();for(const auto axis:action.axes)axes.push_back(axis);plots.push_back({{"kind",int(action.kind)},{"figure",action.figure},{"dimensions",action.dimensions},{"axes",axes},{"rows",action.rows},{"columns",action.columns},{"subplot",action.subplotIndex},{"text",action.text},{"name",action.name?*action.name:std::string()},{"latex",action.latex},{"algebra",action.algebraId},{"gamma",action.gamma},{"basis_labels",action.basisLabels},{"vectors",action.vectors.size()},{"curves",action.curves.size()},{"mesh_points",action.mesh?action.mesh->points.size():0}});}return plots;}
    std::optional<Value> researchArchiveCall(const Expr& expression,const std::vector<Value>& arguments){
        const auto& name=expression.text;const auto span=expression.span;const std::set<std::string> names{"savearchive","loadarchive","archiveinfo","archiveartifact","migrateexperiment","experimentcatalog","catalogueentry","replayexperiment"};if(!names.contains(name))return {};requireOutsideIterationObserver(span);
        if(arguments.empty()||(!std::holds_alternative<std::string>(arguments[0])&&name!="catalogueentry"))fail("R2054","Research archive/catalogue paths require strings.",span);
        auto fieldsFor=[&](std::size_t index)->const std::map<std::string,Value>*{if(arguments.size()<=index)return nullptr;const auto* fields=recordFields(arguments[index]);if(!fields)fail("R2054","Archive options must be a typed record.",span);return fields;};
        const auto field=[&](const auto* fields,const char* key)->const Value*{if(!fields)return nullptr;const auto it=fields->find(key);return it==fields->end()?nullptr:&it->second;};
        const auto flag=[&](const auto* fields,const char* key){const auto* value=field(fields,key);const I v=value?integer(*value,span):0;if(v<0||v>1)fail("R2054",std::string(key)+" requires integer0/1.",span);return v!=0;};
        const auto selectedText=[&](const auto* fields,const char* key,const std::string& fallback){const auto* value=field(fields,key);return value?experimentText(*value,span):fallback;};
        const auto validate=[&](const auto* fields,const std::set<std::string>& allowed){if(fields)for(const auto& [key,value]:*fields){(void)value;if(!allowed.contains(key))fail("R2054","Unknown archive/catalogue option: "+key,span);}};
        const auto limits=experimentLimits();const auto context=experimentContext();
        try{
            if(name=="catalogueentry"){if(arguments.size()!=2)fail("R2054","Use catalogueentry(catalogue,one_based_index).",span);const auto* fields=recordFields(arguments[0]);if(!fields||!fields->contains("encoded"))fail("R2054","catalogueentry requires the unmodified experimentcatalog result.",span);const auto json=nlohmann::json::parse(experimentText(fields->at("encoded"),span));if(json.value("format",std::string())!="PentarnionExperimentCatalogue")fail("R2054","Invalid experiment catalogue format.",span);const I index=integer(arguments[1],span);const auto& rows=json.at("entries");if(!rows.is_array()||rows.size()>1024||index<1||static_cast<std::size_t>(index)>rows.size())fail("R2054","Catalogue entry index is outside its stored rows.",span);const auto& row=rows[static_cast<std::size_t>(index-1)];return makeRecord({{"path",row.at("path").get<std::string>()},{"name",row.at("name").get<std::string>()},{"version",I(row.at("version"))},{"compatible",I(row.at("compatible").get<bool>())},{"scientific_hash",row.at("scientific_hash").get<std::string>()},{"source_hash",row.at("source_hash").get<std::string>()},{"family",row.at("family").get<std::string>()},{"status",row.at("status").get<std::string>()},{"has_scalar",I(row.at("has_scalar").get<bool>())},{"scalar",row.at("scalar").get<double>()}},span);}
            const auto path=dataPath(experimentText(arguments[0],span),span);
            if(name=="experimentcatalog"){if(arguments.size()>2)fail("R2054","Use experimentcatalog(directory[,options]).",span);const auto* fields=fieldsFor(1);validate(fields,{"recursive","maximum_files","name_contains","family","status","scalar_path","minimum","maximum"});research::archive::CatalogueOptions settings;settings.recursive=flag(fields,"recursive");if(const auto* value=field(fields,"maximum_files")){const I maximum=integer(*value,span);if(maximum<1||maximum>1024)fail("R2054","maximum_files must be1..1024.",span);settings.maximumFiles=static_cast<std::size_t>(maximum);}settings.nameContains=selectedText(fields,"name_contains","");settings.family=selectedText(fields,"family","");settings.status=selectedText(fields,"status","");settings.scalarPath=selectedText(fields,"scalar_path","");if(const auto* value=field(fields,"minimum"))settings.minimum=real(*value,span);if(const auto* value=field(fields,"maximum"))settings.maximum=real(*value,span);if(settings.minimum>settings.maximum)fail("R2054","Catalogue numeric filter interval is reversed.",span);const auto data=research::archive::catalogue(path,settings,context,limits);return makeRecord({{"format",std::string("PentarnionExperimentCatalogue")},{"version",I(1)},{"count",I(data.at("entries").size())},{"invalid_files",I(data.at("errors").size())},{"files_scanned",I(data.at("files_scanned"))},{"bytes_read",I(data.at("bytes_read"))},{"encoded",data.dump()}},span);}
            if(name=="savearchive"){
                if(arguments.size()<2||arguments.size()>3||!recordFields(arguments[1]))fail("R2054","Use savearchive(path,data_record[,options]).",span);
                const auto& statements=result_.analysis.program.statements;
                const bool topLevel=std::any_of(statements.begin(),statements.end(),[&](const auto& statement){
                    return statement.kind==language::StatementKind::Expression && statement.expression &&
                        statement.expression.get()==&expression;
                });
                if(callDepth_||!topLevel)
                    fail("R2054","Use savearchive as its own top-level statement so the replay prefix is a complete program.",span);
                const auto* fields=fieldsFor(2);validate(fields,{"name","settings","workspace","embed_artifacts","overwrite"});research::bundle::Capture capture;capture.context=context;capture.name=selectedText(fields,"name","experiment");capture.payload=encodeWorkspaceValue(arguments[1],span);capture.settings=encodeWorkspaceValue(field(fields,"settings")?*field(fields,"settings"):makeRecord({},span),span);capture.sources.push_back({"main","main",std::string(executedSource_),options_.dataDirectory.string()});std::set<std::string> hashes;for(const auto& dependency:result_.analysis.dependencies){if(!dependency.source)fail("R2054","Archive imports require analyzed source snapshots.",span);const auto hash=ode::detail::sha256(*dependency.source);if(hashes.insert(hash).second)capture.sources.push_back({"import:"+hash,"import",*dependency.source,dependency.identity});}
                research::archive::Extension extra;extra.payload=capture.payload;extra.settings=nlohmann::json{{"user",capture.settings},{"provenance",encodeWorkspaceValue(researchProvenance(span),span)}};extra.workspace=encodeWorkspaceValue(field(fields,"workspace")?*field(fields,"workspace"):makeRecord({},span),span);extra.historyComplete=researchCapture_.historyComplete;extra.callsComplete=researchCapture_.callsComplete;extra.calls=researchCapture_.calls;extra.plots=archivePlotMetadata();for(const auto& prior:researchCapture_.invocations)
                    extra.history.push_back(archiveInvocation(prior.source,prior.context,prior.imports,prior.initialRandomState));
                if(span.offset>executedSource_.size())fail("R2054","Archive current source position exceeds its invocation.",span);
                const auto prefix=executedSource_.substr(0,span.offset);
                const auto remaining=detail::ResearchCapture::maximumSourceBytes-researchCapture_.sourceBytes;
                if(researchCapture_.currentContext && detail::researchInvocationSize(prefix,result_.analysis.dependencies,remaining)) {
                    extra.history.push_back(archiveInvocation(prefix,*researchCapture_.currentContext,
                        result_.analysis.dependencies,researchCapture_.currentInitialRandomState));
                } else extra.historyComplete=false;
                if(const auto* value=field(fields,"embed_artifacts")){const auto* artifacts=recordFields(*value);if(!artifacts||artifacts->size()>64)fail("R2054","embed_artifacts requires at most64 explicit relative files.",span);std::size_t remaining=16*1024*1024;for(const auto& [label,file]:*artifacts){const auto relative=experimentText(file,span);auto allowance=limits;allowance.maximumArtifactBytes=remaining;const auto bytes=research::bundle::artifactBytes(options_.dataDirectory,relative,allowance);if(bytes.size()>remaining)fail("R2054","Embedded artifact allowance exceeded.",span);remaining-=bytes.size();const auto extension=std::filesystem::path(relative).extension().string();std::string platform="data";if(extension==".dll"||extension==".exe")platform="windows-native-opaque";else if(extension==".so")platform="linux-native-opaque";extra.artifacts.push_back({label,relative,bytes,platform});}}
                const auto document=research::archive::build(capture,extra,limits);research::bundle::save(path,document,flag(fields,"overwrite"),limits);return I(0);
            }
            if(name=="migrateexperiment"){if(arguments.size()<2||arguments.size()>3)fail("R2054","Use migrateexperiment(version1_path,new_archive_path[,options(overwrite=0)]).",span);const auto* fields=fieldsFor(2);validate(fields,{"overwrite"});const auto document=research::archive::migrate(research::bundle::read(path,limits),context,limits);research::bundle::save(dataPath(experimentText(arguments[1],span),span),document,flag(fields,"overwrite"),limits);return I(0);}
            const auto document=research::archive::read(path,limits);const auto info=research::archive::inspect(document,context,limits);
            if(name=="archiveinfo"){if(arguments.size()!=1)fail("R2054","archiveinfo takes one path.",span);return archiveInfoValue(info,span);}
            if(name=="archiveartifact"){if(arguments.size()!=2)fail("R2054","archiveartifact(path,label) returns checked bytes as a string; use an explicit file writer to export them.",span);return research::archive::artifact(document,experimentText(arguments[1],span),context,limits);}
            if(name=="loadarchive"){if(arguments.size()<2||arguments.size()>3||!recordFields(arguments[1]))fail("R2054","Use loadarchive(path,typed_template[,options(allow_real_context=0)]).",span);const auto* fields=fieldsFor(2);validate(fields,{"allow_real_context"});const auto value=decodeWorkspaceValue(research::archive::payload(document,context,flag(fields,"allow_real_context"),limits),span);if(!sameDataSchema(arguments[1],value))fail("R2054","Archive typed payload differs from its explicit template.",span);return value;}
            if(name=="replayexperiment")return replayResearchArchive(document,info,arguments.size()>1?fieldsFor(1):nullptr,span);
        }catch(const research::bundle::Error& e){fail(e.status==3?"R1006":e.status==7?"R1005":"R2054",e.what(),span);}catch(const nlohmann::json::exception& e){fail("R2054",std::string("Invalid research archive: ")+e.what(),span);}catch(const std::filesystem::filesystem_error& e){fail("R2054",e.what(),span);}
        fail("R2054","Unsupported research archive operation.",span);
    }
    Value replayResearchArchive(const nlohmann::json& document,const research::archive::Inspection& info,const std::map<std::string,Value>* fields,SourceSpan span){
        if(!info.base.compatible)fail("R2054","Replay requires the archive's exact algebra/language/numerical context.",span);
        const std::set<std::string> allowed{"output_directory","allow_incomplete","max_operations"};if(fields)for(const auto& [key,value]:*fields){(void)value;if(!allowed.contains(key))fail("R2054","Unknown replay option: "+key,span);}const auto option=[&](const char* key)->const Value*{if(!fields)return nullptr;const auto it=fields->find(key);return it==fields->end()?nullptr:&it->second;};const I incomplete=option("allow_incomplete")?integer(*option("allow_incomplete"),span):0;if(incomplete<0||incomplete>1)fail("R2054","allow_incomplete requires integer0/1.",span);if(!info.historyComplete&&!incomplete)fail("R2054","Archive has an incomplete/migrated source history; choose explicit allow_incomplete=1 only for exploratory replay.",span);if(!option("output_directory"))fail("R2054","Explicit replay requires output_directory for its file outputs/cache.",span);static thread_local unsigned replayDepth=0;if(replayDepth)fail("R2054","Nested archived replay is rejected to avoid recursive execution.",span);struct Guard{unsigned& depth;Guard(unsigned& d):depth(d){++depth;}~Guard(){--depth;}}guard(replayDepth);
        auto execution=options_;
        // This explicit isolated replay owns its source snapshots and destination.
        execution.acceptWorksheetExports={};
        execution.consoleInput={};
        execution.consoleInputProgress={};
        execution.encodeWorksheetPlotPreview={};
        execution.worksheetNumericPreviews=false;
        execution.dataDirectory=dataPath(experimentText(*option("output_directory"),span),span);std::filesystem::create_directories(execution.dataDirectory);execution.odeCacheDirectory=execution.dataDirectory/".penta-cache"/"odes";execution.odeProjectLibrary.reset();execution.figureProgress={};execution.consoleProgress={};execution.immediateEffect={};execution.worksheetFigureProgress={};const auto remaining=options_.maxOperations-result_.operations;execution.maxOperations=remaining;if(option("max_operations")){const I bound=integer(*option("max_operations"),span);if(bound<1||static_cast<std::uint64_t>(bound)>remaining)fail("R2054","Replay max_operations must fit the caller's remaining work budget.",span);execution.maxOperations=static_cast<std::size_t>(bound);}const auto replayBudget=execution.maxOperations;
        auto history=document.at("extension").at("history");
        if(history.empty()){
            const auto source=research::bundle::source(document.at("base"),"main",experimentContext(),experimentLimits());
            history.push_back({{"source",source},{"identity","<migrated-main>.p"},{"imports",nlohmann::json::array()}});
        }
        InterpreterSession session;
        if(!history.empty()&&history.front().contains("initial_rng")){
            const auto initial=history.front().at("initial_rng").get<std::string>();
            if(!initial.empty())session.restoreRandomState(initial);
        }
        std::size_t completed=0,totalOperations=0;
        std::string output,variables;
        for(const auto& invocation:history){
            if(options_.cancellation&&options_.cancellation->load())fail("R1006","Research replay cancelled.",span);
            language::AnalysisOptions checked;
            checked.algebraId=info.base.context.algebra;
            checked.gamma=info.base.context.gamma;
            checked.languageVersion=info.base.context.language;
            checked.sourceIdentity=invocation.at("identity").get<std::string>();
            checked.sourceDirectory=archiveUtf8Path(checked.sourceIdentity).parent_path();
            if(invocation.contains("context")){
                const auto& context=invocation.at("context");
                checked.algebraId=context.at("algebra").get<std::string>();
                checked.gamma=context.at("gamma").get<double>();
                checked.gammaSource=context.at("gamma_source").get<std::string>();
                checked.languageVersion=context.at("language").get<std::string>();
                checked.sourceDirectory=archiveUtf8Path(invocation.at("source_directory").get<std::string>());
            }
            const auto imports=invocation.at("imports");
            checked.moduleResolver=[imports](const std::string& requested,const std::filesystem::path& directory)
                ->std::optional<language::ModuleSource>{
                if (requested.ends_with(".pnx.json"))
                    throw std::runtime_error("Extension native binaries are external to research archives and cannot be replayed from them.");
                const auto target=(directory/archiveUtf8Path(requested)).lexically_normal();
                std::optional<language::ModuleSource> fallback;
                for(const auto& item:imports){
                    const auto identity=item.at("identity").get<std::string>();
                    const auto file=archiveUtf8Path(identity);
                    language::ModuleSource source{identity,item.at("source").get<std::string>()};
                    if(file.lexically_normal()==target)return source;
                    if(file.filename()==archiveUtf8Path(requested).filename()){
                        if(fallback)throw std::runtime_error("Ambiguous captured import basename; exact original path was not resolved.");
                        fallback=std::move(source);
                    }
                }
                return fallback;
            };
            execution.maxOperations=replayBudget-totalOperations;
            const auto source=invocation.at("source").get<std::string>();
            const auto mode=invocation.value("mode",completed?std::string("command"):std::string("file"));
            const auto result=mode=="worksheet"?session.runCell(source,checked,execution):
                mode=="command"?session.submit(source,checked,execution):session.runFile(source,checked,execution);
            totalOperations+=result.operations;
            recordCompilation(result.nativeCompilation.compilationWallSeconds);
            for(const auto& line:result.output){
                if(output.size()+line.size()+1>options_.maxOutputBytes)break;
                output+=line+"\n";
            }
            if(!result.ok()){
                std::string message="Archived replay failed at invocation "+std::to_string(completed+1)+". ";
                if(!result.analysis.diagnostics.empty())message+=result.analysis.diagnostics.front().message;
                else if(!result.runtimeDiagnostics.empty())message+=result.runtimeDiagnostics.front().message;
                chargeNumericWork(totalOperations,span);
                fail("R2054",message,span);
            }
            for(const auto& action:result.figureActions){
                if(result_.figureActions.size()>=options_.maxFigureActions)fail("R1005","Replay figure action budget reached.",span);
                result_.figureActions.push_back(action);
            }
            variables.clear();
            for(const auto& value:result.variables)variables+=value.name+" : "+value.type+" = "+value.value+"\n";
            ++completed;
        }
        chargeNumericWork(totalOperations,span);
        return makeRecord({{"format",std::string("PentarnionExperimentReplay")},{"ok",I(1)},
            {"invocations",I(completed)},{"operations",I(totalOperations)},{"source_history_complete",I(info.historyComplete)},
            {"output",output},{"variables",variables},{"workspace_semantics",std::string("isolated fresh session; caller variables unchanged")}},span);
    }

