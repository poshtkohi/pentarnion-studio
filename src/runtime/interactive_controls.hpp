#pragma once

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace penta::runtime {

using UiValue = std::variant<std::int64_t, double, bool, std::string>;

enum class UiControlKind { Slider, Checkbox, Dropdown, Button };
enum class UiUpdate { Drag, Release, Run, Change };
enum class UiInputKind { Change, Run, Button, Close };

struct UiChoice {
    std::string key, label;
    UiValue value;
};

struct UiControlSpec {
    std::string key, label, binding;
    UiValue min, max, step;
    std::optional<UiValue> value, staged;
    std::vector<UiChoice> choices;
    UiControlKind kind = UiControlKind::Slider;
    UiUpdate update = UiUpdate::Release;
    bool runRole = false;
    std::string error;
};

enum class UiPanelTheme { Studio, Paper, Graphite };

constexpr std::string_view uiPanelThemeName(UiPanelTheme theme) {
    switch (theme) {
    case UiPanelTheme::Paper: return "paper";
    case UiPanelTheme::Graphite: return "graphite";
    default: return "studio";
    }
}

constexpr std::optional<UiPanelTheme> parseUiPanelTheme(std::string_view name) {
    if (name == "studio") return UiPanelTheme::Studio;
    if (name == "paper") return UiPanelTheme::Paper;
    if (name == "graphite") return UiPanelTheme::Graphite;
    return std::nullopt;
}

constexpr bool isUiAccent(std::string_view color) {
    return color.size() == 7 && color.front() == '#' &&
        std::all_of(color.begin() + 1, color.end(), [](char c) {
            return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
        });
}

struct UiPanelAppearance {
    static constexpr std::size_t maxTitleBytes = 256;
    UiPanelTheme theme = UiPanelTheme::Studio;
    std::string accent, title;
    bool operator==(const UiPanelAppearance&) const = default;
};

struct UiPanelSnapshot {
    std::uint64_t id = 0;
    int figure = 0;
    std::string key;
    bool inlinePlacement = false, persist = false;
    std::string document, cell;
    std::vector<UiControlSpec> controls;
    std::string restoreDiagnostic;
    UiPanelAppearance appearance{};
};

struct UiInput {
    std::uint64_t panel = 0;
    std::map<std::string, UiValue> changes;
    std::string action;
    UiInputKind kind = UiInputKind::Change;
    // Values visible when a deliberate action was accepted. Button counters are
    // produced by the worker in FIFO order.
    std::map<std::string, UiValue> captured{};
};

namespace detail {

struct UiSliderGrid {
    std::size_t regularLast;
    bool endpoint;
};

// Qt uses a bounded integer position. Integer grids retain the complete signed 64-bit
// coordinate, including offsets that cannot be passed through a binary64 slider.
inline UiSliderGrid uiSliderGrid(const UiControlSpec& spec) {
    constexpr std::size_t maxPositions = 1'000'000;
    if (spec.min.index() != spec.max.index() || spec.min.index() != spec.step.index())
        throw std::invalid_argument("Slider bounds and step must have the binding's numeric type.");
    if (const auto* lower = std::get_if<std::int64_t>(&spec.min)) {
        const auto upper = std::get<std::int64_t>(spec.max);
        const auto step = std::get<std::int64_t>(spec.step);
        if (*lower >= upper || step <= 0)
            throw std::invalid_argument("Slider requires min < max and a positive step.");
        const auto distance = std::uint64_t(upper) - std::uint64_t(*lower);
        const auto integralStep = std::uint64_t(step);
        const auto count = distance / integralStep;
        const bool endpoint = distance % integralStep != 0;
        if (count >= maxPositions || (endpoint && count + 1 >= maxPositions))
            throw std::invalid_argument("A slider supports up to 1,000,000 selectable positions.");
        return {static_cast<std::size_t>(count), endpoint};
    }
    const auto* minValue = std::get_if<double>(&spec.min);
    if (!minValue)
        throw std::invalid_argument("Slider bounds and step must be real or integer.");
    const auto upper = std::get<double>(spec.max);
    const auto step = std::get<double>(spec.step);
    const auto lower = *minValue;
    if (!std::isfinite(lower) || !std::isfinite(upper) || !std::isfinite(step) ||
        lower >= upper || step <= 0)
        throw std::invalid_argument("Slider requires finite min < max and a positive finite step.");
    const auto span = (static_cast<long double>(upper) - lower) / step;
    if (!std::isfinite(span) || span >= maxPositions)
        throw std::invalid_argument("A slider supports up to 1,000,000 selectable positions.");
    const auto nearest = std::round(span);
    const auto error = std::abs(span - nearest);
    const auto tolerance = 8 * std::numeric_limits<double>::epsilon() *
        std::max(1.L, std::abs(span));
    const bool endpoint = nearest == 0 || error > tolerance;
    const auto last = static_cast<std::size_t>(endpoint ? std::floor(span) : nearest);
    if (endpoint && last + 1 >= maxPositions)
        throw std::invalid_argument("A slider supports up to 1,000,000 selectable positions.");
    if (last > 0 && (std::fma(1.0, step, lower) <= lower ||
        std::fma(static_cast<double>(last - 1), step, lower) >= upper))
        throw std::invalid_argument("Slider step is smaller than the representable spacing at a bound.");
    return {last, endpoint};
}

inline UiValue uiSliderGridValue(const UiControlSpec& spec, UiSliderGrid grid, std::size_t position) {
    if (position > grid.regularLast + grid.endpoint)
        throw std::invalid_argument("Slider position is outside its grid.");
    if (position == grid.regularLast + grid.endpoint) return spec.max;
    if (const auto* lower = std::get_if<std::int64_t>(&spec.min)) {
        const auto raw = std::uint64_t(*lower) + std::uint64_t(position) *
            std::uint64_t(std::get<std::int64_t>(spec.step));
        return std::bit_cast<std::int64_t>(raw);
    }
    return UiValue(std::fma(static_cast<double>(position), std::get<double>(spec.step),
                           std::get<double>(spec.min)));
}

} // namespace detail

// Return the largest valid zero-based slider position.
inline std::size_t uiSliderCount(const UiControlSpec& spec) {
    const auto grid = detail::uiSliderGrid(spec);
    return grid.regularLast + grid.endpoint;
}

inline UiValue uiSliderValue(const UiControlSpec& spec, std::size_t position) {
    return detail::uiSliderGridValue(spec, detail::uiSliderGrid(spec), position);
}

inline std::size_t uiSliderPosition(const UiControlSpec& spec, const UiValue& value) {
    if (value.index() != spec.min.index())
        throw std::invalid_argument("Slider value has the wrong numeric type.");
    if (const auto* real = std::get_if<double>(&value); real && !std::isfinite(*real))
        throw std::invalid_argument("Slider value must be finite.");
    const auto grid = detail::uiSliderGrid(spec);
    const auto end = grid.regularLast + grid.endpoint;
    if (value <= spec.min) return 0;
    if (value >= spec.max) return end;
    std::size_t lo = 0, hi = end;
    while (hi - lo > 1) {
        const auto mid = (lo + hi) / 2;
        if (value < detail::uiSliderGridValue(spec, grid, mid)) hi = mid;
        else lo = mid;
    }
    const auto left = detail::uiSliderGridValue(spec, grid, lo);
    const auto right = detail::uiSliderGridValue(spec, grid, hi);
    if (const auto* integer = std::get_if<std::int64_t>(&value)) {
        const auto target = std::uint64_t(*integer);
        const auto lowValue = std::uint64_t(std::get<std::int64_t>(left));
        const auto highValue = std::uint64_t(std::get<std::int64_t>(right));
        return target - lowValue < highValue - target ? lo : hi;
    }
    const auto target = static_cast<long double>(std::get<double>(value));
    const auto lowValue = std::get<double>(left);
    const auto highValue = std::get<double>(right);
    return target - lowValue < highValue - target ? lo : hi;
}

} // namespace penta::runtime
