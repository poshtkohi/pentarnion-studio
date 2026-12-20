#pragma once

#include <cstddef>
#include <functional>
#include <span>
#include <string_view>
#include <vector>

namespace penta::signal {

struct TransformOptions {
    std::size_t maxWork = 100000000;
    // Called on charged work, allowing the runtime to enforce its shared
    // numerical budget and cancellation policy.
    std::function<void(std::size_t)> charge;
};

struct Spectrum {
    std::vector<double> real;
    std::vector<double> imag;
};

// All axes transformed, first axis fastest. Samples and split-complex results
// are point-major, with consecutive coordinates of each algebra element. An
// empty imaginary span denotes purely real input. Forward has no scaling;
// inverse divides by the total number of transform points.
Spectrum fft(std::span<const double> real, std::span<const double> imag,
             std::size_t components, std::span<const std::size_t> shape,
             bool inverse = false, const TransformOptions& options = {});

struct WaveletResult {
    // Blocks [A_L, D_L, ..., D_1]. Within each block the input coordinate
    // channels remain consecutive. Lengths are in elements, not coordinates.
    std::vector<double> coefficients;
    std::vector<std::size_t> lengths; // [len(A_L), len(D_L), ..., len(D_1), originalLength]
};

// Orthogonal Haar (db1), db2 and db4 filter banks. Periodic uses circular
// convolution and extends an odd length by its first sample. Zero uses the
// complete set of dyadic translates that overlap the finite input.
WaveletResult waveletDecompose(
    std::span<const double> data, std::size_t components, std::size_t levels,
    std::string_view wavelet = "haar", std::string_view boundary = "periodic",
    const TransformOptions& options = {});

std::vector<double> waveletReconstruct(
    std::span<const double> coefficients, std::size_t components,
    std::span<const std::size_t> lengths, std::string_view wavelet = "haar",
    std::string_view boundary = "periodic", const TransformOptions& options = {});

} // namespace penta::signal
