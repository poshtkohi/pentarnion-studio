// Queried once before the scheduler admits any work. A zero platform field
// means that the OS did not expose a corresponding constraint.
namespace {
std::size_t environmentWorkerLimit() noexcept {
    const char* raw = std::getenv("PENTA_TASK_WORKERS");
    if (!raw) return 0;
    const std::string_view token(raw);
    std::size_t value = 0;
    const auto parsed = std::from_chars(token.begin(), token.end(), value);
    if (parsed.ec != std::errc{} || parsed.ptr != token.end() || value == 0 || value > maximumWorkers)
        return 0;
    return value;
}

#if defined(_WIN32) || defined(__linux__)
void narrowLimit(std::size_t& limit, std::size_t candidate) noexcept {
    if (candidate != 0) limit = limit == 0 ? candidate : std::min(limit, candidate);
}
#endif

#if defined(__linux__)
std::size_t linuxAffinity() {
    for (std::size_t slots = CPU_SETSIZE; slots <= 65536; slots *= 2) {
        const auto bytes = CPU_ALLOC_SIZE(slots);
        auto* set = CPU_ALLOC(slots);
        if (!set) return 0;
        CPU_ZERO_S(bytes, set);
        const auto status = sched_getaffinity(0, bytes, set);
        const auto error = errno;
        const auto used = status == 0 ? static_cast<std::size_t>(CPU_COUNT_S(bytes, set)) : 0;
        CPU_FREE(set);
        if (status == 0 || error != EINVAL) return used;
    }
    return 0;
}

bool hasController(std::string_view list, std::string_view controller) noexcept {
    while (!list.empty()) {
        const auto separator = list.find(',');
        if (list.substr(0, separator) == controller) return true;
        if (separator == std::string_view::npos) return false;
        list.remove_prefix(separator + 1);
    }
    return false;
}

std::string mountPath(std::string_view value) {
    // mountinfo escapes whitespace and backslash in the filesystem fields.
    std::string result;
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '\\' && i + 3 < value.size()) {
            const auto digits = value.substr(i + 1, 3);
            if (std::all_of(digits.begin(), digits.end(), [](char c) { return c >= '0' && c <= '7'; })) {
                result += static_cast<char>((digits[0] - '0') * 64 + (digits[1] - '0') * 8 + (digits[2] - '0'));
                i += 3;
                continue;
            }
        }
        result += value[i];
    }
    return result;
}

std::size_t quotaWorkerSlots(std::string_view quota, std::uint64_t period) noexcept {
    if (!period) return 0;
    std::uint64_t budget = 0;
    const auto parsed = std::from_chars(quota.data(), quota.data() + quota.size(), budget);
    if (parsed.ec != std::errc{} || parsed.ptr != quota.data() + quota.size() || !budget)
        return 0; // "max", "-1", and malformed entries.
    return static_cast<std::size_t>(std::clamp<std::uint64_t>(budget / period, 1, maximumWorkers));
}

std::size_t linuxQuota() {
    namespace fs = std::filesystem;
    fs::path unified, legacy;
    std::ifstream membership("/proc/self/cgroup");
    for (std::string line; std::getline(membership, line);) {
        const auto first = line.find(':');
        const auto second = first == std::string::npos ? first : line.find(':', first + 1);
        if (second == std::string::npos) continue;
        const auto controllers = std::string_view(line).substr(first + 1, second - first - 1);
        if (controllers.empty()) unified = line.substr(second + 1);
        else if (hasController(controllers, "cpu")) legacy = line.substr(second + 1);
    }

    std::size_t limit = 0;
    std::ifstream mounts("/proc/self/mountinfo");
    for (std::string line; std::getline(mounts, line);) {
        const auto divider = line.find(" - ");
        if (divider == std::string::npos) continue;
        std::istringstream right(line.substr(divider + 3));
        std::string type, device, options;
        if (!(right >> type >> device >> options)) continue;
        const bool v2 = type == "cgroup2";
        if (!v2 && (type != "cgroup" || !hasController(options, "cpu"))) continue;
        const auto& member = v2 ? unified : legacy;
        if (member.empty() || !member.is_absolute()) continue;
        std::istringstream left(line.substr(0, divider));
        std::string id, parent, major, rootField, pointField;
        if (!(left >> id >> parent >> major >> rootField >> pointField)) continue;
        const fs::path point(mountPath(pointField));
        const fs::path root(mountPath(rootField));
        if (!root.is_absolute() || !point.is_absolute()) continue;
        auto tail = member.lexically_normal().lexically_relative(root.lexically_normal());
        if (tail.empty() || *tail.begin() == "..") {
            // A cgroup namespace can present its own membership root as "/".
            if (member != "/") continue;
            tail = ".";
        }
        for (auto directory = (point / tail).lexically_normal();;) {
            std::string budget;
            std::uint64_t period = 0;
            if (v2) {
                std::ifstream file(directory / "cpu.max");
                file >> budget >> period;
            } else {
                std::ifstream limitFile(directory / "cpu.cfs_quota_us");
                std::ifstream periodFile(directory / "cpu.cfs_period_us");
                limitFile >> budget;
                periodFile >> period;
            }
            if (!budget.empty()) narrowLimit(limit, quotaWorkerSlots(budget, period));
            if (directory == point || directory.parent_path() == directory) break;
            directory = directory.parent_path();
        }
    }
    return limit;
}
#endif

