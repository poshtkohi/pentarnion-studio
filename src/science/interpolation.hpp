#pragma once

#include <cstddef>
#include <functional>
#include <span>
#include <string_view>
#include <vector>

namespace penta::interpolation {

// Samples and results are point-major (consecutive real coordinates per
// value). Grid indices vary along the first axis fastest.
struct Options {
    std::string_view method = "linear";
    std::string_view boundary = "error";
    std::size_t maxWork = 100000000;
    std::function<void(std::size_t)> charge;
    double power = 2.0;
    double smoothing = 0.0;
    double shape = 1.0;
};

std::vector<double> interpolate1(
    std::span<const double> x, std::span<const double> samples,
    std::size_t components, std::span<const double> queries,
    const Options& options = {});

std::vector<double> interpolateGrid(
    const std::vector<std::vector<double>>& axes,
    std::span<const double> samples, std::size_t components,
    std::span<const double> queryRows, const Options& options = {});

std::vector<double> interpolateScattered(
    std::span<const double> points, std::size_t dimensions,
    std::span<const double> samples, std::size_t components,
    std::span<const double> queryRows, const Options& options = {});

} // namespace penta::interpolation

