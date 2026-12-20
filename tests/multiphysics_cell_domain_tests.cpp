#include "penta/cell_domain.hpp"
#include <algorithm>
#include <iostream>

using namespace penta::mp::cell;
using penta::mp::scene::Mesh;

namespace {
void check(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}
void near(double actual,double expected,double tol,const char* message) {
    check(std::abs(actual-expected)<tol,message);
}
template<class F> void invalid(F run) {
    try {run();}
    catch(const std::invalid_argument&){return;}
    throw std::runtime_error("Invalid input accepted.");
}
Mesh pairMesh() {
    Mesh m;
    m.dimension=3;
    m.points={{0,0,0},{0,1,0},{0,0,1},{1,0,0},{-1,0,0}};
    m.cells={{0,1,2,3},{0,2,1,4}};
    return m;
}
// A tetrahedral shell, divided into matched triangular frusta. Each
// frustum has three tetrahedra with the same diagonal on shared quads.
Mesh nestedMesh() {
    Mesh m;
    m.dimension=3;
    m.points={{1,1,1},{1,-1,-1},{-1,1,-1},{-1,-1,1},
              {2,2,2},{2,-2,-2},{-2,2,-2},{-2,-2,2}};
    m.cells.push_back({0,1,2,3});
    for(std::size_t omit=0;omit<4;++omit) {
        const std::size_t a=omit==0?1:0,b=omit<=1?2:1,c=omit==3?2:3;
        m.cells.push_back({a,b,c,c+4});
        m.cells.push_back({a,b,b+4,c+4});
        m.cells.push_back({a,a+4,b+4,c+4});
    }
    m.regions.assign(m.cells.size(),7);
    m.regions.front()=32;
    return m;
}

void diffusionTest() {
    Input in;
    in.mode="calcium";
    in.mesh=pairMesh();
    in.parameters={{"duration",1e-4}};
    const auto out=domain(in);
    // Equal volumes V=1e-18/6 m^3 and face conductance D*A/d=2e-16 m^3/s.
    near(out.metrics.at("initial_range"),.4,1e-13,"Linear initial profile");
    near(out.metrics.at("final_range"),.4*std::exp(-.24),1e-13,"Two-volume decay");
    near(out.metrics.at("initial_mass"),1e-18/3,1e-32,"Initial amount");
    near(out.metrics.at("cytoplasm_mean"),1,1e-13,"Diffusive mass conservation");
    const auto& field=out.fields.at(0);
    check(field.values.size()==11 && field.values.back().size()==5,"Nodal frame count");
    near(field.times.back(),1e-4,1e-17,"Last frame time");
    near(field.values.back()[3]-field.values.back()[4],out.metrics.at("final_range"),
         1e-13,"Cell to node projection");
    // Rescale from micrometres to SI without changing the physical mesh.
    for(auto& p:in.mesh.points) for(double& x:p)x*=1e-6;
    in.parameters["length_scale"]=1;
    near(domain(in).metrics.at("final_range"),out.metrics.at("final_range"),1e-13,"Length units");
}

void nucleusTest() {
    Input in;
    in.mode="nucleus";
    in.mesh=nestedMesh();
    const auto out=domain(in);
    const auto& m=out.metrics;
    near(m.at("envelope_area"),8*std::sqrt(3.)*1e-12,1e-24,"Embedded surface");
    near(7*m.at("cytoplasm_mean")+m.at("nucleus_mean"),7.1,1e-12,"Nuclear balance");
    check(m.at("nucleus_mean")>.1 && m.at("nucleus_mean")<m.at("cytoplasm_mean"),
          "Permeable nuclear envelope");
    in.parameters["permeability"]=0;
    near(domain(in).metrics.at("nucleus_mean"),.1,1e-14,"Impermeable envelope");
    in.parameters["nuclear_initial"]=0;
    near(domain(in).metrics.at("nucleus_mean"),0,1e-14,"Empty nucleus");
}

void bathTest() {
    Input in;
    in.mode="coupled";
    in.mesh=nestedMesh();
    const auto out=domain(in);
    const auto& m=out.metrics;
    check(m.at("voltage_mean")>-.065 && m.at("cytoplasm_mean")>10 && m.at("bath_mean")<20,
          "Electrically driven salt transfer");
    near(m.at("cytoplasm_mean")+7*m.at("bath_mean"),150,1e-11,"Conservative coupled transfer");
    check(m.at("charge_error")<1e-21 && m.at("mass_error")<1e-12,"Coupled conservation");
    check(m.at("gate_min")<m.at("gate_max"),"Heterogeneous channels");
    const auto& phi=out.fields.at(1).values.back();
    check(std::abs(*std::max_element(phi.begin()+4,phi.end())-
                   *std::min_element(phi.begin()+4,phi.end()))>1e-13,"Spatial bath potential");
    constexpr double thermal=8.31446261815324*300/96485.33212;
    in.parameters={{"gradient",0},{"voltage_initial",thermal*std::log(2.)}};
    const auto eq=domain(in);
    near(eq.metrics.at("voltage_mean"),thermal*std::log(2.),1e-11,"Nernst equilibrium");
    near(eq.metrics.at("cytoplasm_mean"),10,1e-11,"No equilibrium salt transfer");
    check(eq.traces.at("bath").size()==11,"Bath trace");
}

void kineticsTest() {
    Input in;
    in.mode="branched";
    in.mesh=pairMesh();
    in.parameters={{"gradient",0},{"conductance",0},{"applied",.003}};
    int patches=0;
    const auto out=domainWithKinetics(in,[&](auto point){
        ++patches;
        check(point[0]!=0 && std::abs(point[0])<1e-6,"Patch coordinates");
        ChannelKinetics k;
        k.initial={0.,point[0]>0?.2:.1};
        k.advance=[](ChannelContext c,double dt,std::span<double> state) {
            near(state[0],c.time,1e-10,"Local kinetic clock (ms)");
            near(c.voltage,-65+.3*c.time,1e-6,"Kinetic voltage (mV)");
            state[0]+=dt;
        };
        k.evaluate=[](ChannelContext c,std::span<const double> state) {
            near(state[0],c.time,1e-10,"Current kinetic state");
            return ChannelResponse{0,0,0,state[1]+state[0]/100};
        };
        return k;
    });
    check(patches==6,"One callback per external triangular face");
    near(out.metrics.at("gate_min"),.6,1e-12,"Left population");
    near(out.metrics.at("gate_max"),.7,1e-12,"Right population");
    near(out.metrics.at("voltage_mean"),-.05,1e-10,"Uniform capacitive ramp");
    near(out.metrics.at("bath_mean"),20,1e-12,"Closed channels");
    invalid([&]{domainWithKinetics(in,[](auto){return ChannelKinetics{};});});
}

void referenceTest() {
    Input in;
    in.mode="coupled";
    in.mesh=nestedMesh();
    // Both tetrahedra in the detached bath island have a neighbour, so
    // checking the matrix diagonal alone cannot detect this extra gauge.
    const auto island=pairMesh();
    const auto base=in.mesh.points.size();
    for(auto point:island.points) {
        point[0]+=10;
        in.mesh.points.push_back(point);
    }
    for(auto tetra:island.cells) {
        for(auto& index:tetra) index+=base;
        in.mesh.cells.push_back(tetra);
        in.mesh.regions.push_back(7);
    }
    invalid([&]{domain(in);});

    // A shared, well-mixed bath supplies an electrical path between
    // disconnected pieces of cytoplasm in the branched study.
    in.mode="branched";
    in.mesh.regions.clear();
    in.parameters={{"conductance",0},{"gradient",0}};
    near(domain(in).metrics.at("voltage_mean"),-.065,1e-10,"Shared bath voltage reference");
}

void guardTest() {
    Input in;
    in.mode="coupled";
    in.mesh=pairMesh();
    invalid([&]{domain(in);});
    in.mesh=nestedMesh();
    in.mesh.regions.back()=32;
    invalid([&]{domain(in);});
    in.mode="calcium";
    in.mesh=pairMesh();
    in.parameters["unknown"]=1;
    invalid([&]{domain(in);});
    in.parameters={{"frames",8}};
    invalid([&]{domain(in);});
    in.parameters.clear();
    in.mesh.cells.push_back(in.mesh.cells.back());
    invalid([&]{domain(in);});
    in.mesh=pairMesh();
    int checks=0;
    struct Abort {};
    in.check=[&]{if(++checks==5) throw Abort{};};
    try {domain(in);}
    catch(const Abort&){return;}
    throw std::runtime_error("Cancellation was ignored.");
}
} // namespace

int main() {
    try {
        diffusionTest();
        nucleusTest();
        bathTest();
        kineticsTest();
        referenceTest();
        guardTest();
        std::cout<<"Cell domain tests passed.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
