const char* taskStatusText(tasks::Status status) noexcept {
    switch(status) {
    case tasks::Status::Queued: return "queued";
    case tasks::Status::Running: return "running";
    case tasks::Status::Suspended: return "suspended";
    case tasks::Status::Completed: return "succeeded";
    case tasks::Status::Failed: return "failed";
    case tasks::Status::Cancelled: return "cancelled";
    }
    return "unknown";
}

struct JobObservation;

struct ParallelTaskOutput {
    std::optional<Value> result;
    std::shared_ptr<const std::size_t> retainedPayload;
    std::vector<OutputEvent> output;
};

struct ParallelFuture {
    std::shared_ptr<tasks::Task> task;
    std::size_t row=0;
    std::uint64_t rowParent=0;
    std::uint64_t rowCompletion=0;
    tasks::Status rowStatus=tasks::Status::Queued;
    std::exception_ptr rowFailure;
    std::uint64_t id() const { return task?task->id():row; }
    std::uint64_t parent() const { return task?task->parent():rowParent; }
    std::uint64_t completion() const { return task?task->completion():rowCompletion; }
    tasks::Status status() const { return task?task->status():rowStatus; }
    std::exception_ptr failure() const { return task?task->failure():rowFailure; }
    std::shared_ptr<JobObservation> observation;
    std::shared_ptr<const language::ValueSchema> schema;
    ParallelTaskOutput inlineOutput;
    std::shared_ptr<ParallelTaskOutput> detachedOutput;
    ParallelTaskOutput& payload() noexcept { return detachedOutput?*detachedOutput:inlineOutput; }
    SourceSpan spawnSpan{};
    std::string name;
    std::atomic_bool observed{false};
    std::atomic_bool cancelRequested{false};
    std::atomic_bool outputEmitted{false};
};

struct ParallelMeasurements {
    tasks::GroupActivity workers;
    std::size_t requested=0,admissions=0,retained=0,peakRetained=0;
    double elapsed=0;
};

struct ParallelObject {
    ParallelMeasurements measurements;
    Type type = Type::Future;
    std::shared_ptr<const language::ValueSchema> schema;
    std::shared_ptr<ParallelFuture> future;
    std::shared_ptr<void> resource;
    std::vector<std::shared_ptr<ParallelFuture>> items;
};

std::string taskValueText(const ParallelObject& value) {
    if(value.resource)return "task resource: "+value.schema->taskResource;
    if(value.future) {
        const auto& task=*value.future->task;
        return "future "+std::to_string(task.id())+" ("+taskStatusText(task.status())+")";
    }
    return "task batch: "+std::to_string(value.items.size())+" items";
}

constexpr std::size_t taskProcessPayloadLimit=1024u*1024u*1024u;
std::atomic_size_t taskProcessRetainedBytes{0};

struct TaskWorkBudget {
    std::atomic_size_t operations{0};
    std::atomic_size_t admissions{0};
    std::atomic_size_t outputBytes{0};
    std::atomic_size_t retainedBytes{0};
    std::atomic_size_t peakRetainedBytes{0};
    std::atomic_size_t odeSolves{0};
    std::atomic_uint64_t nativeOperations{0};
};

struct JobObservation {
    std::shared_ptr<TaskWorkBudget> budget=std::make_shared<TaskWorkBudget>();
    std::atomic_size_t workItemsTotal{0},workItemsSucceeded{0};
    std::atomic_size_t workItemsFailed{0},workItemsCancelled{0},resultQueueDepth{0},resultQueueHighWater{0};
    std::atomic<double> compilationSeconds{0};
    std::atomic_uint64_t taskWaitNanos{0},resultQueueWaitNanos{0};

