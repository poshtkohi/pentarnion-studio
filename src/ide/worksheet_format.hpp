#pragma once
#include "runtime/interactive_controls.hpp"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace penta::worksheet {
#ifdef PENTA_ENABLE_WORKSHEETS
constexpr bool enabled = PENTA_ENABLE_WORKSHEETS != 0;
#else
constexpr bool enabled = true;
#endif
inline constexpr std::size_t maxFileBytes = 4 * 1024 * 1024;
inline constexpr std::size_t maxCells = 128;
inline constexpr std::size_t maxCellBytes = 256 * 1024;
inline constexpr std::size_t maxRecordedOutputBytes = 128 * 1024;
inline constexpr std::size_t maxRecordedWorksheetBytes = 512 * 1024;
inline constexpr std::size_t maxRecordedPlotBytes = 64 * 1024;
inline constexpr std::size_t maxRecordedJobs = 24;
inline constexpr std::size_t maxJobDisplayBytes = 1536;
inline constexpr std::size_t maxJobIdentityBytes = 2048;
inline constexpr std::size_t maxJobTypedResultBytes = 256 * 1024;
inline constexpr std::size_t maxTypedJobHistoryBytes = 512 * 1024;
enum class CellKind { Code, Narrative };
struct Dependency { std::string path, hash; };
// Historical metadata is inert. It never restores an interpreter workspace.
struct Provenance {
    std::string sourceHash, status, algebra;
    std::size_t execution = 0;
    double gamma = 1;
    std::vector<Dependency> dependencies;
};
struct MathNode {
    std::string kind = "value";
    std::string text;
    std::vector<MathNode> children;
    bool operator==(const MathNode&) const = default;
};

struct RecordedView {
    std::string title, text, source, latex;
};
struct RecordedEvent {
    bool mathematical = false;
    std::string text, source, latex, label;
    std::vector<RecordedView> views;
    std::string numericApproximation{}, numericApproximationLatex{};
    bool numericApproximationShown = false;
};
struct RecordedOutput {
    std::string contextHash;
    std::vector<RecordedEvent> events;
    std::string plotPng;
};
// Only final counters are persisted. Live scheduling state belongs to the job registry.
struct RecordedJobTelemetry {
    std::uint64_t operations = 0, workItemsTotal = 0, workItemsSucceeded = 0, peakRetainedBytes = 0;
    std::uint64_t workItemsFailed = 0, workItemsCancelled = 0, resultQueueHighWater = 0;
    std::uint64_t workersRequested = 0, workersGranted = 0, workersPeak = 0;
    std::uint64_t nativeOperations = 0;
    double compilationSeconds = 0;
    double taskWaitSeconds = 0, resultQueueWaitSeconds = 0;
    bool operator==(const RecordedJobTelemetry&) const = default;
};
// Saved results carry data only. Opening a worksheet does not restore a workspace.
struct RecordedJob {
    std::uint64_t id = 0;
    std::string worksheetId, session, document, cell, revision;
    std::string state, sourceIdentity, sourceHash, result, error;
    std::string worksheetInputHash;
    double elapsedSeconds = 0;
    std::size_t workers = 0;
    std::shared_ptr<const std::string> typedResult;
    std::optional<RecordedJobTelemetry> telemetry;
    bool operator==(const RecordedJob&) const;
};

struct Cell {
    std::string id, source;
    CellKind kind = CellKind::Code;
    Provenance history;
    std::optional<MathNode> math{};
    std::optional<RecordedOutput> recorded{};
    bool legacyMathNames = false;
};
struct ViewState {
    bool symbolsVisible = true;
    std::vector<std::string> expandedSymbols{"expressions"};
    std::string activeCell;
    int cursorOffset = 0;
    int verticalScroll = 0;
    bool operator==(const ViewState&) const = default;
};
struct Worksheet {
    std::string id;
    std::string language = "0.2";
    std::string algebra = "A_gamma_v1";
    double gamma = 1;
    std::vector<Cell> cells;
    std::size_t ignoredRecordings = 0;
    std::optional<ViewState> viewState{};
    std::vector<RecordedJob> backgroundJobs{};
    std::vector<runtime::UiPanelSnapshot> controls{};
};

// Number of inputs for a graphical scalar function template, or zero for other nodes.
std::size_t mathFunctionArity(std::string_view kind);

// The graphical tree is presentation data. Its generated source is checked by
// the same language frontend as a code group when the user runs the worksheet.
std::string mathSource(const MathNode& input, bool legacyNames = false);
bool hasUnicodeCodeNames(const MathNode& input);
std::string encodeMathInput(const MathNode& input);
MathNode decodeMathInput(std::string_view utf8);

// Bound completed job data separately from worksheet code and display history.
void trimTypedJobHistory(std::vector<RecordedJob>& jobs);

// Invalid/unsupported documents throw. No file I/O is performed here.
Worksheet decode(std::string_view utf8);
std::string encode(const Worksheet& document);
std::string encodeRecordedOutput(const RecordedOutput&);
std::string exportSource(const Worksheet& document);
std::string cellIdentity(std::string_view physicalPath, std::string_view cellId);
}
