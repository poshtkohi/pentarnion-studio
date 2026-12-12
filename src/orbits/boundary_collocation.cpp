#include "boundary_value.hpp"
#include "orbits_module.hpp"
#include "runtime/thread_budget.hpp"

#include <Eigen/LU>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <numeric>

namespace penta::orbits {
namespace {
using Clock=std::chrono::steady_clock;
using Matrix=Eigen::MatrixXd;
using RowMatrix=Eigen::Matrix<double,Eigen::Dynamic,Eigen::Dynamic,Eigen::RowMajor>;
using Vector=Eigen::VectorXd;
using Vectors=std::vector<Vector>;

struct HermiteInterval {
    double t0,t1;
    const Vector& y0;
    const Vector& y1;
    const Vector& f0;
    const Vector& f1;

    Vector evaluate(double s) const {
        const double h=t1-t0;
        return y0+s*s*(3-2*s)*(y1-y0)+h*s*(1-s)*((1-s)*f0-s*f1);
    }

    Vector derivative(double s) const {
        return (6*s*(1-s)/(t1-t0))*(y1-y0)+(1-s)*(1-3*s)*f0+s*(3*s-2)*f1;
    }
};

struct Mesh {
    std::vector<double> knots;
    Vectors nodes;
    std::vector<std::size_t> originalIndices;
};

struct Collocation {
    const ode::PreparedModel& model;
    double gamma;
    const std::vector<double>& parameters;
    const BoundaryValueOptions& options;
    const ode::NativeOptions& native;
    BoundaryValueResult& result;
    Clock::time_point started=Clock::now();

    void check() const {
        if(native.cancellation&&native.cancellation->load(std::memory_order_relaxed))
            throw Error(3,"Boundary collocation cancelled.");
        if(std::chrono::duration<double>(Clock::now()-started).count()>=options.maximumSeconds)
            throw Error(7,"Boundary collocation reached the wall-time limit.");
    }

    void evaluate(double time,const Vector& state,Vector& rhs,RowMatrix* jacobian=nullptr) {
        check();
        if(result.rhsEvaluations>=options.maxRhsEvaluations)
            throw Error(7,"Boundary collocation reached the right-hand-side evaluation limit.");
        if(!state.allFinite())throw Error(2,"A collocation state is nonfinite.");
        const auto n=static_cast<std::size_t>(state.size());
        rhs.resize(state.size());
        ++result.rhsEvaluations;
        if(jacobian) {
            jacobian->resize(state.size(),state.size());
            model.evaluateJacobian(gamma,time,{state.data(),n},parameters,{rhs.data(),n},
                                   {jacobian->data(),n*n},native);
        } else {
            model.evaluateValues(gamma,time,{state.data(),n},parameters,{rhs.data(),n},native);
        }
        if(!rhs.allFinite()||(jacobian&&!jacobian->allFinite()))
            throw Error(2,"The collocation RHS or its Jacobian is nonfinite.");
    }

    Vectors slopes(const Mesh& mesh) {
        Vectors values(mesh.knots.size());
        for(std::size_t i=0;i<mesh.knots.size();++i)evaluate(mesh.knots[i],mesh.nodes[i],values[i]);
        return values;
    }

    Matrix constraints(const Mesh& mesh) const {
        const auto n=mesh.nodes.front().size();
        Matrix boundary=Matrix::Zero(n,n*static_cast<Eigen::Index>(mesh.knots.size()));
        if(options.nodeConstraints.empty()) {
            boundary.leftCols(n)=Eigen::Map<const RowMatrix>(options.left.data(),n,n);
            boundary.rightCols(n)=Eigen::Map<const RowMatrix>(options.right.data(),n,n);
        } else {
            const auto sourceWidth=n*static_cast<Eigen::Index>(options.knots.size());
            const Eigen::Map<const RowMatrix> original(options.nodeConstraints.data(),n,sourceWidth);
            for(std::size_t i=0;i<mesh.originalIndices.size();++i)
                boundary.middleCols(n*static_cast<Eigen::Index>(mesh.originalIndices[i]),n)=
                    original.middleCols(n*static_cast<Eigen::Index>(i),n);
        }
        return boundary;
    }

