#include "bifurcation.hpp"
#include "orbits_module.hpp"
#include "modules/orbits_api.h"
#include "native_functions/native_callback.hpp"
#include "native_functions/third_callback.hpp"
#include <Eigen/LU>
#include "ode/advanced_ode_native.hpp"
#include "ode/native_internal.hpp"
#include "runtime/lazy_module.hpp"
#include "runtime/thread_budget.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <limits>
#include <locale>
#include <numbers>
#include <numeric>
#include <sstream>

namespace penta::orbits::bifurcation {
namespace {
using Clock=std::chrono::steady_clock;
void require(bool okay,const char* message){if(!okay)throw std::runtime_error(message);}
void text(char* out,uint64_t capacity,const char* message){if(out&&capacity){const auto count=std::min<uint64_t>(capacity-1,std::strlen(message));std::memcpy(out,message,count);out[count]=0;}}
struct Bridge {
    const ode::PreparedModel& model;const native_functions::Callback& rhs;const Options& options;const ode::NativeOptions& native;
    double gamma;const std::vector<double>& parameters;Clock::time_point started=Clock::now();std::size_t steps=0,evaluations=0;std::exception_ptr failure;
    void check(std::size_t work=0){if(native.cancellation&&native.cancellation->load(std::memory_order_relaxed))throw std::runtime_error("Bifurcation refinement cancelled.");if(std::chrono::duration<double>(Clock::now()-started).count()>options.maximumSeconds)throw std::runtime_error("Bifurcation refinement global wall-time budget reached.");if(native.chargeOperations)native.chargeOperations(work);}
    static int cancelled(void* raw){const auto& b=*static_cast<Bridge*>(raw);return b.native.cancellation&&b.native.cancellation->load(std::memory_order_relaxed);}
    static int charge(void* raw,uint64_t count,char* error,uint64_t capacity)noexcept{auto& b=*static_cast<Bridge*>(raw);try{b.check(static_cast<std::size_t>(count));return 0;}catch(const std::exception& e){b.failure=std::current_exception();text(error,capacity,e.what());return 1;}catch(...){b.failure=std::current_exception();return 1;}}
    static int jet(void* raw,const double* state,double parameter,double* values,double* jacobian,double* hessian,char* error,uint64_t capacity)noexcept{auto& b=*static_cast<Bridge*>(raw);try{b.check();const auto n=b.model.coordinateCount();std::vector<double> input(state,state+n);input.insert(input.end(),b.parameters.begin(),b.parameters.end());input[n+b.options.parameter]=parameter;input.push_back(b.options.solver.t0);native_functions::DerivativeRequest request;request.order=hessian?2:jacobian?1:0;request.requestedThreads=1;request.active.resize(n+1);std::iota(request.active.begin(),request.active.begin()+static_cast<std::ptrdiff_t>(n),0);request.active[n]=n+b.options.parameter;const auto result=b.rhs.evaluate(b.gamma,input,request);std::copy(result.values.begin(),result.values.end(),values);if(jacobian)std::copy(result.jacobian.begin(),result.jacobian.end(),jacobian);if(hessian)std::copy(result.second.begin(),result.second.end(),hessian);return 0;}catch(const std::exception& e){b.failure=std::current_exception();text(error,capacity,e.what());return 1;}catch(...){b.failure=std::current_exception();return 1;}}
    static int flow(void* raw,const double* state,double parameter,double period,double* endpoint,double* phi,double* finalRhs,char* error,uint64_t capacity)noexcept{auto& b=*static_cast<Bridge*>(raw);try{b.check();const auto n=b.model.coordinateCount();require(b.steps<b.options.solver.maxSteps,"Bifurcation native flow exhausted its aggregate step budget.");auto parameters=b.parameters;parameters[b.options.parameter]=parameter;auto settings=b.options.solver;settings.t1=settings.t0+period;settings.sampleStep=period;settings.outputTimes={settings.t0,settings.t1};settings.maxSamples=2;settings.maxRetainedCoordinates=std::min<std::size_t>(settings.maxRetainedCoordinates,b.options.maximumBytes/8);settings.denseOutput=false;settings.maxSteps=b.options.solver.maxSteps-b.steps;settings.maximumWallSeconds=std::min(settings.maximumWallSeconds,b.options.maximumSeconds-std::chrono::duration<double>(Clock::now()-b.started).count());require(settings.maximumWallSeconds>0,"Bifurcation native flow wall-time budget reached.");settings.sensitivityParameters.assign(n,-1);settings.sensitivityInitial.assign(n*n,0);for(std::size_t k=0;k<n;++k)settings.sensitivityInitial[k*n+k]=1;
        const auto result=b.model.solve(b.gamma,std::vector<double>(state,state+n),parameters,settings,b.native);require(result->times.size()==2&&result->sensitivities.size()==2*n*n,"Bifurcation tangent flow returned an inconsistent layout.");std::copy_n(result->values.end()-static_cast<std::ptrdiff_t>(n),n,endpoint);std::copy_n(result->derivatives.end()-static_cast<std::ptrdiff_t>(n),n,finalRhs);for(std::size_t row=0;row<n;++row)for(std::size_t column=0;column<n;++column)phi[row*n+column]=result->sensitivities[n*n+column*n+row];b.steps+=result->stats.steps;b.evaluations+=result->stats.rhsEvaluations;return 0;
    }catch(const std::exception& e){b.failure=std::current_exception();text(error,capacity,e.what());return 1;}catch(...){b.failure=std::current_exception();return 1;}}
};
// Complex extensions of the real Hessian and third derivative follow
// F(x+u) = F(x) + A*u + B(u,u)/2 + C(u,u,u)/6.
using Complex=std::complex<double>;
using ComplexVector=Eigen::VectorXcd;
using ComplexMatrix=Eigen::MatrixXcd;

ComplexVector bilinear(const std::vector<double>& hessian,const ComplexVector& v,const ComplexVector& w){
    const auto n=v.size();
    ComplexVector value=ComplexVector::Zero(n);
    for(Eigen::Index row=0;row<n;++row)
        for(Eigen::Index a=0;a<n;++a)
            for(Eigen::Index b=0;b<n;++b)
                value[row]+=hessian[(row*n+a)*n+b]*v[a]*w[b];
    return value;
}

ComplexVector cubicMixed(Bridge& bridge,const native_functions::ThirdCallback& callback,
        const std::vector<double>& input,const std::vector<std::size_t>& active,const ComplexVector& vector){
    const auto n=vector.size();
    std::vector<double> a(n),b(n);
    for(Eigen::Index k=0;k<n;++k){a[k]=vector[k].real();b[k]=vector[k].imag();}
    const auto evaluate=[&](const auto& u,const auto& v,const auto& w){
        bridge.check();
        return callback.evaluate(bridge.gamma,input,{active,u,v,w}).third;
    };
    const auto aaa=evaluate(a,a,a),abb=evaluate(a,b,b),aab=evaluate(a,a,b),bbb=evaluate(b,b,b);
    require(aaa.size()==a.size()&&abb.size()==a.size()&&aab.size()==a.size()&&bbb.size()==a.size(),
            "Hopf third derivative has an inconsistent coordinate layout.");
    ComplexVector value(n);
    for(Eigen::Index k=0;k<n;++k)value[k]={aaa[k]+abb[k],aab[k]+bbb[k]};
    return value;
}

ComplexVector solveNormalForm(const ComplexMatrix& a,const Eigen::FullPivLU<ComplexMatrix>& factor,
        const ComplexVector& rhs){
    const ComplexVector value=factor.solve(rhs);
    const double error=(a*value-rhs).norm(),scale=a.norm()*value.norm()+rhs.norm();
    require(value.allFinite()&&std::isfinite(error)&&std::isfinite(scale)&&
            error<=64*std::numeric_limits<double>::epsilon()*scale,"Hopf normal form linear solve has an unreliable residual.");
    return value;
}

ComplexVector computeHopfNormalForm(Bridge& bridge,const native_functions::ThirdCallback& third,
        const Result& result,HopfNormalForm& output){
    const auto& report=result.report;
    const auto n=static_cast<Eigen::Index>(result.state.size());
    std::vector<double> input=result.state;
    input.insert(input.end(),bridge.parameters.begin(),bridge.parameters.end());
    input[n+bridge.options.parameter]=report.final_parameter;
    input.push_back(bridge.options.solver.t0);
    native_functions::DerivativeRequest request;
    request.order=2;
    request.requestedThreads=1;
    request.active.resize(n);
    std::iota(request.active.begin(),request.active.end(),0);
    bridge.check(static_cast<std::size_t>(48*n*n*n));
    const auto jet=bridge.rhs.evaluate(bridge.gamma,input,request);
    require(jet.jacobian.size()==static_cast<std::size_t>(n*n)&&jet.second.size()==static_cast<std::size_t>(n*n*n),
            "Hopf Jacobian or Hessian has an inconsistent coordinate layout.");
    ComplexMatrix a(n,n);
    ComplexVector q(n);
    for(Eigen::Index row=0;row<n;++row){
        q[row]={result.vectorReal[row],result.vectorImag[row]};
        for(Eigen::Index col=0;col<n;++col)a(row,col)=jet.jacobian[row*n+col];
    }
    const double omega=report.final_auxiliary;
    const Complex iw(0,omega);
    require(a.allFinite()&&q.allFinite()&&q.norm()>0&&omega>0,"Hopf right eigenvector or frequency is invalid.");
    q.normalize();
    Eigen::Index largest=0;
    q.cwiseAbs().maxCoeff(&largest);
    const Complex phase=std::conj(q[largest])/std::abs(q[largest]);
    q*=phase;

    const auto identity=ComplexMatrix::Identity(n,n);
    ComplexMatrix bordered=ComplexMatrix::Zero(n+1,n+1);
    bordered.topLeftCorner(n,n)=a.transpose()+iw*identity;
    bordered.topRightCorner(n,1)=q;
    bordered.bottomLeftCorner(1,n)=q.adjoint();
    ComplexVector normalization=ComplexVector::Zero(n+1);
    normalization[n]=1;
    const ComplexMatrix shifted=2.0*iw*identity-a;
    const Eigen::FullPivLU<ComplexMatrix> left(bordered),zero(a),second(shifted);
    output.minimumSolveRcond=std::min({left.rcond(),zero.rcond(),second.rcond()});
    require(left.rank()==n+1&&zero.rank()==n&&second.rank()==n&&output.minimumSolveRcond>=1e-10,
            "Hopf eigenvector normalization or normal form solves are ill-conditioned.");
    const ComplexVector p=solveNormalForm(bordered,left,normalization).head(n);
    const double aScale=std::max(omega,a.norm());
    output.eigenpairResidual=std::max((a*q-iw*q).norm()/aScale,
                                    (a.transpose()*p+iw*p).norm()/(aScale*p.norm()));
    output.eigenpairCondition=p.norm();
    require(output.eigenpairResidual<=bridge.options.spectralTolerance&&
            std::abs(p.dot(q)-Complex(1,0))<1e-8&&p.norm()<1e8,
            "Hopf left/right eigenvector residual or pairing is unreliable.");

    // Re-evaluate the complex contractions at a different eigenvector phase.
    // This checks the invariance and exposes floating-point cancellation.
    const auto coefficient=[&](const ComplexVector& v,const ComplexVector& adjoint){
        const ComplexVector conjugate=v.conjugate();
        const auto h11=solveNormalForm(a,zero,bilinear(jet.second,v,conjugate));
        const auto h20=solveNormalForm(shifted,second,bilinear(jet.second,v,v));
        const auto c=cubicMixed(bridge,third,input,request.active,v);
        const auto b11=bilinear(jet.second,v,h11),b20=bilinear(jet.second,conjugate,h20);
        const double scale=adjoint.norm()*(c.norm()+2*b11.norm()+b20.norm())/(2*omega);
        return std::pair{adjoint.dot(c-2*b11+b20).real()/(2*omega),scale};
    };
    const auto [primary,primaryScale]=coefficient(q,p);
    const auto rotation=std::polar(1.0,.73);
    const auto [rotated,rotatedScale]=coefficient(rotation*q,rotation*p);
    output.phaseDifference=std::abs(primary-rotated);
    const double roundoff=64*std::numeric_limits<double>::epsilon()/output.minimumSolveRcond;
    const double uncertainty=std::max({roundoff,output.eigenpairResidual,report.residual});
    output.signTolerance=std::max(1e-8,output.phaseDifference+
                        uncertainty*std::max({1.0,primaryScale,rotatedScale}));
    require(std::isfinite(primary)&&std::isfinite(rotated)&&std::isfinite(output.signTolerance),
            "Hopf normal form did not yield finite numerical diagnostics.");
    output.coefficient=primary;
    output.computed=true;
    output.thirdDerivativeKey=third.key();
    if(std::abs(primary)<=output.signTolerance){
        output.criticality="unresolved_near_degenerate";
        output.message="The numerical first Lyapunov coefficient is too small or phase-sensitive to assign criticality.";
    }else{
        output.criticality=primary<0?"supercritical":"subcritical";
        output.orbitParameterDirection=(report.crossing>0)==(primary<0)?1:-1;
        output.message="Numerical criticality from native AD2/AD3 and the normalized Hopf pair.";
    }
    return q;
}

void shootHopfOrbit(const language::OdeDefinition& definition,Bridge& bridge,const Result& result,
        const ComplexVector& q,HopfNormalForm& output,const std::filesystem::path& directory){
    output.orbitStatus="seed_unavailable";
    if(!output.orbitParameterDirection){
        output.orbitMessage="A resolved coefficient and a transverse crossing are required.";
        return;
    }
    const auto& report=result.report;
    const double delta=output.orbitParameterDirection*bridge.options.hopfSeedStep;
    const double mu=report.final_parameter+delta;
    if(mu==report.final_parameter||mu<bridge.options.minimumParameter||mu>bridge.options.maximumParameter){
        output.orbitMessage="The requested parameter displacement is below floating-point resolution or outside the declared bounds.";
        return;
    }
    const double omega=report.final_auxiliary;
    const double amplitude=2*std::sqrt(-report.crossing*delta/(omega*output.coefficient));
    require(std::isfinite(amplitude)&&amplitude>0,"Hopf seed has invalid normal form amplitude.");
    auto x=result.state;
    const Eigen::VectorXd radial=q.real().normalized();
    Eigen::VectorXd transverse=q.imag();
    transverse-=transverse.dot(radial)*radial;
    require(transverse.norm()>=1e-8,"Hopf seed phase plane is ill-conditioned.");
    // A small radial component excludes the equilibrium from the phase section.
    const Eigen::VectorXd section=transverse.normalized()+.125*radial;
    PeriodicOptions settings;
    settings.phaseDirection.resize(x.size());
    for(std::size_t k=0;k<x.size();++k){
        x[k]+=amplitude*q[k].real();
        settings.phaseDirection[k]=section[k];
    }
    const double period=2*std::numbers::pi/omega;
    output.orbitSeedParameter=mu;
    output.orbitSeedState=x;
    output.orbitSeedPeriod=period;
    output.orbitStatus="shooting_inconclusive";
    auto parameters=bridge.parameters;
    parameters[bridge.options.parameter]=mu;
    settings.period=period;
    settings.minPeriod=period/2;
    settings.maxPeriod=2*period;
    settings.phaseReference=x;
    settings.tolerance=bridge.options.tolerance;
    settings.maximumIterations=bridge.options.maximumIterations;
    settings.maximumSeconds=bridge.options.maximumSeconds-
        std::chrono::duration<double>(Clock::now()-bridge.started).count();
    require(settings.maximumSeconds>0,"No wall-time budget remains for Hopf orbit shooting.");
    settings.solver=bridge.options.solver;
    const auto orbit=periodicOrbit(definition,bridge.gamma,x,parameters,settings,bridge.native,directory);
    output.orbitStatus=orbit.status;
    output.orbitMessage=orbit.message;
    output.orbitState=orbit.state;
    output.orbitPeriod=orbit.period;
    output.orbitClosureResidual=orbit.closureResidual;
    output.orbitNeutralError=orbit.neutralError;
    output.multipliersReal=orbit.multipliersReal;
    output.multipliersImag=orbit.multipliersImag;
}

struct CurveBridge {
    Bridge& base;
    const Result& seed;
    std::size_t n,dimension;
    bool hopf;

