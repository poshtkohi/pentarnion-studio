#include "extension_client.hpp"

#include "extension_protocol.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <mutex>
#include <thread>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <limits>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace penta::native_extensions {
namespace fs = std::filesystem;
namespace {
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
std::timed_mutex extensionCall;
constexpr int hostFailure = 2;

void checkStop(const std::shared_ptr<std::atomic_bool>& cancellation, Clock::time_point deadline) {
    if (cancellation && cancellation->load(std::memory_order_relaxed))
        throw ExtensionError("Native extension call cancelled.", true);
    if (Clock::now() >= deadline) throw ExtensionError("Native extension call timed out.");
}

fs::path applicationPath() {
#ifdef _WIN32
    std::array<wchar_t, 32768> path{};
    const auto size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (!size || size >= path.size()) throw ExtensionError("Cannot locate the native extension host.");
    return fs::path(std::wstring(path.data(), size));
#else
    std::array<char, 32768> path{};
    const auto size = readlink("/proc/self/exe", path.data(), path.size());
    if (size <= 0 || static_cast<std::size_t>(size) >= path.size())
        throw ExtensionError("Cannot locate the native extension host.");
    return fs::path(std::string(path.data(), static_cast<std::size_t>(size)));
#endif
}

fs::path resolveHost(const fs::path& selected) {
#ifdef _WIN32
    constexpr auto worker = "penta-extension-host.exe";
#else
    constexpr auto worker = "penta-extension-host";
#endif
    const auto path = selected.empty() ? applicationPath().parent_path() / worker : selected;
    if (!path.is_absolute()) throw ExtensionError("The native extension host requires an absolute path.");
    std::error_code error;
    const auto canonical = fs::canonical(path, error);
    if (error || !fs::is_regular_file(canonical, error))
        throw ExtensionError("The Studio native extension host is missing from the runtime directory.");
    return canonical;
}

class Exchange {
public:
    Exchange() {
        std::error_code error;
        const auto root = fs::temp_directory_path(error);
        if (error) throw ExtensionError("Cannot locate the native extension exchange directory.");
#ifdef _WIN32
        static std::atomic_uint64_t counter{0};
        for (int attempt = 0; attempt < 64; ++attempt) {
            const auto id = std::to_string(GetCurrentProcessId()) + "-" +
                std::to_string(GetTickCount64()) + "-" +
                std::to_string(counter.fetch_add(1, std::memory_order_relaxed));
            const auto candidate = root / ("penta-ext-" + id);
            if (fs::create_directory(candidate, error)) {
                directory_ = candidate;
                return;
            }
            if (error && error != std::errc::file_exists) break;
        }
#else
        auto candidate = (root / "penta-ext-XXXXXXXX").string();
        if (mkdtemp(candidate.data())) {
            directory_ = candidate;
            return;
        }
#endif
        throw ExtensionError("Cannot create a private native extension exchange directory.");
    }

    Exchange(const Exchange&) = delete;
    Exchange& operator=(const Exchange&) = delete;

    ~Exchange() {
        std::error_code error;
        // Delete only exchange files. Never recurse through paths a module
        // could have created.
        for (const auto* name : {detail::requestFile, detail::responseFile, detail::diagnosticFile})
            fs::remove(directory_ / name, error);
        fs::remove(directory_, error);
    }

    const fs::path& directory() const noexcept { return directory_; }

private:
    fs::path directory_;
};

#ifdef _WIN32
class Handle {
public:
    explicit Handle(HANDLE value = nullptr) : value_(value) {}
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    ~Handle() { if (value_) CloseHandle(value_); }
    HANDLE get() const noexcept { return value_; }
private:
    HANDLE value_;
};

std::wstring workerEnvironment(const fs::path& executable) {
    std::array<wchar_t, 32768> path{};
    const auto size = GetWindowsDirectoryW(path.data(), static_cast<UINT>(path.size()));
    if (!size || size >= path.size()) throw ExtensionError("Cannot locate the Windows system directory.");
    const std::wstring windows(path.data(), size);
    std::wstring environment = L"PATH=" + executable.parent_path().wstring() + L";" + windows + L"\\System32";
    environment.push_back(L'\0');
    environment += L"SystemRoot=" + windows;
    environment.push_back(L'\0');
    environment.push_back(L'\0');
    return environment;
}

int runHost(const fs::path& executable, const fs::path& directory,
            const std::shared_ptr<std::atomic_bool>& cancellation, Clock::time_point deadline) {
    const Handle job(CreateJobObjectW(nullptr, nullptr));
    if (!job.get()) throw ExtensionError("Cannot isolate the native extension host process.");
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags =
        JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_PROCESS_MEMORY;
    limits.ProcessMemoryLimit = 1024ULL * 1024 * 1024;
    if (!SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation, &limits, sizeof(limits)))
        throw ExtensionError("Cannot set the native extension host resource limits.");

