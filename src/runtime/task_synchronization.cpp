#include "runtime/task_synchronization.hpp"

#include <algorithm>
#include <exception>
#include <limits>
#include <list>
#include <optional>
#include <vector>

namespace penta::runtime::tasks::sync {

namespace detail {

struct MutexState {
    std::mutex gate;
    std::optional<TaskId> owner;
};

struct ConditionWaiter {
    ConditionWaiter(Cancellation stop, Deadline expires)
        : cancellation(std::move(stop)), deadline(expires) {}
    bool interrupted() const noexcept {
        return (cancellation && cancellation->load()) ||
               (deadline != Deadline{} && Clock::now() >= deadline);
    }

    Cancellation cancellation;
    Deadline deadline;
    std::atomic_bool notified = false;
};

struct ConditionState {
    std::mutex gate;
    std::list<std::shared_ptr<ConditionWaiter>> pending;
};

struct SemaphoreState {
    explicit SemaphoreState(std::size_t permits) : available(permits) {}
    std::mutex gate;
    std::size_t available;
};

struct EventState {
    explicit EventState(bool initiallySet) : set(initiallySet) {}
    std::atomic_bool set;
};

struct TeamState {
    explicit TeamState(std::size_t participants) : owners(participants) {}
    std::mutex gate;
    std::vector<std::optional<TaskId>> owners;
    std::size_t arrivals = 0;
    std::uint64_t phase = 0;
    bool broken = false;
};

Status wait(const std::function<bool()>& readiness, Deadline deadline) {
    switch (tasks::waitUntil(readiness, tasks::currentCancellation(), deadline)) {
    case WaitStatus::Ready:
        return Status::Success;
    case WaitStatus::Cancelled:
        return Status::Cancelled;
    case WaitStatus::Timeout:
        return Status::TimedOut;
    }
    throw Error("Unknown scheduler wait result.");
}

Status interruption(Deadline deadline) noexcept {
    if (tasks::cancellationRequested())
        return Status::Cancelled;
    if (deadline != Deadline{} && Clock::now() >= deadline)
        return Status::TimedOut;
    return Status::Success;
}

} // namespace detail

Guard::Guard(std::shared_ptr<detail::MutexState> state, TaskId owner) noexcept
    : state_(std::move(state)), owner_(owner) {}

Guard::~Guard() {
    release();
}

Guard::Guard(Guard&& other) noexcept
    : state_(std::move(other.state_)), owner_(other.owner_) {}

Guard& Guard::operator=(Guard&& other) noexcept {
    if (this != &other) {
        release();
        state_ = std::move(other.state_);
        owner_ = other.owner_;
    }
    return *this;
}

bool Guard::ownsLock() const noexcept {
    return state_ && owner_ == tasks::currentOwnerId();
}

void Guard::unlock() {
    if (!ownsLock())
        throw Error("Only the logical owner can unlock a held mutex guard.");
    release();
}

void Guard::release() noexcept {
    if (!state_)
        return;
    auto state = std::move(state_);
    {
        std::lock_guard lock(state->gate);
        state->owner.reset();
    }
    if (owner_ == tasks::currentOwnerId())
        tasks::removeHeldGuard();
    tasks::notify();
}

Mutex::Mutex() : state_(std::make_shared<detail::MutexState>()) {}

Guard Mutex::lock(Deadline deadline) const {
    return acquire(state_, deadline, false);
}

bool Mutex::owns(const Guard& guard) const noexcept {
    return guard.ownsLock() && state_ == guard.state_;
}

Guard Mutex::acquire(const std::shared_ptr<detail::MutexState>& state, Deadline deadline,
                     bool reacquiring) {
    const auto caller = tasks::currentOwnerId();
    for (;;) {
        {
            std::lock_guard lock(state->gate);
            if (state->owner == caller)
                throw Error("The logical task already holds this nonrecursive mutex.");
            if (!reacquiring) {
                const Status stopped = detail::interruption(deadline);
                if (stopped != Status::Success)
                    throw Error(stopped, "Mutex acquisition was interrupted.");
            }
            if (!state->owner) {
                tasks::addHeldGuard();
                state->owner = caller;
                return Guard(state, caller);
            }
        }
        const auto unlocked = [&] {
            std::lock_guard lock(state->gate);
            return !state->owner;
        };
        if (reacquiring) {
            // Reestablish the caller's lock invariant even if the condition wait was cancelled.
            tasks::waitUntil(unlocked, {}, {}, true, false);
        } else {
            const Status waited = detail::wait(unlocked, deadline);
            if (waited != Status::Success)
                throw Error(waited, "Mutex acquisition was interrupted.");
        }
    }
}

Condition::Condition(Mutex associated)
    : mutex_(std::move(associated)), state_(std::make_shared<detail::ConditionState>()) {}

Status Condition::wait(Guard& guard, Deadline deadline) const {
    if (!mutex_.owns(guard))
        throw Error("Condition wait requires the associated mutex guard.");
    if (const Status stopped = detail::interruption(deadline); stopped != Status::Success)
        return stopped;

    auto waiter = std::make_shared<detail::ConditionWaiter>(tasks::currentCancellation(), deadline);
    {
        std::lock_guard lock(state_->gate);
        state_->pending.push_back(waiter);
        guard.unlock();
    }

    Status result = Status::Success;
    std::exception_ptr originalError;
    try {
        result = detail::wait([&] { return waiter->notified.load(); }, deadline);
    } catch (...) {
        originalError = std::current_exception();
    }
    {
        std::lock_guard lock(state_->gate);
        state_->pending.remove(waiter);
        if (waiter->notified.load())
            result = Status::Success;
    }
    guard = Mutex::acquire(mutex_.state_, {}, true);
    if (originalError)
        std::rethrow_exception(originalError);
    return result;
}

void Condition::notifyOne() const {
    {
        std::lock_guard lock(state_->gate);
        while (!state_->pending.empty() && state_->pending.front()->interrupted())
            state_->pending.pop_front();
        if (state_->pending.empty())
            return;
        state_->pending.front()->notified.store(true);
        state_->pending.pop_front();
    }
    tasks::notify();
}

void Condition::notifyAll() const {
    {
        std::lock_guard lock(state_->gate);
        if (state_->pending.empty())
            return;
        for (const auto& waiter : state_->pending) {
            if (!waiter->interrupted())
                waiter->notified.store(true);
        }
        state_->pending.clear();
    }
    tasks::notify();
}

std::int64_t AtomicInteger::fetchAdd(std::int64_t delta) {
    return change(delta, false);
}

std::int64_t AtomicInteger::fetchSub(std::int64_t delta) {
    return change(delta, true);
}

std::int64_t AtomicInteger::change(std::int64_t delta, bool subtract) {
    constexpr auto minimum = std::numeric_limits<std::int64_t>::min();
    constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
    auto current = value_.load();
    for (;;) {
        const bool overflow = subtract
            ? (delta > 0 && current < minimum + delta) || (delta < 0 && current > maximum + delta)
            : (delta > 0 && current > maximum - delta) || (delta < 0 && current < minimum - delta);
        if (overflow)
            throw Error("Atomic integer arithmetic overflow.");
        const auto next = subtract ? current - delta : current + delta;
        const auto result = value_.compareExchange(current, next);
        if (result.exchanged)
            return current;
        current = result.observed;
    }
}

Permit::Permit(std::shared_ptr<detail::SemaphoreState> state, TaskId owner) noexcept
    : state_(std::move(state)), owner_(owner) {}

Permit::~Permit() {
    relinquish();
}

Permit::Permit(Permit&& other) noexcept
    : state_(std::move(other.state_)), owner_(other.owner_) {}

Permit& Permit::operator=(Permit&& other) noexcept {
    if (this != &other) {
        relinquish();
        state_ = std::move(other.state_);
        owner_ = other.owner_;
    }
    return *this;
}

void Permit::release() {
    if (!state_ || owner_ != tasks::currentOwnerId())
        throw Error("Only the logical owner can release an active semaphore permit.");
    relinquish();
}

void Permit::relinquish() noexcept {
    if (!state_)
        return;
    auto state = std::move(state_);
    {
        std::lock_guard lock(state->gate);
        ++state->available;
    }
    tasks::notify();
}

Semaphore::Semaphore(std::size_t capacity) {
    if (capacity == 0)
        throw Error("Semaphore capacity must be positive.");
    state_ = std::make_shared<detail::SemaphoreState>(capacity);
}

Permit Semaphore::acquire(Deadline deadline) const {
    for (;;) {
        {
            std::lock_guard lock(state_->gate);
            const Status stopped = detail::interruption(deadline);
            if (stopped != Status::Success)
                throw Error(stopped, "Semaphore acquisition was interrupted.");
            if (state_->available) {
                --state_->available;
                return Permit(state_, tasks::currentOwnerId());
            }
        }
        const Status waited = detail::wait([&] {
            std::lock_guard lock(state_->gate);
            return state_->available > 0;
        }, deadline);
        if (waited != Status::Success)
            throw Error(waited, "Semaphore acquisition was interrupted.");
    }
}

std::size_t Semaphore::available() const {
    std::lock_guard lock(state_->gate);
    return state_->available;
}

Event::Event(bool initiallySet) : state_(std::make_shared<detail::EventState>(initiallySet)) {}

void Event::set() const {
    if (!state_->set.exchange(true))
        tasks::notify();
}

void Event::reset() const {
    state_->set.store(false);
}

bool Event::isSet() const {
    return state_->set.load();
}

Status Event::wait(Deadline deadline) const {
    return detail::wait([&] { return isSet(); }, deadline);
}

Member::Member(std::shared_ptr<detail::TeamState> state, TaskId owner, std::size_t rank) noexcept
    : state_(std::move(state)), owner_(owner), rank_(rank) {}

Member::~Member() {
    exit();
}

Member::Member(Member&& other) noexcept
    : state_(std::move(other.state_)), owner_(other.owner_), rank_(other.rank_) {}

Member& Member::operator=(Member&& other) noexcept {
    if (this != &other) {
        exit();
        state_ = std::move(other.state_);
        owner_ = other.owner_;
        rank_ = other.rank_;
    }
    return *this;
}

void Member::check() const {
    if (!state_ || owner_ != tasks::currentTaskId())
        throw Error("This logical task does not hold an active membership in the team.");
}

std::size_t Member::rank() const {
    check();
    return rank_;
}

Status Member::barrier(Deadline deadline) {
    check();
    if (tasks::holdsGuard())
        throw Error("Release mutex guards before entering a team barrier.");
    if (const Status stopped = detail::interruption(deadline); stopped != Status::Success) {
        exit();
        return stopped;
    }

    std::uint64_t phase;
    {
        std::lock_guard lock(state_->gate);
        if (state_->broken)
            return Status::Broken;
        phase = state_->phase;
        if (++state_->arrivals == state_->owners.size()) {
            state_->arrivals = 0;
            ++state_->phase;
        }
    }
    // Wake peers if this member has completed the phase.
    tasks::notify();
    const Status waited = detail::wait([&] {
        std::lock_guard lock(state_->gate);
        return phase != state_->phase || state_->broken;
    }, deadline);
    {
        std::lock_guard lock(state_->gate);
        // A peer exiting after a completed phase can only break a later phase.
        if (phase != state_->phase)
            return Status::Success;
        state_->broken = true;
    }
    tasks::notify();
    return waited == Status::Success ? Status::Broken : waited;
}

void Member::exit() noexcept {
    if (!state_)
        return;
    auto state = std::move(state_);
    bool notifyPeers;
    {
        std::lock_guard lock(state->gate);
        notifyPeers = !state->broken;
        state->broken = true;
    }
    if (notifyPeers)
        tasks::notify();
}

Team::Team(std::size_t participants) {
    if (participants == 0 || participants > 65536)
        throw Error("Team size must be between 1 and 65536 participants.");
    state_ = std::make_shared<detail::TeamState>(participants);
}

Member Team::bind(TaskId id, std::size_t rank) const {
    if (id == 0 || id != tasks::currentTaskId())
        throw Error("Team membership must be bound by its logical task.");
    {
        std::lock_guard lock(state_->gate);
        if (state_->broken)
            throw Error(Status::Broken, "Team has already been broken.");
        if (rank >= state_->owners.size() || state_->owners[rank] ||
            std::find(state_->owners.begin(), state_->owners.end(), id) != state_->owners.end())
            throw Error("Team rank or logical task already has a membership, or the rank is invalid.");
        state_->owners[rank] = id;
    }
    return Member(state_, id, rank);
}

void Team::breakTeam() const noexcept {
    {
        std::lock_guard lock(state_->gate);
        state_->broken = true;
    }
    tasks::notify();
}

} // namespace penta::runtime::tasks::sync