    native_functions::DerivativeResult evaluate(const double* x,double primary,double secondary,unsigned order){
        base.check();
        std::vector<double> input(x,x+n);
        input.insert(input.end(),base.parameters.begin(),base.parameters.end());
        input[n+base.options.parameter]=primary;
        input[n+base.options.curve.parameter]=secondary;
        input.push_back(base.options.solver.t0);
        native_functions::DerivativeRequest request;
        request.order=order;
        request.requestedThreads=1;
        request.active.resize(n+2);
        std::iota(request.active.begin(),request.active.begin()+static_cast<std::ptrdiff_t>(n),0);
        request.active[n]=n+base.options.parameter;
        request.active[n+1]=n+base.options.curve.parameter;
        return base.rhs.evaluate(base.gamma,input,request);
    }
    void residual(const double* point,double secondary,double* values,double* jac){
        const auto p=dimension-1;
        const auto columns=dimension+1;
        const auto jet=evaluate(point,point[p],secondary,2);
        const auto active=n+2;
        require(jet.values.size()==n&&jet.jacobian.size()==n*active&&jet.second.size()==n*active*active,
                "Two-parameter continuation received inconsistent derivative dimensions.");
        const auto* u=point+n;
        const auto* v=point+2*n;
        const double omega=hopf?point[3*n]:0.0;
        std::fill_n(values,dimension,0.0);
        std::fill_n(jac,dimension*columns,0.0);
        std::copy(jet.values.begin(),jet.values.end(),values);
        auto J=[&](std::size_t r,std::size_t c)->double&{return jac[r*columns+c];};
        for(std::size_t row=0;row<n;++row){
            for(std::size_t variation=0;variation<active;++variation){
                const auto column=variation<n?variation:p+(variation-n);
                J(row,column)=jet.jacobian[row*active+variation];
                for(std::size_t k=0;k<n;++k){
                    const auto h=jet.second[(row*active+k)*active+variation];
                    J(n+row,column)+=h*u[k];
                    if(hopf)J(2*n+row,column)+=h*v[k];
                }
            }
            for(std::size_t k=0;k<n;++k){
                const auto a=jet.jacobian[row*active+k];
                values[n+row]+=a*u[k];
                J(n+row,n+k)=a;
                if(hopf){values[2*n+row]+=a*v[k];J(2*n+row,2*n+k)=a;}
            }
            if(hopf){
                values[n+row]+=omega*v[row];
                values[2*n+row]-=omega*u[row];
                J(n+row,2*n+row)=omega;
                J(2*n+row,n+row)=-omega;
                J(n+row,3*n)=v[row];
                J(2*n+row,3*n)=-u[row];
            }
        }
        const auto normalization=(hopf?3:2)*n;
        values[normalization]=-1;
        for(std::size_t k=0;k<n;++k){
            values[normalization]+=u[k]*u[k];
            J(normalization,n+k)=2*u[k];
            if(hopf){
                values[normalization]+=v[k]*v[k];
                J(normalization,2*n+k)=2*v[k];
                values[normalization+1]+=seed.vectorReal[k]*v[k]-seed.vectorImag[k]*u[k];
                J(normalization+1,n+k)=-seed.vectorImag[k];
                J(normalization+1,2*n+k)=seed.vectorReal[k];
            }
        }
    }
    static int call(void* raw,const double* x,double secondary,double* values,double* jac,char* error,uint64_t capacity)noexcept{
        auto& bridge=*static_cast<CurveBridge*>(raw);
        try{bridge.residual(x,secondary,values,jac);return 0;}
        catch(const std::exception& e){text(error,capacity,e.what());return 1;}
        catch(...){text(error,capacity,"Two-parameter augmented residual failed.");return 1;}
    }
};

std::string curveSignature(const Bridge& base,const Result& seed,const std::filesystem::path& modulePath){
    const auto& options=base.options;
    const auto& settings=options.curve;
    std::ostringstream identity;
    identity.imbue(std::locale::classic());
    identity<<std::hexfloat<<"curve_restart_v1|"<<seed.key<<'|'<<seed.derivativeKey<<'|'
        <<ode::detail::fileHash(modulePath)<<'|'<<options.kind<<'|'<<base.gamma<<'|'<<options.parameter<<'|'
        <<settings.parameter<<'|'<<settings.step<<'|'<<settings.minimumStep<<'|'<<settings.maximumStep<<'|'
        <<options.minimumParameter<<'|'<<options.maximumParameter<<'|'<<settings.minimumParameter<<'|'
        <<settings.maximumParameter<<'|'<<options.minimumAuxiliary<<'|'<<options.maximumAuxiliary<<'|'
        <<options.tolerance<<'|'<<options.spectralTolerance<<'|'<<options.maximumIterations<<'|'<<options.solver.t0;
    // The original seed still defines the phase equation along a Hopf curve.
    // Bind that reference, the exact source coordinates and fixed parameters.
    for(const auto* values:{&base.parameters,&seed.state,&seed.vectorReal,&seed.vectorImag})
        for(const auto value:*values)identity<<'|'<<value;
    identity<<'|'<<seed.report.final_parameter<<'|'<<seed.report.final_auxiliary;
    return ode::detail::sha256(identity.str());
}

std::string curveChecksum(const CurveCheckpoint& checkpoint){
    std::ostringstream contents;
    contents.imbue(std::locale::classic());
    contents<<std::hexfloat<<checkpoint.signature<<'|'<<checkpoint.nextStep;
    for(const auto value:checkpoint.point)contents<<'|'<<value;
    for(const auto value:checkpoint.tangent)contents<<'|'<<value;
    return ode::detail::sha256(contents.str());
}

void continueBifurcationCurve(Bridge& base,const Result& seed,CurveResult& output,const std::filesystem::path& directory){
    output.requested=true;
    output.status="seed_unresolved";
    const auto& report=seed.report;
    const bool hopf=base.options.kind==PENTA_BIFURCATION_HOPF;
    if(!report.converged||!report.simple||!report.transverse||!report.step_refined||
            (!hopf&&!report.nondegenerate)||report.other_critical_modes){
        output.message="A simple transverse seed refined at fixed secondary parameter is required.";
        return;
    }

    const auto n=seed.state.size();
    const auto dimension=hopf?3*n+2:2*n+1;
    const auto& settings=base.options.curve;
    const auto capacity=settings.points;
    const auto estimated=sizeof(double)*(capacity*(2*dimension+3*n+12)+32*dimension*dimension+4*n*(n+2)*(n+2));
    require(estimated<=base.options.maximumBytes,"Two-parameter continuation buffers exceed max_bytes.");
    const double remaining=base.options.maximumSeconds-std::chrono::duration<double>(Clock::now()-base.started).count();
    require(remaining>0,"No wall-time budget remains for two-parameter continuation.");
    auto initial=seed.state;
    initial.insert(initial.end(),seed.vectorReal.begin(),seed.vectorReal.end());
    if(hopf){
        initial.insert(initial.end(),seed.vectorImag.begin(),seed.vectorImag.end());
        initial.push_back(report.final_auxiliary);
    }
    initial.push_back(report.final_parameter);
    const auto modulePath=runtime::detail::nativeModulePath(directory,"penta_orbits");
    const auto& module=runtime::detail::NativeModuleRegistry<penta_orbits_api_v1>::get(
        modulePath,"penta_orbits_query_v1",PENTA_ORBITS_ABI_V1);
    require(module.continuation&&module.spectrum,"Orbit module lacks pseudo-arclength or spectrum support.");
    const bool checkpointSupported=module.capabilities&PENTA_ORBITS_CAP_CONTINUATION_RESTART;
    require(settings.resume.signature.empty()||checkpointSupported,"The orbit module does not support continuation checkpoints.");
    const auto signature=checkpointSupported?curveSignature(base,seed,modulePath):std::string{};
    double initialSecondary=base.parameters[settings.parameter];
    if(!settings.resume.signature.empty()){
        const auto& checkpoint=settings.resume;
        require(checkpoint.signature==signature,"Curve checkpoint does not match the current model, seed or continuation settings.");
        require(checkpoint.point.size()==dimension+1&&checkpoint.tangent.size()==dimension+1&&
                checkpoint.checksum==curveChecksum(checkpoint),"Curve checkpoint is damaged or has inconsistent dimensions.");
        require(std::all_of(checkpoint.point.begin(),checkpoint.point.end(),[](double x){return std::isfinite(x);})&&
                std::all_of(checkpoint.tangent.begin(),checkpoint.tangent.end(),[](double x){return std::isfinite(x);})&&
                std::isfinite(checkpoint.nextStep),"Curve checkpoint must contain finite controller data.");
        initial.assign(checkpoint.point.begin(),checkpoint.point.end()-1);
        initialSecondary=checkpoint.point.back();
    }
    std::vector<double> states(capacity*dimension);
    std::vector<double> nextSteps(checkpointSupported?capacity:0);
    output.physicalDimension=n;
    output.augmentedDimension=dimension+1;
    output.secondary.resize(capacity);
    output.tangents.resize(capacity*(dimension+1));
    output.residuals.resize(capacity);
    output.stepSizes.resize(capacity);
    CurveBridge bridge{base,seed,n,dimension,hopf};
    penta_orbits_host_v1 host{sizeof(host),PENTA_ORBITS_ABI_V1,&base,Bridge::cancelled,Bridge::charge};
    penta_orbits_continue_v1 request{};
    request.struct_size=sizeof(request);
    request.dimension=dimension;
    request.points=capacity;
    request.max_iterations=base.options.maximumIterations;
    request.initial=initial.data();
    request.parameter=initialSecondary;
    request.step=settings.step;
    request.min_step=settings.minimumStep;
    request.max_step=settings.maximumStep;
    request.min_parameter=settings.minimumParameter;
    request.max_parameter=settings.maximumParameter;
    request.tolerance=base.options.tolerance;
    request.max_seconds=remaining;
    request.context=&bridge;
    request.residual=CurveBridge::call;
    request.states=states.data();
    request.parameters=output.secondary.data();
    request.tangents=output.tangents.data();
    request.residuals=output.residuals.data();
    request.step_sizes=output.stepSizes.data();
    request.row_capacity=capacity;
    if(checkpointSupported)request.next_step_sizes=nextSteps.data();
    if(!settings.resume.signature.empty()){
        request.restart_step=settings.resume.nextStep;
        request.restart_tangent=settings.resume.tangent.data();
    }
    char error[2048]{};
    int status=0;
    runtime::ThreadBudget::instance().withReservation([&]{
        status=module.continuation(&host,&request,error,sizeof(error));
    });
    if(Bridge::cancelled(&base))throw std::runtime_error("Bifurcation continuation cancelled.");
    output.resumed=!settings.resume.signature.empty()&&request.rows>0;
    output.completed=!status&&request.completed;
    output.status=status?"continuation_interrupted":request.status;
    output.message=status?error:request.message;
    output.evaluations=request.evaluations;
    output.iterations=request.iterations;

    // Keep the valid prefix within both parameter bounds and the original
    // positive-frequency domain, including when the native corrector stops.
    for(std::size_t row=0;row<request.rows;++row){
        const auto* point=states.data()+row*dimension;
        const double primary=point[dimension-1],frequency=hopf?point[3*n]:0.0;
        if(primary<base.options.minimumParameter||primary>base.options.maximumParameter||
                (hopf&&(frequency<base.options.minimumAuxiliary||frequency>base.options.maximumAuxiliary))){
            output.completed=false;
            output.status="primary_parameter_or_frequency_limit";
            output.message="The retained curve stopped at the primary parameter or frequency bounds.";
            break;
        }
        output.primary.push_back(primary);
        output.frequency.push_back(frequency);
        output.state.insert(output.state.end(),point,point+n);
        output.modeReal.insert(output.modeReal.end(),point+n,point+2*n);
        if(hopf)output.modeImag.insert(output.modeImag.end(),point+2*n,point+3*n);
        ++output.rows;
    }
    if(output.rows&&checkpointSupported){
        const auto row=output.rows-1;
        const auto* point=states.data()+row*dimension;
        auto& checkpoint=output.checkpoint;
        checkpoint.signature=signature;
        checkpoint.point.assign(point,point+dimension);
        checkpoint.point.push_back(output.secondary[row]);
        const auto* direction=output.tangents.data()+row*(dimension+1);
        checkpoint.tangent.assign(direction,direction+dimension+1);
        checkpoint.nextStep=nextSteps[row];
        checkpoint.checksum=curveChecksum(checkpoint);
    }
    output.secondary.resize(output.rows);
    output.tangents.resize(output.rows*(dimension+1));
    output.residuals.resize(output.rows);
    output.stepSizes.resize(output.rows);
    output.spectrumVerified.assign(output.rows,0);
    output.extraCriticalModes.assign(output.rows,0);

    // Classify numerical critical modes separately from successful corrector
    // rows. A zero in spectrumVerified leaves that row unresolved.
    try{
        runtime::ThreadBudget::instance().withReservation([&]{
            const auto tolerance=base.options.spectralTolerance;
            std::vector<double> matrix(n*n),real(n),imaginary(n);
            penta_orbits_spectrum_v1 spectrum{};
            spectrum.struct_size=sizeof(spectrum);
            spectrum.dimension=n;
            spectrum.matrix=matrix.data();
            spectrum.real_parts=real.data();
            spectrum.imaginary_parts=imaginary.data();
            for(std::size_t row=0;row<output.rows;++row){
                const auto jet=bridge.evaluate(output.state.data()+row*n,output.primary[row],output.secondary[row],1);
                for(std::size_t k=0;k<n;++k)std::copy_n(jet.jacobian.data()+k*(n+2),n,matrix.data()+k*n);
                if(module.spectrum(&spectrum,error,sizeof(error)))throw std::runtime_error(error);
                std::size_t positiveMatches=0,negativeMatches=0,extras=0;
                for(std::size_t k=0;k<n;++k){
                    const auto frequency=output.frequency[row];
                    if(std::hypot(real[k],imaginary[k]-frequency)<=tolerance)++positiveMatches;
                    else if(hopf&&std::hypot(real[k],imaginary[k]+frequency)<=tolerance)++negativeMatches;
                    else if(std::abs(real[k])<=tolerance)++extras;
                }
                const auto repeated=(positiveMatches>1?positiveMatches-1:0)+(negativeMatches>1?negativeMatches-1:0);
                output.extraCriticalModes[row]=static_cast<double>(extras+repeated);
                output.spectrumVerified[row]=(positiveMatches==1&&negativeMatches==static_cast<std::size_t>(hopf)&&extras==0);
            }
        });
    }catch(const std::exception& e){
        if(Bridge::cancelled(&base))throw;
        if(!output.message.empty())output.message+=" ";
        output.message+=std::string("Spectral checks remained incomplete. ")+e.what();
    }
}
}
Result refine(const language::OdeDefinition& definition,double gamma,const std::vector<double>& initial,const std::vector<double>& parameters,const Options& options,const ode::NativeOptions& native,std::filesystem::path directory){
    require(orbits::autonomous(definition),"Bifurcation refinement currently requires an autonomous ODE.");require(options.kind<=PENTA_BIFURCATION_FLIP&&options.maximumIterations>=1&&options.maximumIterations<=100&&options.maximumBytes>=1024&&options.maximumBytes<=1024ull*1024*1024,"Invalid bounded bifurcation options.");
    require(std::isfinite(options.hopfSeedStep)&&options.hopfSeedStep>=0&&
            (options.hopfSeedStep==0||options.kind==PENTA_BIFURCATION_HOPF),
            "Hopf orbit seed step must be finite, positive when requested, and used only for Hopf refinement.");
    require((options.kind!=PENTA_BIFURCATION_FLIP&&options.hopfSeedStep==0)||options.solver.method==ode::Method::Bdf||options.solver.method==ode::Method::Adams,"Periodic first-variation flows require CVODES bdf/adams.");
    const ode::PreparedModel model(definition,native);const auto n=model.coordinateCount();require(n>=1&&n<=8&&initial.size()==n&&parameters.size()==model.parameterCount()&&options.parameter<parameters.size(),"Refinement needs complete1..8 state coordinates and one selected existing parameter coordinate.");for(const auto* data:{&initial,&parameters})for(const double value:*data)require(std::isfinite(value),"Bifurcation input data must be finite.");require(std::isfinite(gamma)&&gamma>=0&&gamma<=1,"Bifurcation gamma must be an immutable value in[0,1].");
    if(options.curve.requested){
        const auto& curve=options.curve;
        require(options.kind!=PENTA_BIFURCATION_FLIP&&curve.parameter<parameters.size()&&curve.parameter!=options.parameter,
                "A fold or Hopf curve requires a distinct secondary real parameter coordinate.");
        for(const double value:{curve.step,curve.minimumStep,curve.maximumStep,curve.minimumParameter,curve.maximumParameter})
            require(std::isfinite(value),"Two-parameter continuation settings must be finite.");
        require(curve.points>=2&&curve.points<=1000&&curve.step!=0&&curve.minimumStep>0&&
                curve.maximumStep>=curve.minimumStep&&curve.minimumParameter<curve.maximumParameter&&
                parameters[curve.parameter]>=curve.minimumParameter&&parameters[curve.parameter]<=curve.maximumParameter,
                "Invalid two-parameter continuation point, step or secondary parameter bounds.");
    }
    const long double size=3*n+2,estimated=(8*size*size+64*n*n+4*n*(n+1)*(n+1)+(options.maximumIterations+1)*6+1024)*8;require(estimated<=options.maximumBytes,"Bifurcation augmented/native derivative buffers exceed max_bytes.");
    native_functions::Options callbackOptions;callbackOptions.build=native;callbackOptions.chargeOperations=native.chargeOperations;const native_functions::Callback rhs(ode::rhsFunction(definition),callbackOptions);
    const auto path=runtime::detail::nativeModulePath(directory,"penta_bifurcation");const auto& api=runtime::detail::NativeModuleRegistry<penta_bifurcation_api_v1>::get(path,"penta_bifurcation_query_v1",PENTA_BIFURCATION_ABI_V1);require((api.capabilities&7)==7&&api.refine,"Bifurcation module lacks required native capabilities.");
    Result result;result.state.resize(n);result.vectorReal.resize(n);result.vectorImag.resize(n);result.matrix.resize(n*n);result.spectrumReal.resize(n);result.spectrumImag.resize(n);result.history.resize((options.maximumIterations+1)*6);result.cacheHit=model.cacheHit()&&rhs.cacheHit();result.key=model.key();result.derivativeKey=rhs.key();auto& r=result.report;
    r.struct_size=sizeof(r);r.kind=options.kind;r.dimension=n;r.max_iterations=options.maximumIterations;r.history_capacity=options.maximumIterations+1;r.initial=initial.data();r.parameter=parameters[options.parameter];r.auxiliary=options.auxiliary;r.min_parameter=options.minimumParameter;r.max_parameter=options.maximumParameter;r.min_auxiliary=options.minimumAuxiliary;r.max_auxiliary=options.maximumAuxiliary;r.tolerance=options.tolerance;r.spectral_tolerance=options.spectralTolerance;r.transversality_tolerance=options.transversalityTolerance;r.fd_step=options.fdStep;r.parameter_step=options.parameterStep;r.fd_agreement=options.fdAgreement;r.max_seconds=options.maximumSeconds;r.state=result.state.data();r.vector_real=result.vectorReal.data();r.vector_imag=result.vectorImag.data();r.matrix=result.matrix.data();r.spectrum_real=result.spectrumReal.data();r.spectrum_imag=result.spectrumImag.data();r.history=result.history.data();
    Bridge bridge{model,rhs,options,native,gamma,parameters,Clock::now(),0,0,{}};r.context=&bridge;r.jet=Bridge::jet;r.flow=Bridge::flow;penta_bifurcation_host_v1 host{sizeof(host),PENTA_BIFURCATION_ABI_V1,&bridge,Bridge::cancelled,Bridge::charge};char error[2048]{};int status=0;runtime::ThreadBudget::instance().withReservation([&]{status=api.refine(&host,&r,error,sizeof(error));});if(bridge.failure)std::rethrow_exception(bridge.failure);if(status)throw std::runtime_error(error[0]?error:"Native bifurcation refinement failed.");result.history.resize(r.history_rows*6);result.steps=bridge.steps;result.rhsEvaluations=bridge.evaluations;
    if(options.kind==PENTA_BIFURCATION_HOPF){
        auto& hopf=result.hopf;
        hopf.criticality="unresolved_crossing";
        hopf.message="A simple, isolated, transverse Hopf crossing is required before criticality analysis.";
        ComplexVector mode;
        if(r.converged&&r.simple&&r.transverse&&r.step_refined&&r.other_critical_modes==0){
            try{
                bridge.check();
                const native_functions::ThirdCallback third(ode::rhsFunction(definition),callbackOptions);
                runtime::ThreadBudget::instance().withReservation([&]{
                    mode=computeHopfNormalForm(bridge,third,result,hopf);
                });
            }catch(const std::exception& error){
                if(native.cancellation&&native.cancellation->load(std::memory_order_relaxed))throw;
                hopf.criticality="normal_form_unavailable";
                hopf.message=error.what();
            }
        }
        if(options.hopfSeedStep>0){
            try{
                shootHopfOrbit(definition,bridge,result,mode,hopf,directory);
            }catch(const std::exception& error){
                if(native.cancellation&&native.cancellation->load(std::memory_order_relaxed))throw;
                hopf.orbitStatus="shooting_unavailable";
                hopf.orbitMessage=error.what();
            }
        }
        r.criticality_computed=hopf.computed;
        r.nondegenerate=hopf.orbitParameterDirection!=0;
        text(r.message,sizeof(r.message),hopf.message.c_str());
    }
    if(options.curve.requested){
        try{continueBifurcationCurve(bridge,result,result.curve,directory);}
        catch(const std::exception& error){
            if(native.cancellation&&native.cancellation->load(std::memory_order_relaxed))throw;
            result.curve.status="curve_unavailable";
            result.curve.message=error.what();
        }
    }
    std::ostringstream identity;identity.precision(17);identity<<"bifurcation_refinement_v2|"<<result.key<<'|'<<result.derivativeKey<<'|'<<ode::backendIdentity()<<'|'<<ode::detail::fileHash(path)<<'|'<<options.kind<<'|'<<gamma<<'|'<<options.parameter<<'|'<<options.auxiliary<<'|'<<options.tolerance<<'|'<<options.spectralTolerance<<'|'<<options.transversalityTolerance<<'|'<<options.fdStep<<'|'<<options.parameterStep<<'|'<<options.fdAgreement<<'|'<<options.solver.rtol<<'|'<<options.solver.atol<<'|'<<int(options.solver.method);identity<<'|'<<options.hopfSeedStep<<'|'<<result.hopf.thirdDerivativeKey<<'|'<<options.minimumParameter<<'|'<<options.maximumParameter<<'|'<<options.minimumAuxiliary<<'|'<<options.maximumAuxiliary<<'|'<<options.maximumIterations<<'|'<<options.maximumSeconds<<'|'<<options.maximumBytes<<'|'<<options.solver.t0<<'|'<<options.solver.maxSteps<<'|'<<options.solver.jacobian;for(const auto* values:{&initial,&parameters})for(const double value:*values)identity<<'|'<<value;if(options.curve.requested)
        identity<<"|curve|"<<options.curve.parameter<<'|'<<options.curve.points<<'|'<<options.curve.step<<'|'<<options.curve.minimumStep
                <<'|'<<options.curve.maximumStep<<'|'<<options.curve.minimumParameter<<'|'<<options.curve.maximumParameter;
    result.fingerprint=ode::detail::sha256(identity.str());
    // The public result retains scalar report metadata and owns its vectors;
    // borrowed ABI request pointers must not escape the synchronous call.
    r.initial=nullptr;r.state=r.vector_real=r.vector_imag=r.matrix=r.spectrum_real=r.spectrum_imag=r.history=nullptr;r.context=nullptr;r.jet=nullptr;r.flow=nullptr;return result;
}
}
