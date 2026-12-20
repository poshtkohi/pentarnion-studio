#pragma once
#include "mp.hpp"
#include <span>

namespace penta::mp {
// A callback fills all residual rows. When the last argument is non-null,
// append additive (zero-based) entries for the derivative at the same state.
// A domain_error can reject a trial state during backtracking.
struct JacobianEntry { std::size_t row,column; double value; };
using ResidualFunction=std::function<void(std::span<const double>,std::span<double>,
                                         std::vector<JacobianEntry>*)>;

// Optional host adapter for PETSc. The spans remain valid only during the
// call. Solve J x = rhs for x in out and return the iteration count.
struct LinearSystemView {
    std::span<const std::uint64_t> rows,columns; // row offsets and columns, sorted unique CSR
    std::span<const double> values,rhs;
    std::string_view preconditioner;
    double tolerance;
    std::size_t maxIterations,maxBytes;
};
using LinearBackend=std::function<std::size_t(const LinearSystemView&,std::span<double>)>;

struct NonlinearPlan {
    std::string method="newton",preconditioner="auto";
    std::vector<std::size_t> offsets; // [0, end of first field, ..., number of unknowns]
    double tolerance=1e-9,absoluteTolerance=1e-11;
    std::size_t maxIterations=40;
    Limits limits;
    LinearBackend linearBackend{};
    // Optional exact Jacobian action for newton_krylov. If empty, use
    // directional differences. Preconditioning can still request triplets.
    std::function<void(std::span<const double>,std::span<const double>,std::span<double>)> product{};
};
struct NonlinearResult {
    std::vector<double> values,history; // history includes the initial infinity norm
    std::size_t iterations=0,linearIterations=0;
    double residual=0;
};

// Monolithic Newton ("newton") uses sparse LU. "segregated" refreshes the
// residual and diagonal Jacobian block after each field update. Both take
// "auto" or "none". "newton_krylov" uses right-preconditioned GMRES with
// "none" (no matrix), "block", or "amg" (symmetric diffusion-like problems).
// "auto" uses matrix-free products without a preconditioner. "petsc" calls
// the supplied host backend ("auto", "ilu", "jacobi", "none").
// Success means ||F||_inf <= absoluteTolerance + tolerance * ||F0||_inf.
NonlinearResult solveNonlinear(const ResidualFunction&,std::vector<double> initial,
                               const NonlinearPlan&,const Check& check={});

// Restarted GMRES for matrix-free operators, with zero initial solution.
// The callback must return the product A*direction in the second span.
using LinearAction=std::function<void(std::span<const double>,std::span<double>)>;
struct KrylovResult {
    std::vector<double> values;
    std::size_t iterations=0;
    double residual=0; // Euclidean norm
};
KrylovResult solveKrylov(const LinearAction&,std::span<const double> rhs,
                         const Limits&,const Check& check={});
} // namespace penta::mp
