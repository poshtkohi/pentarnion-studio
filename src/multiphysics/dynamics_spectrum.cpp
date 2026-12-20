#include "dynamics_internal.hpp"
#include <Eigen/Eigenvalues>
#include <numbers>

namespace penta::mp {
namespace dynamics_detail {
namespace {
constexpr double tau=2*std::numbers::pi;
void validateSpectrum(const System& m) {
    need(!m.elasticity.nonlinear && !m.study.solid.freeStrain,
         "Frequency studies require small-strain elasticity without free strain.");
    for (const auto& r:m.study.solid.regions)
        need(!r.freeStrain,"Remove initial expansion from frequency studies.");
    need(m.lift.cols()>0 && m.prescribed.isZero(0),
         "Frequency studies require free nodes and stationary homogeneous supports.");
    need(m.study.displacement.empty() && m.study.velocity.empty(),
         "Initial displacement and velocity belong to transient studies.");
}
} // namespace
} // namespace dynamics_detail

std::vector<VibrationMode> modalDynamics(const Component& c,const DynamicStudy& study,
                                         std::size_t count,const Check& check) {
    using namespace dynamics_detail;
    System m(c,study,check);
    validateSpectrum(m);
    need(!study.relaxationFraction,"A frequency-dependent modulus requires a harmonic response study.");
    const Id n=m.lift.cols();
    need(count>0 && count<=n,"Requested mode count must lie between one and the free DOF count.");
    need(n<=1536 && m.storage+96.*n*n+sizeof(Point)*double(count)*m.space.points.size()<=study.solid.limits.maxBytes,
         "Dense modal analysis is limited to 1536 free DOFs and the configured memory budget.");
    const Eigen::MatrixXd k=m.reduce(m.stiffness),mass=m.reduce(m.mass);
    poll(check);
    Eigen::GeneralizedSelfAdjointEigenSolver<Eigen::MatrixXd> solver(k,mass);
    poll(check);
    need(solver.info()==Eigen::Success && solver.eigenvalues().allFinite(),"Modal eigensolve failed.");
    const double rounding=64*std::numeric_limits<double>::epsilon()*solver.eigenvalues().cwiseAbs().maxCoeff();
    const double kn=k.norm(),mn=mass.norm();
    std::vector<VibrationMode> modes;
    modes.reserve(count);
    for (Id i=0;i<count;++i) {
        poll(check);
        double lambda=solver.eigenvalues()[i];
        need(lambda>=-rounding,"A negative squared natural frequency indicates unstable stiffness.");
        if (lambda<rounding) lambda=0;
        Vector y=solver.eigenvectors().col(i);
        const double norm=std::sqrt(y.dot(mass*y));
        need(norm>0 && std::isfinite(norm),"Invalid modal mass.");
        y/=norm;
        // Fix the arbitrary sign of each real eigenvector for reproducible plots.
        Eigen::Index peak=0;
        y.cwiseAbs().maxCoeff(&peak);
        if (y[peak]<0) y=-y;
        const double defect=(k*y-lambda*(mass*y)).norm();
        const double scale=(kn+lambda*mn)*y.norm();
        const double residual=scale?defect/scale:defect;
        need(std::isfinite(residual) && residual<=1e-8,"Unresolved eigenpair in modal analysis.");
        modes.push_back({std::sqrt(lambda)/tau,residual,m.points(m.lift*y)});
    }
    return modes;
}

HarmonicResponse harmonicDynamics(const Component& c,const DynamicStudy& study,double hz,const Check& check) {
    using namespace dynamics_detail;
    const double w=tau*hz;
    need(hz>=0 && std::isfinite(w*w),"Use a finite nonnegative frequency in Hz.");
    System m(c,study,check);
    validateSpectrum(m);
    const auto& s=study.solid;
    const auto n=m.lift.cols();
    const Matrix k=m.reduce(m.stiffness),mass=m.reduce(m.mass),damping=m.reduce(m.damping);
    const Vector load=m.lift.transpose()*m.force;
    // Harmonic relaxation modulus E*(1-g/(1+i*w*tau)) in the positive
    // exponential convention. Evaluate the high-frequency limit safely.
    const double g=study.relaxationFraction,r=w*study.relaxationTime;
    const double storage=1-g/(1+r*r),loss=r>1?g/(r+1/r):g*r/(1+r*r);
    const Matrix a=storage*k-(w*w)*mass,b=loss*k+w*damping;
    need(a.coeffs().allFinite() && b.coeffs().allFinite(),"Dynamic stiffness overflow.");
    need(n<=std::numeric_limits<int>::max()/2 &&
         m.storage+160.*(a.nonZeros()+b.nonZeros())<=s.limits.maxBytes,
         "Harmonic solve exceeds the memory budget.");
    // Multiply the imaginary equation by -1 for a real symmetric system
    // [A -B; -B -A]. Reuse the checked mechanical sparse solvers.
    std::vector<Entry> entries;
    entries.reserve(2*(a.nonZeros()+b.nonZeros()));
    for (int j=0;j<n;++j) {
        poll(check,j);
        for (Matrix::InnerIterator it(a,j);it;++it) {
            entries.emplace_back(it.row(),j,it.value());
            entries.emplace_back(it.row()+n,j+n,-it.value());
        }
        for (Matrix::InnerIterator it(b,j);it;++it) {
            entries.emplace_back(it.row()+n,j,-it.value());
            entries.emplace_back(it.row(),j+n,-it.value());
        }
    }
    Matrix block(2*n,2*n);
    block.setFromTriplets(entries.begin(),entries.end());
    Vector f=Vector::Zero(2*n);
    f.head(n)=load;
    need(f.squaredNorm()>0 && std::isfinite(f.squaredNorm()),"Apply nonzero harmonic forcing to a free direction.");
    Id steps=0;
    const Vector x=solveBlock(block,f,{},s,steps,check);
    const Vector u=x.head(n),v=x.tail(n);
    const double residual=std::hypot((a*u-b*v-load).norm(),(a*v+b*u).norm())/load.norm();
    const double scale=(k.norm()+w*w*mass.norm()+w*damping.norm())*x.norm();
    need(residual<=std::max(1e-8,s.tolerance) && scale*32*std::numeric_limits<double>::epsilon()<load.norm(),
         "Harmonic response unresolved near resonance. Add damping or change the drive frequency.");
    return {hz,residual,m.points(m.lift*u),m.points(m.lift*v)};
}
} // namespace penta::mp
