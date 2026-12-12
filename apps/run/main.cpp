#include "../cli_support.hpp"
#include "ide/worksheet_format.hpp"
#include "../distribution_activity.hpp"
#include "runtime/interpreter.hpp"

namespace {
void printBufferedOutput(const penta::runtime::ExecutionResult& result) {
    for (auto n=result.consoleInputShown;n<result.output.size();++n)
        std::cout << result.output[n] << '\n';
    std::cout.flush();
}

std::optional<std::string> readConsoleReply(std::string_view prompt,bool) {
    std::cout << prompt << std::flush;
    std::string reply;
    bool truncated=false;
    while (true) {
        const auto next=std::cin.get();
        if (next==std::char_traits<char>::eof()) {
            if (reply.empty()) return std::nullopt;
            break;
        }
        if (next=='\n') break;
        if (reply.size()<=penta::runtime::maximumConsoleInputBytes) reply.push_back(static_cast<char>(next));
        else truncated=true;
    }
    if (!truncated && !reply.empty() && reply.back()=='\r') reply.pop_back();
    return reply;
}

int runWorksheet(const penta::cli::Options& options, std::string_view source,
                 const penta::runtime::ExecutionOptions& execution) {
    const auto sheet = penta::worksheet::decode(source);
    auto analysis = options.analysis;
    analysis.algebraId = sheet.algebra;
    analysis.gamma = sheet.gamma;
    analysis.languageVersion = sheet.language;
    std::vector<std::string> codeCells;
    for (const auto& cell : sheet.cells)
        if (cell.kind == penta::worksheet::CellKind::Code)
            codeCells.push_back(penta::worksheet::cellIdentity(options.analysis.sourceIdentity, cell.id));
    penta::runtime::InterpreterSession session;
    for (const auto& cell : sheet.cells) {
        if (cell.kind == penta::worksheet::CellKind::Narrative) continue;
        analysis.sourceIdentity = penta::worksheet::cellIdentity(options.analysis.sourceIdentity, cell.id);
        auto groupExecution = execution;
        groupExecution.nativeWorksheetCells = codeCells;
        for (const auto& panel : sheet.controls) {
            if (panel.cell == cell.id) groupExecution.uiRestoredPanels.push_back(panel);
        }
        const auto result = session.runCell(cell.source, analysis, groupExecution);
        printBufferedOutput(result);
        penta::cli::textDiagnostics(result.analysis.diagnostics, analysis.sourceIdentity, cell.source);
        penta::cli::textDiagnostics(result.runtimeDiagnostics, analysis.sourceIdentity, cell.source);
        if (!result.ok()) return 1;
    }
    return 0;
}

int runFile(const std::vector<std::string>& arguments) {
    penta::cli::Options options;
    std::string error;
    if (!penta::cli::parseArguments(arguments, true, options, error))
        return penta::cli::inputFailure("penta-run", options, error);
    if (options.help) { penta::cli::help("penta-run", true); return 0; }
    if (options.version) { std::cout << "penta-run " << penta::cli::toolVersion << " (bounded interpreter)\n"; return 0; }
    std::string source;
    if (!penta::cli::loadSource(options.file, source, error))
        return penta::cli::inputFailure("penta-run", options, error);
    const auto sourcePath = std::filesystem::absolute(penta::cli::utf8Path(options.file)).lexically_normal();
    options.analysis.sourceDirectory = sourcePath.parent_path();
    const auto nativeLibrary = penta::runtime::documentNativeLibraryForSource(sourcePath);
    const auto identity = (nativeLibrary ? nativeLibrary->identity : sourcePath).generic_u8string();
    options.analysis.sourceIdentity.assign(identity.begin(), identity.end());
    penta::runtime::ExecutionOptions execution;
    execution.consoleInput=readConsoleReply;
    execution.consoleInputProgress=printBufferedOutput;
    execution.allowFigures = options.headlessFigures;
    execution.nativeFigureExport = options.headlessFigures;
    execution.consoleProgress=[](std::string_view line,bool) {
        std::cout << line << '\n' << std::flush;
    };
    execution.dataDirectory = options.analysis.sourceDirectory;
    const auto cacheRoot = nativeLibrary ? nativeLibrary->identity.parent_path() : execution.dataDirectory;
    execution.odeCacheDirectory = cacheRoot / ".penta-cache" / "odes";
    execution.odeProjectLibrary = nativeLibrary;
    auto extension = penta::cli::utf8Path(options.file).extension().string();
    for (char& c : extension) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    if (extension == ".pw") {
        if constexpr (penta::worksheet::enabled) return runWorksheet(options, source, execution);
        return penta::cli::inputFailure("penta-run", options, "Worksheet support is disabled in this build.");
    }
    const auto result = penta::runtime::execute(source, options.analysis, execution);
    printBufferedOutput(result);
    penta::cli::textDiagnostics(result.analysis.diagnostics, options.file, source);
    penta::cli::textDiagnostics(result.runtimeDiagnostics, options.file, source);
    return result.ok() ? 0 : 1;
}
}

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv) {
#endif
    try { penta::DistributionActivity activity;if(!activity.valid())throw std::runtime_error("Cannot register running work for safe installation updates.");return runFile(penta::cli::arguments(argc, argv)); }
    catch (const std::exception& error) {
        std::cerr << "penta-run: input/operating-system failure: " << error.what() << '\n';
        return 2;
    }
}
