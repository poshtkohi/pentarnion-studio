#pragma once

#include "language/frontend.hpp"
#include <nlohmann/json.hpp>

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace penta::runtime::detail {

enum class ResearchInvocationMode { File, Command, Worksheet };

inline std::string_view researchInvocationModeName(ResearchInvocationMode mode) {
    switch (mode) {
    case ResearchInvocationMode::File: return "file";
    case ResearchInvocationMode::Command: return "command";
    case ResearchInvocationMode::Worksheet: return "worksheet";
    }
    return "file";
}

struct ResearchSourceContext {
    std::string identity;
    std::string directory;
    std::string algebra;
    std::string gammaSource;
    std::string language;
    double gamma = 1;
    ResearchInvocationMode mode = ResearchInvocationMode::File;
};

struct ResearchInvocation {
    std::string source;
    std::string initialRandomState;
    ResearchSourceContext context;
    std::vector<language::ModuleDependency> imports;
};

// Each interpreter session owns its accepted executions. Loading an archive
// only reads data. Replay is a separate explicit action.
struct ResearchCapture {
    static constexpr std::size_t maximumSourceBytes = 12*1024*1024;
    static constexpr std::size_t maximumInvocations = 256;
    static constexpr std::size_t maximumCalls = 512;
    static constexpr std::size_t maximumCallBytes = 16*1024*1024;

    std::vector<ResearchInvocation> invocations;
    nlohmann::json calls = nlohmann::json::array();
    std::size_t sourceBytes = 0;
    std::size_t callBytes = 0;
    bool historyComplete = true;
    bool callsComplete = true;
    std::optional<ResearchSourceContext> currentContext;
    std::string currentInitialRandomState;
};

inline void beginResearchInvocation(ResearchCapture& capture, const language::AnalysisOptions& options,
                                    ResearchInvocationMode mode) noexcept {
    capture.currentContext.reset();
    try {
        const auto encoded = options.sourceDirectory.generic_u8string();
        ResearchSourceContext context{options.sourceIdentity, std::string(encoded.begin(), encoded.end()),
            options.algebraId, options.gammaSource, options.languageVersion, options.gamma, mode};
        if (context.identity.size() > 32768 || context.directory.size() > 32768 ||
            context.algebra.size() > 256 || context.gammaSource.size() > 1024 || context.language.size() > 32) {
            capture.historyComplete = false;
            return;
        }
        capture.currentContext = std::move(context);
    } catch (...) {
        capture.historyComplete = false;
    }
}

inline std::optional<std::size_t> researchInvocationSize(std::string_view source,
    const std::vector<language::ModuleDependency>& imports, std::size_t remaining) noexcept {
    if (imports.size() > 128 || source.size() > remaining) return {};
    auto bytes = source.size();
    for (const auto& item : imports) {
        if (!item.source || item.identity.size() > 32768 || item.source->size() > remaining - bytes) return {};
        bytes += item.source->size();
    }
    return bytes;
}

inline void appendResearchInvocation(ResearchCapture& capture, std::string_view source,
                                     const language::AnalysisResult& analysis) noexcept {
    try {
        const auto bytes = researchInvocationSize(source, analysis.dependencies,
            ResearchCapture::maximumSourceBytes - capture.sourceBytes);
        if (!capture.currentContext || !bytes || capture.invocations.size() >= ResearchCapture::maximumInvocations) {
            capture.historyComplete = false;
            return;
        }
        capture.invocations.push_back({std::string(source), capture.currentInitialRandomState,
            *capture.currentContext, analysis.dependencies});
        capture.sourceBytes += *bytes;
    } catch (...) {
        capture.historyComplete = false;
    }
}
}
