    nlohmann::json taskModelFingerprint(const language::OdeDefinition& model, SourceSpan span) {
        tick(span);
        try {
            // The native generator preserves grouping and immutable algebra tables.
            const auto generated = ode::detail::generate(model);
            return {{"name", model.name}, {"body", ode::detail::sha256(generated.normalized + generated.source)}};
        } catch (const ode::OdeError& error) {
            fail("R2720", "Cannot fingerprint ODE model '" + model.name + "': " + error.what(), span);
        }
    }

    void taskCheckedDependencies(const language::FunctionDefinition& function, nlohmann::json& dependencies,
                                 SourceSpan span, std::size_t depth = 0) {
        if (depth > 16) fail("R2720", "Checkpoint callback dependencies are nested too deeply.", span);
        const auto visitExpression = [&](auto&& self, const language::ExprPtr& expression) -> void {
            if (!expression) return;
            tick(span);
            if((expression->kind==ExprKind::Call&&owningFileOperation(expression->text))||
               (expression->kind==ExprKind::FilesystemCall&&filesystemHasIo(expression->text))||
               (expression->kind==ExprKind::SerializationCall&&serializationHasIo(expression->text)))
                fail("R2720","Read or write files in the checkpoint owner and capture immutable inputs: "+expression->text+".",span);
            if(expression->kind==ExprKind::ObjectFactoryCall||expression->kind==ExprKind::ObjectMethodCall)
                fail("R2720","A checkpointed callback requires materialized inputs and functions with replayable dependencies.",span);
            if (expression->ode && (expression->kind == ExprKind::OdeSolve || expression->type == Type::OdeModel)) {
                const auto key = "ODE model '" + expression->ode->name + "'";
                const auto model = taskModelFingerprint(*expression->ode, span);
                if (dependencies.contains(key) && dependencies.at(key) != model)
                    fail("R2720", "Checkpoint callback has ambiguous bindings for " + key + ".", span);
                dependencies[key] = model;
            }
            if (expression->kind == ExprKind::Lambda && expression->function)
                taskCheckedDependencies(*expression->function, dependencies, span, depth + 1);
            for (const auto& child : expression->children) self(self, child);
        };
        const auto visitStatement = [&](auto&& self, const language::Statement& statement) -> void {
            if (statement.kind == language::StatementKind::Import)
                fail("R2720", "Import helpers in the owning script or worksheet before starting a checkpoint.", span);
            visitExpression(visitExpression, statement.expression);
            for (const auto& argument : statement.arguments) visitExpression(visitExpression, argument);
            for (const auto& child : statement.body) self(self, child);
            for (const auto& child : statement.alternative) self(self, child);
        };
        for (const auto& parameter : function.parameterDefaults) visitExpression(visitExpression, parameter);
        for (const auto& statement : function.body) visitStatement(visitStatement, statement);
    }

    nlohmann::json taskCheckpointValueFingerprint(const Value& value, SourceSpan span, std::size_t depth) {
        using Json = nlohmann::json;
        if (depth > 32) fail("R2720", "Checkpoint values are nested too deeply.", span);
        tick(span);
        if (valueType(value) == Type::Error || valueType(value) == Type::Path)
            fail("R2720", "Checkpoint captures require archivable data. Convert paths and errors to their data fields first.", span);
        if (const auto* callable = std::get_if<FunctionValue>(&value))
            return {{"callable", taskFunctionFingerprint(*callable, span, depth)}};
        if (const auto* model = std::get_if<ModelValue>(&value))
            return {{"ODE model '" + model->definition->name + "'", taskModelFingerprint(*model->definition, span)}};
        if (const auto* record = std::get_if<RecordValue>(&value)) {
            if((*record)->objectClass)fail("R2720", "Checkpoint captures require materialized data. Extract the object's data before launching the checkpoint.",span);
            auto fields = Json::object();
            for (const auto& [name, item] : (*record)->fields)
                fields[name] = taskCheckpointValueFingerprint(item, span, depth + 1);
            return {{"record", std::move(fields)}};
        }
        if (const auto* tuple = std::get_if<TupleValue>(&value)) {
            auto entries = Json::array();
            for (const auto& item : (*tuple)->values)
                entries.push_back(taskCheckpointValueFingerprint(item, span, depth + 1));
            return {{"tuple", std::move(entries)}};
        }
        return encodeWorkspaceValue(value, span);
    }

    nlohmann::json taskFunctionFingerprint(const FunctionValue& function, SourceSpan span, std::size_t depth = 0) {
        using Json = nlohmann::json;
        if(function.definition&&function.definition->extension)
            fail("R2720", "A native extension export must run in the foreground. Checkpoint its data results separately.", span);
        if (!function.builtin.empty()) return {{"builtin", function.builtin}};
        if (depth > 16 || !function.definition || !function.definition->origin || !function.definition->origin->source)
            fail("R2720", "A checkpoint requires a callback with retained source and bounded captures.", span);
        const auto& origin = *function.definition->origin;
        const auto checkedSpan = function.definition->span;
        const std::string_view source = *origin.source;
        if (checkedSpan.offset > source.size() || checkedSpan.length > source.size() - checkedSpan.offset)
            fail("R2720", "A retained callback has an invalid source span.", span);
        Json result = {{"function", function.definition->name}, {"native", function.definition->native},
            {"source", ode::detail::sha256(source.substr(checkedSpan.offset, checkedSpan.length))}, {"captures", Json::object()},
            {"dependencies", Json::object()}};
        taskCheckedDependencies(*function.definition, result["dependencies"], span);
        if (function.captures) for (const auto& [name, item] : function.captures->values) {
            if (hasLiveTaskValue(item)) fail("R2720", "Checkpointed work cannot capture live task resources.", span);
            result["captures"][name] = taskCheckpointValueFingerprint(item, span, depth + 1);
        }
        return result;
    }

    static std::string checkpointDifference(const nlohmann::json& saved, const nlohmann::json& current,
                                            std::string dependency = {}, std::size_t depth = 0) {
        if (depth >= 12 || !current.is_object() || !saved.is_object()) return dependency;
        for (const auto& [key, value] : current.items()) {
            if (saved.contains(key) && saved.at(key) == value) continue;
            const auto path = dependency.empty() ? key : dependency + " / " + key;
            return saved.contains(key) ? checkpointDifference(saved.at(key), value, path, depth + 1) : path;
        }
        return dependency;
    }
    Value runTaskCheckpoint(const Expr& expression,const std::vector<Value>& args) {
        using Json=nlohmann::json;
        const auto span=expression.span;
        if(tasks::holdsGuard())fail("R2702","Cannot checkpoint a batch while holding a mutex guard.",span);
        if(taskNesting_!=0)fail("R2720","An independent checkpoint must be owned by a foreground script or cell.",span);
        const auto config=taskConfiguration(args.size()>3?&args[3]:nullptr,span);
        validateTaskCollectionAxis(expression,config.rows,3);
        const auto inputs=taskItems(args[1],span,config.rows);
        const auto seed=config.explicitSeed?config.seed:Random::defaultSeed;
        auto path=dataPath(std::get<std::string>(args[2]),span);
        if(path.extension()!=".json")fail("R2720","Use an explicit .json file path for a batch checkpoint.",span);
        std::error_code error;
        path=std::filesystem::weakly_canonical(path,error);
        if(error)fail("R2720","Cannot resolve the checkpoint destination: "+error.message(),span);
        auto lockPath=path;
        lockPath+=".lock";
        auto codec=dataOptions();
        codec.maxFileBytes=16u*1024u*1024u;
        const auto callable=args[0];
        Json manifest={{"callback",taskFunctionFingerprint(std::get<FunctionValue>(callable),span)},
            {"algebra",result_.analysis.program.algebraId},{"gamma",context_.gamma()},
            {"gamma_literal",result_.analysis.program.gammaSource},{"language",result_.analysis.program.languageVersion},
            {"seed",std::to_string(seed)},{"stream","splitmix64-mt19937_64-v1"},
            {"inputs",Json::array()},{"data_directory",dataPath(".",span).generic_string()}};
        for(const auto& item:inputs)manifest["inputs"].push_back(encodeWorkspaceValue(item,span));
        const auto manifestHash=ode::detail::sha256(manifest.dump());
        Json records=Json::array();
        for(std::size_t n=0;n<inputs.size();++n)
            records.push_back({{"ordinal",n+1},{"state","pending"}});
        try {
            const dataio::FileLease ownership(lockPath);
            Value checked;
            runTaskScope([&] {
            if(std::filesystem::exists(path)) {
                std::size_t depth=0;
                const auto file=Json::parse(dataio::readBytes(path,codec),[&](int nesting,Json::parse_event_t,Json&){
                    depth=std::max(depth,static_cast<std::size_t>(std::max(nesting,0)));
                    return depth<48;
                });
                if(depth>=48||file.at("format")!="PentarnionBatchCheckpoint")
                    fail("R2720","Invalid batch checkpoint format.",span);
                if(file.at("version")!=2)
                    fail("R2720","This checkpoint predates semantic dependency checking or uses another format version. "
                        "Keep it and choose a new .json path for an intentional rerun.",span);
                const auto& previous=file.at("manifest");
                if(!previous.is_object()||file.at("manifest_hash")!=ode::detail::sha256(previous.dump())||
                   file.at("records_hash")!=ode::detail::sha256(file.at("records").dump())||!file.at("records").is_array())
                    fail("R2720","Batch checkpoint integrity check failed. The original file was preserved.",span);
                if(previous!=manifest)
                    fail("R2720","Checkpoint dependency changed: "+checkpointDifference(previous,manifest)+
                        ". Choose a new .json path for an intentional rerun.",span);
                if(file.at("records").size()!=inputs.size())
                    fail("R2720","Batch checkpoint row count differs from its inputs.",span);
                records=file.at("records");
                for(std::size_t n=0;n<records.size();++n) {
                    const auto state=records[n].at("state").get<std::string>();
                    if(records[n].at("ordinal")!=n+1||
                        (state!="pending"&&state!="completed"&&state!="failed"&&state!="cancelled")||
                        (state=="completed"&&!records[n].contains("result")))
                        fail("R2720","Checkpoint item ordering or result metadata is invalid.",span);
                }
            }
            const auto save=[&](bool afterCancellation=false){
                const Json data={{"format","PentarnionBatchCheckpoint"},{"version",2},
                    {"manifest",manifest},{"manifest_hash",manifestHash},{"records",records},
                    {"records_hash",ode::detail::sha256(records.dump())}};
                auto commitOptions=codec;
                if(afterCancellation)commitOptions.cancellation.reset();
                dataio::writeBytesAtomic(path,data.dump(),commitOptions);
            };
            save();
            auto batch=std::make_shared<ParallelObject>();
            batch->type=Type::TaskBatch;
            batch->schema=expression.schema;
            const auto capture=captureTaskInvocation();
            const auto group=tasks::Scheduler::instance().makeGroup(config.workers);
            const auto& elementSchema=expression.schema->elements.front();
            for(std::size_t n=0;n<inputs.size();) {
                const auto start=n;
                std::vector<std::shared_ptr<ParallelFuture>> window;
                const auto count=batchWindow(config,inputs.size()-n);
                const auto encoded=std::make_shared<std::vector<std::optional<Json>>>(count);
                for(std::size_t j=0;j<count;++j,++n) {
                    std::optional<Value> restored;
                    if(records[n].at("state")=="completed") {
                        auto item=decodeWorkspaceValue(records[n].at("result"),span);
                        if(valueType(item)!=elementSchema.type)fail("R2720","A stored output type differs from the callback signature.",span);
                        restored=convert(item,elementSchema.type,span,elementSchema.schema);
                    }
                    auto item=submitLanguageTask(capture,config,group,taskSeed(seed,n),span,expression.schema,
                        [callable,input=inputs[n],restored,j,encoded,span](Evaluator& child){
                            const auto result=restored?*restored:child.invokeCallable(callable,{input},span);
                            (*encoded)[j]=child.encodeWorkspaceValue(result,span);
                            return result;
                        });
                    window.push_back(item);
                    batch->items.push_back(std::move(item));
                }
                std::exception_ptr interruption;
                try {settleTasks(window,true,span);}catch(...){interruption=std::current_exception();}
                if(interruption)cancelAndDrainTasks(window);
                std::shared_ptr<ParallelFuture> firstFailure;
                for(std::size_t offset=0;offset<window.size();++offset) {
                    const auto& item=window[offset];
                    auto& record=records[start+offset];
                    if(item->task->status()==tasks::Status::Completed) {
                        record["state"]="completed";
                        record["result"]=std::move((*encoded)[offset]).value();
                    } else {
                        record["state"]=taskStatusText(item->task->status());
                        if(!firstFailure)firstFailure=item;
                    }
                }
                save(bool(interruption));
                if(interruption)std::rethrow_exception(interruption);
                if(firstFailure&&!config.collect)(void)readTaskResult(firstFailure,span);
            }
            checked=batch;
            });
            return checked;
        } catch(const dataio::Error& error) {
            fail(options_.cancellation&&options_.cancellation->load()?"R1006":"R2720",error.what(),span);
        } catch(const Json::exception& error) {
            fail("R2720","Invalid checkpoint data: "+std::string(error.what()),span);
        }
    }
    std::vector<Value> associativeParallelScan(const ParallelObject& batch,const Value& combine,
            const Value& initial,bool inclusive,TaskConfiguration config,SourceSpan span) {
        if(batch.items.empty())return {};
        if(hasLiveTaskValue(combine))
            fail("R2701","An associative reducer must be a pure callback without live task captures.",span);
        std::vector<Value> values;
        values.reserve(batch.items.size());
        for(const auto& item:batch.items)values.push_back(awaitTask(item,span));
        const auto capture=captureTaskInvocation();
        const auto group=tasks::Scheduler::instance().makeGroup(config.workers);
        const auto chunks=(values.size()-1)/config.grain+1;
        const auto maximum=tasks::Scheduler::instance().workerCount();
        const auto workers=std::min(chunks,config.workers?std::min(config.workers,maximum):maximum);
        const auto seed=random_.engine();
        const auto lease=retainTaskValues(values,span);
        std::vector<Value> summaries(chunks),offsets(chunks),output(values.size());
        const auto phase=[&](bool writePrefixes) {
            auto next=std::make_shared<std::atomic_size_t>(0);
            std::vector<std::shared_ptr<ParallelFuture>> lanes;
            // The structured scope joins every lane before a worker can outlive these arrays.
            runTaskScope([&] {
                for(std::size_t lane=0;lane<workers;++lane) {
                    lanes.push_back(submitLanguageTask(capture,config,group,taskSeed(seed,lane),span,{},
                        [&,next,writePrefixes](Evaluator& child){
                            (void)lease;
                            for(;;) {
                                const auto block=next->fetch_add(1,std::memory_order_relaxed);
                                if(block>=chunks)return Value(I(0));
                                const auto first=block*config.grain;
                                const auto end=first+std::min(config.grain,values.size()-first);
                                auto prefix=writePrefixes?offsets[block]:values[first];
                                auto index=writePrefixes?first:first+1;
                                for(;index<end;++index) {
                                    child.tick(span);
                                    if(writePrefixes&&!inclusive)output[index]=prefix;
                                    prefix=child.invokeCallable(combine,{prefix,values[index]},span);
                                    if(writePrefixes&&inclusive)output[index]=prefix;
                                }
                                if(!writePrefixes)summaries[block]=std::move(prefix);
                            }
                        }));
                }
                settleTasks(lanes,false,span);
            });
        };
        phase(false);
        offsets.front()=initial;
        for(std::size_t block=1;block<chunks;++block)
            offsets[block]=invokeCallable(combine,{offsets[block-1],summaries[block-1]},span);
        phase(true);
        return output;
    }

    Value runParallelScan(const Expr& expression,const std::vector<Value>& args) {
        const auto span=expression.span;
        const auto batch=checkedTaskObject(args[1],Type::TaskBatch,span);
        bool inclusive=true;
        bool associative=false;
        TaskConfiguration config;
        config.grain=64;
        if(args.size()>3) {
            const auto* fields=recordFields(args[3]);
            if(const auto option=fields->find("mode");option!=fields->end()) {
                const auto mode=std::get<std::string>(option->second);
                if(mode!="inclusive"&&mode!="exclusive")fail("R2701","Unknown scan mode.",span);
                inclusive=mode=="inclusive";
            }
            if(const auto option=fields->find("associative");option!=fields->end()) {
                const auto flag=integer(option->second,span);
                if(flag!=0&&flag!=1)fail("R2701","The associative option must be zero or one.",span);
                associative=flag==1;
            }
            if(const auto option=fields->find("grain");option!=fields->end()) {
                const auto grain=integer(option->second,span);
                if(grain<1||static_cast<std::uint64_t>(grain)>options_.maxParallelRows)
                    fail("R2701","Scan grain is outside the logical row allowance.",span);
                config.grain=static_cast<std::size_t>(grain);
            }
            if(const auto option=fields->find("workers");option!=fields->end()) {
                const auto workers=integer(option->second,span);
                if(workers<0||workers>static_cast<I>(tasks::maximumWorkers))fail("R2701","Workers must be between zero and "+std::to_string(tasks::maximumWorkers)+".",span);
                config.workers=static_cast<std::size_t>(workers);
            }
        }
        std::vector<Value> outputs;
        if(associative)outputs=associativeParallelScan(*batch,args[0],args[2],inclusive,config,span);
        else {
            auto prefix=args[2];
            for(const auto& item:batch->items) {
                if(!inclusive)outputs.push_back(prefix);
                prefix=invokeCallable(args[0],{prefix,awaitTask(item,span)},span);
                if(inclusive)outputs.push_back(prefix);
            }
        }
        if(expression.type==Type::TaskBatch) {
            auto result=std::make_shared<ParallelObject>();
            result->type=Type::TaskBatch;
            result->schema=expression.schema;
            result->items.reserve(outputs.size());
            enableTaskBudget();
            for(auto& value:outputs) {
                auto row=std::make_shared<ParallelFuture>();
                row->row=result->items.size()+1;
                row->rowParent=tasks::currentTaskId();
                row->rowCompletion=row->row;
                row->rowStatus=tasks::Status::Completed;
                row->spawnSpan=span;
                row->inlineOutput.retainedPayload=retainTaskValues(std::span<const Value>(&value,1),span);
                row->inlineOutput.result=std::move(value);
                result->items.push_back(std::move(row));
            }
            return result;
        }
        if(expression.type==Type::Tensor)return exactParallelCollection(expression,outputs);
        if(expression.type==Type::ElementMatrix) {
            auto matrix=std::make_shared<UniversalMatrixData>();
            matrix->algebra=expression.schema->algebra;
            matrix->rows=outputs.size();
            matrix->columns=1;
            if(matrix->rows>options_.maxMatrixCoordinates/matrix->algebra->dimension())
                fail("R1005","The scan result exceeds the coordinate allowance.",span);
            for(const auto& value:outputs) {
                const auto converted=convert(value,Type::Element,span,expression.schema);
                const auto& coordinates=std::get<UniversalElement>(converted).coefficients();
                matrix->values.insert(matrix->values.end(),coordinates.begin(),coordinates.end());
            }
            return UniversalMatrix(matrix);
        }
        auto matrix=newMatrix(outputs.size(),1,expression.type==Type::PentarnionMatrix,span);
        for(const auto& output:outputs)matrix->values.push_back(checkedParallelMatrixEntry(output,span,"Use parscan_exact."));
        return MatrixValue(matrix);
    }
