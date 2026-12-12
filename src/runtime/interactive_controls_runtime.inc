    static std::string uiText(const Value* value, std::string fallback, SourceSpan span) {
        if (!value) return fallback;
        const auto* text = std::get_if<std::string>(value);
        if (!text || text->size() > 4096) fail("R2740", "A control label or key requires bounded text.", span);
        return *text;
    }

    static const Value* uiOption(const RecordData* options, const std::string& key) {
        if (!options) return nullptr;
        const auto found = options->fields.find(key);
        return found == options->fields.end() ? nullptr : &found->second;
    }

    static std::string uiTextOption(const RecordData* options, const std::string& key,
                                    std::string fallback, SourceSpan span) {
        return uiText(uiOption(options, key), std::move(fallback), span);
    }

    static const RecordData& uiOptions(const Value& value, std::initializer_list<std::string_view> allowed,
                                       SourceSpan span) {
        const auto* record = std::get_if<RecordValue>(&value);
        if (!record || !*record) fail("R2740", "Control settings require a typed options record.", span);
        for (const auto& [key, item] : (*record)->fields) {
            (void)item;
            if (std::find(allowed.begin(), allowed.end(), key) == allowed.end())
                fail("R2740", "Unknown control option: " + key, span);
        }
        return **record;
    }

    static bool uiFlag(const RecordData& options, const std::string& key, bool fallback, SourceSpan span) {
        const auto* value = uiOption(&options, key);
        if (!value) return fallback;
        if (const auto* logical = std::get_if<BooleanValue>(value)) return logical->value;
        if (const auto* integer = std::get_if<I>(value); integer && (*integer == 0 || *integer == 1))
            return *integer == 1;
        fail("R2740", key + " must be a boolean.", span);
    }

    static std::string uiKey(const Value& value, SourceSpan span) {
        auto key = uiText(&value, {}, span);
        auto cursor = key.size() <= 128 ? language::identifierStartBytes(key, 0) : 0;
        while (cursor > 0 && cursor < key.size()) {
            const auto width = language::identifierContinueBytes(key, cursor);
            if (width == 0) break;
            cursor += width;
        }
        if (cursor == 0 || cursor != key.size())
            fail("R2740", "A control or panel key must be one nonempty Studio identifier.", span);
        return key;
    }

    UiControlSpec& uiControl(InteractivePanel& panel, const std::string& key, SourceSpan span) {
        const auto found = std::find_if(panel.spec.controls.begin(), panel.spec.controls.end(),
            [&](const UiControlSpec& c) { return c.key == key; });
        if (found == panel.spec.controls.end()) fail("R2740", "Unknown control key: " + key, span);
        return *found;
    }

    InteractivePanel& uiPanel(const Value& handle, SourceSpan span) {
        const auto* record = std::get_if<RecordValue>(&handle);
        if (record) for (auto& [id, panel] : options_.uiState->panels) {
            (void)id;
            if (panel.handle.get() == record->get()) return panel;
        }
        fail("R2740", "The panel handle is stale or belongs to a different session.", span);
    }

    void uiReadBinding(UiControlSpec& control, const Expr& name, SourceSpan span) {
        if (name.kind != ExprKind::Reference || callDepth_)
            fail("R2740", "Use a bare writable workspace variable for the control binding.", name.span);
        const auto found = variables_.find(name.text);
        if (found == variables_.end() || valueType(found->second) != name.type)
            fail("R2740", "The declared control binding no longer exists: " + name.text, span);
        control.binding = name.text;
        control.value = uiScalar(found->second);
        if (!control.value) fail("R2740", "Unsupported control binding type.", span);
    }

    static UiValue uiBoundNumber(const RecordData& settings, const std::string& key, const UiValue& prototype,
                                 SourceSpan span) {
        const auto* number = uiOption(&settings, key);
        if (!number) fail("R2740", "Slider settings require " + key + ".", span);
        if (std::holds_alternative<I>(prototype)) {
            if (const auto* integer = std::get_if<I>(number)) return *integer;
        } else {
            if (const auto* real = std::get_if<double>(number)) return *real;
            if (const auto* integer = std::get_if<I>(number)) return static_cast<double>(*integer);
        }
        fail("R2740", "Slider settings disagree with the numeric binding type.", span);
    }

    void uiRegisterControl(InteractivePanel& panel, const Expr& expression, const std::vector<Value>& args) {
        const auto span = expression.span;
        if (panel.visible) fail("R2740", "Declare the panel's controls before uishow.", span);
        if (panel.spec.controls.size() >= 64) fail("R2740", "A panel supports up to 64 controls.", span);
        UiControlSpec control;
        control.key = uiKey(args.at(1), span);
        const auto& name = expression.text;
        const bool isButton = name == "uibutton";
        const bool isSlider = name == "uislider";
        const bool isDropdown = name == "uidropdown";
        if (!isButton || args.size() == 4) uiReadBinding(control, *expression.children[2], span);
        const auto& settings = isButton ? uiOptions(args.back(), {"label", "role"}, span)
            : isSlider ? uiOptions(args.back(), {"label", "min", "max", "step", "update"}, span)
            : isDropdown ? uiOptions(args.back(), {"label", "labels", "update"}, span)
            : uiOptions(args.back(), {"label", "update"}, span);
        control.label = uiTextOption(&settings, "label", control.key, span);
        if (isButton) {
            control.kind = UiControlKind::Button;
            const auto role = uiTextOption(&settings, "role", "action", span);
            if (role != "run" && role != "action") fail("R2740", "Button role must be run or action.", span);
            control.runRole = role == "run";
        } else {
            control.kind = isSlider ? UiControlKind::Slider
                : isDropdown ? UiControlKind::Dropdown : UiControlKind::Checkbox;
            const auto mode = uiTextOption(&settings, "update", isSlider ? "release" : "change", span);
            if (mode == "run") control.update = UiUpdate::Run;
            else if (isSlider && mode == "drag") control.update = UiUpdate::Drag;
            else if (isSlider && mode == "release") control.update = UiUpdate::Release;
            else if (!isSlider && mode == "change") control.update = UiUpdate::Change;
            else fail("R2740", "This control does not support the requested update mode.", span);
        }
        if (isSlider) {
            control.min = uiBoundNumber(settings, "min", *control.value, span);
            control.max = uiBoundNumber(settings, "max", *control.value, span);
            control.step = uiBoundNumber(settings, "step", *control.value, span);
            (void)uiSliderCount(control);
        } else if (isDropdown) {
            const auto& choices = *std::get<RecordValue>(args.at(3));
            if (choices.fields.empty() || choices.fields.size() > 128)
                fail("R2740", "A dropdown supports 1 to 128 choices.", span);
            const auto* labels = uiOption(&settings, "labels");
            const auto* labelRecord = labels ? std::get_if<RecordValue>(labels) : nullptr;
            if (labels && !labelRecord) fail("R2740", "Dropdown labels require a typed record.", span);
            if (labelRecord) for (const auto& [key, val] : (*labelRecord)->fields) {
                (void)val;
                if (!choices.fields.contains(key)) fail("R2740", "No such dropdown choice for label: " + key, span);
            }
            std::set<UiValue> payloads;
            for (const auto& [key, value] : choices.fields) {
                auto payload = uiScalar(value);
                if (!payload || payload->index() != control.value->index() ||
                    (std::holds_alternative<std::string>(*payload) && std::get<std::string>(*payload).size() > 4096) ||
                    !payloads.insert(*payload).second)
                    fail("R2740", "Dropdown payloads must be distinct bounded values of the binding type.", span);
                control.choices.push_back({key, uiTextOption(labelRecord ? labelRecord->get() : nullptr, key, key, span),
                                           std::move(*payload)});
            }
        }
        if (std::any_of(panel.spec.controls.begin(), panel.spec.controls.end(), [&](const UiControlSpec& existing) {
            return existing.key == control.key || (control.runRole && existing.runRole) ||
                   (!control.binding.empty() && existing.binding == control.binding);
        })) fail("R2740", "Panel control keys and bindings must be unique, with at most one Run button.", span);
        std::size_t bytes = sizeof(UiControlSpec) + control.key.size() + control.label.size() + control.binding.size();
        for (const auto& choice : control.choices) {
            bytes += sizeof(UiChoice) + choice.key.size() + choice.label.size();
            if (const auto* text = std::get_if<std::string>(&choice.value)) bytes += text->size();
        }
        constexpr std::size_t maximumPanelDescriptionBytes = 128 * 1024;
        if (bytes > maximumPanelDescriptionBytes - panel.descriptionBytes)
            fail("R2740", "Panel descriptions and choices exceed their 128 KiB budget.", span);
        panel.descriptionBytes += bytes;
        panel.spec.controls.push_back(std::move(control));
    }

    static std::size_t uiTypeIndex(Type type) {
        switch (type) {
        case Type::Integer: return 0;
        case Type::Real: return 1;
        case Type::Boolean: return 2;
        case Type::String: return 3;
        default: return std::variant_npos;
        }
    }

    void uiValidateHandler(InteractivePanel& panel, const InteractiveHandler& handler) {
        for (const auto& formal : handler.definition->parameters) {
            const auto& control = uiControl(panel, formal.name, handler.registration);
            if (!control.value || uiTypeIndex(formal.type) != control.value->index())
                fail("R2740", "Handler formal " + formal.name + " disagrees with its control's declared type.",
                     handler.registration);
        }
    }

    void uiShow(InteractivePanel& panel, SourceSpan span) {
        if (panel.visible) return;
        if (!options_.uiState->figures.contains(panel.spec.figure))
            fail("R2740", "Select the target figure before showing its panel.", span);
        for (auto& control : panel.spec.controls) {
            if (control.binding.empty()) continue;
            const auto found = variables_.find(control.binding);
            const auto current = found == variables_.end() ? std::nullopt : uiScalar(found->second);
            if (!current || !acceptsUiValue(control, *current))
                fail("R2740", "Initial binding value is outside the domain of control " + control.key + ".", span);
            control.value = *current;
        }
        if (panel.defaultHandler) uiValidateHandler(panel, *panel.defaultHandler);
        for (const auto& [key, handler] : panel.handlers) {
            (void)uiControl(panel, key, handler.registration);
            uiValidateHandler(panel, handler);
        }
        if (panel.spec.persist && !panel.spec.cell.empty()) {
            const auto saved = std::find_if(options_.uiRestoredPanels.begin(), options_.uiRestoredPanels.end(),
                [&](const UiPanelSnapshot& entry) { return entry.key == panel.spec.key; });
            if (saved != options_.uiRestoredPanels.end()) for (auto& control : panel.spec.controls) {
                if (!control.value) continue;
                const auto previous = std::find_if(saved->controls.begin(), saved->controls.end(),
                    [&](const UiControlSpec& old) { return old.key == control.key; });
                if (previous == saved->controls.end()) continue;
                if (!sameUiControlShape(control, *previous) || !previous->value ||
                    !acceptsUiValue(control, *previous->value)) {
                    panel.spec.restoreDiagnostic = "An incompatible saved control used its declared default.";
                    continue;
                }
                variables_.at(control.binding) = fromUiScalar(*previous->value);
                control.value = previous->value;
                if (previous->staged) {
                    if (control.update == UiUpdate::Run && acceptsUiValue(control, *previous->staged))
                        control.staged = previous->staged;
                    else panel.spec.restoreDiagnostic = "An incompatible pending control value was discarded.";
                }
            }
        }
        panel.visible = true;
    }

    void uiEvent(const UiInput& input, SourceSpan span) {
        auto& panels = options_.uiState->panels;
        const auto found = panels.find(input.panel);
        if (found == panels.end() || !found->second.visible)
            fail("R2740", "The panel no longer has live bindings. Run its defining source.", span);
        if (input.kind == UiInputKind::Close) {
            panels.erase(found);
            return;
        }
        auto& panel = found->second;
        // Resolve values and all handlers before changing any workspace slot.
        std::map<std::string, UiValue> committed;
        for (const auto& control : panel.spec.controls) {
            if (!control.value) continue;
            const auto slot = variables_.find(control.binding);
            const auto value = slot == variables_.end() ? std::nullopt : uiScalar(slot->second);
            if (panel.retiredBindings.contains(control.binding) ||
                !value || value->index() != control.value->index())
                fail("R2740", "The binding for " + control.key + " is no longer writable.", span);
            committed.emplace(control.key, *value);
        }
        auto next = committed;
        for (const auto& [key, value] : input.changes) {
            const auto& control = uiControl(panel, key, span);
            if (control.kind == UiControlKind::Button || input.kind == UiInputKind::Button ||
                (input.kind == UiInputKind::Change && control.update == UiUpdate::Run) ||
                !acceptsUiValue(control, value))
                fail("R2740", "Invalid control value or event for " + key + ".", span);
            next.at(key) = value;
        }
        std::string buttonKey = input.action;
        if (input.kind == UiInputKind::Run) {
            const auto run = std::find_if(panel.spec.controls.begin(), panel.spec.controls.end(),
                [](const UiControlSpec& control) { return control.runRole; });
            if (buttonKey.empty() && run != panel.spec.controls.end()) buttonKey = run->key;
            for (const auto& control : panel.spec.controls)
                if (control.staged && !input.changes.contains(control.key))
                    next.at(control.key) = *control.staged;
        }
        if (!buttonKey.empty()) {
            const auto& button = uiControl(panel, buttonKey, span);
            if (button.kind != UiControlKind::Button || button.runRole != (input.kind == UiInputKind::Run) ||
                input.kind == UiInputKind::Change)
                fail("R2740", "The event does not match the button's declared role.", span);
            if (button.value)
                next.at(buttonKey) = integerAdd(std::get<I>(next.at(buttonKey)), 1, span);
        } else if (input.kind == UiInputKind::Button) fail("R2740", "Specify the action button key.", span);
        if (input.kind == UiInputKind::Change && !input.captured.empty())
            fail("R2740", "A live change does not take an action snapshot.", span);
        auto callbackValues = next;
        for (const auto& [key, value] : input.captured) {
            const auto& control = uiControl(panel, key, span);
            if (control.kind == UiControlKind::Button || !acceptsUiValue(control, value))
                fail("R2740", "Invalid accepted action value for " + key + ".", span);
            if (!input.changes.contains(key)) callbackValues.at(key) = value;
        }
        std::vector<const InteractiveHandler*> invoke;
        const auto queue = [&](const std::string& key) {
            const auto handler = panel.handlers.find(key);
            const auto* callback = handler == panel.handlers.end()
                ? (panel.defaultHandler ? &*panel.defaultHandler : nullptr) : &handler->second;
            if (callback && std::find(invoke.begin(), invoke.end(), callback) == invoke.end())
                invoke.push_back(callback);
        };
        if (input.kind != UiInputKind::Change) queue(buttonKey);
        else for (const auto& [key, value] : input.changes) if (value != committed.at(key)) queue(key);
        std::vector<std::vector<Value>> arguments;
        for (const auto* callback : invoke) {
            auto& row = arguments.emplace_back();
            for (const auto& formal : callback->definition->parameters) {
                const auto& control = uiControl(panel, formal.name, span);
                const auto& value = callbackValues.at(formal.name);
                if (!acceptsUiValue(control, value))
                    fail("R2740", "The current value for " + formal.name + " is outside its control domain.", span);
                row.push_back(fromUiScalar(value));
            }
        }
        for (auto& control : panel.spec.controls) {
            if (!control.value) continue;
            const auto& value = next.at(control.key);
            if (value != committed.at(control.key)) variables_.at(control.binding) = fromUiScalar(value);
            if (input.kind == UiInputKind::Run) control.staged.reset();
        }
        for (std::size_t index = 0; index < invoke.size(); ++index) {
            const auto& handler = *invoke[index];
            const FunctionValue function{handler.definition,
                std::static_pointer_cast<const CapturedEnvironment>(handler.captures), {}};
            (void)callFunction(function, arguments[index], span.length ? span : handler.registration);
        }
    }

    std::optional<Value> interactiveControlsCall(const Expr& expression, const std::vector<Value>& args) {
        const auto& name = expression.text;
        const auto span = expression.span;
        if (name == "uicapabilities") {
            const bool available = penta::interactiveToolboxAvailable(options_.numericModuleDirectory);
            const bool gui = available && options_.uiGuiHost;
            return makeRecord({{"available", BooleanValue{available}}, {"player", BooleanValue{gui}},
                {"inline_controls", BooleanValue{gui}}, {"trajectory_movies", BooleanValue{available}},
                {"avi", BooleanValue{available}},
                {"png", BooleanValue{available}}, {"mp4", BooleanValue{available && plotting::movieMp4Available()}}}, span);
        }
        if (name != "uipanel" && name != "uislider" && name != "uicheckbox" &&
            name != "uidropdown" && name != "uibutton" && name != "uion" &&
            name != "uishow" && name != "uirun" && name != "uiclose") return {};
        if (!options_.uiState || callDepth_ || taskNesting_)
            fail("R2740", "Run interactive panel commands from the owning script or worksheet group.", span);
        try {
            penta::requireInteractiveToolbox(options_.numericModuleDirectory);
            processInteractiveFigureActions();
            if (name == "uipanel") {
                const auto& settings = uiOptions(args.at(2), {"placement", "persist", "title", "theme", "accent"}, span);
                UiPanelAppearance appearance;
                const auto theme = parseUiPanelTheme(uiTextOption(&settings, "theme", "studio", span));
                if (!theme) fail("R2740", "Panel theme must be studio, paper or graphite.", span);
                appearance.theme = *theme;
                appearance.title = uiTextOption(&settings, "title", {}, span);
                if (appearance.title.size() > UiPanelAppearance::maxTitleBytes)
                    fail("R2740", "Panel title must be at most 256 UTF-8 bytes.", span);
                if (const auto* accent = uiOption(&settings, "accent")) {
                    appearance.accent = uiText(accent, {}, span);
                    if (!isUiAccent(appearance.accent))
                        fail("R2740", "Panel accent must be a colour of the form #RRGGBB.", span);
                }
                const auto placement = uiTextOption(&settings, "placement", "auto", span);
                if (placement != "auto" && placement != "figure" && placement != "inline")
                    fail("R2740", "Panel placement must be auto, figure or inline.", span);
                const bool sheet = options_.uiWorksheet;
                if (placement == "inline" && !sheet) fail("R2740", "Inline placement requires a worksheet group.", span);
                const auto figure = std::get<I>(args.at(1));
                if (figure <= 0 || figure > 64)
                    fail("R2740", "Interactive panel requires an existing figure numbered from 1 to 64.", span);
                const auto key = uiKey(args.at(0), span);
                auto& panels = options_.uiState->panels;
                const auto document = options_.backgroundOrigin.document.empty() ?
                    options_.uiSourceIdentity : options_.backgroundOrigin.document;
                const auto cell = options_.backgroundOrigin.cell.empty() && sheet ? options_.uiSourceIdentity
                    : options_.backgroundOrigin.cell;
                std::erase_if(panels, [&](const auto& row) {
                    const auto& existing = row.second.spec;
                    return existing.key == key && existing.document == document && existing.cell == cell;
                });
                if (panels.size() >= 64) fail("R2740", "A session supports up to 64 interactive panels.", span);
                const auto id = nextInteractivePanel.fetch_add(1, std::memory_order_relaxed);
                InteractivePanel panel;
                panel.spec = {id, static_cast<int>(figure), key, placement == "inline" ||
                    (placement == "auto" && sheet), uiFlag(settings, "persist", true, span),
                    document, cell, {}, {}, std::move(appearance)};
                panel.settings = options_;
                panel.settings.uiState = nullptr;
                panel.settings.uiRestoredPanels.clear();
                panel.settings.uiRestoringWorksheet = false;
                panel.settings.uiRestorePanelKey.clear();
                panel.settings.cancellation.reset();
                panel.settings.figureProgress = {};
                panel.settings.consoleProgress = {};
                panel.settings.immediateEffect = {};
                panel.settings.consoleInput = {};
                panel.settings.consoleInputProgress = {};
                panel.settings.worksheetFigureProgress = {};
                panel.settings.acceptWorksheetExports = {};
                auto handle = std::get<RecordValue>(makeRecord({{"key", key}}, span));
                panel.handle = handle;
                panels.emplace(id, std::move(panel));
                return Value(std::move(handle));
            }
            auto& panel = uiPanel(args.at(0), span);
            if (name == "uishow") {
                uiShow(panel, span);
                if (options_.uiRestoringWorksheet && !options_.uiRestorePanelKey.empty() &&
                    options_.uiRestorePanelKey == panel.spec.key) throw RestoredPanelReady{};
            }
            else if (name == "uirun") uiEvent({panel.spec.id, {}, {}, UiInputKind::Run}, span);
            else if (name == "uiclose") options_.uiState->panels.erase(panel.spec.id);
            else if (name == "uion") {
                if (panel.visible) fail("R2740", "Register handlers before uishow.", span);
                const auto function = std::get<FunctionValue>(args.back());
                if (!function.definition || !function.builtin.empty() || function.definition->result != Type::Void)
                    fail("R2740", "Use a checked named Studio function with a void result.", span);
                InteractiveHandler handler{function.definition, function.captures, expression.children.back()->span};
                if (args.size() == 2) panel.defaultHandler = std::move(handler);
                else panel.handlers.insert_or_assign(uiKey(args.at(1), span), std::move(handler));
            } else uiRegisterControl(panel, expression, args);
            return Value(I(0));
        } catch (const Failure&) { throw; }
          catch (const std::exception& error) { fail("R2740", error.what(), span); }
    }

    void processInteractiveFigureActions() {
        if (!options_.uiState) return;
        for (; uiFigureIndex_ < result_.figureActions.size(); ++uiFigureIndex_) {
            const auto& action = result_.figureActions[uiFigureIndex_];
            if (interactiveTopologyAction(action.kind))
                applyInteractiveTopology(*options_.uiState, action);
        }
    }

    void invalidateInteractiveBindings(const std::vector<std::string>& names) {
        if (!options_.uiState) return;
        if (names.empty()) {
            options_.uiState->panels.clear();
            options_.uiState->worksheetDeclarations.clear();
            return;
        }
        for (auto& [id, panel] : options_.uiState->panels) {
            (void)id;
            for (const auto& name : names)
                if (std::any_of(panel.spec.controls.begin(), panel.spec.controls.end(),
                                [&](const auto& control) { return control.binding == name; }))
                    panel.retiredBindings.insert(name);
        }
    }
