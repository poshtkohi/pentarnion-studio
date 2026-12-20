#include "science/signal_transforms.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <iostream>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <vector>

using penta::signal::fft;
using penta::signal::waveletDecompose;
using penta::signal::waveletReconstruct;
using penta::signal::TransformOptions;

namespace {
int checks = 0;
void check(bool condition, const char* message) {
    ++checks;
    if (!condition) throw std::runtime_error(message);
}
void close(double actual, double expected, double tolerance = 1e-10) {
    check(std::abs(actual - expected) <= tolerance * std::max(1., std::abs(expected)),
          "Signal transform mismatch.");
}
template<class F>
void rejects(F&& call) {
    try { call(); }
    catch (const std::exception&) { ++checks; return; }
    throw std::runtime_error("A malformed signal transform was accepted.");
}

void Fourier() {
    const std::array<std::size_t, 2> shape{3, 5};
    constexpr std::size_t channels = 4;
    std::vector<double> real(15 * channels), imag(real.size());
    for (std::size_t k = 0; k < real.size(); ++k) {
        real[k] = std::sin(static_cast<double>(k + 1));
        imag[k] = std::cos(static_cast<double>(2 * k + 1));
    }
    const auto result = fft(real, imag, channels, shape);
    for (std::size_t ky = 0; ky < 5; ++ky) {
        for (std::size_t kx = 0; kx < 3; ++kx) {
            for (std::size_t c = 0; c < channels; ++c) {
                std::complex<double> expected{};
                for (std::size_t y = 0; y < 5; ++y) {
                    for (std::size_t x = 0; x < 3; ++x) {
                        const auto index = (x + 3 * y) * channels + c;
                        const double phase = -2 * std::numbers::pi
                            * (double(x * kx) / 3 + double(y * ky) / 5);
                        expected += std::complex<double>(real[index], imag[index])
                            * std::complex<double>(std::cos(phase), std::sin(phase));
                    }
                }
                const auto index = (kx + 3 * ky) * channels + c;
                close(result.real[index], expected.real());
                close(result.imag[index], expected.imag());
            }
        }
    }
    const auto roundtrip = fft(result.real, result.imag, channels, shape, true);
    for (std::size_t k = 0; k < real.size(); ++k) {
        close(roundtrip.real[k], real[k]);
        close(roundtrip.imag[k], imag[k]);
    }

    const std::array<std::size_t, 3> volume{2, 1, 7};
    std::vector<double> constant(14, 2);
    const auto dc = fft(constant, {}, 1, volume);
    close(dc.real[0], 28);
    for (std::size_t k = 1; k < 14; ++k) {
        close(dc.real[k], 0);
        close(dc.imag[k], 0);
    }

    const std::array<std::size_t, 1> prime{17};
    std::vector<double> impulse(17, 0);
    impulse[3] = 1;
    const auto frequency = fft(impulse, {}, 1, prime);
    for (std::size_t j = 0; j < impulse.size(); ++j) {
        const double phase = -2 * std::numbers::pi * 3 * static_cast<double>(j) / 17;
        close(frequency.real[j], std::cos(phase));
        close(frequency.imag[j], std::sin(phase));
    }
    const std::array<std::size_t, 1> one{1};
    const auto singleton = fft(std::array{3., 4.}, {}, 2, one);
    close(singleton.real[0], 3);
    close(singleton.real[1], 4);
    close(singleton.imag[0], 0);
    close(singleton.imag[1], 0);

    rejects([&] { fft(real, {}, 3, shape); });
    rejects([&] { fft(real, std::span(imag).first(1), channels, shape); });
    rejects([&] { fft(real, {}, 1, std::array<std::size_t, 2>{0, 3}); });
    rejects([&] { fft(real, {}, 1, std::array<std::size_t, 2>{262145, 3}); });
    auto nonfinite = real;
    nonfinite[0] = std::numeric_limits<double>::infinity();
    rejects([&] { fft(nonfinite, {}, channels, shape); });
    rejects([&] { fft(real, {}, channels, shape, false, TransformOptions{1, {}}); });
    rejects([&] { fft(real, {}, channels, shape, false,
                          TransformOptions{1000000, [](auto) { throw std::runtime_error("cancelled"); }}); });
}

void wavelets() {
    const std::vector<double> simple{1, 3, 2, 4};
    const auto haar = waveletDecompose(simple, 1, 1, "haar", "periodic");
    check(haar.lengths == std::vector<std::size_t>({2, 2, 4}), "Incorrect Haar packed lengths.");
    close(haar.coefficients[0], 4 / std::sqrt(2.));
    close(haar.coefficients[1], 6 / std::sqrt(2.));
    close(haar.coefficients[2], -2 / std::sqrt(2.));
    close(haar.coefficients[3], -2 / std::sqrt(2.));
    const auto constant = std::vector<double>(32, 2);
    for (const auto* wavelet : {"haar", "db2", "db4"}) {
        const auto c = waveletDecompose(constant, 1, 3, wavelet);
        for (std::size_t i = c.lengths[0]; i < c.coefficients.size(); ++i)
            close(c.coefficients[i], 0);
    }

    for (const auto* wavelet : {"haar", "db1", "db2", "db4"}) {
        for (const auto* boundary : {"periodic", "zero"}) {
            for (std::size_t sampleCount : {1u, 7u, 8u, 33u, 64u}) {
                constexpr std::size_t components = 5;
                std::vector<double> input(sampleCount * components);
                for (std::size_t i = 0; i < input.size(); ++i)
                    input[i] = 0.25 * std::sin(0.3 * static_cast<double>(i))
                        + static_cast<double>(i % 11) - 5.;
                auto c = waveletDecompose(input, components, 3, wavelet, boundary);
                check(c.lengths.size() == 5 && c.lengths.back() == sampleCount,
                      "Wavelet length metadata does not retain the input sample count.");
                const auto restored = waveletReconstruct(c.coefficients, components, c.lengths, wavelet, boundary);
                check(restored.size() == input.size(), "Wavelet reconstruction lost coordinate channels.");
                for (std::size_t k = 0; k < input.size(); ++k) close(restored[k], input[k]);
                if (sampleCount == 64 || std::string_view(boundary) == "zero") {
                    double originalEnergy = 0, coefficientEnergy = 0;
                    for (double v : input) originalEnergy += v * v;
                    for (double v : c.coefficients) coefficientEnergy += v * v;
                    close(coefficientEnergy, originalEnergy);
                }
                c.lengths[0] += 1;
                rejects([&] { waveletReconstruct(c.coefficients, components, c.lengths, wavelet, boundary); });
            }
        }
    }
    const auto zeros = waveletDecompose(simple, 1, 1, "db4", "zero");
    check(zeros.lengths == std::vector<std::size_t>({5, 5, 4}), "Zero extension coefficient count is incorrect.");
    rejects([&] { waveletDecompose(simple, 1, 1, "unknown"); });
    rejects([&] { waveletDecompose(simple, 1, 1, "db2", "unknown"); });
    rejects([&] { waveletDecompose(simple, 0, 1); });
    rejects([&] { waveletDecompose(simple, 1, 0); });
    rejects([&] { waveletDecompose(simple, 1, 33); });
    rejects([&] { waveletDecompose(simple, 1, 1, "haar", "periodic", TransformOptions{1, {}}); });
    rejects([&] { waveletReconstruct(std::span(haar.coefficients).first(2), 1, haar.lengths); });
    rejects([&] { waveletReconstruct(haar.coefficients, 1, haar.lengths, "haar", "periodic",
                                     TransformOptions{1, {}}); });
}
} // namespace

int main() {
    try {
        Fourier();
        wavelets();
        std::cout << "Signal transform checks passed: " << checks << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
