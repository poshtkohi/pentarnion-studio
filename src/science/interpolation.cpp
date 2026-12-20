#include "interpolation.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <cmath>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <string>
#include <utility>

namespace penta::interpolation {
namespace {

using Wide = long double;
constexpr std::size_t maxElements = 8000000;
constexpr std::size_t maxDimensions = 16;

enum class Method { Linear, Nearest, Spline, Natural, Periodic, Pchip, Akima, Makima, IDW, RBF };
enum class Boundary { Error, Extrap, Clamp, Periodic };

Method methodOf(std::string_view method) {
    if (method == "linear") return Method::Linear;
    if (method == "nearest") return Method::Nearest;
    if (method == "spline" || method == "cubic") return Method::Spline;
    if (method == "natural" || method == "natural_spline") return Method::Natural;
    if (method == "periodic" || method == "periodic_cubic") return Method::Periodic;
    if (method == "pchip") return Method::Pchip;
    if (method == "akima") return Method::Akima;
    if (method == "makima") return Method::Makima;
    if (method == "idw") return Method::IDW;
    if (method == "rbf") return Method::RBF;
    throw std::invalid_argument("Unknown interpolation method: " + std::string(method));
}

Boundary boundaryOf(std::string_view boundary) {
    if (boundary == "error") return Boundary::Error;
    if (boundary == "extrap" || boundary == "extrapolate") return Boundary::Extrap;
    if (boundary == "clamp") return Boundary::Clamp;
    if (boundary == "periodic") return Boundary::Periodic;
    throw std::invalid_argument("Unknown interpolation boundary policy: " + std::string(boundary));
}

void checkAxisMethod(Method method, Boundary boundary) {
    if (method == Method::IDW || method == Method::RBF)
        throw std::invalid_argument("This interpolation method requires scattered sample points");
    if (boundary == Boundary::Periodic && method != Method::Periodic)
        throw std::invalid_argument("Periodic boundaries require periodic cubic interpolation");
}

std::size_t checkedProduct(std::size_t a, std::size_t b) {
    if (a != 0 && b > maxElements / a)
        throw std::length_error("Interpolation array exceeds the element limit");
    return a * b;
}

class Budget {
public:
    explicit Budget(const Options& options) : options_(options), remaining_(options.maxWork) {}

    void take(std::size_t work) {
        if (work > remaining_)
            throw std::length_error("Interpolation work limit exceeded");
        remaining_ -= work;
        if (options_.charge && work != 0) options_.charge(work);
    }

private:
    const Options& options_;
    std::size_t remaining_;
};

void checkFinite(std::span<const double> values, Budget& budget) {
    if (values.size() > maxElements)
        throw std::length_error("Interpolation array exceeds the element limit");
    budget.take(values.size());
    for (double value : values)
        if (!std::isfinite(value))
            throw std::invalid_argument("Interpolation requires finite coordinates and samples");
}

double resultValue(Wide value) {
    if (!std::isfinite(value) || std::abs(value) > std::numeric_limits<double>::max())
        throw std::overflow_error("Interpolation produced a nonfinite result");
    return static_cast<double>(value);
}

struct Axis {
    std::vector<Wide> x;
    bool reversed = false;

