#include "task_scheduler.hpp"

#include <algorithm>
#include <bit>
#include <cerrno>
#include <cfenv>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/mman.h>
#include <ucontext.h>
#include <unistd.h>
#if defined(__linux__)
#include <sched.h>
#endif

#if defined(__has_feature)
#define PENTA_TASK_COMPILER_HAS(feature) __has_feature(feature)
#else
#define PENTA_TASK_COMPILER_HAS(feature) 0
#endif
#if defined(__SANITIZE_ADDRESS__) || PENTA_TASK_COMPILER_HAS(address_sanitizer)
#include <sanitizer/common_interface_defs.h>
#define PENTA_TASK_ASAN 1
#endif
#if defined(__SANITIZE_THREAD__) || PENTA_TASK_COMPILER_HAS(thread_sanitizer)
#include <sanitizer/tsan_interface.h>
#define PENTA_TASK_TSAN 1
#endif
#undef PENTA_TASK_COMPILER_HAS
#endif

namespace penta::runtime::tasks {

#include "cpu_capabilities.inc"

struct Group {
    std::shared_ptr<Group> parent;
    std::size_t workers = 1;
    std::size_t outstanding = 0; // Protected by the scheduler mutex.
    std::size_t active = 0;
    std::size_t peak = 0;
    std::size_t idleAssistants = 0;
    void activate() noexcept { peak=std::max(peak,++active); }
};

namespace {
constexpr auto pollInterval = std::chrono::milliseconds(3);

constexpr std::size_t maxTasks = 1024;
constexpr std::size_t maxTasksPerGroup = 512;
constexpr std::size_t stackBytes = 2 * 1024 * 1024;
constexpr TaskId externalIdStart = TaskId{1} << 63;
std::atomic_uint64_t nextExternalId{externalIdStart};



struct LogicalContext {
    TaskId id = 0;
    std::shared_ptr<LogicalContext> parent;
    std::shared_ptr<Group> group;
    Cancellation stopped = std::make_shared<std::atomic_bool>();
    Cancellation external;
    Cancellation originatingOwner;
    Clock::time_point deadline{};
    bool inheritCancellation = true;
    std::size_t guards = 0;
};

struct WaitRequest {
    const std::function<bool()>& predicate;
    const Cancellation& cancellation;
    Clock::time_point deadline;
    bool observeCurrentCancellation;
    WaitStatus result = WaitStatus::Ready;
    std::exception_ptr error;
};

thread_local std::shared_ptr<LogicalContext> logical;
thread_local void* activation = nullptr;
thread_local void(*suspendHere)(WaitRequest&) = nullptr;
thread_local std::size_t externalGuards = 0;
thread_local std::size_t nativeDepth = 0;
thread_local Cancellation externalOwner;
thread_local bool externalComputeHeld = false;

bool expired(Clock::time_point deadline) noexcept {
    return deadline != Clock::time_point{} && Clock::now() >= deadline;
}

bool stopped(const Cancellation& cancellation) noexcept {
    return cancellation && cancellation->load(std::memory_order_relaxed);
}

bool admitsCompute(const Group& group) noexcept {
    for (auto scope = &group; scope; scope = scope->parent.get())
        if (scope->active + scope->idleAssistants >= scope->workers) return false;
    return true;
}

bool admitsTask(const Group& group) noexcept {
    for (auto scope = &group; scope; scope = scope->parent.get())
        if (scope->outstanding >= maxTasksPerGroup) return false;
    return true;
}

bool cancelled(const LogicalContext* context) noexcept {
    for (auto scope = context; scope; scope = scope->inheritCancellation ? scope->parent.get() : nullptr) {
        if (stopped(scope->stopped) || stopped(scope->external) || stopped(scope->originatingOwner) || expired(scope->deadline)) {
            context->stopped->store(true, std::memory_order_relaxed);
            return true;
        }
    }
    return false;
}

bool ready(WaitRequest& request, const LogicalContext* context) noexcept {
    if (request.error) return true;
    const bool ownCancellation = request.observeCurrentCancellation && (context ? cancelled(context) : stopped(externalOwner));
    if (stopped(request.cancellation) || ownCancellation) {
        request.result = WaitStatus::Cancelled;
        return true;
    }
    try {
        if (request.predicate()) {
            request.result = WaitStatus::Ready;
            return true;
        }
    } catch (...) {
        request.error = std::current_exception();
        return true;
    }
    if (!expired(request.deadline)) return false;
    request.result = WaitStatus::Timeout;
    return true;
}

struct WaitGraph {
    std::mutex mutex;
    std::unordered_map<TaskId, TaskId> edge;
};

WaitGraph& waitGraph() {
    // Construct before the scheduler so worker shutdown may still use it.
    static WaitGraph graph;
    return graph;
}

class AwaitEdge {
public:
    explicit AwaitEdge(TaskId target) : origin_(currentTaskId()) {
        if (!origin_) return;
        auto& graph = waitGraph();
        std::lock_guard lock(graph.mutex);
        for (TaskId id = target; id;) {
            if (id == origin_) throw std::logic_error("Task await would create a dependency cycle.");
            const auto next = graph.edge.find(id);
            id = next == graph.edge.end() ? 0 : next->second;
        }
        graph.edge.emplace(origin_, target);
    }

