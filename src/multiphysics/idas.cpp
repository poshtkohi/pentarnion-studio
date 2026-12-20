#include "penta/idas.hpp"

#include <idas/idas.h>
#include <nvector/nvector_serial.h>
#include <sunlinsol/sunlinsol_spgmr.h>
#include <Eigen/SparseLU>
#include <Eigen/IterativeLinearSolvers>
#include <algorithm>
#include <cmath>
#include <exception>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace penta::mp {
namespace {
static_assert(std::is_same_v<sunrealtype,double>,"Multiphysics requires double-precision SUNDIALS.");
using Id=std::size_t;
using Vector=Eigen::VectorXd;
using Sparse=Eigen::SparseMatrix<double>;

void require(bool condition,const char* message) {
    if (!condition) throw std::invalid_argument(message);
}
bool same(double a,double b) {
    return std::abs(a-b)<=8*std::numeric_limits<double>::epsilon()*std::max(std::abs(a),std::abs(b));
}
bool finite(StateView v) {
    return std::all_of(v.begin(),v.end(),[](double x){return std::isfinite(x);});
}
std::span<double> view(N_Vector v) {
    return {N_VGetArrayPointer(v),static_cast<Id>(N_VGetLength(v))};
}
Eigen::Map<Vector> mapped(N_Vector v) {
    return Eigen::Map<Vector>(N_VGetArrayPointer(v),N_VGetLength(v));
}

struct Resources {
    SUNContext context=nullptr;
    N_Vector state=nullptr,rate=nullptr,mask=nullptr,work=nullptr,weights=nullptr;
    SUNLinearSolver linear=nullptr;
    void* solver=nullptr;

    ~Resources() {
        if (solver) IDAFree(&solver);
        if (linear) SUNLinSolFree(linear);
        for (auto v:{weights,work,mask,rate,state}) if (v) N_VDestroy(v);
        if (context) SUNContext_Free(&context);
    }
    void allocate(Id n) {
        if (SUNContext_Create(SUN_COMM_NULL,&context)) throw std::runtime_error("Cannot create IDAS context.");
        for (auto* v:{&state,&rate,&mask,&work,&weights}) {
            *v=N_VNew_Serial(static_cast<sunindextype>(n),context);
            if (!*v) throw std::bad_alloc();
        }
        solver=IDACreate(context);
        linear=SUNLinSol_SPGMR(state,SUN_PREC_LEFT,static_cast<int>(std::min<Id>(n,32)),context);
        if (!solver || !linear) throw std::bad_alloc();
    }
};

// Use the analytic Jacobian for the current matrix-vector product. IDAS
// refreshes the left preconditioner independently, on its own setup schedule.
// Scale the factorisation by rows and columns to balance mixed SI units.
struct Linear {
    Sparse jac;
    Vector rows,cols;
    Eigen::SparseLU<Sparse> lu;
    Eigen::IncompleteLUT<double> ilu;
    bool exact=false;
    Id budget=0;

    void assemble(const AdaptiveProblem& p,double t,N_Vector y,N_Vector yp,double cj) {
        const int n=static_cast<int>(p.initial.size());
        std::vector<Eigen::Triplet<double>> entries;
        p.jacobian(t,view(y),view(yp),cj,[&](Id i,Id j,double v) {
            require(i<Id(n) && j<Id(n),"Adaptive Jacobian index out of range.");
            if (v==0) return;
            if (!std::isfinite(v)) throw std::domain_error("Nonfinite adaptive Jacobian entry.");
            if (entries.size()>=budget/64 || entries.size()>=Id(std::numeric_limits<int>::max()))
                throw std::length_error("Adaptive sparse assembly exceeds the memory budget.");
            entries.emplace_back(static_cast<int>(i),static_cast<int>(j),v);
        });
        jac.resize(n,n);
        jac.setFromTriplets(entries.begin(),entries.end());
        if (!jac.coeffs().allFinite()) throw std::domain_error("Nonfinite assembled adaptive Jacobian.");
    }

    void factor() {
        const int n=static_cast<int>(jac.rows());
        Sparse a=jac;
        rows=Vector::Zero(n);
        cols=Vector::Zero(n);
        for (int j=0;j<n;++j) for (Sparse::InnerIterator it(a,j);it;++it)
            rows[it.row()]=std::max(rows[it.row()],std::abs(it.value()));
        if (rows.minCoeff()==0) throw std::domain_error("Zero row in adaptive Jacobian.");
        for (int j=0;j<n;++j) {
            for (Sparse::InnerIterator it(a,j);it;++it) {
                it.valueRef()/=rows[it.row()];
                cols[j]=std::max(cols[j],std::abs(it.value()));
            }
            if (!cols[j]) throw std::domain_error("Zero column in adaptive Jacobian.");
            for (Sparse::InnerIterator it(a,j);it;++it) it.valueRef()/=cols[j];
        }
        exact=n<=4096 && 48ULL*n*n+2048ULL*n+65536<=budget;
        if (exact) {
            lu.compute(a);
            if (lu.info()!=Eigen::Success) throw std::domain_error("Singular adaptive sparse Jacobian.");
        } else {
            if (Id(a.nonZeros())>budget/192)
                throw std::length_error("Adaptive preconditioner exceeds the memory budget.");
            ilu.setDroptol(1e-6);
            ilu.setFillfactor(6);
            ilu.compute(a);
            if (ilu.info()!=Eigen::Success) throw std::domain_error("Incomplete sparse factorisation failed.");
        }
    }