    Vector residual(const Mesh& mesh,const Matrix& boundary,Matrix* jacobian) {
        const auto n=mesh.nodes.front().size();
        const auto count=mesh.knots.size();
        const auto size=n*static_cast<Eigen::Index>(count);
        Vectors rhs(count);
        std::vector<RowMatrix> derivative(jacobian?count:0);
        Vector packed(size),defect(size);
        if(jacobian)jacobian->setZero(size,size);
        const Matrix eye=Matrix::Identity(n,n);
        for(std::size_t i=0;i<count;++i) {
            packed.segment(static_cast<Eigen::Index>(i)*n,n)=mesh.nodes[i];
            evaluate(mesh.knots[i],mesh.nodes[i],rhs[i],jacobian?&derivative[i]:nullptr);
        }
        for(std::size_t i=0;i+1<count;++i) {
            const auto column=static_cast<Eigen::Index>(i)*n;
            const double h=mesh.knots[i+1]-mesh.knots[i];
            const double mid=std::midpoint(mesh.knots[i],mesh.knots[i+1]);
            if(!(mesh.knots[i]<mid&&mid<mesh.knots[i+1]))
                throw Error(1,"Collocation midpoints must be distinguishable at binary64 precision.");
            const Vector center=(mesh.nodes[i]/2+mesh.nodes[i+1]/2)+(h/8)*(rhs[i]-rhs[i+1]);
            Vector fmid;
            RowMatrix jmid;
            evaluate(mid,center,fmid,jacobian?&jmid:nullptr);
            defect.segment(column,n)=mesh.nodes[i+1]-mesh.nodes[i]-(h/6)*(rhs[i]+4*fmid+rhs[i+1]);
            if(!jacobian)continue;
            const Matrix dLeft=eye/2+(h/8)*derivative[i];
            const Matrix dRight=eye/2-(h/8)*derivative[i+1];
            jacobian->block(column,column,n,n)=-eye-(h/6)*(derivative[i]+4*jmid*dLeft);
            jacobian->block(column,column+n,n,n)=eye-(h/6)*(derivative[i+1]+4*jmid*dRight);
        }
        defect.tail(n)=boundary*packed-Eigen::Map<const Vector>(options.target.data(),n);
        if(jacobian)jacobian->bottomRows(n)=boundary;
        if(!defect.allFinite()||(jacobian&&!jacobian->allFinite()))
            throw Error(2,"The collocation residual or its Jacobian is nonfinite.");
        return defect;
    }

