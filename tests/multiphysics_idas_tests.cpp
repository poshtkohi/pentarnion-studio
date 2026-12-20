#include "penta/idas.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Id=std::size_t;
int checks=0;
void check(bool ok,const char* msg) {
    ++checks;
    if (!ok) throw std::runtime_error(msg);
}
void near(double actual,double expected,double bound=1e-7) {
    ++checks;
    if (!(std::abs(actual-expected)<=bound))
        throw std::runtime_error("Expected "+std::to_string(expected)+", got "+std::to_string(actual));
}
void reject(auto fn,const std::string& reason) {
    ++checks;
    try { fn(); }
    catch (const std::exception& e) {
        if (std::string(e.what()).find(reason)!=std::string::npos) return;
        throw std::runtime_error("Expected "+reason+", got "+e.what());
    }
    throw std::runtime_error("Missing rejection of "+reason);
}

AdaptiveProblem decay(double lambda) {
    AdaptiveProblem p;
    p.initial={1};
    p.differential={1};
    p.residual=[lambda](double,StateView y,StateView yp,std::span<double> out) {
        out[0]=yp[0]+lambda*y[0];
    };
    p.jacobian=[lambda](double,StateView,StateView,double cj,const EmitEntry& emit) {
        emit(0,0,lambda);
        emit(0,0,cj);
    };
    return p;
}
void checkDecay() {
    auto p=decay(4);
    AdaptiveOptions o;
    o.outputTimes={0.1,0.3,0.35,0.98};
    o.rtol=1e-8; o.atol={1e-10}; o.maxStep=.025; o.initialStep=.01;
    auto expected=adaptiveTimes(o,1);
    std::vector<double> samples;
    p.frame=[&](double t,StateView y,StateView yp) {
        samples.push_back(t);
        near(y[0],std::exp(-4*t),1e-7);
        if (!t) near(yp[0],-4,1e-6);
    };
    const auto r=solveAdaptive(p,o);
    check(samples==expected,"Missed requested sample time.");
    const auto n=r.steps.size();
    check(n>40 && r.times.size()==n && r.errors.size()==n && r.iterations.size()==n &&
          r.orders.size()==n,"Invalid step diagnostics.");
    check(*std::max_element(r.orders.begin(),r.orders.end())>=2,"Expected variable order.");
    check(*std::max_element(r.steps.begin(),r.steps.end())<=.0250001,"Exceeded maximum step.");
    check(*std::max_element(r.errors.begin(),r.errors.end())>0,"Missing error diagnostics.");
    check(*std::min_element(r.iterations.begin(),r.iterations.end())>=0,"Negative iterations.");
    check(*std::max_element(r.iterations.begin(),r.iterations.end())>=1,"Missing Newton diagnostics.");
    check(r.errorFailures>0 && r.rejected==r.errorFailures+r.convergenceFailures,"Expected rejected trials.");
    near(std::accumulate(r.steps.begin(),r.steps.end(),0.),1,1e-13);
}