    std::size_t originalIndex(std::size_t i) const {
        return reversed ? x.size() - 1 - i : i;
    }
};

Axis makeAxis(std::span<const double> input, Method method, Budget& budget) {
    checkFinite(input, budget);
    if (input.empty())
        throw std::invalid_argument("An interpolation axis cannot be empty");
    Axis axis;
    axis.x.assign(input.begin(), input.end());
    axis.reversed = input.size() > 1 && input.front() > input.back();
    if (axis.reversed)
        std::reverse(axis.x.begin(), axis.x.end());
    for (std::size_t i = 1; i < axis.x.size(); ++i) {
        if (!(axis.x[i] > axis.x[i - 1]))
            throw std::invalid_argument("Interpolation axes must be strictly monotone");
        if (!std::isfinite(axis.x[i] - axis.x[i - 1]))
            throw std::overflow_error("Interpolation axis spacing is too large");
    }
    if (method == Method::Periodic && axis.x.size() < 4)
        throw std::invalid_argument("Periodic cubic interpolation requires at least four knots including the repeated endpoint");
    return axis;
}

struct Interval {
    std::size_t left;
    std::size_t right;
    Wide t;
};

Interval interval(const Axis& axis, Wide q, Boundary boundary) {
    const auto& x = axis.x;
    if (boundary == Boundary::Periodic && (q < x.front() || q > x.back())) {
        const Wide period = x.back() - x.front();
        Wide offset = std::fmod(q - x.front(), period);
        if (offset < 0) offset += period;
        q = x.front() + offset;
        if (!std::isfinite(q))
            throw std::overflow_error("Periodic interpolation coordinate is too large");
    }
    if (q < x.front() || q > x.back()) {
        if (boundary == Boundary::Error)
            throw std::domain_error("Interpolation query lies outside the sample axis");
        if (boundary == Boundary::Clamp)
            q = std::clamp(q, x.front(), x.back());
    }
    if (x.size() == 1 || q == x.front()) return {0, 0, 0};
    if (q == x.back()) return {x.size() - 1, x.size() - 1, 0};
    auto it = std::lower_bound(x.begin(), x.end(), q);
    if (it != x.end() && *it == q) {
        const std::size_t i = static_cast<std::size_t>(it - x.begin());
        return {i, i, 0};
    }
    const std::size_t right = it == x.begin() ? 1 :
                              it == x.end() ? x.size() - 1 :
                              static_cast<std::size_t>(it - x.begin());
    return {right - 1, right, (q - x[right - 1]) / (x[right] - x[right - 1])};
}

std::vector<Wide> tridiagonal(
    const std::vector<Wide>& lower, const std::vector<Wide>& diagonal,
    const std::vector<Wide>& upper, std::vector<Wide> rhs) {
    std::vector<Wide> d = diagonal;
    for (std::size_t i = 1; i < d.size(); ++i) {
        if (d[i - 1] == 0 || !std::isfinite(d[i - 1]))
            throw std::runtime_error("Singular cubic spline system");
        Wide factor = lower[i] / d[i - 1];
        d[i] -= factor * upper[i - 1];
        rhs[i] -= factor * rhs[i - 1];
    }
    for (std::size_t i = d.size(); i-- > 0;) {
        if (d[i] == 0 || !std::isfinite(d[i]))
            throw std::runtime_error("Singular cubic spline system");
        if (i + 1 < d.size()) rhs[i] -= upper[i] * rhs[i + 1];
        rhs[i] /= d[i];
    }
    return rhs;
}

std::vector<Wide> splineSlopes(
    const std::vector<Wide>& h, const std::vector<Wide>& d, Method method) {
    const std::size_t n = h.size() + 1;
    if (n == 2) return {d.front(), d.front()};
    std::vector<Wide> m(n, 0);

    if (method == Method::Periodic) {
        const std::size_t count = n - 1;
        std::vector<Wide> lower(count), diag(count), upper(count), rhs(count);
        for (std::size_t i = 0; i < count; ++i) {
            const std::size_t prev = i == 0 ? count - 1 : i - 1;
            if (i != 0) lower[i] = h[prev];
            if (i + 1 < count) upper[i] = h[i];
            diag[i] = 2 * (h[prev] + h[i]);
            rhs[i] = 6 * (d[i] - d[prev]);
        }

        // Reduce the cyclic tridiagonal system to two ordinary solves.
        const Wide corner = h.back();
        const Wide gamma = -diag.front();
        diag.front() -= gamma;
        diag.back() -= corner * corner / gamma;
        auto u = std::vector<Wide>(count, 0);
        u.front() = gamma;
        u.back() = corner;
        auto result = tridiagonal(lower, diag, upper, rhs);
        const auto z = tridiagonal(lower, diag, upper, u);
        const Wide denom = 1 + z.front() + corner * z.back() / gamma;
        if (denom == 0 || !std::isfinite(denom))
            throw std::runtime_error("Singular periodic spline system");
        const Wide factor = (result.front() + corner * result.back() / gamma) / denom;
        for (std::size_t i = 0; i < count; ++i)
            m[i] = result[i] - factor * z[i];
        m.back() = m.front();
    } else if (method == Method::Spline && n == 3) {
        // With three knots the not-a-knot interpolant is a single parabola.
        std::fill(m.begin(), m.end(), 2 * (d[1] - d[0]) / (h[0] + h[1]));
    } else {
        const std::size_t count = n - 2;
        std::vector<Wide> lower(count), diag(count), upper(count), rhs(count);
        for (std::size_t j = 0; j < count; ++j) {
            const std::size_t i = j + 1;
            if (j != 0) lower[j] = h[i - 1];
            if (j + 1 < count) upper[j] = h[i];
            diag[j] = 2 * (h[i - 1] + h[i]);
            rhs[j] = 6 * (d[i] - d[i - 1]);
        }
        if (method == Method::Spline) {
            // Eliminate endpoint second derivatives with the not-a-knot
            // requirement of equal third derivatives across the first and
            // last interior knots.
            diag.front() += h[0] * (h[0] + h[1]) / h[1];
            upper.front() -= h[0] * h[0] / h[1];
            const Wide a = h[n - 3], b = h[n - 2];
            diag.back() += b * (a + b) / a;
            lower.back() -= b * b / a;
        }
        const auto interior = tridiagonal(lower, diag, upper, rhs);
        std::copy(interior.begin(), interior.end(), m.begin() + 1);
        if (method == Method::Spline) {
            m.front() = ((h[0] + h[1]) * m[1] - h[0] * m[2]) / h[1];
            const Wide a = h[n - 3], b = h[n - 2];
            m.back() = ((a + b) * m[n - 2] - b * m[n - 3]) / a;
        }
    }

    std::vector<Wide> slopes(n);
    for (std::size_t i = 0; i + 1 < n; ++i)
        slopes[i] = d[i] - h[i] * (2 * m[i] + m[i + 1]) / 6;
    slopes.back() = method == Method::Periodic ? slopes.front() :
        d.back() + h.back() * (m[n - 2] + 2 * m.back()) / 6;
    return slopes;
}

bool sameSign(Wide a, Wide b) {
    return (a > 0 && b > 0) || (a < 0 && b < 0);
}

Wide pchipEnd(Wide h0, Wide h1, Wide d0, Wide d1) {
    const Wide slope = ((2 * h0 + h1) * d0 - h0 * d1) / (h0 + h1);
    if (!sameSign(slope, d0)) return 0;
    if (!sameSign(d0, d1) && std::abs(slope) > 3 * std::abs(d0))
        return 3 * d0;
    return slope;
}

std::vector<Wide> pchipSlopes(const std::vector<Wide>& h, const std::vector<Wide>& d) {
    const std::size_t n = h.size() + 1;
    if (n == 2) return {d.front(), d.front()};
    std::vector<Wide> result(n, 0);
    result.front() = pchipEnd(h[0], h[1], d[0], d[1]);
    result.back() = pchipEnd(h[n - 2], h[n - 3], d[n - 2], d[n - 3]);
    for (std::size_t i = 1; i + 1 < n; ++i) {
        if (sameSign(d[i - 1], d[i])) {
            const Wide a = 2 * h[i] + h[i - 1], b = h[i] + 2 * h[i - 1];
            result[i] = 1 / ((a / (a + b)) / d[i - 1] + (b / (a + b)) / d[i]);
        }
    }
    return result;
}

std::vector<Wide> akimaSlopes(const std::vector<Wide>& d, bool modified) {
    const std::size_t n = d.size() + 1;
    if (n == 2) return {d.front(), d.front()};
    std::vector<Wide> ext(n + 3);
    std::copy(d.begin(), d.end(), ext.begin() + 2);
    ext[1] = 2 * ext[2] - ext[3];
    ext[0] = 2 * ext[1] - ext[2];
    ext[n + 1] = 2 * ext[n] - ext[n - 1];
    ext[n + 2] = 2 * ext[n + 1] - ext[n];

    std::vector<Wide> slopes(n);
    for (std::size_t i = 0; i < n; ++i) {
        Wide a = std::abs(ext[i + 3] - ext[i + 2]);
        Wide b = std::abs(ext[i + 1] - ext[i]);
        if (modified) {
            a += std::abs(ext[i + 3] + ext[i + 2]) / 2;
            b += std::abs(ext[i + 1] + ext[i]) / 2;
        }
        slopes[i] = a + b == 0 ? (ext[i + 1] + ext[i + 2]) / 2 :
            (a / (a + b)) * ext[i + 1] + (b / (a + b)) * ext[i + 2];
    }
    return slopes;
}

std::vector<Wide> slopesFor(const Axis& axis, const std::vector<Wide>& y, Method method) {
    if (y.size() == 1) return {0};
    std::vector<Wide> h(y.size() - 1), d(y.size() - 1);
    for (std::size_t i = 0; i < h.size(); ++i) {
        h[i] = axis.x[i + 1] - axis.x[i];
        d[i] = (y[i + 1] - y[i]) / h[i];
    }
    if (method == Method::Pchip) return pchipSlopes(h, d);
    if (method == Method::Akima || method == Method::Makima)
        return akimaSlopes(d, method == Method::Makima);
    return splineSlopes(h, d, method);
}

Wide hermite(Wide y0, Wide y1, Wide slope0, Wide slope1, Wide h, Wide t) {
    const Wide delta = y1 - y0;
    const Wide a = h * slope0;
    const Wide b = 3 * delta - h * (2 * slope0 + slope1);
    const Wide c = -2 * delta + h * (slope0 + slope1);
    return y0 + t * (a + t * (b + t * c));
}

bool periodicEqual(Wide a, Wide b) {
    // Permit conventional rounded evaluations such as sin(2*pi).
    const Wide scale = std::max({Wide(1), std::abs(a), std::abs(b)});
    return std::abs(a - b) <= 32 * std::numeric_limits<double>::epsilon() * scale;
}

std::vector<double> interpolateAxis(
    const Axis& axis, std::span<const double> samples, std::size_t components,
    std::span<const double> queries, Method method, Boundary boundary, Budget& budget) {
    const std::size_t n = axis.x.size();
    if (samples.size() != checkedProduct(n, components))
        throw std::invalid_argument("Sample count must match interpolation axis");
    std::vector<double> out(checkedProduct(queries.size(), components));
    std::vector<Interval> brackets;
    brackets.reserve(queries.size());
    for (double query : queries) {
        budget.take(1);
        brackets.push_back(interval(axis, query, boundary));
    }
    if (method == Method::Linear || method == Method::Nearest) {
        for (std::size_t q = 0; q < queries.size(); ++q) {
            budget.take(components);
            const auto bracket = brackets[q];
            const auto left = axis.originalIndex(bracket.left);
            const auto right = axis.originalIndex(bracket.right);
            for (std::size_t c = 0; c < components; ++c) {
                const Wide a = samples[left * components + c];
                const Wide b = samples[right * components + c];
                if (method == Method::Nearest)
                    out[q * components + c] = static_cast<double>(bracket.t <= 0.5 ? a : b);
                else
                    out[q * components + c] = resultValue(a + bracket.t * (b - a));
            }
        }
        return out;
    }

    std::vector<Wide> y(n);
    for (std::size_t c = 0; c < components; ++c) {
        budget.take(n * 8);
        for (std::size_t i = 0; i < n; ++i)
            y[i] = samples[axis.originalIndex(i) * components + c];
        if (method == Method::Periodic) {
            if (!periodicEqual(y.front(), y.back()))
                throw std::invalid_argument("Periodic cubic interpolation requires matching endpoint samples");
            y.back() = y.front();
        }
        const auto slopes = slopesFor(axis, y, method);
        budget.take(queries.size());
        for (std::size_t q = 0; q < queries.size(); ++q) {
            const auto bracket = brackets[q];
            const auto i = bracket.left, j = bracket.right;
            Wide value = y[i];
            if (i != j) {
                const Wide h = axis.x[j] - axis.x[i];
                value = hermite(y[i], y[j], slopes[i], slopes[j], h, bracket.t);
            }
            out[q * components + c] = resultValue(value);
        }
    }
    return out;
}

void validateSamples(
    std::size_t count, std::size_t components, std::span<const double> samples, Budget& budget) {
    if (components == 0 || samples.size() != checkedProduct(count, components))
        throw std::invalid_argument("Interpolation sample count or component count is inconsistent");
    checkFinite(samples, budget);
}

void checkPeriodicGrid(
    const std::vector<Axis>& axes, std::span<const double> samples,
    std::size_t components, std::size_t count, Budget& budget) {
    std::size_t stride = 1;
    for (const auto& axis : axes) {
        const std::size_t axisSize = axis.x.size();
        const std::size_t block = stride * axisSize;
        for (std::size_t group = 0; group < count; group += block) {
            budget.take(stride * components);
            for (std::size_t offset = 0; offset < stride; ++offset) {
                const std::size_t i = (group + offset) * components;
                const std::size_t j = (group + offset + (axisSize - 1) * stride) * components;
                for (std::size_t c = 0; c < components; ++c)
                    if (!periodicEqual(samples[i + c], samples[j + c]))
                        throw std::invalid_argument("Periodic grid interpolation requires matching endpoint faces");
            }
        }
        stride = block;
    }
}

std::vector<double> linearGrid(
    const std::vector<Axis>& axes, std::span<const double> samples,
    std::size_t components, std::span<const double> queries,
    Method method, Boundary policy, Budget& budget) {
    struct Corner { std::size_t index; Wide weight; };
    const std::size_t dimensions = axes.size();
    std::vector<double> out(checkedProduct(queries.size() / dimensions, components));
    std::vector<Corner> corners;
    std::vector<Wide> sums(components);
    for (std::size_t q = 0; q < queries.size() / dimensions; ++q) {
        corners.assign(1, {0, 1});
        std::size_t stride = 1;
        for (std::size_t dim = 0; dim < dimensions; ++dim) {
            const Axis& axis = axes[dim];
            auto b = interval(axis, queries[q * dimensions + dim], policy);
            if (method == Method::Nearest) {
                b.left = b.t <= 0.5 ? b.left : b.right;
                b.right = b.left;
            }
            const std::size_t lo = axis.originalIndex(b.left) * stride;
            const std::size_t hi = axis.originalIndex(b.right) * stride;
            budget.take(corners.size());
            if (lo == hi) {
                for (auto& c : corners) c.index += lo;
            } else {
                const std::size_t oldSize = corners.size();
                corners.resize(oldSize * 2);
                for (std::size_t i = 0; i < oldSize; ++i) {
                    const Corner old = corners[i];
                    corners[i] = {old.index + lo, old.weight * (1 - b.t)};
                    corners[i + oldSize] = {old.index + hi, old.weight * b.t};
                }
            }
            stride *= axis.x.size();
        }
        budget.take(corners.size() * components);
        std::fill(sums.begin(), sums.end(), 0);
        for (const Corner& corner : corners) {
            for (std::size_t c = 0; c < components; ++c)
                sums[c] += corner.weight * samples[corner.index * components + c];
        }
        for (std::size_t c = 0; c < components; ++c)
            out[q * components + c] = resultValue(sums[c]);
    }
    return out;
}

std::vector<double> cubicGrid(
    const std::vector<Axis>& axes, std::span<const double> samples,
    std::size_t components, std::span<const double> queries,
    Method method, Boundary policy, Budget& budget) {
    const std::size_t dimensions = axes.size();
    std::vector<double> out(checkedProduct(queries.size() / dimensions, components));
    for (std::size_t q = 0; q < queries.size() / dimensions; ++q) {
        // Axis 1 varies fastest. Reduce a contiguous run on this axis to
        // one value, then repeat on the reduced grid for the next axis.
        std::span<const double> previous = samples;
        std::vector<double> reduced;
        for (std::size_t dim = 0; dim < dimensions; ++dim) {
            const auto& axis = axes[dim];
            const std::size_t lineSize = axis.x.size() * components;
            std::vector<double> next(previous.size() / axis.x.size());
            for (std::size_t offset = 0; offset < previous.size(); offset += lineSize) {
                auto result = interpolateAxis(axis, previous.subspan(offset, lineSize), components,
                    queries.subspan(q * dimensions + dim, 1), method, policy, budget);
                const std::size_t start = offset / axis.x.size();
                std::copy(result.begin(), result.end(), next.begin() + start);
            }
            reduced = std::move(next);
            previous = reduced;
        }
        std::copy(reduced.begin(), reduced.end(), out.begin() + q * components);
    }
    return out;
}

struct Scatter {
    std::span<const double> points;
    std::size_t dimensions;
    std::size_t count;
    Wide scale;
};

Scatter makeScatter(
    std::span<const double> points, std::size_t dimensions, Budget& budget) {
    if (dimensions == 0 || dimensions > maxDimensions || points.empty() || points.size() % dimensions != 0)
        throw std::invalid_argument("Scattered points must have one row per sample and 1 to 16 columns");
    checkFinite(points, budget);
    const std::size_t count = points.size() / dimensions;
    std::vector<std::size_t> sorted(count);
    std::iota(sorted.begin(), sorted.end(), 0);
    auto less = [&](std::size_t a, std::size_t b) {
        budget.take(dimensions);
        const auto first = points.subspan(a * dimensions, dimensions);
        const auto second = points.subspan(b * dimensions, dimensions);
        return std::lexicographical_compare(first.begin(), first.end(), second.begin(), second.end());
    };
    std::sort(sorted.begin(), sorted.end(), less);
    for (std::size_t i = 1; i < count; ++i) {
        auto a = points.subspan(sorted[i - 1] * dimensions, dimensions);
        auto b = points.subspan(sorted[i] * dimensions, dimensions);
        if (std::equal(a.begin(), a.end(), b.begin()))
            throw std::invalid_argument("Scattered interpolation requires distinct sample points");
    }
    Wide scale = 0;
    for (std::size_t j = 0; j < dimensions; ++j) {
        double low = points[j], high = low;
        for (std::size_t i = 1; i < count; ++i) {
            low = std::min(low, points[i * dimensions + j]);
            high = std::max(high, points[i * dimensions + j]);
        }
        scale = std::max(scale, Wide(high) - Wide(low));
    }
    if (!std::isfinite(scale))
        throw std::overflow_error("Scattered interpolation coordinate span is too large");
    if (scale == 0) scale = 1;
    return {points, dimensions, count, scale};
}

Wide distance(const Scatter& scatter, std::size_t index, std::span<const double> query) {
    Wide r = 0;
    for (std::size_t j = 0; j < scatter.dimensions; ++j) {
        const Wide delta = (Wide(scatter.points[index * scatter.dimensions + j]) - Wide(query[j])) / scatter.scale;
        r = std::hypot(r, delta);
    }
    if (!std::isfinite(r))
        throw std::overflow_error("Scattered interpolation distance is too large");
    return r;
}

using Point = std::array<Wide, 3>;
using Vertices = std::array<std::size_t, 4>;
using Facet = std::array<std::size_t, 3>;
using SmallMatrix = std::array<std::array<Wide, 4>, 3>;

Point difference(const Point& a, const Point& b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

Wide squaredNorm(const Point& v) {
    return v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
}

// The only systems here are 2x2 or 3x3. Form them from relative
// coordinates and solve with row pivoting; near-flat cells are rejected.
bool smallSolve(SmallMatrix a, std::size_t dim, Point& result) {
    Wide scale = 0;
    for (std::size_t i = 0; i < dim; ++i)
        for (std::size_t j = 0; j < dim; ++j)
            scale = std::max(scale, std::abs(a[i][j]));
    const Wide tolerance = 32 * std::numeric_limits<Wide>::epsilon() * scale;
    for (std::size_t i = 0; i < dim; ++i) {
        std::size_t pivot = i;
        for (std::size_t j = i + 1; j < dim; ++j)
            if (std::abs(a[j][i]) > std::abs(a[pivot][i])) pivot = j;
        if (std::abs(a[pivot][i]) <= tolerance) return false;
        std::swap(a[pivot], a[i]);
        for (std::size_t j = i + 1; j < dim; ++j) {
            const Wide factor = a[j][i] / a[i][i];
            for (std::size_t k = i; k <= dim; ++k)
                a[j][k] -= factor * a[i][k];
        }
    }
    result = {};
    for (std::size_t i = dim; i-- > 0;) {
        Wide value = a[i][dim];
        for (std::size_t j = i + 1; j < dim; ++j)
            value -= a[i][j] * result[j];
        result[i] = value / a[i][i];
        if (!std::isfinite(result[i])) return false;
    }
    return true;
}

struct Simplex {
    Vertices vertices{};
    Point center{};
    Wide radius2 = 0;
};

bool makeSimplex(const std::vector<Point>& points, std::size_t dim, Vertices vertices, Simplex& output) {
    SmallMatrix system{};
    const Point& origin = points[vertices[0]];
    for (std::size_t i = 0; i < dim; ++i) {
        const Point delta = difference(points[vertices[i + 1]], origin);
        for (std::size_t j = 0; j < dim; ++j)
            system[i][j] = 2 * delta[j];
        system[i][dim] = squaredNorm(delta);
    }
    Point center;
    if (!smallSolve(system, dim, center)) return false;
    output.vertices = vertices;
    output.radius2 = squaredNorm(center);
    for (std::size_t j = 0; j < dim; ++j)
        center[j] += origin[j];
    output.center = center;
    return std::isfinite(output.radius2);
}

Facet facetOf(const Simplex& cell, std::size_t dim, std::size_t dropped) {
    Facet facet{};
    for (std::size_t i = 0, j = 0; i <= dim; ++i)
        if (i != dropped) facet[j++] = cell.vertices[i];
    if (dim == 2) {
        if (facet[1] < facet[0]) std::swap(facet[0], facet[1]);
    } else {
        std::sort(facet.begin(), facet.end());
    }
    return facet;
}

bool barycentric(
    const std::vector<Point>& points, std::size_t dim, const Simplex& cell,
    const Point& query, std::array<Wide, 4>& weights) {
    SmallMatrix system{};
    const Point& origin = points[cell.vertices[0]];
    for (std::size_t i = 0; i < dim; ++i) {
        for (std::size_t j = 0; j < dim; ++j)
            system[i][j] = points[cell.vertices[j + 1]][i] - origin[i];
        system[i][dim] = query[i] - origin[i];
    }
    Point coordinate;
    if (!smallSolve(system, dim, coordinate)) return false;
    weights = {};
    weights[0] = 1;
    for (std::size_t i = 0; i < dim; ++i) {
        weights[i + 1] = coordinate[i];
        weights[0] -= coordinate[i];
    }
    return true;
}

struct NormalizedPoints {
    Point origin{};
    Wide scale;
    std::size_t dim;
    std::vector<Point> points;

    Point normalize(std::span<const double> raw) const {
        Point result{};
        for (std::size_t j = 0; j < dim; ++j)
            result[j] = (Wide(raw[j]) - origin[j]) / scale;
        return result;
    }
};

NormalizedPoints normalizedPoints(const Scatter& scatter) {
    NormalizedPoints geometry;
    geometry.dim = scatter.dimensions;
    geometry.scale = scatter.scale;
    for (std::size_t dim = 0; dim < scatter.dimensions; ++dim) {
        geometry.origin[dim] = scatter.points[dim];
        for (std::size_t i = 1; i < scatter.count; ++i)
            geometry.origin[dim] = std::min(geometry.origin[dim],
                Wide(scatter.points[i * scatter.dimensions + dim]));
    }
    geometry.points.reserve(scatter.count);
    for (std::size_t i = 0; i < scatter.count; ++i)
        geometry.points.push_back(geometry.normalize(
            scatter.points.subspan(i * scatter.dimensions, scatter.dimensions)));
    return geometry;
}

std::vector<Simplex> triangulate(
    const std::vector<Point>& input, std::size_t dim, Wide superRadius, Budget& budget) {
    auto points = input;
    const std::size_t count = input.size();
    Point corner{};
    for (std::size_t j = 0; j < dim; ++j) corner[j] = -superRadius;
    points.push_back(corner);
    for (std::size_t j = 0; j < dim; ++j) {
        auto next = corner;
        next[j] = (dim + 1) * superRadius;
        points.push_back(next);
    }
    Vertices super{};
    for (std::size_t j = 0; j <= dim; ++j) super[j] = count + j;
    Simplex initial;
    if (!makeSimplex(points, dim, super, initial))
        throw std::runtime_error("Cannot construct the initial Delaunay simplex");
    std::vector<Simplex> cells{initial};
    for (std::size_t i = 0; i < count; ++i) {
        // Bowyer-Watson insertion. The boundary of the cavity consists
        // exactly of facets belonging to one of the removed cells.
        std::map<Facet, unsigned> cavity;
        auto out = cells.begin();
        for (const auto& cell : cells) {
            budget.take((dim + 1) * (dim + 1));
            const Wide r2 = squaredNorm(difference(points[i], cell.center));
            const Wide tol = 128 * std::numeric_limits<Wide>::epsilon() *
                std::max(r2, cell.radius2);
            if (r2 <= cell.radius2 + tol) {
                for (std::size_t j = 0; j <= dim; ++j)
                    ++cavity[facetOf(cell, dim, j)];
            } else {
                *out++ = cell;
            }
        }
        if (cavity.empty())
            throw std::runtime_error("Cannot insert a point into the Delaunay triangulation");
        cells.erase(out, cells.end());
        for (const auto& [facet, uses] : cavity) {
            if (uses != 1) continue;
            budget.take(2 * dim * dim * dim);
            Vertices vertices{};
            std::copy_n(facet.begin(), dim, vertices.begin());
            vertices[dim] = i;
            Simplex cell;
            if (makeSimplex(points, dim, vertices, cell))
                cells.push_back(cell);
        }
        if (cells.size() > 100000)
            throw std::length_error("Scattered Delaunay triangulation exceeds the simplex limit");
    }
    cells.erase(std::remove_if(cells.begin(), cells.end(), [&](const Simplex& cell) {
        return std::any_of(cell.vertices.begin(), cell.vertices.begin() + dim + 1,
            [&](std::size_t i) { return i >= count; });
    }), cells.end());
    return cells;
}

// Finite super-simplices can suppress hull cells for data near degeneracy.
// Check that every sample is represented and each boundary facet supports
// the entire sample set. Retry with a larger enclosing simplex if needed.
bool completeTriangulation(
    const std::vector<Point>& points, std::size_t dim, const std::vector<Simplex>& cells, Budget& budget) {
    if (cells.empty()) return false;
    std::vector<bool> used(points.size(), false);
    std::map<Facet, std::pair<unsigned, std::pair<std::size_t, std::size_t>>> facets;
    for (std::size_t i = 0; i < cells.size(); ++i) {
        for (std::size_t j = 0; j <= dim; ++j) {
            budget.take(dim + 1);
            used[cells[i].vertices[j]] = true;
            auto& item = facets[facetOf(cells[i], dim, j)];
            ++item.first;
            item.second = {i, j};
        }
    }
    if (std::find(used.begin(), used.end(), false) != used.end()) return false;
    for (const auto& [facet, item] : facets) {
        if (item.first == 2) continue;
        if (item.first != 1) return false;
        const auto [index, dropped] = item.second;
        const Simplex& cell = cells[index];
        for (const auto& point : points) {
            budget.take(2 * dim * dim * dim);
            std::array<Wide, 4> weights;
            if (!barycentric(points, dim, cell, point, weights) || weights[dropped] < -1e-10L)
                return false;
        }
    }
    return true;
}

std::vector<double> linearScattered(
    const Scatter& scatter, std::span<const double> samples, std::size_t components,
    std::span<const double> queries, std::string_view boundary, Budget& budget) {
    const auto dim = scatter.dimensions;
    if (dim != 2 && dim != 3)
        throw std::invalid_argument("Linear scattered interpolation requires 2D or 3D sample coordinates");
    if (boundary != "error" && boundary != "nearest")
        throw std::invalid_argument("Linear scattered interpolation supports error or nearest outside the convex hull");
    if (scatter.count < dim + 1)
        throw std::invalid_argument("Linear scattered interpolation needs at least dimension+1 independent points");
    if (scatter.count > 4096)
        throw std::length_error("Scattered Delaunay interpolation supports at most 4096 sample points");

    const auto geometry = normalizedPoints(scatter);
    std::vector<Simplex> cells;
    bool complete = false;
    for (const Wide radius : {64.L, 4096.L, 262144.L}) {
        cells = triangulate(geometry.points, dim, radius, budget);
        if (completeTriangulation(geometry.points, dim, cells, budget)) {
            complete = true;
            break;
        }
    }
    if (!complete)
        throw std::invalid_argument("Scattered points are rank deficient or too ill-conditioned to triangulate");

    const std::size_t queryCount = queries.size() / dim;
    std::vector<double> results(checkedProduct(queryCount, components));
    for (std::size_t q = 0; q < queryCount; ++q) {
        const auto raw = queries.subspan(q * dim, dim);
        const Point query = geometry.normalize(raw);
        const Simplex* inside = nullptr;
        std::array<Wide, 4> weights{};
        for (const auto& cell : cells) {
            budget.take(2 * dim * dim * dim);
            if (barycentric(geometry.points, dim, cell, query, weights) &&
                std::all_of(weights.begin(), weights.begin() + dim + 1,
                    [](Wide w) { return w >= -1e-12L && w <= 1 + 1e-12L; })) {
                inside = &cell;
                break;
            }
        }
        if (inside) {
            // Repair only tiny boundary roundoff. Normalization preserves
            // constants exactly on faces and edges of neighboring cells.
            Wide total = 0;
            for (std::size_t j = 0; j <= dim; ++j) {
                weights[j] = std::clamp(weights[j], Wide(0), Wide(1));
                total += weights[j];
            }
            budget.take((dim + 1) * components);
            for (std::size_t c = 0; c < components; ++c) {
                Wide value = 0;
                for (std::size_t j = 0; j <= dim; ++j)
                    value += (weights[j] / total) * samples[inside->vertices[j] * components + c];
                results[q * components + c] = resultValue(value);
            }
        } else {
            if (boundary != "nearest")
                throw std::domain_error("Linear scattered interpolation query lies outside the convex hull");
            budget.take(scatter.count * dim + components);
            Wide best = std::numeric_limits<Wide>::infinity();
            std::size_t nearest = 0;
            for (std::size_t i = 0; i < scatter.count; ++i) {
                const Wide r = distance(scatter, i, raw);
                if (r < best) {
                    nearest = i;
                    best = r;
                }
            }
            std::copy_n(samples.begin() + nearest * components, components, results.begin() + q * components);
        }
    }
    return results;
}

// Gaussian radial-basis interpolation with the shape radius in units of
// the largest coordinate span. Positive diagonal regularisation trades
// interpolation of the samples for a smoother approximation.
Wide radial(Wide r, double shape) {
    const Wide t = r / Wide(shape);
    return std::exp(-t * t);
}

std::vector<Wide> rbfWeights(
    const Scatter& scatter, std::span<const double> samples, std::size_t components,
    const Options& options, Budget& budget) {
    const std::size_t n = scatter.count;
    if (n > 512)
        throw std::invalid_argument("Dense radial-basis interpolation supports at most 512 sample points");
    if (!std::isfinite(options.shape) || options.shape <= 0 ||
        !std::isfinite(options.smoothing) || options.smoothing < 0)
        throw std::invalid_argument("RBF shape must be positive and smoothing nonnegative");
    std::vector<Wide> lower(n * n, 0);
    const Wide diagonal = 1 + Wide(options.smoothing);
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j <= i; ++j) {
            budget.take(j + scatter.dimensions + 1);
            Wide sum = i == j ? diagonal :
                radial(distance(scatter, i, scatter.points.subspan(j * scatter.dimensions, scatter.dimensions)),
                    options.shape);
            for (std::size_t k = 0; k < j; ++k)
                sum -= lower[i * n + k] * lower[j * n + k];
            if (i == j) {
                if (!std::isfinite(sum) || sum <= 32 * std::numeric_limits<Wide>::epsilon() * diagonal)
                    throw std::runtime_error("Ill-conditioned RBF system; decrease the shape radius or increase smoothing");
                lower[i * n + j] = std::sqrt(sum);
            } else {
                lower[i * n + j] = sum / lower[j * n + j];
            }
        }
    }
    std::vector<Wide> coefficients(samples.begin(), samples.end());
    for (std::size_t c = 0; c < components; ++c) {
        for (std::size_t i = 0; i < n; ++i) {
            budget.take(i + 1);
            Wide sum = coefficients[i * components + c];
            for (std::size_t j = 0; j < i; ++j)
                sum -= lower[i * n + j] * coefficients[j * components + c];
            coefficients[i * components + c] = sum / lower[i * n + i];
        }
        for (std::size_t i = n; i-- > 0;) {
            budget.take(n - i);
            Wide sum = coefficients[i * components + c];
            for (std::size_t j = i + 1; j < n; ++j)
                sum -= lower[j * n + i] * coefficients[j * components + c];
            coefficients[i * components + c] = sum / lower[i * n + i];
        }
    }
    return coefficients;
}

} // namespace

