#include "science/interpolation.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using penta::interpolation::Options;
using penta::interpolation::interpolate1;
using penta::interpolation::interpolateGrid;
using penta::interpolation::interpolateScattered;
using Vector = std::vector<double>;

int checks = 0;
void require(bool condition, const std::string& context) {
    ++checks;
    if (!condition) throw std::runtime_error(context);
}
void close(double observed, double expected, const std::string& context, double tolerance = 1e-10) {
    require(std::abs(observed - expected) <= tolerance * (1 + std::abs(expected)),
            context + ": observed " + std::to_string(observed) + ", expected " + std::to_string(expected));
}
template<class Callable> void rejects(Callable caseToCheck, const std::string& context) {
    bool rejected = false;
    try { caseToCheck(); } catch (const std::exception&) { rejected = true; }
    require(rejected, context);
}
Options use(std::string_view method, std::string_view boundary = "error") {
    Options result;
    result.method = method;
    result.boundary = boundary;
    return result;
}

void oneDimensional() {
    const Vector x{0, 1, 2, 4, 5};
    const Vector affine{1, 3, 5, 9, 11};
    const Vector queries{0, .3, 1, 1.7, 3.4, 5};
    for (const auto method : {"linear", "spline", "natural", "pchip", "akima", "makima"}) {
        const auto result = interpolate1(x, affine, 1, queries, use(method));
        for (std::size_t i = 0; i < queries.size(); ++i)
            close(result.at(i), 1 + 2 * queries[i], method);
    }
    const Vector reversedX(x.rbegin(), x.rend());
    const Vector reversedY(affine.rbegin(), affine.rend());
    const auto desc = interpolate1(reversedX, reversedY, 1, queries);
    for (std::size_t i = 0; i < queries.size(); ++i)
        close(desc.at(i), 1 + 2 * queries[i], "descending coordinates");
    const auto extrap = interpolate1(x, affine, 1, Vector{-1, 6}, use("linear", "extrap"));
    close(extrap.at(0), -1, "left extrapolation");
    close(extrap.at(1), 13, "right extrapolation");
    const auto clamp = interpolate1(x, affine, 1, Vector{-1, 6}, use("linear", "clamp"));
    close(clamp.at(0), 1, "left clamping");
    close(clamp.at(1), 11, "right clamping");
    const auto nearest = interpolate1(x, affine, 1, Vector{.1, 1.8, 4.8}, use("nearest"));
    close(nearest.at(0), 1, "nearest lower");
    close(nearest.at(1), 5, "nearest interior");
    close(nearest.at(2), 11, "nearest upper");

    Vector cubic;
    for (const auto node : x) cubic.push_back(node * node * node - 3 * node + 1);
    const auto cubicOutput = interpolate1(x, cubic, 1, queries, use("spline"));
    for (std::size_t i = 0; i < queries.size(); ++i) {
        const auto q = queries[i];
        close(cubicOutput.at(i), q * q * q - 3 * q + 1, "not-a-knot cubic");
    }

    const Vector monotone{0, 0, .1, 2, 2};
    Vector fine;
    for (int i = 0; i <= 100; ++i) fine.push_back(i / 20.0);
    const auto pchip = interpolate1(x, monotone, 1, fine, use("pchip"));
    for (std::size_t i = 1; i < fine.size(); ++i) {
        require(pchip[i] >= pchip[i - 1] - 1e-12, "monotone PCHIP");
        require(pchip[i] >= -1e-12 && pchip[i] <= 2 + 1e-12, "PCHIP range");
    }
    Vector phase, sine;
    for (int i = 0; i <= 16; ++i) {
        phase.push_back(i * std::numbers::pi / 8);
        sine.push_back(std::sin(phase.back()));
    }
    sine.back() = sine.front();
    const double t = .34;
    const auto periodic = interpolate1(phase, sine, 1,
        Vector{t, t + 2 * std::numbers::pi, t - 2 * std::numbers::pi},
        use("periodic", "periodic"));
    close(periodic.at(0), std::sin(t), "periodic sine approximation", 1e-4);
    close(periodic.at(1), periodic.at(0), "forward periodic wrap");
    close(periodic.at(2), periodic.at(0), "backward periodic wrap");

    Vector pairs;
    for (double v : x) {
        pairs.push_back(v);
        pairs.push_back(2 * v + 1);
    }
    const auto pairResult = interpolate1(x, pairs, 2, queries, use("spline"));
    for (std::size_t q = 0; q < queries.size(); ++q) {
        close(pairResult.at(2 * q), queries[q], "component 0");
        close(pairResult.at(2 * q + 1), 2 * queries[q] + 1, "component 1");
    }
    rejects([&] { interpolate1(x, affine, 1, Vector{6}); }, "default extrapolation rejection");
    rejects([&] { interpolate1(Vector{0, 1, 1}, Vector{1, 2, 3}, 1, Vector{1}); }, "duplicate abscissa");
    rejects([&] { interpolate1(Vector{0, 2, 1}, Vector{1, 2, 3}, 1, Vector{1}); }, "nonmonotone abscissae");
    rejects([&] { interpolate1(x, affine, 2, queries); }, "sample size mismatch");
    rejects([&] { interpolate1(x, affine, 1, Vector{std::numeric_limits<double>::infinity()}); },
        "nonfinite query");
    rejects([&] { interpolate1(x, affine, 1, queries, use("periodic", "periodic")); },
        "periodic endpoint mismatch");
    auto canceled = use("linear");
    canceled.charge = [](std::size_t) { throw std::runtime_error("canceled"); };
    rejects([&] { interpolate1(x, affine, 1, queries, canceled); }, "numeric work callback cancellation");
    rejects([&] { interpolate1(Vector{0, 1}, Vector{3, std::numeric_limits<double>::quiet_NaN()}, 1,
                 Vector{.5}); }, "nonfinite sample");
    auto limited = use("spline");
    limited.maxWork = 1;
    rejects([&] { interpolate1(x, affine, 1, queries, limited); }, "work limit");
}