    std::size_t prepareTask(bool workItem) {
        std::lock_guard guard(tasksMutex);
        const auto index=trackedTasks.size();
        trackedTasks.push_back({{},workItem});
        return index;
    }
    void registerTask(std::size_t index,const std::shared_ptr<tasks::Task>& task) {
        std::lock_guard guard(tasksMutex);
        trackedTasks[index].task=task;
    }
    void recordWorkerGroup(std::shared_ptr<tasks::Group> group,std::size_t requested) {
        std::lock_guard guard(tasksMutex);
        workerGroup=std::move(group);
        workersRequested=requested;
    }
    BackgroundJobTelemetry snapshot() const {
        BackgroundJobTelemetry result;
        result.operations=budget->operations.load(std::memory_order_relaxed);
        result.nativeOperations=budget->nativeOperations.load(std::memory_order_relaxed);
        result.compilationSeconds=compilationSeconds.load(std::memory_order_relaxed);
        result.taskWaitSeconds=static_cast<double>(taskWaitNanos.load(std::memory_order_relaxed))/1e9;
        result.resultQueueWaitSeconds=static_cast<double>(resultQueueWaitNanos.load(std::memory_order_relaxed))/1e9;
        result.workItemsSucceeded=workItemsSucceeded.load(std::memory_order_acquire);
        result.workItemsFailed=workItemsFailed.load(std::memory_order_acquire);
        result.workItemsCancelled=workItemsCancelled.load(std::memory_order_acquire);
        result.resultQueueDepth=resultQueueDepth.load(std::memory_order_relaxed);
        result.resultQueueHighWater=resultQueueHighWater.load(std::memory_order_relaxed);

        result.retainedBytes=budget->retainedBytes.load(std::memory_order_acquire);
        result.peakRetainedBytes=budget->peakRetainedBytes.load(std::memory_order_relaxed);
        result.peakRetainedBytes=std::max(result.retainedBytes,result.peakRetainedBytes);
        std::lock_guard guard(tasksMutex);
        if(workerGroup) {
            const auto activity=tasks::Scheduler::instance().groupActivity(*workerGroup);
            result.workersRequested=workersRequested;
            result.workersGranted=activity.workers;
            result.workersActive=activity.active;
            result.workersPeak=activity.peak;
        }
        for(const auto& tracked:trackedTasks) {
            if(!tracked.task)continue;
            ++result.tasksSubmitted;
            switch(tracked.task->status()) {
            case tasks::Status::Queued: ++result.tasksQueued;break;
            case tasks::Status::Running: ++result.tasksRunning;break;
            case tasks::Status::Suspended: ++result.tasksWaiting;break;
            case tasks::Status::Completed:
                ++result.tasksSucceeded;
                if(tracked.workItem)++result.workItemsSucceeded;
                break;
            case tasks::Status::Failed: ++result.tasksFailed;break;
            case tasks::Status::Cancelled: ++result.tasksCancelled;break;
            }
        }
        result.workItemsTotal=workItemsTotal.load(std::memory_order_acquire);
        return result;
    }

private:
    mutable std::mutex tasksMutex;
    struct TrackedTask {
        std::shared_ptr<tasks::Task> task;
        bool workItem;
    };
    std::vector<TrackedTask> trackedTasks;
    std::shared_ptr<tasks::Group> workerGroup;
    std::size_t workersRequested=0;
};

struct ArchivedBackgroundResult {
    std::shared_ptr<const std::string> text;
    std::shared_ptr<const std::size_t> retainedBytes;
};

// Registry history keeps only the small summary and the bounded archive.
// The full result and output belong to the language handle.
struct BackgroundJobHistory {
    BackgroundJobProvenance origin;
    std::shared_ptr<JobObservation> observation;
    std::string sourceIdentity,sourceHash;
    tasks::Clock::time_point start;
    std::size_t workers=0;
    std::atomic_int64_t elapsedNanos{-1};
    std::string summary;
    std::shared_ptr<const ArchivedBackgroundResult> archive;
};

struct StagedBackgroundJobs {
    struct Entry {
        std::weak_ptr<ParallelFuture> handle;
        std::shared_ptr<tasks::Task> task;
        std::shared_ptr<BackgroundJobHistory> history;
    };
    std::vector<std::shared_ptr<Entry>> entries;
    bool reset=false;
    ~StagedBackgroundJobs(){drain(false);}
    void drain(bool terminalOnly) {
        for(const auto& entry:entries)if(entry&&entry->task&&!terminalOnly)entry->task->cancel();
        for(const auto& entry:entries)if(entry&&entry->task&&!terminalOnly)entry->task->join();
        if(terminalOnly)std::erase_if(entries,[](const auto& entry){return !entry||!entry->task||entry->task->done();});
        else entries.clear();
    }
};



struct ParallelWriteTargets {
    std::map<std::string,std::shared_ptr<Matrix>> matrices;
    // Shared references point to isolated working copies; index analysis
    // proves each lane owns a distinct set of coefficient cells.
    std::map<std::string,std::variant<std::shared_ptr<UniversalMatrixData>,std::shared_ptr<detail::TensorData>>> extended;
};