std::vector<double> interpolate1(
    std::span<const double> x, std::span<const double> samples,
    std::size_t components, std::span<const double> queries, const Options& options) {
    Budget budget(options);
    const Method method = methodOf(options.method);
    auto boundary = boundaryOf(options.boundary);
    checkAxisMethod(method, boundary);
    const Axis axis = makeAxis(x, method, budget);
    validateSamples(axis.x.size(), components, samples, budget);
    checkFinite(queries, budget);
    return interpolateAxis(axis, samples, components, queries, method, boundary, budget);
}

std::vector<double> interpolateGrid(
    const std::vector<std::vector<double>>& axes, std::span<const double> samples,
    std::size_t components, std::span<const double> queryRows, const Options& options) {
    Budget budget(options);
    const Method method = methodOf(options.method);
    const Boundary boundary = boundaryOf(options.boundary);
    checkAxisMethod(method, boundary);
    if (axes.empty() || axes.size() > maxDimensions || queryRows.size() % axes.size() != 0)
        throw std::invalid_argument("Grid interpolation needs 1 to 16 axes and one query coordinate per axis");
    std::vector<Axis> axisInfo;
    std::size_t count = 1;
    for (const auto& axis : axes) {
        axisInfo.push_back(makeAxis(axis, method, budget));
        count = checkedProduct(count, axis.size());
    }
    validateSamples(count, components, samples, budget);
    checkFinite(queryRows, budget);
    if (method == Method::Linear || method == Method::Nearest)
        return linearGrid(axisInfo, samples, components, queryRows, method, boundary, budget);
    if (method == Method::Periodic)
        checkPeriodicGrid(axisInfo, samples, components, count, budget);
    return cubicGrid(axisInfo, samples, components, queryRows, method, boundary, budget);
}

