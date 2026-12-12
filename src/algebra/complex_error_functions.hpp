#pragma once

#include <algorithm>
#include <cmath>
#include <complex>
#include <iterator>
#include <limits>
#include <numbers>
#include <stdexcept>

namespace penta::algebra::scalar_math::detail {

namespace complex_error {
using Wide = std::complex<long double>;
constexpr auto inverseSqrtPi = std::numbers::inv_sqrtpi_v<long double>;

// Positive abscissas and weights for the sixteen-point Gauss–Legendre rule.
constexpr long double abscissas[]{
    .095012509837637440185319335424958L, .281603550779258913230460501460496L,
    .458016777657227386342419442983577L, .617876244402643748446671764048791L,
    .755404408355003033895101194847442L, .865631202387831743880467897712393L,
    .944575023073232576077988415534608L, .989400934991649932596154173450333L
};
constexpr long double weights[]{
    .189450610455068496285396723208283L, .182603415044923588866763667969219L,
    .169156519395002538189312079030359L, .149595988816576732081501730547479L,
    .124628971255533872052476282192016L, .095158511682492784809925107602246L,
    .062253523938647892862843836994378L, .027152459411754094851780572456018L
};

inline Wide integrate(long double midpoint, long double halfWidth, long double x, long double y) {
    const auto sample = [x, y](long double u) {
        return std::polar(std::exp(-u * (u + 2 * x)), -2 * y * u);
    };
    Wide sum;
    for (std::size_t k = 0; k < std::size(abscissas); ++k) {
        const auto offset = halfWidth * abscissas[k];
        sum += weights[k] * (sample(midpoint - offset) + sample(midpoint + offset));
    }
    return halfWidth * sum;
}

inline Wide phase(long double x, long double y) {
    // Recover the residual in the product before reducing the phase. The
    // low part is important when the binary64 arguments are large.
    const auto product = x * y;
    if (!std::isfinite(product) || std::abs(product) > std::numeric_limits<long double>::max() / 2)
        throw std::overflow_error("The complex error-function phase is outside the supported range.");
    return std::polar(1.L, -2 * product) * std::polar(1.L, -2 * std::fma(x, y, -product));
}

inline long double scaleExponential(long double value, long double exponent) {
    if (value == 0) return value;
    if (exponent > std::log(std::numeric_limits<long double>::max()) - 1 ||
        exponent < std::log(std::numeric_limits<long double>::min()) + 1)
        return std::copysign(std::exp(exponent + std::log(std::abs(value))), value);
    return value * std::exp(exponent);
}

inline Wide rightHalfPlaneTail(Wide z) {
    const auto x = z.real(), y = z.imag();
    Wide scaled;
    if (std::hypot(x, y) >= 12) {
        // DLMF 7.12.1 applies on the right half-plane. Remove the exp(-z²)
        // factor while summing the asymptotic expansion.
        const auto magnitude = std::max(std::abs(x), std::abs(y));
        const auto a = x / magnitude, b = y / magnitude;
        const auto denominator = a * a + b * b;
        const Wide inverse{(a / denominator) / magnitude, (-b / denominator) / magnitude};
        const auto step = -inverse * inverse / 2.L;
        Wide term{1, 0}, sum = term;
        for (unsigned n = 1; n <= 28; ++n) {
            term *= static_cast<long double>(2 * n - 1) * step;
            sum += term;
            if (std::abs(term) <= std::numeric_limits<long double>::epsilon() * std::abs(sum)) break;
        }
        scaled = inverseSqrtPi * inverse * sum;
    } else {
        // DLMF 7.2.2 integrated along a horizontal ray. At |z| < 12,
        // quarter-width panels resolve the oscillatory factor. The
        // Gaussian tail beyond u=12 is negligible in binary64.
        constexpr long double halfWidth = .125L;
        for (unsigned panel = 0; panel < 48; ++panel)
            scaled += integrate((2 * panel + 1) * halfWidth, halfWidth, x, y);
        scaled *= 2 * inverseSqrtPi;
    }
    const auto difference = std::abs(y) - x;
    const auto exponent = difference == 0 ? 0 : difference * (std::abs(y) + x);
    if (exponent == -std::numeric_limits<long double>::infinity()) return {};
    const auto rotated = scaled * phase(x, y);
    return {scaleExponential(rotated.real(), exponent), scaleExponential(rotated.imag(), exponent)};
}

inline Wide smallErf(Wide z) {
    // DLMF 7.6.1. Summing erf directly retains its small values near zero.
    auto term = z, sum = z;
    const auto square = -z * z;
    for (unsigned n = 1; n <= 48; ++n) {
        term *= square / static_cast<long double>(n);
        const auto next = term / static_cast<long double>(2 * n + 1);
        sum += next;
        if (std::abs(next) <= std::numeric_limits<long double>::epsilon() * std::abs(sum)) break;
    }
    return 2 * inverseSqrtPi * sum;
}

inline Wide nearImaginaryAxis(long double x, long double y) {
    // Integrate the real part from the imaginary axis, where Re erf=0
    // exactly. This prevents quadrature error from swamping a tiny real
    // component when Im erf is large.
    const auto axis = rightHalfPlaneTail({0, y});
    const auto increment = 2 * inverseSqrtPi * integrate(x / 2, x / 2, 0, y);
    return {scaleExponential(increment.real(), y * y),
            -axis.imag() + scaleExponential(increment.imag(), y * y)};
}

} // namespace complex_error

template<class Real>
std::complex<Real> complexError(std::complex<Real> z, bool complement) {
    using namespace complex_error;
    if (z.imag() == 0)
        return {complement ? std::erfc(z.real()) : std::erf(z.real()),
                complement ? -z.imag() : z.imag()};

    const auto x = static_cast<long double>(z.real()), y = static_cast<long double>(z.imag());
    const Wide wide{x, y};
    Wide result;
    if (std::hypot(x, y) <= 1) {
        result = smallErf(wide);
        if (complement) result = 1.L - result;
    } else if (std::abs(x) <= .005L / (1 + std::abs(y))) {
        result = nearImaginaryAxis(x, y);
        if (complement) result = 1.L - result;
    } else {
        const bool reflect = x < 0;
        const auto tail = rightHalfPlaneTail(reflect ? -wide : wide);
        if (complement) result = reflect ? 2.L - tail : tail;
        else result = reflect ? tail - 1.L : 1.L - tail;
    }
    return static_cast<std::complex<Real>>(result);
}

} // namespace penta::algebra::scalar_math::detail
