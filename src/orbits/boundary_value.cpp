#include "boundary_value.hpp"
#include "orbits_module.hpp"
#include "runtime/thread_budget.hpp"

#include <Eigen/LU>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iterator>
#include <limits>

namespace penta::orbits {
namespace {
using Clock=std::chrono::steady_clock;
using Matrix=Eigen::MatrixXd;
using RowMatrix=Eigen::Matrix<double,Eigen::Dynamic,Eigen::Dynamic,Eigen::RowMajor>;
using Vector=Eigen::VectorXd;

bool finite(const std::vector<double>& values) {
    return std::all_of(values.begin(),values.end(),[](double value){return std::isfinite(value);});
}

struct Shots {
    const ode::PreparedModel& model;
    double gamma;
    const std::vector<double>& parameters;
    const BoundaryValueOptions& options;
    const ode::NativeOptions& native;
    BoundaryValueResult& result;
    Clock::time_point started=Clock::now();

    double remainingTime() const {
        if(native.cancellation&&native.cancellation->load(std::memory_order_relaxed))
            throw Error(3,"Boundary-value solve cancelled.");
        const auto left=options.maximumSeconds-std::chrono::duration<double>(Clock::now()-started).count();
        if(left<=0)throw Error(7,"Boundary-value solve reached its wall-time limit.");
        return left;
    }

    void charge(std::size_t work) const {
        remainingTime();
        if(native.chargeOperations)native.chargeOperations(work);
    }

