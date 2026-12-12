#pragma once

#include "runtime/task_scheduler.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace penta::runtime::tasks::sync {

using Deadline = Clock::time_point;
enum class Status { Success, WouldBlock, Closed, Cancelled, TimedOut, Broken };

class Error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
    Error(Status status, const char* message) : std::runtime_error(message), status_(status) {}
    Status status() const noexcept { return status_; }
private:
    Status status_ = Status::Broken;
};

namespace detail {
Status wait(const std::function<bool()>& readiness, Deadline deadline);
Status interruption(Deadline deadline) noexcept;
struct MutexState;
struct ConditionState;
struct SemaphoreState;
struct EventState;
struct TeamState;
}

class Mutex;
class Condition;

class Guard {
public:
    Guard() noexcept = default;
    ~Guard();
    Guard(const Guard&) = delete;
    Guard& operator=(const Guard&) = delete;
    Guard(Guard&& other) noexcept;
    Guard& operator=(Guard&& other) noexcept;

    bool ownsLock() const noexcept;
    void unlock();

private:
    friend class Mutex;
    friend class Condition;
    Guard(std::shared_ptr<detail::MutexState> state, TaskId owner) noexcept;
    void release() noexcept;
    std::shared_ptr<detail::MutexState> state_;
    TaskId owner_ = 0;
};

class Mutex {
public:
    Mutex();
    Guard lock(Deadline deadline = {}) const;
    bool owns(const Guard& guard) const noexcept;
private:
    friend class Condition;
    static Guard acquire(const std::shared_ptr<detail::MutexState>& state, Deadline deadline,
                         bool reacquiring);
    std::shared_ptr<detail::MutexState> state_;
};

template<class T>
class Shared {
public:
    Shared(Mutex mutex, const T& initial)
        : mutex_(std::move(mutex)), value_(std::make_shared<const T>(initial)) {}
    Shared(const Shared&) = delete;
    Shared& operator=(const Shared&) = delete;
    std::shared_ptr<const T> load(const Guard& guard) const {
        check(guard);
        return value_;
    }
    void store(const Guard& guard, const T& value) {
        check(guard);
        value_ = std::make_shared<const T>(value);
    }
private:
    void check(const Guard& guard) const {
        if (!mutex_.owns(guard))
            throw Error("Shared value requires its associated mutex guard.");
    }
    Mutex mutex_;
    std::shared_ptr<const T> value_;
};

class Condition {
public:
    explicit Condition(Mutex associated);
    Status wait(Guard& guard, Deadline deadline = {}) const;
    void notifyOne() const;
    void notifyAll() const;
private:
    Mutex mutex_;
    std::shared_ptr<detail::ConditionState> state_;
};

template<class T>
struct Exchange {
    T observed;
    bool exchanged;
};

template<class T>
class Atomic {
    static_assert(std::is_same_v<T, bool> || std::is_same_v<T, std::int64_t>);
public:
    explicit Atomic(T initial) noexcept : value_(initial) {}
    T load() const noexcept { return value_.load(); }
    void store(T value) noexcept { value_.store(value); }
    T exchange(T value) noexcept { return value_.exchange(value); }
    Exchange<T> compareExchange(T expected, T desired) noexcept {
        const bool exchanged = value_.compare_exchange_strong(expected, desired);
        return {expected, exchanged};
    }
private:
    std::atomic<T> value_;
};

using AtomicBoolean = Atomic<bool>;

class AtomicInteger {
public:
    explicit AtomicInteger(std::int64_t initial = 0) noexcept : value_(initial) {}
    std::int64_t load() const noexcept { return value_.load(); }
    void store(std::int64_t value) noexcept { value_.store(value); }
    std::int64_t exchange(std::int64_t value) noexcept { return value_.exchange(value); }
    Exchange<std::int64_t> compareExchange(std::int64_t expected, std::int64_t value) noexcept {
        return value_.compareExchange(expected, value);
    }
    std::int64_t fetchAdd(std::int64_t delta);
    std::int64_t fetchSub(std::int64_t delta);
private:
    std::int64_t change(std::int64_t delta, bool subtract);
    Atomic<std::int64_t> value_;
};

template<class T>
class Channel {
public:
    struct Receive {
        Status status;
        std::shared_ptr<const T> value;
    };
    struct Info {
        std::size_t size;
        std::size_t capacity;
        std::size_t bytes;
        std::size_t byteLimit;
        bool closed;
    };

    explicit Channel(std::size_t capacity, std::size_t byteLimit = 64u * 1024u * 1024u)
        : capacity_(capacity), byteLimit_(byteLimit) {
        if (!capacity || !byteLimit)
            throw Error("Channel capacity and payload budget must be positive.");
    }
    Channel(const Channel&) = delete;
    Channel& operator=(const Channel&) = delete;

