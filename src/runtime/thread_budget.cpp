#include "thread_budget.hpp"
#include "task_scheduler.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace penta::runtime {
namespace {
thread_local bool insideNumericalCallback = false;
thread_local tasks::NativeComputeReservation* currentReservation = nullptr;
thread_local std::size_t nativeLeaseLimit = tasks::maximumWorkers;
thread_local const std::function<void()>* ownerPump = nullptr;

struct CallbackScope {
    bool previous = insideNumericalCallback;
    tasks::NativeZone zone;
    CallbackScope() { insideNumericalCallback = true; }
    ~CallbackScope() { insideNumericalCallback = previous; }
};

bool cancelled(const tasks::Cancellation& cancellation) noexcept {
    return (cancellation && cancellation->load(std::memory_order_relaxed)) || tasks::cancellationRequested();
}

struct Invocation {
    const std::size_t count;
    const std::size_t grain;
    const penta_numeric_range_task_v1 task;
    void* const context;
    const tasks::Cancellation cancellation;
    std::atomic_size_t next{0};
    std::atomic_size_t participants{0};
    std::atomic_size_t active{0};
    std::atomic_size_t peak{0};
    std::atomic_int status{PENTA_NUMERIC_OK};
    std::mutex errorMutex;
    std::string error;

    Invocation(std::size_t count, std::size_t grain, penta_numeric_range_task_v1 task,
               void* context, tasks::Cancellation cancellation)
        : count(count), grain(grain), task(task), context(context), cancellation(std::move(cancellation)) {}

    void work() noexcept {
        bool participated = false;
        CallbackScope scope;
        while (status.load(std::memory_order_relaxed) == PENTA_NUMERIC_OK) {
            if (cancelled(cancellation)) {
                int expected = PENTA_NUMERIC_OK;
                status.compare_exchange_strong(expected, PENTA_NUMERIC_CANCELLED);
                break;
            }
            auto begin = next.load(std::memory_order_relaxed);
            std::size_t end = begin;
            do {
                if (begin >= count) return;
                end = begin + std::min(grain, count - begin);
            } while (!next.compare_exchange_weak(begin, end, std::memory_order_relaxed));
            if (!participated) {
                participated = true;
                participants.fetch_add(1, std::memory_order_relaxed);
            }
            const auto now = active.fetch_add(1, std::memory_order_relaxed) + 1;
            auto maximum = peak.load(std::memory_order_relaxed);
            while (maximum < now && !peak.compare_exchange_weak(maximum, now, std::memory_order_relaxed)) {}
            char message[512]{};
            int result = PENTA_NUMERIC_INTERNAL;
            try { result = task(context, begin, end, message, sizeof(message)); }
            catch (...) { std::strncpy(message, "A numerical worker threw across its C ABI.", sizeof(message) - 1); }
            active.fetch_sub(1, std::memory_order_relaxed);
            if (result != PENTA_NUMERIC_OK) {
                int expected = PENTA_NUMERIC_OK;
                if (status.compare_exchange_strong(expected, result)) {
                    try {
                        const std::lock_guard lock(errorMutex);
                        error = message;
                    } catch (...) {}
                }
                break;
            }
        }
    }
};
} // namespace

ThreadBudget::~ThreadBudget() = default;

ThreadBudget& ThreadBudget::instance() {
    static ThreadBudget pool;
    return pool;
}

ThreadActivity ThreadBudget::activity() const noexcept {
    const auto observed = tasks::Scheduler::instance().activity();
    return {observed.active, observed.peak, observed.sequence};
}

bool ThreadBudget::inNumericalTask() noexcept {
    return insideNumericalCallback || tasks::currentTaskId() != 0;
}

std::size_t ThreadBudget::backendThreadLimit(std::size_t requested) {
    const auto effective = effectiveThreads(requested);
    if (inNumericalTask()) return 1;
    auto limit = std::min({effective, ParallelSettings::maximumThreads, nativeLeaseLimit,
                           tasks::Scheduler::instance().workerCount()});
    if (currentReservation) limit = std::min(limit, currentReservation->granted());
    return limit;
}

tasks::WaitStatus ThreadBudget::withReservation(std::size_t requested, const tasks::Cancellation& cancellation,
                                               const std::function<void(std::size_t)>& action,
                                               tasks::Clock::time_point deadline) {
    const auto wanted = backendThreadLimit(requested);
    const auto admission = [&] {
        if (cancelled(cancellation)) return tasks::WaitStatus::Cancelled;
        return deadline != tasks::Clock::time_point{} && tasks::Clock::now() >= deadline
            ? tasks::WaitStatus::Timeout : tasks::WaitStatus::Ready;
    };
    const auto invoke = [&](std::size_t granted) {
        const auto status = admission();
        if (status == tasks::WaitStatus::Ready) {
            struct LeaseScope {
                std::size_t previous = nativeLeaseLimit;
                explicit LeaseScope(std::size_t limit) { nativeLeaseLimit = limit; }
                ~LeaseScope() { nativeLeaseLimit = previous; }
            } allowance(granted);
            tasks::NativeZone zone;
            action(granted);
        }
        return status;
    };
    if (inNumericalTask() || currentReservation) return invoke(wanted);

    tasks::NativeComputeReservation reservation(wanted, false, cancellation, deadline);
    if (const auto status = reservation.admission(); status != tasks::WaitStatus::Ready) return status;
    struct Install {
        explicit Install(tasks::NativeComputeReservation& value) { currentReservation = &value; }
        ~Install() { currentReservation = nullptr; }
    } install(reservation);
    return invoke(reservation.granted());
}

