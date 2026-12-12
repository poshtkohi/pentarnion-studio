#include "pde_krylov.hpp"
#include "runtime/thread_budget.hpp"

#include <Eigen/Cholesky>
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

namespace penta::reduction {
namespace {
struct Work {
    const DiffusionControl& control;
    std::size_t done = 0;

    void add(std::size_t count) {
        if (control.cancelled && control.cancelled())
            throw Error(ErrorKind::Cancelled, "Diffusion workflow cancelled.");
        if (count > control.maximumWork - done)
            throw Error(ErrorKind::Resource, "Diffusion workflow exceeds the native work allowance.");
        if (control.charge) control.charge(count);
        done += count;
    }
};

double rounded(long double value) {
    const auto result = static_cast<double>(value);
    if (!std::isfinite(result))
        throw Error(ErrorKind::Arithmetic, "A diffusion result is outside the finite numerical range.");
    return result;
}

bool finite(double value) { return std::isfinite(value); }
bool positive(double value) { return finite(value) && value > 0; }
bool nonnegative(double value) { return finite(value) && value >= 0; }

long double parallelConductance(long double a, long double b) {
    const auto low = std::min(a,b), high = std::max(a,b);
    return low > 0 ? low/(1+low/high) : 0;
}

void validatePolynomial(std::span<const double> values) {
    if (values.empty() || values.size() > 33 || !std::ranges::all_of(values, finite))
        throw Error(ErrorKind::Input, "Diffusion polynomials must have finite coefficients and degree at most 32.");
}

long double at(std::span<const double> coefficients, double coordinate) {
    long double value = 0;
    for (auto i = coefficients.rbegin(); i != coefficients.rend(); ++i)
        value = std::fma(value, static_cast<long double>(coordinate), static_cast<long double>(*i));
    if (!std::isfinite(value))
        throw Error(ErrorKind::Arithmetic, "A sampled PDE polynomial overflowed.");
    return value;
}

long double boundaryConductance(Boundary boundary, long double diffusion, long double halfCell) {
    if (!nonnegative(boundary.leakage) || (boundary.kind != BoundaryKind::Robin && boundary.leakage != 0))
        throw Error(ErrorKind::Input, "Only a Robin boundary accepts a nonnegative leakage coefficient.");
    switch (boundary.kind) {
    case BoundaryKind::Neumann: return 0;
    case BoundaryKind::Dirichlet: return diffusion/halfCell;
    case BoundaryKind::Robin: return parallelConductance(diffusion/halfCell,boundary.leakage);
    }
    throw Error(ErrorKind::Input, "Unknown diffusion boundary.");
}

long double weightedDot(std::span<const double> a, std::span<const double> b,
                        std::span<const double> mass) {
    long double result = 0;
    for (std::size_t i = 0; i < mass.size(); ++i)
        result += static_cast<long double>(a[i])*b[i]*mass[i];
    return result;
}

class ShiftedDiffusion {
public:
    explicit ShiftedDiffusion(const DiffusionKrylovRequest& request)
        : q(request), pivot(q.mass.size()), ratio(q.conductance.size()) {
        long double condensed = 0;
        for (std::size_t i = 0; i < q.mass.size(); ++i) {
            condensed += static_cast<long double>(q.shift)*q.mass[i] + q.grounding[i];
            const long double outgoing = i < q.conductance.size() ? q.conductance[i] : 0;
            pivot[i] = condensed + outgoing;
            if (!std::isfinite(pivot[i]) || !(pivot[i] > 0))
                throw Error(ErrorKind::Arithmetic, "The shifted diffusion factorization has an invalid pivot.");
            if (i < ratio.size()) ratio[i] = outgoing/pivot[i];
            condensed = parallelConductance(outgoing,condensed);
        }
    }

    std::vector<double> solve(std::span<const double> rhs) const {
        std::vector<long double> intermediate(rhs.begin(),rhs.end());
        for (std::size_t i = 1; i < intermediate.size(); ++i)
            intermediate[i] += ratio[i-1]*intermediate[i-1];
        long double carry = 0;
        std::vector<double> answer(rhs.size());
        for (std::size_t i = rhs.size(); i-- > 0;) {
            carry = intermediate[i]/pivot[i] + (i < ratio.size() ? ratio[i]*carry : 0);
            answer[i] = rounded(carry);
        }
        return answer;
    }

