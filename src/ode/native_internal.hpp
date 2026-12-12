#pragma once
#include "native_ode.hpp"
#include <chrono>
#include <set>
#include <string_view>

namespace penta::ode::detail {
struct Generated {
    std::string source;
    std::string normalized;
    std::size_t coordinates=0, parameters=0;
    std::vector<std::string_view> projectExports{};
};
[[nodiscard]] Generated generate(const language::OdeDefinition&);
using NativeSupportHelpers = std::set<std::string, std::less<>>;
// Marker lines name an optional fragment and its prerequisites. Unmarked
// preambles and fragments named "always" are kept for the standalone ABI.
[[nodiscard]] std::string selectNativeSupport(std::string_view, const NativeSupportHelpers&,
                                             const NativeSupportHelpers& provided = {});
[[nodiscard]] std::string fullNativeSupport(std::string_view);
[[nodiscard]] std::string sha256(std::string_view);
[[nodiscard]] std::string fileHash(const std::filesystem::path&);
void checkCancelled(const NativeOptions&);
// Internal process launcher, shared by cache construction and launch regression
// probes; not exposed by the Pentarnion language or public interpreter API.
[[nodiscard]] std::string runCompilerProcess(const std::filesystem::path& compiler,
    const std::vector<std::filesystem::path>& arguments,const std::filesystem::path& cwd,
    const NativeOptions&);
struct ToolEnvironment {std::filesystem::path importPath,sysroot;};
[[nodiscard]] std::string runBoundedTool(const std::filesystem::path& executable,
    const std::vector<std::filesystem::path>& arguments,const std::filesystem::path& cwd,
    const ToolEnvironment&,const NativeOptions&);
struct CompilerActivity {
    std::size_t capacity=0,active=0,peak=0,interested=0;
};
[[nodiscard]] CompilerActivity compilerActivity();
using EvaluateFunction=int(*)(double,double,const double*,const double*,double*,double*,char*,std::size_t);
struct Model {
    void* library=nullptr;
    EvaluateFunction evaluate=nullptr;
    std::size_t coordinates=0,parameters=0;
    bool cacheHit=false;std::string key;
    std::filesystem::path projectBinary;
    ~Model();
};
[[nodiscard]] std::unique_ptr<Model> compile(const Generated&,const NativeOptions&);
[[nodiscard]] std::string canonicalProjectPath(const std::filesystem::path&);
[[nodiscard]] std::string canonicalNativeSource(std::string_view identity);
[[nodiscard]] std::string nativeSourceSlot(const std::shared_ptr<const language::SourceOrigin>&,
                                           std::string_view member);
[[nodiscard]] std::string projectSymbol(std::string_view name, const std::string& key);
[[nodiscard]] std::unique_ptr<Model> compileProjectMember(const Generated&, std::string_view slot,
                                                        const NativeOptions&);
struct ProjectMember {
    std::string slot;
    Generated generated;
};
[[nodiscard]] std::vector<std::pair<std::string, bool>> compileProjectMembers(
    const std::vector<ProjectMember>&, const NativeOptions&, bool replaceMembership,
    const std::filesystem::path& completeSource = {});
} // namespace penta::ode::detail
