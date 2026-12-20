#pragma once
#include "penta/nonlinear.hpp"
#include "petsc/petsc_solver.hpp"
#include <algorithm>
#include <limits>

namespace penta::runtime {
// The native library has no dependency on Studio, PETSc or a module loader.
// Use Studio's existing optional module and work/cancellation accounting.
inline mp::LinearBackend mpPetscBackend(std::filesystem::path directory,
                                        std::shared_ptr<std::atomic_bool> cancellation,
                                        std::function<void(std::size_t)> charge) {
    return [module=petsc::Module(std::move(directory)),cancellation=std::move(cancellation),
            charge=std::move(charge)](const mp::LinearSystemView& system,std::span<double> out) {
        if(system.rows.size()!=out.size()+1 || system.rhs.size()!=out.size() ||
           system.columns.size()!=system.values.size())
            throw std::invalid_argument("Incompatible PETSc linear system dimensions.");
        penta_petsc_request_v1 request{};
        request.operation=PENTA_PETSC_LINEAR;
        request.method=PENTA_PETSC_GMRES;
        request.preconditioner=system.preconditioner=="none" ? PENTA_PETSC_NONE :
                               system.preconditioner=="jacobi" ? PENTA_PETSC_JACOBI : PENTA_PETSC_ILU;
        request.dimension=out.size();
        request.nonzeros=system.values.size();
        request.row_offsets=system.rows.data();
        request.columns=system.columns.data();
        request.values=system.values.data();
        request.rhs=system.rhs.data();
        request.max_iterations=system.maxIterations;
        request.max_evaluations=system.maxIterations;
        request.max_bytes=system.maxBytes;
        request.max_seconds=60;
        request.max_work=100000000;
        request.rtol=system.tolerance;
        request.atol=std::numeric_limits<double>::min();
        request.step_tolerance=1.e-12;
        const auto result=module.solve(request,1,cancellation,charge);
        auto iterations=std::size_t(result.report.linear_iterations);
        std::copy(result.solution.begin(),result.solution.end(),out.begin());
        if(result.report.converged) return iterations;
        // Left-preconditioned GMRES can satisfy its own stopping criterion
        // before the physical residual does. Correct the measured defect
        // once, using only the remaining Krylov budget. The native solver
        // checks the combined correction against the original CSR and RHS.
        if(result.report.stopped || result.report.backend_reason<=0 ||
           iterations>=system.maxIterations || !(result.report.relative_residual>system.tolerance))
            throw std::runtime_error(std::string("PETSc Newton correction failed. ")+result.report.message);
        request.max_iterations=request.max_evaluations=system.maxIterations-iterations;
        request.rtol=std::min(.1,.01*system.tolerance/result.report.relative_residual);
        request.rhs=result.residual.data(); // A*x - b
        const auto defect=module.solve(request,1,cancellation,charge);
        if(defect.report.stopped || defect.report.backend_reason<=0)
            throw std::runtime_error(std::string("PETSc defect correction failed. ")+defect.report.message);
        for(std::size_t i=0;i<out.size();++i) out[i]-=defect.solution[i];
        return iterations+std::size_t(defect.report.linear_iterations);
    };
}
} // namespace penta::runtime