// z = source + y, y' = -z. Initial algebraic data are intentionally wrong.
// Scheduled actions change z instantly while y remains continuous.
void mixedSystem() {
    double source=0;
    AdaptiveProblem p;
    p.initial={1,9};
    p.derivative={2,0};
    p.differential={1,0};
    p.residual=[&](double,StateView y,StateView yp,std::span<double> out){
        out[0]=yp[0]+y[1];
        out[1]=y[1]-source-y[0];
    };
    p.jacobian=[](double,StateView,StateView,double cj,const EmitEntry& emit) {
        emit(0,0,cj); emit(0,1,1);
        emit(1,0,-1); emit(1,1,1);
    };
    p.events={{"on",.2,0,0,{},[&](double){source=2;}},
              {"off",.8,0,0,{},[&](double){source=0;}},
              {"last",1,0,0,{},[&](double){source=1;}}};
    p.frame=[&](double t,StateView y,StateView yp) {
        const double end=std::exp(-.2);
        const double v=t<=.2?std::exp(-t):t<=.8?(end+2)*std::exp(.2-t)-2:
                       ((end+2)*std::exp(-.6)-2)*std::exp(.8-t);
        near(y[0],v,5e-7);
        near(y[1],v+source,5e-7);
        near(yp[0],-v-source,2e-6);
    };
    AdaptiveOptions o;
    o.outputTimes={0,.1,.2,.75,.9,1};
    o.rtol=1e-8; o.atol={1e-10,1e-10};
    const auto r=solveAdaptive(p,o);
    check(r.eventTimes==std::vector<double>{.2,.8,1},"Incorrect event times.");
    check(r.eventIndices==std::vector<Id>{0,1,2},"Incorrect event identities.");
}
void periodic() {
    AdaptiveProblem p=decay(0);
    double f=0;
    p.residual=[&](double,StateView,StateView yp,std::span<double> out){out[0]=yp[0]-f;};
    p.events={{"rise",0,.2,0,{},[&](double){f=1;}},
              {"fall",.1,.2,0,{},[&](double){f=0;}}};
    AdaptiveOptions o;
    o.outputTimes={0,.1,.2,.3,.4,.6,.9,1};
    p.frame=[&](double t,StateView y,StateView yp) {
        near(y[0],1+.1*std::ceil(5*t-1e-9),1e-6);
        near(yp[0],f);
    };
    const auto r=solveAdaptive(p,o);
    check(r.eventTimes.size()==11,"Dropped periodic events.");
    for (Id i=0;i<11;++i) near(r.eventTimes[i],.1*double(i),1e-14);
    for (auto& e:p.events) e.skipStart=true;
    o.start=.4;
    o.outputTimes={.6,.8};
    p.initial[0]=1.2;
    const auto next=solveAdaptive(p,o);
    check(next.eventTimes.size()==6,"Replayed an old event at restart.");
    near(next.eventTimes.front(),.5);
}
void crossing() {
    auto p=decay(0);
    AdaptiveOptions o;
    o.end=3.25;
    o.initialStep=.15;
    double slope=1;
    p.residual=[&](double,StateView,StateView yp,std::span<double> out){out[0]=yp[0]-slope;};
    p.events={{"high",0,0,1,[](double,StateView y){return y[0]-2;},[&](double){slope=-1;}},
              {"low",0,0,-1,[](double,StateView y){return y[0]-1;},[&](double){slope=1;}}};
    p.frame=[](double t,StateView y,StateView yp){
        if (t>0) {near(y[0],1.75);near(yp[0],-1);}
    };
    const auto r=solveAdaptive(p,o);
    check(r.eventIndices==std::vector<Id>{0,1,0},"State event direction or initial root.");
    for (Id j=0;j<3;++j) near(r.eventTimes[j],double(j+1));
    slope=1;
    o.maxEvents=2;
    reject([&]{solveAdaptive(p,o);},"event limit");
}
void stiff() {
    auto p=decay(1e5);
    int analytic=0;
    p.residual=[](double t,StateView y,StateView yp,std::span<double> r){
        r[0]=yp[0]+1e5*(y[0]-std::cos(t))+std::sin(t);
    };
    p.jacobian=[&](double,StateView,StateView,double cj,const EmitEntry& emit) {
        ++analytic;
        emit(0,0,1e5+cj);
    };
    p.frame=[](double t,StateView y,StateView){near(y[0],std::cos(t),2e-6);};
    AdaptiveOptions o;
    o.outputTimes={.4,.42,.6};
    o.rtol=1e-7;
    const auto r=solveAdaptive(p,o);
    check(analytic>0 && r.steps.size()<1000,"Stiff BDF integration.");
}

// A 4200-DOF tridiagonal system exercises restarted Krylov with incomplete
// factorisation. The uniform mode has a known exponential solution.
void diffusion() {
    constexpr Id n=4200;
    auto p=decay(1);
    p.initial.assign(n,1);
    p.differential.assign(n,1);
    p.residual=[](double,StateView y,StateView yp,std::span<double> r){
        for (Id i=0;i<n;++i) {
            r[i]=yp[i]+y[i];
            if (i) r[i]+=10*(y[i]-y[i-1]);
            if (i+1<n) r[i]+=10*(y[i]-y[i+1]);
        }
    };
    p.jacobian=[](double,StateView,StateView,double cj,const EmitEntry& emit) {
        for (Id i=0;i<n;++i) {
            emit(i,i,cj+1);
            if (i) {emit(i,i,10); emit(i,i-1,-10);}
            if (i+1<n) {emit(i,i,10); emit(i,i+1,-10);}
        }
    };
    p.frame=[](double t,StateView y,StateView) {
        const auto [lo,hi]=std::minmax_element(y.begin(),y.end());
        near(*lo,std::exp(-t),1e-4); near(*hi,std::exp(-t),1e-4);
    };
    AdaptiveOptions o;
    o.end=0.12;
    o.maxBytes=32U*1024*1024;
    solveAdaptive(p,o);
}