    std::shared_ptr<const ode::Solution> shoot(const Vector& seed,std::size_t interval,bool tangent,bool verify) {
        charge(static_cast<std::size_t>(seed.size()*seed.size()));
        auto settings=options.solver;
        const auto width=static_cast<std::size_t>(seed.size());
        if(result.steps>=options.solver.maxSteps)
            throw Error(7,"Boundary-value solve reached its total integration step limit.");
        settings.maxSteps=options.solver.maxSteps-result.steps;
        settings.maximumWallSeconds=remainingTime();
        settings.t0=options.knots[interval];
        settings.t1=options.knots[interval+1];
        settings.sampleStep=settings.t1-settings.t0;
        settings.denseOutput=false;
        const auto sections=verify?options.samplesPerInterval:std::size_t{1};
        settings.maxSamples=sections+1;
        settings.outputTimes.resize(sections+1);
        for(std::size_t i=0;i<=sections;++i)
            settings.outputTimes[i]=std::lerp(settings.t0,settings.t1,static_cast<double>(i)/static_cast<double>(sections));
        if(std::adjacent_find(settings.outputTimes.begin(),settings.outputTimes.end(),std::greater_equal<double>{})!=
           settings.outputTimes.end())
            throw Error(1,"Boundary-value sample times must be distinguishable at binary64 precision.");
        settings.sensitivityParameters.clear();
        settings.sensitivityInitial.clear();
        if(tangent) {
            settings.sensitivityParameters.assign(width,-1);
            settings.sensitivityInitial.assign(width*width,0);
            for(std::size_t i=0;i<width;++i)settings.sensitivityInitial[i*width+i]=1;
        }
        if(verify) {
            settings.rtol*=.25;
            settings.atol*=.25;
        }
        const std::vector<double> initial(seed.data(),seed.data()+seed.size());
        ++result.flowEvaluations;
        const auto solution=model.solve(gamma,initial,parameters,settings,native);
        result.steps+=solution->stats.steps;
        if(solution->times!=settings.outputTimes||solution->values.size()!=(sections+1)*width||
           !finite(solution->values)||(tangent&&(solution->sensitivities.size()!=2*width*width||
               !finite(solution->sensitivities))))
            throw Error(4,"Invalid state or sensitivity layout in boundary-value integration.");
        return solution;
    }
};
}

BoundaryValueResult solveBoundaryValue(const language::OdeDefinition& definition,double gamma,
    const std::vector<double>& initial,const std::vector<double>& parameters,
    const BoundaryValueOptions& options,const ode::NativeOptions& native) {
    const auto n=initial.size(),k=options.knots.size();
    if(!n||n>16||k<2||k>(options.collocation?65:13)||k*n>128||
       options.target.size()!=n||
       (!options.nodeGuess.empty()&&options.nodeGuess.size()!=k*n)||
       !options.maxIterations||options.maxIterations>80||!options.samplesPerInterval||
       options.samplesPerInterval>200||!std::isfinite(options.tolerance)||options.tolerance<=0||
       !std::isfinite(options.maximumSeconds)||options.maximumSeconds<=0||options.maximumSeconds>3600||
       !options.solver.maxSteps||
       (!options.collocation&&options.solver.method!=ode::Method::Bdf&&options.solver.method!=ode::Method::Adams)||
       (options.collocation&&(options.maxKnots<k||options.maxKnots>65||options.maxKnots*n>128||
         options.maxRefinements>16||!options.maxRhsEvaluations||options.maxRhsEvaluations>1000000||
         !std::isfinite(options.defectTolerance)||options.defectTolerance<=0)))
        throw Error(1,"Invalid boundary-value dimensions, tolerances, method or resource settings.");
    const bool multipoint=!options.nodeConstraints.empty();
    if(multipoint?(!options.left.empty()||!options.right.empty()||options.nodeConstraints.size()!=k*n*n):
       (options.left.size()!=n*n||options.right.size()!=n*n))
        throw Error(1,"The boundary conditions need two endpoint operators or one complete node constraint matrix.");
    for(const auto* v:{&initial,&parameters,&options.knots,&options.left,&options.right,
                       &options.nodeConstraints,&options.target,&options.nodeGuess})
        if(!finite(*v))throw Error(1,"Boundary-value input must be finite.");
    for(std::size_t i=1;i<k;++i) {
        const auto distance=options.knots[i]-options.knots[i-1];
        if(!std::isfinite(distance)||distance<=0)
            throw Error(1,"Boundary-value knots must increase with finite spacing.");
    }

    const ode::PreparedModel model(definition,native);
    if(model.coordinateCount()!=n||model.parameterCount()!=parameters.size())
        throw Error(1,"Boundary-value coordinates or parameter bindings are incomplete.");
    if(options.collocation)return solveBoundaryCollocation(model,gamma,initial,parameters,options,native);
    BoundaryValueResult result;
    result.knots=options.knots;
    result.cacheKey=model.key();
    result.cacheHit=model.cacheHit();
    Shots shots{model,gamma,parameters,options,native,result};
    const auto width=static_cast<Eigen::Index>(n),size=static_cast<Eigen::Index>(k*n);
    Matrix constraints=Matrix::Zero(width,size);
    if(multipoint)constraints=Eigen::Map<const RowMatrix>(options.nodeConstraints.data(),width,size);
    else {
        constraints.leftCols(width)=Eigen::Map<const RowMatrix>(options.left.data(),width,width);
        constraints.rightCols(width)=Eigen::Map<const RowMatrix>(options.right.data(),width,width);
    }
    const Eigen::Map<const Vector> target(options.target.data(),width);
    Vector nodes(size);
    if(!options.nodeGuess.empty())nodes=Eigen::Map<const Vector>(options.nodeGuess.data(),size);
    else {
        nodes.head(width)=Eigen::Map<const Vector>(initial.data(),width);
        for(std::size_t segment=0;segment+1<k;++segment) {
            const auto at=static_cast<Eigen::Index>(segment*n);
            const auto shot=shots.shoot(nodes.segment(at,width),segment,false,false);
            nodes.segment(at+width,width)=Eigen::Map<const Vector>(shot->values.data()+n,width);
        }
    }

    auto defects=[&](const Vector& trial,Matrix* jacobian) {
        Vector residual(size);
        if(jacobian)jacobian->setZero(size,size);
        for(std::size_t segment=0;segment+1<k;++segment) {
            const auto at=static_cast<Eigen::Index>(segment*n);
            const auto shot=shots.shoot(trial.segment(at,width),segment,jacobian!=nullptr,false);
            residual.segment(at,width)=Eigen::Map<const Vector>(shot->values.data()+n,width)-trial.segment(at+width,width);
            if(jacobian) {
                jacobian->block(at,at,width,width)=Eigen::Map<const Matrix>(shot->sensitivities.data()+n*n,width,width);
                jacobian->block(at,at+width,width,width).diagonal().setConstant(-1);
            }
        }
        residual.tail(width)=constraints*trial-target;
        if(jacobian)jacobian->bottomRows(width)=constraints;
        if(!residual.allFinite()||(jacobian&&!jacobian->allFinite()))
            throw Error(2,"The boundary-value residual or Jacobian is nonfinite.");
        return residual;
    };

    bool candidate=false;
    Matrix jacobian;
    for(std::size_t iteration=0;iteration<=options.maxIterations;++iteration) {
        const auto residual=defects(nodes,&jacobian);
        result.shootingResidual=residual.lpNorm<Eigen::Infinity>();
        result.iterations=iteration;
        shots.charge(k*n*k*n*k*n);
        Vector step;
        bool fullRank=false;
        runtime::ThreadBudget::instance().withReservation([&]{
            Eigen::FullPivLU<Matrix> factors(jacobian);
            fullRank=factors.rank()==size;
            result.rcond=fullRank?factors.rcond():0;
            if(fullRank&&result.shootingResidual>options.tolerance&&iteration<options.maxIterations)
                step=factors.solve(-residual);
        });
        result.history.insert(result.history.end(),{static_cast<double>(iteration),result.shootingResidual,0});
        if(!fullRank){result.status="rank_deficient";break;}
        if(result.shootingResidual<=options.tolerance){candidate=true;break;}
        if(iteration==options.maxIterations){result.status="iteration_limit";break;}
        if(!step.allFinite()){result.status="invalid_newton_step";break;}
        double damping=1;
        bool accepted=false;
        for(unsigned search=0;search<10;++search,damping*=.5) {
            const Vector trial=nodes+damping*step;
            if(!trial.allFinite())continue;
            try {
                const auto next=defects(trial,nullptr).lpNorm<Eigen::Infinity>();
                if(next>=result.shootingResidual*(1-damping*1e-4))continue;
            } catch(const ode::OdeError& error) {
                if(!error.recoverableMath())throw;
                continue;
            }
            nodes=trial;
            result.history.back()=damping;
            accepted=true;
            break;
        }
        if(!accepted){result.status="line_search_failed";break;}
    }

    result.nodes.assign(nodes.data(),nodes.data()+size);
    result.continuityResidual=0;
    Vector independentlyIntegrated=nodes;
    for(std::size_t segment=0;segment+1<k;++segment) {
        const auto at=static_cast<Eigen::Index>(segment*n);
        const auto shot=shots.shoot(nodes.segment(at,width),segment,false,true);
        const Eigen::Map<const Vector> last(shot->values.data()+shot->values.size()-n,width);
        independentlyIntegrated.segment(at+width,width)=last;
        const auto continuity=(last-nodes.segment(at+width,width)).lpNorm<Eigen::Infinity>();
        result.continuityResidual=std::max(result.continuityResidual,continuity);
        const auto count=segment+2==k?shot->times.size():shot->times.size()-1;
        result.times.insert(result.times.end(),shot->times.begin(),std::next(shot->times.begin(),count));
        result.states.insert(result.states.end(),shot->values.begin(),std::next(shot->values.begin(),count*n));
    }
    result.boundaryResidual=(constraints*independentlyIntegrated-target).lpNorm<Eigen::Infinity>();
    result.verified=std::isfinite(result.boundaryResidual)&&result.boundaryResidual<=options.tolerance&&
        result.continuityResidual<=options.tolerance;
    result.converged=candidate&&result.verified;
    if(candidate)result.status=result.converged?"converged":"verification_failed";
    return result;
}

} // namespace penta::orbits