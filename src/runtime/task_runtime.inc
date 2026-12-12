    struct TaskConfiguration {
        std::size_t workers = 0;
        std::size_t grain = 1;
        std::size_t queueCapacity = 64;
        std::size_t checkpointEvery = 32;
        std::string checkpointPath;
        std::uint64_t seed = 0;
        bool explicitSeed = false;
        bool collect = false;
        bool ordered = false;
        bool rows = false;
        bool collapse = false;
        std::string schedule = "dynamic";
        std::string name;
        tasks::Clock::time_point deadline{};
    };
    struct TaskInvocation {
        ExecutionOptions options;
        std::shared_ptr<TaskWorkBudget> budget;
        std::shared_ptr<JobObservation> observation;
        std::shared_ptr<const std::string> source;
        language::Program context;
        std::string sourceHash;
        detail::ParallelState parallel;
        std::size_t nesting = 0;
        bool independentIteration = false;
    };

    static bool chargeTaskLimit(std::atomic_size_t& counter,std::size_t count,std::size_t maximum) {
        auto previous=counter.load(std::memory_order_relaxed);
        do {
            if(previous>maximum||count>maximum-previous)return false;
        } while(!counter.compare_exchange_weak(previous,previous+count,std::memory_order_relaxed));
        return true;
    }
    void chargeTaskWork(std::size_t count,SourceSpan span) {
        if(result_.operations>options_.maxOperations||count>options_.maxOperations-result_.operations||
           (taskBudget_&&!chargeTaskLimit(taskBudget_->operations,count,options_.maxOperations)))
            fail("R1005","Execution exceeds the configured aggregate operation budget.",span);
        result_.operations+=count;
    }
    std::function<void(std::size_t)> taskNativeWorkCharge(SourceSpan span) const {
        if(!taskBudget_)return {};
        return [budget=taskBudget_,limit=options_.maxNativeOperations,span](std::size_t count) {
            auto previous=budget->nativeOperations.load(std::memory_order_relaxed);
            do {
                if(previous>limit||count>limit-previous)
                    fail("R1005","Execution exceeds the configured aggregate native-operation budget.",span);
            } while(!budget->nativeOperations.compare_exchange_weak(previous,previous+count,std::memory_order_relaxed));
        };
    }
    void chargeTaskOutput(std::size_t count,SourceSpan span) {
        if(taskBudget_&&!chargeTaskLimit(taskBudget_->outputBytes,count,options_.maxOutputBytes))
            fail("R1010","Execution exceeds the configured aggregate task output budget.",span);
    }
    void enableTaskBudget() {
        if(taskBudget_)return;
        taskBudget_=std::make_shared<TaskWorkBudget>();
        taskBudget_->operations.store(result_.operations,std::memory_order_relaxed);
        taskBudget_->outputBytes.store(outputBytes_,std::memory_order_relaxed);
        taskBudget_->odeSolves.store(odeSolves_,std::memory_order_relaxed);
    }
    void chargeTaskOdeSolve(SourceSpan span) {
        const auto limit=options_.maxOdeSolves;
        if(odeSolves_>=limit||(taskBudget_&&!chargeTaskLimit(taskBudget_->odeSolves,1,limit)))
            fail("R1005","Native ODE solve or analysis count exceeds the aggregate request budget.",span);
        ++odeSolves_;
    }
    static std::array<std::size_t,4> parallelLimitCeilings(const ExecutionOptions& options) {
        const ExecutionOptions defaults;
        const auto ceiling=[](std::size_t configured,std::size_t ordinary,std::size_t maximum) {
            return configured==ordinary?maximum:std::min(configured,maximum);
        };
        return {ceiling(options.maxParallelRows,defaults.maxParallelRows,1000000),
                ceiling(options.maxOdeSolves,defaults.maxOdeSolves,100000),
                ceiling(options.maxOperations,defaults.maxOperations,100000000),
                ceiling(options.maxTasks,defaults.maxTasks,65536)};
    }
    void configureParallelLimits(const Value& value,SourceSpan span) {
        if(taskNesting_!=0)fail("R2702","Parallel limits can only be configured by the owning execution.",span);
        const auto* fields=recordFields(value);
        if(!fields)fail("R2701","Parallel limits require an options record.",span);
        auto configure=[&](const Value& field,std::size_t& limit,std::size_t hardLimit) {
            const auto requested=integer(field,span);
            if(requested<1||static_cast<std::uint64_t>(requested)>hardLimit)
                fail("R2701","The parallel limit must be positive and within the host allowance of "+std::to_string(hardLimit)+".",span);
            limit=static_cast<std::size_t>(requested);
        };
        auto settings=options_;
        for(const auto& [key,field]:*fields) {
            if(key=="rows")configure(field,settings.maxParallelRows,programLimitCeilings_[0]);
            else if(key=="solves")configure(field,settings.maxOdeSolves,programLimitCeilings_[1]);
            else if(key=="operations")configure(field,settings.maxOperations,programLimitCeilings_[2]);
            else if(key=="admissions")configure(field,settings.maxTasks,programLimitCeilings_[3]);
            else fail("R2701","Unknown parallel limit: "+key,span);
        }
        options_.maxParallelRows=settings.maxParallelRows;
        options_.maxOdeSolves=settings.maxOdeSolves;
        options_.maxOperations=settings.maxOperations;
        options_.maxTasks=settings.maxTasks;
    }
    std::size_t taskPayloadLimit() const noexcept {
        return std::clamp<std::size_t>(options_.maxMatrixCoordinates,65536,8388608)*16;
    }
    std::shared_ptr<const std::size_t> retainTaskBytes(std::size_t bytes,SourceSpan span,
                                                     const std::shared_ptr<TaskWorkBudget>& scope) {
        if(!scope||bytes==0)return {};
        auto cleanup=[scope](const std::size_t* amount) noexcept {
            scope->retainedBytes.fetch_sub(*amount,std::memory_order_release);
            taskProcessRetainedBytes.fetch_sub(*amount,std::memory_order_relaxed);
            delete amount;
        };
        auto amount=std::make_unique<const std::size_t>(bytes);
        const auto limit=taskPayloadLimit();
        if(!chargeTaskLimit(taskProcessRetainedBytes,bytes,taskProcessPayloadLimit))
            fail("R1005","The process-wide parallel payload quota was reached.",span);
        auto previous=scope->retainedBytes.load(std::memory_order_relaxed);
        do {
            if(previous>limit||bytes>limit-previous) {
                taskProcessRetainedBytes.fetch_sub(bytes,std::memory_order_relaxed);
                fail("R1005","Task inputs, results and communication payloads exceed the retained-data budget.",span);
            }
        } while(!scope->retainedBytes.compare_exchange_weak(previous,previous+bytes,std::memory_order_release));
        const auto retained=previous+bytes;
        auto peak=scope->peakRetainedBytes.load(std::memory_order_relaxed);
        while(peak<retained&&!scope->peakRetainedBytes.compare_exchange_weak(peak,retained,std::memory_order_relaxed)) {}
        return std::shared_ptr<const std::size_t>(amount.release(),std::move(cleanup));
    }
    std::shared_ptr<const std::size_t> retainTaskValues(std::span<const Value> values,SourceSpan span,
                                                     std::shared_ptr<TaskWorkBudget> scope={}) {
        if(!scope)scope=taskBudget_;
        if(!scope||values.empty())return {};
        const auto limit=taskPayloadLimit();
        std::size_t bytes=0;
        for(const auto& item:values)bytes+=taskPayloadBytes(item,span,limit-bytes,0,true);
        return retainTaskBytes(bytes,span,scope);
    }
    void planJobWork(std::size_t count) {
        if(jobObservation_)jobObservation_->workItemsTotal.fetch_add(count,std::memory_order_release);
    }
    void finishJobWork() {
        if(jobObservation_)jobObservation_->workItemsSucceeded.fetch_add(1,std::memory_order_release);
    }
    static std::uint64_t taskSeed(std::uint64_t seed,std::size_t ordinal) noexcept {
        auto state=seed+0x9e3779b97f4a7c15ULL*(static_cast<std::uint64_t>(ordinal)+1);
        state=(state^(state>>30))*0xbf58476d1ce4e5b9ULL;
        state=(state^(state>>27))*0x94d049bb133111ebULL;
        return state^(state>>31);
    }
    tasks::Clock::time_point taskDeadline(const Value& value,SourceSpan span) {
        const double seconds=real(value,span);
        if(!std::isfinite(seconds)||seconds<0||seconds>86400)
            fail("R2701","A task timeout must be between zero and 86400 seconds.",span);
        return tasks::Clock::now()+std::chrono::duration_cast<tasks::Clock::duration>(std::chrono::duration<double>(seconds));
    }
    TaskConfiguration taskConfiguration(const Value* value,SourceSpan span,bool streaming=false) {
        TaskConfiguration config;
        config.workers=parallel_.settings.threads;
        if(!value)return config;
        const auto* fields=recordFields(*value);
        if(!fields)fail("R2701","Parallel options must be an options record.",span);
        for(const auto& [name,option]:*fields) {
            if(name=="workers") {
                const auto workers=integer(option,span);
                if(workers<0||workers>static_cast<I>(tasks::maximumWorkers))fail("R2701","Workers must be between zero and "+std::to_string(tasks::maximumWorkers)+".",span);
                config.workers=static_cast<std::size_t>(workers);
            } else if(name=="grain") {
                const auto grain=integer(option,span);
                if(grain<1||static_cast<std::uint64_t>(grain)>options_.maxParallelRows)
                    fail("R2701","A task grain must be positive and within the task limit.",span);
                config.grain=static_cast<std::size_t>(grain);
            } else if(name=="queue"&&streaming) {
                const auto capacity=integer(option,span);
                if(capacity<1||capacity>4096)fail("R2701","Stream queue capacity must be between one and 4096.",span);
                config.queueCapacity=static_cast<std::size_t>(capacity);
            } else if(name=="ordered"&&streaming) {
                const auto ordered=integer(option,span);
                if(ordered!=0&&ordered!=1)fail("R2701","Stream ordered must be zero or one.",span);
                config.ordered=ordered==1;
            } else if(name=="checkpoint"&&streaming) {
                config.checkpointPath=std::get<std::string>(option);
            } else if(name=="checkpoint_every"&&streaming) {
                const auto cadence=integer(option,span);
                if(cadence<1||cadence>1024)fail("R2701","Checkpoint cadence must be between one and 1024 rows.",span);
                config.checkpointEvery=static_cast<std::size_t>(cadence);
            } else if(name=="timeout"||name=="deadline")config.deadline=taskDeadline(option,span);
            else if(name=="seed") {
                config.explicitSeed=true;
                config.seed=static_cast<std::uint64_t>(integer(option,span));
            } else if(name=="schedule") {
                const auto* schedule=std::get_if<std::string>(&option);
                if(!schedule||(*schedule!="static"&&*schedule!="dynamic"&&*schedule!="guided"))
                    fail("R2701","Choose a static, dynamic or guided schedule.",span);
                config.schedule=*schedule;
            } else if(name=="error") {
                const auto* policy=std::get_if<std::string>(&option);
                if(!policy||(*policy!="stop"&&*policy!="collect"))
                    fail("R2701","Choose the stop or collect error policy.",span);
                config.collect=*policy=="collect";
            } else if(name=="collapse") {
                if(integer(option,span)!=2)fail("R2701","The rectangular collapse option must equal 2.",span);
                config.collapse=true;
            } else if(name=="name")config.name=std::get<std::string>(option);
            else if(name=="axis") {
                const auto* axis=std::get_if<std::string>(&option);
                if(!axis||(*axis!="rows"&&*axis!="vector"))
                    fail("R2701","Choose axis=\"vector\" or axis=\"rows\".",span);
                config.rows=*axis=="rows";
            } else fail("R2701","Unknown parallel option: "+name,span);
        }
        return config;
    }
    std::shared_ptr<const TaskInvocation> captureTaskInvocation(std::shared_ptr<JobObservation> detachedJob={}) {
        enableTaskBudget();
        auto capture=std::make_shared<TaskInvocation>();
        capture->options=options_;
        capture->options.backgroundJobs.reset();
        capture->options.allowFigures=false;
        capture->options.figureProgress={};
        capture->options.consoleProgress={};
        capture->options.immediateEffect={};
        capture->options.consoleInput={};
        capture->options.consoleInputProgress={};
        capture->options.worksheetFigureProgress={};
        capture->options.acceptWorksheetExports={};
        capture->options.encodeWorksheetPlotPreview={};
        capture->options.encodeWorksheetJpeg={};
        if(capture->options.dataDirectory.empty())
            capture->options.dataDirectory=std::filesystem::current_path();
        capture->observation=detachedJob?std::move(detachedJob):jobObservation_;
        capture->budget=capture->observation?capture->observation->budget:taskBudget_;
        capture->source=taskSource_?taskSource_:std::make_shared<const std::string>(executedSource_);
        const auto& program=result_.analysis.program;
        capture->context.algebraId=program.algebraId;
        capture->context.gamma=program.gamma;
        capture->context.gammaSource=program.gammaSource;
        capture->context.languageVersion=program.languageVersion;
        capture->sourceHash=result_.sourceHash;
        capture->parallel=parallel_;
        capture->nesting=taskNesting_+1;
        capture->independentIteration=independentIteration_;
        return capture;
    }
    static void cancelAndDrainTasks(const std::vector<std::shared_ptr<ParallelFuture>>& children) {
        for(const auto& child:children)child->task->cancel();
        for(const auto& child:children)child->task->join();
    }
    template<class Body> void runTaskScope(Body&& body,bool explicitGroup=false) {
        if(tasks::holdsGuard())fail("R2702","A task scope cannot be opened while holding a mutex guard.",currentSpan_);
        std::vector<std::shared_ptr<ParallelFuture>> children;
        std::vector<std::function<void()>> streams;
        struct Restore {
            Evaluator& evaluator;
            std::vector<std::shared_ptr<ParallelFuture>>* previous;
            std::shared_ptr<tasks::Group> previousGroup;
            std::vector<std::function<void()>>* previousStreams;
            ~Restore(){
                evaluator.taskScope_=previous;
                evaluator.taskGroup_=std::move(previousGroup);
                evaluator.parallelStreamScope_=previousStreams;
            }
        } restore{*this,taskScope_,taskGroup_,parallelStreamScope_};
        if(explicitGroup)taskGroup_=tasks::Scheduler::instance().makeGroup(parallel_.settings.threads);
        taskScope_=&children;
        parallelStreamScope_=&streams;
        std::exception_ptr pending;
        bool unwind=false;
        try { body(); }
        catch(const ReturnFlow&) { pending=std::current_exception(); }
        catch(const LoopFlow&) { pending=std::current_exception(); }
        catch(...) { pending=std::current_exception();unwind=true; }
        for(auto stream=streams.rbegin();stream!=streams.rend();++stream)(*stream)();
        if(unwind)cancelAndDrainTasks(children);
        else settleTasks(children,false,currentSpan_);
        if(pending)std::rethrow_exception(pending);
    }
    std::shared_ptr<ParallelFuture> submitLanguageTask(
        const std::shared_ptr<const TaskInvocation>& capture,const TaskConfiguration& configuration,
        const std::shared_ptr<tasks::Group>& group,std::uint64_t seed,SourceSpan span,
        std::shared_ptr<const language::ValueSchema> schema,
        std::function<Value(Evaluator&)> action,std::shared_ptr<BackgroundJobHistory> history={},bool workItem=false) {
        const bool independent=bool(history);
        if(!taskScope_)fail("R2702","A task requires an owning execution scope.",span);
        if(taskNesting_>=std::min<std::size_t>(options_.maxCallDepth,32))
            fail("R1005","The task nesting limit was reached.",span);
        if(!chargeTaskLimit(capture->budget->admissions,1,options_.maxTasks))
            fail("R1005","The aggregate task admission limit was reached.",span);
        auto result=std::make_shared<ParallelFuture>();
        result->schema=std::move(schema);
        if(independent) {
            result->observation=capture->observation;
            result->detachedOutput=std::make_shared<ParallelTaskOutput>();
        }
        result->spawnSpan=span;
        result->name=configuration.name;
        if(independent&&!chargeTaskLimit(taskBudget_->admissions,1,options_.maxTasks))
            fail("R1005","The aggregate task admission limit was reached.",span);
        const auto observationIndex=capture->observation?capture->observation->prepareTask(workItem):0;
        // A detached job runs even after the last language handle is cleared.
        // Its action owns the output slot only for the duration of the work.
        auto work=[weak=std::weak_ptr<ParallelFuture>(result),destination=result->detachedOutput,
                   schema=result->schema,capture,seed,span,history=std::move(history),action=std::move(action)] {
            const auto handle=destination?nullptr:weak.lock();
            if(!destination&&!handle)return;
            auto& payload=destination?*destination:handle->payload();
            auto options=capture->options;
            options.cancellation=tasks::currentCancellation();
            ExecutionResult execution;
            execution.analysis.program=capture->context;
            execution.sourceHash=capture->sourceHash;
            Environment variables;
            Timer timer;
            double compilationSeconds=0;
            Random random;
            random.engine.seed(seed);
            auto parallel=capture->parallel;
            detail::ResearchCapture research{};
            Evaluator child(execution,options,variables,timer,compilationSeconds,random,parallel,research,*capture->source);
            child.taskBudget_=capture->budget;
            child.jobObservation_=capture->observation;
            child.taskSource_=capture->source;
            child.taskNesting_=capture->nesting;
            child.independentIteration_=capture->independentIteration;
            child.runTaskScope([&]{payload.result=action(child);});
            payload.retainedPayload=child.retainTaskValues(std::span<const Value>(&*payload.result,1),span);
            payload.output=std::move(execution.outputEvents);
            if(history) {
                const auto bytes=payload.retainedPayload?*payload.retainedPayload:0;
                const Value* archiveValue=&*payload.result;
                std::optional<Value> mlReport;
                if(const auto* record=std::get_if<RecordValue>(archiveValue);record){
                    const auto& fields=(*record)->fields;
                    if(const auto it=fields.find("model");it!=fields.end()&&std::holds_alternative<MlModelValue>(it->second)){
                        std::map<std::string,Value> summary;
                        for(const auto* key:{"checkpoint","steps","epochs","final_loss","validation_loss","training_metrics","validation_metrics"})
                            if(const auto item=fields.find(key);item!=fields.end())summary.emplace(key,item->second);
                        mlReport=child.makeRecord(std::move(summary),span);
                        archiveValue=&*mlReport;
                    }
                }
                try {
                    if(mlReport||bytes<=maxArchivedJobResultBytes*4) {
                        auto summary=valueText(*archiveValue);
                        if(summary.size()<=4096)history->summary=std::move(summary);
                    }
                    if(history->summary.empty())
                        history->summary="Completed result exceeds the history preview limit.";
                    const bool hasResult=!schema||schema->elements.empty()||schema->elements.front().type!=Type::Void;
                    if(hasResult&&(mlReport||bytes<=maxArchivedJobResultBytes*4)) {
                        auto archiveOptions=options;
                        archiveOptions.maxOperations=std::min<std::size_t>(options.maxOperations,maxArchivedJobResultBytes);
                        ExecutionResult archiveResult;
                        archiveResult.analysis.program=capture->context;
                        Evaluator codec(archiveResult,archiveOptions,variables,timer,compilationSeconds,random,parallel,research,*capture->source);
                        auto encoded=codec.encodeArchivedJobResult(*archiveValue,span);
                        if(encoded) {
                            auto reservation=child.retainTaskBytes(encoded->size(),span,capture->budget);
                            history->archive=std::make_shared<ArchivedBackgroundResult>(
                                ArchivedBackgroundResult{std::move(encoded),std::move(reservation)});
                        }
                    }
                } catch(const std::exception&) {
                    // The typed value remains available from the live future if it cannot be archived.
                }
            }
        };
        tasks::Options configurationOptions;
        if(!independent)configurationOptions.cancellation=options_.cancellation;
        configurationOptions.inheritCancellation=!independent;
        configurationOptions.workers=configuration.workers;
        configurationOptions.deadline=configuration.deadline;
        configurationOptions.group=group?group:independent?nullptr:taskGroup_;
        if(!independent)taskScope_->push_back(result);
        try { result->task=tasks::Scheduler::instance().submit(std::move(work),std::move(configurationOptions)); }
        catch(const std::exception& error) {
            if(!independent)taskScope_->pop_back();
            fail("R2702",error.what(),span);
        }
        if(capture->observation)capture->observation->registerTask(observationIndex,result->task);
        return result;
    }
    void mergeTaskOutput(ParallelFuture& future) {
        if(future.parent()!=tasks::currentTaskId()||future.outputEmitted.exchange(true))return;
        for(const auto& event:future.payload().output) {
            result_.output.push_back(outputEventLine(event));
            result_.outputEvents.push_back(event);
        }
    }
    Value readTaskResult(const std::shared_ptr<ParallelFuture>& future,SourceSpan span) {
        future->observed.store(true);
        const auto label=std::string(future->task?"Task ":"Row ")+std::to_string(future->id());
        switch(future->status()) {
        case tasks::Status::Completed:
            mergeTaskOutput(*future);
            if(const auto& value=future->payload().result)return *value;
            fail("R2702","A completed task has no result.",span);
        case tasks::Status::Failed:
            try {
                if(const auto error=future->failure())std::rethrow_exception(error);
                fail("R2702","A failed task has no diagnostic.",span);
            } catch(const Failure& error) {
                Failure failure(error.code,label+
                    " (parent "+std::to_string(future->parent())+", submitted at byte "+
                    std::to_string(future->spawnSpan.offset)+"): "+error.what(),span);
                failure.frames=error.frames;
                throw failure;
            } catch(const std::exception& error) {
                fail("R2702",label+": "+error.what(),span);
            }
        case tasks::Status::Cancelled:
            if(tasks::cancellationRequested()||(options_.cancellation&&options_.cancellation->load()))
                fail("R1006","Execution cancelled.",span);
            fail("R2703",label+" was cancelled.",span);
        default:fail("R2702","A task result was accessed before completion.",span);
        }
    }
    Value awaitTask(const std::shared_ptr<ParallelFuture>& future,SourceSpan span,tasks::Clock::time_point deadline={}) {
        if(tasks::holdsGuard())fail("R2702","Cannot await a task while holding a mutex guard.",span);
        if(!future->task)return readTaskResult(future,span);
        if(future->task->id()==tasks::currentTaskId())fail("R2702","A task cannot await itself.",span);
        tasks::WaitStatus state;
        try { state=future->task->wait(deadline); }
        catch(const std::logic_error& error){fail("R2702",error.what(),span);}
        if(state==tasks::WaitStatus::Timeout)fail("R2704","The wait timed out; the task has not been cancelled.",span);
        if(state==tasks::WaitStatus::Cancelled)fail("R1006","Execution cancelled while waiting for a task.",span);
        return readTaskResult(future,span);
    }
    static bool fatalTaskFailure(const std::exception_ptr& failure) {
        if(!failure)return true;
        try { std::rethrow_exception(failure); }
        catch(const Failure& error) {
            return error.code=="R1005"||error.code=="R1010"||error.code=="R1999";
        }
        catch(const std::bad_alloc&) { return true; }
        catch(const std::exception&) { return false; }
        catch(...) { return true; }
    }
    static tasks::WaitStatus waitForObservedTask(const std::shared_ptr<JobObservation>& observation,
            std::atomic_uint64_t JobObservation::*metric,const std::function<bool()>& ready,
            const tasks::Cancellation& cancellation={}) {
        if(!observation||ready())return tasks::waitUntil(ready,cancellation);
        const auto started=tasks::Clock::now();
        const auto status=tasks::waitUntil(ready,cancellation);
        const auto nanos=std::chrono::duration_cast<std::chrono::nanoseconds>(tasks::Clock::now()-started).count();
        (observation.get()->*metric).fetch_add(static_cast<std::uint64_t>(nanos),std::memory_order_relaxed);
        return status;
    }
    void settleTasks(const std::vector<std::shared_ptr<ParallelFuture>>& children,bool collect,SourceSpan span) {
        if(children.empty())return;
        std::shared_ptr<ParallelFuture> firstError;
        const auto wait=waitForObservedTask(jobObservation_,&JobObservation::taskWaitNanos,[&]{
            bool allDone=true;
            for(const auto& child:children) {
                if(!child->task->done()) { allDone=false;continue; }
                if(!child->observed.load()&&child->task->status()!=tasks::Status::Completed&&
                   (!collect||(child->status()==tasks::Status::Failed&&fatalTaskFailure(child->failure())))) {
                    if(!firstError||child->task->completion()<firstError->task->completion())firstError=child;
                }
            }
            return firstError||allDone;
        },options_.cancellation);
        if(firstError||wait==tasks::WaitStatus::Cancelled)cancelAndDrainTasks(children);
        if(wait==tasks::WaitStatus::Cancelled)fail("R1006","Execution cancelled while joining a task scope.",span);
        if(firstError)(void)readTaskResult(firstError,span);
        for(const auto& child:children) {
            if(collect)child->observed.store(true);
            if(child->task->status()==tasks::Status::Completed)mergeTaskOutput(*child);
        }
    }
    ParallelValue checkedTaskObject(const Value& value,Type expected,SourceSpan span) {
        const auto* object=std::get_if<ParallelValue>(&value);
        if(!object||(*object)->type!=expected)fail("R2701","The task handle has the wrong type.",span);
        return *object;
    }
    std::size_t taskIndex(const Value& value,std::size_t count,SourceSpan span) {
        const I index=integer(value,span);
        if(index<1||static_cast<std::uint64_t>(index)>count)fail("R2701","The parallel item index is out of range.",span);
        return static_cast<std::size_t>(index-1);
    }
    Value taskInformation(const ParallelFuture& future,SourceSpan span,bool background=false) {
        std::string code,message;
        if(future.status()==tasks::Status::Failed&&future.failure()) {
            try { std::rethrow_exception(future.failure()); }
            catch(const Failure& error) { code=error.code;message=error.what(); }
            catch(const std::exception& error) { code="R2702";message=error.what(); }
        }
        std::map<std::string,Value> fields{{"id",I(future.id())},{"parent",I(future.parent())},
            {"state",std::string(taskStatusText(future.status()))},{"name",future.name},
            {"cancel_requested",I((future.task&&future.task->cancellationRequested())||future.cancelRequested.load())},
            {"completion",I(future.completion())},{"error_code",code},{"error_message",message}};
        if(background) {
            const auto report=future.observation?future.observation->snapshot():BackgroundJobTelemetry{};
            fields.emplace("metrics_available",I(bool(future.observation)));
            fields.emplace("operations",I(report.operations));
            fields.emplace("native_work",I(report.nativeOperations));
            fields.emplace("tasks_queued",I(report.tasksQueued));
            fields.emplace("tasks_running",I(report.tasksRunning));
            fields.emplace("tasks_waiting",I(report.tasksWaiting));
            fields.emplace("work_items_total",I(report.workItemsTotal));
            fields.emplace("work_items_succeeded",I(report.workItemsSucceeded));
            fields.emplace("work_items_failed",I(report.workItemsFailed));
            fields.emplace("work_items_cancelled",I(report.workItemsCancelled));
            fields.emplace("result_queue_depth",I(report.resultQueueDepth));
            fields.emplace("result_queue_high_water",I(report.resultQueueHighWater));
            fields.emplace("workers_requested",I(report.workersRequested));
            fields.emplace("workers_granted",I(report.workersGranted));
            fields.emplace("workers_active",I(report.workersActive));
            fields.emplace("workers_peak",I(report.workersPeak));
            fields.emplace("task_wait_seconds",report.taskWaitSeconds);
            fields.emplace("result_queue_wait_seconds",report.resultQueueWaitSeconds);
            fields.emplace("retained_bytes",I(report.retainedBytes));
            fields.emplace("peak_retained_bytes",I(report.peakRetainedBytes));
        }
        return makeRecord(std::move(fields),span);
    }

    std::vector<Value> taskItems(const Value& input,SourceSpan span,bool rows) {
        std::vector<Value> items;
        const auto append=[&](Value value) {
            if(items.size()>=options_.maxParallelRows)fail("R1005","The batch item limit was reached.",span);
            tick(span);
            items.push_back(std::move(value));
        };
        if(const auto* range=std::get_if<IntegerRange>(&input)) {
            if(rows)fail("R2701","Matrix row batching requires a matrix.",span);
            I item=range->start;
            while(range->step>0?item<=range->stop:item>=range->stop) {
                append(item);
                if(range->step>0&&item>std::numeric_limits<I>::max()-range->step)break;
                if(range->step<0&&item<std::numeric_limits<I>::min()-range->step)break;
                item+=range->step;
            }
            return items;
        }
        const auto materialized=rangeMatrix(input,span);
        if(const auto* tensor=std::get_if<TensorValue>(&materialized)) {
            if(rows)fail("R2701","The vector axis enumerates tensor cells in column-major order.",span);
            for(std::size_t n=0;n<(*tensor)->elements();++n)append(tensorEntry(**tensor,n,span));
            return items;
        }
        if(const auto* tuple=std::get_if<TupleValue>(&materialized)) {
            if(rows)fail("R2701","Matrix row batching requires a matrix.",span);
            for(const auto& item:(*tuple)->values)append(item);
            return items;
        }
        if(const auto* matrix=std::get_if<MatrixValue>(&materialized)) {
            const auto& data=**matrix;
            if(rows) {
                for(std::size_t row=0;row<data.rows;++row) {
                    auto item=newMatrix(1,data.columns,data.pentarnion,span);
                    const auto start=data.values.begin()+static_cast<std::ptrdiff_t>(row*data.columns);
                    item->values.assign(start,start+static_cast<std::ptrdiff_t>(data.columns));
                    chargeNumericWork(data.columns,span);
                    append(MatrixValue(item));
                }
            } else {
                if(data.rows>1&&data.columns>1)fail("R2701","Choose the rows axis to map over a matrix.",span);
                for(const auto& item:data.values) {
                    const auto scalar=item.coefficients()[0];
                    append(data.pentarnion?Value(item):data.logical?Value(I(scalar!=0)):Value(scalar));
                }
            }
            return items;
        }
        if(const auto* matrix=std::get_if<UniversalMatrix>(&materialized)) {
            const auto& data=**matrix;
            const auto width=data.algebra->dimension();
            if(rows) {
                for(std::size_t row=0;row<data.rows;++row) {
                    auto value=std::make_shared<UniversalMatrixData>();
                    value->algebra=data.algebra;
                    value->rows=1;
                    value->columns=data.columns;
                    const auto stride=data.columns*width;
                    const auto start=data.values.begin()+static_cast<std::ptrdiff_t>(row*stride);
                    value->values.assign(start,start+static_cast<std::ptrdiff_t>(stride));
                    chargeNumericWork(stride,span);
                    append(UniversalMatrix(value));
                }
            } else {
                if(data.rows>1&&data.columns>1)fail("R2701","Choose the rows axis to map over a matrix.",span);
                for(std::size_t n=0;n<data.rows*data.columns;++n) {
                    const auto start=data.values.begin()+static_cast<std::ptrdiff_t>(n*width);
                    append(UniversalElement(data.algebra,std::vector<double>(start,start+static_cast<std::ptrdiff_t>(width))));
                }
            }
            return items;
        }
        fail("R2701","Parallel work requires a finite range, vector, tuple or matrix row adapter.",span);
    }
    std::size_t batchWindow(const TaskConfiguration& config,std::size_t remaining) {
        const auto count=tasks::Scheduler::instance().workerCount();
        const auto workers=config.workers?std::min(config.workers,count):count;
        const auto maximum=std::min<std::size_t>(256,std::max<std::size_t>(64,workers));
        const auto grain=std::min(config.grain,maximum);
        if(config.schedule=="static")return std::min(remaining,std::min(maximum,workers*grain));
        if(config.schedule=="guided")return std::min(remaining,std::min(maximum,std::max(workers*grain,remaining/4)));
        return std::min(remaining,std::min(maximum,workers*std::max(grain,std::size_t(2))));
    }
    void validateTaskCollectionAxis(const Expr& expression, bool rows, std::size_t option) {
        if ((expression.taskCollectionAxes & (rows ? 2u : 1u)) != 0) return;
        const auto span = option < expression.children.size() ? expression.children[option]->span : expression.span;
        fail("R2701", "The options record selects an axis incompatible with the input and callback. "
             "Use axis=\"vector\" for scalar items or axis=\"rows\" for 1-by-N matrices.", span);
    }
    struct ParallelInput {
        std::optional<IntegerRange> range;
        std::vector<Value> items;
        std::size_t count=0;
        Value at(std::size_t index) const {
            if(!range)return items[index];
            const auto value=static_cast<std::uint64_t>(range->start)+
                static_cast<std::uint64_t>(range->step)*index;
            return std::bit_cast<I>(value);
        }
    };
    ParallelInput parallelInput(const Value& input,SourceSpan span,bool rows) {
        ParallelInput result;
        if(const auto* range=std::get_if<IntegerRange>(&input);range&&!rows) {
            result.range=*range;
            const auto [first,step,last]=*range;
            if(step>0?first>last:first<last)return result;
            const auto low=static_cast<std::uint64_t>(step>0?first:last);
            const auto high=static_cast<std::uint64_t>(step>0?last:first);
            const auto stride=step>0?static_cast<std::uint64_t>(step):0-static_cast<std::uint64_t>(step);
            const auto quotient=(high-low)/stride;
            if(quotient>=options_.maxParallelRows)fail("R1005","The logical parallel row limit was reached.",span);
            result.count=static_cast<std::size_t>(quotient+1);
            return result;
        }
        result.items=taskItems(input,span,rows);
        result.count=result.items.size();
        return result;
    }
    struct ParallelChunks {
        ParallelChunks(TaskConfiguration selected,std::size_t count,std::size_t workers)
            : config(std::move(selected)),count(count),workers(workers) {}
        bool acquire(std::size_t lane,std::size_t& begin,std::size_t& end) {
            if(config.schedule=="static") {
                const auto final=count*(lane+1)/workers;
                if(end>=final)return false;
                begin=end;
                end=begin+std::min(config.grain,final-begin);
            } else {
                begin=cursor.load(std::memory_order_relaxed);
                do {
                    if(begin>=count)return false;
                    const auto left=count-begin;
                    const auto grain=config.schedule=="guided"?
                        std::max(config.grain,left/(2*workers)):config.grain;
                    end=begin+std::min(left,grain);
                } while(!cursor.compare_exchange_weak(begin,end,std::memory_order_relaxed));
            }
            return true;
        }
        const TaskConfiguration config;
        const std::size_t count,workers;
        std::atomic_size_t cursor{0};
    };

    struct ParallelRowProgress {
        std::shared_ptr<JobObservation> job;
        std::shared_ptr<tasks::Group> group;
        std::shared_ptr<TaskWorkBudget> budget;
        std::size_t requested=0,admissions=0;
        tasks::Clock::time_point started=tasks::Clock::now(),ended{};

        ParallelMeasurements measurements() const {
            return {group?tasks::Scheduler::instance().groupActivity(*group):tasks::GroupActivity{},requested,admissions,
                budget?budget->retainedBytes.load(std::memory_order_relaxed):0,
                budget?budget->peakRetainedBytes.load(std::memory_order_relaxed):0,
                std::chrono::duration<double>((ended==tasks::Clock::time_point{}?tasks::Clock::now():ended)-started).count()};
        }
        std::size_t total=0;
        std::atomic_size_t finished{0};
        std::atomic_bool stopping{false};
        void complete(bool failed) {
            if(failed&&job)job->workItemsFailed.fetch_add(1,std::memory_order_relaxed);
            finished.fetch_add(1,std::memory_order_relaxed);
        }
        void finish() {
            if(ended==tasks::Clock::time_point{})ended=tasks::Clock::now();
            if(job&&total)job->workItemsCancelled.fetch_add(total-finished.load(std::memory_order_relaxed),std::memory_order_relaxed);
            total=0;
        }
    };

    void resetParallelRow(const TaskInvocation& invocation) {
        timer_={};
        compilationSeconds_=0;
        outputBytes_=0;
        parallel_=invocation.parallel;
        result_.nativeCompilation={};
    }

    using PublishParallelRow=std::function<void(std::shared_ptr<ParallelFuture>)>;
    using AdmitParallelRow=std::function<bool(std::size_t)>;

    std::vector<std::shared_ptr<ParallelFuture>> launchParallelLanes(
            const Expr& expression,const Value& callable,std::shared_ptr<const ParallelInput> input,
            const TaskConfiguration& config,PublishParallelRow publish,
            const std::shared_ptr<ParallelRowProgress>& progress,
            std::shared_ptr<const std::vector<bool>> committed={},bool live=false,AdmitParallelRow admit={}) {
        const auto span=expression.span;
        if(hasLiveTaskValue(callable,true))fail("R2710","Parallel callbacks cannot capture a mutex guard.",span);
        if(!input->count)return {};
        progress->job=jobObservation_;
        progress->total=committed?static_cast<std::size_t>(std::count(committed->begin(),committed->end(),false)):input->count;
        planJobWork(progress->total);
        if(!progress->total)return {};
        const auto capture=captureTaskInvocation();
        const auto group=tasks::Scheduler::instance().makeGroup(config.workers);
        progress->group=group;
        progress->budget=capture->budget;
        progress->requested=config.workers;
        if(jobObservation_)jobObservation_->recordWorkerGroup(group,config.workers);
        const auto workers=std::min(input->count,tasks::Scheduler::instance().groupActivity(*group).workers);
        progress->admissions=workers;
        const auto baseSeed=config.explicitSeed?config.seed:random_.engine();
        const auto inputLease=retainTaskValues(input->items,span);
        const auto callableLease=retainTaskValues(std::span<const Value>(&callable,1),span);
        const auto owner=tasks::currentTaskId();
        const auto chunks=std::make_shared<ParallelChunks>(config,input->count,workers);
        const auto completion=std::make_shared<std::atomic_uint64_t>(0);
        std::vector<std::shared_ptr<ParallelFuture>> lanes;
        lanes.reserve(workers);
        for(std::size_t lane=0;lane<workers;++lane) {
            lanes.push_back(submitLanguageTask(capture,config,group,taskSeed(baseSeed,lane),span,{},
                [=](Evaluator& child) {
                    (void)inputLease;
                    (void)callableLease;
                    std::size_t first=0,last=input->count*lane/workers;
                    while(chunks->acquire(lane,first,last)) {
                        if(tasks::cancellationRequested())fail("R1006","Execution cancelled.",span);
                        for(;first<last;++first) {
                            if(progress->stopping.load(std::memory_order_acquire))return Value(I(0));
                            if(committed&&(*committed)[first])continue;
                            if(admit&&!admit(first+1))return Value(I(0));
                            child.tick(span);
                            auto row=std::make_shared<ParallelFuture>();
                            row->row=first+1;
                            row->rowParent=owner;
                            row->name=config.name;
                            row->spawnSpan=span;
                            child.random_.engine.seed(taskSeed(baseSeed,first));
                            child.resetParallelRow(*capture);
                            std::exception_ptr failure;
                            try {
                                child.runTaskScope([&]{
                                    row->inlineOutput.result=child.invokeCallable(callable,{input->at(first)},span);
                                });
                                auto& payload=row->inlineOutput;
                                payload.retainedPayload=child.retainTaskValues(std::span<const Value>(&*payload.result,1),span);
                            } catch(...) { failure=std::current_exception(); }
                            if(failure) {
                                if(tasks::cancellationRequested())std::rethrow_exception(failure);
                                progress->complete(true);
                                if((!config.collect&&!live)||fatalTaskFailure(failure))std::rethrow_exception(failure);
                                row->inlineOutput.result.reset();
                                row->rowFailure=std::move(failure);
                                row->rowStatus=tasks::Status::Failed;
                            } else {
                                row->rowStatus=tasks::Status::Completed;
                                progress->complete(false);
                                child.finishJobWork();
                            }
                            row->rowCompletion=completion->fetch_add(1,std::memory_order_relaxed)+1;
                            row->inlineOutput.output=std::exchange(child.result_.outputEvents,{});
                            child.result_.output.clear();
                            const bool stop=row->rowStatus==tasks::Status::Failed&&!config.collect;
                            if(stop)progress->stopping.store(true,std::memory_order_release);
                            publish(std::move(row));
                            if(stop)return Value(I(0));
                        }
                    }
                    return Value(I(0));
                }));
        }
        return lanes;
    }

