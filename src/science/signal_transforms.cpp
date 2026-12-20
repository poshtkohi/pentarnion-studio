#include "signal_transforms.hpp"
#include "fft_core.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>

namespace penta::signal {
namespace {

constexpr std::size_t maxPoints = 1000000;
constexpr std::size_t maxCoordinates = 8000000;
constexpr std::size_t maxFftLength = 262144;
constexpr std::size_t maxWaveletLevels = 32;

class Budget {
public:
    explicit Budget(const TransformOptions& options)
        : options_(options), remaining_(options.maxWork) {}

    void spend(std::size_t count) {
        if (count > remaining_) throw std::length_error("Signal transform work budget exceeded.");
        remaining_ -= count;
        if (options_.charge) options_.charge(count);
    }

private:
    const TransformOptions& options_;
    std::size_t remaining_;
};

void require(bool condition, const char* message) {
    if (!condition) throw std::invalid_argument(message);
}

std::size_t coordinateCount(std::size_t points, std::size_t components) {
    require(components > 0 && points > 0 && points <= maxCoordinates / components,
            "Signal coordinate count exceeds its bounded range.");
    return points * components;
}

double finite(long double value) {
    if (!std::isfinite(value) || std::abs(value) > std::numeric_limits<double>::max())
        throw std::overflow_error("Signal transform produced a nonfinite binary64 coordinate.");
    return static_cast<double>(value);
}

void validate(std::span<const double> values, Budget& budget) {
    constexpr std::size_t chunk = 4096;
    for (std::size_t first = 0; first < values.size();) {
        const auto size = std::min(chunk, values.size() - first);
        budget.spend(size);
        for (double value : values.subspan(first, size))
            require(std::isfinite(value), "Signal coordinates must be finite.");
        first += size;
    }
}

struct Wavelet {
    std::array<long double, 8> low{};
    std::array<long double, 8> high{};
    std::size_t size = 0;
};

Wavelet filterBank(std::string_view name) {
    Wavelet result;
    if (name == "haar" || name == "db1") {
        result.low[0] = result.low[1] = std::sqrt(0.5L);
        result.size = 2;
    } else if (name == "db2") {
        const long double denominator = 4 * std::sqrt(2.L);
        const long double root = std::sqrt(3.L);
        result.low = {(1 + root) / denominator, (3 + root) / denominator,
                      (3 - root) / denominator, (1 - root) / denominator};
        result.size = 4;
    } else if (name == "db4") {
        // Daubechies' order-four orthogonal scaling filter, in ascending
        // sample-index order.
        result.low = {0.2303778133088965L, 0.7148465705529154L, 0.6308807679298589L,
                      -0.027983769416859854L, -0.18703481171909309L,
                      0.030841381835560764L, 0.0328830116668852L,
                      -0.010597401785069032L};
        result.size = 8;
    } else {
        throw std::invalid_argument("Wavelet must be haar (db1), db2 or db4.");
    }
    for (std::size_t i = 0; i < result.size; ++i)
        result.high[i] = (i % 2 ? -1 : 1) * result.low[result.size - 1 - i];
    return result;
}

enum class Boundary { Periodic, Zero };

Boundary boundaryMode(std::string_view name) {
    if (name == "periodic") return Boundary::Periodic;
    if (name == "zero") return Boundary::Zero;
    throw std::invalid_argument("Wavelet boundary must be periodic or zero.");
}

std::size_t coefficientLength(std::size_t input, const Wavelet& filter, Boundary boundary) {
    return boundary == Boundary::Periodic ? (input + 1) / 2 : (input + filter.size - 1) / 2;
}

// Input length at each decomposition stage, plus the final approximation.
std::vector<std::size_t> levelLengths(std::size_t input, std::size_t levels,
                                      const Wavelet& filter, Boundary boundary) {
    require(input > 0 && input <= maxPoints, "Wavelet input requires 1..1000000 samples.");
    require(levels > 0 && levels <= maxWaveletLevels, "Wavelet levels must be in 1..32.");
    std::vector<std::size_t> lengths{input};
    for (std::size_t level = 0; level < levels; ++level)
        lengths.push_back(coefficientLength(lengths.back(), filter, boundary));
    return lengths;
}

std::vector<std::size_t> packingLengths(const std::vector<std::size_t>& lengths) {
    std::vector<std::size_t> packed{lengths.back()};
    packed.insert(packed.end(), lengths.rbegin(), lengths.rend());
    return packed;
}

std::size_t packedPoints(std::span<const std::size_t> lengths, std::size_t components) {
    std::size_t total = 0;
    for (std::size_t length : lengths.first(lengths.size() - 1)) {
        require(length <= maxCoordinates - total, "Wavelet coefficient count exceeds its bounded range.");
        total += length;
    }
    coordinateCount(total, components);
    return total;
}

// A sentinel equal to the sample count represents the zero-extended exterior.
// For an odd periodic input, the padded period's final index is deliberately
// preserved for synthesis. Analysis reads that index as a copy of sample zero.
std::size_t sampleIndex(std::size_t translation, std::size_t tap, std::size_t input,
                        const Wavelet& filter, Boundary boundary) {
    if (boundary == Boundary::Periodic) {
        const std::size_t period = input + input % 2;
        return (2 * translation + tap) % period;
    }
    const std::int64_t index = static_cast<std::int64_t>(2 * translation + tap)
                             - static_cast<std::int64_t>(filter.size - 2);
    return index < 0 || static_cast<std::size_t>(index) >= input
        ? input : static_cast<std::size_t>(index);
}

struct BandPair {
    std::vector<double> low;
    std::vector<double> high;
};

BandPair analyze(std::span<const double> samples, std::size_t sampleCount,
                 std::size_t components, const Wavelet& filter, Boundary boundary,
                 Budget& budget) {
    const auto count = coefficientLength(sampleCount, filter, boundary);
    const auto coordinates = coordinateCount(count, components);
    BandPair bands{std::vector<double>(coordinates), std::vector<double>(coordinates)};
    for (std::size_t k = 0; k < count; ++k) {
        budget.spend(2 * components * filter.size);
        for (std::size_t channel = 0; channel < components; ++channel) {
            long double low = 0, high = 0;
            for (std::size_t tap = 0; tap < filter.size; ++tap) {
                auto index = sampleIndex(k, tap, sampleCount, filter, boundary);
                if (index == sampleCount) {
                    if (boundary == Boundary::Zero) continue;
                    index = 0;
                }
                const double sample = samples[index * components + channel];
                low += filter.low[tap] * sample;
                high += filter.high[tap] * sample;
            }
            bands.low[k * components + channel] = finite(low);
            bands.high[k * components + channel] = finite(high);
        }
    }
    return bands;
}

std::vector<double> synthesize(std::span<const double> low, std::span<const double> high,
                               std::size_t sampleCount, std::size_t components,
                               const Wavelet& filter, Boundary boundary, Budget& budget) {
    const auto count = coefficientLength(sampleCount, filter, boundary);
    const auto reconstructionLength = sampleCount
        + (boundary == Boundary::Periodic ? sampleCount % 2 : 0);
    std::vector<long double> output(coordinateCount(reconstructionLength, components));
    for (std::size_t k = 0; k < count; ++k) {
        budget.spend(2 * components * filter.size);
        for (std::size_t tap = 0; tap < filter.size; ++tap) {
            const auto index = sampleIndex(k, tap, sampleCount, filter, boundary);
            if (boundary == Boundary::Zero && index == sampleCount) continue;
            for (std::size_t channel = 0; channel < components; ++channel) {
                const auto coefficient = k * components + channel;
                output[index * components + channel] += filter.low[tap] * low[coefficient]
                                                      + filter.high[tap] * high[coefficient];
            }
        }
    }
    const auto coordinates = coordinateCount(sampleCount, components);
    std::vector<double> result(coordinates);
    for (std::size_t i = 0; i < coordinates; ++i) result[i] = finite(output[i]);
    return result;
}

} // namespace

Spectrum fft(std::span<const double> real, std::span<const double> imag,
             std::size_t components, std::span<const std::size_t> shape,
             bool inverse, const TransformOptions& options) {
    require(shape.size() >= 1 && shape.size() <= 8, "FFT shape must have 1..8 axes.");
    std::size_t points = 1;
    for (const auto axis : shape) {
        require(axis > 0 && axis <= maxFftLength && points <= maxPoints / axis,
                "FFT permits at most 262144 points per axis and 1000000 points in total.");
        points *= axis;
    }
    const auto coordinates = coordinateCount(points, components);
    require(real.size() == coordinates && (imag.empty() || imag.size() == coordinates),
            "FFT coordinates and shape do not match.");
    Budget budget(options);
    validate(real, budget);
    validate(imag, budget);
    Spectrum result{{real.begin(), real.end()}, std::vector<double>(coordinates)};
    if (!imag.empty()) std::copy(imag.begin(), imag.end(), result.imag.begin());

    std::size_t stride = 1;
    for (const auto extent : shape) {
        if (extent == 1) continue;
        std::vector<std::complex<double>> line(extent);
        const auto block = stride * extent;
        for (std::size_t start = 0; start < points; start += block) {
            for (std::size_t offset = 0; offset < stride; ++offset) {
                for (std::size_t channel = 0; channel < components; ++channel) {
                    budget.spend(2 * extent);
                    for (std::size_t j = 0; j < extent; ++j) {
                        const auto coordinate = (start + offset + j * stride) * components + channel;
                        line[j] = {result.real[coordinate], result.imag[coordinate]};
                    }
                    fft_core::transform(line, inverse, budget);
                    for (std::size_t j = 0; j < extent; ++j) {
                        const auto coordinate = (start + offset + j * stride) * components + channel;
                        result.real[coordinate] = finite(line[j].real());
                        result.imag[coordinate] = finite(line[j].imag());
                    }
                }
            }
        }
        stride = block;
    }
    return result;
}

WaveletResult waveletDecompose(std::span<const double> data, std::size_t components,
                               std::size_t levels, std::string_view wavelet,
                               std::string_view boundary, const TransformOptions& options) {
    require(components > 0 && !data.empty() && data.size() <= maxCoordinates
            && data.size() % components == 0, "Wavelet coordinates and sample size do not match.");
    const auto filter = filterBank(wavelet);
    const auto mode = boundaryMode(boundary);
    const auto input = levelLengths(data.size() / components, levels, filter, mode);
    WaveletResult result;
    result.lengths = packingLengths(input);
    const auto count = coordinateCount(packedPoints(result.lengths, components), components);
    Budget budget(options);
    validate(data, budget);

    std::vector<double> approximation(data.begin(), data.end());
    std::vector<std::vector<double>> details;
    details.reserve(levels);
    for (std::size_t level = 0; level < levels; ++level) {
        auto bands = analyze(approximation, input[level], components, filter, mode, budget);
        approximation = std::move(bands.low);
        details.push_back(std::move(bands.high));
    }
    result.coefficients.reserve(count);
    result.coefficients.insert(result.coefficients.end(), approximation.begin(), approximation.end());
    for (auto it = details.rbegin(); it != details.rend(); ++it)
        result.coefficients.insert(result.coefficients.end(), it->begin(), it->end());
    return result;
}

std::vector<double> waveletReconstruct(std::span<const double> coefficients,
                                       std::size_t components,
                                       std::span<const std::size_t> lengths,
                                       std::string_view wavelet, std::string_view boundary,
                                       const TransformOptions& options) {
    require(lengths.size() >= 3 && lengths.size() <= maxWaveletLevels + 2,
            "Wavelet length metadata must contain approximation, details and original length.");
    require(components > 0, "Wavelet component count must be positive.");
    const auto filter = filterBank(wavelet);
    const auto mode = boundaryMode(boundary);
    const auto levels = lengths.size() - 2;
    const auto input = levelLengths(lengths.back(), levels, filter, mode);
    const auto expected = packingLengths(input);
    require(std::equal(lengths.begin(), lengths.end(), expected.begin(), expected.end()),
            "Wavelet coefficient length metadata is inconsistent with the filter bank.");
    const auto count = coordinateCount(packedPoints(lengths, components), components);
    require(coefficients.size() == count, "Wavelet stored coefficients do not match the length metadata.");
    Budget budget(options);
    validate(coefficients, budget);

    const auto initialCount = coordinateCount(lengths.front(), components);
    std::vector<double> approximation(coefficients.begin(), coefficients.begin() + initialCount);
    std::size_t offset = initialCount;
    for (std::size_t level = levels; level > 0; --level) {
        const auto detailCount = coordinateCount(input[level], components);
        approximation = synthesize(approximation, coefficients.subspan(offset, detailCount),
                                   input[level - 1], components, filter, mode, budget);
        offset += detailCount;
    }
    return approximation;
}

} // namespace penta::signal
