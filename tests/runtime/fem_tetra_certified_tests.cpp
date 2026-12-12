#include "fem/fem_solver.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

namespace {

void require(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

constexpr std::array<double,12> points{0,0,0,1,0,0,0,1,0,0,0,1};
constexpr std::array<uint64_t,4> cell{1,2,3,4};
constexpr std::array<uint64_t,16> tags{1,2,3,71,1,2,4,71,1,3,4,73,2,3,4,73};
constexpr std::array<double,60> flux{
    0,1,1,1,0,0, 1,0,1,0,1,0, 1,1,0,0,0,1, 1,1,1,-2,-2,-2, 0,2,1,-1,0,0, 0,1,2,-1,0,0,
    2,0,1,0,-1,0, 1,0,2,0,-1,0, 2,1,0,0,0,-1, 1,2,0,0,0,-1};

penta_fem_tetra_adaptive_request_v1 request() {
    penta_fem_tetra_adaptive_request_v1 q{};
    q.tolerance=1e-8;
    q.mark_fraction=.5;
    q.max_elements=96;
    q.max_refinements=5;
    q.tetra.all_dirichlet=1;
    q.tetra.vertex_count=4;
    q.tetra.element_count=1;
    q.tetra.boundary_count=4;
    q.tetra.vertices=points.data();
    q.tetra.tetrahedra=cell.data();
    q.tetra.boundary_faces=tags.data();
    auto& base=q.tetra.base;
    base.order=2;
    base.diffusion=1;
    base.relative_tolerance=1e-10;
    base.absolute_tolerance=1e-12;
    base.max_seconds=20;
    base.max_iterations=1000;
    base.max_work=20'000'000;
    base.max_bytes=32*1024*1024;
    return q;
}

void testEnergyCoverage(const penta::fem::Module& module) {
    auto q=request();
    q.max_refinements=0;
    q.tolerance=.01;
    const auto initial=module.solveTetraAdaptive(q,{},{},flux);
    const auto bound=initial.adaptiveHistory.back().indicator;
    // With every P2 dof on the boundary the initial solution is exactly zero.
    // Integrating x*y*z*(1-x-y-z) times its negative Laplacian gives 1/15120.
    const auto reference=std::sqrt(1.L/15120);
    require(initial.adaptiveStatus==PENTA_FEM_ADAPTIVE_TOLERANCE_REACHED&&
        initial.field.report.dofs==10&&initial.field.report.essential_dofs==10&&
        static_cast<long double>(bound)>=reference&&std::abs(bound-reference)<1e-15L,
        "The exact manufactured energy is missing from the initial bound.");

    auto enriched=std::vector<double>(flux.begin(),flux.end());
    enriched.insert(enriched.end(),{0,0,0,1,0,0});
    const auto alternate=module.solveTetraAdaptive(q,{},{},enriched);
    const auto alternateBound=alternate.adaptiveHistory.back().indicator;
    const auto alternateReference=std::sqrt(1.L/15120+1.L/6);
    require(alternate.field.values==initial.field.values&&
        static_cast<long double>(alternateBound)>=alternateReference&&std::abs(alternateBound-alternateReference)<1e-15L,
        "Divergence-free enrichment changed the load or gave an invalid complementary bound.");

    q=request();
    const auto fine=module.solveTetraAdaptive(q,{},{},flux);
    const auto& end=fine.adaptiveHistory.back();
    require(end.has_indicator&&end.linear_converged&&fine.field.report.elements>1&&
        fine.field.report.dofs>fine.field.report.vertices&&end.indicator<bound,
        "The adaptive P2 approximation did not improve the initial bound.");
    long double sum=0;
    for(double b:fine.indicators)sum+=static_cast<long double>(b)*b;
    require(fine.indicators.size()==fine.field.report.elements&&
        std::abs(end.indicator-std::sqrt(sum))<1e-15L,
        "Local bounds do not reconstruct the global certificate.");
}

void testConformity(const penta::fem::Module& module) {
    auto q=request();
    const std::array<double,15> vertices{-2,0,0,2,0,0,0,1,0,0,0,1,0,0,-1};
    const std::array<uint64_t,8> cells{1,2,3,4,1,3,2,5};
    const std::array<uint64_t,8> sharedTags{1,2,4,31,1,5,2,67};
    const std::array<double,6> affineFlux{1,0,0,-1,0,0};
    q.tetra.vertex_count=5;
    q.tetra.element_count=2;
    q.tetra.boundary_count=2;
    q.tetra.vertices=vertices.data();
    q.tetra.tetrahedra=cells.data();
    q.tetra.boundary_faces=sharedTags.data();
    q.mark_fraction=.1;
    q.max_refinements=1;
    q.max_elements=4;
    const auto shared=module.solveTetraAdaptive(q,{},{},affineFlux);
    require(shared.adaptiveHistory.front().marked_cells==1&&shared.field.report.elements==4&&
        shared.field.report.vertices==6,"A shared marked edge failed to split all incident tetrahedra.");
    std::size_t group31=0,group67=0;
    for(std::size_t i=3;i<shared.boundaryFaces.size();i+=4) {
        if(shared.boundaryFaces[i]==31)++group31;
        if(shared.boundaryFaces[i]==67)++group67;
    }
    require(group31==2&&group67==2&&shared.boundaryFaces.size()==32,
        "The conforming refinement lost a boundary group or introduced a false exterior face.");
    q.max_elements=3;
    const auto limited=module.solveTetraAdaptive(q,{},{},affineFlux);
    require(limited.adaptiveStatus==PENTA_FEM_ADAPTIVE_ELEMENT_LIMIT&&
        limited.field.report.elements==2&&limited.adaptiveHistory.back().has_indicator,
        "The element cap did not retain the last complete certified mesh.");
}

void testScreenedEnergyCoverage(const penta::fem::Module& module) {
    // The analytic solution is 2 + xyz(1-x-y-z), with tau equal to its gradient.
    constexpr std::array<double,20> equilibrium{
        0,0,0,2, 1,1,1,1, 2,1,1,-1, 1,2,1,-1, 1,1,2,-1};
    auto q=request();
    q.tetra.base.diffusion=2;
    q.tetra.base.reaction=3;
    q.tetra.base.dirichlet_constant=2;
    q.max_refinements=0;
    q.tolerance=.001;
    const auto initial=module.solveTetraAdaptive(q,{},{},flux,equilibrium);
    const auto bound=initial.adaptiveHistory.back().indicator;
    // Integral of bubble^2 is (2!)^4 / 11!, and the gradient energy is 1/15120.
    const auto expected=std::sqrt(2.L/15120+3.L/2494800);
    require(initial.adaptiveHistory.back().has_indicator&&
        std::all_of(initial.field.values.begin(),initial.field.values.end(),[](double x){return x==2;})&&
        static_cast<long double>(bound)>=expected&&std::abs(bound-expected)<1e-15L,
        "The exact screened energy or nonzero trace is missing from the certificate.");

    q.max_refinements=4;
    const auto fine=module.solveTetraAdaptive(q,{},{},flux,equilibrium);
    require(fine.field.report.elements>1&&fine.adaptiveHistory.back().has_indicator&&
        fine.adaptiveHistory.back().indicator<bound,
        "Certified refinements did not improve this manufactured screened solution.");

    constexpr std::array<double,6> zeroFlux{};
    constexpr std::array<double,4> constantState{0,0,0,2};
    const auto exact=module.solveTetraAdaptive(q,{},{},zeroFlux,constantState);
    require(exact.adaptiveStatus==PENTA_FEM_ADAPTIVE_TOLERANCE_REACHED&&
        exact.adaptiveHistory.size()==1&&exact.adaptiveHistory.front().has_indicator&&
        exact.adaptiveHistory.front().indicator==0,
        "The exact screened constant solution should have an identically zero certificate.");

    const auto missing=std::span<const double>{};
    bool rejected=false;
    try {(void)module.solveTetraAdaptive(q,{},{},flux,missing);}
    catch(const penta::fem::Error& error){rejected=error.code==PENTA_NUMERIC_ARGUMENT;}
    require(rejected,"A positive reaction coefficient silently defaulted to a different load.");

    constexpr std::array<double,4> invalidDegree{2,2,1,2};
    rejected=false;
    try {(void)module.solveTetraAdaptive(q,{},{},flux,invalidDegree);}
    catch(const penta::fem::Error& error){rejected=error.code==PENTA_NUMERIC_ARGUMENT;}
    require(rejected,"A reaction polynomial above total degree four was accepted.");

    q.tetra.base.reaction=0;
    rejected=false;
    try {(void)module.solveTetraAdaptive(q,{},{},flux,equilibrium);}
    catch(const penta::fem::Error& error){rejected=error.code==PENTA_NUMERIC_ARGUMENT;}
    require(rejected,"A supplied reaction polynomial should be rejected for zero reaction.");

    q.max_refinements=0;
    const auto poisson=module.solveTetraAdaptive(q,{},{},zeroFlux);
    require(poisson.adaptiveHistory.front().indicator==0&&poisson.field.values==exact.field.values,
        "Nonzero constant Dirichlet data failed in the Poisson limit.");
}


void testQuadraticTrace(const penta::fem::Module& module) {
    // The exact solution is g + xyz(1-x-y-z), where g = 1 + 0.1x + z^2 + xy.
    // The binary64 value 0.1 is used as its exact dyadic. 1 + 0.1 at the
    // unit x vertex cannot be represented exactly as a binary64 nodal value.
    constexpr std::array<double,16> lift{0,0,0,1, 1,0,0,.1, 0,0,2,1, 1,1,0,1};
    constexpr std::array<double,24> liftGradient{0,0,0,.1,0,0, 0,1,0,1,0,0,
        1,0,0,0,1,0, 0,0,1,0,0,2};
    constexpr std::array<double,16> bubble{1,1,1,1, 2,1,1,-1, 1,2,1,-1, 1,1,2,-1};
    auto q=request();
    q.tetra.base.diffusion=2;
    q.tetra.base.reaction=3;
    q.max_refinements=0;
    q.tolerance=.001;

    const auto exact=module.solveTetraAdaptive(q,{},{},liftGradient,lift,lift);
    require(exact.adaptiveStatus==PENTA_FEM_ADAPTIVE_TOLERANCE_REACHED&&
        exact.adaptiveHistory.front().indicator==0&&exact.correctionValues.size()==10&&
        std::all_of(exact.correctionValues.begin(),exact.correctionValues.end(),[](double w){return w==0;}),
        "The exact polynomial trace must certify a zero correction despite rounded nodal previews.");
    bool foundVertex=false;
    for(std::size_t i=0;i<exact.field.values.size();++i) {
        const auto* point=exact.field.coordinates.data()+3*i;
        if(point[0]==1&&point[1]==0&&point[2]==0) {
            foundVertex=true;
            require(exact.field.values[i]==1.1,"The lifted preview is missing at the unit x vertex.");
        }
    }
    require(foundVertex,"The unit x vertex is missing from the returned P2 field.");

    std::vector<double> equilibriumFlux(flux.begin(),flux.end());
    equilibriumFlux.insert(equilibriumFlux.end(),liftGradient.begin(),liftGradient.end());
    std::vector<double> equilibriumState(bubble.begin(),bubble.end());
    equilibriumState.insert(equilibriumState.end(),lift.begin(),lift.end());
    const auto coarse=module.solveTetraAdaptive(q,{},{},equilibriumFlux,equilibriumState,lift);
    const auto reference=std::sqrt(2.L/15120+3.L/2494800);
    const auto bound=static_cast<long double>(coarse.adaptiveHistory.front().indicator);
    require(coarse.adaptiveHistory.front().has_indicator&&bound>=reference&&std::abs(bound-reference)<1e-15L,
        "The exact screened bubble energy changed under a quadratic lift.");

    q.max_refinements=4;
    const auto refined=module.solveTetraAdaptive(q,{},{},equilibriumFlux,equilibriumState,lift);
    const auto homogeneous=module.solveTetraAdaptive(q,{},{},flux,bubble);
    require(refined.field.report.elements>1&&refined.adaptiveHistory.back().has_indicator&&
        refined.adaptiveHistory.back().indicator<bound&&refined.correctionValues==homogeneous.field.values&&
        refined.tetrahedra==homogeneous.tetrahedra,
        "Quadratic trace refinement did not produce the same certified correction and mesh as the homogeneous problem.");

    q.tetra.base.reaction=0;
    q.max_refinements=0;
    const auto poisson=module.solveTetraAdaptive(q,{},{},liftGradient,{},lift);
    require(poisson.adaptiveHistory.front().has_indicator&&poisson.adaptiveHistory.front().indicator==0,
        "The polynomial Dirichlet lift failed in the Poisson limit.");

    constexpr std::array<double,4> cubic{3,0,0,1};
    bool rejected=false;
    try {(void)module.solveTetraAdaptive(q,{},{},liftGradient,{},cubic);}
    catch(const penta::fem::Error& error){rejected=error.code==PENTA_NUMERIC_ARGUMENT;}
    require(rejected,"A cubic trace must not enter the certified P2 polynomial lift path.");

    q.tetra.base.dirichlet_constant=1;
    rejected=false;
    try {(void)module.solveTetraAdaptive(q,{},{},liftGradient,{},lift);}
    catch(const penta::fem::Error& error){rejected=error.code==PENTA_NUMERIC_ARGUMENT;}
    require(rejected,"A nonzero constant correction trace must be rejected.");
}


void testMixedNaturalFlux(const penta::fem::Module& module) {
    // The slanted face has outward unit normal (1,2,2)/3.
    // The field u=3x gives unit outward flux there and zero on y=0,z=0.
    constexpr std::array<double,12> vertices{0,0,0,2,0,0,0,1,0,0,0,1};
    constexpr std::array<uint64_t,8> faceTags{1,3,4,71,2,3,4,73};
    constexpr std::array<uint64_t,1> dirichletGroup{71},neumannGroup{73};
    constexpr std::array<double,1> outward{1},inward{-1},wrongMagnitude{1.25};
    constexpr std::array<double,6> gradient{0,0,0,3,0,0};
    auto q=request();
    q.tetra.all_dirichlet=0;
    q.tetra.vertices=vertices.data();
    q.tetra.boundary_count=2;
    q.tetra.boundary_faces=faceTags.data();
    q.tetra.dirichlet_count=1;
    q.tetra.dirichlet_groups=dirichletGroup.data();
    q.tetra.neumann_count=1;
    q.tetra.neumann_groups=neumannGroup.data();
    q.tetra.neumann_flux=outward.data();
    q.max_refinements=0;
    q.tolerance=1e-9;
    const auto positive=module.solveTetraAdaptive(q,{},{},gradient);
    require(positive.field.report.essential_dofs==6&&positive.adaptiveHistory.back().has_indicator&&
        positive.adaptiveHistory.back().indicator<1e-10,
        "The positive mixed Neumann solution was not certified against its exact oriented witness.");
    for(std::size_t i=0;i<positive.field.values.size();++i)
        require(std::abs(positive.field.values[i]-3*positive.field.coordinates[3*i])<1e-10,
            "The mixed numerical field disagrees with the manufactured linear solution.");

    for(const auto* wrong:{inward.data(),wrongMagnitude.data()}) {
        q.tetra.neumann_flux=wrong;
        bool rejected=false;
        try {(void)module.solveTetraAdaptive(q,{},{},gradient);}
        catch(const penta::fem::Error& error){rejected=error.code==PENTA_NUMERIC_ARGUMENT;}
        require(rejected,"A wrong Neumann sign or magnitude was accepted by the exact face check.");
    }
    q.tetra.neumann_flux=outward.data();
    constexpr std::array<double,12> varying{0,0,0,3,0,0, 1,0,0,1,0,0};
    bool rejected=false;
    try {(void)module.solveTetraAdaptive(q,{},{},varying);}
    catch(const penta::fem::Error& error){rejected=error.code==PENTA_NUMERIC_ARGUMENT;}
    require(rejected,"A varying flux density was accepted as constant on an oblique face.");

    // Reflect the tetrahedron and permute input connectivity. The true
    // outward flux changes sign even though the polynomial witness is unchanged.
    constexpr std::array<double,12> reflected{0,0,0,-2,0,0,0,1,0,0,0,1};
    constexpr std::array<uint64_t,4> permuted{3,4,1,2};
    q.tetra.vertices=reflected.data();
    q.tetra.tetrahedra=permuted.data();
    q.tetra.neumann_flux=inward.data();
    const auto negative=module.solveTetraAdaptive(q,{},{},gradient);
    require(negative.adaptiveHistory.back().has_indicator&&negative.adaptiveHistory.back().indicator<1e-10,
        "Exact exterior orientation failed after reflection and permutation.");

    // Add the curl of yz(2-x-2y-2z) in the yz plane. It is divergence
    // free and has zero exterior normal contribution on all natural faces.
    constexpr std::array<double,48> enriched{
        0,0,0,3,0,0, 0,1,0,0,2,0, 1,1,0,0,-1,0, 0,2,0,0,-2,0,
        0,1,1,0,-4,4, 0,0,1,0,0,-2, 1,0,1,0,0,1, 0,0,2,0,0,2};
    q.tetra.vertices=vertices.data();
    q.tetra.tetrahedra=cell.data();
    q.tetra.neumann_flux=outward.data();
    q.max_refinements=1;
    const auto refined=module.solveTetraAdaptive(q,{},{},enriched);
    require(refined.adaptiveStatus==PENTA_FEM_ADAPTIVE_REFINEMENT_LIMIT&&refined.field.report.elements==2&&
        refined.adaptiveHistory.back().has_indicator&&refined.adaptiveHistory.back().indicator>.01,
        "The exact natural flux witness did not survive certified bisection.");
    std::size_t slantedFaces=0;
    for(std::size_t i=3;i<refined.boundaryFaces.size();i+=4)
        if(refined.boundaryFaces[i]==73)++slantedFaces;
    require(slantedFaces==2,"Certified refinement lost the split natural boundary tag.");

    // A positive reaction makes the entirely natural problem coercive.
    q.tetra.dirichlet_count=0;
    q.tetra.neumann_count=0;
    q.tetra.base.reaction=3;
    q.max_refinements=0;
    constexpr std::array<double,6> zeroGradient{};
    constexpr std::array<double,4> constantState{0,0,0,2};
    const auto natural=module.solveTetraAdaptive(q,{},{},zeroGradient,constantState);
    require(natural.field.report.essential_dofs==0&&natural.adaptiveHistory.back().has_indicator&&
        natural.adaptiveHistory.back().indicator<1e-10,
        "Positive reaction with homogeneous natural boundary failed its exact certificate.");
}

void testAffineDiffusion(const penta::fem::Module& module) {
    // Each row multiplies one of 1, x, y, z. For the manufactured bubble,
    // exact simplex moments give a squared tensor energy of 277/1814400.
    constexpr std::array<double,24> tensor{
        1,2,3,.25,0,0,
        1,0,0,.25,0,0,
        0,1,0,0,0,0,
        0,0,1,0,0,0};
    auto q=request();
    q.max_refinements=0;
    q.tolerance=.1;
    const auto initial=module.solveTetraAdaptive(q,{},{},flux,{},{},tensor);
    const auto bound=initial.adaptiveHistory.back().indicator;
    const auto expected=std::sqrt(277.L/1814400);
    require(initial.adaptiveHistory.back().has_indicator&&static_cast<long double>(bound)>=expected&&
        std::abs(bound-expected)<1e-15L,"The affine anisotropic energy missed its independent exact moment.");
    q.max_refinements=4;
    q.tolerance=.001;
    const auto fine=module.solveTetraAdaptive(q,{},{},flux,{},{},tensor);
    require(fine.field.report.elements>1&&fine.adaptiveHistory.back().has_indicator&&
        fine.adaptiveHistory.back().indicator<bound,"Affine stiffness refinement failed to improve the weighted bound.");

    // Exact g=1+xy, q=g and tau=grad(g) cancel the lifted screened load.
    constexpr std::array<double,8> lift{0,0,0,1, 1,1,0,1};
    constexpr std::array<double,12> gradient{0,1,0,1,0,0, 1,0,0,0,1,0};
    q.tetra.base.reaction=3;
    const auto lifted=module.solveTetraAdaptive(q,{},{},gradient,lift,lift,tensor);
    require(lifted.adaptiveHistory.front().has_indicator&&lifted.adaptiveHistory.front().indicator==0&&
        std::all_of(lifted.correctionValues.begin(),lifted.correctionValues.end(),[](double x){return x==0;}),
        "The exact variable-coefficient lift failed to cancel the screened forcing.");

    auto bad=tensor;
    const auto rejects=[&]() {
        try {(void)module.solveTetraAdaptive(q,{},{},gradient,lift,lift,bad);}
        catch(const penta::fem::Error& failure){return failure.code==PENTA_NUMERIC_ARGUMENT;}
        return false;
    };
    bad[6]=-1;
    require(rejects(),"An affine tensor singular in a leading direction at a vertex was accepted.");
    bad=tensor;
    bad[3]=2;
    require(rejects(),"An indefinite tensor with positive diagonal entries was accepted.");
}

void testAffineNaturalFlux(const penta::fem::Module& module) {
    constexpr std::array<double,12> vertices{0,0,0,2,0,0,0,1,0,0,0,1};
    constexpr std::array<uint64_t,8> faces{1,3,4,21,2,3,4,23};
    constexpr std::array<uint64_t,1> fixed{21},neumann{23};
    constexpr std::array<double,1> outward{3};
    constexpr std::array<double,6> gradient{0,0,0,3,0,0};
    std::array<double,24> tensor{
        1,2,2,0,0,0,
        1,0,0,0,0,0,
        2,0,0,0,0,0,
        2,0,0,0,0,0};
    auto q=request();
    q.tetra.all_dirichlet=0;
    q.tetra.vertices=vertices.data();
    q.tetra.boundary_count=2;
    q.tetra.boundary_faces=faces.data();
    q.tetra.dirichlet_count=1;
    q.tetra.dirichlet_groups=fixed.data();
    q.tetra.neumann_count=1;
    q.tetra.neumann_groups=neumann.data();
    q.tetra.neumann_flux=outward.data();
    q.max_refinements=0;
    // u=3x, A_xx=1+x+2y+2z=3 on the oblique face with unit normal (1,2,2)/3.
    const auto solved=module.solveTetraAdaptive(q,{},{},gradient,{},{},tensor);
    require(solved.adaptiveHistory.front().has_indicator&&solved.adaptiveHistory.front().indicator<1e-10,
        "The oblique boundary did not certify the exact physical flux A*tau.");
    for(std::size_t i=0;i<solved.field.values.size();++i)
        require(std::abs(solved.field.values[i]-3*solved.field.coordinates[3*i])<1e-10,
            "The mixed affine solve missed its manufactured linear field.");
    tensor[12]=1;
    bool rejected=false;
    try {(void)module.solveTetraAdaptive(q,{},{},gradient,{},{},tensor);}
    catch(const penta::fem::Error& failure){rejected=failure.code==PENTA_NUMERIC_ARGUMENT;}
    require(rejected,"A variable physical flux on a constant Neumann face was accepted.");
}

void testPureNeumannGauge(const penta::fem::Module& module) {
    constexpr std::array<double,24> vertices{0,0,0,2,0,0,0,1,0,0,0,1,4,0,0,6,0,0,4,1,0,4,0,1};
    constexpr std::array<uint64_t,8> cells{1,2,3,4,5,6,7,8};
    constexpr std::array<uint64_t,16> faces{1,3,4,21,2,3,4,23,5,7,8,31,6,7,8,33};
    constexpr std::array<uint64_t,4> natural{21,23,31,33};
    constexpr std::array<double,4> outward{-3,1,-3,1},incompatible{-4,1,-2,1};
    constexpr std::array<double,6> gradient{0,0,0,3,0,0};
    auto q=request();
    q.tetra.all_dirichlet=0;
    q.tetra.vertex_count=8;
    q.tetra.element_count=2;
    q.tetra.vertices=vertices.data();
    q.tetra.tetrahedra=cells.data();
    q.tetra.boundary_count=4;
    q.tetra.boundary_faces=faces.data();
    q.tetra.neumann_count=4;
    q.tetra.neumann_groups=natural.data();
    q.tetra.neumann_flux=outward.data();
    q.max_refinements=0;
    const auto result=module.solveTetraAdaptive(q,{},{},gradient,{},{},{},true);
    require(result.field.report.essential_dofs==0&&result.adaptiveHistory.front().has_indicator&&
        result.adaptiveHistory.front().indicator<1e-10,
        "Compatible pure Neumann data did not certify with independent numerical gauges.");
    std::size_t pins=0;
    for(std::size_t i=0;i<result.field.values.size();++i) {
        const auto x=result.field.coordinates[3*i];
        const auto offset=x>=4?4.:0.;
        if(x==offset&&result.field.coordinates[3*i+1]==0&&result.field.coordinates[3*i+2]==0)
            pins+=result.field.values[i]==0;
        require(std::abs(result.field.values[i]-3*(x-offset))<1e-10,
            "The pure Neumann field differs from the prescribed gradient up to constants.");
    }
    require(pins==2,"The disconnected components did not retain independent exact zero pins.");
    constexpr std::array<double,24> tensor{1,2,3,0,0,.25};
    const auto anisotropic=module.solveTetraAdaptive(q,{},{},gradient,{},{},tensor,true);
    require(anisotropic.adaptiveHistory.front().has_indicator&&anisotropic.adaptiveHistory.front().indicator<1e-10,
        "Certified affine diffusion failed with pure Neumann gauge.");

    const auto rejected=[&](bool gauge) {
        try {(void)module.solveTetraAdaptive(q,{},{},gradient,{},{},{},gauge);}
        catch(const penta::fem::Error& failure){return failure.code==PENTA_NUMERIC_ARGUMENT;}
        return false;
    };
    require(rejected(false),"Pure Neumann Poisson ran without explicitly selecting a gauge.");
    q.tetra.neumann_flux=incompatible.data();
    require(rejected(true),"Globally cancelling but component-incompatible fluxes were accepted.");

    // The first component has a divergence-free tangential enrichment which
    // drives refinement without altering the physical flux on any face.
    constexpr std::array<double,48> enriched{
        0,0,0,3,0,0, 0,1,0,0,2,0, 1,1,0,0,-1,0, 0,2,0,0,-2,0,
        0,1,1,0,-4,4, 0,0,1,0,0,-2, 1,0,1,0,0,1, 0,0,2,0,0,2};
    q.tetra.vertex_count=4;
    q.tetra.element_count=1;
    q.tetra.boundary_count=2;
    q.tetra.neumann_count=2;
    q.tetra.neumann_flux=outward.data();
    q.max_refinements=1;
    const auto refined=module.solveTetraAdaptive(q,{},{},enriched,{},{},{},true);
    require(refined.adaptiveStatus==PENTA_FEM_ADAPTIVE_REFINEMENT_LIMIT&&
        refined.field.report.elements==2&&refined.adaptiveHistory.back().has_indicator,
        "The pure Neumann gauge did not retain the exact flux proof under bisection.");
}

void testDirectPhysicalFlux(const penta::fem::Module& module) {
    auto q=request();
    q.max_refinements=0;
    q.tolerance=.1;
    q.tetra.base.diffusion=2;
    // For this single tetrahedron the homogeneous P2 field is zero. The
    // moment of x^k is 1/((k+1)(k+2)(k+3)).
    constexpr std::array<double,6> direct{5,0,0,1,0,0};
    constexpr std::array<double,4> load{4,0,0,-5};
    const auto checkBound=[](const auto& result,long double expected) {
        const auto& witness=result.adaptiveHistory.front();
        require(witness.has_indicator&&static_cast<long double>(witness.indicator)>=expected&&
            std::abs(witness.indicator-expected)<1e-15L,
            "The direct physical-flux estimate missed its independent exact moment.");
    };
    checkBound(module.solveTetraAdaptive(q,{},{},direct,{},{},{},false,true,load),
        std::sqrt(1.L/3432));
    q.tetra.base.diffusion=1;
    constexpr std::array<double,24> tensor{1,1,1,0,0,0, 1,1,1,0,0,0};
    // J=x^5*e_x has no polynomial gradient witness for A=(1+x)I.
    // The inverse envelope on this tetrahedron is (1-x/2)I.
    checkBound(module.solveTetraAdaptive(q,{},{},direct,{},{},tensor,false,true,load),
        std::sqrt(1.L/1716-1.L/4368));

    constexpr std::array<double,24> coupledTensor{2,3,4,1,1,1};
    constexpr std::array<double,6> coupledFlux{0,0,0,1,2,3};
    // The determinant is 17 and J^T adj(A) J = 48; the volume is 1/6.
    checkBound(module.solveTetraAdaptive(q,{},{},coupledFlux,{},{},coupledTensor,false,true),
        std::sqrt(8.L/17));

    auto wrong=load;
    wrong.back()=std::nextafter(-5.0,0.0);
    bool rejected=false;
    try {(void)module.solveTetraAdaptive(q,{},{},direct,{},{},tensor,false,true,wrong);}
    catch(const penta::fem::Error& failure) {rejected=failure.code==PENTA_NUMERIC_ARGUMENT;}
    require(rejected,"An independently entered load differing by one binary64 step was accepted.");

    auto excessive=direct;
    excessive.front()=6;
    rejected=false;
    try {(void)module.solveTetraAdaptive(q,{},{},excessive,{},{},{},false,true);}
    catch(const penta::fem::Error& failure) {rejected=failure.code==PENTA_NUMERIC_ARGUMENT;}
    require(rejected,"A degree-six physical flux was accepted.");

    // The declared load is checked for u, before the exact trace is lifted.
    constexpr std::array<double,6> gradient{0,0,0,1,0,0};
    constexpr std::array<double,4> lift{1,0,0,1}, forcing{0,0,0,-1};
    const auto lifted=module.solveTetraAdaptive(q,{},{},gradient,{},lift,tensor,false,false,forcing);
    require(lifted.adaptiveHistory.front().has_indicator&&lifted.adaptiveHistory.front().indicator==0&&
        std::all_of(lifted.correctionValues.begin(),lifted.correctionValues.end(),[](double x){return x==0;}),
        "The explicit physical load was compared against the homogeneous correction load.");

    // d=2, u=3x and J=6 e_x. The oblique face has normal (1,2,2)/3.
    constexpr std::array<double,12> vertices{0,0,0,2,0,0,0,1,0,0,0,1};
    constexpr std::array<uint64_t,8> faces{1,3,4,21,2,3,4,23};
    constexpr std::array<uint64_t,1> fixed{21},natural{23};
    constexpr std::array<double,1> outward{2};
    constexpr std::array<double,6> constantFlux{0,0,0,6,0,0};
    q.tetra.base.diffusion=2;
    q.tetra.all_dirichlet=0;
    q.tetra.vertices=vertices.data();
    q.tetra.boundary_count=2;
    q.tetra.boundary_faces=faces.data();
    q.tetra.dirichlet_count=1;
    q.tetra.dirichlet_groups=fixed.data();
    q.tetra.neumann_count=1;
    q.tetra.neumann_groups=natural.data();
    q.tetra.neumann_flux=outward.data();
    const auto mixed=module.solveTetraAdaptive(q,{},{},constantFlux,{},{},{},false,true);
    require(mixed.adaptiveHistory.front().has_indicator&&mixed.adaptiveHistory.front().indicator<1e-10,
        "The mixed boundary compared the direct physical-flux witness using an extra diffusion factor.");

    constexpr std::array<double,1> zeroOutward{0};
    q.tetra.neumann_flux=zeroOutward.data();
    rejected=false;
    try {(void)module.solveTetraAdaptive(q,{},{},direct,{},{},{},false,true,load);}
    catch(const penta::fem::Error& failure) {rejected=failure.code==PENTA_NUMERIC_ARGUMENT;}
    require(rejected,"The boundary verifier ignored a degree-five term in the physical flux.");
}

void testQuadraticDiffusion(const penta::fem::Module& module) {
    auto q=request();
    q.max_refinements=0;
    q.tolerance=.1;
    std::array<double,60> coefficient{};
    for(unsigned axis=0;axis<3;++axis) {
        coefficient[axis]=1;
        coefficient[24+axis]=1;
    }
    constexpr std::array<double,6> direct{5,0,0,1,0,0};
    constexpr std::array<double,4> load{4,0,0,-5};
    const auto coarse=module.solveTetraAdaptive(q,{},{},direct,{},{},{},false,true,load,coefficient);
    const auto expected=std::sqrt(1.L/1716-1.L/5460);
    const auto& witness=coarse.adaptiveHistory.front();
    require(witness.has_indicator&&static_cast<long double>(witness.indicator)>=expected&&
        std::abs(witness.indicator-expected)<1e-15L,
        "The degree-two inverse envelope missed its independent exact moment.");

    auto invalid=coefficient;
    for(unsigned axis=0;axis<3;++axis) {
        invalid[6+axis]=-8;
        invalid[24+axis]=8;
    }
    // Both endpoint values are one, but the midpoint is negative.
    bool rejected=false;
    try {(void)module.solveTetraAdaptive(q,{},{},direct,{},{},{},false,true,load,invalid);}
    catch(const penta::fem::Error& failure) {rejected=failure.code==PENTA_NUMERIC_ARGUMENT;}
    require(rejected,"Quadratic diffusion checked only vertices and missed an indefinite cell interior.");

    q.max_refinements=1;
    q.tolerance=1e-9;
    const auto fine=module.solveTetraAdaptive(q,{},{},direct,{},{},{},false,true,load,coefficient);
    require(fine.field.report.elements==2&&fine.adaptiveHistory.back().has_indicator,
        "Bisection did not retain a certified quadratic diffusion envelope.");
    q.max_refinements=0;

    // Test a genuinely mixed-coordinate tensor on the oblique face. The
    // exact trace of A_xx there is five, and grad(u)=(3,0,0).
    constexpr std::array<double,12> vertices{0,0,0,2,0,0,0,1,0,0,0,1};
    constexpr std::array<uint64_t,8> faces{1,3,4,21,2,3,4,23};
    constexpr std::array<uint64_t,1> fixed{21},natural{23};
    constexpr std::array<double,1> outward{5};
    constexpr std::array<double,6> gradient{0,0,0,3,0,0};
    std::array<double,60> tensor{};
    tensor[0]=1;
    tensor[1]=2;
    tensor[2]=3;
    tensor[24]=1;
    tensor[30]=4;
    tensor[36]=4;
    tensor[42]=4;
    tensor[48]=4;
    tensor[54]=8;
    q.tetra.all_dirichlet=0;
    q.tetra.vertices=vertices.data();
    q.tetra.boundary_count=2;
    q.tetra.boundary_faces=faces.data();
    q.tetra.dirichlet_count=1;
    q.tetra.dirichlet_groups=fixed.data();
    q.tetra.neumann_count=1;
    q.tetra.neumann_groups=natural.data();
    q.tetra.neumann_flux=outward.data();
    const auto mixed=module.solveTetraAdaptive(q,{},{},gradient,{},{},{},false,false,{},tensor);
    require(mixed.adaptiveHistory.front().has_indicator&&mixed.adaptiveHistory.front().indicator<1e-10,
        "The quadratic tensor failed its exact oblique natural trace or P2 field.");

    // The natural square-root-free check must still see degree 3+2 terms.
    constexpr std::array<double,6> degreeThree{3,0,0,1,0,0};
    rejected=false;
    try {(void)module.solveTetraAdaptive(q,{},{},degreeThree,{},{},{},false,false,{},tensor);}
    catch(const penta::fem::Error& failure) {rejected=failure.code==PENTA_NUMERIC_ARGUMENT;}
    require(rejected,"A varying quadratic-diffusion physical flux was accepted on a constant Neumann face.");
}

void testLimits(const penta::fem::Module& module) {
    auto q=request();
    const std::array<double,6> zero{};
    const auto exact=module.solveTetraAdaptive(q,{},{},zero);
    require(exact.adaptiveStatus==PENTA_FEM_ADAPTIVE_TOLERANCE_REACHED&&
        exact.adaptiveHistory.size()==1&&exact.adaptiveHistory.front().has_indicator&&
        exact.adaptiveHistory.front().indicator==0,"Zero flux should certify a zero field exactly.");
    bool cancelled=false;
    try {(void)module.solveTetraAdaptive(q,std::make_shared<std::atomic_bool>(true),{},flux);}
    catch(const penta::fem::Error& failure) {cancelled=failure.code==PENTA_NUMERIC_CANCELLED;}
    require(cancelled,"Certified P2 FEM did not propagate cancellation.");

    const std::array<double,6> unsupported{1,2,1,1,0,0};
    bool invalid=false;
    try {(void)module.solveTetraAdaptive(q,{},{},unsupported);}
    catch(const penta::fem::Error& failure) {invalid=failure.code==PENTA_NUMERIC_ARGUMENT;}
    require(invalid,"Certified P2 FEM accepted a polynomial outside the supported degree.");

    q.tetra.base.max_work=1;
    bool limited=false;
    try {(void)module.solveTetraAdaptive(q,{},{},flux);}
    catch(const penta::fem::Error& failure) {limited=failure.code==PENTA_FEM_TETRA_RESOURCE;}
    require(limited,"Certified P2 FEM did not enforce its work allowance.");
}

void testCubicAffineReactionAndRt0(const penta::fem::Module& module) {
    const std::array<double,4> reaction{1,1,0,0};
    const std::array<double,8> load{0,0,0,1,1,0,0,1};
    const std::array<double,6> zeroFlux{};
    auto q=request();
    q.tetra.base.order=3;
    q.max_refinements=0;
    q.tolerance=1;
    const auto initial=module.solveTetraAdaptive(q,{},{},zeroFlux,{},{},{},false,true,load,{},reaction);
    const auto bound=initial.adaptiveHistory.back().indicator;
    const auto expected=std::sqrt(9.L/40);
    require(initial.field.report.dofs==20&&initial.field.report.essential_dofs==20&&
            bound>=expected&&std::abs(bound-expected)<1e-15L,
        "Cubic tetrahedral nodes or exact affine reaction weights miss the analytic bound.");

    q.tetra.all_dirichlet=0;
    q.tolerance=1e-8;
    const auto natural=module.solveTetraAdaptive(q,{},{},zeroFlux,{},{},{},false,true,load,{},reaction);
    require(natural.adaptiveHistory.back().has_indicator&&natural.adaptiveHistory.back().indicator<1e-8&&
            std::all_of(natural.field.values.begin(),natural.field.values.end(),
                        [](double value){return std::abs(value-1)<1e-8;}),
        "A positive affine reaction should support pure Neumann screening without a pressure gauge.");

    const std::array<double,15> sharedMesh{0,0,0,1,0,0,0,1,0,0,0,1,-1,0,0};
    const std::array<uint64_t,8> sharedCells{1,2,3,4,1,5,3,4};
    const std::array<double,4> positiveReaction{2,.5,0,0};
    const std::array<double,12> vectorWitness{2,0,0,1,0,0,0,0,0,.25,0,0};
    q=request();
    q.tetra.base.order=3;
    q.tetra.vertices=sharedMesh.data();
    q.tetra.vertex_count=5;
    q.tetra.tetrahedra=sharedCells.data();
    q.tetra.element_count=2;
    q.tetra.boundary_faces=nullptr;
    q.tetra.boundary_count=0;
    q.max_refinements=0;
    q.tolerance=10;
    const auto projected=module.solveTetraAdaptive(q,{},{},vectorWitness,{},{},{},false,true,load,{},
                                                  positiveReaction,true);
    require(projected.field.report.dofs==30&&projected.field.report.essential_dofs==29&&
            projected.adaptiveHistory.back().has_indicator&&projected.rt0Coefficients.size()==8,
        "Cubic neighbouring tetrahedra must share their edge and face degrees of freedom.");
    for(unsigned i:{0u,4u}) {
        require(projected.rt0Coefficients[i]==.25&&projected.rt0Coefficients[i+1]==0&&
                projected.rt0Coefficients[i+2]==0,"RT0 shared-face normal flux or tangential coordinate is incorrect.");
    }
    require(std::abs(projected.rt0Coefficients[3]-1./6)<1e-15&&
            std::abs(projected.rt0Coefficients[7]+1./6)<1e-15,
        "RT0 cell divergence disagrees with its independent face-integrated balance.");

    q.max_refinements=1;
    q.tolerance=1e-12;
    const auto refined=module.solveTetraAdaptive(q,{},{},vectorWitness,{},{},{},false,true,load,{},
                                                positiveReaction,true);
    require(refined.field.report.elements>2&&refined.adaptiveHistory.size()==2&&
        refined.rt0Coefficients.size()==4*refined.field.report.elements&&refined.adaptiveHistory.back().has_indicator,
        "Cubic RT0 certificate data must follow the accepted adaptive mesh.");

    const std::array<double,4> invalid{.25,1,0,0};
    bool rejected=false;
    try { (void)module.solveTetraAdaptive(q,{},{},zeroFlux,{},{},{},false,true,load,{},invalid); }
    catch(const penta::fem::Error& error){rejected=error.code==PENTA_NUMERIC_ARGUMENT;}
    require(rejected,"An affine reaction with a negative exact vertex value was accepted.");
}

void testPositiveRobin(const penta::fem::Module& module) {
    auto q=request();
    q.tetra.all_dirichlet=0;
    q.tetra.base.order=3;
    q.tetra.base.dirichlet_constant=1;
    q.max_refinements=0;
    q.tolerance=1;
    const std::array<uint64_t,16> robinTags{1,2,3,72,1,2,4,71,1,3,4,71,2,3,4,73};
    const std::array<uint64_t,2> essential{71,73};
    q.tetra.boundary_faces=robinTags.data();
    q.tetra.dirichlet_groups=essential.data();
    q.tetra.dirichlet_count=2;
    const std::array<double,4> reaction{1,1,0,0};
    const std::array<double,8> load{0,0,0,1,1,0,0,1};
    const std::array<double,6> witness{0,0,0,0,0,1};
    std::array<double,3> robin{72,2,2};
    const auto evaluate=[&] {
        return module.solveTetraAdaptive(q,{},{},witness,{},{},{},false,true,load,{},reaction,false,robin);
    };
    const auto result=evaluate();
    const auto& level=result.adaptiveHistory.back();
    // u=1 is exact. The unit physical flux contributes 1/6 over the
    // tetrahedron and 1/4 through the Robin area of 1/2.
    require(level.has_indicator&&std::abs(level.indicator-std::sqrt(5./12))<1e-9&&
            std::all_of(result.field.values.begin(),result.field.values.end(),
                       [](double value){return std::abs(value-1)<1e-9;}),
        "The cubic Robin solve or independently integrated boundary residual is incorrect.");
    q.max_refinements=1;
    q.tolerance=.01;
    const auto refined=evaluate();
    require(refined.adaptiveHistory.size()==2&&refined.field.report.elements>1&&
            refined.adaptiveHistory.back().has_indicator&&
            std::abs(refined.adaptiveHistory.back().indicator-std::sqrt(5./12))<1e-9,
        "Refinement did not preserve the independently integrated Robin energy bound.");
    q.max_refinements=0;
    robin[1]=0;
    auto rejected=[&] {
        try { (void)evaluate(); }
        catch(const penta::fem::Error& error){return error.code==PENTA_NUMERIC_ARGUMENT;}
        return false;
    };
    require(rejected(),"A zero Robin coefficient must not be used as a reciprocal weight.");
    robin={73,2,2};
    q.tetra.dirichlet_count=1;
    require(rejected(),"A sloping Robin face cannot use the exact axis-aligned trace contract.");
}

int nonzeroShearedFlux(void*,double,double,double,double* value,char*,uint64_t) {
    *value=0;
    return 0;
}

int constantVolumeSource(void*,double,double,double,double* value,char*,uint64_t) {
    *value=6;
    return 0;
}

void testDarcyMixedFiniteElements(const penta::fem::Module& module) {
    const std::array<double,15> sheared{0,0,0,1,0,0,0,1,0,1,0,1,-1,0,-1};
    const std::array<uint64_t,8> cells{1,2,3,4,1,2,3,5};
    const std::array<uint64_t,16> boundary{1,3,4,81,1,3,5,81,2,3,4,82,2,3,5,83};
    const std::array<uint64_t,1> dirichlet{81};
    const std::array<uint64_t,2> neumann{82,83};
    const std::array<double,2> fluxValues{1/std::sqrt(2.),3/std::sqrt(6.)};
    auto q=request().tetra;
    q.base.order=1;
    q.base.forcing=nonzeroShearedFlux;
    q.vertex_count=5;
    q.element_count=2;
    q.vertices=sheared.data();
    q.tetrahedra=cells.data();
    q.boundary_count=4;
    q.boundary_faces=boundary.data();
    q.all_dirichlet=0;
    q.dirichlet_count=1;
    q.dirichlet_groups=dirichlet.data();
    q.neumann_count=2;
    q.neumann_groups=neumann.data();
    q.neumann_flux=fluxValues.data();
    const auto mixed=module.solveTetraVolume(q,{},{},true);
    const auto near=[](double a,double b){return std::abs(a-b)<3e-13;};
    require(mixed.field.report.converged&&mixed.field.report.dofs==2&&mixed.faceFlux.size()==7&&
            mixed.rt0Coefficients.size()==8&&mixed.cellBalance.size()==2,
        "RT0/P0 Darcy solve returned incorrect field dimensions, or failed to converge.");
    require(mixed.faceVertices[0]==1&&mixed.faceVertices[1]==2&&mixed.faceVertices[2]==3&&near(mixed.faceFlux[0],-.5),
        "The sheared mesh must share one nonzero, globally oriented interior face moment.");
    for(unsigned cell=0;cell<2;++cell) {
        const auto* flux=mixed.rt0Coefficients.data()+4*cell;
        require(near(mixed.field.values[cell],-.25)&&near(flux[0],1)&&near(flux[1],0)&&
                near(flux[2],-1)&&near(flux[3],0)&&near(mixed.cellBalance[cell],0),
            "The mixed method missed analytic constant flux, cell-mean pressure or cellwise conservation.");
    }
    q.dirichlet_count=0;
    q.dirichlet_groups=nullptr;
    bool refused=false;
    try{(void)module.solveTetraVolume(q,{},{},true);}
    catch(const penta::fem::Error& error){refused=error.code==PENTA_NUMERIC_ARGUMENT;}
    require(refused,"A pure-flux mixed Darcy problem without pressure gauge must be refused.");

    q=request().tetra;
    q.base.order=1;
    q.base.forcing=constantVolumeSource;
    const auto driven=module.solveTetraVolume(q,{},{},true);
    require(driven.field.report.converged&&near(driven.rt0Coefficients[3],2)&&near(driven.cellBalance[0],0),
        "RT0 divergence must balance the nonzero source integral with the correct sign.");
}

} // namespace

int main(int argc,char** argv) {
    try {
        const penta::fem::Module module(argc>1?argv[1]:"");
        testEnergyCoverage(module);
        testConformity(module);
        testScreenedEnergyCoverage(module);
        testQuadraticTrace(module);
        testMixedNaturalFlux(module);
        testAffineDiffusion(module);
        testAffineNaturalFlux(module);
        testPureNeumannGauge(module);
        testDirectPhysicalFlux(module);
        testQuadraticDiffusion(module);
        testLimits(module);
        testCubicAffineReactionAndRt0(module);
        testDarcyMixedFiniteElements(module);
        testPositiveRobin(module);
        std::cout<<"Certified tetrahedral FEM passed.\n";
        return 0;
    } catch(const std::exception& failure) {
        std::cerr<<failure.what()<<'\n';
        return 1;
    }
}