    void apply(N_Vector b,N_Vector x) const {
        const Vector scaled=mapped(b).cwiseQuotient(rows);
        if (exact) mapped(x)=lu.solve(scaled);
        else mapped(x)=ilu.solve(scaled);
        mapped(x).array()/=cols.array();
        if (!mapped(x).allFinite()) throw std::domain_error("Nonfinite adaptive preconditioner solve.");
    }
};

struct Driver {
    const AdaptiveProblem& p;
    const AdaptiveOptions& o;
    std::vector<double> outputs;
    std::vector<ScheduledAction> scheduled;
    Id next=0;
    std::vector<Id> roots;
    std::vector<int> directions,fired;
    std::vector<double> last;
    std::exception_ptr failure,recoverable;
    std::string error;
    Linear linear;
    AdaptiveReport report;
    long iterations=0,failures=0,convergence=0;
    Resources r;

    Driver(const AdaptiveProblem& problem,const AdaptiveOptions& options)
      : p(problem),o(options),outputs(adaptiveTimes(o,p.initial.size())),scheduled(scheduleEvents(p.events,o)),
        last(p.events.size(),-std::numeric_limits<double>::infinity()) {
        const auto n=p.initial.size();
        require(p.residual && p.jacobian,"Provide residual and sparse Jacobian callbacks.");
        require(p.differential.size()==n && (p.derivative.empty() || p.derivative.size()==n),
                "Inconsistent adaptive state, mask or derivative lengths.");
        require(finite(p.initial) && finite(p.derivative),"Nonfinite initial state or rate.");
        require(std::all_of(p.differential.begin(),p.differential.end(),[](int k){return k==0 || k==1;}) &&
                std::find(p.differential.begin(),p.differential.end(),1)!=p.differential.end(),
                "Specify a 0/1 differential mask with at least one dynamic degree of freedom.");
        const auto bytes=65536+1024*n+80*o.maxSteps+64*o.maxEvents;
        if (o.maxBytes<=bytes) throw std::length_error("Adaptive history and solver workspace exceed the memory budget.");
        linear.budget=o.maxBytes-bytes;
        for (Id i=0;i<p.events.size();++i) if (p.events[i].root) {
            roots.push_back(i);
            directions.push_back(p.events[i].direction);
        }
        fired.resize(roots.size());
    }

    void poll() const { if (p.check) p.check(); }
    void ok(int code,const char* what) {
        if (failure) std::rethrow_exception(failure);
        if (code>=0) return;
        if (recoverable) std::rethrow_exception(recoverable);
        throw std::runtime_error("IDAS "+std::string(what)+" failed ("+std::to_string(code)+"). "+error);
    }
    static void message(int,const char*,const char*,const char* msg,SUNErrCode,void* raw,SUNContext) noexcept {
        try { static_cast<Driver*>(raw)->error=msg?msg:"IDAS error."; }
        catch (...) {}
    }

