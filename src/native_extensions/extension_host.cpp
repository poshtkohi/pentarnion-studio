#include "extension_protocol.hpp"
#include "penta_native_extension.h"

#include <algorithm>
#include <array>
#include <limits>
#include <string_view>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#include <sys/resource.h>
#endif

namespace penta::native_extensions {
namespace {
namespace fs = std::filesystem;

static_assert(static_cast<uint32_t>(Kind::Real) == PENTA_NATIVE_REAL);
static_assert(static_cast<uint32_t>(Kind::RealMatrix) == PENTA_NATIVE_REAL_MATRIX);
static_assert(static_cast<uint32_t>(Kind::Pentarnion) == PENTA_NATIVE_PENTARNION);
static_assert(static_cast<uint32_t>(Kind::PentarnionMatrix) == PENTA_NATIVE_PENTARNION_MATRIX);
static_assert(std::numeric_limits<double>::is_iec559 && sizeof(double) == 8);

void applyHostLimits() {
#ifdef _WIN32
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
#else
    constexpr rlimit noCore{0, 0};
    rlimit addressSpace{};
    if (setrlimit(RLIMIT_CORE, &noCore) != 0 || getrlimit(RLIMIT_AS, &addressSpace) != 0)
        throw ExtensionError("Cannot set the native extension host resource limits.");
    addressSpace.rlim_cur = std::min<rlim_t>(addressSpace.rlim_cur, 1024ULL * 1024 * 1024);
    if (setrlimit(RLIMIT_AS, &addressSpace) != 0)
        throw ExtensionError("Cannot set the native extension host memory limit.");
#endif
}

std::string_view moduleText(const char* source) {
    if (!source) throw ExtensionError("Native extension module descriptor contains a missing name.");
    for (std::size_t length = 0; length <= detail::maxDescriptorText; ++length)
        if (!source[length]) return {source, length};
    throw ExtensionError("Native extension module descriptor name exceeds its size limit.");
}

class Module {
public:
    explicit Module(const fs::path& path) : path_(path) {
#ifdef _WIN32
        if (path.extension() != L".dll") throw ExtensionError("A Windows native extension library requires .dll.");
        handle_ = LoadLibraryExW(path.c_str(), nullptr,
            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!handle_) throw ExtensionError("Cannot load the native extension DLL or a required dependency (Windows error " +
            std::to_string(GetLastError()) + ").");
#else
        if (path.extension() != ".so") throw ExtensionError("A Linux native extension library requires .so.");
        handle_ = dlopen(path.c_str(), RTLD_LOCAL | RTLD_NOW);
        if (!handle_) {
            const auto* error = dlerror();
            throw ExtensionError("Cannot load the native extension library: " + std::string(error ? error : "unknown loader error"));
        }
#endif
    }

    Module(const Module&) = delete;
    Module& operator=(const Module&) = delete;

    ~Module() {
#ifdef _WIN32
        if (handle_) FreeLibrary(handle_);
#else
        if (handle_) dlclose(handle_);
#endif
    }