std::vector<double> interpolateScattered(
    std::span<const double> points, std::size_t dimensions,
    std::span<const double> samples, std::size_t components,
    std::span<const double> queryRows, const Options& options) {
    Budget budget(options);
    const Method method = methodOf(options.method);
    if (method != Method::Linear && method != Method::Nearest && method != Method::IDW && method != Method::RBF)
        throw std::invalid_argument("Scattered interpolation supports linear, nearest, idw and rbf methods");
    if (method != Method::Linear && options.boundary != "error")
        throw std::invalid_argument("Scattered nearest, IDW and RBF are globally defined and do not use a boundary policy");
    const Scatter scatter = makeScatter(points, dimensions, budget);
    validateSamples(scatter.count, components, samples, budget);
    checkFinite(queryRows, budget);
    if (queryRows.size() % dimensions != 0)
        throw std::invalid_argument("Scattered queries must have the same number of columns as sample points");
    if (method == Method::Linear)
        return linearScattered(scatter, samples, components, queryRows, options.boundary, budget);
    if (method == Method::IDW && (!std::isfinite(options.power) || options.power <= 0))
        throw std::invalid_argument("IDW power must be finite and positive");

    std::vector<Wide> coefficients;
    if (method == Method::RBF)
        coefficients = rbfWeights(scatter, samples, components, options, budget);
    const std::size_t queryCount = queryRows.size() / dimensions;
    std::vector<double> out(checkedProduct(queryCount, components));
    std::vector<Wide> distances(scatter.count), sum(components);
    for (std::size_t q = 0; q < queryCount; ++q) {
        const auto query = queryRows.subspan(q * dimensions, dimensions);
        budget.take(scatter.count * dimensions);
        std::size_t nearest = 0;
        for (std::size_t i = 0; i < scatter.count; ++i) {
            distances[i] = distance(scatter, i, query);
            if (distances[i] < distances[nearest]) nearest = i;
        }
        const Wide closest = distances[nearest];
        if (method == Method::Nearest ||
            (closest == 0 && (method != Method::RBF || options.smoothing == 0))) {
            budget.take(components);
            std::copy_n(samples.begin() + nearest * components, components, out.begin() + q * components);
            continue;
        }
        budget.take(scatter.count * components);
        std::fill(sum.begin(), sum.end(), 0);
        Wide total = 0;
        for (std::size_t i = 0; i < scatter.count; ++i) {
            const Wide weight = method == Method::IDW ?
                std::pow(closest / distances[i], Wide(options.power)) :
                radial(distances[i], options.shape);
            total += weight;
            for (std::size_t c = 0; c < components; ++c)
                sum[c] += weight * (method == Method::IDW ?
                    Wide(samples[i * components + c]) : coefficients[i * components + c]);
        }
        for (std::size_t c = 0; c < components; ++c)
            out[q * components + c] = resultValue(method == Method::IDW ? sum[c] / total : sum[c]);
    }
    return out;
}

} // namespace penta::interpolation