    // No C++ exception may cross a C callback. Domain failures during
    // Newton iteration request a retry, cancellation remains terminal.
    template<class Callback>
    static int guard(void* raw,Callback fn,bool trial=true) noexcept {
        auto& d=*static_cast<Driver*>(raw);
        if (d.failure) return -1;
        try {
            d.poll();
            try { fn(d); }
            catch (const std::domain_error&) {
                if (!trial) throw;
                d.recoverable=std::current_exception();
                return 1;
            }
            return 0;
        } catch (...) { d.failure=std::current_exception(); return -1; }
    }
    static int residual(double t,N_Vector y,N_Vector yp,N_Vector output,void* raw) noexcept {
        return guard(raw,[&](Driver& d) {
            N_VConst(std::numeric_limits<double>::quiet_NaN(),output);
            d.p.residual(t,view(y),view(yp),view(output));
            if (!finite(view(output))) throw std::domain_error("Nonfinite adaptive residual.");
        });
    }
    static int prepare(double t,N_Vector y,N_Vector yp,N_Vector,double cj,void* raw) noexcept {
        return guard(raw,[&](Driver& d) {
            d.linear.assemble(d.p,t,y,yp,cj);
            d.linear.factor();
        });
    }
    static int precondition(double,N_Vector,N_Vector,N_Vector,N_Vector b,N_Vector x,double,double,void* raw) noexcept {
        return guard(raw,[&](Driver& d){d.linear.apply(b,x);});
    }
    static int setup(double t,N_Vector y,N_Vector yp,N_Vector,double cj,void* raw) noexcept {
        return guard(raw,[&](Driver& d){d.linear.assemble(d.p,t,y,yp,cj);});
    }
    static int product(double,N_Vector,N_Vector,N_Vector,N_Vector v,N_Vector out,double,void* raw,
                       N_Vector,N_Vector) noexcept {
        return guard(raw,[&](Driver& d) {
            mapped(out).noalias()=d.linear.jac*mapped(v);
            if (!finite(view(out))) throw std::domain_error("Nonfinite adaptive Jacobian product.");
        });
    }
    static int root(double t,N_Vector y,N_Vector,double* values,void* raw) noexcept {
        return guard(raw,[&](Driver& d) {
            for (Id k=0;k<d.roots.size();++k) {
                const auto id=d.roots[k];
                values[k]=t==d.last[id]?0:d.p.events[id].root(t,view(y));
                require(std::isfinite(values[k]),"Nonfinite state event function.");
            }
        },false);
    }

    void init() {
        poll();
        r.allocate(p.initial.size());
        ok(SUNContext_ClearErrHandlers(r.context),"context");
        ok(SUNContext_PushErrHandler(r.context,message,this),"error handler");
        for (Id i=0;i<p.initial.size();++i) {
            view(r.state)[i]=p.initial[i];
            view(r.rate)[i]=p.derivative.empty()?0.:p.derivative[i];
            view(r.mask)[i]=p.differential[i];
            view(r.work)[i]=o.atol.size()==1?o.atol.front():o.atol[i];
        }
        ok(IDAInit(r.solver,residual,o.start,r.state,r.rate),"initialisation");
        ok(IDASetUserData(r.solver,this),"user data");
        ok(IDASetId(r.solver,r.mask),"mask");
        ok(IDASVtolerances(r.solver,o.rtol,r.work),"tolerances");
        ok(IDASetMaxNumSteps(r.solver,static_cast<long>(o.maxSteps)),"step limit");
        ok(IDASetMaxNonlinIters(r.solver,o.maxNewtonIterations),"Newton limit");
        ok(IDASetMaxNumItersIC(r.solver,o.maxInitialIterations),"initial Newton limit");
        ok(IDASetMaxNumJacsIC(r.solver,10),"initial Jacobian limit");
        if (o.minStep) ok(IDASetMinStep(r.solver,o.minStep),"minimum step");
        if (o.maxStep) ok(IDASetMaxStep(r.solver,o.maxStep),"maximum step");
        ok(SUNLinSol_SPGMRSetMaxRestarts(r.linear,5),"Krylov restarts");
        ok(IDASetLinearSolver(r.solver,r.linear,nullptr),"sparse linear solver");
        ok(IDASetPreconditioner(r.solver,prepare,precondition),"sparse preconditioner");
        ok(IDASetJacTimes(r.solver,setup,product),"analytic Jacobian product");
        if (!roots.empty()) {
            ok(IDARootInit(r.solver,static_cast<int>(roots.size()),root),"root initialisation");
            ok(IDASetRootDirection(r.solver,directions.data()),"root direction");
            ok(IDASetNoInactiveRootWarn(r.solver),"root options");
        }
    }

    void restart(double t,bool event) {
        recoverable={};
        if (t!=o.start) {
            ok(IDAClearStopTime(r.solver),"clear previous stop time");
            ok(IDAReInit(r.solver,t,r.state,r.rate),"event restart");
        }
        if (o.initialStep) ok(IDASetInitStep(r.solver,o.initialStep),"initial step");
        if (o.consistent || event) {
            // At a final-time discontinuity the target is only used to
            // estimate the IC scale. No time step is taken beyond the end.
            const auto sample=std::upper_bound(outputs.begin(),outputs.end(),t);
            double target=sample==outputs.end()?outputs[outputs.size()-2]:*sample;
            if (next<scheduled.size()) target=std::min(target,scheduled[next].time);
            if (o.initialStep && t<o.end && t+o.initialStep>t) target=std::min(target,t+o.initialStep);
            // IDACalcIC uses a pseudo-time step to scale rate corrections.
            // A study horizon many orders larger than a reaction time can
            // stall its line search. Retry from the original initial guess
            // with a shorter IC scale, without changing integration tolerances.
            for (int retry=0;;++retry) {
                const int status=IDACalcIC(r.solver,IDA_YA_YDP_INIT,target);
                const double shorter=std::lerp(t,target,.001);
                if (failure || (status!=IDA_CONV_FAIL && status!=IDA_LINESEARCH_FAIL) ||
                    retry==4 || std::abs(shorter-t)<=128*std::numeric_limits<double>::epsilon()*std::abs(t)) {
                    ok(status,"consistent initialisation");
                    break;
                }
                poll();
                target=shorter;
                error.clear();
                recoverable={};
                ok(IDAReInit(r.solver,t,r.state,r.rate),"retry initialisation");
            }
            ok(IDAGetConsistentIC(r.solver,r.state,r.rate),"consistent values");
            require(finite(view(r.state)) && finite(view(r.rate)),"Nonfinite consistent state.");
        }
        ok(IDAGetNumNonlinSolvIters(r.solver,&iterations),"initial Newton count");
        ok(IDAGetNumErrTestFails(r.solver,&failures),"initial error count");
        ok(IDAGetNumStepSolveFails(r.solver,&convergence),"initial solve failure count");
    }