void grids() {
    const std::vector<Vector> axes{{0, 1, 3}, {-1, 1, 2}};
    Vector values;
    for (double y : axes[1])
        for (double x : axes[0]) {
            values.push_back(3 * x - 2 * y);
            values.push_back(x + y + 1);
        }
    const Vector queries{.5, .5, 2.7, 1.8};
    const auto result = interpolateGrid(axes, values, 2, queries);
    for (std::size_t q = 0; q < queries.size(); q += 2) {
        close(result.at(q), 3 * queries[q] - 2 * queries[q + 1], "bilinear component 0");
        close(result.at(q + 1), queries[q] + queries[q + 1] + 1, "bilinear component 1");
    }
    const auto nearest = interpolateGrid(axes, values, 2, Vector{2.9, 1.9}, use("nearest"));
    close(nearest.at(0), 5, "grid nearest component 0");
    close(nearest.at(1), 6, "grid nearest component 1");
    const std::vector<Vector> reversed{{3, 1, 0}, {-1, 1, 2}};
    Vector reordered;
    for (double y : reversed[1])
        for (double x : reversed[0]) reordered.push_back(3 * x - 2 * y);
    const auto desc = interpolateGrid(reversed, reordered, 1, queries);
    for (std::size_t q = 0; q < desc.size(); ++q)
        close(desc[q], 3 * queries[2 * q] - 2 * queries[2 * q + 1], "descending grid");

    const std::vector<Vector> hyper(4, Vector{0, 1});
    Vector tensor;
    for (double w : hyper[3])
        for (double z : hyper[2])
            for (double y : hyper[1])
                for (double x : hyper[0]) tensor.push_back(x + 2 * y + 3 * z + 4 * w);
    const auto hyperResult = interpolateGrid(hyper, tensor, 1, Vector{.2, .3, .4, .5});
    close(hyperResult.at(0), 4, "4D multilinear interpolation");
    const std::vector<Vector> cubicAxes{{0, 1, 2, 3}, {-1, 0, 1, 2}};
    Vector cubicSamples;
    for (double y : cubicAxes[1])
        for (double x : cubicAxes[0]) cubicSamples.push_back(x*x*x - y*y*y);
    const auto cubic = interpolateGrid(cubicAxes, cubicSamples, 1, Vector{1.5, .5}, use("spline"));
    close(cubic.at(0), 3.25, "separable cubic grid");
    rejects([&] { interpolateGrid(axes, values, 2, Vector{.1}); }, "grid query shape");
    rejects([&] { interpolateGrid(axes, values, 2, Vector{10, 0}); }, "grid outside domain");
    rejects([&] { interpolateGrid(axes, values, 1, queries); }, "grid sample shape");
}