    const PentaNativeModule* descriptor() const {
        constexpr char symbol[] = "penta_native_extension_query_v1";
#ifdef _WIN32
        const auto address = GetProcAddress(handle_, symbol);
        HMODULE owner = nullptr;
        if (!address || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(address), &owner) ||
            owner != handle_)
            throw ExtensionError("The native extension library does not define its own SDK entry point.");
        const auto query = reinterpret_cast<PentaNativeQuery>(reinterpret_cast<void*>(address));
#else
        const auto address = dlsym(handle_, symbol);
        Dl_info owner{};
        std::error_code error, originalError;
        const auto canonicalLibrary = fs::canonical(path_, originalError);
        if (!address || !dladdr(address, &owner) || !owner.dli_fname ||
            fs::canonical(owner.dli_fname, error) != canonicalLibrary || error || originalError)
            throw ExtensionError("The native extension library does not define its own SDK entry point.");
        const auto query = reinterpret_cast<PentaNativeQuery>(address);
#endif
        const auto* descriptor = query(PENTA_NATIVE_EXTENSION_ABI_V1);
        if (!descriptor || descriptor->struct_size < sizeof(PentaNativeModule) ||
            descriptor->abi_version != PENTA_NATIVE_EXTENSION_ABI_V1)
            throw ExtensionError("Native extension module ABI does not match Studio's SDK.");
        return descriptor;
    }

private:
    fs::path path_;
#ifdef _WIN32
    HMODULE handle_ = nullptr;
#else
    void* handle_ = nullptr;
#endif
};

PentaNativeFunction selectExport(const PentaNativeModule& module, const Invocation& request) {
    if (moduleText(module.package_id) != request.packageId ||
        moduleText(module.package_version) != request.packageVersion)
        throw ExtensionError("Native extension library package or version differs from the manifest.");
    if (!module.export_count || module.export_count > detail::maxExports || !module.exports)
        throw ExtensionError("Native extension library reports an invalid export table.");

    const PentaNativeExport* selected = nullptr;
    std::vector<std::string_view> names;
    names.reserve(module.export_count);
    for (std::size_t i = 0; i < module.export_count; ++i) {
        const auto& entry = module.exports[i];
        const auto name = moduleText(entry.name);
        if (name.empty() || !entry.invoke || entry.input_count > maxArguments ||
            !entry.output_count || entry.output_count > maxArguments ||
            std::find(names.begin(), names.end(), name) != names.end())
            throw ExtensionError("Native extension library has a malformed or duplicate export descriptor.");
        names.push_back(name);
        if (name == request.exportName) selected = &entry;
    }
    if (!selected)
        throw ExtensionError("Native extension library does not contain the requested export.");
    if (selected->input_count != request.inputs.size() || selected->output_count != request.outputs.size())
        throw ExtensionError("Native extension export signature differs from the manifest.");
    return selected->invoke;
}

Result execute(const Invocation& request) {
    Result result;
    result.sha256 = detail::binaryHash(request.library);
    if (!request.sha256.empty() && request.sha256 != result.sha256)
        throw ExtensionError("Native extension library fails the manifest SHA-256 pin.");

    const Module module(request.library);
    const auto callable = selectExport(*module.descriptor(), request);

    std::vector<PentaNativeInput> inputs;
    inputs.reserve(request.inputs.size());
    for (const auto& input : request.inputs) {
        inputs.push_back({static_cast<uint32_t>(input.kind), input.rows, input.columns,
            input.values.size(), input.values.data()});
    }

    const auto capacities = detail::outputCapacities(request.outputs);
    std::vector<PentaNativeOutput> outputs;
    outputs.reserve(request.outputs.size());
    result.outputs.reserve(request.outputs.size());
    for (std::size_t i = 0; i < request.outputs.size(); ++i) {
        const auto& spec = request.outputs[i];
        const auto capacity = capacities[i];
        Value value{spec.kind, spec.rows, spec.columns,
            std::vector<double>(static_cast<std::size_t>(capacity), std::numeric_limits<double>::quiet_NaN())};
        result.outputs.push_back(std::move(value));
        outputs.push_back({static_cast<uint32_t>(spec.kind), spec.rows, spec.columns, 0,
            capacity, result.outputs.back().values.data()});
    }

    std::array<char, detail::maxDiagnosticText> diagnostic{};
    PentaNativeCall call{sizeof(PentaNativeCall), PENTA_NATIVE_EXTENSION_ABI_V1,
        request.gamma, static_cast<uint32_t>(inputs.size()), static_cast<uint32_t>(outputs.size()),
        inputs.data(), outputs.data(), diagnostic.data(), diagnostic.size()};
    const auto status = callable(&call);
    if (status) {
        const auto end = std::find(diagnostic.begin(), diagnostic.end(), '\0');
        const std::string message(diagnostic.begin(), end);
        throw ExtensionError("Native extension export failed with status " + std::to_string(status) +
            (message.empty() ? "." : ": " + message));
    }

    for (std::size_t i = 0; i < outputs.size(); ++i) {
        const auto& native = outputs[i];
        auto& value = result.outputs[i];
        if (native.data != value.values.data() || native.capacity != capacities[i] ||
            native.kind != static_cast<uint32_t>(value.kind) || native.count > native.capacity)
            throw ExtensionError("Native extension changed a host-owned output descriptor or its buffer bounds.");
        if (native.count != detail::valueCount(value.kind, native.rows, native.columns))
            throw ExtensionError("Native extension returned an inconsistent output count and shape.");
        value.rows = native.rows;
        value.columns = native.columns;
        value.values.resize(static_cast<std::size_t>(native.count));
    }

    detail::validateResult(request, result);
    return result;
}
}
} // namespace penta::native_extensions

int main() {
    namespace extensions = penta::native_extensions;
    try {
        extensions::applyHostLimits();
        const auto request = extensions::detail::readRequest(extensions::detail::requestFile);
        const auto result = extensions::execute(request);
        extensions::detail::writeResult(extensions::detail::responseFile, result);
        return 0;
    } catch (const std::exception& error) {
        extensions::detail::writeDiagnostic(extensions::detail::diagnosticFile, error.what());
    } catch (...) {
        extensions::detail::writeDiagnostic(extensions::detail::diagnosticFile, "Native extension host received an unknown exception.");
    }
    return 2;
}
