#pragma once
#include "language/frontend.hpp"
#include <string>
#include <string_view>
#include <vector>
#include <filesystem>
#include <map>
namespace penta::exporting {
enum class Target { Python, Matlab };
struct Options {
    std::string sourceName="source.p";
    // The explicit Python adapter maps BDF to SciPy BDF, not CVODE. Unsupported
    // solver/event/sensitivity options remain errors even when this is enabled.
    bool allowPythonBdfAdapter=false;
    bool allowMatlabOde15sAdapter=false;
    bool allowScientificAdapters=false;
    std::filesystem::path sourceDirectory{}; // Root for bundling literal numeric CSV inputs.
    std::map<std::string,std::string> compiledRuntimeFiles; // Optional host-supplied target runtime resources.
};
struct File {std::string name,contents;};
struct SourceMapping {std::string file,source;std::size_t line=1;language::SourceSpan span;};
struct Result {
    std::vector<File> files;
    std::vector<language::Diagnostic> diagnostics;
    std::vector<SourceMapping> sourceMap;
    std::string compatibilityReport;
    [[nodiscard]] bool ok() const noexcept;
};
// No source is evaluated and no files/processes are written/launched. The caller
// chooses an output directory only after inspecting ok(). Failure returns no
// executable files; each unsupported AST node has an original byte span.
[[nodiscard]] Result exportProgram(const language::AnalysisResult&,Target,const Options& = {});
}
