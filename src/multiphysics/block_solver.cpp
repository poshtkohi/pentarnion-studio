#include "mechanics_internal.hpp"
#include <Eigen/SparseLU>
#include <Eigen/SparseCholesky>

namespace penta::mp::solid_detail {
namespace {
// For modest blocks, a shifted sparse Cholesky factor resolves low-energy
// bending modes which a displacement diagonal alone cannot precondition.
// Leave the pressure block scaled by its local Schur mass approximation.
// Using a split preconditioner on both sides preserves symmetry. The shift
// affects only the preconditioner, never the tangent or the equilibrium.
class Preconditioned {
    const Matrix& a;
    Id nu;
    Eigen::SimplicialLLT<Matrix> factor;
    bool active=false;
public:
    Preconditioned(const Matrix& matrix,Id count,Id budget):a(matrix),nu(count) {
        if (!nu || nu>20000 || Id(a.nonZeros())>budget/320) return;
        Matrix block=a.topLeftCorner(nu,nu);
        for (Id i=0;i<nu;++i) block.coeffRef(i,i)+=1e-9;
        block.makeCompressed();
        factor.compute(block);
        active=factor.info()==Eigen::Success;
    }
    Vector left(const Vector& x) const {
        if (!active) return x;
        Vector y=x;
        y.head(nu)=factor.permutationP()*x.head(nu);
        auto front=y.head(nu);
        factor.matrixL().solveInPlace(front);
        return y;
    }
    Vector right(const Vector& x) const {
        if (!active) return x;
        Vector y=x;
        Vector z=x.head(nu);
        factor.matrixU().solveInPlace(z);
        y.head(nu)=factor.permutationPinv()*z;
        return y;
    }
    Vector operator*(const Vector& x) const {return left(a*right(x));}
};

Vector defect(const Matrix& a,const Vector& b,const Vector& x) {
    Eigen::Matrix<long double,Eigen::Dynamic,1> r=b.cast<long double>();
    for (int j=0;j<a.cols();++j) for (Matrix::InnerIterator e(a,j);e;++e)
        r[e.row()]-=static_cast<long double>(e.value())*x[j];
    return r.cast<double>();
}
Vector minres(const Preconditioned& a,const Vector& b,double target,Id maxSteps,Id& steps,const Check& check) {
    Vector x=Vector::Zero(b.size()),r=b,previous=x,w=x,last=x;
    double beta=b.norm(),oldBeta=0,c=-1,s=0,delta=0,epsilon=0,phi=beta;
    for (Id i=0;i<maxSteps && beta>0;++i) {
        poll(check,i);
        ++steps;
        // Three-term symmetric Lanczos recurrence, followed by rotations
        // on the tridiagonal least-squares problem. No Krylov basis storage.
        const Vector v=r/beta;
        Vector next=a*v;
        if (i) next-=(beta/oldBeta)*previous;
        const double alpha=v.dot(next);
        next-=alpha*v;
        previous.swap(r);
        r.swap(next);
        oldBeta=beta;
        beta=r.norm();
        const double d=c*delta+s*alpha;
        const double g=s*delta-c*alpha;
        const double gamma=std::hypot(g,beta);
        if (!(gamma>0)) break;
        Vector direction=(v-epsilon*last-d*w)/gamma;
        last.swap(w);
        w.swap(direction);
        epsilon=s*beta;
        delta=-c*beta;
        c=g/gamma;
        s=beta/gamma;
        x+=(c*phi)*w;
        phi*=s;
        if ((std::abs(phi)<=target || i%16==15) && (b-a*x).norm()<=target) break;
    }
    return x;
}
Vector gmres(const Preconditioned& a,const Vector& b,double target,Id remaining,Id& steps,const Check& check) {
    const int m=static_cast<int>(std::min<Id>({48,Id(b.size()),remaining}));
    Eigen::MatrixXd q(b.size(),m+1),h(m+1,m);
    Vector c(m),s(m),g(m+1),x=Vector::Zero(b.size());
    while (remaining) {
        const Vector r=b-a*x;
        g.setZero();
        g[0]=r.norm();
        if (g[0]<=target) break;
        q.col(0)=r/g[0];
        h.setZero();
        int k=0;
        for (int j=0;j<m && remaining;++j) {
            poll(check,j);
            --remaining;
            ++steps;
            Vector v=a*q.col(j);
            for (int pass=0;pass<2;++pass) for (int i=0;i<=j;++i) {
                const double u=q.col(i).dot(v);
                h(i,j)+=u;
                v-=u*q.col(i);
            }
            h(j+1,j)=v.norm();
            const bool breakdown=h(j+1,j)==0;
            if (!breakdown) q.col(j+1)=v/h(j+1,j);
            for (int i=0;i<j;++i) {
                const double t=c[i]*h(i,j)+s[i]*h(i+1,j);
                h(i+1,j)=-s[i]*h(i,j)+c[i]*h(i+1,j);
                h(i,j)=t;
            }
            const double gamma=std::hypot(h(j,j),h(j+1,j));
            if (!(gamma>0)) break;
            c[j]=h(j,j)/gamma; s[j]=h(j+1,j)/gamma;
            h(j,j)=gamma;
            g[j+1]=-s[j]*g[j]; g[j]*=c[j];
            k=j+1;
            if (std::abs(g[k])<=target || breakdown) break;
        }
        if (!k) break;
        Vector y=h.topLeftCorner(k,k).triangularView<Eigen::Upper>().solve(g.head(k));
        x.noalias()+=q.leftCols(k)*y;
    }
    return x;
}
} // namespace

Vector solveBlock(Matrix& a,const Vector& residual,const Vector& pressureMass,
                  const SolidStudy& study,Id& steps,const Check& check) {
    poll(check);
    const auto& limits=study.limits;
    const Id n=a.rows(),nu=n-pressureMass.size();
    const auto& solver=study.solver;
    need(n>0 && residual.allFinite(),"Invalid mechanical tangent or right-hand side.");
    // Symmetric block preconditioner P = diag(diag(K_uu), diag(M_p/2mu-C)).
    // The scaled system P^-1/2 K P^-1/2 retains symmetry for MINRES even
    // when pressure and displacement differ by many orders of magnitude.
    Vector scale(n);
    for (Id i=0;i<n;++i) {
        double d=std::abs(a.coeff(i,i));
        if (i>=nu) d+=pressureMass[i-nu];
        if (d==0 && i<nu) d=a.col(i).norm();
        need(std::isfinite(d) && d>0,"Zero or invalid solid tangent row. Check support and material stability.");
        scale[i]=1/std::sqrt(d);
    }
    for (int k=0;k<a.cols();++k) for (Matrix::InnerIterator e(a,k);e;++e)
        e.valueRef()*=scale[e.row()]*scale[k];
    const Vector b=scale.cwiseProduct(residual);
    const double norm=b.norm();
    need(std::isfinite(norm) && norm>0,"Singular or incompatible constrained solid system.");
    const double target=std::min(limits.tolerance,study.tolerance*.1)*norm;
    const Id entries=a.nonZeros();
    const bool direct=solver=="direct" || (solver=="auto" && n<=6000 && entries<=limits.maxBytes/256);
    Vector x;
    double threshold=std::max(target*1.01,norm*1.e-12);
    if (direct) {
        need(entries<=limits.maxBytes/128 && n<=limits.maxBytes/512,
             "Solid direct factorisation exceeds the work budget. Try minres.");
        Eigen::SparseLU<Matrix> factor;
        factor.compute(a);
        need(factor.info()==Eigen::Success,
             "Singular solid tangent. Check constraints, incompressibility and the pressure space.");
        poll(check);
        x=factor.solve(b);
        ++steps;
        need(factor.info()==Eigen::Success,"Direct solid solve failed.");
        // Nearly incompressible displacement-only elements can lose digits
        // to cancellation. Accumulate b-Ax in extended precision, then use
        // the same factors to correct the forward solution.
        for (Id pass=1;pass<std::min<Id>(4,limits.maxIterations) && (a*x-b).norm()>target;++pass) {
            poll(check);
            const Vector r=defect(a,b,x);
            Vector candidate=x+factor.solve(r);
            ++steps;
            if (defect(a,b,candidate).norm()>=r.norm()) break;
            x.swap(candidate);
        }
    } else {
        if (solver=="gmres") need(n<=limits.maxBytes/640,
            "The restarted GMRES workspace exceeds the solid work budget.");
        Preconditioned op(a,nu,limits.maxBytes);
        x=Vector::Zero(n);
        Id used=0;
        for (int pass=0;pass<3 && used<limits.maxIterations;++pass) {
            const Vector residualNow=defect(a,b,x);
            const Vector pre=op.left(residualNow);
            // Solve the preconditioned defect inexactly, then verify the
            // original scaled residual before any second correction.
            const double goal=std::clamp(std::sqrt(target/norm),1e-8,1e-4)*pre.norm();
            const Id remaining=limits.maxIterations-used;
            auto inc=solver=="gmres"?gmres(op,pre,goal,remaining,used,check):
                                     minres(op,pre,goal,remaining,used,check);
            Vector candidate=x+op.right(inc);
            const double err=defect(a,b,candidate).norm();
            if (err>=residualNow.norm()) break;
            x.swap(candidate);
            if (err<=target) break;
        }
        steps+=used;
    }
    poll(check);
    // A scaled, backward-stable correction may reach working precision
    // before the target. Still require a reduction of at least 1e3 here.
    // Newton checks the original unmodified equations independently.
    const double rounding=32*std::numeric_limits<double>::epsilon()*
                          (norm+(a.cwiseAbs()*x.cwiseAbs()).norm());
    threshold=std::max(threshold,std::min(rounding,.001*norm));
    const double error=defect(a,b,x).norm();
    need(x.allFinite() && std::isfinite(error) && error<=threshold,
         "Solid linear solve did not converge. Check mesh, constraints, tolerance and iteration limit.");
    return scale.cwiseProduct(x);
}
} // namespace penta::mp::solid_detail
