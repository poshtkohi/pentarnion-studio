#include "runtime/task_synchronization.hpp"

#include <chrono>
#include <iostream>
#include <latch>
#include <limits>
#include <stdexcept>
#include <string>
#include <thread>
#include <type_traits>

namespace tasks = penta::runtime::tasks;
namespace taskSync = penta::runtime::tasks::sync;
using namespace std::chrono_literals;

static_assert(!std::is_copy_constructible_v<taskSync::Guard>);
static_assert(!std::is_copy_constructible_v<taskSync::Permit>);
static_assert(!std::is_copy_constructible_v<taskSync::Member>);

namespace {

void expect(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}

template<class Callable>
void expectError(Callable action, const char* message) {
    try {
        action();
    } catch (const std::logic_error&) {
        return;
    } catch (const taskSync::Error&) {
        return;
    }
    throw std::runtime_error(message);
}

std::shared_ptr<tasks::Task> submit(std::function<void()> body) {
    tasks::Options options;
    options.workers = 1;
    return tasks::Scheduler::instance().submit(std::move(body), options);
}

void join(const std::shared_ptr<tasks::Task>& task, bool cancelled = false) {
    if (task->wait(tasks::Clock::now() + 3s) != tasks::WaitStatus::Ready) {
        task->cancel();
        task->join();
        throw std::runtime_error("Synchronization task exceeded its progress deadline.");
    }
    if (const auto error = task->failure())
        std::rethrow_exception(error);
    expect(task->status() == (cancelled ? tasks::Status::Cancelled : tasks::Status::Completed),
           "Unexpected task termination status.");
}

void atomics() {
    taskSync::AtomicInteger integer(6);
    expect(integer.fetchAdd(2) == 6 && integer.fetchSub(3) == 8 && integer.load() == 5,
           "Integer atomics return the previous value.");
    expect(integer.compareExchange(4, 0).observed == 5 && integer.load() == 5,
           "Failed compare-exchange returns the observed value.");
    expect(integer.compareExchange(5, 12).exchanged && integer.exchange(0) == 12,
           "Successful compare-exchange and exchange.");
    const auto minimum = std::numeric_limits<std::int64_t>::min();
    integer.store(minimum);
    expect(integer.fetchSub(minimum) == minimum && integer.load() == 0,
           "Subtracting the minimum is safe when its exact result fits.");
    expectError([&] { integer.fetchSub(minimum); }, "Fixed-width overflow is diagnosed.");
    expect(integer.load() == 0, "Overflow leaves the atomic intact.");
    taskSync::AtomicBoolean flag(false);
    expect(flag.compareExchange(false, true).exchanged && flag.exchange(false),
           "Boolean atomics use the declared primitive type.");
}

void channels() {
    taskSync::Channel<std::string> pipe(1, 256);
    auto sender = submit([&] {
        expect(pipe.send("one", 128, tasks::Clock::now() + 2s) == taskSync::Status::Success,
               "Initial send.");
        expect(pipe.send("two", 128, tasks::Clock::now() + 2s) == taskSync::Status::Success,
               "Blocked send resumes on one worker.");
        expect(pipe.close(), "First close.");
    });
    auto receiver = submit([&] {
        auto first = pipe.receive(tasks::Clock::now() + 2s);
        expect(first.status == taskSync::Status::Success && *first.value == "one", "First FIFO payload.");
        auto second = pipe.receive(tasks::Clock::now() + 2s);
        expect(second.status == taskSync::Status::Success && *second.value == "two", "Second FIFO payload.");
        expect(pipe.receive(tasks::Clock::now() + 2s).status == taskSync::Status::Closed,
               "Normal end of stream after drain.");
    });
    join(sender);
    join(receiver);
    expect(!pipe.close() && pipe.info().closed && pipe.info().bytes == 0, "Closed channel state.");
    expect(pipe.trySend("late") == taskSync::Status::Closed, "Send after close.");
    expectError([] { taskSync::Channel<int> zero(0); }, "Rendezvous channels are rejected.");

    taskSync::Channel<std::string> bounded(4, 256);
    expect(bounded.trySend("retained", 256) == taskSync::Status::Success, "Accepts exact byte budget.");
    const std::string retainedBySender = "untouched";
    expect(bounded.trySend(retainedBySender, 128) == taskSync::Status::WouldBlock,
           "Byte budget applies independently of message slots.");
    taskSync::Event started;
    auto blocked = submit([&] {
        started.set();
        expect(bounded.send(retainedBySender, 128, tasks::Clock::now() + 2s) == taskSync::Status::Cancelled,
               "Waiting send has a distinct cancellation status.");
    });
    expect(started.wait(tasks::Clock::now() + 2s) == taskSync::Status::Success, "Sender reached wait.");
    blocked->cancel();
    join(blocked, true);
    expect(retainedBySender == "untouched" && bounded.info().size == 1 && !bounded.info().closed,
           "Cancellation preserves an uncommitted payload and shared channel.");
    bounded.close();
    auto remaining = bounded.tryReceive();
    expect(remaining.status == taskSync::Status::Success && *remaining.value == "retained",
           "A normal close drains an already committed value.");
}

void conditions() {
    taskSync::Mutex mutex;
    taskSync::Condition ready(mutex);
    taskSync::Shared<bool> predicate(mutex, false);
    taskSync::Event entered;
    auto waiting = submit([&] {
        auto guard = mutex.lock();
        expectError([&] { mutex.lock(); }, "Recursive acquisition is diagnosed.");
        entered.set();
        while (!*predicate.load(guard)) {
            expect(ready.wait(guard, tasks::Clock::now() + 2s) == taskSync::Status::Success,
                   "Condition wait resumes on one worker.");
        }
        expect(guard.ownsLock(), "Notification reacquires the same logical guard.");
    });
    auto notifying = submit([&] {
        expect(entered.wait(tasks::Clock::now() + 2s) == taskSync::Status::Success,
               "Waiting task reached its predicate.");
        auto guard = mutex.lock();
        expectError([&] { taskSync::Event().wait(tasks::Clock::now() + 2s); },
                    "General suspension while holding a guard is rejected.");
        predicate.store(guard, true);
        ready.notifyOne();
    });
    join(waiting);
    join(notifying);

    taskSync::Event pending;
    auto interrupted = submit([&] {
        auto guard = mutex.lock();
        pending.set();
        expect(ready.wait(guard, tasks::Clock::now() + 2s) == taskSync::Status::Cancelled,
               "Condition cancellation has its own status.");
        expect(guard.ownsLock(), "Condition cancellation reacquires the logical mutex.");
    });
    expect(pending.wait(tasks::Clock::now() + 2s) == taskSync::Status::Success,
           "Cancelling a registered waiter.");
    interrupted->cancel();
    join(interrupted, true);
    auto guard = mutex.lock();
    expect(ready.wait(guard, tasks::Clock::now() + 15ms) == taskSync::Status::TimedOut && guard.ownsLock(),
           "Timeout also reacquires the mutex.");
    guard.unlock();
    expectError([&] { guard.unlock(); }, "A stale guard cannot unlock again.");
}

void externalOwners() {
    taskSync::Mutex mutex;
    auto guard=mutex.lock();
    std::latch entered(1);
    taskSync::Event acquired;
    std::exception_ptr error;
    std::jthread contender([&] {
        const bool aliases=guard.ownsLock();
        entered.count_down();
        try {
            expect(!aliases,"Unrelated external threads have distinct logical owner keys.");
            auto second=mutex.lock(tasks::Clock::now()+2s);
            expect(second.ownsLock(),"The second external thread owns its acquired guard.");
            acquired.set();
        } catch (...) {
            error=std::current_exception();
        }
    });
    entered.wait();
    const bool premature=acquired.isSet();
    guard.unlock();
    contender.join();
    if(error)std::rethrow_exception(error);
    expect(!premature&&acquired.isSet(),
           "Distinct external owners contend and the next owner resumes after release.");
}

void semaphoreAndEvent() {
    taskSync::Semaphore semaphore(1);
    auto permit = semaphore.acquire();
    taskSync::Event waiting;
    auto blocked = submit([&] {
        waiting.set();
        try {
            auto unexpected = semaphore.acquire(tasks::Clock::now() + 2s);
        } catch (const taskSync::Error& error) {
            expect(error.status() == taskSync::Status::Cancelled, "Semaphore cancellation is diagnosed.");
            return;
        }
        throw std::runtime_error("Cancelled acquisition unexpectedly granted a permit.");
    });
    expect(waiting.wait(tasks::Clock::now() + 2s) == taskSync::Status::Success,
           "A set event stays observable.");
    blocked->cancel();
    join(blocked, true);
    expect(semaphore.available() == 0, "Cancelled acquisition has no effect on accounting.");
    permit.release();
    try {
        auto scoped = semaphore.acquire();
        throw std::runtime_error("Simulated scoped failure.");
    } catch (const std::runtime_error&) {
        expect(semaphore.available() == 1, "Unwinding releases a scoped permit.");
    }
    waiting.reset();
    expect(waiting.wait(tasks::Clock::now() + 15ms) == taskSync::Status::TimedOut,
           "Reset event has no pending signal.");
}

void teams() {
    taskSync::Team team(3);
    taskSync::AtomicInteger arrivals;
    const auto run = [&](std::size_t rank) {
        auto participant = team.bind(tasks::currentTaskId(), rank);
        expect(participant.rank() == rank, "Rank is assigned to the logical task.");
        for (int phase = 1; phase <= 3; ++phase) {
            arrivals.fetchAdd(1);
            expect(participant.barrier(tasks::Clock::now() + 2s) == taskSync::Status::Success,
                   "All fixed members complete each phase on one compute worker.");
            expect(arrivals.load() >= 3 * phase, "No task observes a phase before every arrival.");
        }
    };
    auto first = submit([&] { run(0); });
    auto second = submit([&] { run(1); });
    auto third = submit([&] { run(2); });
    join(first);
    join(second);
    join(third);

    taskSync::Team doomed(2);
    taskSync::Event entered;
    auto waiting = submit([&] {
        auto participant = doomed.bind(tasks::currentTaskId(), 0);
        entered.set();
        expect(participant.barrier(tasks::Clock::now() + 2s) == taskSync::Status::Broken,
               "A participant leaving early wakes barrier peers.");
    });
    auto exiting = submit([&] {
        expect(entered.wait(tasks::Clock::now() + 2s) == taskSync::Status::Success, "First member entered.");
        auto participant = doomed.bind(tasks::currentTaskId(), 1);
        participant.exit();
    });
    join(waiting);
    join(exiting);
    expectError([&] { doomed.bind(tasks::currentTaskId(), 0); }, "An external caller cannot claim a rank.");
}

}

int main() {
    try {
        atomics();
        channels();
        conditions();
        externalOwners();
        semaphoreAndEvent();
        teams();
        std::cout << "Task synchronization passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
