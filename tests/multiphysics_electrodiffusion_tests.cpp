#include "penta/electrodiffusion.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <numbers>
#include <stdexcept>

using namespace penta::mp::cell;
namespace {
constexpr double F=96485.33212, vt=8.31446261815324*298.15/F;
using Line=std::vector<double>;
using Parameters=std::map<std::string,double>;

void expect(bool ok,const char* message) {
    if (!ok) throw std::runtime_error(message);
}
void close(double actual,double expected,double atol,const char* message) {
    if (!(std::abs(actual-expected)<=atol)) {
        std::cerr<<message<<" expected "<<expected<<" got "<<actual<<'\n';
        throw std::runtime_error(message);
    }
}
template<class Callback>
void rejects(Callback f) {
    try { f(); }
    catch (const std::invalid_argument&) { return; }
    throw std::runtime_error("Accepted invalid ion study");
}
Input channel(std::string mode,Parameters parameters={}) {
    Input in;
    in.mode=std::move(mode);
    in.parameters=std::move(parameters);
    in.mesh.points={{-1,0,0},{1,0,0},{1,3,0},{-1,3,0},{0,1.5,0}};
    in.mesh.cells={{0,1,4},{1,2,4},{2,3,4},{3,0,4}};
    return in;
}
Output run(const std::string& mode,Parameters p={}) {
    auto in=channel(mode,p);
    auto out=ions(in);
    expect(!out.fields.empty(),"No ion fields");
    for (auto& f:out.fields) {
        expect(!f.unit.empty() && f.times==out.fields.front().times,"Inconsistent field metadata");
        expect(!f.times.empty() && f.values.size()==f.times.size(),"Missing time samples");
        for (auto& row:f.values) expect(row.size()==in.mesh.points.size(),"Nodal interpolation");
        expect(out.traces.at(f.name+"_profile").size()==out.traces.at("distance").size(),"Profile traces");
    }
    expect(out.metrics.at("balance")<1e-8,"Conservation error");
    return out;
}
const Line& field(const Output& out,const std::string& name) {
    for (const auto& f:out.fields) if (f.name==name) return f.values.back();
    throw std::runtime_error("Missing profile");
}

void nernstAndMembrane() {
    auto n=run("nernst");
    close(n.metrics.at("equilibrium"),0.0591593496868,1e-12,"Decade potential");
    close(n.metrics.at("current"),0,1e-8,"Equilibrium current");
    close(n.metrics.at("mobility"),1e-9/vt,1e-19,"Einstein mobility");
    close(field(n,"positive")[4],std::sqrt(1000.),1e-10,"Boltzmann midpoint");
    close(field(n,"potential")[2],field(n,"potential")[1],1e-14,"x projection");
    n=run("nernst",{{"valence",-2}});
    close(n.metrics.at("voltage"),-vt*std::log(10.)/2,1e-14,"Divalent anion");
    close(field(n,"negative")[4],std::sqrt(1000.),1e-10,"Anion concentration");
    n=run("nernst",{{"voltage",0}});
    close(n.metrics.at("flux"),0.009,1e-14,"Fick flux");
    close(field(n,"positive")[4],55,1e-10,"Linear midpoint");
    n=run("nernst",{{"left",1},{"right",1},{"voltage",0.1}});
    close(n.metrics.at("flux"),-1e-4*0.1/vt,1e-14,"Pure electrical drift");

    auto a=run("diffusion");
    close(a.metrics.at("flux"),0.012,1e-14,"Ambipolar flux");
    close(a.metrics.at("voltage"),vt*std::log(10.)/3,1e-14,"Open circuit potential");
    auto b=run("diffusion",{{"permeability_plus",2e-4},{"permeability_minus",2e-5},{"intervals",101}});
    close(b.metrics.at("flux"),90./35000,1e-14,"Selective barrier resistance");
    close(b.metrics.at("current"),0,1e-8,"Open circuit");
    expect(field(b,"positive")==field(b,"negative"),"Electroneutrality");
    auto& x=b.traces.at("distance");
    auto& y=b.traces.at("potential_profile");
    close(x[51],x[52],0,"Two traces at the membrane");
    close(y[52]-y[51],0.03207953644537,1e-13,"Interface jump");
    auto reverse=run("diffusion",{{"left",10},{"right",100},{"permeability_plus",2e-4},
                                   {"permeability_minus",2e-5}});
    close(reverse.metrics.at("voltage"),-b.metrics.at("voltage"),1e-13,"Reversed reservoirs");
    auto neutral=run("diffusion",{{"d_plus",1e-9},{"permeability_plus",1e-5},{"permeability_minus",1e-5}});
    close(neutral.metrics.at("voltage"),0,1e-15,"Nonselective membrane");
}

void stationary() {
    auto layer=run("double_layer");
    close(layer.metrics.at("debye"),9.61945811e-9,1e-16,"Debye length");
    close(layer.metrics.at("current"),0,1e-6,"Equilibrium charge flux");
    expect(layer.metrics.at("wall_charge")<0,"Counterion screening");
    for (std::size_t i=0;i<161;++i) {
        double z=layer.traces.at("potential_profile")[i]/vt;
        close(layer.traces.at("positive_profile")[i],std::exp(-z),2e-10,"Cation equilibrium");
        close(layer.traces.at("negative_profile")[i],std::exp(z),2e-10,"Anion equilibrium");
    }
    // In the small-potential limit compare with the linear Debye solution.
    auto pointError=[](int n) {
        auto a=run("double_layer",{{"intervals",n},{"zeta",1e-6}});
        double k=4e-8/a.metrics.at("debye");
        return std::abs(field(a,"potential")[4]/1e-6-0.5/std::cosh(k));
    };
    double coarse=pointError(32),fine=pointError(64);
    expect(coarse>3.8*fine && coarse<4.2*fine,"Second-order spatial convergence");
    auto sharp=run("double_layer",{{"intervals",1024}});
    expect(sharp.metrics.at("residual")<1e-11,"Fine grid residual");
    auto current=run("double_layer",{{"zeta",0},{"bias",0.025}});
    close(current.metrics.at("current"),-F*3e-9*0.025/(8e-8*vt),1e-6,"Steady PNP conduction");
    auto driven=run("double_layer",{{"bias",0.025}});
    expect(driven.metrics.at("current")<-3000,"Driven layer");
}

void flowAndElectrode() {
    auto flow=run("electroosmosis");
    auto& v=flow.traces.at("velocity_profile");
    auto& phi=flow.traces.at("potential_profile");
    for (std::size_t i=0;i<v.size();++i)
        close(v[i],6.95e-10*1e3*(phi[i]+0.025)/0.001,1e-13,"Stokes-Poisson identity");
    expect(flow.metrics.at("current")>0 && flow.metrics.at("mean_velocity")>0,"Electroosmotic transport");
    close(field(flow,"velocity")[1],0,0,"y projection, lower wall");
    close(field(flow,"velocity")[3],0,0,"y projection, upper wall");
    auto backward=run("electroosmosis",{{"field",-1e3}});
    close(backward.metrics.at("mean_velocity"),-flow.metrics.at("mean_velocity"),1e-13,"Reverse electric field");
    auto pressure=run("electroosmosis",{{"zeta",0},{"field",0},{"pressure_gradient",-1e5}});
    close(pressure.metrics.at("peak_velocity"),1e5*4e-14/(8e-3),1e-14,"Poiseuille limit");

    auto e=run("electrode");
    const double ia=std::exp(0.025/vt);
    close(e.metrics.at("current"),ia*field(e,"reduced")[0]-field(e,"oxidized")[0]/ia,1e-12,
          "Butler-Volmer kinetics");
    close(run("electrode",{{"overpotential",0}}).metrics.at("current"),0,1e-12,"Exchange equilibrium");
    close(run("electrode",{{"overpotential",2}}).metrics.at("current"),1e-4*F,1e-10,"Anodic limit");
    close(run("electrode",{{"overpotential",-2}}).metrics.at("current"),-2e-4*F,1e-10,"Cathodic limit");
}

void transient() {
    auto out=run("pnp");
    auto& times=out.fields.front().times;
    expect(times.size()==41 && times.front()==0,"Transient frame count");
    close(times.back(),2e-6,1e-18,"Transient duration");
    expect(out.traces.at("wall_history").back()<out.traces.at("wall_history").front(),"Charging transient");
    for (auto key:{"positive_history","negative_history"})
        for (double c:out.traces.at(key)) close(c,1,1e-10,"Closed inventory");
    close(out.metrics.at("wall_charge"),-out.metrics.at("right_charge"),1e-10,"Global charge");
    auto divalent=run("pnp",{{"z_plus",2},{"z_minus",-1},{"steps",10}});
    close(divalent.traces.at("negative_history").back(),2,1e-11,"Divalent charge balance");

    Electrolyte el;
    constexpr int n=32;
    IonProfile s;
    for (int i=0;i<=n;++i) {
        s.positive.push_back(1); s.negative.push_back(1); s.potential.push_back(0.03*i/n);
    }
    // Verify both boundary half volumes and every internal face independently.
    constexpr double dt=1e-8;
    const auto pulse=solveIons(el,s,dt);
    const auto& p=pulse.profile;
    for (int i=0;i<=n;++i) {
        auto continuity=[&](double c,const Line& flux) {
            double accum=(c-1)*(el.length/n)*(i==0 || i==n?0.5:1)/dt;
            close(accum,(i?flux[i-1]:0)-(i==n?0:flux[i]),1e-10,"Local continuity");
        };
        continuity(p.positive[i],pulse.fluxPlus);
        continuity(p.negative[i],pulse.fluxMinus);
        if (i && i<n)
            close(el.permittivity*(2*p.potential[i]-p.potential[i-1]-p.potential[i+1])
                  /std::pow(el.length/n,2),F*(p.positive[i]-p.negative[i]),1e-7,"Discrete Poisson");
    }
    el.zPlus=2;
    Line fixed(n+1,-F);
    auto compensated=solveIons(el,s,0,fixed);
    close(compensated.profile.potential[n/2],0.015,1e-12,"Fixed background charge");
    close(compensated.fluxPlus[0],-2*el.dPlus*0.03/(vt*el.length),1e-11,"Multivalent drift");

    // Equal diffusivities, zero voltage and equal salt profiles reduce PNP
    // to a discrete cosine eigenmode of the Neumann heat operator.
    el.zPlus=1; el.dPlus=el.dMinus;
    for (int i=0;i<=n;++i) {
        s.positive[i]=s.negative[i]=1+0.1*std::cos(i*std::numbers::pi/n);
        s.potential[i]=0;
    }
    double lambda=el.dPlus*std::pow(2*n*std::sin(std::numbers::pi/(2*n))/el.length,2);
    auto mode=solveIons(el,s,dt);
    close(mode.profile.positive.front(),1+0.1/(1+dt*lambda),1e-12,"Backward Euler eigenmode");
    close(mode.profile.potential[n/2],0,1e-14,"Neutral perturbation");
}

void invalid() {
    rejects([]{run("missing");});
    rejects([]{run("nernst",{{"valence",0}});});
    rejects([]{run("diffusion",{{"permeability_plus",1}});});
    rejects([]{run("double_layer",{{"length",-1}});});
    rejects([]{run("double_layer",{{"intervals",0.5}});});
    rejects([]{run("pnp",{{"z_minus",1}});});
    rejects([]{run("pnp",{{"d_plus",0}});});
    rejects([]{run("pnp",{{"steps",3000}});});
    rejects([]{run("pnp",{{"bias",0}});});
    rejects([]{run("electroosmosis",{{"viscosity",0}});});
    rejects([]{run("electrode",{{"alpha",1}});});
    rejects([]{run("pnp",{{"voltage",std::numeric_limits<double>::infinity()}});});
    rejects([]{solveIons({},{{1,2},{1},{1}},0);});
    rejects([]{solveIons({},{{1,1,1},{1,1,1},{0,0,0}},-1);});
    auto in=channel("pnp");
    int polls=0;
    struct Stop {};
    in.check=[&]{if (++polls==12) throw Stop{};};
    try { ions(in); } catch (const Stop&) { return; }
    throw std::runtime_error("Cancellation ignored");
}
} // namespace

int main() {
    try {
        nernstAndMembrane();
        stationary();
        flowAndElectrode();
        transient();
        invalid();
        std::cout<<"Conservative ionic transport checks passed.\n";
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