    bool newton(Mesh& mesh) {
        const auto boundary=constraints(mesh);
        const auto n=mesh.nodes.front().size();
        const auto size=boundary.cols();
        Matrix jacobian;
        for(std::size_t iteration=0;iteration<=options.maxIterations;++iteration) {
            check();
            const auto candidate=residual(mesh,boundary,&jacobian);
            result.collocationResidual=candidate.head(size-n).lpNorm<Eigen::Infinity>();
            result.boundaryResidual=candidate.tail(n).lpNorm<Eigen::Infinity>();
            const double norm=candidate.lpNorm<Eigen::Infinity>();
            result.history.insert(result.history.end(),{static_cast<double>(result.iterations),norm,0});
            const auto unknowns=static_cast<std::size_t>(size);
            if(native.chargeOperations)native.chargeOperations(unknowns*unknowns*unknowns);
            Vector correction;
            bool fullRank=false;
            runtime::ThreadBudget::instance().withReservation([&]{
                Eigen::FullPivLU<Matrix> decomposition(jacobian);
                fullRank=decomposition.rank()==size;
                result.rcond=fullRank?decomposition.rcond():0;
                if(fullRank&&norm>options.tolerance&&iteration<options.maxIterations)
                    correction=decomposition.solve(-candidate);
            });
            if(!fullRank){result.status="rank_deficient";return false;}
            if(norm<=options.tolerance)return true;
            if(iteration==options.maxIterations){result.status="iteration_limit";return false;}
            if(!correction.allFinite()){result.status="invalid_newton_step";return false;}
            auto trial=mesh;
            double damping=1;
            bool accepted=false;
            for(unsigned attempt=0;attempt<10;++attempt,damping*=.5) {
                for(std::size_t i=0;i<mesh.nodes.size();++i)
                    trial.nodes[i]=mesh.nodes[i]+damping*correction.segment(static_cast<Eigen::Index>(i)*n,n);
                if(std::any_of(trial.nodes.begin(),trial.nodes.end(),[](const Vector& point){return !point.allFinite();}))
                    continue;
                try {
                    const auto next=residual(trial,boundary,nullptr).lpNorm<Eigen::Infinity>();
                    if(next>=norm*(1-damping*1e-4))continue;
                } catch(const ode::OdeError& err) {
                    if(!err.recoverableMath())throw;
                    continue;
                }
                mesh.nodes.swap(trial.nodes);
                result.history.back()=damping;
                ++result.iterations;
                accepted=true;
                break;
            }
            if(!accepted){result.status="line_search_failed";return false;}
        }
        throw Error(4,"Collocation iteration left its bounded Newton loop unexpectedly.");
    }

