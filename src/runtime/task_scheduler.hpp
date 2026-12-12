#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <initializer_list>
#include <memory>
#include <vector>

namespace penta::runtime::tasks {

using TaskId = std::uint64_t;
using Clock = std::chrono::steady_clock;
using Cancellation = std::shared_ptr<std::atomic_bool>;

enum class WaitStatus { Ready, Cancelled, Timeout };
enum class Status { Queued, Running, Suspended, Completed, Failed, Cancelled };

inline constexpr std::size_t maximumWorkers = 256;

struct CpuCapabilities {
    std::size_t hostProcessors = 1;
    std::size_t affinityProcessors = 0;
    std::size_t quotaWorkers = 0;
    std::size_t environmentLimit = 0;
    std::size_t workerLimit = 1;
};

// A zero optional limit means that the constraint is absent or unobservable.
constexpr CpuCapabilities resolveCpuCapabilities(std::size_t host, std::size_t affinity,
                                                 std::size_t quota, std::size_t environment) noexcept {
    CpuCapabilities result{host ? host : 1, affinity, quota,
                           environment <= maximumWorkers ? environment : 0, maximumWorkers};
    for (const auto limit : {result.hostProcessors, affinity, quota, result.environmentLimit})
        if (limit && limit < result.workerLimit) result.workerLimit = limit;
    return result;
}

const CpuCapabilities& cpuCapabilities() noexcept;
std::size_t resolveWorkerRequest(std::size_t requested, std::size_t allowance);

struct Group;

struct Options {
    Cancellation cancellation;
    std::size_t workers = 0;
    Clock::time_point deadline{};
    std::shared_ptr<Group> group;
    bool inheritCancellation = true;
};

struct Activity {
    std::size_t active = 0;
    std::size_t peak = 0;
    std::uint64_t sequence = 0;
    std::size_t waitingNative = 0;
};

class Task final {
public:
    TaskId id() const noexcept;
    TaskId parent() const noexcept;
    std::uint64_t completion() const noexcept;
    Status status() const noexcept;
    bool done() const noexcept;
    void cancel() noexcept;
    bool cancellationRequested() const noexcept;
    WaitStatus wait(Clock::time_point deadline = {}) const;
    void join() const;
    std::exception_ptr failure() const noexcept;

private:
    friend class Scheduler;
    struct State;
    explicit Task(std::shared_ptr<State> state);
    std::shared_ptr<State> state_;
};

struct GroupActivity {
    std::size_t workers=0;
    std::size_t active=0;
    std::size_t peak=0;
};

class Scheduler final {
public:
    static Scheduler& instance();
    std::shared_ptr<Task> submit(std::function<void()> action, Options options = {});
    std::shared_ptr<Group> makeGroup(std::size_t workers = 0) const;
    std::size_t workerCount() const noexcept;
    GroupActivity groupActivity(const Group& group) const;
    Activity activity() const noexcept;

    Scheduler(const Scheduler&) = delete;
    Scheduler& operator=(const Scheduler&) = delete;
    ~Scheduler();

private:
    friend WaitStatus waitUntil(const std::function<bool()>&, const Cancellation&, Clock::time_point, bool, bool);
    friend void notify() noexcept;
    friend class ExternalInterpreterCompute;
    friend class ExternalInterpreterPause;
    friend class NativeComputeReservation;
    struct State;
    Scheduler();
    std::shared_ptr<Task> submitImpl(std::function<void()>, Options, bool native, bool assistant = false);
    std::unique_ptr<State> state_;
};

TaskId currentTaskId() noexcept;
TaskId currentOwnerId() noexcept;
Cancellation currentCancellation() noexcept;
bool cancellationRequested() noexcept;
bool canUseIdleNativeWorkers() noexcept;
void notify() noexcept;

// A ready predicate must be safe to check on its task's owning worker, without
// running user code or retaining scheduler locks. A suspension consumes no CPU slot.
WaitStatus waitUntil(const std::function<bool()>& predicate,
                     const Cancellation& cancellation = {},
                     Clock::time_point deadline = {}, bool allowGuard = false,
                     bool observeCurrentCancellation = true);
void addHeldGuard();
void removeHeldGuard() noexcept;
bool holdsGuard() noexcept;

// Bind an ordinary interpreter owner to its cancellation token. Scheduled
// tasks already have a fiber-local token, so the binding is a no-op there.
class ExternalCancellation final {
public:
    explicit ExternalCancellation(Cancellation token) noexcept;
    ~ExternalCancellation();
    ExternalCancellation(const ExternalCancellation&) = delete;
    ExternalCancellation& operator=(const ExternalCancellation&) = delete;

private:
    Cancellation previous_;
    bool installed_ = false;
};

// Counts the foreground interpreter's CPU work in the shared compute budget.
// A scheduler-aware wait or a native reservation temporarily transfers its slot.
class ExternalInterpreterCompute final {
public:
    ExternalInterpreterCompute();
    ~ExternalInterpreterCompute();
    ExternalInterpreterCompute(const ExternalInterpreterCompute&) = delete;
    ExternalInterpreterCompute& operator=(const ExternalInterpreterCompute&) = delete;

private:
    bool installed_ = false;
};

// Releases the foreground interpreter slot during a blocking host interaction.
// Scheduled tasks and native owner callbacks cannot block on the host.
class ExternalInterpreterPause final {
public:
    ExternalInterpreterPause();
    ~ExternalInterpreterPause();
    ExternalInterpreterPause(const ExternalInterpreterPause&) = delete;
    ExternalInterpreterPause& operator=(const ExternalInterpreterPause&) = delete;
    [[nodiscard]] bool active() const noexcept { return paused_; }

private:
    bool paused_ = false;
};

// Native callbacks and legacy owner pumps are thread-affine, non-suspending zones.
class NativeZone final {
public:
    NativeZone() noexcept;
    ~NativeZone();
    NativeZone(const NativeZone&) = delete;
    NativeZone& operator=(const NativeZone&) = delete;
};

// The synchronous numerical facade may lease extra slots and submit work into
// those slots. The lease's caller must join every submitted callback before exit.
class NativeComputeReservation final {
public:
    struct IdleHelpers {};
    explicit NativeComputeReservation(std::size_t requested, bool exact = false,
                                      Cancellation cancellation = {}, Clock::time_point deadline = {});
    // The running task supplies the first slot. Assistants use immediately
    // available capacity from that task's group and all of its ancestors.
    NativeComputeReservation(std::size_t requested, IdleHelpers, Cancellation cancellation = {});
    WaitStatus admission() const noexcept;
    ~NativeComputeReservation();
    std::size_t granted() const noexcept { return granted_; }
    std::shared_ptr<Task> submit(std::function<void()> action);
    std::exception_ptr drain(const std::function<void()>& service = {}) noexcept;
    NativeComputeReservation(const NativeComputeReservation&) = delete;
    NativeComputeReservation& operator=(const NativeComputeReservation&) = delete;

private:
    std::size_t granted_ = 0;
    bool restoreOwner_ = false;
    WaitStatus admission_ = WaitStatus::Ready;
    Cancellation cancellation_;
    Clock::time_point deadline_;
    std::shared_ptr<Group> assistantGroup_;
    std::vector<std::shared_ptr<Task>> pending_;
};

} // namespace penta::runtime::tasks