    // Merge simultaneous scheduled actions and localised roots. A frame
    // at that time represents the new state after all declared actions.
    bool actions(double t,bool atRoot) {
        std::vector<Id> pending;
        if (atRoot) {
            ok(IDAGetRootInfo(r.solver,fired.data()),"root information");
            for (Id j=0;j<fired.size();++j) if (fired[j]) pending.push_back(roots[j]);
            require(!pending.empty(),"IDAS reported an event without an active root.");
        }
        while (next<scheduled.size() && same(t,scheduled[next].time))
            pending.push_back(scheduled[next++].index);
        if (pending.empty()) return false;
        std::sort(pending.begin(),pending.end());
        if (report.eventTimes.size()+pending.size()>o.maxEvents)
            throw std::length_error("Adaptive event limit reached.");
        for (const auto i:pending) {
            require(last[i]<t,"Repeated event at the same time. Check for chattering.");
            poll();
            p.events[i].action(t);
            last[i]=t;
            report.eventTimes.push_back(t);
            report.eventIndices.push_back(i);
        }
        return true;
    }

    void record(double previous,double reached) {
        int order{};
        long count{},failed{},retries{};
        ok(IDAGetLastOrder(r.solver,&order),"BDF order");
        ok(IDAGetNumNonlinSolvIters(r.solver,&count),"Newton count");
        ok(IDAGetNumErrTestFails(r.solver,&failed),"error test failures");
        ok(IDAGetNumStepSolveFails(r.solver,&retries),"step solve failures");
        ok(IDAGetErrWeights(r.solver,r.weights),"error weights");
        ok(IDAGetEstLocalErrors(r.solver,r.work),"estimated local errors");
        const double err=N_VWrmsNorm(r.work,r.weights);
        require(std::isfinite(err),"Nonfinite adaptive error estimate.");
        report.times.push_back(reached);
        report.steps.push_back(reached-previous);
        report.errors.push_back(err);
        report.orders.push_back(order);
        report.iterations.push_back(static_cast<double>(count-iterations));
        report.errorFailures+=static_cast<Id>(failed-failures);
        report.convergenceFailures+=static_cast<Id>(retries-convergence);
        iterations=count;
        failures=failed;
        convergence=retries;
    }

    AdaptiveReport run() {
        init();
        double t=o.start;
        restart(t,actions(t,false));
        for (double output:outputs) {
            while (t<output) {
                double stop=output;
                if (next<scheduled.size() && scheduled[next].time<stop && !same(scheduled[next].time,stop))
                    stop=scheduled[next].time;
                ok(IDASetStopTime(r.solver,stop),"strict output stop");
                while (t<stop) {
                    if (report.steps.size()>=o.maxSteps)
                        throw std::length_error("Adaptive time step limit reached.");
                    poll();
                    recoverable={};
                    double reached=t;
                    const int flag=IDASolve(r.solver,stop,&reached,r.state,r.rate,IDA_ONE_STEP);
                    ok(flag,"adaptive integration");
                    require(flag==IDA_SUCCESS || flag==IDA_ROOT_RETURN || flag==IDA_TSTOP_RETURN,
                            "Unexpected IDAS return.");
                    if (same(reached,stop)) reached=stop;
                    require(reached>t && reached<=stop,"Adaptive time integration did not advance to its target.");
                    require(finite(view(r.state)) && finite(view(r.rate)),"Nonfinite adaptive solution.");
                    record(t,reached);
                    t=reached;
                    if (actions(t,flag==IDA_ROOT_RETURN)) {
                        restart(t,true);
                        break;
                    }
                }
            }
            poll();
            if (p.frame) p.frame(t,view(r.state),view(r.rate));
        }
        report.rejected=report.errorFailures+report.convergenceFailures;
        return std::move(report);
    }
};
} // namespace

AdaptiveReport solveAdaptive(const AdaptiveProblem& problem,const AdaptiveOptions& options) {
    return Driver(problem,options).run();
}
} // namespace penta::mp
