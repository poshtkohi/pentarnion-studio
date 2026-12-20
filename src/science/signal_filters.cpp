#include "signal_filters.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <numeric>
#include <stdexcept>
#include <string>

namespace penta::signal::filters {
namespace {

using Real = long double;
using Complex = std::complex<Real>;
constexpr Real pi = std::numbers::pi_v<Real>;
constexpr std::size_t maxCoefficients = 1025;
constexpr std::size_t maxSamples = 1000000;
constexpr std::size_t maxCoordinates = 8000000;

void require(bool condition, const char* message) {
    if (!condition) throw std::invalid_argument(message);
}

double finite(Real value) {
    if (!std::isfinite(value) || std::abs(value) > std::numeric_limits<double>::max())
        throw std::overflow_error("Nonfinite signal calculation.");
    return static_cast<double>(value);
}

void finiteInput(std::span<const double> values) {
    require(std::all_of(values.begin(), values.end(), [](double v) { return std::isfinite(v); }),
            "Signal values and coefficients must be finite.");
}

class Work {
public:
    explicit Work(const Budget& budget) : budget_(budget), remaining_(budget.maxWork) {}
    void spend(std::size_t amount) {
        if (amount > remaining_) throw std::runtime_error("Signal processing work limit exceeded.");
        remaining_ -= amount;
        if (budget_.charge && amount) budget_.charge(amount);
    }
private:
    const Budget& budget_;
    std::size_t remaining_;
};

enum class Band { low, high, pass, stop };

Band band(std::string_view name) {
    if (name == "low" || name == "lowpass") return Band::low;
    if (name == "high" || name == "highpass") return Band::high;
    if (name == "bandpass") return Band::pass;
    if (name == "bandstop" || name == "stop") return Band::stop;
    throw std::invalid_argument("Filter type must be low, high, bandpass or bandstop.");
}

bool twoEdges(Band b) { return b == Band::pass || b == Band::stop; }

Band validateDesign(std::span<const double> cutoff, const DesignOptions& o) {
    Band b = band(o.type);
    require(std::isfinite(o.fs) && o.fs > 0, "Sampling frequency must be finite and positive.");
    require(cutoff.size() == (twoEdges(b) ? 2u : 1u), "Filter cutoff count must match its type.");
    for (double f : cutoff)
        require(std::isfinite(f) && f > 0 && f < o.fs / 2,
                "Filter cutoff must lie strictly inside (0, fs/2).");
    if (twoEdges(b))
        require(cutoff[0] < cutoff[1], "Band edges must be strictly increasing.");
    return b;
}

Real sinc(Real x) {
    if (x == 0) return 1;
    return std::sin(pi * x) / (pi * x);
}

Real window(std::string_view type, std::size_t i, std::size_t order) {
    const Real x = static_cast<Real>(i) / order;
    const Real angle = 2 * pi * x;
    if (type == "hamming") return 0.54L - 0.46L * std::cos(angle);
    if (type == "hann" || type == "hanning") return 0.5L - 0.5L * std::cos(angle);
    if (type == "blackman") return 0.42L - 0.5L * std::cos(angle) + 0.08L * std::cos(2 * angle);
    if (type == "bartlett") return 1 - std::abs(2 * x - 1);
    if (type == "rectangular" || type == "boxcar") return 1;
    throw std::invalid_argument("FIR window must be hamming, hann, blackman, bartlett or rectangular.");
}

Complex evaluate(std::span<const double> coefficients, Complex delay) {
    Complex result = 0;
    for (std::size_t i = coefficients.size(); i > 0; --i)
        result = result * delay + static_cast<Real>(coefficients[i - 1]);
    return result;
}

struct Prototype {
    std::vector<Complex> zeros;
    std::vector<Complex> poles;
    Real referenceGain = 1;
};

Real decibelsSquared(double db) {
    return std::expm1(static_cast<Real>(db) * std::log(10.L) / 10);
}

void validateRipple(double ripple) {
    require(std::isfinite(ripple) && ripple > 0 && ripple <= 60,
            "Passband ripple must lie in (0,60] dB.");
}

void validateAttenuation(double attenuation) {
    require(std::isfinite(attenuation) && attenuation > 0 && attenuation <= 200,
            "Stopband attenuation must lie in (0,200] dB.");
}

// The real Jacobi functions used for elliptic prototype synthesis are evaluated
// by inverting the strictly increasing incomplete elliptic integral F(phi,k).
struct Jacobi {
    Real sn, cn, dn;
};

Jacobi jacobi(Real m, Real u) {
    const Real k = std::sqrt(m);
    const Real K = std::comp_ellint_1(k);
    require(u >= 0 && u <= K * (1 + 32 * std::numeric_limits<Real>::epsilon()),
            "Elliptic prototype Jacobi argument is unresolved.");
    Real lo = 0, hi = pi / 2;
    if (u == 0) return {0, 1, 1};
    for (int j = 0; j < 80; ++j) {
        const Real mid = (lo + hi) / 2;
        if (std::ellint_1(k, mid) < u) lo = mid;
        else hi = mid;
    }
    const Real phi = (lo + hi) / 2;
    const Real s = std::sin(phi);
    return {s, std::cos(phi), std::sqrt(1 - m * s * s)};
}

// Solve the elliptic degree relation K(m)/K(1-m)=
// order*K(m1)/K(1-m1) for the squared modulus m.
Real ellipticModulus(std::size_t order, Real m1) {
    require(m1 > 0 && m1 < 1, "Elliptic ripple/attenuation relation is unresolved.");
    const Real ratio = order * std::comp_ellint_1(std::sqrt(m1)) /
                       std::comp_ellint_1(std::sqrt(1 - m1));
    require(ratio > 0 && std::isfinite(ratio), "Elliptic degree relation is unresolved.");
    Real lo = 0, hi = 1;
    for (int j = 0; j < 100; ++j) {
        const Real mid = (lo + hi) / 2;
        if (!(mid > 0 && mid < 1)) break;
        const Real test = std::comp_ellint_1(std::sqrt(mid)) /
                          std::comp_ellint_1(std::sqrt(1 - mid));
        if (test < ratio) lo = mid;
        else hi = mid;
    }
    const Real m = (lo + hi) / 2;
    require(m > 0 && m < 1, "Elliptic degree relation could not be resolved.");
    const Real test = std::comp_ellint_1(std::sqrt(m)) /
                      std::comp_ellint_1(std::sqrt(1 - m));
    require(std::isfinite(test) && std::abs(test / ratio - 1) < 1e-8L,
            "Elliptic degree relation could not be resolved.");
    return m;
}

Prototype ellipticPrototype(std::size_t order, const DesignOptions& o) {
    validateRipple(o.ripple);
    validateAttenuation(o.attenuation);
    require(o.attenuation > o.ripple, "Elliptic stopband attenuation must exceed passband ripple.");
    Prototype proto;
    const Real epsilon = std::sqrt(decibelsSquared(o.ripple));
    if (order == 1) {
        proto.poles.emplace_back(-1 / epsilon, 0);
        return proto;
    }
    const Real m1 = epsilon * epsilon / decibelsSquared(o.attenuation);
    const Real m = ellipticModulus(order, m1);
    const Real K = std::comp_ellint_1(std::sqrt(m));
    const Real K1 = std::comp_ellint_1(std::sqrt(m1));
    // Inverse Jacobi sc on the positive real branch of the complementary modulus.
    const Real inverseSc = std::ellint_1(std::sqrt(1 - m1), std::atan(1 / epsilon));
    const Real v0 = K * inverseSc / (order * K1);
    const auto v = jacobi(1 - m, v0);
    for (std::size_t j = 1 - order % 2; j < order; j += 2) {
        const auto q = jacobi(m, j * K / order);
        if (j != 0) {
            const Real z = 1 / (std::sqrt(m) * q.sn);
            proto.zeros.emplace_back(0, z);
            proto.zeros.emplace_back(0, -z);
        }
        const Real denominator = 1 - q.dn * q.dn * v.sn * v.sn;
        require(denominator > 0, "Elliptic analog pole is unresolved.");
        const Complex pole = -Complex(q.cn * q.dn * v.sn * v.cn, q.sn * v.dn) / denominator;
        proto.poles.push_back(pole);
        if (j != 0) proto.poles.push_back(std::conj(pole));
    }
    require(proto.poles.size() == order, "Elliptic prototype pole count differs from requested order.");
    if (order % 2 == 0) proto.referenceGain = 1 / std::sqrt(1 + epsilon * epsilon);
    return proto;
}

Prototype prototype(std::string_view family, std::size_t n, const DesignOptions& o) {
    if (family == "ellip" || family == "elliptic") return ellipticPrototype(n, o);
    Prototype result;
    Real mu = 0;
    if (family == "cheby1") {
        validateRipple(o.ripple);
        const Real epsilon = std::sqrt(decibelsSquared(o.ripple));
        mu = std::asinh(1 / epsilon) / n;
        if (n % 2 == 0) result.referenceGain = 1 / std::sqrt(1 + epsilon * epsilon);
    } else if (family == "cheby2") {
        validateAttenuation(o.attenuation);
        mu = std::asinh(std::sqrt(decibelsSquared(o.attenuation))) / n;
    } else {
        require(family == "butter" || family == "butterworth",
                "IIR family must be butter, cheby1, cheby2 or ellip.");
    }

    for (std::size_t j = 0; j < n; ++j) {
        const Real theta = pi * (2 * j + 1) / (2 * n);
        if (family == "butter" || family == "butterworth") {
            result.poles.emplace_back(-std::sin(theta), std::cos(theta));
            continue;
        }
        Complex pole(-std::sinh(mu) * std::sin(theta), std::cosh(mu) * std::cos(theta));
        if (family == "cheby2") {
            pole = 1.L / pole;
            if (2 * j + 1 != n)
                result.zeros.emplace_back(0, 1 / std::cos(theta));
        }
        result.poles.push_back(pole);
    }
    return result;
}

// Each finite analog root is mapped by the indicated frequency substitution.
// The low-pass prototype's missing zeros represent roots at infinity.
void mapAnalog(Prototype& p, Band b, Real first, Real second) {
    const std::size_t relativeDegree = p.poles.size() - p.zeros.size();
    const Real width = second - first;
    const Real center2 = first * second;
    auto mapRoots = [&](std::vector<Complex>& roots) {
        if (b == Band::low) {
            for (auto& root : roots) root *= first;
        } else if (b == Band::high) {
            for (auto& root : roots) root = first / root;
        } else {
            std::vector<Complex> mapped;
            mapped.reserve(2 * roots.size());
            for (Complex root : roots) {
                const Complex v = b == Band::pass ? width * root : width / root;
                const Complex radical = std::sqrt(v * v - 4 * center2);
                Complex r = (v + radical) / 2.L;
                Complex other = (v - radical) / 2.L;
                // Use Vieta's relation for the smaller root to avoid cancellation.
                if (std::abs(other) > std::abs(r)) std::swap(r, other);
                require(r != Complex{}, "Analog frequency transformation has a zero pole divisor.");
                mapped.push_back(r);
                mapped.push_back(center2 / r);
            }
            roots = std::move(mapped);
        }
    };
    mapRoots(p.poles);
    mapRoots(p.zeros);
    if (b == Band::high || b == Band::pass) {
        p.zeros.insert(p.zeros.end(), relativeDegree, Complex{});
    } else if (b == Band::stop) {
        for (std::size_t j = 0; j < relativeDegree; ++j) {
            p.zeros.emplace_back(0, std::sqrt(center2));
            p.zeros.emplace_back(0, -std::sqrt(center2));
        }
    }
}

std::vector<double> polynomial(std::span<const Complex> roots, Real gain) {
    std::vector<Complex> coefficients(roots.size() + 1, 0);
    coefficients[0] = 1;
    std::size_t degree = 0;
    for (const auto root : roots) {
        ++degree;
        for (std::size_t j = degree; j > 0; --j)
            coefficients[j] -= root * coefficients[j - 1];
    }
    std::vector<double> result;
    result.reserve(coefficients.size());
    for (auto c : coefficients) {
        require(std::abs(c.imag()) <= 1e-10L * (1 + std::abs(c.real())),
                "Conjugate root pairing lost numerical accuracy.");
        result.push_back(finite(gain * c.real()));
    }
    return result;
}

// Schur recursion checks the actual rounded direct-form polynomial, rather
// than trusting poles calculated before polynomial coefficient expansion.
void verifyStability(std::span<const double> denominator) {
    std::vector<Real> p(denominator.begin(), denominator.end());
    while (p.size() > 1) {
        const Real leading = p.front();
        const Real trailing = p.back();
        require(std::isfinite(leading) && std::isfinite(trailing) &&
                std::abs(trailing) < std::abs(leading) * (1 - 32 * std::numeric_limits<Real>::epsilon()),
                "Digital direct-form pole stability is unresolved at this cutoff or order.");
        const std::size_t degree = p.size() - 1;
        const Real k = trailing / leading;
        std::vector<Real> next(degree);
        for (std::size_t j = 0; j < degree; ++j)
            next[j] = p[j] / leading - k * (p[degree - j] / leading);
        p = std::move(next);
    }
}

Real rootMagnitude(std::span<const Complex> roots, Complex delay) {
    Real value = 1;
    for (auto root : roots) value *= std::abs(Complex(1) - root * delay);
    return value;
}

void validateCoefficients(std::span<const double> b, std::span<const double> a) {
    require(!b.empty() && !a.empty() && b.size() <= maxCoefficients &&
            a.size() <= maxCoefficients && a.front() != 0,
            "Filter b/a vectors require lengths 1..1025 and a(1) nonzero.");
    finiteInput(b);
    finiteInput(a);
}

std::size_t validateSignal(std::span<const double> values, std::size_t components) {
    require(components > 0 && !values.empty() && values.size() % components == 0 &&
            values.size() <= maxCoordinates && values.size() / components <= maxSamples,
            "Signal requires nonempty finite values within the sample and coordinate limits.");
    finiteInput(values);
    return values.size() / components;
}

struct DirectForm {
    std::vector<double> b, a;
    std::size_t order;

