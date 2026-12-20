#pragma once

#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace penta::fft_core {

// Shared radix-2/Bluestein engine. The caller validates the transform length
// and supplies the appropriate native operation budget.
template<class Work>
void radix(std::vector<std::complex<double>>& values, bool inverse, Work& work) {
    const auto count = values.size();
    for (std::size_t i = 1, j = 0; i < count; ++i) {
        auto bit = count >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(values[i], values[j]);
    }
    for (std::size_t length = 2; length <= count; length <<= 1) {
        work.spend(count);
        const double phase = (inverse ? 2 : -2) * std::acos(-1.) / length;
        const std::complex<double> root(std::cos(phase), std::sin(phase));
        for (std::size_t first = 0; first < count; first += length) {
            std::complex<double> factor = 1;
            for (std::size_t j = 0; j < length / 2; ++j) {
                const auto x = values[first + j];
                const auto y = values[first + j + length / 2] * factor;
                values[first + j] = x + y;
                values[first + j + length / 2] = x - y;
                factor *= root;
            }
        }
    }
    if (inverse)
        for (auto& value : values) value /= count;
}

template<class Work>
void transform(std::vector<std::complex<double>>& values, bool inverse, Work& work) {
    const auto count = values.size();
    if (count <= 1) return;
    if (inverse) {
        for (auto& value : values) value = std::conj(value);
        transform(values, false, work);
        for (auto& value : values) value = std::conj(value) / static_cast<double>(count);
        return;
    }
    if ((count & (count - 1)) == 0) {
        radix(values, false, work);
        return;
    }
    std::size_t padded = 1;
    while (padded < 2 * count - 1) padded <<= 1;
    std::vector<std::complex<double>> x(padded), y(padded);
    const auto pi = std::acos(-1.);
    for (std::size_t j = 0; j < count; ++j) {
        const double phase = pi * static_cast<double>((std::uint64_t(j) * j) % (2 * count)) / count;
        const std::complex<double> chirp(std::cos(phase), std::sin(phase));
        x[j] = values[j] * std::conj(chirp);
        y[j] = chirp;
        if (j) y[padded - j] = chirp;
    }
    radix(x, false, work);
    radix(y, false, work);
    work.spend(padded);
    for (std::size_t j = 0; j < padded; ++j) x[j] *= y[j];
    radix(x, true, work);
    for (std::size_t j = 0; j < count; ++j) {
        const double phase = pi * static_cast<double>((std::uint64_t(j) * j) % (2 * count)) / count;
        values[j] = x[j] * std::complex<double>(std::cos(phase), -std::sin(phase));
    }
}

} // namespace penta::fft_core
