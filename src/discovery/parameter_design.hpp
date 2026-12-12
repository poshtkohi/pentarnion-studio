#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <numeric>
#include <random>
#include <span>
#include <stdexcept>
#include <vector>

namespace penta::discovery {

// One permutation of the equal-width strata per nonconstant dimension.
// The seed is local to this design. The explicit permutation and jitter
// draws avoid implementation-dependent standard-library distributions.
inline std::vector<double> latinHypercubeRows(
    std::span<const double> lower, std::span<const double> upper, std::size_t samples,
    std::uint64_t seed, std::size_t maxElements,
    const std::function<void(std::size_t)>& account = {}) {
    constexpr std::size_t maxSamples = 100000;
    if (samples == 0 || samples > maxSamples || lower.empty() || lower.size() != upper.size())
        throw std::invalid_argument("Parameter design needs matching nonempty bounds and 1..100000 rows.");
    if (lower.size() > maxElements / samples)
        throw std::invalid_argument("Joint parameter design exceeds the configured matrix element budget.");
    for (std::size_t col = 0; col < lower.size(); ++col) {
        if (!std::isfinite(lower[col]) || !std::isfinite(upper[col]) || lower[col] > upper[col])
            throw std::invalid_argument("Joint parameter bounds must be finite and ordered.");
    }

    const auto columns = lower.size();
    if (account) account(columns);
    std::vector<double> rows(samples * columns);
    std::vector<std::size_t> strata(samples);
    std::mt19937_64 random(seed);
    const auto bounded = [&random](std::uint64_t size) {
        const auto threshold = (std::uint64_t{0} - size) % size;
        auto draw = random();
        while (draw < threshold) draw = random();
        return static_cast<std::size_t>(draw % size);
    };
    const auto scale = static_cast<double>(samples);
    for (std::size_t col = 0; col < columns; ++col) {
        const auto lo = lower[col];
        const auto hi = upper[col];
        if (lo == hi) {
            if (account) account(samples);
            for (std::size_t row = 0; row < samples; ++row) rows[row * columns + col] = lo;
            continue;
        }

        if (account) account(2 * samples);
        std::iota(strata.begin(), strata.end(), std::size_t{0});
        for (std::size_t count = strata.size(); count > 1; --count)
            std::swap(strata[count - 1], strata[bounded(count)]);

        for (std::size_t row = 0; row < samples; ++row) {
            const auto stratum = static_cast<double>(strata[row]);
            const auto left = std::lerp(lo, hi, stratum / scale);
            const auto right = std::lerp(lo, hi, (stratum + 1) / scale);
            const auto insideLeft = std::nextafter(left, right);
            const auto insideRight = std::nextafter(right, left);
            if (left == right || insideLeft > insideRight)
                throw std::invalid_argument("A parameter stratum is too narrow for an interior binary64 sample.");
            const double jitter = (static_cast<double>(random() >> 12) + 0.5) * 0x1.0p-52;
            const auto candidate = std::lerp(lo, hi, (stratum + jitter) / scale);
            rows[row * columns + col] = std::clamp(candidate, insideLeft, insideRight);
        }
    }
    return rows;
}

}