    double residual(std::span<const double> x, std::span<const double> rhs) const {
        long double worst = 0;
        for (std::size_t i = 0; i < x.size(); ++i) {
            const long double lump = static_cast<long double>(q.grounding[i])+q.shift*static_cast<long double>(q.mass[i]);
            const long double left = i ? static_cast<long double>(q.conductance[i-1]) : 0;
            const long double right = i+1 < x.size() ? static_cast<long double>(q.conductance[i]) : 0;
            const long double nearLeft = i ? x[i-1] : 0;
            const long double nearRight = i+1 < x.size() ? x[i+1] : 0;
            const long double error = lump*x[i]+left*(x[i]-nearLeft)+right*(x[i]-nearRight)-rhs[i];
            const long double scale = std::abs(static_cast<long double>(rhs[i]))+
                (lump+left+right)*std::abs(static_cast<long double>(x[i]))+
                left*std::abs(nearLeft)+right*std::abs(nearRight);
            if (!std::isfinite(error) || !std::isfinite(scale))
                throw Error(ErrorKind::Arithmetic, "A shifted diffusion residual overflowed.");
            if (scale > 0) worst = std::max(worst, std::abs(error)/scale);
        }
        return rounded(worst);
    }

private:
    const DiffusionKrylovRequest& q;
    std::vector<long double> pivot, ratio;
};

using Matrix = Eigen::Matrix<double,Eigen::Dynamic,Eigen::Dynamic,Eigen::RowMajor>;
std::vector<double> rowMajor(const Matrix& matrix) {
    if (!matrix.allFinite())
        throw Error(ErrorKind::Arithmetic, "The reduced diffusion descriptor overflowed.");
    return {matrix.data(), matrix.data()+matrix.size()};
}
} // namespace

DiffusionModel discretizeDiffusion(std::span<const double> faces,
    std::span<const double> storage, std::span<const double> diffusion,
    std::span<const double> reaction, std::span<const double> source,
    Boundary left, Boundary right, const DiffusionControl& control) {
    if (faces.size() < 2 || faces.size() > diffusionCellLimit+1)
        throw Error(ErrorKind::Input, "Provide a face grid for 1 to 32768 cells.");
    for (const auto polynomial : {storage,diffusion,reaction,source}) validatePolynomial(polynomial);
    const auto n = faces.size()-1;
    Work work{control};
    DiffusionModel result;
    result.coordinates.resize(n);
    result.mass.resize(n);
    result.grounding.resize(n);
    result.conductance.resize(n-1);
    result.load.resize(n);
    double previousWidth = 0;
    for (std::size_t i = 0; i < n; ++i) {
        work.add(12+storage.size()+diffusion.size()+reaction.size()+source.size());
        const auto width = faces[i+1]-faces[i];
        if (!positive(width))
            throw Error(ErrorKind::Input, "Diffusion grid faces must be finite and strictly increasing.");
        const double center = std::midpoint(faces[i],faces[i+1]);
        if (!(faces[i] < center && center < faces[i+1]))
            throw Error(ErrorKind::Input, "A cell center is not representable between adjacent faces.");
        result.coordinates[i] = center;
        result.mass[i] = rounded(width*at(storage,center));
        const auto rate = at(reaction,center);
        result.grounding[i] = rounded(width*rate);
        result.load[i] = rounded(width*at(source,center));
        if (!positive(result.mass[i]) || !nonnegative(result.grounding[i]) || rate < 0)
            throw Error(ErrorKind::Input, "Sampled storage must be positive and sampled reaction nonnegative.");
        const auto faceDiffusion = at(diffusion,faces[i]);
        if (!(faceDiffusion > 0))
            throw Error(ErrorKind::Input, "Sampled face diffusivities must be positive.");
        if (i) {
            result.conductance[i-1] = rounded(faceDiffusion/(0.5L*previousWidth+0.5L*width));
            if (!positive(result.conductance[i-1]))
                throw Error(ErrorKind::Arithmetic, "An internal face conductance underflowed.");
        } else {
            result.grounding[i] = rounded(result.grounding[i]+boundaryConductance(left,faceDiffusion,0.5L*width));
        }
        previousWidth = width;
    }
    work.add(diffusion.size()+8);
    const auto endDiffusion = at(diffusion,faces.back());
    if (!(endDiffusion > 0))
        throw Error(ErrorKind::Input, "Sampled face diffusivities must be positive.");
    result.grounding.back() = rounded(result.grounding.back()+
                                      boundaryConductance(right,endDiffusion,0.5L*previousWidth));
    result.work = work.done;
    return result;
}

DiffusionKrylovResult reduceDiffusion(const DiffusionKrylovRequest& q) {
    const auto n = q.mass.size(), m = q.portCount;
    constexpr double minTolerance = 64*std::numeric_limits<double>::epsilon();
    if (!n || n > diffusionCellLimit || !q.rank || q.rank > std::min<std::size_t>(32,n) ||
        !m || m > 8 || q.grounding.size() != n || q.conductance.size() != n-1 || q.ports.size() != n*m ||
        !positive(q.shift) || !finite(q.tolerance) || q.tolerance < minTolerance || q.tolerance > 1e-6)
        throw Error(ErrorKind::Input, "Diffusion Krylov expects a bounded sparse descriptor, positive shift and at most eight ports.");
    Work work{q.control};
    work.add(n*(12+m));
    if (!std::ranges::all_of(q.mass,positive) || !std::ranges::all_of(q.grounding,nonnegative) ||
        !std::ranges::all_of(q.conductance,positive) || !std::ranges::all_of(q.ports,finite))
        throw Error(ErrorKind::Input, "A diffusion descriptor needs positive mass and conductances, nonnegative grounding and finite ports.");
    if (q.preserveMean && std::ranges::any_of(q.grounding,[](double value){ return value != 0; }))
        throw Error(ErrorKind::Input, "Mean preservation requires a descriptor without reaction or boundary leakage.");

    const ShiftedDiffusion shifted(q);
    DiffusionKrylovResult result;
    std::vector<std::vector<double>> basis;
    std::vector<double> rhs(n);
    basis.reserve(q.rank);
    const auto accept = [&](std::vector<double> trial) {
        work.add(n*(10+10*basis.size()));
        const long double norm = std::sqrt(weightedDot(trial,trial,q.mass));
        if (!std::isfinite(norm))
            throw Error(ErrorKind::Arithmetic, "The Krylov basis norm overflowed.");
        if (!(norm > 0)) return;
        // Normalize first so deflation compares relative directions.
        for (auto& value : trial) value = rounded(value/norm);
        for (unsigned pass = 0; pass < 2; ++pass) {
            for (const auto& column : basis) {
                const auto projection = weightedDot(column,trial,q.mass);
                for (std::size_t i = 0; i < n; ++i)
                    trial[i] = rounded(trial[i]-projection*column[i]);
            }
        }
        const auto remainder = std::sqrt(weightedDot(trial,trial,q.mass));
        if (!(remainder > q.tolerance)) return;
        for (auto& value : trial) value = rounded(value/remainder);
        basis.push_back(std::move(trial));
    };
    const auto shiftedSeed = [&] {
        work.add(15*n);
        auto trial = shifted.solve(rhs);
        result.shiftResidual = std::max(result.shiftResidual,shifted.residual(trial,rhs));
        accept(std::move(trial));
    };

    if (q.preserveMean) accept(std::vector<double>(n,1));
    for (std::size_t port = 0; port < m && basis.size() < q.rank; ++port) {
        for (std::size_t i = 0; i < n; ++i) rhs[i] = q.ports[i*m+port];
        shiftedSeed();
    }
    // Starting with an already included zero mode provides no new Krylov direction.
    for (std::size_t next = q.preserveMean ? 1 : 0; next < basis.size() && basis.size() < q.rank; ++next) {
        for (std::size_t i = 0; i < n; ++i) rhs[i] = rounded(static_cast<long double>(q.mass[i])*basis[next][i]);
        shiftedSeed();
    }
    const auto r = basis.size();
    if (!r)
        throw Error(ErrorKind::Input, "The supplied port directions are zero or numerically degenerate.");
    if (result.shiftResidual > 1e-8)
        throw Error(ErrorKind::Arithmetic, "A shifted sparse solve failed its numerical backward residual check.");

    work.add(n*(9*r*r+5*r*m+5*r) + 9*r*r*r);
    Matrix mass(r,r), stiffness(r,r), load(r,m);
    result.lift.resize(n*r);
    Matrix dualNumerator(r,n);
    result.storageOutput.resize(r);
    for (std::size_t a = 0; a < r; ++a) {
        long double storage = 0;
        for (std::size_t i = 0; i < n; ++i) {
            result.lift[i*r+a] = basis[a][i];
            dualNumerator(a,i) = rounded(static_cast<long double>(basis[a][i])*q.mass[i]);
            storage += dualNumerator(a,i);
        }
        result.storageOutput[a] = rounded(storage);
        for (std::size_t b = 0; b <= a; ++b) {
            mass(a,b) = mass(b,a) = rounded(weightedDot(basis[a],basis[b],q.mass));
            long double energy = weightedDot(basis[a],basis[b],q.grounding);
            for (std::size_t i = 0; i+1 < n; ++i) {
                const long double left = static_cast<long double>(basis[a][i+1])-basis[a][i];
                const long double right = static_cast<long double>(basis[b][i+1])-basis[b][i];
                energy += q.conductance[i]*left*right;
            }
            stiffness(a,b) = stiffness(b,a) = rounded(energy);
        }
        for (std::size_t port = 0; port < m; ++port) {
            long double answer = 0;
            for (std::size_t i = 0; i < n; ++i)
                answer += static_cast<long double>(basis[a][i])*q.ports[i*m+port];
            load(a,port) = rounded(answer);
        }
    }
    result.projectionError = (mass-Matrix::Identity(r,r)).cwiseAbs().maxCoeff();
    if (result.projectionError > 8*q.tolerance)
        throw Error(ErrorKind::Arithmetic, "The sparse Krylov basis failed its independent weighted orthogonality check.");
    runtime::ThreadBudget::instance().withReservation([&] {
        const Eigen::LLT<Matrix> factor(mass);
        if (factor.info() != Eigen::Success)
            throw Error(ErrorKind::Arithmetic, "The reduced mass matrix is not positive definite.");
        result.A = rowMajor(factor.solve(-stiffness));
        result.B = rowMajor(factor.solve(load));
        result.project = rowMajor(factor.solve(dualNumerator));
    });
    result.mass = rowMajor(mass);
    result.stiffness = rowMajor(stiffness);
    result.input = rowMajor(load);
    result.C = rowMajor(load.transpose());
    result.meanPreserved = q.preserveMean;
    result.rank = r;
    result.work = work.done;
    return result;
}

} // namespace penta::reduction
