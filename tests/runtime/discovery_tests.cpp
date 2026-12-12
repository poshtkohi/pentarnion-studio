#include "discovery/discovery_module.hpp"
#include "runtime/data_io.hpp"
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <limits>
namespace {
int checks=0,failures=0;
void require(bool value,const char* text){++checks;if(!value){++failures;std::cerr<<"FAIL: "<<text<<'\n';}}
template<class F>void rejects(F action,const char* text){bool rejected=false;try{action();}catch(const std::exception&){rejected=true;}require(rejected,text);}
std::shared_ptr<const penta::language::OdeDefinition> model(const char* text){const auto source=penta::language::analyse(text);if(!source.ok())throw std::runtime_error("Discovery test model did not check.");return source.program.statements.front().ode;}
}
int main(){try{
    const auto directory=std::filesystem::temp_directory_path()/("penta-discovery-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    penta::ode::NativeOptions native;native.cacheDirectory=directory/"kernels";std::size_t compilations=0;native.compilationFinished=[&](double){++compilations;};
    penta::ode::PreparedModel oscillator(*model("ode oscillator(t,real x,real v){x'=v;v'=-x;}"),native);
    penta::discovery::Module module;
    penta::discovery::Options o;o.native=native;o.runs=8;o.physicalCoordinates=2;o.threads=1;o.batchSize=8;o.solver.t1=20;o.solver.sampleStep=.02;o.solver.rtol=1e-10;o.solver.atol=1e-12;o.returnTolerance=.01;o.minReturnTime=1;
    for(std::size_t row=0;row<o.runs;++row){o.initial.push_back(1+.1*row);o.initial.push_back(.1*row);o.gamma.push_back(double(row)/8);}
    const auto serial=module.run(oscillator,o);require(serial.completed==8,"Native serial candidate completion.");require(compilations==1,"One native kernel preparation for all candidates.");
    o.threads=4;const auto parallel=module.run(oscillator,o);require(parallel.completed==8,"Parallel candidate completion.");require(parallel.parallel.threadsUsed>1,"Native search actually uses pool workers.");
    for(std::size_t row=0;row<o.runs;++row){
        require(serial.status[row]==PENTA_DISCOVERY_PERIODIC,"Known harmonic orbit is a periodic candidate.");
        require(serial.status[row]==parallel.status[row],"Deterministic finite-time classifications.");
        for(std::size_t k=0;k<2;++k)require(serial.states[row*2+k]==parallel.states[row*2+k],"Bit-identical independent run results for this backend/build.");
        const double expected=(1+.1*row)*std::cos(20)+.1*row*std::sin(20);
        require(std::abs(serial.states[row*2]-expected)<1e-7,"Independent analytic harmonic solution.");
        require(std::abs(serial.period[row]-2*std::acos(-1))<.1,"Full-state return period candidate.");
    }
    auto broad=o;
    broad.runs=1;broad.initial={.03,0};broad.gamma={.5};broad.batchSize=1;broad.threads=1;
    broad.returnTolerance=.1;
    const double harmonicPeriod=2*std::acos(-1);
    for(double horizon:{20.,-20.}){
        broad.solver.t1=horizon;
        const auto repeated=module.run(oscillator,broad);
        require(repeated.status[0]==PENTA_DISCOVERY_PERIODIC&&std::abs(repeated.period[0]-harmonicPeriod)<1e-3,
                "A wide full-state return tolerance identifies one closest passage per cycle in either time direction.");
        require(repeated.returnError[0]>=0&&repeated.returnError[0]<.001,
                "The sampled minimum remains available as the recurrence error.");
    }
    broad.solver.t1=8;
    const auto once=module.run(oscillator,broad);
    require(once.status[0]==PENTA_DISCOVERY_RECURRENT&&once.period[0]==0,
            "One wide passage cannot supply the three distinct returns needed for a period candidate.");
    o.checkpoint=directory/"experiment.json";o.batchSize=2;o.native.cancellation=std::make_shared<std::atomic_bool>(false);
    o.progress=[&](std::size_t done,std::size_t){if(done>=4)o.native.cancellation->store(true);};
    const auto stopped=module.run(oscillator,o);require(stopped.cancelled&&stopped.completed==4,"Cancellation leaves completed-task ledger.");
    require(std::filesystem::exists(o.checkpoint),"Atomic checkpoint is written on cancellation.");
    o.native.cancellation=std::make_shared<std::atomic_bool>(false);o.progress={};o.resume=true;
    const auto resumed=module.run(oscillator,o);require(resumed.restored==4&&resumed.completed==8,"Resume skips completed tasks.");
    require(resumed.status==serial.status&&resumed.states==serial.states,"Resumed scientific results equal uninterrupted reference.");
    auto changed=o;changed.initial[0]+=.1;rejects([&]{(void)module.run(oscillator,changed);},"Changed inputs reject old checkpoint.");
    auto all=module.run(oscillator,o);require(all.restored==8&&all.completed==8,"Completed checkpoint replay avoids solver work.");
    auto malformed=o;malformed.gamma[0]=std::numeric_limits<double>::quiet_NaN();rejects([&]{(void)module.run(oscillator,malformed);},"Invalid gamma preflight.");
    malformed=o;malformed.maximumBytes=1024;rejects([&]{(void)module.run(oscillator,malformed);},"Result memory budget preflight.");
    penta::ode::PreparedModel growth(*model("ode growth(t,real x){x'=x;}"),native);
    penta::discovery::Options threshold;threshold.native=native;threshold.runs=1;threshold.physicalCoordinates=1;threshold.initial={1};threshold.gamma={1};threshold.escapeRadius=2;threshold.solver.t1=10;threshold.solver.rtol=1e-11;threshold.solver.atol=1e-13;
    const auto escaped=module.run(growth,threshold);require(escaped.status[0]==PENTA_DISCOVERY_THRESHOLD,"Cutoff is threshold_reached, never blow-up proof.");
    require(std::abs(escaped.stopTimes[0]-std::log(2))<1e-8,"Threshold uses accurately localized solver event.");
    auto stretch=threshold;
    stretch.solver.method=penta::ode::Method::Erk;
    stretch.solver.sampleStep=.13;
    stretch.solver.t1=5;
    stretch.solver.rtol=1e-9;
    stretch.solver.atol=1e-11;
    stretch.initial={.01};
    stretch.escapeRadius=20;
    stretch.transient=.4;
    stretch.chaosScreen=true;
    stretch.stretchStep=.73;
    stretch.stretchWindows=4;
    stretch.returnTolerance=.001;
    stretch.checkpoint=directory/"stretch.json";
    const auto stretched=module.run(growth,stretch);
    require(stretched.status[0]==PENTA_DISCOVERY_BOUNDED&&stretched.returnError[0]>stretch.returnTolerance,
            "Direct screening runs even when the trajectory has no near return.");
    require(stretched.stretchAvailable[0]==1&&stretched.stretchPositiveWindows[0]==4&&
            std::abs(stretched.stretchExponents[0]-1)<1e-7&&std::abs(stretched.stretchScores[0]-1)<1e-7,
            "Renormalized ERK tangent growth agrees with a known exponent over every post-transient window.");
    require(std::abs(stretched.states[0]-.01*std::exp(5.0))<1e-7,"Segmented tangent solve also retains the ordinary physical solution.");
    stretch.resume=true;
    const auto retained=module.run(growth,stretch);
    require(retained.restored==1&&retained.stretchScores==stretched.stretchScores&&
            retained.stretchAvailable==stretched.stretchAvailable,"Tangent screening diagnostics survive checkpoint replay.");
    stretch.resume=false;
    stretch.checkpoint.clear();
    stretch.escapeRadius=.1;
    const auto escapedStretch=module.run(growth,stretch);
    require(escapedStretch.status[0]==PENTA_DISCOVERY_THRESHOLD&&escapedStretch.stretchAvailable[0]==0&&
            std::abs(escapedStretch.stopTimes[0]-std::log(10.0))<1e-7,"Escaping trajectories retain the accurate threshold and no complete stretch score.");
    auto regular=o;
    regular.resume=false;
    regular.checkpoint.clear();
    regular.chaosScreen=true;
    regular.solver.method=penta::ode::Method::Erk;
    const auto neutral=module.run(oscillator,regular);
    require(neutral.parallel.threadsUsed>1&&std::abs(neutral.stretchScores[0])<1e-8&&
            neutral.stretchPositiveWindows[0]==0,"The parallel tangent screen keeps a harmonic oscillator neutral.");
    regular.solver.method=penta::ode::Method::Bdf;
    rejects([&]{(void)module.run(oscillator,regular);},"Direct stretch screening requires explicit ERK.");
    penta::ode::PreparedModel domain(*model("ode domain(t,real x;real a){x'=sqrt(a);}"),native);
    penta::discovery::Options isolated;isolated.native=native;isolated.runs=2;isolated.physicalCoordinates=1;isolated.initial={0,0};isolated.parameters={1,-1};isolated.gamma={1,1};isolated.threads=2;isolated.solver.t1=.1;
    const auto failed=module.run(domain,isolated);require(failed.status[0]!=PENTA_DISCOVERY_FAILURE&&failed.status[1]==PENTA_DISCOVERY_FAILURE,"One invalid native candidate is isolated.");
    require(!failed.messages[1].empty(),"Numerical failure keeps diagnostic text.");
    require(std::string(penta::discovery::statusName(PENTA_DISCOVERY_BOUNDED))=="bounded_over_horizon","Finite-time status wording.");
}catch(const std::exception& e){++failures;std::cerr<<e.what()<<'\n';}
std::cout<<checks<<" native discovery checks, "<<failures<<" failures\n";return failures?1:0;}
