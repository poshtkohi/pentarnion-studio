} // namespace

namespace detail {

struct InteractiveHandler {
    std::shared_ptr<const language::FunctionDefinition> definition;
    // The evaluator owns the concrete environment type. Registered handlers
    // keep an immutable reference to the existing runtime capture.
    std::shared_ptr<const void> captures;
    language::SourceSpan registration;
};

struct InteractivePanel {
    UiPanelSnapshot spec;
    // Keep the checked record alive and use pointer identity to validate handles.
    std::shared_ptr<const void> handle;
    bool visible = false;
    std::optional<InteractiveHandler> defaultHandler;
    std::map<std::string, InteractiveHandler> handlers;
    std::set<std::string> retiredBindings;
    ExecutionOptions settings;
    std::size_t descriptionBytes = 0;
};

struct UiControlState {
    std::map<std::uint64_t, InteractivePanel> panels;
    std::set<int> figures;
    std::map<std::string, std::vector<std::string>> worksheetDeclarations;
    bool published = false;
};

} // namespace detail

namespace {

using detail::InteractiveHandler;
using detail::InteractivePanel;

static std::atomic_uint64_t nextInteractivePanel{1};

static std::optional<UiValue> uiScalar(const Value& value) {
    if (const auto* integer = std::get_if<I>(&value)) return UiValue(*integer);
    if (const auto* real = std::get_if<double>(&value)) return UiValue(*real);
    if (const auto* boolean = std::get_if<BooleanValue>(&value)) return UiValue(boolean->value);
    if (const auto* string = std::get_if<std::string>(&value)) return UiValue(*string);
    return std::nullopt;
}

static Value fromUiScalar(const UiValue& value) {
    return std::visit([](const auto& item) -> Value {
        using Kind = std::decay_t<decltype(item)>;
        if constexpr (std::is_same_v<Kind, bool>) return BooleanValue{item};
        else return item;
    }, value);
}

static bool sameUiControlShape(const UiControlSpec& active, const UiControlSpec& saved) {
    return active.key == saved.key && active.binding == saved.binding &&
        active.kind == saved.kind && active.runRole == saved.runRole &&
        ((!active.value && !saved.value) ||
         (active.value && saved.value && active.value->index() == saved.value->index()));
}

static bool acceptsUiValue(const UiControlSpec& control, const UiValue& value) {
    if (!control.value || value.index() != control.value->index()) return false;
    if (const auto* str = std::get_if<std::string>(&value); str && str->size() > 4096) return false;
    if (control.kind == UiControlKind::Slider) {
        if (value < control.min || value > control.max) return false;
        if (const auto* real = std::get_if<double>(&value); real && !std::isfinite(*real)) return false;
        const auto onGrid = uiSliderValue(control, uiSliderPosition(control, value));
        if (const auto* real = std::get_if<double>(&value)) {
            const double grid = std::get<double>(onGrid);
            const auto magnitude = std::max(std::abs(grid), std::abs(*real));
            const auto tolerance = std::min(8 * std::numeric_limits<double>::epsilon() * magnitude,
                                            std::get<double>(control.step) / 4);
            return std::abs(*real - grid) <= tolerance;
        }
        return onGrid == value;
    }
    if (control.kind == UiControlKind::Dropdown)
        return std::any_of(control.choices.begin(), control.choices.end(),
                           [&](const UiChoice& choice) { return choice.value == value; });
    return true;
}

static bool interactiveTopologyAction(FigureActionKind kind) {
    return kind == FigureActionKind::Select || kind == FigureActionKind::Close ||
           kind == FigureActionKind::CloseAll;
}

static void applyInteractiveTopology(detail::UiControlState& state, const FigureAction& action) {
    switch (action.kind) {
    case FigureActionKind::Select:
        if (action.figure > 0) state.figures.insert(action.figure);
        break;
    case FigureActionKind::Close:
        state.figures.erase(action.figure);
        std::erase_if(state.panels, [&](const auto& row) { return row.second.spec.figure == action.figure; });
        break;
    case FigureActionKind::CloseAll:
        state.figures.clear();
        state.panels.clear();
        break;
    default:
        break;
    }
}

static void publishInteractivePanels(ExecutionResult& result, detail::UiControlState& state,
                                     const Environment& variables) {
    if (state.panels.empty() && !state.published) return;
    state.published = true;
    result.uiPanels.emplace();
    for (auto& [id, panel] : state.panels) {
        (void)id;
        if (!panel.visible) continue;
        for (auto& control : panel.spec.controls) {
            if (control.binding.empty()) continue;
            const auto slot = variables.find(control.binding);
            const auto scalar = slot == variables.end() ? std::nullopt : uiScalar(slot->second);
            if (panel.retiredBindings.contains(control.binding) ||
                !scalar || !control.value || scalar->index() != control.value->index()) {
                control.error = "The binding is no longer a writable slot of the declared type.";
                continue;
            }
            if (!acceptsUiValue(control, *scalar)) {
                control.error = "The current workspace value is outside this control's domain.";
                continue;
            }
            control.error.clear();
            control.value = scalar;
        }
        result.uiPanels->push_back(panel.spec);
    }
}
