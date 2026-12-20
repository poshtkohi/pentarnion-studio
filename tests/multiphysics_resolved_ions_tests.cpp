#include "penta/resolved_ions.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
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

// Six straight tetrahedra per voxel. A small shear can deliberately produce
// obtuse tetrahedra with nonmonotone uncorrected edge weights.
Input box(int m=2,double shear=0) {
    Input x;
    x.mode="resolved";
    const int nx=4*m;
    const auto stride=std::array<std::size_t,3>{1,std::size_t(nx+1),std::size_t((nx+1)*(m+1))};
    const double h=15./m;
    for (int k=0;k<=m;++k) for (int j=0;j<=m;++j) for (int i=0;i<=nx;++i) {
        const auto base=x.mesh.points.size();
        x.mesh.points.push_back({i*h,(j+i*shear)*h,k*h});
        if (i==nx || j==m || k==m) continue;
        auto order=stride;
        do {
            const auto a=base+order[0],b=a+order[1];
            x.mesh.cells.push_back({base,a,b,b+order[2]});
        } while (std::next_permutation(order.begin(),order.end()));
    }
    x.mesh.dimension=3;
    return x;
}
void staticCases() {
    auto x=box();
    x.parameters={{"voltage",0}};
    auto out=resolved(x);
    near(out.metrics.at("mass_error"),0,1e-13,"zero bias mass");
    near(out.metrics.at("equilibrium_error"),0,1e-13,"zero bias equilibrium");
    for (const auto& frame:out.fields[0].values)
        for (double c:frame) near(c,1,1e-13,"zero drift");
    // Uniform mobile profiles at t=0. The fixed background charge alone
    // drives a quadratic potential between grounded planar electrodes.
    x.parameters["fixed_charge"]=10000;
    out=resolved(x);
    for (std::size_t j=0;j<x.mesh.points.size();++j) {
        const double pos=x.mesh.points[j][0]*1e-9;
        const double phi=10000*pos*(60e-9-pos)/(2*6.95e-10);
        near(out.fields[2].values.front()[j],phi,1e-13,"quadratic fixed-charge solution");
        near(out.fields[3].values.front()[j],10000,1e-9,"fixed charge SI units");
    }
    expect(out.metrics.at("mass_error")<1e-12,"fixed charge changed mobile inventories");
}
void polarisation() {
    auto x=box(3);
    auto out=resolved(x);
    expect(out.fields.size()==4 && out.fields[0].times.size()==11,"result shape");
    near(out.fields[0].times.back(),1e-7,1e-20,"sample times in seconds");
    near(out.metrics.at("initial_mass"),1.35e-23,1e-36,"one species inventory");
    near(out.metrics.at("debye"),9.61946e-9,1e-14,"Debye length");
    expect(out.metrics.at("substeps")>40,"stability subcycling not exercised");
    const auto& voltage=out.fields[2].values;
    for (std::size_t j=0;j<x.mesh.points.size();++j)
        near(voltage.front()[j],0.025*x.mesh.points[j][0]/60,1e-12,"harmonic initial bias");
    expect(voltage.back()[1]>voltage.front()[1]+1e-4,"space charge did not feed back into potential");
    x.parameters={{"duration",5e-6}};
    out=resolved(x);
    const auto& metrics=out.metrics;
    expect(metrics.at("mass_error")<1e-12 && metrics.at("poisson_error")<1e-12,"biased residuals");
    expect(metrics.at("minimum_concentration")>0 && metrics.at("equilibrium_error")<1e-7,
           "biased relaxation or positivity");
    const auto& e=out.traces.at("free_energy");
    for (std::size_t j=1;j<e.size();++j) expect(e[j]<=e[j-1]+1e-33,"energy increase");
    const auto& pos=out.fields[0].values.back();
    const auto& neg=out.fields[1].values.back();
    const auto& phi=out.fields[2].values.back();
    const double vt=8.31446261815324*298.15/96485.33212;
    for (std::size_t j=0;j<phi.size();++j) {
        near(pos[j]/pos[0],std::exp(-phi[j]/vt),1e-7,"cation Boltzmann relation");
        near(neg[j]/neg[0],std::exp(phi[j]/vt),1e-7,"anion Boltzmann relation");
    }
    std::cout<<"Biased 3D PNP, equilibrium error "<<metrics.at("equilibrium_error")
             <<", mass error "<<metrics.at("mass_error")<<'\n';
}

void refinementAndMesh() {
    auto x=box(1);
    auto concentration=[&](int steps) {
        x.parameters["steps"]=steps;
        const auto out=resolved(x);
        expect(out.metrics.at("substeps")==steps,"unexpected subcycling in convergence study");
        return out.fields.front().values.back().front();
    };
    const double a=concentration(10),b=concentration(20),c=concentration(40);
    const double ratio=(a-b)/(b-c);
    expect(ratio>1.9 && ratio<2.1,"temporal refinement order");
    std::cout<<"Time refinement ratio "<<ratio<<'\n';
    x=box(2,0.3);
    x.parameters={{"counter_diffusion",1.8e-9},{"voltage",-0.03}};
    const auto skew=resolved(x);
    expect(skew.metrics.at("corrected_edges")>0 && skew.metrics.at("minimum_concentration")>0 &&
           skew.metrics.at("mass_error")<1e-12,"nonmonotone mesh edge handling");
    const auto& cation=skew.fields[0].values.back();
    expect(cation.front()<1 && cation.back()>1,"reversed bias");
}

void errors() {
    auto x=box();
    for (const auto& [key,value]:std::map<std::string,double>{{"bulk",0},{"length_scale",-1},
            {"temperature",0},{"permittivity",-1},{"diffusion",0},{"duration",0},{"steps",3.5},
            {"steps_count",2},{"frames",10}}) {
        x.parameters={{key,value}};
        rejects([&]{resolved(x);},"invalid parameter accepted");
    }
    x=box(1);
    x.mesh.cells[0][1]=x.mesh.cells[0][0];
    rejects([&]{resolved(x);},"degenerate element accepted");
    x=box(1);
    x.mesh.points.back()[0]+=1;
    rejects([&]{resolved(x);},"point electrode accepted");
    x=box();
    int polls=0;
    struct Stop {};
    x.check=[&]{if (++polls==12) throw Stop{};};
    try {resolved(x);}
    catch (const Stop&) {return;}
    throw std::runtime_error("cancellation ignored");
}
} // namespace

int main() try {
    staticCases();polarisation();refinementAndMesh();errors();
    std::cout<<"Resolved ion tests passed\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