    ~AwaitEdge() {
        if (!origin_) return;
        auto& graph = waitGraph();
        std::lock_guard lock(graph.mutex);
        graph.edge.erase(origin_);
    }

private:
    TaskId origin_;
};
} // namespace

struct Task::State {
    std::shared_ptr<LogicalContext> context;
    std::atomic<Status> status{Status::Queued};
    std::atomic_uint64_t completion{0};
    std::function<void()> action;
    std::exception_ptr error;
    bool native = false;
    bool assistant = false;
};

struct Scheduler::State {
    struct Worker;

    struct Activation {
        explicit Activation(Worker& owner, std::shared_ptr<Task::State> task);
        ~Activation();
        Activation(const Activation&) = delete;
        Activation& operator=(const Activation&) = delete;

        static void park(WaitRequest& request);
        static Status invoke(Task::State& task, std::exception_ptr& error) noexcept;
        void resume();
        void run() noexcept;

        Worker& owner;
        std::shared_ptr<Task::State> task;
        WaitRequest* waiting = nullptr;
        bool finished = false;
        Status result = Status::Completed;
        std::exception_ptr error;
#if defined(_WIN32)
        static void CALLBACK start(void* pointer) noexcept;
        void* fiber = nullptr;
#else
        static void start() noexcept;
        ucontext_t fiber{};
        void* stack = MAP_FAILED;
        std::size_t mappedBytes = 0;
#if defined(PENTA_TASK_ASAN)
        void* asanFakeStack = nullptr;
#endif
#if defined(PENTA_TASK_TSAN)
        void* tsanFiber = nullptr;
#endif
#endif
    };

    struct Worker {
        explicit Worker(State& state) : state(state) {
            parked.reserve(maxTasks);
        }

        void run() noexcept;
        std::unique_ptr<Activation> selectParked();

        State& state;
        std::vector<std::unique_ptr<Activation>> parked;
        std::thread thread;
        std::weak_ptr<Group> lastGroup;
        bool preferParked = false;
#if defined(_WIN32)
        void* base = nullptr;
        std::fenv_t floatingEnvironment{};
        bool hasFloatingEnvironment = false;
#else
        ucontext_t base{};
#if defined(PENTA_TASK_ASAN)
        void* asanFakeStack = nullptr;
        const void* stackBottom = nullptr;
        std::size_t stackSize = 0;
#endif
#if defined(PENTA_TASK_TSAN)
        void* tsanFiber = nullptr;
#endif
#endif
    };

    State() = default;
    ~State();
    void monitor() noexcept;
    void growWorkers(std::size_t wanted);
    std::shared_ptr<Task::State> dequeue(Worker& worker);
    bool enter(Group& group);
    void leave(const Task::State& task) noexcept;
    void countActive() noexcept;
    std::size_t reserveNative(std::size_t requested, bool exact, const Cancellation& cancellation,
                              Clock::time_point deadline, WaitStatus& status, bool observeOwner = true);
    void releaseNative(std::size_t granted, bool restoreOwner = false) noexcept;
    std::size_t borrowNativeHelpers(Group& group, std::size_t requested);
    void releaseNativeHelpers(Group& group, std::size_t helpers) noexcept;
    bool pauseExternal() noexcept;
    void resumeExternal();
    void finish(Task::State& task, Status result, std::exception_ptr error = {}) noexcept;
    void wake() noexcept;

