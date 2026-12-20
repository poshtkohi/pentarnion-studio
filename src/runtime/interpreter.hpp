#pragma once
#include "language/frontend.hpp"
#include "native_functions/build_plan.hpp"
#include "plot_style.hpp"
#include "graph_plot.hpp"
#include "interactive_controls.hpp"
#include <atomic>
#include <array>
#include <cstddef>
#include <memory>
#include <filesystem>
#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <span>
#include <stdexcept>
#include <vector>

namespace penta::plotting {struct FieldAnimationData;struct PlotTemplate;class NativeFigureScene;class MovieClip;struct MovieView;}
namespace penta::runtime {
namespace detail {
struct UiControlState;
// Internal timer bookkeeping. Compilation totals belong to the session and are
// never rolled back; restoring this state therefore excludes cancelled builds.
struct TimerState {
    using Clock = std::chrono::steady_clock;
    std::optional<Clock::time_point> start;
    double compilationAtStart = 0;
    void restart(Clock::time_point now,double compilationTotal) noexcept {
        start=now;compilationAtStart=compilationTotal;
    }
    void reset() noexcept {start.reset();compilationAtStart=0;}
    [[nodiscard]] double elapsed(Clock::time_point now,double compilationTotal) const {
        const double seconds=std::chrono::duration<double>(now-start.value()).count()-(compilationTotal-compilationAtStart);
        return seconds<0?0:seconds;
    }
};
}
enum class ExecutionStatus { Success, StaticError, RuntimeError, Cancelled };
inline constexpr std::size_t maximumConsoleInputBytes = 65536;
enum class FigureActionKind {
    SelectNew, Select, Plot, Clear, Close, CloseAll, Dock, Undock,
    TileStudio, TileDesktop, SetTitle, SetXLabel, SetYLabel, SetZLabel, SetCaption, Subplot,
    ConfigurePlot, ExportPlot, LinkAxes, SetAnimation, SelectAnimationFrame, SetAnimationPlaying, SavePlotTemplate, ApplyPlotTemplate, LinkCameras, SetCamera, ShowMovie, HideMovie
};
struct PlotVector {
    std::array<double, 5> coefficients{};
    std::string label;
    std::vector<double> originalCoefficients{};
    [[nodiscard]] std::span<const double> allCoefficients() const noexcept {
        if(!originalCoefficients.empty())return originalCoefficients;
        return coefficients;
    }
    [[nodiscard]] double coefficient(std::size_t index) const {
        const auto values=allCoefficients();
        if(index>=values.size())throw std::out_of_range("Plot coefficient index exceeds the original algebra dimension.");
        return values[index];
    }
};
struct PlotCurve { std::vector<std::array<double, 3>> points; std::string label; };
struct PlotMesh {
    std::vector<std::array<double,3>> points;
    std::vector<std::array<std::uint32_t,3>> triangles;
    std::vector<std::array<std::uint32_t,2>> segments;
    std::vector<double> scalars;
    std::string label;
    bool elementEdges=false; // Draw the edges of each visible triangle at face depth.
};
struct FigureAction {
    FigureActionKind kind = FigureActionKind::SelectNew;
    int figure = 0;
    int dimensions = 0;
    std::array<int, 3> axes{{1, 2, 3}};
    std::vector<PlotVector> vectors;
    std::string algebraId;
    double gamma = 1.0;
    int rows = 0;
    int columns = 0;
    std::optional<std::string> name;
    std::optional<bool> numberTitle;
    std::string text;
    bool latex = true;
    int subplotIndex = 1;
    std::vector<PlotCurve> curves;
    std::optional<PlotMesh> mesh;
    std::optional<PlotGraph> graph;
    std::optional<PlotStylePatch> plotStyle;
    std::optional<FigureExportOptions> exportOptions;
    std::vector<int> linkedPanels;
    unsigned linkedAxesMask=3;
    std::shared_ptr<const plotting::FieldAnimationData> animation;
    std::size_t animationFrame=0;
    double cameraAzimuth=-45, cameraElevation=35.264389682754654;
    std::shared_ptr<plotting::MovieClip> movie;
    bool animationPlaying=false;
    std::vector<std::string> basisLabels{};
    std::shared_ptr<const plotting::PlotTemplate> plotTemplate;
    language::SourceSpan sourceSpan{};
};
// Immutable incremental worksheet scene. Historical cells share preceding drawing payloads.
struct WorksheetFigureFrame {
    std::shared_ptr<const WorksheetFigureFrame> previous;
    std::vector<FigureAction> actions;
};
struct BackgroundJobProvenance { std::string session,document,cell,revision,worksheetInputHash{}; };
inline constexpr std::size_t maxArchivedJobResultBytes=256*1024;

struct BackgroundJobTelemetry {
    std::uint64_t operations=0,nativeOperations=0;
    double compilationSeconds=0;
    std::uint64_t tasksSubmitted=0,tasksQueued=0,tasksRunning=0,tasksWaiting=0;
    std::uint64_t tasksSucceeded=0,tasksFailed=0,tasksCancelled=0;
    std::uint64_t workItemsTotal=0,workItemsSucceeded=0;
    std::uint64_t workItemsFailed=0,workItemsCancelled=0,resultQueueDepth=0,resultQueueHighWater=0;
    std::uint64_t workersRequested=0,workersGranted=0,workersActive=0,workersPeak=0;
    double taskWaitSeconds=0,resultQueueWaitSeconds=0;
    std::uint64_t retainedBytes=0,peakRetainedBytes=0;
};

struct BackgroundJobSnapshot {
    std::uint64_t id=0;
    BackgroundJobProvenance origin;
    std::string state,sourceIdentity,sourceHash,result,error;
    double elapsedSeconds=0;
    std::size_t workers=0;
    BackgroundJobTelemetry telemetry;
    std::shared_ptr<const std::string> typedResult;
};
namespace detail {struct BackgroundJobAccess;}
class BackgroundJobs final {
public:
    BackgroundJobs();
    ~BackgroundJobs();
    BackgroundJobs(const BackgroundJobs&)=delete;
    BackgroundJobs& operator=(const BackgroundJobs&)=delete;
    std::vector<BackgroundJobSnapshot> snapshots() const;
    bool cancel(std::uint64_t id);
    void cancelAll();
private:
    friend struct detail::BackgroundJobAccess;
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// The physical script or worksheet owns its native library.
[[nodiscard]] std::optional<ode::ProjectLibraryOptions> documentNativeLibraryForSource(
    const std::filesystem::path& source);

struct ExecutionResult;
enum class ImmediateEffect { ClearConsole, CloseAllFigures };

struct ExecutionOptions {
    std::shared_ptr<BackgroundJobs> backgroundJobs;
    BackgroundJobProvenance backgroundOrigin;
    std::function<void(const std::vector<FigureAction>&)> figureProgress;
    // The boolean requests a pending clc before displaying the next live line.
    std::function<void(std::string_view,bool)> consoleProgress;
    // A foreground host queues this effect at the statement and returns true on acceptance.
    std::function<bool(ImmediateEffect,const ExecutionResult&)> immediateEffect;
    // A foreground host returns one line, or nullopt to cancel the execution.
    std::function<std::optional<std::string>(std::string_view prompt, bool text)> consoleInput;
    // Let the host display buffered output before it asks for a reply.
    std::function<void(const ExecutionResult&)> consoleInputProgress;
    // A foreground worksheet observer sees drawing data only. Final actions remain on the owner.
    std::function<void(const language::AnalysisResult&,std::span<const FigureAction>)> worksheetFigureProgress;
    std::shared_ptr<std::atomic_bool> cancellation;
    std::size_t maxOperations = 1000000;
    std::size_t maxParallelRows = 4096;
    std::size_t maxTasks = 4096; // Aggregate admissions in one foreground invocation.
    std::function<void(std::uint64_t, language::SourceSpan, const std::string&)> taskEvaluatorProbe;
    std::uint64_t maxNativeOperations = 1000000000; // Separately bounded PDE callback/assembly work.
    std::size_t maxOutputBytes = 1048576;
    std::size_t maxWorkspaceVariables = 50000;
    bool allowFigures = true;
    bool uiGuiHost = false;
    std::vector<UiPanelSnapshot> uiRestoredPanels; // Inert values from the worksheet owner.
    bool uiRestoringWorksheet = false; // Rebuild saved bindings without replaying external effects.
    std::string uiRestorePanelKey; // Stop setup at this panel's uishow in the owning group.
    detail::UiControlState* uiState = nullptr; // Session-owned, never read on the GUI thread.
    bool uiWorksheet = false;
    std::string uiSourceIdentity;
    bool worksheetNumericPreviews = false; // Collect bounded, inert decimal alternatives on the execution worker.
    std::shared_ptr<plotting::NativeFigureScene> movieScene;
    std::shared_ptr<const plotting::MovieView> movieView;
    std::shared_ptr<const void> movieOwner;
    bool nativeFigureExport = false; // Headless PNG rendering on the invoking numerical worker.
    std::size_t maxFigureActions = 256;
    std::size_t maxPlotVectors = 256;
    std::size_t maxPlotPoints = 1000000; // Aggregate curve points emitted by one request; arrows excluded.
    std::filesystem::path odeCacheDirectory;
    std::optional<ode::ProjectLibraryOptions> odeProjectLibrary;
    // Canonical diagnostic IDs can identify worksheet groups removed from the document.
    std::optional<std::vector<std::string>> nativeWorksheetCells;
    std::filesystem::path numericModuleDirectory; // Optional explicit backend module directory.
    std::filesystem::path dataDirectory; // Relative data IO paths resolve here; empty uses current directory.
    std::size_t maxCallDepth = 32;
    std::size_t maxOdeSolves = 64;
    std::size_t nativeCompileJobs=0; // 0 automatic (up to4), explicit maximum0..64; at most8 compiler jobs.
    std::size_t maxSolutionCoordinates = 8000000; // Unique retained state samples; series aliases share storage.
    std::size_t maxRetainedSolutionCoordinates=32000000; // Separate aggregate cap including auxiliary ODE buffers.
    std::size_t maxMlTensorBytes = 64u*1024u*1024u;
    std::size_t maxMlRetainedBytes = 256u*1024u*1024u;
    std::size_t maxMatrixElements = 1000000; // Per dense array; bounded before allocation.
    std::size_t maxMatrixCoordinates = 8000000; // Unique retained real/Pentarnion coordinates.
    // The GUI grants export to the current request, worksheet cell and imported sources.
    std::function<bool(const language::AnalysisResult&)> acceptWorksheetExports;
    std::function<std::vector<unsigned char>(int,int,int,const std::vector<unsigned char>&)> encodeWorksheetPlotPreview;
    // The desktop JPEG codec consumes CPU-projected RGB without a display surface.
    std::function<std::vector<unsigned char>(int,int,int,const std::vector<unsigned char>&)> encodeWorksheetJpeg;
    std::uint64_t maxNativePdeFlux2Operations = 100000000000; // Per planar conservative solve.
};
struct VariableSnapshot { std::string name, type, value; };
struct OutputView {
    std::string title, text, source, latex;
};
struct OutputEvent {
    enum class Kind { Text, Mathematics };
    Kind kind = Kind::Text;
    std::string text, source, latex, label;
    language::SourceSpan span{};
    std::vector<OutputView> views;
    std::string numericApproximation{}, numericApproximationLatex{};
    bool numericApproximationShown = false;
};
struct ExecutionResult {
    std::string sourceHash; // Invocation provenance; native structural keys remain independent of script edits.
    language::AnalysisResult analysis;
    std::vector<language::Diagnostic> runtimeDiagnostics;
    std::optional<std::vector<UiPanelSnapshot>> uiPanels;
    std::vector<std::string> output;
    std::vector<OutputEvent> outputEvents;
    std::vector<std::size_t> warningOutputLines; // Indices, never inferred from displayed text.
    std::vector<VariableSnapshot> variables;
    std::vector<FigureAction> figureActions;
    std::size_t figureActionsShown = 0; // Prefix already presented by the foreground host.
    std::shared_ptr<const WorksheetFigureFrame> worksheetFigureFrame;
    std::vector<unsigned char> worksheetPlotPreview;
    bool worksheetPlotPreviewUnavailable = false;
    bool clearConsole = false; // clc: discard preceding transcript/output before these lines.
    std::size_t consoleInputShown = 0; // Output already shown by consoleInputProgress.
    ExecutionStatus status = ExecutionStatus::StaticError;
    std::size_t operations = 0;
    native_functions::BuildReport nativeCompilation;
    [[nodiscard]] bool ok() const noexcept { return status == ExecutionStatus::Success; }
};
// Analysis completes before any source statement is evaluated. Every call owns
// a fresh environment. Native ODE execution builds/reuses kernels in the supplied
// cache directory; static analysis never compiles or integrates a model.
[[nodiscard]] ExecutionResult execute(std::string_view source,
    const language::AnalysisOptions& options = {}, const ExecutionOptions& execution = {});

// A session is owned by one worker, never shared concurrently. Run File begins
// a fresh file scope; subsequent console submissions inspect/use its workspace.
// Console commands may omit their final semicolon for automatic result echo.
class InterpreterSession final {
public:
    InterpreterSession();
    ~InterpreterSession();
    InterpreterSession(InterpreterSession&&) noexcept;
    InterpreterSession& operator=(InterpreterSession&&) noexcept;
    InterpreterSession(const InterpreterSession&) = delete;
    InterpreterSession& operator=(const InterpreterSession&) = delete;
    [[nodiscard]] ExecutionResult runFile(std::string_view source,
        const language::AnalysisOptions& options = {}, const ExecutionOptions& execution = {});
    [[nodiscard]] ExecutionResult submit(std::string_view command,
        const language::AnalysisOptions& options = {}, const ExecutionOptions& execution = {});
    [[nodiscard]] ExecutionResult runCell(std::string_view source,
        const language::AnalysisOptions& options = {}, const ExecutionOptions& execution = {});
    [[nodiscard]] ExecutionResult restoreArchivedJobResult(std::string_view workspace,std::string_view binding,
        const language::AnalysisOptions& options = {},const ExecutionOptions& execution = {});
    [[nodiscard]] ExecutionResult interactiveInput(const UiInput& input,
        const ExecutionOptions& execution = {});
    [[nodiscard]] std::uint64_t interactivePanelId(std::string_view document, std::string_view cell,
        std::string_view key, std::string_view inputHash) const noexcept;
    void reset();
    // Explicit experiment replay only. A loaded archive never calls this.
    // Accept the bounded numeric mt19937_64 snapshot before any submission.
    void restoreRandomState(std::string_view state);
private:
    void commitWorksheetFigures(ExecutionResult& result, const ExecutionOptions& execution);
    struct State;
    std::unique_ptr<State> state_;
};
}
