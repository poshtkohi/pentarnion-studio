// Standalone high-precision generator for the elliptic quaternion benchmark.
// Usage: generate-elliptic-reference [elliptic-reference.csv]
#include <boost/math/constants/constants.hpp>
#include <boost/math/quadrature/gauss.hpp>
#include <boost/math/special_functions/ellint_1.hpp>
#include <boost/math/special_functions/ellint_2.hpp>
#include <boost/math/special_functions/jacobi_elliptic.hpp>
#include <boost/multiprecision/cpp_dec_float.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {
using Real = boost::multiprecision::number<boost::multiprecision::cpp_dec_float<70>,
                                           boost::multiprecision::et_off>;
using Quaternion = std::array<Real, 4>;

const Real a = (1 - sqrt(Real(26))) / 25;
const Real b = Real(1) / 8;
const Real c = (1 + sqrt(Real(26))) / 25;
const Real L = c - a;
const Real d = c - b;
const Real m = d / L;
const Real modulus = sqrt(m);  // Boost.Math takes k, with m = k^2.
const Real omega = sqrt(50 * L);
const Real fullAngle = 2 * boost::math::constants::pi<Real>();
const Real period = 4 * (a * boost::math::ellint_1(modulus) +
                         L * boost::math::ellint_2(modulus)) / omega;
constexpr unsigned intervals = 240;

struct Phase {
    Real s, cosine, n, r;
};

Phase phase(const Real& phi) {
    if (phi == 0 || phi == fullAngle) return {0, 1, 1, c};
    const Real s = sin(phi);
    return {s, cos(phi), sqrt(1 - m * s * s), c - d * s * s};
}

Real timeAt(const Real& phi) {
    // v = F(phi,k), epsilon(v|m) = E(phi,k), with unwrapped amplitude phi.
    return (a * boost::math::ellint_1(modulus, phi) +
            L * boost::math::ellint_2(modulus, phi)) / omega;
}

Real amplitudeAt(const Real& t) {
    if (t == 0) return 0;
    if (t == period) return fullAngle;
    if (t < 0 || t > period) throw std::runtime_error("Time is outside the reference period.");
    Real low = 0;
    Real high = fullAngle;
    Real phi = fullAngle * t / period;
    for (unsigned iteration = 0; iteration < 260; ++iteration) {
        const Real error = timeAt(phi) - t;
        if (abs(error) < Real("1e-59")) return phi;
        // dt/dv = r/omega and dv/dphi = 1/dn.
        const auto p = phase(phi);
        if (error < 0) low = phi;
        else high = phi;
        const Real next = phi - error * omega * p.n / p.r;
        phi = (low < next && next < high) ? next : (low + high) / 2;
    }
    throw std::runtime_error("Bracketed elliptic time inversion failed.");
}

Quaternion reference(const Phase& p) {
    return {1 - (Real(5) / 2) * sqrt(d * L) * p.s * p.n / p.r,
            sqrt(2 * d) * (1 + p.r) * p.cosine / p.r,
            -d * sqrt(2 * L) * p.s * p.cosine * p.n / p.r,
            (3 * p.r - 1) / (10 * p.r)};
}

Quaternion analyticDerivative(const Phase& p) {
    // Jacobi identities differentiate with respect to v.
    const auto& [s, cosine, n, r] = p;
    const Real ds = cosine * n;
    const Real dc = -s * n;
    const Real dn = -m * s * cosine;
    const Real dr = -2 * d * s * ds;
    const Real g0 = -(Real(5) / 2) * sqrt(d * L);
    const Real g1 = sqrt(2 * d);
    const Real g2 = -d * sqrt(2 * L);
    const Quaternion numerator{g0 * s * n, g1 * (1 + r) * cosine,
                               g2 * s * cosine * n, (3 * r - 1) / 10};
    Quaternion dq{g0 * (ds * n + s * dn), g1 * (dr * cosine + (1 + r) * dc),
                  g2 * (ds * cosine * n + s * dc * n + s * cosine * dn), 3 * dr / 10};
    for (unsigned j = 0; j < 4; ++j)
        dq[j] = omega / r * (dq[j] - numerator[j] * dr / r) / r;
    return dq;
}

Quaternion multiply(const Quaternion& left, const Quaternion& right) {
    const auto& [w, x, y, z] = left;
    const auto& [W, X, Y, Z] = right;
    return {w * W - x * X - y * Y - z * Z,
            w * X + x * W + y * Z - z * Y,
            w * Y - x * Z + y * W + z * X,
            w * Z + x * Y - y * X + z * W};
}

Quaternion vectorField(const Quaternion& q) {
    const Quaternion square = multiply(q, q);
    const Quaternion cube = multiply(square, q);
    const Quaternion constTerm{0, -24, -10, 0};
    const Quaternion linear = multiply({0, 26, 0, 0}, q);
    const Quaternion quadratic = multiply({0, -3, 0, 0}, square);
    const Quaternion cubic = multiply({0, 1, 0, 0}, cube);
    Quaternion value{};
    for (unsigned j = 0; j < 4; ++j)
        value[j] = constTerm[j] + linear[j] + quadratic[j] + cubic[j];
    return value;
}

