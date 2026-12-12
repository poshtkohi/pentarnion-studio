    static std::string syncStatus(tasks::sync::Status status) {
        using Status=tasks::sync::Status;
        switch(status) {
        case Status::Success: return "success";
        case Status::WouldBlock: return "would_block";
        case Status::Closed: return "closed";
        case Status::Cancelled: return "cancelled";
        case Status::TimedOut: return "timeout";
        case Status::Broken: return "broken";
        }
        return "broken";
    }
    template<class T> static std::shared_ptr<T> taskResource(const Value& value,std::string_view kind,SourceSpan span) {
        const auto* object=std::get_if<ParallelValue>(&value);
        if(!object||!*object||!(*object)->resource||!(*object)->schema||(*object)->schema->taskResource!=kind)
            fail("R2710","Expected a task resource of type "+std::string(kind)+".",span);
        return std::static_pointer_cast<T>((*object)->resource);
    }
    Value resourceValue(const std::shared_ptr<const language::ValueSchema>& schema,std::shared_ptr<void> data) {
        auto result=std::make_shared<ParallelObject>();
        result->type=Type::TaskResource;
        result->schema=schema;
        result->resource=std::move(data);
        return result;
    }
    bool hasLiveTaskValue(const Value& value,bool guardsOnly=false,std::size_t depth=0) {
        if(depth>32)return true;
        if(const auto* object=std::get_if<ParallelValue>(&value))
            return !guardsOnly||((*object)->schema&&((*object)->schema->taskResource=="guard"||(*object)->schema->taskResource=="stream"));
        if(const auto* tuple=std::get_if<TupleValue>(&value)) {
            for(const auto& item:(*tuple)->values)if(hasLiveTaskValue(item,guardsOnly,depth+1))return true;
        } else if(const auto* record=std::get_if<RecordValue>(&value)) {
            const auto& fields=(*record)->objectFields?*(*record)->objectFields:(*record)->fields;
            for(const auto& [name,item]:fields) {
                (void)name;
                if(hasLiveTaskValue(item,guardsOnly,depth+1))return true;
            }
        } else if(const auto* callable=std::get_if<FunctionValue>(&value);callable&&callable->captures) {
            for(const auto& [name,item]:callable->captures->values) {
                (void)name;
                if(hasLiveTaskValue(item,guardsOnly,depth+1))return true;
            }
        }
        return false;
    }
    std::size_t taskPayloadBytes(const Value& value,SourceSpan span,std::size_t limit,std::size_t depth=0,bool retained=false) {
        if(depth>32||limit<sizeof(Value))fail("R2710","A task payload exceeds its retention allowance.",span);
        std::size_t bytes=sizeof(Value);
        const auto charge=[&](std::size_t count,std::size_t width=1) {
            if(width&&count>(limit-bytes)/width)fail("R2710","A task payload exceeds its retention allowance.",span);
            bytes+=count*width;
        };
        if(const auto* text=std::get_if<std::string>(&value))charge(text->size());
        else if(const auto* array=std::get_if<MatrixValue>(&value))charge((*array)->values.size(),sizeof(P));
        else if(const auto* array=std::get_if<UniversalMatrix>(&value))charge((*array)->values.size(),sizeof(double));
        else if(const auto* resident=std::get_if<MlTensorValue>(&value)) {
            charge((*resident)->retained->bytes);
        } else if(const auto* model=std::get_if<MlModelValue>(&value)) {
            for(const auto& [name,weight]:(*model)->parameters){charge(name.size());charge(weight->retained->bytes);}
            for(const auto& binding:(*model)->bindings)if(binding.constant)charge(binding.constant->retained->bytes);
            if((*model)->trained)for(const auto& [name,slot]:(*model)->trained->slots){
                charge(name.size());
                if(slot.first)charge(slot.first->retained->bytes);
                if(slot.second)charge(slot.second->retained->bytes);
            }
        } else if(const auto* tensor=std::get_if<TensorValue>(&value)) {
            charge((*tensor)->values.size(),sizeof(double));
            for(const auto& point:(*tensor)->precisionValues) {
                charge(symbolicPlain(*point).size());
                charge(point->metadata.dump().size());
            }
        } else if(const auto* data=std::get_if<SymbolicValue>(&value)) {
            charge(symbolicPlain(**data).size());
            charge((*data)->metadata.dump().size());
        } else if(const auto* element=std::get_if<UniversalElement>(&value))charge(element->coefficients().size(),sizeof(double));
        else if(const auto* solution=std::get_if<SolutionValue>(&value)) {
            charge(solution->data->values.size(),sizeof(double));
            charge(solution->data->retainedCoordinateCount(),sizeof(double));
        } else if(const auto* tuple=std::get_if<TupleValue>(&value)) {
            for(const auto& item:(*tuple)->values)charge(taskPayloadBytes(item,span,limit-bytes,depth+1,retained));
        } else if(const auto* record=std::get_if<RecordValue>(&value)) {
            const auto& fields=(*record)->objectFields?*(*record)->objectFields:(*record)->fields;
            for(const auto& [name,item]:fields) {
                charge(name.size());
                charge(taskPayloadBytes(item,span,limit-bytes,depth+1,retained));
            }
        } else if(const auto* function=std::get_if<FunctionValue>(&value);retained&&function&&function->captures) {
            for(const auto& [name,item]:function->captures->values) {
                charge(name.size());
                charge(taskPayloadBytes(item,span,limit-bytes,depth+1,retained));
            }
        } else if(const auto* series=std::get_if<ArraySeries>(&value);retained&&series) {
            charge(series->data->retainedCoordinateCount(),sizeof(double));
        } else if(const auto* series=std::get_if<RealSeries>(&value);retained&&series) {
            charge(series->data->retainedCoordinateCount(),sizeof(double));
        } else if(const auto* series=std::get_if<PentSeries>(&value);retained&&series) {
            charge(series->data->retainedCoordinateCount(),sizeof(double));
        } else if(const auto* series=std::get_if<UniversalSeries>(&value);retained&&series) {
            charge(series->data->retainedCoordinateCount(),sizeof(double));
        } else if(!retained&&(std::holds_alternative<ArraySeries>(value)||std::holds_alternative<RealSeries>(value)||
                  std::holds_alternative<PentSeries>(value)||std::holds_alternative<UniversalSeries>(value)||
                  std::holds_alternative<FunctionValue>(value)||std::holds_alternative<ModelValue>(value)||
                  std::holds_alternative<ParallelValue>(value))) {
            fail("R2710","Send immutable materialized data as a task message.",span);
        }
        return bytes;
    }
    struct ReservedTaskValue {
        Value value;
        std::shared_ptr<const std::size_t> lease;
    };
    using LanguageChannel=tasks::sync::Channel<ReservedTaskValue>;
    using LanguageShared=tasks::sync::Shared<ReservedTaskValue>;

    struct LanguageAtomic {
        explicit LanguageAtomic(I initial,bool boolean):logicalMode(boolean),integer(initial),logical(initial!=0){}
        const bool logicalMode;
        tasks::sync::AtomicInteger integer;
        tasks::sync::AtomicBoolean logical;
    };
    bool logicalAtomicValue(I input,SourceSpan span) {
        if(input!=0&&input!=1)fail("R2710","An atomic Boolean value must be 0 or 1.",span);
        return input!=0;
    }
    struct LanguageTeam {
        explicit LanguageTeam(std::size_t size):size(size),team(size){}
        const std::size_t size;
        tasks::sync::Team team;
        std::atomic_bool launched{false};
    };
    Value runLanguageTeam(const Expr& expression,const std::vector<Value>& args) {
        namespace sync=tasks::sync;
        const auto span=expression.span;
        if(tasks::holdsGuard())fail("R2702","Cannot start a team while holding a mutex guard.",span);
        const auto team=taskResource<LanguageTeam>(args[0],"team",span);
        const auto configuration=taskConfiguration(args.size()>2?&args[2]:nullptr,span);
        const auto capture=captureTaskInvocation();
        const auto group=tasks::Scheduler::instance().makeGroup(configuration.workers);
        const auto seed=configuration.explicitSeed?configuration.seed:random_.engine();
        if(team->launched.exchange(true))fail("R2710","A team is single-use; create a new team for another run.",span);
        const auto callable=args[1];
        if(hasLiveTaskValue(callable,true))fail("R2710","A team callback cannot capture a mutex guard.",span);
        auto batch=std::make_shared<ParallelObject>();
        batch->type=Type::TaskBatch;
        batch->schema=expression.schema;
        planJobWork(team->size);
        for(std::size_t rank=0;rank<team->size;++rank) {
            batch->items.push_back(submitLanguageTask(capture,configuration,group,taskSeed(seed,rank),span,
                batch->schema,[team,rank,callable,span](Evaluator& child) {
                    auto member=team->team.bind(tasks::currentTaskId(),rank);
                    child.taskTeam_=team.get();
                    child.taskTeamMember_=&member;
                    struct ResetMember {
                        Evaluator& child;
                        ~ResetMember(){child.taskTeamMember_=nullptr;child.taskTeam_=nullptr;}
                    } reset{child};
                    return child.invokeCallable(callable,{I(rank+1)},span);
                },{},true));
        }
        settleTasks(batch->items,configuration.collect,span);
        return batch;
    }
    std::optional<Value> syncCall(const Expr& expression,const std::vector<Value>& args) {
        namespace sync=tasks::sync;
        const auto& name=expression.text;
        const auto span=expression.span;
        const auto deadline=[&](std::size_t offset) {
            return taskConfiguration(args.size()>offset?&args[offset]:nullptr,span).deadline;
        };
        const auto stop=[&]{
            if(options_.cancellation&&options_.cancellation->load())
                fail("R1006","Execution cancelled before synchronization.",span);
        };
        const auto positive=[&](std::size_t index,std::size_t maximum) {
            const auto count=integer(args[index],span);
            if(count<1||static_cast<std::uint64_t>(count)>maximum)
                fail("R2710","The synchronization capacity is outside its configured bounds.",span);
            return static_cast<std::size_t>(count);
        };
        try {
            if(name=="mutex")return resourceValue(expression.schema,std::make_shared<sync::Mutex>());
            if(name=="event")return resourceValue(expression.schema,std::make_shared<sync::Event>());
            if(name=="atomic") {
                const auto input=integer(args[0],span);
                const auto config=args.size()>1?recordFields(args[1]):nullptr;
                bool logicalMode=false;
                if(config)logicalMode=logicalAtomicValue(integer(config->at("boolean"),span),span);
                if(logicalMode)(void)logicalAtomicValue(input,span);
                return resourceValue(expression.schema,std::make_shared<LanguageAtomic>(input,logicalMode));
            }
            if(name=="semaphore")return resourceValue(expression.schema,std::make_shared<sync::Semaphore>(positive(0,4096)));
            if(name=="team")return resourceValue(expression.schema,std::make_shared<LanguageTeam>(positive(0,256)));
            if(name=="condition") {
                auto mutex=taskResource<sync::Mutex>(args[0],"mutex",span);
                return resourceValue(expression.schema,std::make_shared<sync::Condition>(*mutex));
            }
            if(name=="shared") {
                if(hasLiveTaskValue(args[1]))fail("R2710","Shared objects store ordinary typed data.",span);
                enableTaskBudget();
                const ReservedTaskValue initial{args[1],retainTaskValues(std::span<const Value>(&args[1],1),span)};
                return resourceValue(expression.schema,std::make_shared<LanguageShared>(*taskResource<sync::Mutex>(args[0],"mutex",span),initial));
            }
            if(name=="channel") {
                if(hasLiveTaskValue(args[1]))fail("R2710","Channel messages store ordinary typed data.",span);
                std::size_t bytes=64u*1024u*1024u;
                if(args.size()>2) {
                    const auto* fields=recordFields(args[2]);
                    if(const auto found=fields->find("bytes");found!=fields->end()) {
                        const auto budget=integer(found->second,span);
                        if(budget<static_cast<I>(sizeof(ReservedTaskValue))||budget>static_cast<I>(bytes))
                            fail("R2710","A channel byte budget must hold at least one value and cannot exceed 64 MiB.",span);
                        bytes=static_cast<std::size_t>(budget);
                    }
                }
                return resourceValue(expression.schema,std::make_shared<LanguageChannel>(positive(0,4096),bytes));
            }
            if(name=="with_lock") {
                stop();
                auto locked=std::make_shared<sync::Guard>(taskResource<sync::Mutex>(args[0],"mutex",span)->lock());
                auto schema=std::make_shared<language::ValueSchema>();
                schema->taskResource="guard";
                std::vector<Value> forwarded{resourceValue(schema,locked)};
                forwarded.insert(forwarded.end(),args.begin()+2,args.end());
                struct Unlock {
                    std::shared_ptr<sync::Guard> guard;
                    ~Unlock(){ if(guard->ownsLock())guard->unlock(); }
                } release{locked};
                auto result=invokeCallable(args[1],forwarded,span);
                if(hasLiveTaskValue(result,true))fail("R2710","A scoped guard cannot leave its callback.",span);
                return result;
            }
            if(name=="shared_get"||name=="shared_set") {
                const auto shared=taskResource<LanguageShared>(args[0],"shared",span);
                const auto guard=taskResource<sync::Guard>(args[1],"guard",span);
                const auto previous=shared->load(*guard);
                if(name=="shared_get")return previous->value;
                if(hasLiveTaskValue(args[2])||!sameDataSchema(previous->value,args[2]))
                    fail("R2710","The new shared value must match its declared schema.",span);
                enableTaskBudget();
                const ReservedTaskValue replacement{args[2],retainTaskValues(std::span<const Value>(&args[2],1),span)};
                shared->store(*guard,replacement);
                return I(1);
            }
            if(name=="condition_wait"||name=="condition_notify") {
                const auto condition=taskResource<sync::Condition>(args[0],"condition",span);
                if(name=="condition_wait") {
                    stop();
                    return syncStatus(condition->wait(*taskResource<sync::Guard>(args[1],"guard",span),deadline(2)));
                }
                if(args.size()>1&&integer(args[1],span))condition->notifyAll();
                else condition->notifyOne();
                return I(0);
            }
            if(name=="send"||name=="receive"||name=="try_send"||name=="try_receive"||name=="channel_info"||name=="close_channel") {
                const auto channel=taskResource<LanguageChannel>(args[0],"channel",span);
                if(name=="close_channel")return I(channel->close());
                const auto info=channel->info();
                if(name=="channel_info")return makeRecord({{"size",I(info.size)},{"capacity",I(info.capacity)},
                    {"bytes",I(info.bytes)},{"byte_limit",I(info.byteLimit)},{"closed",I(info.closed)}},span);
                stop();
                const bool blocking=name=="send"||name=="receive";
                if(blocking&&tasks::holdsGuard())fail("R2710","Release mutex guards before using a blocking channel operation.",span);
                if(name=="send"||name=="try_send") {
                    if(hasLiveTaskValue(args[1]))fail("R2710","A channel message cannot contain a live task handle.",span);
                    const auto& descriptor=*std::get<ParallelValue>(args[0])->schema;
                    const auto& item=descriptor.elements.front();
                    if(valueType(args[1])!=item.type)fail("R2710","A channel message must match its declared type.",span);
                    const auto converted=convert(args[1],item.type,span,item.schema);
                    const auto bytes=std::max(sizeof(ReservedTaskValue),taskPayloadBytes(converted,span,info.byteLimit));
                    enableTaskBudget();
                    const ReservedTaskValue payload{converted,retainTaskBytes(bytes,span,taskBudget_)};
                    return syncStatus(blocking?channel->send(payload,bytes,deadline(2)):channel->trySend(payload,bytes));
                }
                auto received=blocking?channel->receive(deadline(1)):channel->tryReceive();
                std::map<std::string,Value> record{{"state",syncStatus(received.status)},{"obtained",I(bool(received.value))}};
                if(received.value)record.emplace("value",received.value->value);
                return makeRecord(std::move(record),span);
            }
            if(name=="event_set"||name=="event_reset"||name=="event_wait") {
                const auto event=taskResource<sync::Event>(args[0],"event",span);
                if(name=="event_wait") {
                    stop();
                    if(tasks::holdsGuard())fail("R2710","Release mutex guards before waiting for an event.",span);
                    return syncStatus(event->wait(deadline(1)));
                }
                if(name=="event_set")event->set();else event->reset();
                return I(1);
            }
            if(name=="atomic_load"||name=="atomic_store"||name=="atomic_exchange"||
               name=="atomic_fetch_add"||name=="atomic_fetch_sub"||name=="atomic_compare_exchange") {
                const auto atomic=taskResource<LanguageAtomic>(args[0],"atomic",span);
                if(name=="atomic_load")return atomic->logicalMode?I(atomic->logical.load()):atomic->integer.load();
                const auto operand=integer(args[1],span);
                if(atomic->logicalMode) {
                    if(name=="atomic_fetch_add"||name=="atomic_fetch_sub")
                        fail("R2710","Use store, exchange or compare-exchange with atomic Booleans.",span);
                    const auto logical=logicalAtomicValue(operand,span);
                    if(name=="atomic_store"){atomic->logical.store(logical);return I(1);}
                    if(name=="atomic_exchange")return I(atomic->logical.exchange(logical));
                    const auto changed=atomic->logical.compareExchange(logical,logicalAtomicValue(integer(args[2],span),span));
                    return makeRecord({{"observed",I(changed.observed)},{"exchanged",I(changed.exchanged)}},span);
                }
                if(name=="atomic_store"){atomic->integer.store(operand);return I(1);}
                if(name=="atomic_exchange")return atomic->integer.exchange(operand);
                if(name=="atomic_fetch_add")return atomic->integer.fetchAdd(operand);
                if(name=="atomic_fetch_sub")return atomic->integer.fetchSub(operand);
                const auto result=atomic->integer.compareExchange(operand,integer(args[2],span));
                return makeRecord({{"observed",I(result.observed)},{"exchanged",I(result.exchanged)}},span);
            }
            if(name=="with_permit") {
                stop();
                if(tasks::holdsGuard())fail("R2710","Release mutex guards before acquiring a semaphore.",span);
                const auto permit=taskResource<sync::Semaphore>(args[0],"semaphore",span)->acquire();
                return invokeCallable(args[1],std::vector<Value>(args.begin()+2,args.end()),span);
            }
            if(name=="team_run")return runLanguageTeam(expression,args);
            if(name=="barrier") {
                stop();
                const auto team=taskResource<LanguageTeam>(args[0],"team",span);
                if(team.get()!=taskTeam_||!taskTeamMember_)
                    fail("R2710","Only a team member can use its barrier.",span);
                return syncStatus(taskTeamMember_->barrier(deadline(1)));
            }
            return {};
        } catch(const sync::Error& error) {
            fail(error.status()==sync::Status::Cancelled?"R1006":"R2710",error.what(),span);
        }
    }