    const std::size_t capacity = cpuCapabilities().workerLimit;
    mutable std::mutex mutex;
    std::condition_variable changed;
    std::vector<std::unique_ptr<Worker>> workers;
    std::deque<std::shared_ptr<Task::State>> queue;
    std::unordered_map<TaskId, std::shared_ptr<Task::State>> tasks;
    TaskId lastId = 0;
    std::uint64_t completion = 0;
    std::atomic_uint64_t sequence{0};
    std::atomic_size_t active{0};
    std::atomic_size_t peak{0};
    std::uint64_t wakeVersion = 0;
    std::size_t reserved = 0;
    std::atomic_size_t nativeWaiting{0};
    bool stopping = false;
    std::thread service;
};

Scheduler::State::Activation::Activation(Worker& worker, std::shared_ptr<Task::State> submitted)
    : owner(worker), task(std::move(submitted)) {
#if defined(_WIN32)
    fiber = CreateFiberEx(0, stackBytes, FIBER_FLAG_FLOAT_SWITCH, start, this);
    if (!fiber) throw std::runtime_error("Could not allocate a task fiber.");
#else
    const long queriedPage = sysconf(_SC_PAGESIZE);
    if (queriedPage <= 0 || getcontext(&fiber) != 0) throw std::runtime_error("Could not initialize a task context.");
    const auto page = static_cast<std::size_t>(queriedPage);
    mappedBytes = stackBytes + page;
    stack = mmap(nullptr, mappedBytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (stack == MAP_FAILED) throw std::runtime_error("Could not allocate a task stack.");
    if (mprotect(stack, page, PROT_NONE) != 0) {
        munmap(stack, mappedBytes);
        throw std::runtime_error("Could not protect a task stack.");
    }
    fiber.uc_stack.ss_sp = static_cast<char*>(stack) + page;
    fiber.uc_stack.ss_size = stackBytes;
    fiber.uc_link = nullptr;
    makecontext(&fiber, start, 0);
#if defined(PENTA_TASK_TSAN)
    tsanFiber = __tsan_create_fiber(0);
#endif
#endif
}

Scheduler::State::Activation::~Activation() {
#if defined(_WIN32)
    DeleteFiber(fiber);
#else
#if defined(PENTA_TASK_TSAN)
    __tsan_destroy_fiber(tsanFiber);
#endif
    munmap(stack, mappedBytes);
#endif
}

#if defined(_WIN32)
void CALLBACK Scheduler::State::Activation::start(void* pointer) noexcept {
    auto& self = *static_cast<Activation*>(pointer);
    // A new Windows fiber starts with its own FPU defaults. In particular,
    // those can round x87 long double to binary64 precision on MinGW.
    // Initialize it once. Fiber switching then preserves each task's state.
    if (self.owner.hasFloatingEnvironment) std::fesetenv(&self.owner.floatingEnvironment);
    self.run();
}
#else
void Scheduler::State::Activation::start() noexcept {
    auto& self = *static_cast<Activation*>(activation);
#if defined(PENTA_TASK_ASAN)
    // The first switch also learns the pinned worker's native stack bounds.
    __sanitizer_finish_switch_fiber(nullptr, &self.owner.stackBottom, &self.owner.stackSize);
#endif
    self.run();
}
#endif

void Scheduler::State::Activation::park(WaitRequest& request) {
    auto& self = *static_cast<Activation*>(activation);
    self.waiting = &request;
    self.task->status.store(Status::Suspended, std::memory_order_release);
#if defined(_WIN32)
    SwitchToFiber(self.owner.base);
#else
#if defined(PENTA_TASK_ASAN)
    __sanitizer_start_switch_fiber(&self.asanFakeStack, self.owner.stackBottom, self.owner.stackSize);
#endif
#if defined(PENTA_TASK_TSAN)
    __tsan_switch_to_fiber(self.owner.tsanFiber, 0);
#endif
    if (swapcontext(&self.fiber, &self.owner.base) != 0) std::terminate();
#if defined(PENTA_TASK_ASAN)
    __sanitizer_finish_switch_fiber(self.asanFakeStack, nullptr, nullptr);
#endif
#endif
    self.waiting = nullptr;
}

void Scheduler::State::Activation::resume() {
    activation = this;
    suspendHere = park;
    logical = task->context;
    task->status.store(Status::Running, std::memory_order_release);
#if defined(_WIN32)
    SwitchToFiber(fiber);
#else
#if defined(PENTA_TASK_ASAN)
    __sanitizer_start_switch_fiber(&owner.asanFakeStack, fiber.uc_stack.ss_sp, fiber.uc_stack.ss_size);
#endif
#if defined(PENTA_TASK_TSAN)
    // The switch is ordered on this worker. Other workers still run independently.
    __tsan_switch_to_fiber(tsanFiber, 0);
#endif
    if (swapcontext(&owner.base, &fiber) != 0) std::terminate();
#if defined(PENTA_TASK_ASAN)
    __sanitizer_finish_switch_fiber(owner.asanFakeStack, nullptr, nullptr);
#endif
#endif
    activation = nullptr;
    suspendHere = nullptr;
    logical.reset();
}

Status Scheduler::State::Activation::invoke(Task::State& task, std::exception_ptr& error) noexcept {
    Status result = Status::Completed;
    if (!cancelled(task.context.get())) {
        try { task.action(); }
        catch (...) { error = std::current_exception(); result = Status::Failed; }
    }
    if (cancelled(task.context.get())) result = Status::Cancelled;
    task.action = {};
    return result;
}

void Scheduler::State::Activation::run() noexcept {
    result = invoke(*task, error);
    finished = true;
#if defined(_WIN32)
    SwitchToFiber(owner.base);
#else
#if defined(PENTA_TASK_ASAN)
    // This activation will never return to its stack.
    __sanitizer_start_switch_fiber(nullptr, owner.stackBottom, owner.stackSize);
#endif
#if defined(PENTA_TASK_TSAN)
    __tsan_switch_to_fiber(owner.tsanFiber, 0);
#endif
    if (swapcontext(&fiber, &owner.base) != 0) std::terminate();
#endif
    std::terminate();
}

void Scheduler::State::Worker::run() noexcept {
#if defined(_WIN32)
    hasFloatingEnvironment = std::fegetenv(&floatingEnvironment) == 0;
    base = ConvertThreadToFiberEx(nullptr, FIBER_FLAG_FLOAT_SWITCH);
#elif defined(PENTA_TASK_TSAN)
    tsanFiber = __tsan_get_current_fiber();
#endif
    for (;;) {
        std::uint64_t before;
        {
            std::lock_guard lock(state.mutex);
            before = state.wakeVersion;
        }
        auto selected = preferParked ? selectParked() : nullptr;
        bool fromQueue = false;
        if (!selected) {
            if (auto submitted = state.dequeue(*this)) {
                fromQueue = true;
                if (cancelled(submitted->context.get())) {
                    submitted->action = {};
                    state.leave(*submitted);
                    state.finish(*submitted, Status::Cancelled);
                    preferParked = true;
                    continue;
                }
                if (submitted->native) {
                    NativeZone zone;
                    logical = submitted->context;
                    std::exception_ptr error;
                    const auto result = Activation::invoke(*submitted, error);
                    logical.reset();
                    state.leave(*submitted);
                    state.finish(*submitted, result, std::move(error));
                    preferParked = true;
                    continue;
                }
                try {
#if defined(_WIN32)
                    if (!base) throw std::runtime_error("Could not initialize a task worker for fiber switching.");
#endif
                    selected = std::make_unique<Activation>(*this, submitted);
                } catch (...) {
                    submitted->action = {};
                    state.leave(*submitted);
                    state.finish(*submitted, Status::Failed, std::current_exception());
                    continue;
                }
            } else if (!preferParked) selected = selectParked();
        }
        if (selected) {
            preferParked = fromQueue;
            selected->resume();
            state.leave(*selected->task);
            if (selected->finished) state.finish(*selected->task, selected->result, std::move(selected->error));
            else parked.push_back(std::move(selected));
            continue;
        }
        std::unique_lock lock(state.mutex);
        if (state.stopping && state.tasks.empty()) break;
        const auto signal = [&] { return state.wakeVersion != before; };
        if (parked.empty()) state.changed.wait(lock, signal);
        else state.changed.wait_for(lock, pollInterval, signal);
    }
#if defined(_WIN32)
    if (base) ConvertFiberToThread();
#endif
}

std::unique_ptr<Scheduler::State::Activation> Scheduler::State::Worker::selectParked() {
    for (auto item = parked.begin(); item != parked.end(); ++item) {
        auto& next = **item;
        if (!ready(*next.waiting, next.task->context.get()) || !state.enter(*next.task->context->group)) continue;
        auto runnable = std::move(*item);
        parked.erase(item);
        return runnable;
    }
    return {};
}

Scheduler::State::~State() {
    {
        std::lock_guard lock(mutex);
        stopping = true;
        for (const auto& [id, task] : tasks) task->context->stopped->store(true, std::memory_order_relaxed);
    }
    wake();
    if (service.joinable()) service.join();
    for (auto& worker : workers) worker->thread.join();
}

void Scheduler::State::monitor() noexcept {
    std::unique_lock lock(mutex);
    while (!stopping) {
        if (tasks.empty()) {
            changed.wait(lock, [this] { return stopping || !tasks.empty(); });
            continue;
        }
        bool any = false;
        for (const auto& [id, task] : tasks) {
            auto& context = *task->context;
            if (!stopped(context.stopped) && cancelled(&context)) any = true;
        }
        if (any) {
            ++wakeVersion;
            changed.notify_all();
        }
        changed.wait_for(lock, pollInterval);
    }
}

void Scheduler::State::growWorkers(std::size_t wanted) {
    while (workers.size() < wanted) {
        auto worker = std::make_unique<Worker>(*this);
        auto* handle = worker.get();
        workers.push_back(std::move(worker));
        try {
            handle->thread = std::thread([handle] { handle->run(); });
        } catch (...) {
            workers.pop_back();
            throw;
        }
    }
}

std::shared_ptr<Task::State> Scheduler::State::dequeue(Worker& worker) {
    std::lock_guard lock(mutex);
    auto item = std::find_if(queue.begin(), queue.end(), [](const auto& task) { return task->native; });
    const bool preReserved = item != queue.end();
    if (!preReserved && reserved < capacity && !nativeWaiting) {
        const auto last = worker.lastGroup.lock();
        auto first = queue.end();
        for (auto candidate = queue.begin(); candidate != queue.end(); ++candidate) {
            if (!admitsCompute(*(*candidate)->context->group)) continue;
            if (first == queue.end()) first = candidate;
            if ((*candidate)->context->group != last) {
                item = candidate;
                break;
            }
        }
        if (item == queue.end()) item = first;
    }
    if (item == queue.end()) return {};
    auto task = std::move(*item);
    queue.erase(item);
    worker.lastGroup = task->context->group;
    if (!preReserved) {
        ++reserved;
        for (auto group = task->context->group.get(); group; group = group->parent.get()) group->activate();
    } else if (task->assistant) {
        for (auto group = task->context->group.get(); group; group = group->parent.get()) {
            --group->idleAssistants;
            group->activate();
        }
    }
    countActive();
    return task;
}

bool Scheduler::State::enter(Group& group) {
    std::lock_guard lock(mutex);
    if (reserved == capacity || nativeWaiting || !admitsCompute(group)) return false;
    ++reserved;
    for (auto scope = &group; scope; scope = scope->parent.get()) scope->activate();
    countActive();
    return true;
}

void Scheduler::State::countActive() noexcept {
    const auto current = active.fetch_add(1, std::memory_order_relaxed) + 1;
    peak.store(std::max(peak.load(std::memory_order_relaxed), current), std::memory_order_relaxed);
    sequence.fetch_add(1, std::memory_order_relaxed);
}

void Scheduler::State::leave(const Task::State& task) noexcept {
    {
        std::lock_guard lock(mutex);
        if (!task.native) {
            --reserved;
            for (auto group = task.context->group.get(); group; group = group->parent.get()) --group->active;
        } else if (task.assistant) {
            for (auto group = task.context->group.get(); group; group = group->parent.get()) {
                --group->active;
                ++group->idleAssistants;
            }
        }
        active.fetch_sub(1, std::memory_order_relaxed);
        sequence.fetch_add(1, std::memory_order_relaxed);
    }
    wake();
}

std::size_t Scheduler::State::reserveNative(std::size_t requested, bool exact,
                                             const Cancellation& cancellation, Clock::time_point deadline,
                                             WaitStatus& status, bool observeOwner) {
    std::unique_lock lock(mutex);
    ++nativeWaiting;
    const auto finishWaiting = [&] {
        --nativeWaiting;
        ++wakeVersion;
        changed.notify_all();
    };
    std::size_t granted = 0;
    try {
        for (;;) {
            if (stopping || stopped(cancellation) || (observeOwner && stopped(externalOwner))) {
                status = WaitStatus::Cancelled;
                break;
            }
            if (expired(deadline)) {
                status = WaitStatus::Timeout;
                break;
            }
            if (capacity - reserved >= (exact ? requested : 1)) {
                granted = std::min(requested, capacity - reserved);
                reserved += granted;
                countActive();
                break;
            }
            const auto nextCheck = Clock::now() + pollInterval;
            changed.wait_until(lock, deadline == Clock::time_point{} ? nextCheck : std::min(deadline, nextCheck));
        }
    } catch (...) {
        finishWaiting();
        throw;
    }
    finishWaiting();
    return granted;
}

void Scheduler::State::releaseNative(std::size_t granted, bool restoreOwner) noexcept {
    {
        std::lock_guard lock(mutex);
        if (restoreOwner) {
            // The native driver already owns a slot. Transfer it back directly.
            externalComputeHeld = true;
            reserved -= granted - 1;
        } else {
            reserved -= granted;
            active.fetch_sub(1, std::memory_order_relaxed);
            sequence.fetch_add(1, std::memory_order_relaxed);
        }
    }
    wake();
}

std::size_t Scheduler::State::borrowNativeHelpers(Group& group, std::size_t requested) {
    std::lock_guard lock(mutex);
    if (stopping || nativeWaiting || !requested || reserved == capacity) return 0;
    // Prefer starting an eligible language task to giving its slot to an
    // existing caller. Unused capacity can still help a small ensemble.
    if (std::any_of(queue.begin(), queue.end(), [](const auto& task) {
        return !task->native && admitsCompute(*task->context->group);
    })) return 0;
    auto granted = std::min({requested, capacity - reserved, maxTasks - tasks.size()});
    for (auto scope = &group; scope; scope = scope->parent.get()) {
        granted = std::min({granted, scope->workers - scope->active - scope->idleAssistants,
                            maxTasksPerGroup - scope->outstanding});
    }
    reserved += granted;
    for (auto scope = &group; scope; scope = scope->parent.get()) scope->idleAssistants += granted;
    return granted;
}

void Scheduler::State::releaseNativeHelpers(Group& group, std::size_t helpers) noexcept {
    {
        std::lock_guard lock(mutex);
        reserved -= helpers;
        for (auto scope = &group; scope; scope = scope->parent.get()) scope->idleAssistants -= helpers;
    }
    wake();
}

bool Scheduler::State::pauseExternal() noexcept {
    if (!externalComputeHeld) return false;
    externalComputeHeld = false;
    releaseNative(1);
    return true;
}

void Scheduler::State::resumeExternal() {
    WaitStatus status = WaitStatus::Ready;
    externalComputeHeld = reserveNative(1, false, {}, {}, status, false) != 0;
}

void Scheduler::State::finish(Task::State& task, Status result, std::exception_ptr error) noexcept {
    {
        std::lock_guard lock(mutex);
        task.error = std::move(error);
        task.completion.store(++completion, std::memory_order_relaxed);
        task.status.store(result, std::memory_order_release);
        for (auto group = task.context->group.get(); group; group = group->parent.get()) --group->outstanding;
        tasks.erase(task.context->id);
    }
    wake();
}

void Scheduler::State::wake() noexcept {
    {
        std::lock_guard lock(mutex);
        ++wakeVersion;
    }
    changed.notify_all();
}

Task::Task(std::shared_ptr<State> state) : state_(std::move(state)) {}
TaskId Task::id() const noexcept { return state_->context->id; }
TaskId Task::parent() const noexcept { return state_->context->parent ? state_->context->parent->id : 0; }
std::uint64_t Task::completion() const noexcept { return done() ? state_->completion.load(std::memory_order_relaxed) : 0; }
Status Task::status() const noexcept { return state_->status.load(std::memory_order_acquire); }
bool Task::done() const noexcept {
    const auto current = status();
    return current == Status::Completed || current == Status::Failed || current == Status::Cancelled;
}

bool Task::cancellationRequested() const noexcept {
    return state_->context->stopped->load(std::memory_order_acquire);
}
void Task::cancel() noexcept {
    state_->context->stopped->store(true, std::memory_order_relaxed);
    notify();
}

WaitStatus Task::wait(Clock::time_point deadline) const {
    AwaitEdge edge(id());
    return waitUntil([this] { return done(); }, {}, deadline);
}

void Task::join() const {
    AwaitEdge edge(id());
    waitUntil([this] { return done(); }, {}, {}, false, false);
}

std::exception_ptr Task::failure() const noexcept { return done() ? state_->error : nullptr; }

Scheduler& Scheduler::instance() {
    waitGraph();
    static Scheduler scheduler;
    return scheduler;
}

Scheduler::Scheduler() : state_(std::make_unique<State>()) {}
Scheduler::~Scheduler() = default;

std::shared_ptr<Group> Scheduler::makeGroup(std::size_t workers) const {
    auto group = std::make_shared<Group>();
    group->parent = logical ? logical->group : nullptr;
    const auto limit = group->parent ? group->parent->workers : state_->capacity;
    group->workers = resolveWorkerRequest(workers, limit);
    return group;
}

std::shared_ptr<Task> Scheduler::submit(std::function<void()> action, Options options) {
    return submitImpl(std::move(action), std::move(options), false);
}

std::shared_ptr<Task> Scheduler::submitImpl(std::function<void()> action, Options options, bool native, bool assistant) {
    if (!action) throw std::invalid_argument("A task action is required.");
    const auto workerLimit = resolveWorkerRequest(options.workers, state_->capacity);
    auto task = std::make_shared<Task::State>();
    task->context = std::make_shared<LogicalContext>();
    task->context->parent = logical;
    task->context->group = options.group ? std::move(options.group)
        : logical && !options.workers ? logical->group : makeGroup(workerLimit);
    if (logical && !native) {
        auto scope = task->context->group.get();
        while (scope && scope != logical->group.get()) scope = scope->parent.get();
        if (!scope) throw std::invalid_argument("A descendant task cannot escape its compute group.");
    }
    task->context->external = std::move(options.cancellation);
    task->context->inheritCancellation = options.inheritCancellation;
    if (!logical && !native && options.inheritCancellation) task->context->originatingOwner = externalOwner;
    task->context->deadline = options.deadline;
    task->action = std::move(action);
    task->native = native;
    task->assistant = assistant;
    auto result = std::shared_ptr<Task>(new Task(task));
    {
        std::lock_guard lock(state_->mutex);
        if (state_->stopping) throw std::runtime_error("The task scheduler is stopping.");
        if (state_->tasks.size() >= maxTasks || !admitsTask(*task->context->group)) {
            if (assistant) return {};
            throw std::runtime_error("The outstanding task and continuation budget is exhausted.");
        }
        if (state_->lastId == externalIdStart - 1) throw std::runtime_error("The task identifier budget is exhausted.");
        if (!state_->service.joinable()) state_->service = std::thread([state = state_.get()] { state->monitor(); });
        const auto& group = *task->context->group;
        const auto extra = native || group.outstanding < group.workers ? 1 : 0;
        state_->growWorkers(std::min(state_->capacity, state_->workers.size() + extra));
        task->context->id = ++state_->lastId;
        state_->tasks.emplace(task->context->id, task);
        try {
            state_->queue.push_back(task);
        } catch (...) {
            state_->tasks.erase(task->context->id);
            throw;
        }
        for (auto group = task->context->group.get(); group; group = group->parent.get()) ++group->outstanding;
    }
    notify();
    return result;
}

std::size_t Scheduler::workerCount() const noexcept { return state_->capacity; }

GroupActivity Scheduler::groupActivity(const Group& group) const {
    std::lock_guard lock(state_->mutex);
    return {group.workers,group.active,group.peak};
}

Activity Scheduler::activity() const noexcept {
    return {state_->active.load(std::memory_order_relaxed), state_->peak.load(std::memory_order_relaxed),
            state_->sequence.load(std::memory_order_relaxed), state_->nativeWaiting.load(std::memory_order_relaxed)};
}

TaskId currentTaskId() noexcept { return logical ? logical->id : 0; }

TaskId currentOwnerId() noexcept {
    if (logical) return logical->id;
    static thread_local const auto owner = nextExternalId.fetch_add(1, std::memory_order_relaxed);
    return owner;
}
Cancellation currentCancellation() noexcept { return logical ? logical->stopped : externalOwner; }
bool cancellationRequested() noexcept { return logical ? cancelled(logical.get()) : stopped(externalOwner); }
bool canUseIdleNativeWorkers() noexcept { return logical && !nativeDepth && !logical->guards; }

void notify() noexcept { Scheduler::instance().state_->wake(); }

WaitStatus waitUntil(const std::function<bool()>& predicate, const Cancellation& cancellation,
                     Clock::time_point deadline, bool allowGuard, bool observeCurrentCancellation) {
    WaitRequest request{predicate, cancellation, deadline, observeCurrentCancellation, WaitStatus::Ready, {}};
    auto& state = *Scheduler::instance().state_;
    struct RestoreExternal {
        Scheduler::State& state;
        bool paused = false;
        ~RestoreExternal() { if (paused) state.resumeExternal(); }
    } owner{state};
    while (!ready(request, logical.get())) {
        if (nativeDepth) throw std::logic_error("This native call or owner callback cannot suspend.");
        if (!allowGuard && holdsGuard()) throw std::logic_error("A task cannot suspend while holding an ordinary guard.");
        if (suspendHere) {
            if (std::uncaught_exceptions() || std::current_exception())
                throw std::logic_error("A task cannot suspend during C++ exception handling.");
            suspendHere(request);
            break;
        }
        if (!owner.paused) owner.paused = state.pauseExternal();
        std::unique_lock lock(state.mutex);
        auto delay = Clock::now() + pollInterval;
        if (deadline != Clock::time_point{}) delay = std::min(deadline, delay);
        state.changed.wait_until(lock, delay);
    }
    if (request.error) std::rethrow_exception(request.error);
    return request.result;
}

void addHeldGuard() { ++(logical ? logical->guards : externalGuards); }
void removeHeldGuard() noexcept {
    auto& held = logical ? logical->guards : externalGuards;
    if (held) --held;
}

bool holdsGuard() noexcept { return (logical ? logical->guards : externalGuards) != 0; }

ExternalCancellation::ExternalCancellation(Cancellation token) noexcept {
    if (logical) return;
    previous_ = std::exchange(externalOwner, std::move(token));
    installed_ = true;
}

ExternalCancellation::~ExternalCancellation() {
    if (installed_) externalOwner = std::move(previous_);
}

ExternalInterpreterCompute::ExternalInterpreterCompute() {
    if (logical || externalComputeHeld || nativeDepth) return;
    Scheduler::instance().state_->resumeExternal();
    installed_ = true;
}

ExternalInterpreterCompute::~ExternalInterpreterCompute() {
    if (installed_) Scheduler::instance().state_->pauseExternal();
}

ExternalInterpreterPause::ExternalInterpreterPause() {
    if (!logical && !nativeDepth && !externalGuards)
        paused_ = Scheduler::instance().state_->pauseExternal();
}

ExternalInterpreterPause::~ExternalInterpreterPause() {
    if (paused_) Scheduler::instance().state_->resumeExternal();
}

NativeZone::NativeZone() noexcept { ++nativeDepth; }
NativeZone::~NativeZone() { --nativeDepth; }

NativeComputeReservation::NativeComputeReservation(std::size_t requested, bool exact,
                                                     Cancellation cancellation, Clock::time_point deadline)
    : cancellation_(std::move(cancellation)), deadline_(deadline) {
    if (logical) throw std::logic_error("A scheduled task already owns its compute slot.");
    if (!requested) throw std::invalid_argument("A native compute reservation requires at least one slot.");
    auto& scheduler = Scheduler::instance();
    const auto wanted = resolveWorkerRequest(requested, scheduler.workerCount());
    admission_ = admission();
    if (admission_ != WaitStatus::Ready) return;
    pending_.reserve(wanted - 1);
    auto& state = *scheduler.state_;
    restoreOwner_ = state.pauseExternal();
    try { granted_ = state.reserveNative(wanted, exact, cancellation_, deadline_, admission_); }
    catch (...) {
        if (restoreOwner_) state.resumeExternal();
        throw;
    }
}

NativeComputeReservation::NativeComputeReservation(std::size_t requested, IdleHelpers,
                                                     Cancellation cancellation)
    : cancellation_(std::move(cancellation)) {
    if (!canUseIdleNativeWorkers() || !requested)
        throw std::logic_error("Idle native helpers require an active language task and a worker allowance.");
    auto& scheduler = Scheduler::instance();
    const auto wanted = resolveWorkerRequest(requested, logical->group->workers);
    admission_ = admission();
    if (admission_ != WaitStatus::Ready) return;
    pending_.reserve(wanted - 1);
    assistantGroup_ = logical->group;
    granted_ = 1 + scheduler.state_->borrowNativeHelpers(*assistantGroup_, wanted - 1);
}

WaitStatus NativeComputeReservation::admission() const noexcept {
    if (admission_ != WaitStatus::Ready) return admission_;
    if (stopped(cancellation_) || cancellationRequested()) return WaitStatus::Cancelled;
    return expired(deadline_) ? WaitStatus::Timeout : WaitStatus::Ready;
}

NativeComputeReservation::~NativeComputeReservation() {
    drain();
    if (assistantGroup_) {
        if (granted_ > 1) Scheduler::instance().state_->releaseNativeHelpers(*assistantGroup_, granted_ - 1);
    } else if (granted_) Scheduler::instance().state_->releaseNative(granted_, restoreOwner_);
}

std::shared_ptr<Task> NativeComputeReservation::submit(std::function<void()> action) {
    if (!granted_ || pending_.size() >= granted_ - 1) throw std::logic_error("No reserved native worker slot remains.");
    auto task = Scheduler::instance().submitImpl(std::move(action), {}, true, bool(assistantGroup_));
    if (task) pending_.push_back(task);
    return task;
}

std::exception_ptr NativeComputeReservation::drain(const std::function<void()>& service) noexcept {
    if (pending_.empty()) return {};
    auto& state = *Scheduler::instance().state_;
    std::exception_ptr failure;
    for (;;) {
        if (service) {
            try { service(); }
            catch (...) { if (!failure) failure = std::current_exception(); }
        }
        std::unique_lock lock(state.mutex);
        if (std::all_of(pending_.begin(), pending_.end(), [](const auto& task) { return task->done(); })) break;
        state.changed.wait_for(lock, pollInterval);
    }
    for (const auto& task : pending_) if (!failure) failure = task->failure();
    pending_.clear();
    return failure;
}

} // namespace penta::runtime::tasks
