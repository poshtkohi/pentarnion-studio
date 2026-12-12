#include "interactive_controls_animation_api.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace {
int snapSlider(double value, double minimum, double maximum, double step, double* output)
{
    if (!output || !std::isfinite(value) || !std::isfinite(minimum) ||
        !std::isfinite(maximum) || minimum >= maximum || !std::isfinite(step) || step <= 0)
        return 1;
    const long double v = std::clamp(value, minimum, maximum);
    const long double lo = minimum;
    const long double hi = maximum;
    const long double delta = step;
    const auto index = (v - lo) / delta;
    if (!std::isfinite(index)) {
        // The grid is finer than the representation can resolve at this scale.
        *output = static_cast<double>(v);
        return 0;
    }
    const auto whole = std::floor(index);
    const auto lower = std::min(hi, std::fma(whole, delta, lo));
    const auto upper = std::min(hi, std::fma(whole + 1, delta, lo));
    const auto lowDistance = v - lower;
    const auto highDistance = upper - v;
    const auto tieTolerance = std::min((upper - lower) / 16,
        std::numeric_limits<double>::epsilon() * std::max({std::abs(v), std::abs(lower), std::abs(upper)}));
    *output = static_cast<double>((highDistance <= lowDistance + tieTolerance) ? upper : lower);
    return 0;
}

int frameDuration(uint64_t count, double fps, double* seconds)
{
    if (!seconds || !std::isfinite(fps) || fps < 1 || fps > 60)
        return 1;
    *seconds = static_cast<double>(count) / fps;
    return 0;
}

const penta_interactive_controls_animation_api_v1 api{
    sizeof(penta_interactive_controls_animation_api_v1),
    PENTA_INTERACTIVE_CONTROLS_ANIMATION_ABI_V1,
    "interactive_controls_animation",
    &snapSlider,
    &frameDuration
};
}

const penta_interactive_controls_animation_api_v1*
penta_interactive_controls_animation_query_v1(uint32_t requestedAbi)
{
    return requestedAbi == PENTA_INTERACTIVE_CONTROLS_ANIMATION_ABI_V1 ? &api : nullptr;
}