    void sampleDefects(const Mesh& mesh,const Vectors& rhs) {
        // Four Gauss–Legendre points independent of the Lobatto collocation sites.
        constexpr std::array nodes{0.06943184420297371,0.33000947820757187,0.6699905217924281,0.9305681557970262};
        result.intervalDefects.assign(mesh.knots.size()-1,0);
        for(std::size_t i=0;i+1<mesh.knots.size();++i) {
            const HermiteInterval interval{mesh.knots[i],mesh.knots[i+1],mesh.nodes[i],mesh.nodes[i+1],rhs[i],rhs[i+1]};
            double previous=interval.t0;
            for(const double node:nodes) {
                const auto t=std::lerp(interval.t0,interval.t1,node);
                if(!(previous<t&&t<interval.t1))
                    throw Error(1,"Defect check points must be distinguishable at binary64 precision.");
                const double s=(t-interval.t0)/(interval.t1-interval.t0);
                const Vector state=interval.evaluate(s);
                Vector predicted;
                evaluate(t,state,predicted);
                const auto observed=(interval.derivative(s)-predicted).lpNorm<Eigen::Infinity>();
                if(!std::isfinite(observed))throw Error(2,"The sampled collocation defect is nonfinite.");
                result.intervalDefects[i]=std::max(result.intervalDefects[i],observed);
                previous=t;
            }
        }
        result.defectResidual=*std::max_element(result.intervalDefects.begin(),result.intervalDefects.end());
        result.defectChecked=true;
        result.meshHistory.insert(result.meshHistory.end(),{static_cast<double>(mesh.knots.size()),
            result.boundaryResidual,result.collocationResidual,result.defectResidual});
    }
};

bool refine(Mesh& mesh,const Vectors& rhs,const BoundaryValueOptions& options,const BoundaryValueResult& result) {
    const auto n=mesh.knots.size();
    if(n>=options.maxKnots)return false;
    std::vector<std::size_t> order(n-1);
    std::iota(order.begin(),order.end(),0);
    std::stable_sort(order.begin(),order.end(),[&](auto i,auto j){return result.intervalDefects[i]>result.intervalDefects[j];});
    std::vector<bool> marked(n-1,false);
    std::size_t markedCount=0;
    for(const auto i:order) {
        if(result.intervalDefects[i]<=options.defectTolerance||markedCount>=options.maxKnots-n)break;
        const double mid=std::midpoint(mesh.knots[i],mesh.knots[i+1]);
        if(!(mesh.knots[i]<mid&&mid<mesh.knots[i+1]))continue;
        marked[i]=true;
        ++markedCount;
    }
    if(!markedCount)return false;
    Mesh refined;
    refined.originalIndices.resize(mesh.originalIndices.size());
    std::size_t original=0;
    for(std::size_t i=0;i<n;++i) {
        if(original<mesh.originalIndices.size()&&mesh.originalIndices[original]==i)
            refined.originalIndices[original++]=refined.knots.size();
        refined.knots.push_back(mesh.knots[i]);
        refined.nodes.push_back(mesh.nodes[i]);
        if(i==n-1||!marked[i])continue;
        const HermiteInterval interval{mesh.knots[i],mesh.knots[i+1],mesh.nodes[i],mesh.nodes[i+1],rhs[i],rhs[i+1]};
        const double mid=std::midpoint(interval.t0,interval.t1);
        refined.knots.push_back(mid);
        refined.nodes.push_back(interval.evaluate((mid-interval.t0)/(interval.t1-interval.t0)));
    }
    mesh=std::move(refined);
    return true;
}

void retainSamples(const Mesh& mesh,const Vectors& rhs,std::size_t samples,BoundaryValueResult& result) {
    result.knots=mesh.knots;
    for(const auto& node:mesh.nodes)
        result.nodes.insert(result.nodes.end(),node.data(),node.data()+node.size());
    for(std::size_t i=0;i+1<mesh.knots.size();++i) {
        const HermiteInterval interval{mesh.knots[i],mesh.knots[i+1],mesh.nodes[i],mesh.nodes[i+1],rhs[i],rhs[i+1]};
        for(std::size_t j=0;j<samples;++j) {
            const auto t=std::lerp(interval.t0,interval.t1,static_cast<double>(j)/static_cast<double>(samples));
            if((!result.times.empty()&&result.times.back()>=t)||t>=interval.t1)
                throw Error(1,"Collocation output times must be distinguishable at binary64 precision.");
            const auto state=j==0?interval.y0:interval.evaluate((t-interval.t0)/(interval.t1-interval.t0));
            if(!state.allFinite())throw Error(2,"The collocation interpolant produced a nonfinite output.");
            result.times.push_back(t);
            result.states.insert(result.states.end(),state.data(),state.data()+state.size());
        }
    }
    result.times.push_back(mesh.knots.back());
    const auto& last=mesh.nodes.back();
    result.states.insert(result.states.end(),last.data(),last.data()+last.size());
}
}

BoundaryValueResult solveBoundaryCollocation(const ode::PreparedModel& model,double gamma,
    const std::vector<double>& initial,const std::vector<double>& parameters,
    const BoundaryValueOptions& options,const ode::NativeOptions& native) {
    const auto n=static_cast<Eigen::Index>(initial.size());
    Mesh mesh;
    mesh.knots=options.knots;
    mesh.originalIndices.resize(mesh.knots.size());
    std::iota(mesh.originalIndices.begin(),mesh.originalIndices.end(),0);
    for(std::size_t i=0;i<mesh.knots.size();++i) {
        const auto* source=options.nodeGuess.empty()?initial.data():options.nodeGuess.data()+i*initial.size();
        mesh.nodes.emplace_back(Eigen::Map<const Vector>(source,n));
    }
    BoundaryValueResult result;
    result.cacheKey=model.key();
    result.cacheHit=model.cacheHit();
    Collocation solver{model,gamma,parameters,options,native,result};
    Vectors rhs;
    for(;;) {
        const bool solved=solver.newton(mesh);
        rhs=solver.slopes(mesh);
        solver.sampleDefects(mesh,rhs);
        if(!solved)break;
        if(result.defectResidual<=options.defectTolerance) {
            result.converged=result.verified=true;
            result.status="converged";
            break;
        }
        if(result.refinements>=options.maxRefinements){result.status="refinement_limit";break;}
        if(!refine(mesh,rhs,options,result)){result.status="mesh_limit";break;}
        ++result.refinements;
    }
    solver.check();
    retainSamples(mesh,rhs,options.samplesPerInterval,result);
    return result;
}

} // namespace penta::orbits