    Status send(const T& value, std::size_t bytes = sizeof(T), Deadline deadline = {}) {
        const auto retained = payloadBytes(bytes);
        for (;;) {
            const Status result = commitSend(value, retained, deadline);
            if (result != Status::WouldBlock)
                return result;
            const Status waited = detail::wait([&] {
                std::lock_guard lock(mutex_);
                return closed_ || canSend(retained);
            }, deadline);
            if (waited != Status::Success)
                return waited;
        }
    }
    Status trySend(const T& value, std::size_t bytes = sizeof(T)) {
        return commitSend(value, payloadBytes(bytes), {});
    }
    Receive receive(Deadline deadline = {}) {
        for (;;) {
            auto result = commitReceive(deadline);
            if (result.status != Status::WouldBlock)
                return result;
            const Status waited = detail::wait([&] {
                std::lock_guard lock(mutex_);
                return closed_ || !queue_.empty();
            }, deadline);
            if (waited != Status::Success)
                return {waited, {}};
        }
    }
    Receive tryReceive() { return commitReceive({}); }
    bool close() {
        {
            std::lock_guard lock(mutex_);
            if (closed_)
                return false;
            closed_ = true;
        }
        tasks::notify();
        return true;
    }
    Info info() const {
        std::lock_guard lock(mutex_);
        return {queue_.size(), capacity_, bytes_, byteLimit_, closed_};
    }
private:
    struct Entry {
        std::shared_ptr<const T> value;
        std::size_t bytes;
    };
    std::size_t payloadBytes(std::size_t bytes) const {
        const auto retained = bytes < sizeof(T) ? sizeof(T) : bytes;
        if (retained > byteLimit_)
            throw Error("Channel payload exceeds its retention budget.");
        return retained;
    }
    bool canSend(std::size_t retained) const {
        return queue_.size() < capacity_ && retained <= byteLimit_ - bytes_;
    }
    Status commitSend(const T& value, std::size_t bytes, Deadline deadline) {
        {
            std::lock_guard lock(mutex_);
            if (const Status stopped = detail::interruption(deadline); stopped != Status::Success)
                return stopped;
            if (closed_)
                return Status::Closed;
            if (!canSend(bytes))
                return Status::WouldBlock;
            auto payload = std::make_shared<const T>(value);
            if (const Status stopped = detail::interruption(deadline); stopped != Status::Success)
                return stopped;
            queue_.push_back({std::move(payload), bytes});
            bytes_ += bytes;
        }
        tasks::notify();
        return Status::Success;
    }
    Receive commitReceive(Deadline deadline) {
        std::shared_ptr<const T> value;
        {
            std::lock_guard lock(mutex_);
            if (const Status stopped = detail::interruption(deadline); stopped != Status::Success)
                return {stopped, {}};
            if (queue_.empty())
                return {closed_ ? Status::Closed : Status::WouldBlock, {}};
            value = std::move(queue_.front().value);
            bytes_ -= queue_.front().bytes;
            queue_.pop_front();
        }
        tasks::notify();
        return {Status::Success, std::move(value)};
    }
    const std::size_t capacity_;
    const std::size_t byteLimit_;
    mutable std::mutex mutex_;
    std::deque<Entry> queue_;
    std::size_t bytes_ = 0;
    bool closed_ = false;
};

class Permit {
public:
    Permit() noexcept = default;
    ~Permit();
    Permit(const Permit&) = delete;
    Permit& operator=(const Permit&) = delete;
    Permit(Permit&& other) noexcept;
    Permit& operator=(Permit&& other) noexcept;
    void release();
private:
    friend class Semaphore;
    Permit(std::shared_ptr<detail::SemaphoreState> state, TaskId owner) noexcept;
    void relinquish() noexcept;
    std::shared_ptr<detail::SemaphoreState> state_;
    TaskId owner_ = 0;
};

class Semaphore {
public:
    explicit Semaphore(std::size_t capacity);
    Permit acquire(Deadline deadline = {}) const;
    std::size_t available() const;
private:
    std::shared_ptr<detail::SemaphoreState> state_;
};

class Event {
public:
    explicit Event(bool initiallySet = false);
    void set() const;
    void reset() const;
    bool isSet() const;
    Status wait(Deadline deadline = {}) const;
private:
    std::shared_ptr<detail::EventState> state_;
};

class Member {
public:
    Member() noexcept = default;
    ~Member();
    Member(const Member&) = delete;
    Member& operator=(const Member&) = delete;
    Member(Member&& other) noexcept;
    Member& operator=(Member&& other) noexcept;
    std::size_t rank() const;
    Status barrier(Deadline deadline = {});
    void exit() noexcept;
private:
    friend class Team;
    Member(std::shared_ptr<detail::TeamState> state, TaskId owner, std::size_t rank) noexcept;
    void check() const;
    std::shared_ptr<detail::TeamState> state_;
    TaskId owner_ = 0;
    std::size_t rank_ = 0;
};

class Team {
public:
    explicit Team(std::size_t participants);
    Member bind(TaskId id, std::size_t rank) const;
    void breakTeam() const noexcept;
private:
    std::shared_ptr<detail::TeamState> state_;
};

}