    DirectForm(std::span<const double> numerator, std::span<const double> denominator) {
        validateCoefficients(numerator, denominator);
        order = std::max(numerator.size(), denominator.size()) - 1;
        b.resize(order + 1);
        a.resize(order + 1);
        for (std::size_t j = 0; j < numerator.size(); ++j)
            b[j] = finite(static_cast<Real>(numerator[j]) / denominator[0]);
        for (std::size_t j = 0; j < denominator.size(); ++j)
            a[j] = finite(static_cast<Real>(denominator[j]) / denominator[0]);
    }

    FilterResult apply(std::span<const double> x, std::size_t components,
                       std::span<const double> initial, Work& work) const {
        std::size_t samples = x.size() / components;
        require(order == 0 || components <= maxCoordinates / order,
                "Filter state exceeds the coordinate limit.");
        const std::size_t stateCount = order * components;
        require(initial.empty() || initial.size() == stateCount,
                "Filter initial state must have one value per delay and coefficient channel.");
        finiteInput(initial);
        FilterResult result{std::vector<double>(x.size()), std::vector<double>(stateCount)};
        if (!initial.empty())
            std::copy(initial.begin(), initial.end(), result.state.begin());

        for (std::size_t i = 0; i < samples; ++i) {
            work.spend(components * (order + 1));
            for (std::size_t c = 0; c < components; ++c) {
                const double input = x[i * components + c];
                const double output = finite(static_cast<Real>(b[0]) * input +
                                             (order ? result.state[c] : 0));
                result.values[i * components + c] = output;
                for (std::size_t t = 0; t < order; ++t) {
                    const double next = t + 1 < order ? result.state[(t + 1) * components + c] : 0;
                    result.state[t * components + c] = finite(static_cast<Real>(b[t + 1]) * input -
                                                               static_cast<Real>(a[t + 1]) * output + next);
                }
            }
        }
        return result;
    }

