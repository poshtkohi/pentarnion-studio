#pragma once

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace penta::plotting {

inline std::vector<double> majorAxisTicks(long double low, long double high, int targetIntervals = 5) {
    if (!std::isfinite(low) || !std::isfinite(high) || !(low < high)) return {};

    const auto bounded = [](long double value) {
        constexpr long double max = std::numeric_limits<double>::max();
        return static_cast<double>(std::clamp(value, -max, max));
    };
    targetIntervals = std::clamp(targetIntervals, 2, 12);
    const long double rawStep = high / targetIntervals - low / targetIntervals;
    const long double decade = std::pow(10.0L, std::floor(std::log10(rawStep)));
    if (std::isfinite(decade) && decade > 0) {
        const long double normalized = rawStep / decade;
        const long double spacing = decade * (normalized <= 1 ? 1 : normalized <= 2 ? 2 :
            normalized <= 2.5L ? 2.5L : normalized <= 5 ? 5 : 10);
        if (std::isfinite(spacing) && spacing > 0) {
            const auto tolerance = 16 * std::numeric_limits<double>::epsilon();
            const long double first = std::ceil(low / spacing - tolerance);
            const long double last = std::floor(high / spacing + tolerance);
            std::vector<double> ticks;
            for (int index = 0; index <= 16 && first + index <= last; ++index) {
                const auto value = bounded(std::clamp((first + index) * spacing, low, high));
                if (ticks.empty() || value > ticks.back()) ticks.push_back(value == 0 ? 0.0 : value);
            }
            if (ticks.size() >= 2) return ticks;
        }
    }

    const double start = bounded(low), end = bounded(high);
    if (start == end) return {start};
    return {start, end};
}

inline int rearGridSide(double towardViewer) {
    return towardViewer < 0 ? 1 : -1;
}

}
