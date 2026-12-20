#include "penta/membrane.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace penta::mp::cell;

namespace {
void expect(bool ok,const char* what) {if (!ok) throw std::runtime_error(what);}
void near(double actual,double target,double tolerance,const char* what) {
    expect(std::abs(actual-target)<=tolerance,what);
}
template<class F> void rejects(F operation,const char* what) {
    try {operation();}
    catch (const std::invalid_argument&) {return;}
    throw std::runtime_error(what);
}
Input patch(std::string mode) {
    Input x;
    x.mode=std::move(mode);
    x.mesh.points={{1,0,0},{0,0,0},{0,1,0}};
    x.mesh.cells={{0,2,1,0}};
    return x;
}

void passive() {
    auto in=patch("passive");
    in.parameters={{"cm_gradient",1},{"dt",0.07},{"onset",0.913},{"offset",4.436}};
    const auto out=membrane(in);
    const auto& voltage=out.fields.front();
    expect(voltage.times.front()==0 && voltage.times.back()==0.01,"field time units");
    expect(out.metrics.at("probe_node")==2,"probe at minimum x");
    for (const auto& field:out.fields) {
        expect(field.times==voltage.times && field.values.size()==field.times.size(),"common times");
        for (const auto& frame:field.values) expect(frame.size()==3,"one value per node");
    }
    const auto exact=[](double t,double tau) {
        const double pulse=std::clamp(t,0.913,4.436)-0.913;
        return -65+10*(1-std::exp(-pulse/tau))*std::exp(-std::max(0.,t-4.436)/tau);
    };
    for (std::size_t k=0;k<voltage.times.size();++k) {
        const double t=voltage.times[k]*1000;
        near(voltage.values[k][0],exact(t,20),1e-10,"right RC");
        near(voltage.values[k][1],exact(t,10),1e-10,"left RC");
    }
    const auto& t=out.traces.at("time_ms");
    expect(std::find(t.begin(),t.end(),0.913)!=t.end() && std::find(t.begin(),t.end(),4.436)!=t.end(),
           "unaligned current pulse boundaries");
    near(out.metrics.at("balance_error"),0,1e-10,"integrated charge balance");
    MembraneParameters p;
    p.g_leak=0;
    auto s=initialMembrane(p);
    const auto c=stepMembrane(p,s,0,3,2);
    near(s.voltage,-59,1e-12,"capacitor without leak");
    near(c.capacitive,2,1e-12,"capacitor current");
}

void clamp() {
    auto in=patch("voltage_clamp");
    in.parameters={{"density_gradient",1}};
    const auto out=membrane(in);
    const auto& log=out.traces;
    near(log.at("capacitive_current").at(100)*0.01,45,1e-10,"depolarising jump charge");
    near(log.at("capacitive_current").at(600)*0.01,-45,1e-10,"return jump charge");
    near(log.at("voltage").at(100),-20,0,"step start");
    near(log.at("voltage").at(600),-65,0,"step end");
    const double alpha=2/(1-std::exp(-2.)),beta=4*std::exp(-2.5);
    const double steady=alpha/(alpha+beta);
    const double m=steady+(0.05293248525725-steady)*std::exp(-alpha-beta);
    near(log.at("m").at(200),m,1e-12,"exact sodium activation at 2 ms");
    near(log.at("clamp_current").at(200),log.at("ionic_current").at(200),1e-10,"constant command");
    const double leak=0.3*(-20+54.387);
    near(out.fields.at(1).values.at(20).at(0)-leak,2*(log.at("ionic_current").at(200)-leak),
         1e-8,"density scales active channels only");
    for (double v:{-40.,-55.}) {
        MembraneParameters p;
        p.kind=MembraneKind::hodgkin_huxley;
        auto s=initialMembrane(p);
        const auto c=stepMembrane(p,s,0,0.125,0,v);
        near(s.voltage,v,0,"command at gate singularity");
        near(c.clamp,c.capacitive+c.mean_ionic,1e-10,"clamp charge balance");
    }
}

// Independent RK4 reference for the fully coupled current balance and
// gates. The stimulus edges coincide with step boundaries.
double reference() {
    using State=std::array<double,4>;
    State y{-65,0.05293248525724958,0.5961207535084603,0.3176769140606974};
    auto rhs=[](State u,double drive) {
        const auto [v,m,h,n]=u;
        return State{drive-120*m*m*m*h*(v-50)-36*n*n*n*n*(v+77)-0.3*(v+54.387),
                     (1-m)*0.1*(v+40)/(1-std::exp(-(v+40)/10))-4*m*std::exp(-(v+65)/18),
                     (1-h)*0.07*std::exp(-(v+65)/20)-h/(1+std::exp(-(v+35)/10)),
                     (1-n)*0.01*(v+55)/(1-std::exp(-(v+55)/10))-0.125*n*std::exp(-(v+65)/80)};
    };
    constexpr int perMs=4000;
    constexpr double dt=1.0/perMs;
    for (int j=0;j<3*perMs;++j) {
        const double drive=j>=perMs && j<2*perMs?20:0;
        const auto stage=[&](State k,double step) {
            for (int i=0;i<4;++i) k[i]=y[i]+step*k[i];
            return rhs(k,drive);
        };
        const auto a=rhs(y,drive),b=stage(a,dt/2),c=stage(b,dt/2),d=stage(c,dt);
        for (int i=0;i<4;++i) y[i]+=dt*(a[i]+2*b[i]+2*c[i]+d[i])/6;
    }
    return y[0];
}
void spike() {
    auto in=patch("hodgkin_huxley");
    const auto out=membrane(in);
    expect(out.metrics.at("spikes")==1,"one positive crossing");
    near(out.metrics.at("peak_voltage"),40.5,0.2,"action potential peak");
    near(out.metrics.at("minimum_voltage"),-76.18,0.1,"afterpotential");
    const double ref=reference();
    const double coarse=std::abs(out.traces.at("voltage").at(300)-ref);
    in.parameters={{"duration",3},{"dt",0.005}};
    const double fine=std::abs(membrane(in).metrics.at("final_voltage")-ref);
    expect(fine<0.01 && fine<coarse*0.27,"second-order approach to coupled RK4");
    std::cout<<"HH V(3 ms) RK4 "<<ref<<", errors "<<coarse<<", "<<fine<<'\n';
}

void markov() {
    auto in=patch("markov");
    near(membrane(in).metrics.at("final_open"),0.8*(1-std::exp(-5.)),1e-11,"two-state solution");
    in.parameters={{"alpha",0.4},{"beta",0},{"inactivate",0.4}};
    const auto out=membrane(in);
    near(out.metrics.at("probability_error"),0,1e-12,"probability conservation");
    const auto& log=out.traces;
    for (std::size_t j=0;j<log.at("time_ms").size();++j) {
        const double z=0.4*log.at("time_ms")[j];
        near(log.at("closed_probability")[j],std::exp(-z),1e-11,"closed");
        near(log.at("open_probability")[j],z*std::exp(-z),1e-11,"open");
        near(log.at("inactive_probability")[j],1-(1+z)*std::exp(-z),1e-11,"inactive");
    }
    MembraneParameters p;
    p.kind=MembraneKind::markov;
    p.initial={1,0,0,0};
    p.open_weights={0,0.5,1,0};
    p.transitions={{0,1,2},{1,2,2},{2,3,2}};
    auto s=initialMembrane(p);
    auto c=stepMembrane(p,s,0,1,0,-55);
    near(c.open_probability,3*std::exp(-2.),1e-12,"general weighted states");
    stepMembrane(p,s,1,100,0,-55);
    near(s.probabilities.back(),1,1e-12,"stiff absorbing chain");
    p.initial={1,0};p.open_weights={0,1};
    p.transitions={{0,1,0.5,std::log(2.)/10},{1,0,1}};
    s=initialMembrane(p);
    c=stepMembrane(p,s,0,1,0,-55);
    near(c.open_probability,0.5*(1-std::exp(-2.)),1e-12,"voltage-dependent rates");
}

void callbacks() {
    MembraneParameters p;
    p.kind=MembraneKind::custom;
    p.density=2;
    p.custom.initial={0};
    p.custom.advance=[](ChannelContext ctx,double dt,std::span<double> state) {
        state[0]+=dt*ctx.strain;
    };
    p.custom.evaluate=[](ChannelContext ctx,std::span<const double> state) {
        return ChannelResponse{state[0],-35,ctx.time,state[0]};
    };
    auto s=initialMembrane(p),other=initialMembrane(p);
    const auto c=stepMembrane(p,s,1,2,0,-65,0.25);
    near(c.channel,-24,1e-12,"strained patch callback");
    near(c.mean_ionic,-11,1e-12,"user response at midpoint");
    near(other.channel.front(),0,0,"patch state isolation");
    near(membraneCurrents(p,s,3,0.25).ionic,c.ionic,1e-12,"readout");
    p.custom.advance=[](ChannelContext,double,std::span<double> state){state[0]=NAN;};
    rejects([&]{stepMembrane(p,s,3,1,0,-55);},"invalid callback accepted");
    near(s.voltage,-65,0,"failed callback changed voltage");
    near(s.channel.front(),0.5,0,"failed callback changed gates");
}

void errors() {
    auto in=patch("passive");
    for (const auto& [key,v]:std::map<std::string,double>{{"cm",0},{"g_leak",-1},{"cm_gradient",-1},
            {"dt",0},{"duration",1e9},{"command",0},{"v0",std::numeric_limits<double>::infinity()}}) {
        in.parameters={{key,v}};
        rejects([&]{membrane(in);},"invalid passive parameter accepted");
    }
    in=patch("markov");
    for (const auto& [key,v]:std::map<std::string,double>{{"open0",2},{"alpha",-1},{"density_gradient",-2}}) {
        in.parameters={{key,v}};
        rejects([&]{membrane(in);},"invalid Markov parameter accepted");
    }
    MembraneParameters p;
    p.kind=MembraneKind::markov;
    p.transitions={{1,2,1}};
    rejects([&]{initialMembrane(p);},"unknown state accepted");
    in=patch("hodgkin_huxley");
    int checks=0;
    struct Stop {};
    in.check=[&]{if (++checks==5) throw Stop{};};
    try {membrane(in);}
    catch (const Stop&) {return;}
    throw std::runtime_error("cancellation ignored");
}
} // namespace
int main() try {
    passive();clamp();spike();markov();callbacks();errors();
    std::cout<<"Membrane tests passed\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
