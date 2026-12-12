#include "fem/fem_solver.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

int cubeExact(void*,double x,double y,double z,double* value,char*,uint64_t) {
    *value=x*(1-x)*y*(1-y)*z*(1-z);
    return 0;
}

int cubeLoad(void*,double x,double y,double z,double* value,char*,uint64_t) {
    const auto a=x*(1-x),b=y*(1-y),c=z*(1-z);
    *value=2*(a*b+a*c+b*c);
    return 0;
}

int affine(void*,double x,double y,double z,double* value,char*,uint64_t) {
    *value=2+x-2*y+z;
    return 0;
}

penta_fem_volume_request_v1 request(unsigned count,unsigned order) {
    penta_fem_volume_request_v1 q{};
    q.order=order;
    for(std::size_t d=0;d<3;++d) {
        q.subdivisions[d]=count;
        q.upper[d]=1;
    }
    q.diffusion=1;
    q.dirichlet_face_mask=63;
    q.relative_tolerance=1e-9;
    q.absolute_tolerance=1e-13;
    q.max_iterations=1000;
    q.max_work=10'000'000;
    q.max_bytes=32*1024*1024;
    q.max_seconds=15;
    q.forcing=cubeLoad;
    q.exact=cubeExact;
    return q;
}

void volumeConvergence(const penta::fem::Module& backend) {
    const auto coarse=backend.solveVolume(request(2,1));
    const auto fine=backend.solveVolume(request(4,1));
    const auto higher=backend.solveVolume(request(2,2));
    check(coarse.report.converged&&fine.report.converged&&higher.report.converged,"A 3D Poisson solve failed its residual test.");
    check(fine.report.has_exact&&fine.report.elements==64&&fine.report.vertices==125&&fine.report.dofs==125&&
          fine.report.essential_dofs==98&&fine.hexahedra.size()==512,"Incorrect 3D mesh topology or essential H1 degrees of freedom.");
    check(std::all_of(fine.hexahedra.begin(),fine.hexahedra.end(),[](uint64_t i){return i>=1&&i<=125;}),
          "3D mesh connectivity contains an invalid vertex.");
    check(fine.report.l2_error>0&&coarse.report.l2_error/fine.report.l2_error>3&&higher.report.l2_error<1e-11,
          "3D volume FEM failed convergence or the exact tensor-product quadratic benchmark.");
}

int mixedLinear(void*,double x,double,double,double* value,char*,uint64_t) {
    *value=x;
    return 0;
}

int zero(void*,double,double,double,double* value,char*,uint64_t) {
    *value=0;
    return 0;
}

void mixedBoundary(const penta::fem::Module& backend) {
    auto q=request(2,1);
    q.dirichlet_face_mask=1;
    q.diffusion=2;
    q.forcing=zero;
    q.exact=mixedLinear;
    q.neumann_flux[1]=2;
    const auto mixed=backend.solveVolume(q);
    check(mixed.report.converged&&mixed.report.essential_dofs==9&&mixed.report.l2_error<1e-11,
          "Mixed 3D boundary conditions failed the affine manufactured solution.");
    q.dirichlet_face_mask=0;
    q.reaction=1;
    q.forcing=mixedLinear;
    q.neumann_flux[0]=-2;
    const auto neumann=backend.solveVolume(q);
    check(neumann.report.converged&&neumann.report.essential_dofs==0&&neumann.report.l2_error<1e-9,
          "All-Neumann reaction-diffusion failed the affine manufactured solution.");
}

void boundaryAndLimits(const penta::fem::Module& backend) {
    auto q=request(2,1);
    q.lower[0]=-1;
    q.lower[1]=2;
    q.lower[2]=.5;
    q.upper[1]=3;
    q.upper[2]=2;
    q.reaction=1;
    q.forcing=q.dirichlet=q.exact=affine;
    const auto field=backend.solveVolume(q);
    check(field.report.has_exact&&field.report.converged&&field.report.l2_error<1e-11,
          "A nonhomogeneous affine boundary solution failed on a translated 3D box.");
    for(std::size_t i=0;i<field.values.size();++i) {
        double expected=0;
        const auto* point=field.coordinates.data()+3*i;
        affine(nullptr,point[0],point[1],point[2],&expected,nullptr,0);
        check(std::abs(field.values[i]-expected)<1e-10,"3D nodal values disagree with the independent affine benchmark.");
    }
    const auto rejected=[&](penta_fem_volume_request_v1 options,int code,
                           const std::shared_ptr<std::atomic_bool>& cancel={}) {
        try{(void)backend.solveVolume(options,cancel);}
        catch(const penta::fem::Error& failure){return failure.code==code;}
        return false;
    };
    auto invalid=q;
    invalid.upper[2]=invalid.lower[2];
    check(rejected(invalid,PENTA_NUMERIC_ARGUMENT),"A zero-volume box was accepted.");
    invalid=q;
    invalid.diffusion=0;
    check(rejected(invalid,PENTA_NUMERIC_ARGUMENT),"Zero diffusion was accepted.");
    invalid=q;
    invalid.dirichlet_face_mask=0;
    invalid.reaction=0;
    check(rejected(invalid,PENTA_NUMERIC_ARGUMENT),"Singular all-Neumann Poisson conditions were accepted.");
    invalid=q;
    invalid.neumann_flux[0]=1;
    check(rejected(invalid,PENTA_NUMERIC_ARGUMENT),"A Dirichlet face accepted a nonzero Neumann flux.");
    invalid=q;
    invalid.max_work=1;
    check(rejected(invalid,7),"Volume FEM ignored the work allowance.");
    invalid=q;
    invalid.max_bytes=65536;
    check(rejected(invalid,7),"Volume FEM ignored the memory allowance.");
    const auto cancelled=std::make_shared<std::atomic_bool>(true);
    check(rejected(q,PENTA_NUMERIC_CANCELLED,cancelled),"Volume FEM ignored cancellation.");
}
}

int main(int argc,char** argv) {
    try {
        const penta::fem::Module backend(argc>1?argv[1]:"");
        volumeConvergence(backend);
        mixedBoundary(backend);
        boundaryAndLimits(backend);
        return 0;
    } catch(const std::exception& failure) {
        std::cerr<<failure.what()<<'\n';
        return 1;
    }
}
