#include "ode/native_internal.hpp"

#include <chrono>
#include <future>
#include <iostream>
#include <thread>

namespace {
using namespace penta::ode;
using namespace penta::ode::detail;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

bool waitFor(const auto& condition) {
    const auto deadline = Clock::now() + 6s;
    while (!condition() && Clock::now() < deadline) std::this_thread::sleep_for(2ms);
    return condition();
}

Generated definition(const std::string& identity) {
    return {R"cpp(
#if defined(_WIN32)
#define EXPORTED __declspec(dllexport)
#else
#define EXPORTED __attribute__((visibility("default")))
#endif
#include <cstddef>
extern "C" EXPORTED unsigned penta_model_abi() { return 1; }
extern "C" EXPORTED unsigned penta_model_coordinates() { return 1; }
extern "C" EXPORTED unsigned penta_model_parameters() { return 0; }
extern "C" EXPORTED int penta_model_evaluate(double, double, const double* in, const double*,
    double* out, double*, char*, std::size_t) { *out = 2 * *in; return 0; }
)cpp", identity, 1, 0};
}

void cancelledOwner(const std::filesystem::path& root) {
    const auto model = definition("cancelled-owner");
    NativeOptions first, second;
    first.cacheDirectory = second.cacheDirectory = root;
    first.cancellation = std::make_shared<std::atomic_bool>();
    std::atomic_bool publishing{false};
    std::atomic_bool joined{false};
    std::atomic_uint attempts{0};
    first.compilationFinished = [&](double) {
        ++attempts;
        publishing = true;
        joined = waitFor([] { return compilerActivity().interested == 2; });
        first.cancellation->store(true);
    };
    second.compilationFinished = [&](double) { ++attempts; };
    auto leader = std::async(std::launch::async, [&] {
        try { (void)compile(model, first); }
        catch (const OdeError& failure) { return failure.code == "O1004"; }
        return false;
    });
    require(waitFor([&] { return publishing.load(); }), "The first job must reach the atomic cache publication boundary.");
    auto dependent = std::async(std::launch::async, [&] { return compile(model, second); });
    require(leader.get(), "The cancelled initiating job must report its own cancellation.");
    auto binary = dependent.get();
    require(joined && binary->cacheHit && attempts == 1, "An active waiter must reuse the sole build even if its initiator cancels.");
    double input = 9, value = 0;
    require(binary->evaluate(0, 0, &input, nullptr, &value, nullptr, nullptr, 0) == 0 && value == 18,
            "The dependent job must receive the valid compiled evaluator.");
}

void cancelledWaiter(const std::filesystem::path& root) {
    const auto model = definition("cancelled-waiter");
    NativeOptions first, second;
    first.cacheDirectory = second.cacheDirectory = root;
    second.cancellation = std::make_shared<std::atomic_bool>();
    std::atomic_bool publishing{false};
    std::atomic_bool released{false};
    first.compilationFinished = [&](double) {
        publishing = true;
        if (waitFor([] { return compilerActivity().interested == 2; })) {
            second.cancellation->store(true);
            released = waitFor([] { return compilerActivity().interested == 1; });
        }
    };
    auto leader = std::async(std::launch::async, [&] { return compile(model, first); });
    require(waitFor([&] { return publishing.load(); }), "The first job must hold the artifact while the waiter attaches.");
    auto waiter = std::async(std::launch::async, [&] {
        try { (void)compile(model, second); }
        catch (const OdeError& failure) { return failure.code == "O1004"; }
        return false;
    });
    const bool result = waiter.get();
    const auto built = leader.get();
    require(result && released, "A cancelled cache waiter must return while another job still holds the artifact lock.");
    require(!built->cacheHit && compile(model, first)->cacheHit, "Other jobs must retain and reuse a cancelled waiter's artifact.");
}

void processAdmission(const std::filesystem::path& root) {
    const auto original = compilerActivity();
    require(original.capacity >= 1 && original.capacity <= 8 && original.active == 0, "Compiler admission has a bounded process capacity.");
    NativeOptions options;
    options.cacheDirectory = root;
    std::atomic_uint attempts{0};
    options.compilationFinished = [&](double) { ++attempts; };
    auto a = std::async(std::launch::async, [&] { return compile(definition("compile-a"), options); });
    auto b = std::async(std::launch::async, [&] { return compile(definition("compile-b"), options); });
    auto c = std::async(std::launch::async, [&] { return compile(definition("compile-c"), options); });
    const auto one = a.get(), two = b.get(), three = c.get();
    const auto settled = compilerActivity();
    require(one->key != two->key && two->key != three->key && one->key != three->key && attempts == 3,
            "Different semantic identities must compile as independent artifacts.");
    require(settled.active == 0 && settled.interested == 0 && settled.peak >= 1 && settled.peak <= settled.capacity,
            "Concurrent jobs must leave no compiler slot or cache interests held.");
}
} // namespace

int main() {
    auto temporary = std::filesystem::absolute(std::filesystem::temp_directory_path()).lexically_normal();
    if (!temporary.has_filename() && temporary.has_relative_path()) temporary = temporary.parent_path();
    const auto cache = temporary /
        ("penta-compiler-admission-" + std::to_string(Clock::now().time_since_epoch().count()));
    if (!cache.is_absolute() || cache.parent_path() != temporary || !std::filesystem::create_directory(cache)) {
        std::cerr << "Could not create an isolated compiler test cache.\n";
        return 1;
    }
    struct RemoveTestCache {
        std::filesystem::path path;
        ~RemoveTestCache() { std::error_code ignored; std::filesystem::remove_all(path, ignored); }
    } cleanup{cache};
    try {
        cancelledOwner(cache);
        cancelledWaiter(cache);
        processAdmission(cache);
        std::cout << "Native compiler admission and independent cache cancellation passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
