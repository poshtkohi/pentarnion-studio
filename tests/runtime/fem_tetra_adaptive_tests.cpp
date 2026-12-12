#include "fem/fem_solver.hpp"

#include <array>
#include <cmath>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
void require(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

int curved(void*,double x,double y,double z,double* value,char*,uint64_t) {
    *value=x<2?x*x+y*y+z*z:0;
    return 0;
}
int load(void*,double x,double,double,double* value,char*,uint64_t) {
    *value=x<2?-6:0;
    return 0;
}
int zero(void*,double,double,double,double* value,char*,uint64_t) {
    *value=0;
    return 0;
}
int affine(void*,double x,double y,double z,double* value,char*,uint64_t) {
    *value=2*x-y+0.5*z;
    return 0;
}

const std::array<double,24> points{0,0,0,1,0,0,0,1,0,0,0,1,
    4,0,0,5,0,0,4,1,0,4,0,1};
const std::array<uint64_t,8> elements{1,2,3,4,5,6,7,8};
const std::array<uint64_t,32> boundary{1,2,3,11,1,2,4,11,1,3,4,11,2,3,4,11,
    5,6,7,73,5,6,8,73,5,7,8,73,6,7,8,73};

penta_fem_tetra_adaptive_request_v1 request() {
    penta_fem_tetra_adaptive_request_v1 q{};
    q.tolerance=1e-9;
    q.mark_fraction=.6;
    q.max_elements=96;
    q.max_refinements=4;
    q.tetra.all_dirichlet=1;
    q.tetra.vertex_count=8;
    q.tetra.element_count=2;
    q.tetra.boundary_count=8;
    q.tetra.vertices=points.data();
    q.tetra.tetrahedra=elements.data();
    q.tetra.boundary_faces=boundary.data();
    auto& base=q.tetra.base;
    base.order=1;
    base.diffusion=1;
    base.relative_tolerance=1e-10;
    base.absolute_tolerance=1e-12;
    base.max_seconds=20;
    base.max_iterations=1000;
    base.max_work=20'000'000;
    base.max_bytes=32*1024*1024;
    base.forcing=load;
    base.dirichlet=curved;
    base.exact=curved;
    return q;
}

void testConformingLocalRefinement(const penta::fem::Module& module) {
    const auto q=request();
    const auto result=module.solveTetraAdaptive(q);
    require(result.adaptiveStatus==PENTA_FEM_ADAPTIVE_REFINEMENT_LIMIT,"Expected a bounded, incomplete refinement.");
    const auto& history=result.adaptiveHistory;
    const auto& final=result.field.report;
    require(history.size()==5&&history.front().elements==2&&history.front().marked_cells==1,
        "Localized residual failed to mark only the curved component.");
    require(final.elements>2&&final.elements<q.max_elements&&final.converged&&final.has_exact,
        "Adaptive FEM did not return a solved refined mesh.");
    require(final.l2_error<history.front().reference_l2*.8&&history.back().indicator<history.front().indicator,
        "Refinement failed to improve the independently measured error and residual indicator.");
    std::size_t unaffectedCells=0,unchangedFaces=0;
    for(std::size_t i=0;i<result.tetrahedra.size();i+=4) {
        const auto index=result.tetrahedra[i]-1;
        if(result.field.vertices[3*index]>=4)++unaffectedCells;
    }
    for(std::size_t i=3;i<result.boundaryFaces.size();i+=4) {
        const auto group=result.boundaryFaces[i];
        require(group==11||group==73,"Refinement lost an original exterior group ID.");
        if(group==73)++unchangedFaces;
    }
    require(unaffectedCells==1&&unchangedFaces==4,"Local marking refined the disconnected zero-residual component.");
    long double sum=0;
    for(const auto indicator:result.indicators)sum+=indicator*indicator;
    require(result.indicators.size()==final.elements&&
        std::abs(std::sqrt(sum)-history.back().indicator)<1e-12,
        "Cell indicators do not reconstruct the reported global indicator.");
}

int symmetricCurve(void*,double x,double y,double z,double* value,char*,uint64_t) {
    *value=x*x+y*y+z*z;
    return 0;
}
int constantLoad(void*,double,double,double,double* value,char*,uint64_t) {
    *value=-6;
    return 0;
}

void testSharedEdgeClosure(const penta::fem::Module& module) {
    auto q=request();
    const std::array<double,15> vertices{-2,0,0,2,0,0,0,1,0,0,0,1,0,0,-1};
    const std::array<uint64_t,8> cells{1,2,3,4,1,3,2,5};
    const std::array<uint64_t,8> tags{1,2,4,31,1,5,2,67};
    q.tetra.vertex_count=5;
    q.tetra.element_count=2;
    q.tetra.boundary_count=2;
    q.tetra.vertices=vertices.data();
    q.tetra.tetrahedra=cells.data();
    q.tetra.boundary_faces=tags.data();
    q.tetra.base.dirichlet=symmetricCurve;
    q.tetra.base.exact=symmetricCurve;
    q.tetra.base.forcing=constantLoad;
    q.mark_fraction=.1;
    q.max_refinements=1;
    q.max_elements=4;
    const auto result=module.solveTetraAdaptive(q);
    require(result.adaptiveHistory.front().marked_cells==1&&result.field.report.elements==4&&
        result.field.report.vertices==6,"Refinement failed to propagate the marked edge through both incident cells.");
    std::size_t group31=0,group67=0;
    for(std::size_t i=3;i<result.boundaryFaces.size();i+=4) {
        if(result.boundaryFaces[i]==31)++group31;
        if(result.boundaryFaces[i]==67)++group67;
    }
    require(group31==2&&group67==2&&result.boundaryFaces.size()==32,
        "Edge propagation left a hanging face or dropped a boundary child group.");
    q.max_elements=3;
    const auto rollback=module.solveTetraAdaptive(q);
    require(rollback.adaptiveStatus==PENTA_FEM_ADAPTIVE_ELEMENT_LIMIT&&
        rollback.field.report.elements==2&&rollback.field.report.vertices==5,
        "A capped refinement failed to retain the last conforming mesh.");
}

void testTermination(const penta::fem::Module& module) {
    auto q=request();
    q.max_elements=2;
    const auto capped=module.solveTetraAdaptive(q);
    require(capped.adaptiveStatus==PENTA_FEM_ADAPTIVE_ELEMENT_LIMIT&&capped.adaptiveHistory.size()==1&&
        capped.field.report.elements==2&&capped.field.report.converged,
        "An element cap discarded the last valid numerical solution.");

    q=request();
    q.max_refinements=0;
    const auto initial=module.solveTetraAdaptive(q);
    require(initial.adaptiveStatus==PENTA_FEM_ADAPTIVE_REFINEMENT_LIMIT&&
        initial.adaptiveHistory.size()==1,"The estimate-only option performed a refinement.");

    const std::array<uint64_t,4> naturalFace{2,3,4,21};
    const uint64_t essential=1,natural=21;
    const double flux=1.5/std::sqrt(3.0);
    q.tetra.vertex_count=4;
    q.tetra.element_count=1;
    q.tetra.boundary_count=1;
    q.tetra.boundary_faces=naturalFace.data();
    q.tetra.all_dirichlet=0;
    q.tetra.dirichlet_count=1;
    q.tetra.dirichlet_groups=&essential;
    q.tetra.neumann_count=1;
    q.tetra.neumann_groups=&natural;
    q.tetra.neumann_flux=&flux;
    q.tetra.base.forcing=zero;
    q.tetra.base.dirichlet=affine;
    q.tetra.base.exact=affine;
    const auto exact=module.solveTetraAdaptive(q);
    require(exact.adaptiveStatus==PENTA_FEM_ADAPTIVE_TOLERANCE_REACHED&&
        exact.adaptiveHistory.back().indicator<1e-12&&exact.field.report.l2_error<1e-12,
        "An exact linear mixed-boundary solution did not satisfy the residual tolerance.");

    bool cancelled=false;
    try{(void)module.solveTetraAdaptive(q,std::make_shared<std::atomic_bool>(true));}
    catch(const penta::fem::Error& failure){cancelled=failure.code==PENTA_NUMERIC_CANCELLED;}
    require(cancelled,"Adaptive solve swallowed cancellation.");
    q.tetra.base.max_work=10;
    bool limited=false;
    try{(void)module.solveTetraAdaptive(q);}
    catch(const penta::fem::Error& failure){limited=failure.code==PENTA_FEM_TETRA_RESOURCE;}
    require(limited,"Adaptive solve swallowed its work limit.");
}
}

int main(int argc,char** argv) {
    try {
        const penta::fem::Module module(argc>1?argv[1]:"");
        testConformingLocalRefinement(module);
        testSharedEdgeClosure(module);
        testTermination(module);
        std::cout<<"Residual-marked conforming tetrahedral refinement passed.\n";
        return 0;
    } catch(const std::exception& failure) {
        std::cerr<<failure.what()<<'\n';
        return 1;
    }
}
