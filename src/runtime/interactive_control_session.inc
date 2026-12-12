std::uint64_t InterpreterSession::interactivePanelId(std::string_view document, std::string_view cell,
    std::string_view key, std::string_view inputHash) const noexcept {
    for (const auto& [id, panel] : state_->controls.panels)
        if (panel.visible && panel.spec.document == document && panel.spec.cell == cell &&
            panel.spec.key == key && panel.settings.backgroundOrigin.worksheetInputHash == inputHash)
            return id;
    return 0;
}

ExecutionResult InterpreterSession::interactiveInput(const UiInput& input, const ExecutionOptions& request) {
    ExecutionResult result;
    auto found = state_->controls.panels.find(input.panel);
    if (!state_->initialized || found == state_->controls.panels.end() || !found->second.visible) {
        result.status = ExecutionStatus::RuntimeError;
        result.runtimeDiagnostics.push_back({language::Severity::Error, "R2740",
            "The panel no longer has live bindings. Run its defining source.", {}});
        return result;
    }
    const auto& context = state_->context;
    result.analysis.program.algebraId = context.algebraId;
    result.analysis.program.gamma = context.gamma;
    result.analysis.program.gammaSource = context.gammaSource;
    result.analysis.program.languageVersion = context.languageVersion;
    auto settings = found->second.settings;
    settings.uiState = &state_->controls;
    settings.movieOwner=state_->movieOwner;
    settings.movieScene=state_->movieScene;
    settings.movieView=request.movieView;
    settings.cancellation = request.cancellation;
    if (request.backgroundJobs) settings.backgroundJobs = request.backgroundJobs;
    // Figure output is committed together with the completed callback. Publishing progress
    // from a callback would leak a partial figure if it failed or became stale.
    settings.figureProgress = {};
    settings.worksheetFigureProgress = {};
    settings.consoleProgress = request.consoleProgress;
    settings.immediateEffect = {};
    settings.acceptWorksheetExports = request.acceptWorksheetExports;
    if (request.encodeWorksheetPlotPreview) settings.encodeWorksheetPlotPreview = request.encodeWorksheetPlotPreview;
    if (request.encodeWorksheetJpeg) settings.encodeWorksheetJpeg = request.encodeWorksheetJpeg;
    // Worksheet callbacks follow the same staged rendering path as a checked cell.
    const bool worksheet = settings.uiWorksheet;
    if (worksheet) settings.nativeFigureExport = false;
    const auto before = state_->variables;
    const auto beforeControls = state_->controls;
    const auto beforeTimer = state_->timer;
    const auto beforeRandom = state_->random;
    const auto beforeParallel = state_->parallel;
    StagedBackgroundJobs stagedJobs;
    try {
        tasks::ExternalCancellation ownerCancellation(settings.cancellation);
        tasks::ExternalInterpreterCompute ownerCompute;
        Evaluator evaluator(result, settings, state_->variables, state_->timer,
            state_->compilationSeconds, state_->random, state_->parallel, state_->researchCapture,
            {}, &stagedJobs);
        evaluator.runInteractiveInput(input);
        result.status = ExecutionStatus::Success;
        if (worksheet) {
            settings.nativeFigureExport = true;
            commitWorksheetFigures(result, settings);
        }
        if(result.ok()){
            evaluator.wrapUpMovieScene();
            publishBackgroundJobs(stagedJobs,state_->ownedJobs,settings);
        }
    } catch (const Failure& error) {
        const bool cancelled = error.code == "R1006";
        result.status = cancelled ? ExecutionStatus::Cancelled : ExecutionStatus::RuntimeError;
        result.runtimeDiagnostics.push_back({language::Severity::Error, error.code, error.what(),
                                             error.span, error.frames});
    } catch (const std::exception& error) {
        result.status = ExecutionStatus::RuntimeError;
        result.runtimeDiagnostics.push_back({language::Severity::Error, "R2740", error.what(), {}});
    }
    if (!result.ok()) result.figureActions.clear();
    if (result.status == ExecutionStatus::Cancelled) {
        state_->variables = before;
        state_->controls = beforeControls;
        state_->timer = beforeTimer;
        state_->random = beforeRandom;
        state_->parallel = beforeParallel;
    }
    publishInteractivePanels(result, state_->controls, state_->variables);
    snapshotEnvironment(result, state_->variables);
    return result;
}
