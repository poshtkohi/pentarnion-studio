#include "runtime/galerkin_reduction.hpp"

#include <array>
#include <cmath>
#include <iostream>

namespace {
using namespace penta::reduction;

void require(bool condition,const char* diagnostic) {
    if(!condition)throw std::runtime_error(diagnostic);
}
constexpr std::array<double,9> A{-2,2./3,.5,0,-5,0,0,0,0},weight{2,1,0,1,3,0,0,0,1};
constexpr std::array<double,3> B{2,0,0},C{1,0,2},V{1,0,0},G{0,0,1},anchor{2,0,1},
    forcing{1.5,0,0},scales{2,3,1};
constexpr std::array<double,1> target{1};

GalerkinRequest setup() {
    GalerkinRequest q;
    q.states=3;
    q.inputs=q.outputs=q.rank=q.constraints=1;
    q.A=A;q.B=B;q.C=C;q.basis=V;q.metric=weight;
    q.constraintMatrix=G;q.constraintValues=target;q.anchor=anchor;q.forcing=forcing;q.stateScales=scales;
    return q;
}

void compatible() {
    auto q=setup();
    std::size_t charged=0;
    q.charge=[&](std::size_t work){charged+=work;};
    const auto r=galerkin(q);
    const auto close=[](double actual,double expected) {return std::abs(actual-expected)<2e-14;};
    require(r.closedSubspace&&r.constraintError<1e-14&&r.projectionError<1e-14&&r.energyError<1e-14&&
        r.work==charged&&charged>0,"The valid constrained subspace did not pass independent diagnostics.");
    require(close(r.A[0],-2)&&close(r.B[0],1)&&close(r.C[0],2)&&close(r.metric[0],2)&&
        close(r.forcing[0],-1)&&close(r.outputOffset[0],4)&&close(r.project[0],.5)&&
        close(r.project[1],1./6)&&close(r.lift[0],2),
        "The weighted physical projection, affine terms or scaling are incorrect.");
    // The exact full response to a perturbation input at real shift s is 2/(s+2).
    for(const auto s:{.25,1.,4.})
        require(close(r.C[0]*r.B[0]/(s-r.A[0]),2/(s+2)),
            "The reduced resolvent fails an independently computed full response.");
    for(const auto z:{-2.,.25,3.})
        require(close(r.anchor[2]+r.lift[2]*z,1),
            "The affine lift does not preserve its boundary condition.");
    const std::array<double,9> fullGenerator{-2,2./3,.5,1,-5,0,0,0,0};
    q.A=fullGenerator;
    const auto leakage=galerkin(q);
    require(!leakage.closedSubspace&&leakage.generatorResidual>.1&&leakage.constraintError<1e-14,
        "Approximation error was hidden by the separate boundary check.");
}

void guards() {
    auto q=setup();
    const auto rejects=[&](ErrorKind kind){
        try{(void)galerkin(q);}
        catch(const Error& error){return error.kind==kind;}
        return false;
    };
    const std::array<double,9> invalidGenerator{-2,0,0,0,-5,0,0,.1,0};
    q.A=invalidGenerator;
    require(rejects(ErrorKind::Input),"An original generator violating the full constraint manifold was accepted.");
    q=setup();
    const std::array<double,3> invalidBasis{1,0,.1},invalidAnchor{2,0,.9};
    q.basis=invalidBasis;
    require(rejects(ErrorKind::Input),"A trial basis outside the constraint tangent was accepted.");
    q=setup();
    q.anchor=invalidAnchor;
    require(rejects(ErrorKind::Input),"An incompatible affine boundary anchor was accepted.");
    q=setup();
    const std::array<double,9> indefinite{2,1,0,1,3,0,0,0,-1};
    q.metric=indefinite;
    require(rejects(ErrorKind::Input),"An indefinite metric was accepted.");
    q=setup();
    q.maximumWork=1;
    require(rejects(ErrorKind::Resource),"The Galerkin work cap was ignored.");
    q.cancelled=[] {return true;};
    require(rejects(ErrorKind::Cancelled),"Galerkin cancellation was ignored.");
}
}

int main() {
    try{compatible();guards();}
    catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
