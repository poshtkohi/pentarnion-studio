#include "penta/nonlinear.hpp"
#include <Eigen/SparseLU>
#include <Eigen/Cholesky>
#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id=std::size_t;
using Vector=Eigen::VectorXd;
using Matrix=Eigen::SparseMatrix<double>;
using Factor=Eigen::SparseLU<Matrix>;
using Input=std::span<const double>;
using Output=std::span<double>;
using Action=std::function<Vector(const Vector&)>;
using Entries=std::vector<JacobianEntry>;
void require(bool ok,const char* message) {
    if(!ok) throw std::invalid_argument(message);
}
void poll(const Check& check) {if(check) check();}
void storage(double bytes,Id budget) {
    if(!(bytes<=double(budget))) throw std::length_error("Multiphysics nonlinear solver exceeds the memory budget.");
}
void bounds(Id n,const Limits& limits) {
    require(n && n<=limits.maxDofs && n<=std::numeric_limits<int>::max(),
            "Invalid nonlinear dimension or DOF limit exceeded.");
    require(limits.maxIterations && limits.maxIterations<=1000000 && limits.tolerance>0 && limits.tolerance<1,
            "Invalid linear solver settings.");
    storage(160.*double(n),limits.maxBytes);
}
Input input(const Vector& x) {return {x.data(),Id(x.size())};}
Output output(Vector& x) {return {x.data(),Id(x.size())};}
Eigen::Map<const Vector> asVector(Input x) {return {x.data(),Eigen::Index(x.size())};}
double maxNorm(const Vector& x) {return x.lpNorm<Eigen::Infinity>();}

// Restarted flexible GMRES. Store each preconditioned search direction
// separately so the recomputed residual always uses the original operator.
struct Correction {Vector delta; Id steps; double residual;};
Correction gmres(const Action& apply,const Action& precondition,const Vector& rhs,
                 const Limits& limits,const Check& check) {
    const Id n=rhs.size();
    int m=int(std::min<Id>({32,n,limits.maxIterations}));
    storage((2.*m+12)*8.*n+16.*(m+1)*(m+1),limits.maxBytes);
    const double target=limits.tolerance*rhs.stableNorm();
    require(std::isfinite(target),"Nonfinite Krylov right hand side.");
    Vector delta=Vector::Zero(n),residual=rhs;
    Eigen::MatrixXd q(n,m+1),z(n,m),h(m+1,m);
    Vector c(m),s(m),g(m+1);
    Id steps=0;
    while(residual.stableNorm()>target) {
        if(steps>=limits.maxIterations) throw std::runtime_error("GMRES did not converge within the iteration limit.");
        g.setZero();
        g[0]=residual.stableNorm();
        q.col(0)=residual/g[0];
        h.setZero();
        int k=0;
        for(int j=0;j<m && steps<limits.maxIterations;++j) {
            poll(check);
            ++steps;
            if(precondition) z.col(j)=precondition(q.col(j));
            else z.col(j)=q.col(j);
            require(z.col(j).allFinite(),"Nonfinite preconditioner output.");
            Vector v=apply(z.col(j));
            require(v.allFinite(),"Nonfinite direction in Newton-Krylov method.");
            const double original=v.stableNorm();
            for(int pass=0;pass<2;++pass) for(int i=0;i<=j;++i) {
                const double a=q.col(i).dot(v);
                h(i,j)+=a;
                v-=a*q.col(i);
            }
            h(j+1,j)=v.stableNorm();
            const bool closed=h(j+1,j)<=original*std::numeric_limits<double>::epsilon();
            if(!closed) q.col(j+1)=v/h(j+1,j);
            for(int i=0;i<j;++i) {
                const double t=c[i]*h(i,j)+s[i]*h(i+1,j);
                h(i+1,j)=c[i]*h(i+1,j)-s[i]*h(i,j);
                h(i,j)=t;
            }
            const double r=std::hypot(h(j,j),h(j+1,j));
            if(!(r>0) || !std::isfinite(r)) throw std::runtime_error("Singular Krylov subspace.");
            c[j]=h(j,j)/r;
            s[j]=h(j+1,j)/r;
            h(j,j)=r;
            g[j+1]=-s[j]*g[j];
            g[j]*=c[j];
            k=j+1;
            if(closed || std::abs(g[k])<=target) break;
        }
        const Vector coeff=h.topLeftCorner(k,k).triangularView<Eigen::Upper>().solve(g.head(k));
        delta.noalias()+=z.leftCols(k)*coeff;
        require(delta.allFinite(),"Nonfinite GMRES correction.");
        residual=rhs-apply(delta);
        require(residual.allFinite(),"Nonfinite GMRES residual.");
    }
    return {std::move(delta),steps,residual.stableNorm()};
}

