#include "orbits/bifurcation.hpp"
#include "runtime/interpreter.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>

namespace {
int checks=0,failures=0;void check(bool value,const char* text){++checks;if(!value){++failures;std::cerr<<"FAIL: "<<text<<'\n';}}
template<class F>void rejected(F action,const char* text){try{action();check(false,text);}catch(const std::exception&){check(true,text);}}
auto model(const std::string& source){auto a=penta::language::analyse(source);if(!a.ok()){for(const auto& d:a.diagnostics)std::cerr<<d.message<<'\n';throw std::runtime_error("Bifurcation fixture did not parse.");}return *a.program.statements.front().ode;}
#ifndef PENTA_BIFURCATION_NATIVE_ONLY
void language(const std::string& source,const penta::runtime::ExecutionOptions& options,bool expected=true){const auto result=penta::runtime::execute(source,{},options);check(result.ok()==expected,"Bifurcation language accepts/rejects the expected scope.");if(result.ok()!=expected){for(const auto& d:result.analysis.diagnostics)std::cerr<<d.code<<": "<<d.message<<'\n';for(const auto& d:result.runtimeDiagnostics)std::cerr<<d.code<<": "<<d.message<<'\n';}}
#endif
}
int main(int argc,char** argv){try{
    using namespace penta::orbits::bifurcation;const auto path=std::filesystem::temp_directory_path()/("penta-bifurcation-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));penta::ode::NativeOptions native;native.cacheDirectory=path/"kernels";std::size_t compilations=0;native.compilationFinished=[&](double){++compilations;};const auto modules=argc>1?std::filesystem::absolute(argv[1]):std::filesystem::path{};
    Options options;options.parameter=0;options.tolerance=1e-9;const auto foldModel=model("ode saddle_node(t,real x;real mu){x'=mu+x*x;}");const auto fold=refine(foldModel,1,{.3},{-.1},options,native,modules);
    check(fold.report.converged&&std::string(fold.report.status)=="fold_candidate","Saddle-node augmented equations refine a true fold candidate.");check(std::abs(fold.state[0])<1e-8&&std::abs(fold.report.final_parameter)<1e-8,"Fold point agrees with the analytic normal form.");check(fold.report.simple&&fold.report.transverse&&fold.report.nondegenerate&&fold.report.criticality_computed,"Fold exposes simple eigenvalue and both nondegeneracy coefficients.");check(std::abs(std::abs(fold.report.crossing)-1)<1e-8&&std::abs(std::abs(fold.report.quadratic)-1)<1e-8,"Generated AD2 fold coefficients match exact derivatives.");
    const auto before=compilations;auto changed=options;changed.tolerance=1e-8;const auto reused=refine(foldModel,1,{.2},{-.05},changed,native,modules);check(compilations==before&&reused.key==fold.key&&reused.derivativeKey==fold.derivativeKey,"Runtime seed/parameter/tolerance edits reuse both native model and AD kernels.");
    const auto pentModel=model("ode pentfold(t,pentarnion q;pentarnion A){q'=scalar(A)+scalar(q)*scalar(q)-pure(q);}");const auto pentFold=refine(pentModel,1,{.2,.1,-.1,.15,.05},{-.05,10,20,30,40},options,native,modules);check(pentFold.report.converged&&std::string(pentFold.report.status)=="fold_candidate"&&pentFold.state.size()==5,"Full Pentarnion state and selected parameter coefficient refine without dropping dimensions.");for(const double value:pentFold.state)check(std::abs(value)<1e-7,"Pentarnion fold solves every retained coefficient equation.");
    const auto pitchfork=model("ode degenerate(t,real x;real mu){x'=mu*x-x*x*x;}");const auto degenerate=refine(pitchfork,1,{0},{0},options,native,modules);check(degenerate.report.converged&&!degenerate.report.nondegenerate&&!degenerate.report.transverse&&std::string(degenerate.report.status)=="inconclusive","A degenerate zero eigenvalue is not mislabeled as a generic fold.");
    const auto hopfModel=model("ode radial(t,real x,real y;real mu){x'=mu*x-y-(x*x+y*y)*x;y'=x+mu*y-(x*x+y*y)*y;}");auto hopfOptions=options;hopfOptions.kind=PENTA_BIFURCATION_HOPF;hopfOptions.auxiliary=0;const auto hopf=refine(hopfModel,1,{.1,.05},{.1},hopfOptions,native,modules);
    check(hopf.report.converged&&std::string(hopf.report.status)=="hopf_candidate","Native AD2 augmented system refines a simple Hopf crossing.");check(std::hypot(hopf.state[0],hopf.state[1])<1e-7&&std::abs(hopf.report.final_parameter)<1e-7&&std::abs(hopf.report.final_auxiliary-1)<1e-7,"Hopf location/frequency agree with the analytic normal form.");check(hopf.report.simple&&hopf.report.transverse&&std::abs(hopf.report.crossing-1)<1e-7,"Hopf crossing includes equilibrium-branch motion.");check(hopf.report.criticality_computed&&hopf.report.nondegenerate&&hopf.hopf.criticality=="supercritical",
          "Native AD3 and an isolated pair classify the supercritical normal form.");
    check(std::abs(hopf.hopf.coefficient+2)<1e-8&&hopf.hopf.phaseDifference<1e-10&&
          hopf.hopf.orbitParameterDirection==1,"Unit-mode normalization, phase invariance and local branch direction match the analytic model.");
    const auto subcriticalModel=model("ode radial_out(t,real x,real y;real mu){x'=mu*x-y+(x*x+y*y)*x;y'=x+mu*y+(x*x+y*y)*y;}");
    const auto subcritical=refine(subcriticalModel,1,{0,0},{-.02},hopfOptions,native,modules);
    check(subcritical.hopf.criticality=="subcritical"&&std::abs(subcritical.hopf.coefficient-2)<1e-8&&
          subcritical.hopf.orbitParameterDirection==-1,"The outward cubic changes both the criticality and emerging branch side.");
    const auto scaledModel=model("ode radial_scaled(t,real x,real y;real mu){x'=2*(mu*x-y-(x*x+y*y)*x/4);y'=2*(x+mu*y-(x*x+y*y)*y/4);}");
    const auto scaled=refine(scaledModel,1,{0,0},{.01},hopfOptions,native,modules);
    check(std::abs(scaled.report.final_auxiliary-2)<1e-8&&std::abs(scaled.hopf.coefficient+.5)<1e-8,
          "The coefficient scales with inverse squared coordinate scale and is invariant to positive constant time scaling.");
    auto shootOptions=hopfOptions;
    shootOptions.hopfSeedStep=.01;
    const auto shot=refine(hopfModel,1,{0,0},{.01},shootOptions,native,modules);
    check(shot.hopf.orbitState.size()==2&&std::abs(shot.hopf.orbitSeedParameter-.01)<1e-8&&
          std::abs(std::hypot(shot.hopf.orbitState[0],shot.hopf.orbitState[1])-.1)<1e-5,
          "A local normal form seed is corrected to the known nonzero circle.");
    check(std::abs(shot.hopf.orbitPeriod-2*std::acos(-1.0))<1e-5&&shot.hopf.orbitClosureResidual<1e-7&&
          shot.hopf.orbitNeutralError<1e-5&&shot.hopf.multipliersReal.size()==2,
          "Shooting reports the analytic period and independent closure and Floquet checks.");
    const auto pentHopfModel=model("ode pent_hopf(t,pentarnion p;real mu){p'=(mu-(scalar(p)*scalar(p)+coeff(p,1)*coeff(p,1)))*(scalar(p)+coeff(p,1)*i)+scalar(p)*i-coeff(p,1)-coeff(p,2)*j-coeff(p,3)*k-coeff(p,4)*ell;}");
    const auto pentHopf=refine(pentHopfModel,1,{0,0,0,0,0},{.01},hopfOptions,native,modules);
    check(pentHopf.state.size()==5&&pentHopf.hopf.criticality=="supercritical"&&std::abs(pentHopf.hopf.coefficient+2)<1e-8,
          "The same AD and normal form path classifies every real coordinate of a Pentarnion model.");
    const auto weakCubic=model("ode weak(t,real x,real y;real mu){x'=mu*x-y-1e-12*(x*x+y*y)*x;y'=x+mu*y-1e-12*(x*x+y*y)*y;}");
    const auto weak=refine(weakCubic,1,{0,0},{.01},hopfOptions,native,modules);
    check(weak.hopf.computed&&!weak.report.nondegenerate&&weak.hopf.criticality=="unresolved_near_degenerate"&&
          weak.hopf.orbitParameterDirection==0,"A tiny computed coefficient is recorded without assigning a criticality sign.");
    const auto multiplePairs=model("ode double_center(t,real x,real y,real u,real v;real mu){x'=mu*x-y;y'=x+mu*y;u'=mu*u-3*v;v'=3*u+mu*v;}");
    const auto multipleHopf=refine(multiplePairs,1,{0,0,0,0},{.01},hopfOptions,native,modules);
    check(!multipleHopf.hopf.computed&&multipleHopf.report.other_critical_modes==2&&
          multipleHopf.hopf.criticality=="unresolved_crossing","An additional critical pair prevents the simple Hopf classification.");
    const auto foldCurveModel=model("ode curve_fold(t,real x;real mu,real nu){x'=mu+nu*nu-x*x;}");
    auto curveOptions=options;
    curveOptions.curve.requested=true;
    curveOptions.curve.parameter=1;
    curveOptions.curve.points=7;
    curveOptions.curve.step=.1;
    curveOptions.curve.maximumStep=.1;
    const auto foldCurve=refine(foldCurveModel,1,{0},{0,0},curveOptions,native,modules);
    check(foldCurve.curve.completed&&foldCurve.curve.rows==7&&foldCurve.curve.secondary.back()>.3,
          "Native pseudo-arclength advances along a curved two-parameter fold locus.");
    double foldError=0;
    for(std::size_t row=0;row<foldCurve.curve.rows;++row){
        const double nu=foldCurve.curve.secondary[row];
        foldError=std::max(foldError,std::abs(foldCurve.curve.primary[row]+nu*nu));
    }
    check(foldError<1e-8&&foldCurve.curve.spectrumVerified.back()==1,
          "Fold corrector matches the analytic parabola and verifies its single critical eigenvalue per row.");
    auto growing=curveOptions;
    growing.curve.step=.035;
    growing.curve.maximumStep=.1;
    const auto uninterrupted=refine(foldCurveModel,1,{0},{0,0},growing,native,modules);
    auto split=growing;
    split.curve.points=3;
    const auto first=refine(foldCurveModel,1,{0},{0,0},split,native,modules);
    check(!first.curve.checkpoint.signature.empty()&&first.curve.checkpoint.nextStep>first.curve.stepSizes.back(),
          "A completed batch retains the grown step for its next predictor.");
    auto resume=growing;
    resume.curve.points=5;
    resume.curve.resume=first.curve.checkpoint;
    const auto resumed=refine(foldCurveModel,1,{0},{0,0},resume,native,modules);
    check(resumed.curve.resumed&&resumed.curve.completed&&resumed.curve.rows==5&&
          std::equal(resumed.curve.primary.begin(),resumed.curve.primary.end(),uninterrupted.curve.primary.begin()+2)&&
          std::equal(resumed.curve.secondary.begin(),resumed.curve.secondary.end(),uninterrupted.curve.secondary.begin()+2)&&
          std::equal(resumed.curve.tangents.begin(),resumed.curve.tangents.end(),
                     uninterrupted.curve.tangents.begin()+2*uninterrupted.curve.augmentedDimension),
          "Separate continuation batches reproduce uninterrupted state, parameters and tangents exactly.");
    auto corrupted=resume;
    corrupted.curve.resume.nextStep*=.9;
    const auto damaged=refine(foldCurveModel,1,{0},{0,0},corrupted,native,modules);
    check(damaged.curve.status=="curve_unavailable"&&damaged.curve.message.find("damaged")!=std::string::npos,
          "The numeric checkpoint checksum detects modified controller state.");
    auto changedScope=resume;
    changedScope.tolerance*=.1;
    const auto incompatible=refine(foldCurveModel,1,{0},{0,0},changedScope,native,modules);
    check(incompatible.curve.status=="curve_unavailable"&&
          incompatible.curve.message.find("does not match")!=std::string::npos,
          "A new tolerance cannot silently join a checkpointed branch.");
    auto stopOptions=curveOptions;
    stopOptions.curve.maximumParameter=.15;
    const auto stopped=refine(foldCurveModel,1,{0},{0,0},stopOptions,native,modules);
    check(!stopped.curve.completed&&stopped.curve.rows==2&&stopped.curve.status=="parameter_limit",
          "The secondary parameter event retains the valid prefix of the curve.");
    const auto hopfCurveModel=model("ode curve_hopf(t,real x,real y;real mu,real nu){x'=(mu+nu*nu)*x-(1+nu)*y-(x*x+y*y)*x;y'=(1+nu)*x+(mu+nu*nu)*y-(x*x+y*y)*y;}");
    auto hopfCurveOptions=hopfOptions;
    hopfCurveOptions.curve=curveOptions.curve;
    const auto hopfCurve=refine(hopfCurveModel,1,{0,0},{.01,0},hopfCurveOptions,native,modules);
    check(hopfCurve.curve.completed&&hopfCurve.curve.rows==7&&hopfCurve.curve.modeImag.size()==14,
          "Two-parameter Hopf continuation retains the frequency and both parts of the complex mode.");
    double hopfError=0;
    for(std::size_t row=0;row<hopfCurve.curve.rows;++row){
        const double nu=hopfCurve.curve.secondary[row];
        hopfError=std::max({hopfError,std::abs(hopfCurve.curve.primary[row]+nu*nu),
                           std::abs(hopfCurve.curve.frequency[row]-(1+nu))});
    }
    check(hopfError<1e-8&&hopfCurve.curve.spectrumVerified.back()==1,
          "Hopf locus and varying frequency agree with the analytic crossing.");
    auto badCurve=curveOptions;
    badCurve.curve.parameter=0;
    rejected([&]{(void)refine(foldCurveModel,1,{0},{0,0},badCurve,native,modules);},
             "A two-parameter curve rejects duplicate parameter coordinates.");
    const auto shifted=model("ode shifted(t,real x,real y;real mu){x'=(mu+.5*x)*(x-mu)-y-((x-mu)*(x-mu)+y*y)*(x-mu);y'=x-mu+(mu+.5*x)*y-((x-mu)*(x-mu)+y*y)*y;}");const auto movingEquilibrium=refine(shifted,1,{.1,0},{.1},hopfOptions,native,modules);check(movingEquilibrium.report.converged&&std::abs(movingEquilibrium.report.crossing-1.5)<1e-6,"Hopf transversality includes J_x times the nonconstant equilibrium branch derivative.");
    const auto zeroHopf=model("ode multiple(t,real x,real y,real z;real mu){x'=mu+x*x;y'=-z;z'=y;}");const auto extraCenter=refine(zeroHopf,1,{0,0,0},{0},options,native,modules);check(extraCenter.report.converged&&extraCenter.report.other_critical_modes==2&&std::string(extraCenter.report.status)=="inconclusive","Extra center modes prevent a codimension-one fold classification.");
    const auto center=model("ode center(t,real x,real y;real mu){x'=-y;y'=x;}");const auto noCrossing=refine(center,1,{0,0},{.1},hopfOptions,native,modules);check(noCrossing.report.converged&&!noCrossing.report.transverse&&std::string(noCrossing.report.status)=="inconclusive","A persistent center without eigenvalue crossing is not a Hopf candidate.");
    const auto flipModel=model("ode flip(t,real x,real y,real u,real v;real mu){x'=-y+(1-x*x-y*y)*x;y'=x+(1-x*x-y*y)*y;u'=((mu-1)/2+(mu+1)*x/2)*u+((mu+1)*y/2-.5)*v;v'=((mu+1)*y/2+.5)*u+((mu-1)/2-(mu+1)*x/2)*v;}");auto flipOptions=options;flipOptions.kind=PENTA_BIFURCATION_FLIP;flipOptions.auxiliary=6.2;flipOptions.tolerance=1e-7;flipOptions.solver.method=penta::ode::Method::Bdf;flipOptions.solver.rtol=1e-10;flipOptions.solver.atol=1e-12;flipOptions.fdAgreement=.01;const auto flip=refine(flipModel,1,{1,0,0,0},{.01},flipOptions,native,modules);
    std::cout<<"Flip refinement: "<<flip.report.status<<", mu="<<flip.report.final_parameter<<", T="<<flip.report.final_auxiliary<<", residual="<<flip.report.residual<<", crossing="<<flip.report.crossing<<", FD agreement="<<flip.report.step_difference<<'\n';
    check(flip.report.converged&&std::string(flip.report.status)=="period_doubling_candidate","A known autonomous4D normal form refines a simple period-doubling candidate.");check(std::abs(flip.report.final_parameter)<1e-6&&std::abs(flip.report.final_auxiliary-2*std::acos(-1.0))<1e-6,"Flip parameter and cycle period match the exact model.");check(std::abs(flip.report.critical_real+1)<1e-6&&flip.report.neutral_error<1e-6&&flip.report.amplitude>1,"Flip retains closure, neutral multiplier and nontrivial orbit evidence.");check(flip.report.simple&&flip.report.transverse&&flip.report.step_refined&&std::abs(flip.report.crossing+2*std::acos(-1.0))<.005,"Floquet crossing has an independent exact derivative and step refinement.");check(!flip.report.criticality_computed,"Cubic period-doubling criticality/emerging branch direction is not inferred.");
    auto low=options;low.maximumBytes=1024;rejected([&]{(void)refine(foldModel,1,{.1},{0},low,native,modules);},"Augmented/native derivative buffers respect max_bytes.");
    const auto forced=model("ode forced(t,real x;real mu){x'=mu+x*x+sin(t);}");rejected([&]{(void)refine(forced,1,{.1},{0},options,native,modules);},"Nonautonomous bifurcation conventions are not silently inferred.");
    auto cancelled=native;cancelled.cancellation=std::make_shared<std::atomic_bool>(true);rejected([&]{(void)refine(foldModel,1,{.1},{0},options,cancelled,modules);},"Bifurcation refinement supports cooperative cancellation.");
#ifndef PENTA_BIFURCATION_NATIVE_ONLY
    penta::runtime::ExecutionOptions execution;execution.dataDirectory=path;execution.odeCacheDirectory=native.cacheDirectory;execution.numericModuleDirectory=modules;
    language("ode fold(t,real x;real mu){x'=mu+x*x;}record r=refinebifurcation(fold,[.2],options(kind=\"fold\",parameter=\"mu\",parameters=options(mu=-.05)));assert(r.converged==1&&r.simple==1&&r.transverse==1);assert(abs(r.parameter)<1e-6);",execution);
    language("ode h(t,real x,real y;real mu){x'=mu*x-y;y'=x+mu*y;}record r=refinebifurcation(h,[0,0],options(kind=\"hopf\",parameter=\"mu\",parameters=options(mu=.1)));assert(abs(r.frequency-1)<1e-6);assert(r.criticality_computed==1);assert(r.nondegenerate==0);assert(r.hopf_normal_form.criticality==\"unresolved_near_degenerate\");",execution);
    language(R"(
ode tf(t,real x;real mu,real nu){x'=mu+nu*nu-x*x;}
record r=refinebifurcation(tf,[0],options(parameter="mu",parameters=options(mu=0,nu=0),
    curve=options(parameter="nu",points=6,step=.1,max_step=.1),tolerance=1e-9));
assert(r.curve.rows==6&&r.curve.completed==1&&r.curve.spectral_check_passed(end)==1);
assert(abs(r.curve.primary_parameter(end)+r.curve.secondary_parameter(end)^2)<1e-8);
branchplot(r.curve);xlabel("nu");ylabel("mu");
)",execution);
#endif
}catch(const std::exception& error){++failures;std::cerr<<error.what()<<'\n';}std::cout<<checks<<" native bifurcation checks, "<<failures<<" failures\n";return failures?1:0;}