    auto command = L"\"" + executable.wstring() + L"\"";
    auto environment = workerEnvironment(executable);
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    constexpr DWORD flags = CREATE_NO_WINDOW | CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT;
    if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE, flags,
                        environment.data(), directory.c_str(), &startup, &process))
        throw ExtensionError("Cannot start the native extension host.");

    const Handle worker(process.hProcess);
    const Handle thread(process.hThread);
    if (!AssignProcessToJobObject(job.get(), worker.get()) || ResumeThread(thread.get()) == DWORD(-1)) {
        TerminateProcess(worker.get(), 1);
        WaitForSingleObject(worker.get(), 1000);
        throw ExtensionError("Cannot attach the native extension host to its process limits.");
    }

    try {
        for (;;) {
            checkStop(cancellation, deadline);
            const auto status = WaitForSingleObject(worker.get(), 20);
            if (status == WAIT_OBJECT_0) break;
            if (status != WAIT_TIMEOUT) throw ExtensionError("Cannot wait for the native extension host.");
        }
    } catch (...) {
        TerminateJobObject(job.get(), 1);
        WaitForSingleObject(worker.get(), 1000);
        throw;
    }

    DWORD status = 1;
    if (!GetExitCodeProcess(worker.get(), &status)) throw ExtensionError("Cannot read the native extension host status.");
    return status == 0 || status == hostFailure ? static_cast<int>(status) : 1;
}
#else
class Worker {
public:
    explicit Worker(pid_t process) : process_(process) {}
    Worker(const Worker&) = delete;
    Worker& operator=(const Worker&) = delete;
    ~Worker() {
        // The leader is unreaped until here, so the ID cannot be reused before
        // the process-group and direct kill operations.
        kill(-process_, SIGKILL);
        kill(process_, SIGKILL);
        while (waitpid(process_, nullptr, 0) < 0 && errno == EINTR) {}
    }
private:
    pid_t process_;
};

void closeInheritedDescriptors(int upper) noexcept {
#ifdef SYS_close_range
    if (syscall(SYS_close_range, 3U, ~0U, 0U) == 0) return;
#endif
    for (int fd = 3; fd < upper; ++fd) close(fd);
}

int runHost(const fs::path& executable, const fs::path& directory,
            const std::shared_ptr<std::atomic_bool>& cancellation, Clock::time_point deadline) {
    auto executableText = executable.string();
    const auto directoryText = directory.string();
    char language[] = "LANG=C";
    char systemPath[] = "PATH=/usr/bin:/bin";
    char* environment[] = {language, systemPath, nullptr};
    char* arguments[] = {executableText.data(), nullptr};
    const char* executableName = executableText.c_str();
    const char* workingDirectory = directoryText.c_str();
    rlimit descriptors{};
    if (getrlimit(RLIMIT_NOFILE, &descriptors) != 0)
        throw ExtensionError("Cannot read the host file descriptor limit.");
    const auto upper = static_cast<int>(std::min<rlim_t>(descriptors.rlim_cur, std::numeric_limits<int>::max()));
    const pid_t pid = fork();
    if (pid < 0) throw ExtensionError("Cannot start the native extension host.");
    if (pid == 0) {
        const int nullFile = open("/dev/null", O_RDWR);
        if (nullFile < 0 || setsid() < 0 || chdir(workingDirectory) < 0 ||
            dup2(nullFile, STDIN_FILENO) < 0 || dup2(nullFile, STDOUT_FILENO) < 0 ||
            dup2(nullFile, STDERR_FILENO) < 0)
            _exit(127);
        closeInheritedDescriptors(upper);
        execve(executableName, arguments, environment);
        _exit(127);
    }

    const Worker worker(pid);
    for (;;) {
        checkStop(cancellation, deadline);
        siginfo_t status{};
        if (waitid(P_PID, static_cast<id_t>(pid), &status, WEXITED | WNOWAIT | WNOHANG) < 0) {
            if (errno == EINTR) continue;
            throw ExtensionError("Cannot wait for the native extension host.");
        }
        if (status.si_pid == pid) {
            if (status.si_code == CLD_EXITED && (status.si_status == 0 || status.si_status == hostFailure))
                return status.si_status;
            return 1;
        }
        std::this_thread::sleep_for(20ms);
    }
}
#endif
}

Result invoke(const Invocation& request, const std::shared_ptr<std::atomic_bool>& cancellation) {
    detail::validateInvocation(request);
    const auto deadline = Clock::now() + std::chrono::milliseconds(request.timeoutMs);
    std::unique_lock lock(extensionCall, std::defer_lock);
    do {
        checkStop(cancellation, deadline);
    } while (!lock.try_lock_for(20ms));
    checkStop(cancellation, deadline);

    const auto host = resolveHost(request.hostExecutable);
    const Exchange exchange;
    detail::writeRequest(exchange.directory() / detail::requestFile, request);
    checkStop(cancellation, deadline);
    const auto status = runHost(host, exchange.directory(), cancellation, deadline);
    checkStop(cancellation, deadline);
    if (status == hostFailure) {
        const auto diagnostic = detail::readDiagnostic(exchange.directory() / detail::diagnosticFile);
        throw ExtensionError(diagnostic.empty() ? "Native extension host reported an error." : diagnostic);
    }
    if (status) throw ExtensionError("Native extension host stopped unexpectedly.");

    auto result = detail::readResult(exchange.directory() / detail::responseFile);
    detail::validateResult(request, result);
    return result;
}

} // namespace penta::native_extensions
