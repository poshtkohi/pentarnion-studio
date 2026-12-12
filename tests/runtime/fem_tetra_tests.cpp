#include "fem/fem_solver.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <iostream>
#include <set>
#include <stdexcept>
#include <vector>

namespace {
void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

int quadratic(void*,double x,double y,double z,double* value,char*,uint64_t) {
    *value=x*x+y*y+z*z+x-2*y+z+1;
    return 0;
}
int quadraticLoad(void*,double,double,double,double* value,char*,uint64_t) {
    *value=-6;
    return 0;
}
int affine(void*,double x,double,double,double* value,char*,uint64_t) {
    *value=x;
    return 0;
}
int negativeTwo(void*,double,double,double,double* value,char*,uint64_t) {
    *value=-2;
    return 0;
}
int zeroLoad(void*,double,double,double,double* value,char*,uint64_t) {
    *value=0;
    return 0;
}

constexpr std::array<double,15> vertices{0,0,0,2,0,0,0,1.5,0,0,0,1,0.23,0.17,0.18};
constexpr std::array<uint64_t,16> cells{5,3,2,4,1,5,3,4,1,2,5,4,1,2,3,5};
constexpr std::array<uint64_t,8> tags{3,1,4,20,4,2,3,71};
constexpr uint64_t essential=20,natural=71;
const double outward=6/std::sqrt(61.0);

penta_fem_tetra_request_v1 request(unsigned order) {
    penta_fem_tetra_request_v1 q{};
    q.base.order=order;
    q.base.diffusion=1;
    q.base.relative_tolerance=1e-9;
    q.base.absolute_tolerance=1e-13;
    q.base.max_iterations=1000;
    q.base.max_work=10'000'000;
    q.base.max_bytes=64*1024*1024;
    q.base.max_seconds=10;
    q.base.forcing=quadraticLoad;
    q.base.dirichlet=quadratic;
    q.base.exact=quadratic;
    q.all_dirichlet=1;
    q.vertex_count=vertices.size()/3;
    q.element_count=cells.size()/4;
    q.vertices=vertices.data();
    q.tetrahedra=cells.data();
    return q;
}

void mixedOptions(penta_fem_tetra_request_v1& q) {
    q.all_dirichlet=0;
    q.base.diffusion=2;
    q.base.forcing=zeroLoad;
    q.base.dirichlet=nullptr;
    q.base.exact=affine;
    q.boundary_count=tags.size()/4;
    q.boundary_faces=tags.data();
    q.dirichlet_count=1;
    q.dirichlet_groups=&essential;
    q.neumann_count=1;
    q.neumann_groups=&natural;
    q.neumann_flux=&outward;
}

bool fails(const penta::fem::Module& module,penta_fem_tetra_request_v1 q,int code,
           const std::shared_ptr<std::atomic_bool>& cancel={}) {
    try { (void)module.solveTetraVolume(q,cancel); }
    catch(const penta::fem::Error& error) {return error.code==code;}
    return false;
}

void checkSolution(const penta::fem::Module& module) {
    for(const auto order:{2u,3u}) {
        const auto result=module.solveTetraVolume(request(order));
        const auto& field=result.field;
        check(field.report.converged&&field.report.has_exact&&field.report.l2_error<1e-10,
              "The unstructured H1 solve did not reproduce its manufactured quadratic solution.");
        check(field.report.dofs==(order==2?15u:35u)&&field.report.essential_dofs<field.report.dofs&&
              field.report.elements==4&&field.report.vertices==5&&result.boundaryFaces.size()==16&&
              result.tetrahedra.size()==cells.size(),"Unexpected tetrahedral cell, face or nodal dimensions.");
        for(std::size_t i=0;i<field.values.size();++i) {
            const auto* p=field.coordinates.data()+3*i;
            double expected=0;
            quadratic(nullptr,p[0],p[1],p[2],&expected,nullptr,0);
            check(std::abs(field.values[i]-expected)<1e-9,"A tetrahedral DOF coordinate disagrees with the analytic field.");
        }
    }

    auto q=request(1);
    mixedOptions(q);
    const auto mixed=module.solveTetraVolume(q);
    check(mixed.field.report.converged&&mixed.field.report.essential_dofs==3&&mixed.field.report.l2_error<1e-10,
          "The native tetrahedral solver did not reproduce the mixed boundary affine solution.");
    std::set<uint64_t> groups;
    for(std::size_t i=3;i<mixed.boundaryFaces.size();i+=4)groups.insert(mixed.boundaryFaces[i]);
    check(groups==std::set<uint64_t>{1,20,71},"Boundary group labels were not preserved.");

    q=request(1);
    q.all_dirichlet=0;
    q.base.dirichlet=nullptr;
    q.base.reaction=3;
    q.base.exact=negativeTwo;
    const auto naturalOnly=module.solveTetraVolume(q);
    check(naturalOnly.field.report.converged&&naturalOnly.field.report.essential_dofs==0&&
          naturalOnly.field.report.l2_error<1e-10,
          "All-natural tetrahedral reaction diffusion did not reproduce a constant solution.");
}

void checkInvalid(const penta::fem::Module& module) {
    auto q=request(1);
    auto badVertices=vertices;
    badVertices[14]=0;
    q.vertices=badVertices.data();
    check(fails(module,q,PENTA_NUMERIC_ARGUMENT),"A coplanar tetrahedron was accepted.");
    auto badCells=cells;
    badCells[0]=6;
    q=request(1);
    q.tetrahedra=badCells.data();
    check(fails(module,q,PENTA_NUMERIC_ARGUMENT),"Out-of-range tetrahedral connectivity was accepted.");
    for(std::size_t i=0;i<4;++i)badCells[i]=badCells[4+i];
    check(fails(module,q,PENTA_NUMERIC_ARGUMENT),"A duplicate tetrahedron was accepted.");
    q=request(1);
    mixedOptions(q);
    constexpr std::array<uint64_t,4> interiorTag{1,2,5,20};
    q.boundary_count=1;
    q.boundary_faces=interiorTag.data();
    check(fails(module,q,PENTA_NUMERIC_ARGUMENT),"A tagged interior triangle was accepted.");
    q=request(1);
    mixedOptions(q);
    q.neumann_groups=&essential;
    check(fails(module,q,PENTA_NUMERIC_ARGUMENT),"Nonzero flux on an essential group was accepted.");
    q=request(1);
    mixedOptions(q);
    q.dirichlet_count=0;
    check(fails(module,q,PENTA_NUMERIC_ARGUMENT),"An unanchored pure-Neumann Poisson mesh was accepted.");
    auto disjointVertices=std::vector<double>(vertices.begin(),vertices.end());
    disjointVertices.insert(disjointVertices.end(),{5,0,0,6,0,0,5,1,0,5,0,1});
    auto disjointCells=std::vector<uint64_t>(cells.begin(),cells.end());
    disjointCells.insert(disjointCells.end(),{6,7,8,9});
    q=request(1);
    mixedOptions(q);
    q.vertices=disjointVertices.data();
    q.vertex_count=disjointVertices.size()/3;
    q.tetrahedra=disjointCells.data();
    q.element_count=disjointCells.size()/4;
    check(fails(module,q,PENTA_NUMERIC_ARGUMENT),"A disconnected unanchored tetrahedral component was accepted.");
    q=request(1);
    q.base.max_work=4;
    check(fails(module,q,PENTA_FEM_TETRA_RESOURCE),"The tetrahedral mesh ignored its work budget.");
    q=request(1);
    check(fails(module,q,PENTA_NUMERIC_CANCELLED,std::make_shared<std::atomic_bool>(true)),
          "The tetrahedral solve ignored cancellation.");
}

} // namespace

int main(int argc,char** argv) {
    try {
        const penta::fem::Module module(argc>1?argv[1]:"");
        checkSolution(module);
        checkInvalid(module);
        return 0;
    } catch(const std::exception& fail) {
        std::cerr<<fail.what()<<'\n';
        return 1;
    }
}
