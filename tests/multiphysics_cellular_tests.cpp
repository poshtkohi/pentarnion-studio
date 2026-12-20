#include "penta/cell_host.hpp"
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace penta::mp::cell;
namespace {
void expect(bool success) {
    if(!success) throw std::runtime_error("Unexpected host result.");
}
template<class F> void rejects(F f) {
    try {f();} catch(const std::exception&) {return;}
    throw std::runtime_error("Invalid study was accepted.");
}
void test() {
    Input in;
    in.mesh.points={{0,0,0},{1,0,0},{0,1,0}};
    in.mesh.cells={{0,1,2,0}};
    in.mode="nernst";
    expect(std::abs(simulate(in).metrics.at("equilibrium")-0.05915935)<1e-8);
    in.mode="passive";
    expect(std::abs(simulate(in).metrics.at("final_voltage")-(-65+10*(1-std::exp(-1))))<1e-9);
    in.mesh.cells.front()[1]=3;
    rejects([&]{simulate(in);});
    in.mesh.cells.front()[1]=1;
    in.mode="unknown";
    rejects([&]{simulate(in);});
    in.mode="branched";
    rejects([&]{simulate(in);});
    in.mesh.dimension=3;
    in.mesh.points.push_back({0,0,1});
    in.mesh.cells.front()[3]=3;
    in.parameters={{"length_scale",1e-5},{"steps",20},{"frames",11},{"duration",0.01}};
    int sites=0,steps=0;
    bool strain=false;
    PatchKinetics kinetic=[&](const penta::mp::scene::Point& p) {
        ++sites;
        expect(p[0]<=1e-5 && p[0]>=0);
        ChannelKinetics out;
        out.initial={0.};
        out.advance=[&](ChannelContext ctx,double dt,std::span<double> state){
            ++steps;
            expect(std::abs(ctx.time-state[0])<1e-10 && std::abs(dt-0.5)<1e-10);
            if(ctx.strain>0) strain=true;
            state[0]+=dt;
        };
        out.evaluate=[](ChannelContext ctx,std::span<const double> state){
            expect(std::abs(ctx.time-state[0])<1e-10);
            if(!ctx.time) expect(std::abs(ctx.voltage+65)<1e-8);
            return ChannelResponse{0,0,0,state[0]/20};
        };
        return out;
    };
    auto fixed=simulate(in,kinetic);
    expect(sites==4 && steps==80 && !strain && fixed.fields.size()==3);
    expect(std::abs(fixed.metrics.at("gate_mean")-0.5)<1e-12);
    in.mode="swelling";
    const auto moving=simulate(in,kinetic);
    expect(sites==8 && steps==160 && strain && moving.fields.back().displacement);
    expect(moving.fields.back().vectors.size()==11 && moving.metrics.at("mass_error")<1e-10);
    in.mode="calcium";
    rejects([&]{simulate(in,kinetic);});
    in.check=[] {throw std::logic_error("cancel");};
    try {simulate(in);expect(false);} catch(const std::logic_error& e) {expect(std::string(e.what())=="cancel");}
    in.check={};
    in.mode="branched";
    rejects([&]{simulate(in,[](auto){return ChannelKinetics{};});});
    rejects([&]{simulate(in,[](auto){
        ChannelKinetics ch;
        ch.advance=[](auto,auto,auto){};
        ch.evaluate=[](auto,auto){return ChannelResponse{0,0,0,1.1};};
        return ch;
    });});
    in.mesh.points.front()[0]=std::numeric_limits<double>::infinity();
    rejects([&]{simulate(in);});
}
}
int main() {
    try {test();std::cout<<"Native cellular host and callback tests passed\n";}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