// Aggregate strongest unpaired neighbours. Prolongation is injection of
// one constant per aggregate, restriction is its exact transpose. Construct
// the Galerkin product by summing entries that share coarse row/column IDs.
class Aggregation {
    struct Level {Matrix a; Vector weights; std::vector<int> group;};
    std::vector<Level> levels;
    std::vector<Id> prescribed;
    Entries eliminated;
    Eigen::LDLT<Eigen::MatrixXd> coarse;
    Check check;
    Vector cycle(Id k,const Vector& r) const {
        poll(check);
        if(k==levels.size()) return coarse.solve(r);
        const auto& [a,w,group]=levels[k];
        Vector x=Vector::Zero(r.size());
        auto smooth=[&] {
            for(int i=0;i<2;++i) {
                const Vector residual=r-a*x;
                x.array()+=w.array()*residual.array();
            }
        };
        smooth();
        const Vector y=r-a*x;
        Vector restricted=Vector::Zero(k+1==levels.size()?coarse.rows():levels[k+1].a.rows());
        for(int i=0;i<r.size();++i) restricted[group[i]]+=y[i];
        const auto correction=cycle(k+1,restricted);
        for(int i=0;i<r.size();++i) x[i]+=correction[group[i]];
        smooth();
        return x;
    }
public:
    Aggregation(Matrix a,const Check& c,Id budget):check(c) {
        // Weak Dirichlet rows are unit equations. Eliminate their columns
        // from the preconditioner and transfer the known correction to
        // the free rows. The actual Krylov action stays unmodified.
        storage(96.*a.nonZeros()+80.*a.rows(),budget);
        std::vector<int> degree(a.rows());
        for(int j=0;j<a.cols();++j)
            for(Matrix::InnerIterator e(a,j);e;++e) ++degree[e.row()];
        for(int j=0;j<a.cols();++j) if(degree[j]==1 && a.coeff(j,j)==1.) {
            prescribed.push_back(Id(j));
            for(Matrix::InnerIterator e(a,j);e;++e) if(e.row()!=j) {
                eliminated.push_back({Id(e.row()),Id(j),e.value()});
                e.valueRef()=0.;
            }
        }
        a.prune(0.);
        const Matrix skew=a-Matrix(a.transpose());
        require(skew.norm()<=1.e-11*a.norm(),"AMG requires a symmetric positive definite free tangent. Try block preconditioning.");
        double kept=24.*eliminated.capacity()+8.*prescribed.capacity()+16.*skew.nonZeros()+8.*a.rows();
        while(a.rows()>24) {
            poll(check);
            const int n=int(a.rows());
            storage(kept+96.*a.nonZeros()+80.*n,budget);
            const Vector diag=a.diagonal();
            require(diag.minCoeff()>0,"AMG requires positive diagonal entries.");
            std::vector<int> group(n,-1);
            Vector weights(n);
            int count=0;
            for(int i=0;i<n;++i) {
                double sum=0,best=0;
                int mate=-1;
                for(Matrix::InnerIterator e(a,i);e;++e) {
                    sum+=std::abs(e.value());
                    if(group[i]<0 && e.row()!=i && group[e.row()]<0 && std::abs(e.value())>best) {
                        best=std::abs(e.value());
                        mate=int(e.row());
                    }
                }
                weights[i]=1.3/sum;
                if(group[i]<0) {
                    group[i]=count;
                    if(mate>=0) group[mate]=count;
                    ++count;
                }
            }
            // A diagonal matrix has no neighbours. Pair consecutive
            // unknowns instead to keep the coarse grid bounded.
            if(count==n) {
                require(a.nonZeros()==n,"AMG aggregation stalled. Use block preconditioning.");
                for(int i=0;i<n;++i) group[i]=i/2;
                count=(n+1)/2;
            }
            require(levels.size()<30,"AMG coarsening exceeded the level limit.");
            Matrix next(count,count);
            std::vector<Eigen::Triplet<double>> entries;
            entries.reserve(a.nonZeros());
            for(int i=0;i<n;++i)
                for(Matrix::InnerIterator e(a,i);e;++e)
                    entries.emplace_back(group[e.row()],group[i],e.value());
            next.setFromTriplets(entries.begin(),entries.end());
            next.prune(0.);
            kept+=16.*a.nonZeros()+56.*n;
            levels.push_back({std::move(a),std::move(weights),std::move(group)});
            a=std::move(next);
        }
        storage(kept+32.*a.rows()*a.rows(),budget);
        coarse.compute(Eigen::MatrixXd(a));
        require(coarse.info()==Eigen::Success && coarse.vectorD().minCoeff()>0,
                "AMG coarse matrix is not positive definite.");
    }
    Vector operator()(const Vector& x) const {
        Vector rhs=x;
        for(const auto& [i,j,value]:eliminated) rhs[i]-=value*x[j];
        for(Id i:prescribed) rhs[i]=0;
        Vector y=cycle(0,rhs);
        for(Id i:prescribed) y[i]=x[i];
        return y;
    }
};
Matrix assemble(const Entries& entries,Id n,Id first,Id end,Id budget,const Check& check) {
    storage(64.*entries.size()+80.*n,budget);
    std::vector<Eigen::Triplet<double>> triplets;
    triplets.reserve(entries.size());
    for(Id i=0;i<entries.size();++i) {
        if(i%8192==0) poll(check);
        const auto& [r,c,v]=entries[i];
        require(r<n && c<n && std::isfinite(v),"Invalid Jacobian entry.");
        if(r>=first && r<end && c>=first && c<end && v!=0.)
            triplets.emplace_back(int(r-first),int(c-first),v);
    }
    require(!triplets.empty() && triplets.size()<Id(std::numeric_limits<int>::max()),"Empty or oversized Jacobian block.");
    Matrix a(end-first,end-first);
    a.setFromTriplets(triplets.begin(),triplets.end());
    a.prune(0.);
    for(int i=0;i<a.nonZeros();++i)
        require(std::isfinite(a.valuePtr()[i]),"Nonfinite assembled derivative.");
    return a;
}
struct Inverse {
    Factor factor;
    Vector rows,cols;
    explicit Inverse(Matrix a,Id budget) {
        storage(192.*a.nonZeros()+512.*a.rows(),budget);
        // Two-sided equilibration preserves the physical Newton step.
        rows=Vector::Zero(a.rows());
        cols=Vector::Zero(a.cols());
        for(int j=0;j<a.cols();++j) for(Matrix::InnerIterator e(a,j);e;++e)
            rows[e.row()]=std::max(rows[e.row()],std::abs(e.value()));
        require(rows.minCoeff()>0,"Empty row in tangent. Check constraints and material laws.");
        for(int j=0;j<a.cols();++j) for(Matrix::InnerIterator e(a,j);e;++e) {
            e.valueRef()/=rows[e.row()];
            cols[j]=std::max(cols[j],std::abs(e.value()));
        }
        require(cols.minCoeff()>0,"Empty column in tangent. Check the field list.");
        for(int j=0;j<a.cols();++j) for(Matrix::InnerIterator e(a,j);e;++e)
            e.valueRef()/=cols[j];
        factor.compute(a);
        if(factor.info()!=Eigen::Success) throw std::runtime_error("Singular tangent. Check constraints or coupling blocks.");
    }
    Vector solve(const Vector& rhs) const {
        Vector y=factor.solve(rhs.cwiseQuotient(rows));
        y.array()/=cols.array();
        if(factor.info()!=Eigen::Success || !y.allFinite()) throw std::runtime_error("Sparse tangent solve failed.");
        return y;
    }
};
Action preconditioner(Matrix a,const NonlinearPlan& p,const std::vector<Id>& offsets,const Check& check,Id budget) {
    if(p.preconditioner=="amg") {
        auto amg=std::make_shared<Aggregation>(std::move(a),check,budget);
        return [amg](const Vector& x){ return (*amg)(x); };
    }
    // Keep one sparse factor per diagonal field block.
    storage(224.*a.nonZeros()+576.*a.rows()+4096.*offsets.size(),budget);
    std::vector<std::shared_ptr<Inverse>> blocks;
    for(Id i=1;i<offsets.size();++i) {
        poll(check);
        const Id start=offsets[i-1],n=offsets[i]-start;
        blocks.push_back(std::make_shared<Inverse>(a.block(start,start,n,n),budget));
    }
    return [blocks=std::move(blocks),offsets](const Vector& r) {
        Vector y(r.size());
        for(Id i=0;i<blocks.size();++i) {
            const auto start=offsets[i],n=offsets[i+1]-start;
            y.segment(start,n)=blocks[i]->solve(r.segment(start,n));
        }
        return y;
    };
}
Correction external(const Matrix& a,const Vector& rhs,const NonlinearPlan& p,Id budget) {
    storage(60.*a.nonZeros()+32.*a.rows(),budget);
    // Canonical sorted CSR. Iterate increasing column numbers and advance
    // each row's write pointer after emitting an entry.
    std::vector<std::uint64_t> rows(rhs.size()+1),columns(a.nonZeros());
    std::vector<double> values(a.nonZeros());
    for(int j=0;j<a.cols();++j) for(Matrix::InnerIterator e(a,j);e;++e)
        ++rows[e.row()+1];
    for(Id j=1;j<rows.size();++j) rows[j]+=rows[j-1];
    auto next=rows;
    for(int j=0;j<a.cols();++j) for(Matrix::InnerIterator e(a,j);e;++e) {
        const Id k=next[e.row()]++;
        columns[k]=j;
        values[k]=e.value();
    }
    Vector y=Vector::Zero(rhs.size());
    const LinearSystemView system{rows,columns,values,input(rhs),p.preconditioner,
                                  p.limits.tolerance,p.limits.maxIterations,budget};
    const Id steps=p.linearBackend(system,output(y));
    require(steps<=system.maxIterations && y.allFinite(),"Invalid external solver response.");
    const double residual=(a*y-rhs).stableNorm();
    require(residual<=p.limits.tolerance*rhs.stableNorm(),"External solve failed its true residual check.");
    return {std::move(y),steps,residual};
}
class Solver {
    const ResidualFunction& callback;
    const NonlinearPlan& p;
    const Check& check;
    std::vector<Id> blocks;
    Id budget;
    Vector evaluate(const Vector& x,Entries* entries=nullptr) const {
        poll(check);
        if(!x.allFinite()) throw std::domain_error("Nonfinite nonlinear trial state.");
        Vector f=Vector::Zero(x.size());
        callback(input(x),output(f),entries);
        if(!f.allFinite()) throw std::domain_error("Nonfinite multiphysics residual.");
        if(entries) storage(24.*entries->capacity(),budget);
        return f;
    }
    // Directional finite differences are local to the matrix-free solve.
    // If a trial leaves the constitutive domain, use the other direction.
    Vector product(const Vector& x,const Vector& f,const Vector& v) const {
        Vector y=Vector::Zero(v.size());
        if(p.product) {
            p.product(input(x),input(v),output(y));
            return y;
        }
        const double size=maxNorm(v);
        if(size==0) return y;
        double h=6.e-6*std::max(1.,maxNorm(x))/size;
        for(int i=0;i<8;++i,h*=.1) {
            std::optional<Vector> plus,minus;
            try { plus=evaluate(x+h*v); } catch(const std::domain_error&) {}
            try { minus=evaluate(x-h*v); } catch(const std::domain_error&) {}
            if(plus && minus) return (*plus-*minus)/(2*h);
            if(plus) return (*plus-f)/h;
            if(minus) return (f-*minus)/h;
        }
        throw std::runtime_error("Could not sample a valid Jacobian direction.");
    }
    // Backtrack in the selected field block. A segregated sweep need
    // not decrease the global norm until all blocks have been visited.
    void update(Vector& x,Vector& f,Id start,const Vector& delta,double target) const {
        const Id n=delta.size();
        const double norm=maxNorm(f.segment(start,n));
        for(double alpha=1;alpha>=1./65536;alpha*=.5) {
            Vector trial=x;
            trial.segment(start,n)+=alpha*delta;
            try {
                auto next=evaluate(trial);
                const double value=maxNorm(next.segment(start,n));
                if(value<=target || value<=(1.-1.e-4*alpha)*norm) {
                    x.swap(trial);
                    f.swap(next);
                    return;
                }
            } catch(const std::domain_error&) {}
        }
        throw std::runtime_error("Nonlinear line search failed. Try smaller load or time increments.");
    }
    Matrix jacobian(const Vector& x,Vector& f,Id first,Id end) const {
        Entries entries;
        f=evaluate(x,&entries);
        return assemble(entries,Id(x.size()),first,end,budget,check);
    }
public:
    Solver(const ResidualFunction& callback_,const NonlinearPlan& plan,Id n,const Check& check_):
        callback(callback_),p(plan),check(check_),budget(plan.limits.maxBytes) {
        bounds(n,p.limits);
        require(bool(callback),"Supply a residual callback.");
        require(p.tolerance>=0 && p.tolerance<1 && std::isfinite(p.absoluteTolerance) &&
                p.absoluteTolerance>=0 && (p.tolerance>0 || p.absoluteTolerance>0) &&
                p.maxIterations>0 && p.maxIterations<=10000,"Invalid nonlinear tolerance or iteration limit.");
        require(p.offsets.size()<=n+1,"Too many field blocks.");
        blocks=p.offsets.empty()?std::vector<Id>{0,n}:p.offsets;
        require(blocks.front()==0 && blocks.back()==n,"Block offsets must run from zero to the number of unknowns.");
        for(Id i=1;i<blocks.size();++i) require(blocks[i]>blocks[i-1],"Block offsets must strictly increase.");
        const auto& pc=p.preconditioner;
        if(p.method=="petsc") {
            require(bool(p.linearBackend),"PETSc requires a host linear solver adapter.");
            require(pc=="auto" || pc=="none" || pc=="ilu" || pc=="jacobi","Use auto, ilu, jacobi or none for PETSc.");
        } else if(p.method=="newton_krylov") {
            require(pc=="auto" || pc=="none" || pc=="block" || pc=="amg","Use auto, none, block or amg with Newton-Krylov.");
        } else {
            require(p.method=="newton" || p.method=="segregated","Use newton, segregated, newton_krylov or petsc.");
            require(pc=="auto" || pc=="none","Select newton_krylov or petsc to enable preconditioning.");
        }
        storage(128.*n+8.*(p.maxIterations+1),budget);
        budget-=128*n+8*(p.maxIterations+1);
    }
    NonlinearResult run(Vector x) const {
        NonlinearResult out;
        Vector f=evaluate(x);
        out.residual=maxNorm(f);
        const double target=p.absoluteTolerance+p.tolerance*out.residual;
        require(std::isfinite(target),"Nonfinite nonlinear stopping tolerance.");
        out.history.push_back(out.residual);
        while(out.residual>target) {
            if(out.iterations>=p.maxIterations)
                throw std::runtime_error("Multiphysics nonlinear iteration limit reached.");
            const Id n=x.size();
            if(p.method=="segregated") {
                for(Id k=1;k<blocks.size();++k) {
                    const Id j=blocks[k-1],len=blocks[k]-j;
                    if(maxNorm(f.segment(j,len))<=target) continue;
                    const Inverse inverse(jacobian(x,f,j,blocks[k]),budget);
                    const auto delta=inverse.solve(-f.segment(j,len));
                    update(x,f,j,delta,target);
                    ++out.linearIterations;
                }
            } else if(p.method=="newton_krylov") {
                Limits linear=p.limits;
                linear.maxBytes=budget;
                Action pc;
                if(p.preconditioner=="block" || p.preconditioner=="amg") {
                    linear.maxBytes/=2;
                    pc=preconditioner(jacobian(x,f,0,n),p,blocks,check,linear.maxBytes);
                }
                if(!p.product) linear.tolerance=std::max(1.e-5,linear.tolerance);
                const auto step=gmres([&](const Vector& v){return product(x,f,v);},pc,-f,linear,check);
                out.linearIterations+=step.steps;
                update(x,f,0,step.delta,target);
            } else {
                Matrix a=jacobian(x,f,0,n);
                if(p.method=="petsc") {
                    const auto step=external(a,-f,p,budget);
                    out.linearIterations+=step.steps;
                    update(x,f,0,step.delta,target);
                } else {
                    const auto delta=Inverse(std::move(a),budget).solve(-f);
                    ++out.linearIterations;
                    update(x,f,0,delta,target);
                }
            }
            ++out.iterations;
            out.residual=maxNorm(f);
            out.history.push_back(out.residual);
        }
        out.values.assign(x.data(),x.data()+x.size());
        return out;
    }
};
} // namespace

KrylovResult solveKrylov(const LinearAction& action,std::span<const double> rhs,const Limits& limits,const Check& check) {
    bounds(rhs.size(),limits);
    require(bool(action) && asVector(rhs).allFinite(),"Supply a linear operator and a finite right hand side.");
    const auto step=gmres([&](const Vector& v){
        Vector y=Vector::Zero(v.size());
        action(input(v),output(y));
        return y;
    },{},asVector(rhs),limits,check);
    return {{step.delta.data(),step.delta.data()+step.delta.size()},step.steps,step.residual};
}
NonlinearResult solveNonlinear(const ResidualFunction& callback,std::vector<double> initial,
                               const NonlinearPlan& p,const Check& check) {
    return Solver(callback,p,initial.size(),check).run(asVector(initial));
}
} // namespace penta::mp