#if defined(_WIN32)
std::size_t windowsAffinity(HANDLE process, std::size_t host) {
    std::size_t limited = 0;
    std::vector<USHORT> groups(std::max<WORD>(1, GetActiveProcessorGroupCount()));
    auto count = static_cast<USHORT>(groups.size());
    if (GetProcessGroupAffinity(process, &count, groups.data())) {
        std::size_t affinity = 0;
        for (USHORT i = 0; i < count; ++i) affinity += GetActiveProcessorCount(groups[i]);
        if (count == 1) {
            DWORD_PTR processMask = 0, systemMask = 0;
            if (GetProcessAffinityMask(process, &processMask, &systemMask) && processMask)
                affinity = std::popcount(processMask);
        }
        narrowLimit(limited, affinity);
    } else if (groups.size() == 1) {
        DWORD_PTR processMask = 0, systemMask = 0;
        if (GetProcessAffinityMask(process, &processMask, &systemMask) && processMask)
            narrowLimit(limited, std::popcount(processMask));
    }

    const auto kernel = GetModuleHandleW(L"kernel32.dll");
    using CpuSetsQuery = BOOL (WINAPI *)(HANDLE, PULONG, ULONG, PULONG);
    const auto defaultSets = kernel ? GetProcAddress(kernel, "GetProcessDefaultCpuSets") : nullptr;
    if (defaultSets) {
        ULONG selected = 0;
        const auto query = std::bit_cast<CpuSetsQuery>(defaultSets);
        if (query(process, nullptr, 0, &selected) || GetLastError() == ERROR_INSUFFICIENT_BUFFER)
            narrowLimit(limited, static_cast<std::size_t>(selected));
    }

    JOBOBJECT_EXTENDED_LIMIT_INFORMATION jobAffinity{};
    if (QueryInformationJobObject(nullptr, JobObjectExtendedLimitInformation,
                                  &jobAffinity, sizeof(jobAffinity), nullptr) &&
        (jobAffinity.BasicLimitInformation.LimitFlags & JOB_OBJECT_LIMIT_AFFINITY))
        narrowLimit(limited, std::popcount(jobAffinity.BasicLimitInformation.Affinity));

    std::vector<GROUP_AFFINITY> jobGroups(groups.size());
    DWORD bytes = 0;
    if (QueryInformationJobObject(nullptr, JobObjectGroupInformationEx, jobGroups.data(),
                                  static_cast<DWORD>(jobGroups.size() * sizeof(GROUP_AFFINITY)), &bytes)) {
        std::size_t affinity = 0;
        for (std::size_t i = 0; i < bytes / sizeof(GROUP_AFFINITY) && i < jobGroups.size(); ++i)
            affinity += std::popcount(jobGroups[i].Mask);
        narrowLimit(limited, affinity);
    }
    return std::min(host, limited);
}

std::size_t windowsQuota(std::size_t host) noexcept {
    JOBOBJECT_CPU_RATE_CONTROL_INFORMATION control{};
    if (!QueryInformationJobObject(nullptr, JobObjectCpuRateControlInformation, &control, sizeof(control), nullptr)
        || !(control.ControlFlags & JOB_OBJECT_CPU_RATE_CONTROL_ENABLE)) return 0;
    std::uint64_t rate = 0;
    if (control.ControlFlags & JOB_OBJECT_CPU_RATE_CONTROL_HARD_CAP) rate = control.CpuRate;
    else if (control.ControlFlags & JOB_OBJECT_CPU_RATE_CONTROL_MIN_MAX_RATE)
        // MaxRate is the high 16 bits of the rate union on Windows. Some
        // toolchains expose only the DWORD view of the same documented ABI.
        rate = control.CpuRate >> 16;
    return rate != 0 && rate <= 10000
        ? static_cast<std::size_t>(std::max<std::uint64_t>(1, static_cast<std::uint64_t>(host) * rate / 10000))
        : 0;
}
#endif

CpuCapabilities platformCapabilities() noexcept {
    auto host = static_cast<std::size_t>(std::thread::hardware_concurrency());
    std::size_t affinity = 0, quota = 0;
    try {
#if defined(_WIN32)
        if (const auto active = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS)) host = active;
        affinity = windowsAffinity(GetCurrentProcess(), std::max<std::size_t>(1, host));
        quota = windowsQuota(std::max<std::size_t>(1, host));
#elif defined(__linux__)
        if (const auto active = sysconf(_SC_NPROCESSORS_ONLN); active > 0) host = static_cast<std::size_t>(active);
        affinity = linuxAffinity();
        quota = linuxQuota();
#endif
    } catch (...) {
        // OS discovery is advisory when the process cannot read its limits.
    }
    return resolveCpuCapabilities(host, affinity, quota, environmentWorkerLimit());
}
}

const CpuCapabilities& cpuCapabilities() noexcept {
    static const auto detected = platformCapabilities();
    return detected;
}

std::size_t resolveWorkerRequest(std::size_t requested, std::size_t allowance) {
    if (requested > maximumWorkers)
        throw std::invalid_argument("Worker count must be 0 (automatic) or an integer from 1 to 256.");
    const auto available = std::clamp<std::size_t>(allowance, 1, maximumWorkers);
    return requested ? std::min(requested, available) : available;
}

