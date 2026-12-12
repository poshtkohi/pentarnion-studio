constexpr std::size_t maxControlMetadata = 128 * 1024;
constexpr std::size_t maxPersistedPanels = 24;
constexpr std::size_t maxPersistedControls = 64;

std::string controlText(const Json& value, std::size_t maximum=4096) {
    auto result = value.get<std::string>();
    if (result.size() > maximum) throw std::runtime_error("Saved control text is too large.");
    return result;
}

Json writeControlValue(const runtime::UiValue& value) {
    return std::visit([](const auto& item) -> Json {
        using T=std::decay_t<decltype(item)>;
        if constexpr (std::is_same_v<T,std::int64_t>) return Json::array({"integer", std::to_string(item)});
        else if constexpr (std::is_same_v<T,double>) return Json::array({"real", item});
        else if constexpr (std::is_same_v<T,bool>) return Json::array({"boolean", item});
        else return Json::array({"string", item});
    }, value);
}

runtime::UiValue readControlValue(const Json& value) {
    if (!value.is_array() || value.size()!=2)
        throw std::runtime_error("Invalid saved control scalar.");
    const auto type=controlText(value[0],8);
    if (type=="integer") {
        const auto text=controlText(value[1],22);
        std::int64_t number=0;
        const auto [end,ec]=std::from_chars(text.data(),text.data()+text.size(),number);
        if (ec==std::errc() && end==text.data()+text.size()) return number;
    } else if (type=="real" && value[1].is_number()) {
        const double number=value[1].get<double>();
        if (std::isfinite(number)) return number;
    } else if (type=="boolean" && value[1].is_boolean()) return value[1].get<bool>();
    else if (type=="string") return controlText(value[1]);
    throw std::runtime_error("Invalid saved control scalar type or value.");
}

Json writeControlPanel(const runtime::UiPanelSnapshot& panel) {
    auto controls=Json::array();
    for (const auto& item:panel.controls) {
        Json control{{"key",item.key},{"label",item.label},{"binding",item.binding},
            {"kind",static_cast<int>(item.kind)},{"update",static_cast<int>(item.update)},
            {"run",item.runRole}};
        if (item.kind==runtime::UiControlKind::Slider) {
            control["min"]=writeControlValue(item.min);
            control["max"]=writeControlValue(item.max);
            control["step"]=writeControlValue(item.step);
        }
        if (item.value) control["value"]=writeControlValue(*item.value);
        if (item.staged) control["draft"]=writeControlValue(*item.staged);
        if (!item.choices.empty()) {
            auto choices=Json::array();
            for (const auto& choice : item.choices)
                choices.push_back({{"key",choice.key},{"label",choice.label},{"value",writeControlValue(choice.value)}});
            control["choices"]=std::move(choices);
        }
        controls.push_back(std::move(control));
    }
    Json result{{"key",panel.key},{"cell",panel.cell},{"figure",panel.figure},
        {"inline",panel.inlinePlacement},{"controls",std::move(controls)}};
    const auto& appearance = panel.appearance;
    if (appearance.theme != runtime::UiPanelTheme::Studio)
        result["theme"] = runtime::uiPanelThemeName(appearance.theme);
    if (!appearance.accent.empty()) result["accent"] = appearance.accent;
    if (!appearance.title.empty()) result["title"] = appearance.title;
    return result;
}

