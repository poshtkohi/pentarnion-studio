#pragma once

#include <complex>
#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace penta::signal::filters {

// All multi-component values and filter states are stored point/tap-major.
struct Budget {
    std::size_t maxWork = 100000000;
    std::function<void(std::size_t)> charge;
};

struct Coefficients {
    std::vector<double> b;
    std::vector<double> a;
};

struct DesignOptions {
    double fs = 2;
    double ripple = 1;
    double attenuation = 40;
    std::string_view type = "low";
    std::string_view window = "hamming";
};

Coefficients fir(std::size_t order, std::span<const double> cutoff,
                 const DesignOptions& options = {}, const Budget& budget = {});
Coefficients iir(std::string_view family, std::size_t order, std::span<const double> cutoff,
                 const DesignOptions& options = {}, const Budget& budget = {});
Coefficients notch(double frequency, double quality, double fs = 2);
Coefficients peak(double frequency, double quality, double fs = 2);

struct FilterResult {
    std::vector<double> values;
    std::vector<double> state;
};

FilterResult filter(std::span<const double> b, std::span<const double> a,
                    std::span<const double> values, std::size_t components,
                    std::span<const double> initialState = {}, const Budget& budget = {});
std::vector<double> filtfilt(std::span<const double> b, std::span<const double> a,
                             std::span<const double> values, std::size_t components,
                             std::optional<std::size_t> padding = {}, const Budget& budget = {});
std::vector<std::complex<double>> frequencyResponse(std::span<const double> b,
                          std::span<const double> a, std::span<const double> frequencies,
                          double fs = 2, const Budget& budget = {});
std::vector<double> impulseResponse(std::span<const double> b, std::span<const double> a,
                                    std::size_t count, const Budget& budget = {});
std::vector<double> resample(std::span<const double> values, std::size_t components,
                             std::size_t up, std::size_t down, std::size_t halfWidth = 12,
                             const Budget& budget = {});

} // namespace penta::signal::filters
