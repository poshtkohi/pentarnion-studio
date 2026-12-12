#include "runtime/task_scheduler.hpp"
#include "runtime/thread_budget.hpp"

#include <atomic>
#include <cfenv>
#include <chrono>
#include <cstring>
#include <future>
#include <iostream>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <thread>

namespace {
using namespace penta::runtime;
using namespace tasks;
using namespace std::chrono_literals;

void require(bool correct, const char* reason) {
    if (!correct) throw std::runtime_error(reason);
}

void finish(const std::shared_ptr<Task>& task) {
    if (task->wait(Clock::now() + 5s) != WaitStatus::Ready) {
        task->cancel();
        task->join();
        throw std::runtime_error("Timed out while waiting for a scheduled operation.");
    }
    if (auto failure = task->failure()) std::rethrow_exception(failure);
    require(task->status() == Status::Completed, "The scheduled operation must complete.");
}

void oneWorkerBuffer() {
    struct Shared {
        std::mutex mutex;
        std::optional<int> slot;
        int consumed = 0;
        std::thread::id producerThread;
        std::thread::id consumerThread;
    } shared;
    auto& scheduler = Scheduler::instance();
    Options options;
    options.group = scheduler.makeGroup(1);
    options.deadline = Clock::now() + 4s;
    auto producer = scheduler.submit([&] {
        shared.producerThread = std::this_thread::get_id();
        for (int value = 1; value <= 200; ++value) {
            require(waitUntil([&] { std::lock_guard lock(shared.mutex); return !shared.slot; }) == WaitStatus::Ready,
                    "A one-slot producer must resume when its consumer frees space.");
            {
                std::lock_guard lock(shared.mutex);
                shared.slot = value;
            }
            notify();
            require(std::this_thread::get_id() == shared.producerThread, "A resumed activation must remain pinned.");
        }
    }, options);
    auto consumer = scheduler.submit([&] {
        shared.consumerThread = std::this_thread::get_id();
        for (int value = 1; value <= 200; ++value) {
            require(waitUntil([&] { std::lock_guard lock(shared.mutex); return shared.slot.has_value(); }) == WaitStatus::Ready,
                    "The consumer must resume when the next value arrives.");
            {
                std::lock_guard lock(shared.mutex);
                require(*shared.slot == value, "Successive resumptions must preserve the task's local loop state.");
                shared.slot.reset();
                shared.consumed = value;
            }
            notify();
            require(std::this_thread::get_id() == shared.consumerThread, "The consumer must remain pinned after it waits.");
        }
    }, options);
    auto settled = waitUntil([&] { return producer->done() && consumer->done(); }, {}, Clock::now() + 5s);
    if (settled != WaitStatus::Ready) {
        producer->cancel();
        consumer->cancel();
        producer->join();
        consumer->join();
    }
    require(settled == WaitStatus::Ready, "A full one-slot channel must make forward progress with one compute slot.");
    finish(producer);
    finish(consumer);
    require(shared.consumed == 200 && producer->completion() != consumer->completion(), "Each completion is sequenced once.");
}

void nestedAndCancellation() {
    auto& scheduler = Scheduler::instance();
    Options one;
    one.group = scheduler.makeGroup(1);
    one.deadline = Clock::now() + 3s;
    auto parent = scheduler.submit([&] {
        const auto id = currentTaskId();
        int originalFrame = 7;
        auto child = scheduler.submit([&] { originalFrame *= 6; });
        require(child->parent() == id, "A nested object's parent must identify its logical task.");
        child->join();
        require(child->status() == Status::Completed && originalFrame == 42 && currentTaskId() == id,
                "A parent awaiting a child must release the group's only compute slot.");
    }, one);
    finish(parent);

    auto external = std::make_shared<std::atomic_bool>();
    Options options;
    options.group = scheduler.makeGroup(1);
    options.cancellation = external;
    std::atomic_bool entered{false};
    std::atomic_bool cleaned{false};
    auto cancelledTask = scheduler.submit([&] {
        struct Cleanup {
            std::atomic_bool& complete;
            ~Cleanup() { complete = true; }
        } cleanup{cleaned};
        entered = true;
        notify();
        require(waitUntil([] { return false; }) == WaitStatus::Cancelled, "An external stop must release a parked task.");
    }, options);
    const auto admitted = waitUntil([&] { return entered.load(); }, {}, Clock::now() + 3s);
    external->store(true);
    notify();
    cancelledTask->join();
    require(admitted == WaitStatus::Ready && cleaned && cancelledTask->status() == Status::Cancelled,
            "Cancellation must resume and unwind each owned task frame.");

    std::atomic_bool observed{false};
    auto deadline = scheduler.submit([&] {
        const auto token = currentCancellation();
        const auto timeout = Clock::now() + 3s;
        while (!token->load() && Clock::now() < timeout) std::this_thread::yield();
        observed = token->load();
    }, {nullptr, 1, Clock::now() + 150ms, {}});
    deadline->join();
    require(observed && deadline->status() == Status::Cancelled,
            "A running native caller must be able to poll its cancellation token after a deadline expires.");
}

void invalidSuspensionAndAwait() {
    auto& scheduler = Scheduler::instance();
    auto task = scheduler.submit([] {
        bool rejected = false;
        addHeldGuard();
        try { waitUntil([] { return false; }); }
        catch (const std::logic_error&) { rejected = true; }
        removeHeldGuard();
        require(rejected, "An ordinary guard must prohibit a pending suspension.");
        rejected = false;
        try {
            throw std::runtime_error("catch scope");
        } catch (const std::runtime_error&) {
            try { waitUntil([] { return false; }); }
            catch (const std::logic_error&) { rejected = true; }
        }
        require(rejected, "Fiber switching must not carry OS-thread exception state into another activation.");
        rejected = false;
        {
            NativeZone zone;
            try { waitUntil([] { return false; }); }
            catch (const std::logic_error&) { rejected = true; }
        }
        require(rejected, "A thread-affine native callback must reject a pending suspension.");
    });
    finish(task);

    Options same;
    same.group = scheduler.makeGroup(1);
    const auto limit = Clock::now() + 3s;
    same.deadline = limit;
    std::shared_ptr<Task> left, right;
    std::atomic_bool published{false};
    std::atomic_int caught{0};
    auto attempt = [&](const std::shared_ptr<Task>& other) {
        require(waitUntil([&] { return published.load(); }) == WaitStatus::Ready, "Both dependency handles are published.");
        try { require(other->wait(limit) == WaitStatus::Ready, "The invalid edge must fail before the deadline."); }
        catch (const std::logic_error&) { ++caught; }
    };
    left = scheduler.submit([&] { attempt(right); }, same);
    right = scheduler.submit([&] { attempt(left); }, same);
    published = true;
    notify();
    finish(left);
    finish(right);
    require(caught == 1, "One explicit wait edge must be rejected when it closes a dependency cycle.");
}

void boundedAdmission() {
    auto& scheduler = Scheduler::instance();
    Options limit;
    limit.group = scheduler.makeGroup(1);
    const auto owner = scheduler.submit([&] {
        std::vector<std::shared_ptr<Task>> jobs;
        jobs.reserve(512);
        for (int n = 0; n != 511; ++n) jobs.push_back(scheduler.submit([] {}));
        bool rejected = false;
        try { jobs.push_back(scheduler.submit([] {})); }
        catch (const std::runtime_error&) { rejected = true; }
        for (const auto& job : jobs) job->cancel();
        for (const auto& job : jobs) job->join();
        require(rejected, "The group must reject a 513th outstanding activation without stranding queued work.");
        const auto recovered = scheduler.submit([] {});
        recovered->join();
        require(recovered->status() == Status::Completed, "Completed or cancelled tasks must return admission budget to their group.");
    }, limit);
    finish(owner);
}

void actualOverlap() {
    auto& scheduler = Scheduler::instance();
    if (scheduler.workerCount() < 2) return;
    std::atomic_int arrived{0};
    std::thread::id threads[2];
    auto operand = [&](int index) {
        threads[index] = std::this_thread::get_id();
        ++arrived;
        const auto abort = Clock::now() + 3s;
        while (arrived != 2 && Clock::now() < abort) std::this_thread::yield();
        require(arrived == 2, "Both non-suspending compute activations must be active at once.");
    };
    auto a = scheduler.submit([&] { operand(0); });
    auto b = scheduler.submit([&] { operand(1); });
    finish(a);
    finish(b);
    require(threads[0] != threads[1], "Independent CPU work executes on two actual workers.");
}

struct RangeContext {
    std::atomic_int calls{0};
    int marker = 0;
    int result = PENTA_NUMERIC_OK;
    std::atomic_int* rendezvous = nullptr;
};

int nativeRange(void* raw, std::uint64_t begin, std::uint64_t end, char* error, std::uint64_t capacity) {
    auto& context = *static_cast<RangeContext*>(raw);
    if (context.rendezvous && begin == 0) {
        ++*context.rendezvous;
        const auto abort = Clock::now() + 3s;
        while (*context.rendezvous != 2 && Clock::now() < abort) std::this_thread::yield();
    }
    context.calls.fetch_add(static_cast<int>(end - begin));
    if (context.result != PENTA_NUMERIC_OK && capacity >= 2) {
        error[0] = static_cast<char>(context.marker);
        error[1] = '\0';
    }
    return context.result;
}

void nativeFacade() {
    auto& pool = ThreadBudget::instance();
    auto& scheduler = Scheduler::instance();
    auto one = scheduler.makeGroup(1);
    auto inner = scheduler.submit([&] {
        RangeContext call;
        ParallelStatistics statistics;
        std::string error;
        require(ThreadBudget::backendThreadLimit(4) == 1, "Scheduled native work owns one compute slot.");
        require(pool.run(800, 2048, nativeRange, &call, {4, 1}, {}, statistics, error) == PENTA_NUMERIC_OK && call.calls == 800,
                "A scheduled task can synchronously dispatch ordinary native work with one compute slot.");
    }, {nullptr, 1, {}, one});
    finish(inner);
    require(ThreadBudget::effectiveThreads(128) == std::min<std::size_t>(128, scheduler.workerCount()) &&
                ThreadBudget::backendThreadLimit(128) <= ParallelSettings::maximumThreads,
            "The process worker limit and the legacy binary ABI cap must be distinct.");
    if (scheduler.workerCount() < 2) return;

    std::atomic_int arrived{0};
    auto caller = [&](char marker, int status) {
        RangeContext context;
        context.marker = marker;
        context.result = status;
        context.rendezvous = &arrived;
        ParallelStatistics statistics;
        std::string error;
        const auto result = pool.run(4, 2048, nativeRange, &context, {1, 1}, {}, statistics, error);
        require(result == status && statistics.threadsUsed == 1, "Concurrent raw contexts must have isolated status and counts.");
        if (status) require(error == std::string(1, marker), "Errors from a native invocation must stay in that invocation.");
        else require(error.empty() && context.calls == 4, "Successful calls must settle their complete ranges before returning.");
    };
    auto a = std::async(std::launch::async, caller, 'a', PENTA_NUMERIC_ARGUMENT);
    auto b = std::async(std::launch::async, caller, 'b', PENTA_NUMERIC_OK);
    a.get();
    b.get();
    require(arrived == 2, "Unrelated native callers must overlap when two compute slots are available.");

    RangeContext multiple;
    ParallelStatistics statistics;
    std::string error;
    require(pool.run(1024, 2048, nativeRange, &multiple, {4, 1}, {}, statistics, error) == PENTA_NUMERIC_OK && multiple.calls == 1024,
            "Reserved worker callbacks must drain before returning a raw stack-owned native context.");
    require(statistics.effectiveThreads >= 2 && statistics.threadsUsed <= statistics.effectiveThreads,
            "Per-call native participants must be bounded by their exact grant.");
}

void idleNativeHelpers() {
    auto& scheduler = Scheduler::instance();
    const auto group = scheduler.makeGroup(2);
    const bool canAssist = scheduler.workerCount() > 1;
    auto owner = scheduler.submit([&] {
        struct Range {
            std::atomic_size_t count{0};
            std::atomic_size_t arrivals{0};
            bool canAssist;
        } range{{},{},canAssist};
        const auto work = [](void* raw, std::uint64_t begin, std::uint64_t end, char*, std::uint64_t) -> int {
            auto& range = *static_cast<Range*>(raw);
            if (range.canAssist && begin < 2) {
                ++range.arrivals;
                const auto deadline = Clock::now() + 2s;
                while (range.arrivals < 2 && Clock::now() < deadline) std::this_thread::yield();
                if (range.arrivals < 2) return PENTA_NUMERIC_INTERNAL;
            }
            range.count += end - begin;
            return PENTA_NUMERIC_OK;
        };
        ParallelStatistics stats;
        std::string error;
        require(ThreadBudget::instance().run(32, 2048, work, &range, {4, 1, true}, {}, stats, error) == PENTA_NUMERIC_OK && range.count == 32,
                "A scheduled driver must finish all ranges with or without spare capacity.");
        require(stats.effectiveThreads == (canAssist ? 2u : 1u) && stats.peakActiveThreads == stats.effectiveThreads,
                "Spare native assistance must obey the owner group's cap and count actual participants.");
        require(scheduler.groupActivity(*group).active == 1, "Borrowed capacity must return before raw callback state leaves scope.");

        NativeZone zone;
        require(!canUseIdleNativeWorkers(), "Native callbacks cannot borrow workers recursively.");
        RangeContext inlineWork;
        require(ThreadBudget::instance().run(32, 2048, nativeRange, &inlineWork, {4, 1, true}, {}, stats, error) == PENTA_NUMERIC_OK && inlineWork.calls == 32,
                "An opted-in operation inside a native callback must still run inline.");
    }, {nullptr, 0, {}, group});
    finish(owner);
    require(scheduler.groupActivity(*group).active == 0, "The group must release its owner and all assistants.");
}

#if defined(_WIN32)
void windowsFiberFloatingEnvironment() {
    const auto keepsExtraPrecision = [] {
        const volatile long double one = 1.0L;
        const volatile long double extra = 0x1p-60L;
        return one + extra != one;
    };
    const bool nativePrecision = keepsExtraPrecision();
    const int nativeRounding = std::fegetround();
    auto& scheduler = Scheduler::instance();
    const auto group = scheduler.makeGroup(1);
    std::atomic_bool siblingDone{false};
    const auto first = scheduler.submit([&] {
        require(keepsExtraPrecision() == nativePrecision && std::fegetround() == nativeRounding,
                "A new Windows fiber must use the native worker's floating-point environment.");
        require(std::fesetround(FE_DOWNWARD) == 0, "The task can choose its own rounding mode.");
        require(waitUntil([&] { return siblingDone.load(); }, {}, Clock::now() + 3s) == WaitStatus::Ready,
                "The fiber must yield to its sibling.");
        require(std::fegetround() == FE_DOWNWARD, "A resumed fiber must retain its task's rounding mode.");
        require(std::fesetround(nativeRounding) == 0, "The task restores its original rounding mode.");
    }, {nullptr, 1, {}, group});
    const auto second = scheduler.submit([&] {
        require(keepsExtraPrecision() == nativePrecision && std::fegetround() == nativeRounding,
                "Another Windows fiber must inherit the native baseline.");
        siblingDone.store(true);
        notify();
    }, {nullptr, 1, {}, group});
    finish(first);
    finish(second);
}
#endif

void cpuLimitsAndAdmission() {
    for (const std::size_t limit : {1, 2, 64, 65, 256}) {
        require(resolveCpuCapabilities(limit, 0, 0, 0).workerLimit == limit, "The detected host limit must be respected.");
        require(resolveCpuCapabilities(512, limit, 0, 0).workerLimit == limit, "Process affinity is a CPU ceiling.");
        require(resolveCpuCapabilities(512, 0, limit, 0).workerLimit == limit, "The CPU quota is a CPU ceiling.");
        require(resolveCpuCapabilities(512, 0, 0, limit).workerLimit == limit, "The environment can lower the ceiling.");
        require(resolveWorkerRequest(0, limit) == limit && resolveWorkerRequest(256, limit) == limit,
                "Automatic and explicit valid requests are bounded by the allowance.");
        require(legacyWorkerRequest(limit) == std::min<std::size_t>(64, limit), "The old native ABI remains bounded.");
    }
    require(resolveCpuCapabilities(0, 0, 0, 0).workerLimit == 1, "Unknown CPU discovery must remain usable.");
    require(resolveCpuCapabilities(512, 96, 65, 257).workerLimit == 65, "Invalid environment values must be ignored.");
    require(resolveCpuCapabilities(512, 96, 65, 64).workerLimit == 64, "Overlapping constraints use the tightest ceiling.");
    require(legacyWorkerRequest(0) == 0, "The automatic mode must cross the legacy adapter unchanged.");

    auto& scheduler = Scheduler::instance();
    const auto limit = scheduler.workerCount();
    const auto activeBefore = scheduler.activity().active;
    require(cpuCapabilities().workerLimit == limit, "The scheduler must use the reported process capacity.");
    bool rejected = false;
    try { scheduler.makeGroup(maximumWorkers + 1); }
    catch (const std::invalid_argument&) { rejected = true; }
    require(rejected, "The global maximum must also constrain requests when the process capacity is lower.");

    auto& budget = ThreadBudget::instance();
    if (limit > 1) {
        std::promise<std::size_t> callback;
        auto arrived = callback.get_future();
        std::future<WaitStatus> second;
        bool overlapped = false;
        {
            NativeComputeReservation incumbent(limit - 1, true);
            second = std::async(std::launch::async, [&] {
                return budget.withReservation(1, {}, [&](std::size_t granted) { callback.set_value(granted); });
            });
            overlapped = arrived.wait_for(3s) == std::future_status::ready;
            if (overlapped) require(arrived.get() == 1, "A native caller must receive its requested one slot.");
        }
        require(second.get() == WaitStatus::Ready && overlapped,
                "A one-slot native caller must run while an incumbent holds the other slots.");

        NativeComputeReservation incumbent(limit - 1, true);
        // Use another owner so it cannot accidentally reuse the incumbent.
        auto partial = std::async(std::launch::async, [&] {
            std::size_t observed = 0;
            const auto status = budget.withReservation(limit, {}, [&](std::size_t granted) {
                observed = granted;
                require(ThreadBudget::backendThreadLimit(limit) == granted, "The backend must see only the actual grant.");
            }, Clock::now() + 3s);
            return status == WaitStatus::Ready && observed == 1;
        });
        require(partial.get(), "A flexible native request must accept available capacity.");
    }

    if (limit > 1) {
        require(budget.withReservation(2, {}, [&](std::size_t outer) {
            require(outer == 2, "A free budget must admit the requested outer slots.");
            require(budget.withReservation(1, {}, [&](std::size_t inner) {
                RangeContext input;
                ParallelStatistics statistics;
                std::string error;
                require(inner == 1 && ThreadBudget::backendThreadLimit(2) == 1,
                        "The inner backend must honor its one-slot grant.");
                require(budget.run(10, 2048, nativeRange, &input, {2, 1}, {}, statistics, error) == PENTA_NUMERIC_OK &&
                            statistics.effectiveThreads == 1 && input.calls == 10,
                        "An inner backend callback cannot dispatch beyond its granted slots.");
            }) == WaitStatus::Ready, "A nested lease must complete.");
            require(ThreadBudget::backendThreadLimit(2) == outer, "The outer allowance must be restored.");
        }) == WaitStatus::Ready, "A free budget must admit the outer lease.");
    }

    std::future<WaitStatus> queued;
    bool sawWait = false;
    bool settledWhileFull = false;
    std::atomic_int calls{0};
    const auto cancel = std::make_shared<std::atomic_bool>();
    {
        NativeComputeReservation incumbent(limit, true);
        queued = std::async(std::launch::async, [&] {
            return budget.withReservation(1, cancel, [&](std::size_t) { ++calls; }, Clock::now() + 5s);
        });
        const auto watchdog = Clock::now() + 3s;
        while (scheduler.activity().waitingNative == 0 && Clock::now() < watchdog) std::this_thread::yield();
        sawWait = scheduler.activity().waitingNative != 0;
        cancel->store(true);
        settledWhileFull = queued.wait_for(1s) == std::future_status::ready;
        auto timeout = std::async(std::launch::async, [&] {
            return budget.withReservation(1, {}, [&](std::size_t) { ++calls; }, Clock::now() + 35ms);
        });
        require(timeout.get() == WaitStatus::Timeout, "A fully held budget must honor a waiting native deadline.");
    }
    require(sawWait && settledWhileFull && queued.get() == WaitStatus::Cancelled && calls == 0,
            "Cancelling a waiting native caller must return before the incumbent releases, without a backend call.");
    require(budget.withReservation(1, cancel, [&](std::size_t) { ++calls; }) == WaitStatus::Cancelled && calls == 0,
            "Cancellation before acquisition must also suppress callbacks.");
    try {
        budget.withReservation(1, {}, [](std::size_t) { throw std::logic_error("callback failure"); });
        require(false, "A native exception must propagate.");
    } catch (const std::logic_error&) {}
    require(scheduler.activity().active == activeBefore && scheduler.activity().waitingNative == 0,
            "Cancellation, timeout and exceptions must return capacity exactly once.");
}

void externalInterpreter() {
    auto& scheduler = Scheduler::instance();
    const auto identity = currentOwnerId();
    auto other = std::async(std::launch::async, [] { return currentOwnerId(); });
    require(identity != 0 && identity != other.get() && currentTaskId() == 0,
            "Distinct foreground threads must have distinct lock-owner identities.");
    auto stopped = std::make_shared<std::atomic_bool>();
    {
        ExternalCancellation binding(stopped);
        ExternalInterpreterCompute owner;
        require(scheduler.activity().active == 1 && currentCancellation() == stopped,
                "The foreground interpreter must own one slot and an independent cancellation context.");
        finish(scheduler.submit([] {}));
        require(scheduler.activity().active == 1, "A foreground wait must release the slot and restore it before returning.");

        RangeContext call;
        ParallelStatistics statistics;
        std::string error;
        require(ThreadBudget::instance().run(7, 2048, nativeRange, &call, {2, 1}, {}, statistics, error) == 0 &&
                    call.calls == 7 && scheduler.activity().active == 1,
                "A synchronous native call must temporarily take over the foreground slot.");

        stopped->store(true);
        auto inherited = scheduler.submit([] {});
        Options independent;
        independent.inheritCancellation = false;
        auto detached = scheduler.submit([] {}, independent);
        inherited->join();
        detached->join();
        require(inherited->status() == Status::Cancelled && detached->status() == Status::Completed,
                "Detached jobs must keep an explicitly independent lifecycle.");
    }
    require(!currentCancellation() && scheduler.activity().active == 0,
            "The foreground binding must restore its scoped cancellation and compute reservation.");
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc > 1) {
            const auto expected = std::stoul(argv[1]);
            const auto& cpu = cpuCapabilities();
            std::cout << "host=" << cpu.hostProcessors << " affinity=" << cpu.affinityProcessors
                      << " quota=" << cpu.quotaWorkers << " environment=" << cpu.environmentLimit
                      << " effective=" << cpu.workerLimit << '\n';
            require(cpu.workerLimit == expected, "The detected CPU capacity differs from the expected limit.");
            if (argc > 2)
                require(cpu.affinityProcessors == std::stoul(argv[2]), "The affinity CPU count differs from its expected limit.");
        }
        cpuLimitsAndAdmission();
        oneWorkerBuffer();
        nestedAndCancellation();
        invalidSuspensionAndAwait();
        boundedAdmission();
        actualOverlap();
        nativeFacade();
        idleNativeHelpers();
#if defined(_WIN32)
        windowsFiberFloatingEnvironment();
#endif
        externalInterpreter();
        std::cout << "Task scheduler suspension, cancellation, isolation and native facade passed.\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