Real normDifference(const Quaternion& left, const Quaternion& right) {
    Real squareNorm = 0;
    for (unsigned j = 0; j < 4; ++j) {
        const Real difference = left[j] - right[j];
        squareNorm += difference * difference;
    }
    return sqrt(squareNorm);
}

Real quadratureTime(const Real& phi) {
    // Independently integrate dt/dphi = r/(omega*dn) on eight panels.
    Real result = 0;
    for (unsigned j = 0; j < 8; ++j) {
        result += boost::math::quadrature::gauss<Real, 30>::integrate([](const Real& angle) {
            const auto p = phase(angle);
            return Real(p.r / (omega * p.n));
        }, phi * j / 8, phi * (j + 1) / 8);
    }
    return result;
}

std::string decimal(const Real& value) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::scientific << std::setprecision(24) << value;
    return out.str();
}

Real binary64Value(const std::string& text) {
    double value = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec != std::errc() || result.ptr != text.data() + text.size())
        throw std::runtime_error("A CSV value cannot be read in binary64.");
    if (value == 0) return 0;
    int exponent = 0;
    const double fraction = std::frexp(std::abs(value), &exponent);
    const auto mantissa = static_cast<std::uint64_t>(std::ldexp(fraction, 53));
    const Real exact = ldexp(Real(mantissa), exponent - 53);
    return value < 0 ? -exact : exact;
}

struct Diagnostics {
    Real timeResidual = 0;
    Real derivativeResidual = 0;
    Real quadratureResidual = 0;
    Real jacobiResidual = 0;
    Real timeRounding = 0;
    Real roundedStateError = 0;
};

Diagnostics makeTable(std::ostream& out) {
    Diagnostics checks;
    Real lastTime = -1;
    for (unsigned sample = 0; sample <= intervals; ++sample) {
        const Real t = sample == intervals ? period : period * sample / intervals;
        const Real phi = amplitudeAt(t);
        const auto p = phase(phi);
        const auto q = reference(p);
        checks.timeResidual = std::max(checks.timeResidual, abs(timeAt(phi) - t));
        checks.derivativeResidual = std::max(checks.derivativeResidual,
                                             normDifference(analyticDerivative(p), vectorField(q)));
        checks.quadratureResidual = std::max(checks.quadratureResidual, abs(quadratureTime(phi) - t));
        Real cn, dn;
        const Real v = boost::math::ellint_1(modulus, phi);
        const Real sn = boost::math::jacobi_elliptic(modulus, v, &cn, &dn);
        checks.jacobiResidual = std::max({checks.jacobiResidual, abs(sn - p.s),
                                         abs(cn - p.cosine), abs(dn - p.n)});

        const auto timeText = decimal(t);
        const Real roundTime = binary64Value(timeText);
        if (!(lastTime < roundTime)) throw std::runtime_error("CSV time samples are not increasing.");
        lastTime = roundTime;
        checks.timeRounding = std::max(checks.timeRounding, abs(roundTime - t));
        const Real shifted = roundTime > period ? roundTime - period : roundTime;
        const auto adjustedReference = reference(phase(amplitudeAt(shifted)));
        Quaternion roundState{};
        out << timeText;
        for (unsigned j = 0; j < 4; ++j) {
            const auto stateText = decimal(q[j]);
            out << ',' << stateText;
            roundState[j] = binary64Value(stateText);
        }
        out << '\n';
        checks.roundedStateError = std::max(checks.roundedStateError,
                                           normDifference(roundState, adjustedReference));
    }
    return checks;
}
}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc > 2) throw std::runtime_error("Usage: generate-elliptic-reference [output.csv]");
        std::ostringstream csv;
        const Diagnostics checks = makeTable(csv);
        std::cout << std::setprecision(25)
                  << "Reference period: " << period << '\n'
                  << "Maximum physical time inversion residual: " << checks.timeResidual << '\n'
                  << "Maximum Hamilton derivative residual: " << checks.derivativeResidual << '\n'
                  << "Maximum independent quadrature time residual: " << checks.quadratureResidual << '\n'
                  << "Maximum unwrapped Jacobi phase residual: " << checks.jacobiResidual << '\n'
                  << "Maximum binary64 time rounding: " << checks.timeRounding << '\n'
                  << "Maximum binary64 reference error at stored time: " << checks.roundedStateError << '\n';
        if (checks.timeResidual > Real("1e-56") || checks.derivativeResidual > Real("1e-56") ||
            checks.quadratureResidual > Real("1e-43") || checks.jacobiResidual > Real("1e-13") ||
            checks.roundedStateError > Real("1e-13"))
            throw std::runtime_error("The elliptic reference exceeded a verification threshold.");
        std::ofstream output(argc == 2 ? argv[1] : "elliptic-reference.csv", std::ios::binary);
        output.exceptions(std::ios::badbit | std::ios::failbit);
        output << csv.str();
        output.close();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