void scattered() {
    const Vector points{0, 0, 1, 0, 0, 1, 1, 1};
    const Vector values{0, 1, 1, 3, 2, 3, 3, 5};
    const auto hit = interpolateScattered(points, 2, values, 2, Vector{1, 0}, use("idw"));
    close(hit.at(0), 1, "scattered IDW exact first coefficient");
    close(hit.at(1), 3, "scattered IDW exact second coefficient");
    const auto centre = interpolateScattered(points, 2, values, 2, Vector{.5, .5}, use("idw"));
    close(centre.at(0), 1.5, "scattered symmetric IDW");
    close(centre.at(1), 3, "scattered symmetric IDW second coefficient");
    const auto nearest = interpolateScattered(points, 2, values, 2, Vector{.9, .1}, use("nearest"));
    close(nearest.at(0), 1, "scattered nearest");
    close(nearest.at(1), 3, "scattered nearest second coefficient");
    const auto linear = interpolateScattered(points, 2, values, 2, Vector{.3, .7, .7, .3}, use("linear"));
    close(linear.at(0), 1.7, "scattered affine first coefficient (square)");
    close(linear.at(1), 3, "scattered affine second coefficient (square)");
    close(linear.at(2), 1.3, "scattered affine across second triangle");
    close(linear.at(3), 3, "scattered affine second coefficient across second triangle");
    rejects([&] { interpolateScattered(points, 2, values, 2, Vector{2, 0}, use("linear")); },
        "linear scattered outside convex hull");
    const auto fallback = interpolateScattered(points, 2, values, 2, Vector{2, 0}, use("linear", "nearest"));
    close(fallback.at(0), 1, "linear scattered exterior nearest");
    close(fallback.at(1), 3, "linear scattered exterior nearest second coefficient");
    const Vector tetra{0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1};
    const auto tetraResult = interpolateScattered(tetra, 3, Vector{1, 3, 4, 5}, 1,
                                                 Vector{.1, .2, .3}, use("linear"));
    close(tetraResult.at(0), 3, "scattered affine across tetrahedron");
    rejects([&] { interpolateScattered(Vector{0, 0, 1, 1, 2, 2}, 2, Vector{1, 2, 3}, 1,
                                       Vector{1, 1}, use("linear")); }, "collinear Delaunay samples");
    // Co-spherical lattice points stress the triangulation's handling of ties.
    // An affine field is reproduced by every valid Delaunay simplex.
    for (const std::size_t dimensions : {std::size_t{2}, std::size_t{3}}) {
        Vector lattice, affineField;
        for (int z = 0; z < (dimensions == 3 ? 4 : 1); ++z)
            for (int y = 0; y < 4; ++y)
                for (int x = 0; x < 4; ++x) {
                    lattice.push_back(x);
                    lattice.push_back(y);
                    if (dimensions == 3) lattice.push_back(z);
                    affineField.push_back(1 + 2*x + 3*y + 4*z);
                }
        Vector query{.25, 2.6};
        double expected = 1 + 2*query[0] + 3*query[1];
        if (dimensions == 3) {
            query.push_back(1.2);
            expected += 4*query[2];
        }
        const auto latticeResult = interpolateScattered(lattice, dimensions, affineField, 1, query, use("linear"));
        close(latticeResult.at(0), expected, "co-spherical lattice interpolation");
    }
    const Vector linePoints{0, 1};
    const Vector constant{1, 1};
    auto rbf = use("rbf");
    const auto centreRbf = interpolateScattered(linePoints, 1, constant, 1, Vector{.5}, rbf);
    close(centreRbf.at(0), 2 * std::exp(-.25) / (1 + std::exp(-1.0)), "Gaussian RBF off-grid value");
    rbf.smoothing = .1;
    const auto smooth = interpolateScattered(linePoints, 1, constant, 1, linePoints, rbf);
    const double regularized = (1 + std::exp(-1.0)) / (1.1 + std::exp(-1.0));
    close(smooth.at(0), regularized, "regularized RBF sample");
    close(smooth.at(1), regularized, "regularized RBF sample");
    rbf.smoothing = -1;
    rejects([&] { interpolateScattered(linePoints, 1, constant, 1, Vector{.5}, rbf); }, "negative smoothing");
    rejects([&] { interpolateScattered(Vector{0, 0}, 1, constant, 1, Vector{.5}, use("nearest")); },
            "duplicate scattered sample points");
    auto idw = use("idw");
    idw.power = 0;
    rejects([&] { interpolateScattered(linePoints, 1, constant, 1, Vector{.5}, idw); }, "invalid IDW power");
    rejects([&] { interpolateScattered(points, 2, values, 2, Vector{.1}, use("idw")); },
        "scattered query shape");
    rejects([&] { interpolateScattered(points, 2, values, 1, Vector{.1, .2}, use("idw")); },
        "scattered sample shape");
}
} // namespace

int main() {
    try {
        oneDimensional();
        grids();
        scattered();
        std::cout << "Interpolation kernel checks passed: " << checks << '\n';
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Interpolation check " << checks << " failed: " << e.what() << '\n';
        return 1;
    }
}
