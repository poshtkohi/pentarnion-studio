// A headless application supplying its own two-state membrane kinetics.
// Compile against penta::mp_cellular alone. No Studio object, Qt or CAD SDK.
#include "penta/cell_host.hpp"
#include <iostream>

using namespace penta::mp::cell;

int main() {
    Input study;
    study.mode="swelling";
    study.mesh.dimension=3;
    study.mesh.points={{0,0,0},{12,0,0},{0,12,0},{0,0,12}};
    study.mesh.cells={{0,1,2,3}};
    study.parameters={{"duration",0.05},{"steps",100},{"frames",11}};
    auto response=simulate(study,[](const penta::mp::scene::Point& position) {
        ChannelKinetics channel;
        channel.initial={0.1};
        // Exact advance at frozen voltage and strain. Each face has a
        // separate open fraction and its own closing rate, in inverse ms.
        channel.advance=[close=position[0]>0?0.15:0.25](ChannelContext c,double dt,std::span<double> x) {
            const double open=0.3/(1+std::exp(-(c.voltage+45)/10-8*c.strain));
            const double steady=open/(open+close);
            x[0]=steady+(x[0]-steady)*std::exp(-(open+close)*dt);
        };
        channel.evaluate=[](ChannelContext,std::span<const double> x) {
            ChannelResponse r;
            r.open_probability=x[0];
            return r;
        };
        return channel;
    });
    const auto& m=response.metrics;
    std::cout << "Volume ratio " << m.at("volume_ratio")
              << ", mean open fraction " << m.at("gate_mean")
              << ", solute drift " << m.at("mass_error") << '\n';
    return m.at("mass_error")<1e-10 && m.at("volume_ratio")>1 &&
           m.at("gate_min")>0 && m.at("gate_max")<1 && m.at("gate_min")<m.at("gate_max")?0:1;
}
