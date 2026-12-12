#include "runtime/pde_krylov.hpp"

#include <array>
#include <cmath>
#include <iostream>
#include <vector>

namespace {
using namespace penta::reduction;

void verify(bool answer,const char* message) {
    if(!answer) throw std::runtime_error(message);
}

bool near(double a,double b,double tolerance=1e-12) {
    return std::abs(a-b)<=tolerance*std::max(1.,std::abs(b));
}

void mixedCellFlux() {
    const std::array<double,3> faces{0,.25,1};
    const std::array<double,2> ramp{1,1}, reaction{0,1};
    const std::array<double,1> source{1};
    const auto full=discretizeDiffusion(faces,ramp,ramp,reaction,source,
        {BoundaryKind::Neumann,0},{BoundaryKind::Robin,2});
    verify(near(full.mass[0],.28125)&&near(full.mass[1],1.21875),"Storage lumping is wrong.");
    verify(near(full.coordinates[0],.125)&&near(full.coordinates[1],.625),"Cell centers are wrong.");
    verify(near(full.conductance[0],2.5)&&near(full.grounding[0],.03125)&&
           near(full.grounding[1],.46875+16./11),"The nonuniform mixed-boundary flux is wrong.");
    const std::array<double,2> input{1,2};
    DiffusionKrylovRequest settings{full.mass,full.grounding,full.conductance,input,1,1,3,1e-10,false,{}};
    const auto reduced=reduceDiffusion(settings);
    verify(reduced.rank==1&&reduced.shiftResidual<1e-14&&reduced.projectionError<1e-14,
           "The reduced one-port basis did not verify.");
    const double a=full.grounding[0]+full.conductance[0]+3*full.mass[0];
    const double d=full.grounding[1]+full.conductance[0]+3*full.mass[1];
    const double g=full.conductance[0];
    const double transfer=(d+4*g+4*a)/(a*d-g*g);
    const double lower=reduced.input[0]*reduced.input[0]/(reduced.stiffness[0]+3*reduced.mass[0]);
    verify(near(lower,transfer),"The reduced model did not interpolate the full transfer at the Krylov shift.");
    const auto stiffness=full.grounding[0]*std::pow(reduced.lift[0],2)+
        full.grounding[1]*std::pow(reduced.lift[1],2)+g*std::pow(reduced.lift[1]-reduced.lift[0],2);
    verify(near(reduced.stiffness[0],stiffness)&&near(reduced.C[0],reduced.input[0])&&reduced.A[0]<0,
           "Reduced energy, collocation or dissipation is wrong.");
    verify(near(reduced.project[0]*reduced.lift[0]+reduced.project[1]*reduced.lift[1],1),
           "The reduced projection is not a left inverse.");
    auto rejected=[&](ErrorKind kind) {
        try { (void)reduceDiffusion(settings); }
        catch(const Error& error) { return error.kind==kind; }
        return false;
    };
    settings.preserveMean=true;
    verify(rejected(ErrorKind::Input),"Leaky domain accepted a false conservation claim.");
    settings.preserveMean=false;
    settings.control.maximumWork=1;
    verify(rejected(ErrorKind::Resource),"The reduction ignored its native work limit.");
    settings.control.cancelled=[] {return true;};
    verify(rejected(ErrorKind::Cancelled),"The reduction ignored cancellation.");
}

void conservativeLargeGrid() {
    constexpr std::size_t n=8192;
    std::vector<double> faces(n+1), input(2*n);
    for (std::size_t i=0;i<=n;++i) faces[i]=static_cast<double>(i)/n;
    const std::array<double,1> one{1}, zero{0};
    const auto full=discretizeDiffusion(faces,one,one,zero,zero,{},{});
    for (std::size_t i=0;i<n;++i) {
        input[2*i]=full.mass[i];
        input[2*i+1]=full.mass[i]*(full.coordinates[i]-.5);
    }
    const DiffusionKrylovRequest settings{full.mass,full.grounding,full.conductance,input,2,5,1,1e-10,true,{}};
    const auto reduced=reduceDiffusion(settings);
    verify(reduced.rank==5&&reduced.meanPreserved&&reduced.lift.size()==5*n&&
           reduced.projectionError<1e-12&&reduced.shiftResidual<1e-12&&reduced.work<40'000'000,
           "The large sparse reduction lost a direction, exceeded the work limit, or violated its invariants.");
    for (std::size_t z=0;z<5;++z)
        verify(reduced.stiffness[z]==0&&reduced.stiffness[5*z]==0,
               "A pure Neumann constant mode gained stiffness.");
    verify(near(reduced.storageOutput[0],1)&&near(reduced.C[0],reduced.input[0]),
           "The reduced storage or port dual is wrong.");
    const std::array<double,3> backward{0,1,.5};
    const std::array<double,1> negative{-1};
    const auto reject=[&](std::span<const double> grid,std::span<const double> potential) {
        try { (void)discretizeDiffusion(grid,one,one,potential,zero,{},{}); }
        catch(const Error& error) { return error.kind==ErrorKind::Input; }
        return false;
    };
    verify(reject(backward,zero)&&reject(faces,negative),"An invalid grid or negative reaction was accepted.");
}
}

int main() {
    try { mixedCellFlux(); conservativeLargeGrid(); return 0; }
    catch(const std::exception& error) { std::cerr<<error.what()<<'\n'; return 1; }
}
