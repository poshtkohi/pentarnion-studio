#pragma once

#include "complex_error_functions.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>

namespace penta::algebra::scalar_math {

namespace detail {

enum class Function {
    Unknown,
    Sin, Cos, Tan, Asin, Acos, Atan, Sec, Csc, Cot, Asec, Acsc, Acot,
    Sinh, Cosh, Tanh, Asinh, Acosh, Atanh, Sech, Csch, Coth, Asech, Acsch, Acoth,
    Exp, Expm1, Log, Log10, Log2, Log1p, Sqrt, Cbrt, Abs, Sign, Floor, Ceil, Round, Trunc, Erf, Erfc
};

constexpr Function function(std::string_view name) {
    using enum Function;
    struct Named { std::string_view name; Function operation; };
    constexpr Named known[]{
        {"sin", Sin}, {"cos", Cos}, {"tan", Tan}, {"asin", Asin}, {"acos", Acos}, {"atan", Atan},
        {"sec", Sec}, {"csc", Csc}, {"cot", Cot}, {"asec", Asec}, {"acsc", Acsc}, {"acot", Acot},
        {"sinh", Sinh}, {"cosh", Cosh}, {"tanh", Tanh}, {"asinh", Asinh}, {"acosh", Acosh}, {"atanh", Atanh},
        {"sech", Sech}, {"csch", Csch}, {"coth", Coth}, {"asech", Asech}, {"acsch", Acsch}, {"acoth", Acoth},
        {"exp", Exp}, {"expm1", Expm1}, {"log", Log}, {"ln", Log}, {"log10", Log10}, {"log2", Log2},
        {"log1p", Log1p}, {"sqrt", Sqrt}, {"cbrt", Cbrt}, {"abs", Abs}, {"sign", Sign},
        {"floor", Floor}, {"ceil", Ceil}, {"round", Round}, {"fix", Trunc}, {"trunc", Trunc},
        {"erf", Erf}, {"erfc", Erfc}
    };
    for (const auto& entry : known)
        if (entry.name == name) return entry.operation;
    return Unknown;
}

inline void require(bool valid, std::string_view name, std::string_view domain) {
    if (!valid) throw std::domain_error(std::string(name) + " requires " + std::string(domain) + '.');
}

template<class Real>
Real checked(Real result, std::string_view name) {
    if (!std::isfinite(result))
        throw std::overflow_error(std::string(name) + " produced a non-finite result.");
    return result;
}

template<class Real>
std::complex<Real> checked(std::complex<Real> result, std::string_view name) {
    return {checked(result.real(), name), checked(result.imag(), name)};
}

template<class Real>
Real divide(Real numerator, Real denominator, std::string_view name) {
    require(denominator != 0, name, "a value away from its poles");
    return numerator / denominator;
}

template<class Real>
std::complex<Real> reciprocal(std::complex<Real> z, std::string_view name) {
    const auto scale = std::max(std::abs(z.real()), std::abs(z.imag()));
    require(scale != 0, name, "a nonzero value away from its poles");
    const auto a = z.real() / scale, b = z.imag() / scale;
    const auto denominator = a * a + b * b;
    return {(a / denominator) / scale, (-b / denominator) / scale};
}

template<class Real>
std::complex<Real> circularSineOrCosine(std::complex<Real> z, bool cosine) {
    using complex_error::scaleExponential;
    const auto x = z.real(), y = z.imag();
    const auto sine = static_cast<long double>(std::sin(x));
    const auto cos = static_cast<long double>(std::cos(x));
    const auto a = cosine ? cos : sine;
    const auto b = cosine ? -sine : cos;
    const auto wideY = static_cast<long double>(y);
    const auto magnitude = std::abs(wideY);
    if (magnitude <= 1)
        return {static_cast<Real>(a * std::cosh(wideY)), static_cast<Real>(b * std::sinh(wideY))};
    // cosh(y) and sinh(y) can exceed binary64 even when both final
    // components of sin(z) or cos(z) fit.
    const auto correction = std::exp(-2 * magnitude);
    const auto exponent = magnitude - std::numbers::ln2_v<long double>;
    const auto sign = std::copysign(1.L, wideY);
    return {static_cast<Real>(scaleExponential(a * (1 + correction), exponent)),
            static_cast<Real>(scaleExponential(b * sign * (1 - correction), exponent))};
}

template<class Real>
std::complex<Real> circularReciprocal(Function op, std::complex<Real> z, std::string_view name) {
    using C = std::complex<Real>;
    using enum Function;
    const auto x = z.real(), y = z.imag(), ay = std::abs(y);
    const auto sine = std::sin(x), cosine = std::cos(x);
    if (ay <= 1) {
        const auto a = std::cosh(y), b = std::sinh(y);
        const C sinz{sine * a, cosine * b}, cosz{cosine * a, -sine * b};
        if (op == Sec) return reciprocal(cosz, name);
        if (op == Csc) return reciprocal(sinz, name);
        const auto divisor = op == Tan ? cosz : sinz;
        require(divisor != C{}, name, "a value away from its poles");
        return (op == Tan ? sinz : cosz) / divisor;
    }
    // Scale out exp(|Im z|), so tan and cot remain finite even when
    // the corresponding sine and cosine both exceed the value range.
    const auto t = std::exp(-2 * ay), sign = std::copysign(Real{1}, y);
    const C sinScaled{sine * (1 + t), sign * cosine * (1 - t)};
    const C cosScaled{cosine * (1 + t), -sign * sine * (1 - t)};
    if (op == Sec || op == Csc)
        return std::exp(std::numbers::ln2_v<Real> - ay) * reciprocal(op == Sec ? cosScaled : sinScaled, name);
    return op == Tan ? sinScaled / cosScaled : cosScaled / sinScaled;
}

template<class Real>
std::complex<Real> inverseTangent(std::complex<Real> z) {
    const auto x = static_cast<long double>(z.real());
    const auto y = std::abs(static_cast<long double>(z.imag()));
    const auto scale = std::max(std::abs(x), y);
    long double realPart, imaginaryPart;
    if (scale > 2) {
        const auto scaledX = x / scale, scaledY = y / scale, unit = 1 / scale;
        realPart = std::atan2((2 * scaledX) * unit, unit * unit - scaledX * scaledX - scaledY * scaledY) / 2;
        const auto distance = scaledY - unit;
        imaginaryPart = std::log1p((4 * scaledY * unit) / (scaledX * scaledX + distance * distance)) / 4;
    } else {
        realPart = std::atan2(2 * x, std::fma(-x, x, (1 - y) * (1 + y))) / 2;
        const auto distance = std::hypot(x, 1 - y);
        const auto ratio = ((4 * y) / distance) / distance;
        // Near ±i, the quotient may overflow before its logarithm does.
        imaginaryPart = std::isfinite(ratio) ? std::log1p(ratio) / 4 :
            (std::log(std::hypot(x, 1 + y)) - std::log(distance)) / 2;
    }
    return {static_cast<Real>(realPart), std::copysign(static_cast<Real>(imaginaryPart), z.imag())};
}

template<class Real>
std::complex<Real> inverseSineOrCosine(std::complex<Real> z, bool cosine) {
    const auto x = static_cast<long double>(z.real()), y = std::abs(static_cast<long double>(z.imag()));
    const auto a = std::abs(x);
    if (y == 0 || std::max(a, y) > 2) return cosine ? std::acos(z) : std::asin(z);

    // For alpha = (|z+1| + |z-1|)/2, compute its small increment above
    // max(1, |Re z|) without subtraction. Keep its square root to retain
    // the branch-point variation even with a subnormal imaginary input.
    const auto hypotIncrementRoot = [y](long double axis) {
        return std::sqrt(y) * std::sqrt((y / (std::hypot(axis, y) + axis)) / 2);
    };
    const auto shiftRoot = std::hypot(hypotIncrementRoot(a + 1), hypotIncrementRoot(std::abs(a - 1)));
    const auto base = std::max(1.L, a);
    const auto oneDifferenceRoot = std::hypot(std::sqrt(base - 1), shiftRoot);
    const auto imaginaryPart = std::log1p(oneDifferenceRoot *
        (oneDifferenceRoot + std::hypot(oneDifferenceRoot, std::numbers::sqrt2_v<long double>)));
    const auto perpendicular = std::hypot(std::sqrt(base - a), shiftRoot) *
        std::sqrt(base + a + shiftRoot * shiftRoot);
    const auto angle = cosine ? std::atan2(perpendicular, x) : std::atan2(x, perpendicular);
    const auto imaginarySign = cosine ? -z.imag() : z.imag();
    return {static_cast<Real>(angle), std::copysign(static_cast<Real>(imaginaryPart), imaginarySign)};
}

template<class Real>
std::complex<Real> inverseHyperbolic(Function op, std::complex<Real> z) {
    using enum Function;
    if (op == Acosh) {
        const auto inverse = inverseSineOrCosine(z, true);
        return {std::abs(inverse.imag()), std::copysign(inverse.real(), z.imag())};
    }
    const std::complex<Real> rotated{-z.imag(), z.real()};
    const auto inverse = op == Asinh ? inverseSineOrCosine(rotated, false) : inverseTangent(rotated);
    return {inverse.imag(), -inverse.real()};
}

template<class Real>
std::complex<Real> inverseReciprocal(Function op, std::complex<Real> z, std::string_view name) {
    using W = std::complex<long double>;
    using enum Function;
    if (op == Acot && z == std::complex<Real>{})
        return {std::copysign(std::numbers::pi_v<Real> / 2, z.real()), -z.imag()};
    if (op == Acot)
        require(z.real() != 0 || std::abs(z.imag()) != 1, name, "a value away from its poles");
    if (op == Acoth)
        require(z.imag() != 0 || std::abs(z.real()) != 1, name, "a value away from its poles");

    // An inverse can be finite even when its intermediate reciprocal
    // exceeds binary64, for example asec(1e-320). Work in wider precision.
    const auto inverse = reciprocal(W{z.real(), z.imag()}, name);
    if (op == Asec || op == Acsc)
        return static_cast<std::complex<Real>>(inverseSineOrCosine(inverse, op == Asec));
    if (op == Acot) return static_cast<std::complex<Real>>(inverseTangent(inverse));
    return static_cast<std::complex<Real>>(inverseHyperbolic(
        op == Asech ? Acosh : op == Acsch ? Asinh : Atanh, inverse));
}

} // namespace detail

constexpr bool hasRealUnary(std::string_view name) {
    return detail::function(name) != detail::Function::Unknown;
}

constexpr bool hasComplexUnary(std::string_view name) { return hasRealUnary(name); }

constexpr bool isTrigHyperbolic(std::string_view name) {
    const auto op = detail::function(name);
    return op >= detail::Function::Sin && op <= detail::Function::Acoth;
}

inline double evaluateReal(std::string_view name, double x) {
    using enum detail::Function;
    using detail::divide;
    using detail::require;
    using detail::checked;
    require(std::isfinite(x), name, "a finite real value");
    switch (detail::function(name)) {
    case Sin: return std::sin(x);
    case Cos: return std::cos(x);
    case Tan: return checked(std::tan(x), name);
    case Asin: case Acos:
        require(std::abs(x) <= 1, name, "a real value in [-1,1]");
        return name == "asin" ? std::asin(x) : std::acos(x);
    case Atan: return std::atan(x);
    case Sec: return checked(divide(1., std::cos(x), name), name);
    case Csc: return checked(divide(1., std::sin(x), name), name);
    case Cot: return checked(divide(std::cos(x), std::sin(x), name), name);
    case Asec: case Acsc:
        require(std::abs(x) >= 1, name, "a real value of magnitude at least 1");
        return name == "asec" ? std::acos(1 / x) : std::asin(1 / x);
    case Acot: return std::atan2(1., std::abs(x)) * std::copysign(1., x);
    case Sinh: return checked(std::sinh(x), name);
    case Cosh: return checked(std::cosh(x), name);
    case Tanh: return std::tanh(x);
    case Asinh: return std::asinh(x);
    case Acosh:
        require(x >= 1, name, "a real value >=1");
        return std::acosh(x);
    case Atanh:
        require(std::abs(x) < 1, name, "a real value strictly between -1 and 1");
        return std::atanh(x);
    case Sech:
        if (std::abs(x) < 1) return 1. / std::cosh(x);
        return std::exp(std::numbers::ln2 - std::abs(x)) / (1 + std::exp(-2 * std::abs(x)));
    case Csch:
        if (std::abs(x) < 1) return checked(divide(1., std::sinh(x), name), name);
        return std::copysign(std::exp(std::numbers::ln2 - std::abs(x)) /
                             (1 - std::exp(-2 * std::abs(x))), x);
    case Coth: return checked(divide(1., std::tanh(x), name), name);
    case Asech:
        require(x > 0 && x <= 1, name, "a real value in (0,1]");
        return std::log1p(std::sqrt((1 - x) * (1 + x))) - std::log(x);
    case Acsch: {
        require(x != 0, name, "a nonzero real value");
        const auto a = std::abs(x);
        const auto positive = a >= 1 ? std::asinh(1 / a) : std::log1p(std::hypot(1., a)) - std::log(a);
        return std::copysign(positive, x);
    }
    case Acoth:
        require(std::abs(x) > 1, name, "a real value of magnitude greater than 1");
        return std::atanh(1 / x);
    case Exp: return checked(std::exp(x), name);
    case Expm1: return checked(std::expm1(x), name);
    case Log: case Log10: case Log2:
        require(x > 0, name, "a positive real value");
        return name == "log10" ? std::log10(x) : name == "log2" ? std::log2(x) : std::log(x);
    case Log1p:
        require(x > -1, name, "real values greater than -1");
        return std::log1p(x);
    case Sqrt:
        require(x >= 0, name, "a nonnegative real value");
        return std::sqrt(x);
    case Cbrt: return std::cbrt(x);
    case Abs: return std::abs(x);
    case Sign: return x == 0 ? 0. : std::copysign(1., x);
    case Floor: return std::floor(x);
    case Ceil: return std::ceil(x);
    case Round: return std::round(x);
    case Trunc: return std::trunc(x);
    case Erf: return std::erf(x);
    case Erfc: return std::erfc(x);
    case Unknown: throw std::domain_error("Unsupported real elementary function: " + std::string(name) + '.');
    }
    throw std::logic_error("Unreachable real elementary function.");
}

template<class Real>
std::complex<Real> evaluateComplex(std::string_view name, std::complex<Real> z) {
    using C = std::complex<Real>;
    using enum detail::Function;
    using detail::require;
    using detail::checked;
    require(std::isfinite(z.real()) && std::isfinite(z.imag()), name, "a finite complex value");
    const auto x = z.real(), y = z.imag();
    const auto op = detail::function(name);
    switch (op) {
    case Sin: case Cos:
        return checked(detail::circularSineOrCosine(z, op == Cos), name);
    case Tan: case Sec: case Csc: case Cot:
        return checked(detail::circularReciprocal(op, z, name), name);
    case Asin: case Acos:
        return checked(detail::inverseSineOrCosine(z, op == Acos), name);
    case Atan:
        require(x != 0 || std::abs(y) != 1, name, "a value away from its poles");
        return checked(detail::inverseTangent(z), name);
    case Asec: case Acsc: case Acot: case Asech: case Acsch: case Acoth:
        return checked(detail::inverseReciprocal(op, z, name), name);
    case Sinh: case Cosh: {
        const auto rotated = detail::circularSineOrCosine(C{-y, x}, op == Cosh);
        return checked(op == Cosh ? rotated : C{rotated.imag(), -rotated.real()}, name);
    }
    case Tanh: case Sech: case Csch: case Coth: {
        const auto circular = op == Tanh ? Tan : op == Sech ? Sec : op == Csch ? Csc : Cot;
        const auto rotated = detail::circularReciprocal(circular, C{-y, x}, name);
        if (op == Sech) return checked(rotated, name);
        const C iTimes{-rotated.imag(), rotated.real()};
        return checked(op == Tanh ? -iTimes : iTimes, name);
    }
    case Asinh: case Acosh:
        return checked(detail::inverseHyperbolic(op, z), name);
    case Atanh:
        require(y != 0 || std::abs(x) != 1, name, "a value away from its poles");
        return checked(detail::inverseHyperbolic(op, z), name);
    case Exp: case Expm1: {
        using detail::complex_error::scaleExponential;
        const auto wideX = static_cast<long double>(x);
        const auto cosine = static_cast<long double>(std::cos(y));
        const auto sine = static_cast<long double>(std::sin(y));
        auto realPart = scaleExponential(cosine, wideX);
        if (op == Expm1) {
            if (std::abs(x) <= 1) {
                const auto halfSine = static_cast<long double>(std::sin(y / 2));
                realPart = std::expm1(wideX) * cosine - 2 * halfSine * halfSine;
            } else {
                realPart -= 1;
            }
        }
        return checked(C{static_cast<Real>(realPart),
                         static_cast<Real>(scaleExponential(sine, wideX))}, name);
    }
    case Log: case Log10: case Log2: {
        require(z != C{}, name, "a nonzero complex value");
        const auto factor = op == Log10 ? std::numbers::ln10_v<Real> :
                            op == Log2 ? std::numbers::ln2_v<Real> : Real{1};
        return checked(std::log(z) / factor, name);
    }
    case Log1p:
        require(x != -1 || y != 0, name, "a complex value other than -1");
        if (std::abs(z) <= 0.5)
            return {std::log1p(x * (2 + x) + y * y) / 2, std::atan2(y, 1 + x)};
        return checked(std::log(C{1 + x, y}), name);
    case Sqrt: return checked(std::sqrt(z), name);
    case Cbrt: {
        const auto scale = std::max(std::abs(x), std::abs(y));
        if (scale == 0) return z;
        const auto root = std::cbrt(scale) * std::cbrt(std::hypot(x / scale, y / scale));
        return checked(std::polar(root, std::arg(z) / 3), name);
    }
    case Abs: return {checked(std::abs(z), name), 0};
    case Sign: {
        const auto scale = std::max(std::abs(x), std::abs(y));
        if (scale == 0) return z;
        const C direction{x / scale, y / scale};
        return direction / std::abs(direction);
    }
    case Floor: return {std::floor(x), std::floor(y)};
    case Ceil: return {std::ceil(x), std::ceil(y)};
    case Round: return {std::round(x), std::round(y)};
    case Trunc: return {std::trunc(x), std::trunc(y)};
    case Erf: return checked(detail::complexError(z, false), name);
    case Erfc: return checked(detail::complexError(z, true), name);
    case Unknown: throw std::domain_error("Unsupported complex elementary function: " + std::string(name) + '.');
    }
    throw std::logic_error("Unreachable complex elementary function.");
}

} // namespace penta::algebra::scalar_math