void grid() {
    AdaptiveOptions o;
    o.start=.4;
    o.outputTimes={.4,.5,.65,1};
    check(adaptiveTimes(o,3)==o.outputTimes,"Added duplicate endpoints.");
    o.atol={1,2,3};
    check(adaptiveTimes(o,3)==o.outputTimes,"Vector tolerance layout.");
    o.atol={1};
    std::vector<TimeEvent> events{
        {"missed",.1,0,0,{},[](double){}},
        {"repeat",.1,.15,0,{},[](double){}},
        {"single",.4,0,0,{},[](double){}},
    };
    auto times=scheduleEvents(events,o);
    check(times.size()==6 && times[0].index==1 && times[1].index==2,"Scheduled declaration order.");
    near(times.front().time,.4); near(times.back().time,1);
    auto bad=[&](auto fn,const std::string& reason) {
        auto copy=o;
        fn(copy);
        reject([&]{adaptiveTimes(copy,1);},reason);
    };
    bad([](auto& x){x.end=x.start;},"interval");
    bad([](auto& x){x.outputTimes={.4,.4};},"Output");
    bad([](auto& x){x.outputTimes={.35};},"Output");
    bad([](auto& x){x.outputTimes={.45,.41};},"Output");
    bad([](auto& x){x.outputTimes={std::numeric_limits<double>::quiet_NaN()};},"Output");
    bad([](auto& x){x.initialStep=-1;},"step");
    bad([](auto& x){x.minStep=1; x.initialStep=.3;},"step");
    bad([](auto& x){x.maxStep=.5; x.initialStep=1;},"step");
    bad([](auto& x){x.rtol=0;},"rtol");
    bad([](auto& x){x.atol={0};},"atol");
    bad([](auto& x){x.atol={.1,.2};},"atol");
    bad([](auto& x){x.maxNewtonIterations=0;},"Newton");
    bad([](auto& x){x.maxInitialIterations=1001;},"Newton");
    bad([](auto& x){x.maxSteps=1;},"step");
    bad([](auto& x){x.maxEvents=0;},"event");
    bad([](auto& x){x.outputTimes.resize(10001);},"10000");
    auto invalid=[&](auto fn,const std::string& reason) {
        auto copy=events;
        fn(copy);
        reject([&]{scheduleEvents(copy,o);},reason);
    };
    invalid([](auto& e){e.front().period=-1;},"finite");
    invalid([](auto& e){e.front().direction=1;},"direction");
    invalid([](auto& e){e.front().name="repeat";},"name");
    invalid([](auto& e){e.front().action={};},"action");
    invalid([](auto& e){e.front().period=1e-20;},"resolution");
    invalid([](auto& e){e.front().period=1e-6;},"max_events");
}

void simultaneousActions() {
    auto p=decay(0);
    double drive=0;
    p.residual=[&](double,StateView,StateView yp,std::span<double> r){r[0]=yp[0]-drive;};
    // The last time differs from the endpoint by one representation unit.
    // An initial zero root is ignored. All three scheduled actions run once.
    p.events={{"initial",0,0,0,{},[&](double){drive=1;}},
              {"first",.3,0,0,{},[&](double){drive=2;}},
              {"last",.1+.2,0,0,{},[&](double){drive=3;}},
              {"initial root",0,0,1,[](double,StateView y){return y[0]-1;},[&](double){drive=4;}}};
    p.frame=[](double t,StateView y,StateView yp) {
        near(y[0],1+t);
        near(yp[0],t==0?1.:3.);
    };
    AdaptiveOptions o;
    o.end=.3;
    const auto report=solveAdaptive(p,o);
    check(report.eventTimes==std::vector<double>{0,.3,.3},"Incorrect simultaneous dates.");
    check(report.eventIndices==std::vector<Id>{0,1,2},"Simultaneous declaration order.");
    check(*std::min_element(report.iterations.begin(),report.iterations.end())>=0,
          "Negative iteration count across reinitialisation.");
}

void failures() {
    auto p=decay(1);
    AdaptiveOptions o;
    const auto invalid=[&](auto fn,const std::string& reason) {
        auto copy=p;
        auto opt=o;
        fn(copy,opt);
        reject([&]{solveAdaptive(copy,opt);},reason);
    };
    invalid([](auto& q,auto&){q.initial[0]=std::numeric_limits<double>::infinity();},"Nonfinite");
    invalid([](auto& q,auto&){q.differential={0};},"mask");
    invalid([](auto& q,auto&){q.derivative={1,2};},"lengths");
    invalid([](auto& q,auto&){q.jacobian={};},"Jacobian");
    invalid([](auto& q,auto&){q.jacobian=[](double,StateView,StateView,double,const EmitEntry& e){e(0,1,3);};},"index");
    invalid([](auto& q,auto&){q.residual=[](double,StateView,StateView,std::span<double>){throw std::runtime_error("test callback");};},"test callback");
    invalid([](auto& q,auto&){q.residual=[](double,StateView,StateView,std::span<double>){throw std::domain_error("trial rejected");};},"trial rejected");
    invalid([](auto& q,auto&){q.events={{"root",0,0,0,[](double,StateView){return std::numeric_limits<double>::infinity();},[](double){}}};},"Nonfinite state event");
    invalid([](auto&,auto& a){a.maxSteps=1;},"step limit");
    invalid([](auto&,auto& a){a.maxBytes=1024;},"memory budget");
    struct Cancel {};
    int polls=0;
    p.check=[&]{if (++polls==10) throw Cancel{};};
    try {solveAdaptive(p,o);}
    catch (const Cancel&){++checks;return;}
    throw std::runtime_error("Missed cancellation through C callbacks.");
}

} // namespace
int main() {
    try {
        checkDecay();
        mixedSystem();
        periodic();
        crossing();
        stiff();
        diffusion();
        grid();
        simultaneousActions();
        failures();
        std::cout<<checks<<" adaptive time integration checks passed.\n";
    } catch (const std::exception& e) {
        std::cerr<<"Check "<<checks<<": "<<e.what()<<'\n';
        return 1;
    }
}
