#include "runtime/interpreter.hpp"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

int main() {
    struct Example {
        const char* path;
        std::size_t expectedPlots = 0;
    };
    std::vector<Example> examples{
        {"pdes-and-finite-elements/pdes-and-geometry/main.p", 4},
        {"pdes-and-finite-elements/pdes-and-geometry/geometry.p", 4},
        {"dynamics-and-bifurcations/chaos-analysis/main.p"},
        {"dynamics-and-bifurcations/chaos-analysis/lorenz.p"},
        {"dynamics-and-bifurcations/chaos-analysis/paper1_lyapunov.p"},
        {"parallel-computing/parallel-map-ensembles/main.p"},
        {"statistics-and-signal-processing/signal-analysis/main.p"},
        {"statistics-and-signal-processing/statistics/main.p"},
        {"algebra-and-identities/symbolic-algebra/main.p"},
        {"research-tools-and-studio/reproducible-analysis/main.p"},
        {"dynamics-and-bifurcations/map-explorer/main.p"},
        {"optimization-and-control/evolutionary-optimization/main.p"},
        {"optimization-and-control/evolutionary-optimization/pentarnion_and_log.p"},
        {"optimization-and-control/iteration-callbacks/main.p"},
    };
    if (std::getenv("PENTA_RUN_PAPER_PDE"))
        examples.push_back({"pdes-and-finite-elements/pdes-and-geometry/paper_pde_eta1.p", 10});

    penta::runtime::ExecutionOptions options;
    options.dataDirectory = std::filesystem::temp_directory_path() /
        ("penta-frontier-examples-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(options.dataDirectory);
    options.odeCacheDirectory = options.dataDirectory / ".penta-cache/odes";
    const auto root = std::filesystem::path(PENTA_SOURCE_DIR) / "examples";
    int failed = 0, checks = 0;
    for (const auto& example : examples) {
        std::ifstream input(root / example.path);
        const std::string text(std::istreambuf_iterator<char>(input), {});
        auto result = penta::runtime::execute(text, {}, options);
        ++checks;
        if (text.empty() || !result.ok()) {
            ++failed;
            std::cerr << "Example failed: " << example.path << '\n';
            for (const auto& diagnostic : result.analysis.diagnostics)
                std::cerr << diagnostic.code << ": " << diagnostic.message << '\n';
            for (const auto& diagnostic : result.runtimeDiagnostics)
                std::cerr << diagnostic.code << ": " << diagnostic.message << '\n';
            continue;
        }
        std::size_t plots = 0;
        for (const auto& action : result.figureActions)
            if (action.kind == penta::runtime::FigureActionKind::Plot) ++plots;
        ++checks;
        std::cout << example.path << ": " << result.operations << " operations, " << plots << " plots\n";
        if (example.expectedPlots && plots != example.expectedPlots) {
            ++failed;
            std::cerr << "Expected " << example.expectedPlots << " data-bearing panels: "
                      << example.path << '\n';
        }
    }
    std::error_code ignored;
    std::filesystem::remove_all(options.dataDirectory, ignored);
    std::cout << checks << " frontier example checks, " << failed << " failures\n";
    return failed ? 1 : 0;
}