#include "task_stream_checkpoint.inc"

    struct ParallelStream {
        std::shared_ptr<StreamCheckpoint> checkpoint;
        std::shared_ptr<ParallelRowProgress> progress=std::make_shared<ParallelRowProgress>();
        std::size_t rows=0,restored=0,queueHighWater=0,received=0;
        std::mutex mutex;
        std::deque<std::shared_ptr<ParallelFuture>> ready;
        std::shared_ptr<ParallelFuture> terminalError;
        std::vector<std::shared_ptr<ParallelFuture>> lanes;
        std::shared_ptr<JobObservation> observation;
        std::size_t capacity=0;
        std::size_t nextRow=1,window=0;
        std::shared_ptr<const std::vector<bool>> committed;
        std::uint64_t completion=0;
        tasks::TaskId owner=0;
        bool closed=false,terminalPublished=false,ordered=false,stopOnError=false;

        void skipCommitted() {
            while(committed&&nextRow<=rows&&(*committed)[nextRow-1])++nextRow;
        }
        auto readyForOwner() {
            if(!ordered)return ready.begin();
            return std::find_if(ready.begin(),ready.end(),[this](const auto& row){return row->row==nextRow;});
        }
        bool canPublish(std::size_t row) {
            if(ready.size()>=capacity)return false;
            // Reserve one slot for the head of the window until it arrives.
            return !ordered||row==nextRow||ready.size()+1<capacity||readyForOwner()!=ready.end();
        }
    };

    static void stopParallelStreamLanes(ParallelStream& stream) {
        for(const auto& lane:stream.lanes)lane->observed.store(true);
        for(const auto& lane:stream.lanes)if(!lane->task->done())lane->task->cancel();
        for(const auto& lane:stream.lanes)lane->task->join();
        stream.lanes.clear();
        stream.progress->finish();
    }

    static void closeParallelStream(const std::shared_ptr<ParallelStream>& stream) {
        {
            std::lock_guard guard(stream->mutex);
            if(stream->closed)return;
            stream->closed=true;
            if(stream->observation)stream->observation->resultQueueDepth.fetch_sub(stream->ready.size(),std::memory_order_relaxed);
            stream->ready.clear();
            stream->terminalError.reset();
        }
        tasks::notify();
        stopParallelStreamLanes(*stream);
        stream->checkpoint.reset();
    }

    Value startParallelStream(const Expr& expression,const std::vector<Value>& args) {
        const auto span=expression.span;
        if(!parallelStreamScope_||tasks::holdsGuard())
            fail("R2702","A parallel stream requires an owning scope without a mutex guard.",span);
        auto config=taskConfiguration(args.size()>2?&args[2]:nullptr,span,true);
        if(!config.checkpointPath.empty()&&!config.explicitSeed) {
            config.explicitSeed=true;
            config.seed=Random::defaultSeed;
        }
        validateTaskCollectionAxis(expression,config.rows,2);
        const auto input=std::make_shared<const ParallelInput>(parallelInput(args[1],span,config.rows));
        auto stream=std::make_shared<ParallelStream>();
        stream->observation=jobObservation_;
        stream->capacity=config.queueCapacity;
        stream->ordered=config.ordered;
        stream->stopOnError=!config.collect;
        stream->owner=tasks::currentOwnerId();
        stream->rows=input->count;
        std::shared_ptr<const std::vector<bool>> committed;
        if(!config.checkpointPath.empty()) {
            stream->checkpoint=beginStreamCheckpoint(args[1],*input,args[0],config.checkpointPath,config,span);
            stream->restored=stream->checkpoint->restored;
            committed=std::make_shared<const std::vector<bool>>(std::move(stream->checkpoint->committed));
        }
        AdmitParallelRow admit;
        if(stream->ordered) {
            const auto workers=tasks::Scheduler::instance().workerCount();
            stream->window=stream->capacity+(config.workers?std::min(config.workers,workers):workers);
            stream->committed=committed;
            stream->skipCommitted();
            admit=[stream,span](std::size_t row) {
                if(waitForObservedTask(stream->observation,&JobObservation::resultQueueWaitNanos,[&] {
                    std::lock_guard guard(stream->mutex);
                    return stream->closed||row<stream->nextRow+stream->window;
                })!=tasks::WaitStatus::Ready)fail("R1006","Ordered parallel publication cancelled.",span);
                std::lock_guard guard(stream->mutex);
                return !stream->closed;
            };
        }
        parallelStreamScope_->emplace_back([stream]{closeParallelStream(stream);});
        // An ordered stream reports failures at their input position. Providers
        // must let earlier rows finish before the owner can stop on that error.
        if(stream->ordered)config.collect=true;
        stream->lanes=launchParallelLanes(expression,args[0],input,config,[stream,span](auto row) {
            if(!stream->ordered&&stream->stopOnError&&row->status()==tasks::Status::Failed) {
                {
                    std::lock_guard guard(stream->mutex);
                    if(!stream->closed&&!stream->terminalPublished) {
                        stream->terminalPublished=true;
                        row->rowCompletion=++stream->completion;
                        stream->terminalError=std::move(row);
                    }
                }
                tasks::notify();
                return;
            }
            for(;;) {
                {
                    std::lock_guard guard(stream->mutex);
                    if(stream->closed||stream->progress->stopping.load(std::memory_order_acquire))return;
                    if(stream->canPublish(row->row)) {
                        row->rowCompletion=++stream->completion;
                        stream->ready.push_back(std::move(row));
                        stream->queueHighWater=std::max(stream->queueHighWater,stream->ready.size());
                        if(stream->observation) {
                            stream->observation->resultQueueDepth.fetch_add(1,std::memory_order_relaxed);
                            auto& high=stream->observation->resultQueueHighWater;
                            auto previous=high.load(std::memory_order_relaxed);
                            while(previous<stream->ready.size()&&!high.compare_exchange_weak(previous,stream->ready.size())) {}
                        }
                        break;
                    }
                }
                if(waitForObservedTask(stream->observation,&JobObservation::resultQueueWaitNanos,[&]{
                    std::lock_guard guard(stream->mutex);
                    return stream->closed||stream->progress->stopping.load(std::memory_order_acquire)||
                        stream->canPublish(row->row);
                })!=tasks::WaitStatus::Ready)fail("R1006","Parallel publication cancelled.",span);
            }
            tasks::notify();
        },stream->progress,std::move(committed),true,std::move(admit));
        return resourceValue(expression.schema,std::move(stream));
    }

    std::map<std::string,Value> parallelMeasurementFields(std::size_t rows,const ParallelMeasurements& measured) {
        return {{"rows",I(rows)},{"workers_requested",I(measured.requested)},{"workers_granted",I(measured.workers.workers)},
            {"workers_active",I(measured.workers.active)},{"workers_peak",I(measured.workers.peak)},
            {"admissions",I(measured.admissions)},{"retained_bytes",I(measured.retained)},
            {"peak_retained_bytes",I(measured.peakRetained)},{"elapsed",measured.elapsed}};
    }

    Value parallelStreamCall(const Expr& expression,const std::vector<Value>& args) {
        const auto span=expression.span;
        const auto stream=taskResource<ParallelStream>(args[0],"stream",span);
        if(stream->owner!=tasks::currentOwnerId()||tasks::holdsGuard())
            fail("R2702","Only the stream owner may receive or close results without a held guard.",span);
        if(expression.text=="parclose") {
            if(stream->checkpoint)commitStreamCheckpoint(*stream->checkpoint,span);
            closeParallelStream(stream);
            return I(0);
        }
        if(expression.text=="parstreaminfo") {
            auto fields=parallelMeasurementFields(stream->rows,stream->progress->measurements());
            {
                std::lock_guard guard(stream->mutex);
                fields.insert({{"restored",I(stream->restored)},{"queued",I(stream->ready.size())},
                    {"capacity",I(stream->capacity)},{"queue_high_water",I(stream->queueHighWater)},
                    {"received",I(stream->received)}});
            }
            return makeRecord(std::move(fields),span);
        }
        tasks::Clock::time_point deadline;
        if(args.size()>1) {
            const auto* options=recordFields(args[1]);
            if(options->size()>1||(!options->empty()&&!options->contains("timeout")))
                fail("R2701","Only timeout is accepted by parreceive.",span);
            if(options->contains("timeout"))deadline=taskDeadline(options->at("timeout"),span);
        }
        const auto failed=[&]{
            return std::any_of(stream->lanes.begin(),stream->lanes.end(),[](const auto& lane){
                return lane->status()==tasks::Status::Failed;
            });
        };
        const auto wait=tasks::waitUntil([&]{
            {
                std::lock_guard guard(stream->mutex);
                if(stream->closed||stream->readyForOwner()!=stream->ready.end()||stream->terminalError)return true;
            }
            return failed()||std::all_of(stream->lanes.begin(),stream->lanes.end(),
                [](const auto& lane){return lane->task->done();});
        },options_.cancellation,deadline);
        std::shared_ptr<ParallelFuture> row;
        std::string state="exhausted",code,message;
        if(wait==tasks::WaitStatus::Ready) {
            if(failed())settleTasks(stream->lanes,false,span);
            bool terminal=false;
            {
                std::lock_guard guard(stream->mutex);
                terminal=bool(stream->terminalError);
                const auto next=stream->readyForOwner();
                if(next!=stream->ready.end()) {
                    row=std::move(*next);
                    stream->ready.erase(next);
                    if(stream->ordered) {
                        ++stream->nextRow;
                        stream->skipCommitted();
                    }
                    if(stream->observation)stream->observation->resultQueueDepth.fetch_sub(1,std::memory_order_relaxed);
                } else row=std::exchange(stream->terminalError,{});
                if(row)++stream->received;
            }
            if(terminal)stopParallelStreamLanes(*stream);
            if(row) {
                tasks::notify();
                state=taskStatusText(row->status());
                mergeTaskOutput(*row);
                if(row->failure()) {
                    try {std::rethrow_exception(row->failure());}
                    catch(const Failure& failure){code=failure.code;message=failure.what();}
                    catch(const std::exception& failure){code="R2702";message=failure.what();}
                }
            } else if(std::any_of(stream->lanes.begin(),stream->lanes.end(),[](const auto& lane){
                return lane->status()==tasks::Status::Cancelled;
            }))state="cancelled";
        } else state=wait==tasks::WaitStatus::Timeout?"timeout":"cancelled";
        std::map<std::string,Value> fields{{"state",state},{"row",I(row?row->row:0)},
            {"completion",I(row?row->rowCompletion:0)},{"error_code",std::move(code)},{"error_message",std::move(message)}};
        if(row&&row->inlineOutput.result) {
            auto& value=*row->inlineOutput.result;
            if(stream->checkpoint) {
                auto& checkpoint=*stream->checkpoint;
                nlohmann::json entry={{"row",row->row},{"value",encodeWorkspaceValue(value,span)}};
                const auto bytes=entry.dump().size()+1;
                if(bytes>StreamCheckpoint::maximumBufferedBytes)
                    fail("R2720","A checkpoint row exceeds the segment allowance. Return a compact summary.",span);
                if(bytes>StreamCheckpoint::maximumBufferedBytes-checkpoint.bufferedBytes)
                    commitStreamCheckpoint(checkpoint,span);
                checkpoint.buffer.push_back(std::move(entry));
                checkpoint.bufferedBytes+=bytes;
                if(checkpoint.buffer.size()>=checkpoint.cadence)commitStreamCheckpoint(checkpoint,span);
            }
            fields.emplace("value",std::move(value));
        }
        if(state=="exhausted"||(state=="failed"&&stream->ordered&&stream->stopOnError)) {
            if(stream->checkpoint)commitStreamCheckpoint(*stream->checkpoint,span);
            closeParallelStream(stream);
        }
        return makeRecord(std::move(fields),span);
    }

    std::shared_ptr<ParallelObject> runParallelMap(const Expr& expression,const std::vector<Value>& args) {
        const auto span=expression.span;
        if(tasks::holdsGuard())fail("R2702","Cannot begin a parallel batch while holding a mutex guard.",span);
        const auto config=taskConfiguration(args.size()>2?&args[2]:nullptr,span);
        validateTaskCollectionAxis(expression,config.rows,2);
        const auto input=std::make_shared<const ParallelInput>(parallelInput(args.at(1),span,config.rows));
        auto result=std::make_shared<ParallelObject>();
        result->type=Type::TaskBatch;
        result->schema=expression.schema;
        result->items.resize(input->count);
        const auto progress=std::make_shared<ParallelRowProgress>();
        std::exception_ptr error;
        try {
            runTaskScope([&] {
                const auto lanes=launchParallelLanes(expression,args.at(0),input,config,[result](auto row) {
                    const auto index=row->row-1;
                    result->items[index]=std::move(row);
                },progress);
                settleTasks(lanes,false,span);
            });
        } catch(...) { error=std::current_exception(); }
        progress->finish();
        if(error)std::rethrow_exception(error);
        result->measurements=progress->measurements();
        for(const auto& row:result->items)if(row)mergeTaskOutput(*row);
        return result;
    }
    P checkedParallelMatrixEntry(const Value& value,SourceSpan span,std::string_view alternative) {
        if(const auto* number=std::get_if<I>(&value)) {
            const auto bits=static_cast<std::uint64_t>(*number);
            const auto magnitude=*number<0?std::uint64_t(0)-bits:bits;
            if(std::bit_width(magnitude)>53&&std::countr_zero(magnitude)<static_cast<int>(std::bit_width(magnitude))-53)
                fail("R2701","A parallel result would lose integer precision in a real matrix. "+std::string(alternative),span);
        }
        return element(value,span);
    }
    Value exactParallelCollection(const Expr& expression,std::span<const Value> values) {
        const auto span=expression.span;
        const auto type=expression.schema->tensorEntryType;
        if(!language::precisionScalarType(type)) {
            const auto algebra=expression.schema->algebra;
            const auto gamma=type==Type::Pentarnion&&!values.empty()?std::get<P>(values.front()).context().gamma():context_.gamma();
            const auto width=language::coordinateWidth(type,expression.schema);
            const std::vector<std::size_t> shape{values.size()};
            (void)checkedTensorCount(shape,width,span);
            std::vector<double> coordinates;
            coordinates.reserve(width*values.size());
            for(const auto& value:values) {
                const auto cell=tensorEntryCoordinates(value,type,algebra,gamma,span);
                coordinates.insert(coordinates.end(),cell.begin(),cell.end());
            }
            return tensorValue(type,algebra,gamma,shape,std::move(coordinates),span);
        }
        std::vector<SymbolicValue> cells;
        cells.reserve(values.size());
        for(const auto& value:values) {
            if(const auto* entry=std::get_if<SymbolicValue>(&value);entry&&(*entry)->type==type)
                cells.push_back(*entry);
            else cells.push_back(exactPrecisionScalar(workflowLiftValue(value,span),type,span));
        }
        return precisionTensorValue(type,{values.size()},std::move(cells),span);
    }
    Value parallelBatchValues(const Expr& expression,const ParallelObject& batch) {
        const auto span=expression.span;
        if(expression.type==Type::ElementMatrix) {
            auto matrix=std::make_shared<UniversalMatrixData>();
            matrix->algebra=batch.schema->elements.front().schema->algebra;
            matrix->rows=batch.items.size();
            matrix->columns=1;
            if(matrix->rows>options_.maxMatrixCoordinates/matrix->algebra->dimension())
                fail("R1005","The mapped algebra array exceeds the coordinate allowance.",span);
            for(const auto& item:batch.items) {
                const auto result=awaitTask(item,span);
                const auto converted=convert(result,Type::Element,span,batch.schema->elements.front().schema);
                const auto& element=std::get<UniversalElement>(converted);
                matrix->values.insert(matrix->values.end(),element.coefficients().begin(),element.coefficients().end());
            }
            return UniversalMatrix(matrix);
        }
        auto matrix=newMatrix(batch.items.size(),1,expression.type==Type::PentarnionMatrix,span);
        for(const auto& item:batch.items)matrix->values.push_back(checkedParallelMatrixEntry(awaitTask(item,span),span,"Use parvalues_exact or parat."));
        return MatrixValue(matrix);
    }

    void runParallelFor(const language::Statement& statement) {
        const auto span=statement.span;
        if(tasks::holdsGuard())fail("R2702","Cannot begin a parallel loop while holding a mutex guard.",span);
        const auto source=evaluate(*statement.expression);
        const auto option=statement.arguments.empty()?std::optional<Value>{}:evaluate(*statement.arguments.front());
        auto configuration=taskConfiguration(option?&*option:nullptr,span);
        if(configuration.collect||configuration.rows)fail("R2701","A parallel loop requires complete disjoint outputs and a range or vector.",span);
        const auto items=taskItems(source,span,false);
        if(configuration.collapse!=(statement.text=="collapsed"))
            fail("R2705","Rectangular collapse needs checked independent ranges in the source.",span);
        const auto* inner=configuration.collapse?&statement.body.front():nullptr;
        if(items.empty())return;
        std::shared_ptr<const std::vector<Value>> innerInputs;
        if(inner)innerInputs=std::make_shared<const std::vector<Value>>(taskItems(evaluate(*inner->expression),inner->span,false));
        const auto innerCount=innerInputs?innerInputs->size():1;
        if(innerCount==0)return;
        if(items.size()>options_.maxParallelRows/innerCount)
            fail("R1005","The collapsed rectangular iteration space exceeds the configured item budget.",span);
        const auto itemCount=items.size()*innerCount;
        planJobWork(itemCount);
        auto writes=std::make_shared<ParallelWriteTargets>();
        std::unordered_set<const void*> allocations;
        if(!statement.names.empty()) {
            std::unordered_set<I> indices;
            for(const auto& item:items) {
                const auto* index=std::get_if<I>(&item);
                if(!index||!indices.insert(*index).second)
                    fail("R2705","Disjoint parallel writes require distinct integer iterations.",span);
            }
        }
        std::vector<Value> outputBackings;
        for(const auto& name:statement.names) {
            const auto& old=variables_.at(name);
            const auto* matrix=std::get_if<MatrixValue>(&old);
            const auto* qualified=std::get_if<UniversalMatrix>(&old);
            const auto* tensor=std::get_if<TensorValue>(&old);
            const void* address=matrix?static_cast<const void*>(matrix->get()):
                qualified?static_cast<const void*>(qualified->get()):tensor?static_cast<const void*>(tensor->get()):nullptr;
            if(!address||!allocations.insert(address).second)
                fail("R2705","Parallel output names must use distinct matrix or tensor allocations: "+name,span);
            outputBackings.push_back(old);
        }
        const auto capture=captureTaskInvocation();
        const auto outputLease=retainTaskValues(outputBackings,span);
        for(const auto& name:statement.names) {
            const auto& old=variables_.at(name);
            if(const auto* matrix=std::get_if<MatrixValue>(&old))
                writes->matrices.emplace(name,std::make_shared<Matrix>(**matrix));
            else if(const auto* matrix=std::get_if<UniversalMatrix>(&old))
                writes->extended.emplace(name,std::make_shared<UniversalMatrixData>(**matrix));
            else writes->extended.emplace(name,std::make_shared<TensorData>(*std::get<TensorValue>(old)));
        }
        const auto group=tasks::Scheduler::instance().makeGroup(configuration.workers);
        const auto environment=std::make_shared<const Environment>(variables_);
        const auto baseSeed=configuration.explicitSeed?configuration.seed:random_.engine();
        const auto body=std::make_shared<const std::vector<language::Statement>>(inner?inner->body:statement.body);
        const auto iterator=statement.name;
        const auto innerIterator=inner?inner->name:std::string{};
        std::vector<std::shared_ptr<ParallelFuture>> children;
        const auto inputs=std::make_shared<const std::vector<Value>>(items);
        if(jobObservation_)jobObservation_->recordWorkerGroup(group,configuration.workers);
        const auto workers=std::min(itemCount,tasks::Scheduler::instance().groupActivity(*group).workers);
        const auto chunks=std::make_shared<ParallelChunks>(configuration,itemCount,workers);
        runTaskScope([&] {
            for(std::size_t lane=0;lane<workers;++lane) {
                children.push_back(submitLanguageTask(capture,configuration,group,taskSeed(baseSeed,lane),span,{},
                    [=](Evaluator& child) {
                        (void)outputLease;
                        std::size_t first=0,end=itemCount*lane/workers;
                        while(chunks->acquire(lane,first,end)) {
                            for(auto ordinal=first;ordinal<end;++ordinal) {
                                child.tick(span);
                                child.random_.engine.seed(taskSeed(baseSeed,ordinal));
                                child.resetParallelRow(*capture);
                                child.variables_=*environment;
                                child.variables_.insert_or_assign(iterator,(*inputs)[ordinal/innerCount]);
                                if(innerInputs)child.variables_.insert_or_assign(innerIterator,(*innerInputs)[ordinal%innerCount]);
                                child.taskWrites_=writes;
                                child.independentIteration_=true;
                                try {child.runTaskScope([&]{child.runStatements(*body);});}
                                catch(const LoopFlow& flow) {
                                    if(!flow.continuing)fail("R2705","Break cannot exit a parallel loop.",span);
                                }
                                child.finishJobWork();
                            }
                        }
                        return Value(I(0));
                    }));
            }
            settleTasks(children,false,span);
        });
        std::map<std::string,Value> outputs;
        for(const auto& [name,data]:writes->matrices)outputs.emplace(name,MatrixValue(data));
        for(const auto& [name,data]:writes->extended) {
            if(const auto* tensor=std::get_if<std::shared_ptr<TensorData>>(&data))
                outputs.emplace(name,completeTensorWrite(*tensor,span));
            else outputs.emplace(name,UniversalMatrix(std::get<std::shared_ptr<UniversalMatrixData>>(data)));
        }
        for(const auto& [name,data]:outputs) {
            checkMatrixWorkspace(name,data,span);
            checkFoundationWorkspace(name,data,span);
        }
        for(auto& [name,data]:outputs)variables_.insert_or_assign(name,std::move(data));
    }
    bool writeParallelElement(const language::Statement& statement) {
        if(!taskWrites_||statement.text!="parallel_disjoint")return false;
        const auto found=taskWrites_->matrices.find(statement.name);
        if(found!=taskWrites_->matrices.end()) {
            writeIndexInto(*found->second,statement.arguments,*statement.expression,statement.span,0);
            return true;
        }
        const auto target=taskWrites_->extended.find(statement.name);
        if(target==taskWrites_->extended.end())return false;
        if(const auto* tensor=std::get_if<std::shared_ptr<TensorData>>(&target->second))
            tensorWriteInto(**tensor,
                statement.arguments,*statement.expression,statement.span,0);
        else universalArrayWriteInto(*std::get<std::shared_ptr<UniversalMatrixData>>(target->second),
                statement.arguments,*statement.expression,statement.span,0);
        return true;
    }
    Value runParallelFold(const Expr& expression,const std::vector<Value>& args) {
        const auto span=expression.span;
        const auto batch=checkedTaskObject(args[1],Type::TaskBatch,span);
        std::string mode="ordered";
        bool reorder=false;
        if(args.size()>3) {
            const auto* options=recordFields(args[3]);
            if(const auto chosen=options->find("mode");chosen!=options->end())mode=std::get<std::string>(chosen->second);
            if(const auto chosen=options->find("reorder");chosen!=options->end()) {
                const auto allowed=integer(chosen->second,span);
                if(allowed!=0&&allowed!=1)fail("R2701","The reorder option must be zero or one.",span);
                reorder=allowed==1;
            }
        }
        if(mode!="ordered"&&mode!="ordered_right"&&mode!="fixed_tree"&&mode!="fast")
            fail("R2701","Unknown reduction mode.",span);
        if(mode=="fast"&&!reorder)fail("R2701","Fast reduction requires reorder=1 to authorize regrouping and permutation.",span);
        auto result=args[2];
        if(mode=="ordered") {
            for(const auto& item:batch->items)result=invokeCallable(args[0],{result,awaitTask(item,span)},span);
            return result;
        }
        if(mode=="ordered_right") {
            for(auto item=batch->items.rbegin();item!=batch->items.rend();++item)
                result=invokeCallable(args[0],{awaitTask(*item,span),result},span);
            return result;
        }
        if(tasks::holdsGuard())fail("R2702","Cannot begin a tree reduction while holding a mutex guard.",span);
        auto items=batch->items;
        if(mode=="fast")std::sort(items.begin(),items.end(),[](const auto& a,const auto& b){
            return a->completion()<b->completion();
        });
        std::vector<Value> values{std::move(result)};
        for(const auto& item:items)values.push_back(awaitTask(item,span));
        const auto run=captureTaskInvocation();
        const auto config=taskConfiguration(nullptr,span);
        const auto group=tasks::Scheduler::instance().makeGroup(config.workers);
        const auto baseSeed=random_.engine();
        std::size_t ordinal=0;
        while(values.size()>1) {
            std::vector<Value> next;
            const auto pairs=values.size()/2;
            for(std::size_t n=0;n<pairs;) {
                std::vector<std::shared_ptr<ParallelFuture>> level;
                const auto take=std::min<std::size_t>(pairs-n,64);
                for(std::size_t i=0;i<take;++i,++n) {
                    level.push_back(submitLanguageTask(run,config,group,taskSeed(baseSeed,ordinal++),span,{},
                        [callable=args[0],left=values[2*n],right=values[2*n+1],span](Evaluator& child){
                            return child.invokeCallable(callable,{left,right},span);
                        }));
                }
                settleTasks(level,false,span);
                for(const auto& item:level)next.push_back(readTaskResult(item,span));
            }
            if(values.size()%2)next.push_back(std::move(values.back()));
            values=std::move(next);
        }
        return values.front();
    }
    Value runParallelFilter(const Expr& expression,const std::vector<Value>& args) {
        const auto span=expression.span;
        const auto config=taskConfiguration(args.size()>2?&args[2]:nullptr,span);
        validateTaskCollectionAxis(expression,config.rows,2);
        const auto inputs=taskItems(args[1],span,config.rows);
        const auto results=runParallelMap(expression,args);
        std::vector<Value> selected;
        for(std::size_t n=0;n<inputs.size();++n)
            if(integer(readTaskResult(results->items[n],span),span))selected.push_back(inputs[n]);
        if(expression.type==Type::Tensor)return exactParallelCollection(expression,selected);
        if(expression.type==Type::ElementMatrix) {
            const auto& input=*std::get<UniversalMatrix>(args[1]);
            auto result=std::make_shared<UniversalMatrixData>();
            result->algebra=input.algebra;
            result->columns=config.rows?input.columns:1;
            result->rows=selected.size();
            for(const auto& item:selected) {
                const auto& data=config.rows?std::get<UniversalMatrix>(item)->values:std::get<UniversalElement>(item).coefficients();
                result->values.insert(result->values.end(),data.begin(),data.end());
            }
            return UniversalMatrix(result);
        }
        const bool pentarnion=expression.type==Type::PentarnionMatrix;
        const auto columns=config.rows?std::get<MatrixValue>(args[1])->columns:std::size_t(1);
        auto result=newMatrix(selected.size(),columns,pentarnion,span);
        result->logical=expression.type==Type::LogicalMatrix;
        for(const auto& item:selected) {
            if(config.rows) {
                const auto& data=std::get<MatrixValue>(item)->values;
                result->values.insert(result->values.end(),data.begin(),data.end());
            } else result->values.push_back(checkedParallelMatrixEntry(item,span,"Use parmap and parat to keep the input as an integer."));
        }
        return MatrixValue(result);
    }
    std::optional<Value> taskCall(const Expr& expression,const std::vector<Value>& args) {
        const auto& name=expression.text;
        const auto span=expression.span;
        if(independentIteration_&&(name=="spawn"||name=="task_then"||name=="background"||
            name=="await"||name=="await_all"||name=="await_any"||name=="send"||name=="receive"||
            name=="condition_wait"||name=="event_wait"||name=="barrier"||name=="team_run"||
            name=="with_lock"||name=="with_permit"||name=="parmap_async"||name=="parreceive"||name=="parclose"))
            fail("R2705","Communicating or externally synchronized work belongs in a task group outside parfor.",span);
        if(name=="spawn"||name=="task_then"||name=="background") {
            const bool dependent=name=="task_then";
            const bool background=name=="background";
            if(background&&!stagedJobs_)fail("R2702","Only a session owner can submit a background job.",span);
            const bool detached=background&&bool(options_.backgroundJobs);
            if(detached&&stagedJobs_->entries.size()>=32)fail("R1005","This request already submitted 32 background jobs.",span);
            if(background&&tasks::holdsGuard())fail("R2702","Release mutex guards before submitting a background job.",span);
            const auto callable=args.at(dependent?1:0);
            const auto predecessor=dependent?checkedTaskObject(args[0],Type::Future,span)->future:std::shared_ptr<ParallelFuture>{};
            auto config=taskConfiguration(dependent&&args.size()>2?&args[2]:nullptr,span);
            if(config.name.empty()) {
                const auto& function=std::get<FunctionValue>(callable);
                config.name=function.definition?function.definition->name:function.builtin;
            }
            const std::vector<Value> forwarded=dependent?std::vector<Value>{}:std::vector<Value>(args.begin()+1,args.end());
            if(hasLiveTaskValue(callable,true)||std::any_of(forwarded.begin(),forwarded.end(),
                [&](const auto& arg){return hasLiveTaskValue(arg,true);}))
                fail("R2710","A task cannot capture or receive another task's mutex guard.",span);
            auto result=std::make_shared<ParallelObject>();
            result->type=background?Type::BackgroundJob:Type::Future;
            result->schema=expression.schema;
            const auto seed=config.explicitSeed?config.seed:random_.engine();
            std::shared_ptr<StagedBackgroundJobs::Entry> entry;
            if(detached) {
                entry=std::make_shared<StagedBackgroundJobs::Entry>();
                entry->history=std::make_shared<BackgroundJobHistory>();
                auto& history=*entry->history;
                history.origin=options_.backgroundOrigin;
                history.observation=std::make_shared<JobObservation>();
                history.start=tasks::Clock::now();
                const auto capacity=tasks::Scheduler::instance().workerCount();
                history.workers=config.workers?std::min(config.workers,capacity):capacity;
                history.sourceHash=result_.sourceHash;
                const auto& function=std::get<FunctionValue>(callable).definition;
                if(function&&function->origin)history.sourceIdentity=function->origin->identity;
                stagedJobs_->entries.push_back(entry);
            }
            const auto capture=captureTaskInvocation(entry?entry->history->observation:nullptr);
            const auto inputLease=retainTaskValues(forwarded,span,capture->budget);
            std::shared_ptr<const std::size_t> callableLease;
            if(capture->observation)
                callableLease=retainTaskValues(std::span<const Value>(&callable,1),span,capture->budget);
            const bool voidPredecessor=predecessor&&predecessor->schema&&!predecessor->schema->elements.empty()&&
                 predecessor->schema->elements.front().type==Type::Void;
            result->future=submitLanguageTask(capture,config,{},taskSeed(seed,0),span,expression.schema,
                [callable,predecessor,voidPredecessor,forwarded,span,inputLease,callableLease](Evaluator& child) {
                    (void)callableLease;
                    (void)inputLease;
                    if(predecessor) {
                        const auto value=child.awaitTask(predecessor,span);
                        return child.invokeCallable(callable,voidPredecessor?std::vector<Value>{}:std::vector<Value>{value},span);
                    }
                    return child.invokeCallable(callable,forwarded,span);
                },entry?entry->history:nullptr);
            if(entry) {
                entry->handle=result->future;
                entry->task=result->future->task;
            }
            return result;
        }
        if(name=="await"||name=="cancel"||name=="taskinfo") {
            const auto type=valueType(args.at(0));
            if(type!=Type::Future&&type!=Type::BackgroundJob)fail("R2701","Use a future or a background job.",span);
            const auto future=checkedTaskObject(args.at(0),type,span)->future;
            if(name=="taskinfo")return taskInformation(*future,span,type==Type::BackgroundJob);
            if(name=="cancel") {
                if(future->task->done())return I(0);
                future->cancelRequested.store(true);
                future->observed.store(true);
                future->task->cancel();
                return I(1);
            }
            const auto configuration=taskConfiguration(args.size()>1?&args[1]:nullptr,span);
            return awaitTask(future,span,configuration.deadline);
        }
        if(name=="await_all") {
            std::vector<Value> output;
            for(const auto& item:args)output.push_back(awaitTask(checkedTaskObject(item,Type::Future,span)->future,span));
            return makeTuple(std::move(output),span);
        }
        if(name=="await_any") {
            std::vector<std::shared_ptr<ParallelFuture>> futures;
            for(const auto& item:args)futures.push_back(checkedTaskObject(item,Type::Future,span)->future);
            if(tasks::holdsGuard())fail("R2702","Cannot await tasks while holding a mutex guard.",span);
            const auto wait=tasks::waitUntil([&]{
                return std::any_of(futures.begin(),futures.end(),[](const auto& item){return item->task->done();});
            },options_.cancellation);
            if(wait==tasks::WaitStatus::Cancelled)fail("R1006","Execution cancelled while waiting for any task.",span);
            std::size_t first=0;
            std::uint64_t sequence=0;
            for(std::size_t i=0;i<futures.size();++i) {
                const auto completed=futures[i]->task->completion();
                if(completed&&(!sequence||completed<sequence)){sequence=completed;first=i;}
            }
            return I(first+1);
        }
        if(name=="parlimits") {
            if(!args.empty()){configureParallelLimits(args.front(),span);return I(0);}
            return makeRecord({{"rows",I(options_.maxParallelRows)},{"solves",I(options_.maxOdeSolves)},
                {"operations",I(options_.maxOperations)},{"admissions",I(options_.maxTasks)},
                {"native_work",I(options_.maxNativeOperations)},{"output_bytes",I(options_.maxOutputBytes)},
                {"matrix_coordinates",I(options_.maxMatrixCoordinates)},{"solution_coordinates",I(options_.maxSolutionCoordinates)},
                {"retained_solution_coordinates",I(options_.maxRetainedSolutionCoordinates)}},span);
        }
        if(name=="parmap_async")return startParallelStream(expression,args);
        if(name=="parreceive"||name=="parclose"||name=="parstreaminfo")return parallelStreamCall(expression,args);
        if(name=="parmap")return runParallelMap(expression,args);
        if(name=="parfold")return runParallelFold(expression,args);
        if(name=="parfilter"||name=="parfilter_exact")return runParallelFilter(expression,args);
        if(name=="parcheckpoint")return runTaskCheckpoint(expression,args);
        if(name=="parscan"||name=="parscan_exact"||name=="parscan_batch")return runParallelScan(expression,args);
        if(name=="parhistogram")return runParallelHistogram(expression,args);
        if(name=="parcount"||name=="parat"||name=="parstatus"||name=="parnext"||name=="parvalues"||name=="parvalues_exact"||name=="parbatchinfo") {
            const auto batch=checkedTaskObject(args.at(0),Type::TaskBatch,span);
            if(name=="parcount")return I(batch->items.size());
            if(name=="parbatchinfo")return makeRecord(parallelMeasurementFields(batch->items.size(),batch->measurements),span);
            if(name=="parvalues")return parallelBatchValues(expression,*batch);
            if(name=="parvalues_exact") {
                std::vector<Value> values;
                values.reserve(batch->items.size());
                for(const auto& item:batch->items)values.push_back(awaitTask(item,span));
                return exactParallelCollection(expression,values);
            }
            if(name=="parnext") {
                const auto after=args.size()>1?integer(args[1],span):0;
                if(after<0)fail("R2701","A completion cursor cannot be negative.",span);
                std::uint64_t sequence=0;
                std::size_t index=0;
                for(std::size_t n=0;n<batch->items.size();++n) {
                    const auto value=batch->items[n]->completion();
                    if(value>static_cast<std::uint64_t>(after)&&(!sequence||value<sequence)) {
                        sequence=value;
                        index=n+1;
                    }
                }
                return I(index);
            }
            const auto item=batch->items[taskIndex(args.at(1),batch->items.size(),span)];
            if(name=="parstatus")return taskInformation(*item,span);
            return awaitTask(item,span);
        }
        return syncCall(expression,args);
    }