    std::vector<double> steady(std::span<const double> value) const {
        const Real denominator = std::accumulate(a.begin(), a.end(), 0.L);
        const Real numerator = std::accumulate(b.begin(), b.end(), 0.L);
        Real absSum = 0;
        for (double c : a) absSum += std::abs(c);
        require(std::abs(denominator) > 32 * std::numeric_limits<Real>::epsilon() * absSum,
                "Forward/reverse filter steady-state denominator is unresolved.");
        const Real gain = numerator / denominator;
        require(order == 0 || value.size() <= maxCoordinates / order,
                "Filter state exceeds the coordinate limit.");
        std::vector<double> out(order * value.size());
        Real next = 0;
        for (std::size_t t = order; t > 0; --t) {
            next = b[t] - a[t] * gain + next;
            for (std::size_t c = 0; c < value.size(); ++c)
                out[(t - 1) * value.size() + c] = finite(next * value[c]);
        }
        return out;
    }
};

void reversePoints(std::vector<double>& values, std::size_t components) {
    const std::size_t n = values.size() / components;
    for (std::size_t i = 0; i < n / 2; ++i)
        for (std::size_t c = 0; c < components; ++c)
            std::swap(values[i * components + c], values[(n - i - 1) * components + c]);
}

std::size_t reflectedIndex(std::ptrdiff_t i, std::size_t count) {
    if (count == 1) return 0;
    const auto period = static_cast<std::ptrdiff_t>(2 * (count - 1));
    i %= period;
    if (i < 0) i += period;
    return static_cast<std::size_t>(i < static_cast<std::ptrdiff_t>(count) ? i : period - i);
}

Coefficients narrowBand(double f, double Q, double fs, bool pass) {
    require(std::isfinite(f) && std::isfinite(Q) && std::isfinite(fs) &&
            fs > 0 && f > 0 && f < fs / 2 && Q > 0,
            "Notch/peak design requires frequency in (0,fs/2), Q>0 and fs>0.");
    const Real frequency = static_cast<Real>(f) / fs;
    const Real bandwidth = frequency / Q;
    require(bandwidth > 0 && bandwidth < 0.5L, "Notch/peak bandwidth must lie in (0,fs/2).");
    const Real beta = std::tan(pi * bandwidth);
    const Real gain = 1 / (1 + beta);
    const Real c = std::cos(2 * pi * frequency);
    Coefficients result;
    if (pass)
        result.b = {finite(1 - gain), 0, finite(gain - 1)};
    else
        result.b = {finite(gain), finite(-2 * gain * c), finite(gain)};
    result.a = {1, finite(-2 * gain * c), finite(2 * gain - 1)};
    verifyStability(result.a);
    return result;
}

} // namespace

Coefficients fir(std::size_t order, std::span<const double> cutoff,
                 const DesignOptions& options, const Budget& budget) {
    require(order >= 1 && order < maxCoefficients, "FIR order must lie in 1..1024.");
    const Band b = validateDesign(cutoff, options);
    require((b != Band::high && b != Band::stop) || order % 2 == 0,
            "A symmetric highpass or bandstop FIR requires even order.");
    Work work(budget);
    work.spend(3 * (order + 1));
    const Real f1 = 2 * static_cast<Real>(cutoff[0]) / options.fs;
    const Real f2 = twoEdges(b) ? 2 * static_cast<Real>(cutoff[1]) / options.fs : 0;
    Coefficients result;
    result.b.resize(order + 1);
    result.a = {1};

    for (std::size_t j = 0; j <= order; ++j) {
        const Real t = static_cast<Real>(j) - static_cast<Real>(order) / 2;
        const Real low = f1 * sinc(f1 * t);
        const Real delta = t == 0 ? 1 : 0;
        Real h = low;
        if (b == Band::high) h = delta - low;
        else if (twoEdges(b)) {
            h = f2 * sinc(f2 * t) - low;
            if (b == Band::stop) h = delta - h;
        }
        result.b[j] = finite(h * window(options.window, j, order));
    }
    Real reference = 0;
    if (b == Band::high) reference = pi;
    else if (b == Band::pass) reference = pi * (f1 + f2) / 2;
    const Real gain = std::abs(evaluate(result.b, std::polar(1.L, -reference)));
    require(gain > 1e-14L && std::isfinite(gain), "FIR normalization is unresolved.");
    for (double& value : result.b) value = finite(value / gain);
    return result;
}

Coefficients iir(std::string_view family, std::size_t order, std::span<const double> cutoff,
                 const DesignOptions& options, const Budget& budget) {
    require(order >= 1 && order <= 12, "IIR prototype order must lie in 1..12.");
    const Band b = validateDesign(cutoff, options);
    Work work(budget);
    work.spend(64 * order * order);
    auto p = prototype(family, order, options);
    const Real K = 2 * static_cast<Real>(options.fs);
    const Real first = K * std::tan(pi * static_cast<Real>(cutoff[0]) / options.fs);
    const Real second = twoEdges(b) ? K * std::tan(pi * static_cast<Real>(cutoff[1]) / options.fs) : 0;
    require(std::isfinite(first) && std::isfinite(second) && first > 0 &&
            (!twoEdges(b) || second > first), "IIR prewarped cutoff is unresolved.");
    mapAnalog(p, b, first, second);
    auto bilinear = [&](Complex root) {
        return (K + root) / (K - root);
    };
    for (Complex& root : p.poles) {
        root = bilinear(root);
        require(std::abs(root) < 1 - 8 * std::numeric_limits<Real>::epsilon(),
                "Digital IIR pole stability is unresolved.");
    }
    for (Complex& root : p.zeros) root = bilinear(root);
    p.zeros.insert(p.zeros.end(), p.poles.size() - p.zeros.size(), Complex(-1));

    Real reference = 0;
    if (b == Band::high) reference = pi;
    else if (b == Band::pass) reference = 2 * std::atan(std::sqrt(first * second) / K);
    const Complex z = std::polar(1.L, -reference);
    const Real numerator = rootMagnitude(p.zeros, z);
    const Real denominator = rootMagnitude(p.poles, z);
    const Real gain = p.referenceGain * denominator / numerator;
    require(gain > 0 && std::isfinite(gain), "Digital IIR gain normalization is unresolved.");
    Coefficients result{polynomial(p.zeros, gain), polynomial(p.poles, 1)};
    verifyStability(result.a);

    // Reject gain that is lost to cancellation in the rounded direct-form arrays.
    const Real realized = std::abs(evaluate(result.b, z) / evaluate(result.a, z));
    require(std::isfinite(realized) && std::abs(realized / p.referenceGain - 1) < 1e-4L,
            "IIR direct-form normalization is unresolved at this cutoff or order.");
    return result;
}

Coefficients notch(double frequency, double quality, double fs) {
    return narrowBand(frequency, quality, fs, false);
}

Coefficients peak(double frequency, double quality, double fs) {
    return narrowBand(frequency, quality, fs, true);
}

FilterResult filter(std::span<const double> b, std::span<const double> a,
                    std::span<const double> values, std::size_t components,
                    std::span<const double> initialState, const Budget& budget) {
    validateSignal(values, components);
    DirectForm form(b, a);
    Work work(budget);
    return form.apply(values, components, initialState, work);
}

std::vector<double> filtfilt(std::span<const double> b, std::span<const double> a,
                             std::span<const double> values, std::size_t components,
                             std::optional<std::size_t> requestedPadding, const Budget& budget) {
    const std::size_t n = validateSignal(values, components);
    DirectForm form(b, a);
    const std::size_t padding = requestedPadding.value_or(3 * form.order);
    require(padding < n, "Forward/reverse filter signal must contain more samples than padding.");
    require(n + 2 * padding <= maxCoordinates / components,
            "Forward/reverse padded signal exceeds the coordinate limit.");
    Work work(budget);
    work.spend((n + 2 * padding) * components);
    std::vector<double> extended((n + 2 * padding) * components);
    std::copy(values.begin(), values.end(), extended.begin() + padding * components);
    for (std::size_t i = 0; i < padding; ++i) {
        for (std::size_t c = 0; c < components; ++c) {
            extended[i * components + c] =
                finite(2.L * values[c] - values[(padding - i) * components + c]);
            extended[(n + padding + i) * components + c] =
                finite(2.L * values[(n - 1) * components + c] -
                       values[(n - 2 - i) * components + c]);
        }
    }

    auto init = form.steady(std::span<const double>(extended.data(), components));
    auto forward = form.apply(extended, components, init, work).values;
    reversePoints(forward, components);
    init = form.steady(std::span<const double>(forward.data(), components));
    auto backward = form.apply(forward, components, init, work).values;
    reversePoints(backward, components);
    return {backward.begin() + padding * components,
            backward.begin() + (padding + n) * components};
}

std::vector<std::complex<double>> frequencyResponse(std::span<const double> b,
                          std::span<const double> a, std::span<const double> frequencies,
                          double fs, const Budget& budget) {
    require(std::isfinite(fs) && fs > 0 && !frequencies.empty() &&
            frequencies.size() <= maxSamples, "Frequency response requires fs>0 and frequencies.");
    validateCoefficients(b, a);
    finiteInput(frequencies);
    Work work(budget);
    std::vector<std::complex<double>> result;
    result.reserve(frequencies.size());
    for (double f : frequencies) {
        work.spend(b.size() + a.size());
        const Real angle = -2 * pi * std::remainder(static_cast<Real>(f), static_cast<Real>(fs)) / fs;
        const Complex delay = std::polar(1.L, angle);
        const Complex denominator = evaluate(a, delay);
        require(std::abs(denominator) > std::numeric_limits<Real>::min(),
                "Frequency response denominator is unresolved at the requested frequency.");
        const Complex h = evaluate(b, delay) / denominator;
        result.emplace_back(finite(h.real()), finite(h.imag()));
    }
    return result;
}

std::vector<double> impulseResponse(std::span<const double> b, std::span<const double> a,
                                    std::size_t count, const Budget& budget) {
    require(count > 0 && count <= maxSamples, "Impulse response sample count exceeds the limit.");
    std::vector<double> impulse(count);
    impulse[0] = 1;
    return filter(b, a, impulse, 1, {}, budget).values;
}

std::vector<double> resample(std::span<const double> values, std::size_t components,
                             std::size_t up, std::size_t down, std::size_t halfWidth,
                             const Budget& budget) {
    const std::size_t n = validateSignal(values, components);
    require(up >= 1 && up <= 4096 && down >= 1 && down <= 4096,
            "Resampling factors must lie in 1..4096.");
    require(halfWidth >= 2 && halfWidth <= 64, "Resampling half-width must lie in 2..64.");
    const auto gcd = std::gcd(up, down);
    up /= gcd;
    down /= gcd;
    Work work(budget);
    if (up == down) {
        work.spend(values.size());
        return {values.begin(), values.end()};
    }
    const std::size_t count = (n * up + down - 1) / down;
    require(count <= maxSamples && count <= maxCoordinates / components,
            "Resampled signal exceeds the sample or coordinate limit.");
    const Real cutoff = std::min(1.L, static_cast<Real>(up) / down);
    const Real radius = halfWidth / cutoff;
    std::vector<double> result(count * components);
    std::vector<Real> sums(components);
    for (std::size_t i = 0; i < count; ++i) {
        const Real t = static_cast<Real>(i) * down / up;
        const auto first = static_cast<std::ptrdiff_t>(std::ceil(t - radius));
        const auto last = static_cast<std::ptrdiff_t>(std::floor(t + radius));
        work.spend(static_cast<std::size_t>(last - first + 1) * components);
        std::fill(sums.begin(), sums.end(), 0);
        Real totalWeight = 0;
        for (auto j = first; j <= last; ++j) {
            const Real distance = t - j;
            const Real weight = cutoff * sinc(cutoff * distance) *
                                (0.5L + 0.5L * std::cos(pi * distance / radius));
            const auto index = reflectedIndex(j, n);
            totalWeight += weight;
            for (std::size_t c = 0; c < components; ++c)
                sums[c] += weight * values[index * components + c];
        }
        require(std::isfinite(totalWeight) && std::abs(totalWeight) > 1e-12L,
                "Resampling kernel normalization is unresolved.");
        for (std::size_t c = 0; c < components; ++c)
            result[i * components + c] = finite(sums[c] / totalWeight);
    }
    return result;
}

} // namespace penta::signal::filters
