#include "flow_linear.hpp"
#include <Eigen/IterativeLinearSolvers>
#include <Eigen/SparseLU>

namespace penta::mp::flow_detail {
namespace {
using namespace solid_detail;
// For [A G; D 0], apply an approximate block inverse on the right.
// A includes convection, viscosity, inertia and any coupled scalar equations.
// The Schur complement is approximated by -M_p (scaled to -I here), with
// +I for prescribed pressure gauge rows. Separate LU handles nonsymmetric A.
class RightBlock {
    const Matrix& a;
    int nu,np;
    Eigen::SparseLU<Matrix> factor;
    Eigen::IncompleteLUT<double> ilu;
    bool full;
public:
    RightBlock(const Matrix& matrix,int pressureSize,Id budget):
        a(matrix),nu(static_cast<int>(a.rows())-pressureSize),np(pressureSize) {
        need(nu>0 && np>0,"Flow GMRES requires velocity and pressure blocks.");
        Matrix leading=a.topLeftCorner(nu,nu);
        full=nu<=12000 && Id(leading.nonZeros())<=budget/1024;
        if(full) {
            factor.compute(leading);
            need(factor.info()==Eigen::Success,
                "Singular flow velocity block. Check wall constraints, density and viscosity.");
        } else {
            ilu.setFillfactor(4);
            ilu.setDroptol(1e-4);
            ilu.compute(leading);
            need(ilu.info()==Eigen::Success,
                "Flow incomplete factorisation failed. Check the scaling, mesh and boundary conditions.");
        }
    }
    Vector velocity(const Vector& rhs) const {
        if(full) return factor.solve(rhs);
        return ilu.solve(rhs);
    }
    Vector apply(const Vector& rhs) const {
        Vector result(a.rows());
        result.head(nu)=velocity(rhs.head(nu));
        result.tail(np)=a.bottomLeftCorner(np,nu)*result.head(nu)-rhs.tail(np);
        for(int i=nu;i<a.rows();++i) if(a.coeff(i,i)!=0)
            result[i]=rhs[i]/a.coeff(i,i);
        result.head(nu)-=velocity(a.topRightCorner(nu,np)*result.tail(np));
        need(result.allFinite(),"Nonfinite flow block correction. Check constraints and pressure scaling.");
        return result;
    }
};

// Restarted, twice orthogonalised Arnoldi. Use the original scaled residual
// to verify every restart, including the final candidate after happy breakdown.
Vector gmresFlow(const Matrix& a,const Vector& b,int np,const SolidStudy& settings,
                 Id& steps,const Check& check) {
    const auto& limits=settings.limits;
    const int n=static_cast<int>(a.rows());
    const int m=static_cast<int>(std::min<Id>({48,Id(n),limits.maxIterations}));
    const double norm=b.norm();
    need(std::isfinite(norm),"Nonfinite scaled flow linear residual.");
    if(norm==0) return Vector::Zero(n);
    need(Id(n)*672+Id(a.nonZeros())*112<=limits.maxBytes,
         "Flow GMRES workspace exceeds the byte limit. Use a coarser grid.");
    RightBlock block(a,np,limits.maxBytes);
    const double target=std::min(limits.tolerance,.1*settings.tolerance)*norm;
    Eigen::MatrixXd q(n,m+1),h(m+1,m);
    Vector cs(m),sn(m),g(m+1),x=Vector::Zero(n);
    Id remaining=limits.maxIterations;
    while(remaining) {
        const Vector r=b-a*x;
        g.setZero();
        h.setZero();
        g[0]=r.norm();
        if(g[0]<=target) break;
        q.col(0)=r/g[0];
        int k=0;
        for(int j=0;j<m && remaining;++j) {
            if(check) check();
            --remaining;
            ++steps;
            Vector w=a*block.apply(q.col(j));
            for(int pass=0;pass<2;++pass) for(int i=0;i<=j;++i) {
                const double v=q.col(i).dot(w);
                h(i,j)+=v; w.noalias()-=v*q.col(i);
            }
            h(j+1,j)=w.norm();
            const bool done=h(j+1,j)==0;
            if(!done) q.col(j+1)=w/h(j+1,j);
            for(int i=0;i<j;++i) {
                const double t=cs[i]*h(i,j)+sn[i]*h(i+1,j);
                h(i+1,j)=cs[i]*h(i+1,j)-sn[i]*h(i,j);
                h(i,j)=t;
            }
            const double scale=std::hypot(h(j,j),h(j+1,j));
            if(!(scale>0)) break;
            cs[j]=h(j,j)/scale; sn[j]=h(j+1,j)/scale;
            h(j,j)=scale; h(j+1,j)=0;
            g[j+1]=-sn[j]*g[j]; g[j]*=cs[j];
            k=j+1;
            if(done || std::abs(g[k])<=target) break;
        }
        if(!k) break;
        Vector y=h.topLeftCorner(k,k).triangularView<Eigen::Upper>().solve(g.head(k));
        const auto correction=block.apply(q.leftCols(k)*y);
        const Vector next=x+correction;
        if((b-a*next).norm()>=r.norm()) break;
        x=next;
    }
    const double roundoff=64*std::numeric_limits<double>::epsilon()*(norm+(a.cwiseAbs()*x.cwiseAbs()).norm());
    need(x.allFinite() && (b-a*x).norm()<=std::max(1.01*target,std::min(roundoff,1.e-4*norm)),
         "Flow GMRES did not converge. Check resolution and constraints, increase max_linear_iterations or try direct.");
    return x;
}
} // namespace

solid_detail::Vector solveFlowBlock(solid_detail::Matrix& a,const solid_detail::Vector& rhs,
    const solid_detail::Vector& pressureMass,const SolidStudy& settings,std::size_t& steps,const Check& check) {
    using namespace solid_detail;
    poll(check);
    const Id n=a.rows(),np=pressureMass.size();
    need(np>0 && np<n && a.cols()==a.rows() && rhs.size()==a.rows(),"Invalid flow saddle point dimensions.");
    const Id nu=n-np;
    const bool direct=settings.solver=="direct" || (settings.solver=="auto" && n<=6000 &&
        Id(a.nonZeros())<=settings.limits.maxBytes/256);
    if(direct) {
        try {
            return solveBlock(a,rhs,pressureMass,settings,steps,check);
        } catch(const std::invalid_argument& ex) {
            const std::string_view detail=ex.what();
            if(detail.find("Solid direct")!=std::string::npos)
                throw std::invalid_argument("Direct flow factorisation exceeds the workspace budget. Try gmres or a coarser mesh.");
            if(detail.find("solid")!=std::string::npos || detail.starts_with("Solid") ||
               detail.find("mechanical")!=std::string::npos)
                throw std::invalid_argument("Direct flow solve failed. Check constraints and pressure modes or refine the mesh.");
            throw;
        }
    }
    Vector scale(n);
    for(Id i=0;i<n;++i) {
        double diagonal=std::abs(a.coeff(i,i));
        if(i>=nu && diagonal==0) diagonal=pressureMass[i-nu];
        if(diagonal==0 && i<nu) diagonal=a.col(i).norm();
        need(diagonal>0 && std::isfinite(diagonal),"Degenerate velocity, scalar or pressure equation in flow solve.");
        scale[i]=1/std::sqrt(diagonal);
    }
    for(int j=0;j<a.cols();++j) for(Matrix::InnerIterator v(a,j);v;++v)
        v.valueRef()*=scale[v.row()]*scale[j];
    const auto x=gmresFlow(a,scale.cwiseProduct(rhs),static_cast<int>(np),settings,steps,check);
    return scale.cwiseProduct(x);
}
} // namespace penta::mp::flow_detail
