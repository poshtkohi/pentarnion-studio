#include "science/signal_filters.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>

using namespace penta::signal::filters;

namespace {

void check(bool okay, const std::string& description) {
    if (!okay) throw std::runtime_error(description);
}

void close(double actual, double expected, double tolerance, const std::string& description) {
    check(std::abs(actual - expected) <= tolerance, description + ": got " +
          std::to_string(actual) + ", expected " + std::to_string(expected));
}

template<class F> void rejects(F f, const std::string& description) {
    try {
        f();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("Expected diagnostic: " + description);
}

double magnitude(const Coefficients& c, double f, double fs = 2) {
    return std::abs(frequencyResponse(c.b, c.a, std::array{f}, fs).front());
}

void designs() {
    DesignOptions o;
    const std::array cutoff{0.25};
    auto butter = iir("butter", 1, cutoff, o);
    const double pole = (1 - std::tan(std::numbers::pi / 8)) /
                        (1 + std::tan(std::numbers::pi / 8));
    close(butter.a[0], 1, 1e-13, "First-order Butterworth denominator normalization");
    close(butter.a[1], -pole, 1e-13, "First-order bilinear Butterworth pole");
    close(butter.b[0], (1 - pole) / 2, 1e-13, "First-order Butterworth numerator");
    close(magnitude(butter, 0.25), 1 / std::sqrt(2.), 1e-12, "Butterworth cutoff gain");
    for (const auto family : {"butter", "cheby1", "cheby2", "ellip"}) {
        o.type = "low";
        auto low = iir(family, 5, cutoff, o);
        close(magnitude(low, 0), 1, 1e-9, std::string(family) + " DC gain");
        check(magnitude(low, 0.9) < 0.02, std::string(family) + " stopband attenuation");
        o.type = "high";
        auto high = iir(family, 5, cutoff, o);
        close(magnitude(high, 1), 1, 1e-9, std::string(family) + " Nyquist gain");
        check(magnitude(high, 0.01) < 0.02, std::string(family) + " low stopband");
        o.type = "bandpass";
        const std::array edges{0.2, 0.5};
        auto pass = iir(family, 3, edges, o);
        const double center = 2 * std::atan(std::sqrt(std::tan(std::numbers::pi * 0.2 / 2) *
                                     std::tan(std::numbers::pi * 0.5 / 2))) / std::numbers::pi;
        close(magnitude(pass, center), 1, 1e-9, std::string(family) + " bandpass center");
        check(magnitude(pass, 0.01) < 0.03 && magnitude(pass, 0.9) < 0.03,
              std::string(family) + " bandpass stop regions");
        o.type = "bandstop";
        auto stop = iir(family, 3, edges, o);
        close(magnitude(stop, 0), 1, 1e-9, std::string(family) + " bandstop DC");
        check(magnitude(stop, center) < 1e-7, std::string(family) + " bandstop center");
    }
    o.type = "low";
    auto cheby1 = iir("cheby1", 4, cutoff, o);
    auto cheby2 = iir("cheby2", 4, cutoff, o);
    const double minPassGain = std::pow(10., -o.ripple / 20);
    const double maxStopGain = std::pow(10., -o.attenuation / 20);
    close(magnitude(cheby1, 0), minPassGain, 1e-9, "Even Chebyshev I DC ripple");
    close(magnitude(cheby1, cutoff[0]), minPassGain, 1e-9, "Chebyshev I passband edge");
    close(magnitude(cheby2, cutoff[0]), maxStopGain, 1e-9, "Chebyshev II stopband edge");
    // Compare complete digital responses to independent analog low-pass
    // magnitude formulae under the bilinear frequency substitution.
    auto butter4 = iir("butter", 4, cutoff, o);
    const auto chebyshev = [](double x) { return 8*x*x*x*x - 8*x*x + 1; };
    const double eps2 = std::pow(10., o.ripple / 10) - 1;
    const double attenuation2 = std::pow(10., o.attenuation / 10) - 1;
    for (int j = 1; j <= 60; ++j) {
        const double f = 0.9 * j / 60.;
        const double ratio = std::tan(std::numbers::pi * f / 2) /
                             std::tan(std::numbers::pi * cutoff[0] / 2);
        close(magnitude(butter4, f), 1 / std::sqrt(1 + std::pow(ratio, 8)),
              2e-10, "Butterworth analytic bilinear frequency response");
        close(magnitude(cheby1, f), 1 / std::sqrt(1 + eps2 * std::pow(chebyshev(ratio), 2)),
              2e-10, "Chebyshev I analytic bilinear frequency response");
        const double inverseChebyshev = chebyshev(1 / ratio);
        close(magnitude(cheby2, f), std::abs(inverseChebyshev) /
              std::sqrt(attenuation2 + inverseChebyshev * inverseChebyshev),
              2e-10, "Chebyshev II analytic bilinear frequency response");
    }
    auto elliptic = iir("ellip", 4, cutoff, o);
    close(magnitude(elliptic, 0), minPassGain, 1e-8, "Even elliptic DC ripple");
    close(magnitude(elliptic, cutoff[0]), minPassGain, 1e-7, "Elliptic passband edge");
    double maximumEllipticStop = 0;
    for (int j = 0; j <= 100; ++j) {
        const double p = cutoff[0] * j / 100.;
        const double h = magnitude(elliptic, p);
        check(h >= minPassGain - 1e-8 && h <= 1 + 1e-8, "Elliptic passband ripple envelope");
        maximumEllipticStop = std::max(maximumEllipticStop, magnitude(elliptic, 0.6 + 0.4*j/100.));
    }
    check(maximumEllipticStop <= maxStopGain + 1e-8, "Elliptic stopband envelope");
    rejects([&] { iir("unknown", 2, cutoff, o); }, "Unknown IIR family");
    rejects([&] { iir("butter", 0, cutoff, o); }, "Zero prototype order");
    rejects([&] { iir("butter", 4, std::array{1.0}, o); }, "Nyquist cutoff");
    o.ripple = 50;
    o.attenuation = 40;
    rejects([&] { iir("ellip", 4, cutoff, o); }, "Inconsistent elliptic ripple and attenuation");
    o.ripple = 1;
    o.type = "bandpass";
    auto taps = fir(64, std::array{0.25, 0.5}, o);
    close(magnitude(taps, 0.375), 1, 1e-12, "FIR passband normalization");
    check(magnitude(taps, 0.04) < 0.005 && magnitude(taps, 0.9) < 0.005,
          "FIR bandpass stop regions");
    o.type = "low";
    taps = fir(63, cutoff, o);
    close(magnitude(taps, 0), 1, 1e-12, "FIR DC gain");
    check(magnitude(taps, 0.7) < 0.003, "FIR stopband rejection");
    for (std::size_t j = 0; j < taps.b.size(); ++j)
        close(taps.b[j], taps.b[taps.b.size()-j-1], 1e-15, "Symmetric linear phase FIR coefficients");
    o.type = "high";
    rejects([&] { fir(63, cutoff, o); }, "Odd highpass FIR order");
    taps = fir(64, cutoff, o);
    close(magnitude(taps, 1), 1, 1e-12, "Highpass FIR Nyquist");
    check(magnitude(taps, 0) < 0.005, "Highpass FIR DC rejection");

    auto n = notch(10, 25, 100);
    auto p = peak(10, 25, 100);
    close(magnitude(n, 10, 100), 0, 1e-12, "Notch center zero");
    close(magnitude(n, 0, 100), 1, 1e-12, "Notch DC gain");
    close(magnitude(p, 10, 100), 1, 1e-12, "Peak center gain");
    close(magnitude(p, 0, 100), 0, 1e-12, "Peak DC zero");
}

void applications() {
    const std::array b{0.5, 0.5};
    const std::array a{1.0};
    const std::array twoChannel{1.,10., 2.,20., 3.,30., 4.,40.};
    auto full = filter(b, a, twoChannel, 2);
    std::vector<double> expected{0.5,5, 1.5,15, 2.5,25, 3.5,35};
    check(full.values == expected, "Componentwise FIR output");
    check(full.state == std::vector<double>({2,20}), "Tap-major state");
    auto first = filter(b, a, std::span(twoChannel).first(4), 2);
    auto second = filter(b, a, std::span(twoChannel).subspan(4), 2, first.state);
    first.values.insert(first.values.end(), second.values.begin(), second.values.end());
    check(first.values == full.values && second.state == full.state, "Streaming block equivalence");
    auto impulse = impulseResponse(b, a, 5);
    check(impulse == std::vector<double>({0.5, 0.5, 0, 0, 0}), "Impulse response");
    auto h = frequencyResponse(b, a, std::array{0.,0.5,1.});
    close(h[1].real(), 0.5, 1e-12, "Complex response real part");
    close(h[1].imag(), -0.5, 1e-12, "Complex response imaginary part");

    std::vector<double> constant;
    for (int j = 0; j < 20; ++j) { constant.push_back(2); constant.push_back(-3); }
    auto d = iir("butter", 3, std::array{0.15});
    auto y = filtfilt(d.b, d.a, constant, 2);
    for (std::size_t j = 0; j < constant.size(); ++j)
        close(y[j], constant[j], 2e-11, "Zero-phase steady constant");
    rejects([&] { filter(b, a, twoChannel, 3); }, "Unmatched components");
    rejects([&] { filter(b, a, twoChannel, 2, std::array{1.}); }, "Incorrect state extent");
    rejects([&] { filtfilt(d.b, d.a, twoChannel, 2); }, "Insufficient zero-phase samples");
    rejects([&] { frequencyResponse(a, std::array{1.,-1.}, std::array{0.}); }, "Pole on response grid");

    Budget tiny;
    tiny.maxWork = 1;
    rejects([&] { filter(b, a, twoChannel, 2, {}, tiny); }, "Computation budget");
    Budget canceled;
    canceled.charge = [](std::size_t) { throw std::runtime_error("Canceled"); };
    rejects([&] { resample(twoChannel, 2, 3, 2, 12, canceled); }, "Cancellation callback");
}

void sampling() {
    const std::vector<double> values{1., 2., 3., 4., 5.};
    check(resample(values, 1, 3, 3) == values, "Identity sample ratio");
    auto up = resample(values, 1, 3, 2);
    check(up.size() == 8, "Rational output count rounds up");
    close(up[0], values[0], 1e-12, "Aligned original sample");

    std::vector<double> points;
    for (int i = 0; i < 500; ++i) {
        points.push_back(std::sin(2 * std::numbers::pi * 0.07 * i));
        points.push_back(std::sin(2 * std::numbers::pi * 0.4 * i));
    }
    auto down = resample(points, 2, 1, 2, 20);
    check(down.size() == 500, "Downsampling coefficient count");
    double lowError = 0, highAmplitude = 0;
    for (int j = 30; j < 220; ++j) {
        lowError = std::max(lowError, std::abs(down[2*j] - points[4*j]));
        highAmplitude = std::max(highAmplitude, std::abs(down[2*j+1]));
    }
    check(lowError < 2e-4, "Passband signal accuracy after decimation");
    check(highAmplitude < 2e-4, "Decimation suppresses aliases in stopband");
    std::vector<double> constants;
    for (int j = 0; j < 10; ++j) { constants.push_back(2); constants.push_back(-4); }
    auto resampled = resample(constants, 2, 7, 3);
    for (std::size_t j = 0; j < resampled.size(); j += 2) {
        close(resampled[j], 2, 1e-12, "Constant first component after rational resample");
        close(resampled[j+1], -4, 1e-12, "Constant second component after rational resample");
    }
    rejects([&] { resample(values, 1, 0, 2); }, "Zero resampling factor");
    rejects([&] { resample(values, 1, 1, 2, 1); }, "Invalid kernel half-width");
}

} // namespace

int main() {
    try {
        designs();
        applications();
        sampling();
        std::cout << "Signal filter, response and resampling tests passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