runtime::UiPanelSnapshot readControlPanel(const Json& src) {
    using namespace runtime;
    UiPanelSnapshot panel{};
    panel.persist=true;
    panel.key=controlText(src.at("key"),128);
    panel.cell=controlText(src.at("cell"),64);
    panel.figure=src.at("figure").get<int>();
    panel.inlinePlacement=src.at("inline").get<bool>();
    // Appearance metadata is optional, including in older version-one worksheets.
    // An invalid style falls back independently of the saved control values.
    if (const auto value = src.find("theme"); value != src.end() && value->is_string()) {
        if (const auto parsed = parseUiPanelTheme(value->get_ref<const std::string&>()))
            panel.appearance.theme = *parsed;
    }
    if (const auto value = src.find("accent"); value != src.end() && value->is_string() &&
        isUiAccent(value->get_ref<const std::string&>()))
        panel.appearance.accent = value->get<std::string>();
    if (const auto value = src.find("title"); value != src.end() && value->is_string() &&
        value->get_ref<const std::string&>().size() <= UiPanelAppearance::maxTitleBytes)
        panel.appearance.title = value->get<std::string>();
    const auto& controls=src.at("controls");
    if (panel.key.empty() || !safeId(panel.cell) || panel.figure < 1 ||
        !controls.is_array() || controls.size()>maxPersistedControls)
        throw std::runtime_error("Invalid saved control panel.");
    std::set<std::string> keys;
    for (const auto& control:controls) {
        UiControlSpec item{};
        item.key=controlText(control.at("key"),128);
        item.label=controlText(control.at("label"));
        item.binding=controlText(control.at("binding"));
        if (item.key.empty() || !keys.insert(item.key).second)
            throw std::runtime_error("Invalid saved control key.");
        const auto kind=control.at("kind").get<int>();
        if (kind!=static_cast<int>(UiControlKind::Slider) &&
            kind!=static_cast<int>(UiControlKind::Checkbox) &&
            kind!=static_cast<int>(UiControlKind::Dropdown) &&
            kind!=static_cast<int>(UiControlKind::Button))
            throw std::runtime_error("Invalid saved control kind.");
        item.kind=static_cast<UiControlKind>(kind);
        const auto update=control.at("update").get<int>();
        if (update!=static_cast<int>(UiUpdate::Drag) && update!=static_cast<int>(UiUpdate::Release) &&
            update!=static_cast<int>(UiUpdate::Run) && update!=static_cast<int>(UiUpdate::Change))
            throw std::runtime_error("Invalid saved control update mode.");
        item.update=static_cast<UiUpdate>(update);
        item.runRole=control.at("run").get<bool>();
        if (const auto value=control.find("value");value!=control.end()) item.value=readControlValue(*value);
        if (const auto draft=control.find("draft");draft!=control.end()) item.staged=readControlValue(*draft);
        if (item.kind==UiControlKind::Slider) {
            item.min=readControlValue(control.at("min"));
            item.max=readControlValue(control.at("max"));
            item.step=readControlValue(control.at("step"));
            if (uiSliderCount(item)>static_cast<std::size_t>(std::numeric_limits<int>::max()))
                throw std::runtime_error("Saved slider grid exceeds the desktop range.");
        }
        if (const auto choices=control.find("choices");choices!=control.end()) {
            if (!choices->is_array() || choices->empty() || choices->size()>256)
                throw std::runtime_error("Invalid saved dropdown choices.");
            for (const auto& choice : *choices)
                item.choices.push_back({controlText(choice.at("key")),controlText(choice.at("label")),
                    readControlValue(choice.at("value"))});
        }
        panel.controls.push_back(std::move(item));
    }
    return panel;
}

void readControlMetadata(const Json& root, Worksheet& doc) {
    const auto stored=root.find("interactive_controls");
    if (stored==root.end()) return;
    try {
        if (!stored->is_object() || stored->at("version")!=1 || stored->dump().size()>maxControlMetadata) return;
        const auto& entries=stored->at("panels");
        if (!entries.is_array() || entries.size()>maxPersistedPanels) return;
        std::set<std::pair<std::string,std::string>> ids;
        for (const auto& entry : entries) {
            try {
                auto panel=readControlPanel(entry);
                if (std::ranges::none_of(doc.cells,[&](const auto& cell){return cell.id==panel.cell;})) continue;
                if (ids.emplace(panel.cell,panel.key).second) doc.controls.push_back(std::move(panel));
            } catch (const std::exception&) {
                // Saved presentation data cannot prevent opening the authored worksheet.
            }
        }
    } catch (const std::exception&) {
        // The optional object can be omitted or malformed in an older worksheet.
    }
}