void ThreadBudget::withReservation(const std::function<void()>& action) {
    // Serial native calls do not need to claim a legacy thread pool.
    const auto status = withReservation(1, {}, [&](std::size_t) { action(); });
    if (status != tasks::WaitStatus::Ready)
        throw std::runtime_error("Native compute admission cancelled.");
}

void ThreadBudget::withOwnerPump(const std::function<void()>& pump, const std::function<void()>& action) {
    struct Install {
        const std::function<void()>* previous = ownerPump;
        explicit Install(const std::function<void()>& value) { ownerPump = &value; }
        ~Install() { ownerPump = previous; }
    } install(pump);
    action();
}

std::size_t ThreadBudget::effectiveThreads(std::size_t requested) {
    return tasks::resolveWorkerRequest(requested, tasks::cpuCapabilities().workerLimit);
}

int ThreadBudget::run(std::size_t count, std::size_t cost, penta_numeric_range_task_v1 task, void* context,
                      const ParallelSettings& settings, const std::shared_ptr<std::atomic_bool>& cancellation,
                      ParallelStatistics& statistics, std::string& error) {
    const auto effective = effectiveThreads(settings.threads);
    if (!task) {
        error = "A numerical task callback is missing.";
        return PENTA_NUMERIC_ARGUMENT;
    }
    if (cancelled(cancellation)) {
        error = "Numerical execution cancelled.";
        return PENTA_NUMERIC_CANCELLED;
    }
    const auto workCost = std::max<std::size_t>(1, cost);
    const bool idleAssistance = settings.useIdleWorkers && !currentReservation &&
        !insideNumericalCallback && tasks::canUseIdleNativeWorkers();
    const bool nested = inNumericalTask() && !idleAssistance;
    Invocation call(count, nested ? 512 : std::clamp<std::size_t>(2048 / workCost, 1, 512), task, context, cancellation);
    if (nested) {
        // The backend's raw pointer and any leases stay on this owner. An
        // inner operation never waits for an extra compute participant.
        call.work();
    } else {
        statistics.requestedThreads = settings.threads;
        statistics.effectiveThreads = 1;
        statistics.lastElements = count;
        statistics.threadsUsed = statistics.peakActiveThreads = 0;
        if (count == 0) {
            ++statistics.serialCalls;
            return PENTA_NUMERIC_OK;
        }
        const auto threshold = std::max<std::size_t>(1, settings.serialThreshold);
        const bool parallel = effective > 1 && count > 1 && count >= ((threshold - 1) / workCost + 1);
        std::size_t wanted = parallel ? std::min(effective, (count - 1) / call.grain + 1) : 1;
        if (settings.threads == 0 && parallel) {
            const long double worthwhile = std::ceil(static_cast<long double>(count) * workCost / threshold);
            wanted = std::min(wanted, static_cast<std::size_t>(std::clamp<long double>(worthwhile, 2, effective)));
        }
        std::unique_ptr<tasks::NativeComputeReservation> reserved;
        if (idleAssistance)
            reserved = std::make_unique<tasks::NativeComputeReservation>(wanted, tasks::NativeComputeReservation::IdleHelpers{}, cancellation);
        else if (!currentReservation)
            reserved = std::make_unique<tasks::NativeComputeReservation>(wanted, false, cancellation);
        auto& reservation = currentReservation ? *currentReservation : *reserved;
        if (cancelled(cancellation) || reservation.admission() != tasks::WaitStatus::Ready) {
            statistics.effectiveThreads = 0;
            error = "Numerical execution cancelled before acquiring a worker slot.";
            return PENTA_NUMERIC_CANCELLED;
        }
        const auto granted = std::min({wanted, reservation.granted(), nativeLeaseLimit});
        statistics.effectiveThreads = granted;
        if (granted > 1) ++statistics.parallelCalls;
        else ++statistics.serialCalls;

        // Construct the pump before submission so even an allocation failure
        // cannot leave a callback accessing this stack-owned invocation.
        std::function<void()> service;
        if (ownerPump && *ownerPump) service = [] {
            CallbackScope scope;
            (*ownerPump)();
        };
        std::exception_ptr submitFailure;
        try {
            for (std::size_t index = 1; index < granted; ++index)
                if (!reservation.submit([&call] { call.work(); })) break;
        }
        catch (...) { submitFailure = std::current_exception(); }
        call.work();
        const auto childFailure = reservation.drain(service);
        statistics.threadsUsed = call.participants.load(std::memory_order_relaxed);
        statistics.peakActiveThreads = call.peak.load(std::memory_order_relaxed);
        if (submitFailure) std::rethrow_exception(submitFailure);
        if (childFailure) std::rethrow_exception(childFailure);
    }
    const auto status = call.status.load(std::memory_order_relaxed);
    error = std::move(call.error);
    if (status == PENTA_NUMERIC_CANCELLED && error.empty()) error = "Numerical execution cancelled.";
    return status;
}

} // namespace penta::runtime
