#include "penta/domain.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Id = std::size_t;
int checks=0;

void require(bool ok,const char* diagnostic) {
    ++checks;
    if (!ok) throw std::runtime_error(diagnostic);
}

void close(double x,double y) {
    require(std::abs(x-y)<=2e-13*(1+std::abs(y)),"Domain measure or gradient mismatch.");
}

void rejects(auto fn) {
    try { fn(); }
    catch (const std::invalid_argument&) { ++checks; return; }
    throw std::runtime_error("Expected invalid domain rejection.");
}

Mesh square() {
    return {2,{{0,0},{1,0},{1,1},{0,1}},{{{0,1,2},3},{{3,2,0},2}},
            {{{0,1},1},{{1,2},2},{{2,3},3},{{3,0},4}},{{{2,0},7}}};
}

Mesh pair() {
    return {3,{{0,0,0},{1,0,0},{0,1,0},{0,0,1},{1,1,1}},
            {{{0,1,2,3},7},{{3,1,4,2},8}},{{{0,1,2},1}},{{{1,3,2},9}}};
}

// Duality and partition of unity hold on each simplex, also when embedded.
void gradients(const Domain& d) {
    for (const auto& e : d.elements) {
        const auto& base = d.points.at(e.cell.nodes[0]);
        Point sum{};
        for (int i=0; i<d.corners; ++i) {
            for (int j=0; j<3; ++j) sum[j] += e.gradients[i][j];
            for (int k=1; k<d.corners; ++k) {
                const auto& end = d.points.at(e.cell.nodes[k]);
                double delta=0;
                for (int j=0; j<3; ++j) delta += (end[j]-base[j])*e.gradients[i][j];
                close(delta,(i==k ? 1 : 0)-(i==0 ? 1 : 0));
            }
        }
        for (double x : sum) close(x,0);
    }
    close(std::accumulate(d.weights.begin(),d.weights.end(),0.),d.measure);
    for (Id k=0; k<d.vertices.size(); ++k) require(d.local.at(d.vertices[k])==k,"Broken inverse point map.");
    for (Id k=0; k<d.elements.size(); ++k) require(d.elementOf.at(d.elements[k].parent)==k,"Broken inverse cell map.");
}

void planar() {
    auto mesh=square();
    const auto upper=buildDomain(mesh,Entity::Region,std::array<Id,1>{1},0.25);
    require(upper.location==Entity::Region && upper.dimension==2 && upper.corners==3,"Expected 2D region.");
    require(upper.elements.size()==1 && upper.elements[0].cell.tag==2,"Lost material identity.");
    require(upper.elements[0].owners==std::array<Id,2>{1,noDomainIndex},"Bad parent cell.");
    require(upper.vertices==std::vector<Id>{3,2,0} && upper.local[1]==noDomainIndex,"Bad upper point ordering.");
    require(upper.elementOf[0]==noDomainIndex,"Missing inverse cell sentinel.");
    close(upper.measure,0.125);
    gradients(upper);

    const auto plate=buildDomain(mesh,Entity::Region,std::array<Id,2>{1,0},0.25);
    close(plate.measure,0.25);
    close(plate.weights.at(plate.local.at(0)),1./12);
    close(plate.weights.at(plate.local.at(1)),1./24);
    require(plate.elements[0].parent==1 && plate.elements[1].parent==0,"Lost requested order.");
    gradients(plate);

    // Nonzero padding must not influence IDs, orientation, or measures.
    mesh.interfaces[0].nodes[2]=999;
    mesh.cells[0].nodes[3]=999;
    const auto seam=buildDomain(mesh,Entity::Interface,{},0.25);
    close(seam.measure,std::sqrt(2.)/4);
    require(seam.corners==2 && seam.vertices==std::vector<Id>{2,0},"Bad seam connectivity.");
    require(seam.elements[0].owners==std::array<Id,2>{0,1},"Expected two owners.");
    require(seam.elements[0].cell.tag==7,"Lost interface tag.");
    close(seam.elements[0].gradients[1][0],-0.5);
    close(seam.elements[0].gradients[1][1],-0.5);
    gradients(seam);

    const auto outside=buildDomain(mesh,Entity::Boundary,std::array<Id,2>{3,1},0.25);
    close(outside.measure,0.5);
    require(outside.elements[0].owners==std::array<Id,2>{1,noDomainIndex},"Bad exterior owner.");
    require(outside.elements[1].owners==std::array<Id,2>{0,noDomainIndex},"Bad exterior owner.");
    gradients(outside);
}

void solid() {
    auto mesh=pair();
    auto& corners=mesh.cells[0].nodes;
    do {
        const auto v=buildDomain(mesh,Entity::Region);
        close(v.measure,0.5);
        close(v.elements[0].measure,1./6);
        close(v.elements[1].measure,1./3);
        gradients(v);
    } while (std::next_permutation(corners.begin(),corners.end()));

    auto& face=mesh.interfaces[0].nodes;
    std::sort(face.begin(),face.end());
    do {
        const auto skin=buildDomain(mesh,Entity::Interface);
        close(skin.measure,std::sqrt(3.)/2);
        require(skin.elements[0].owners==std::array<Id,2>{0,1},"Bad tetrahedral interface owners.");
        for (int k=0; k<3; ++k) {
            const auto& g=skin.elements[0].gradients[k];
            close(g[0]+g[1]+g[2],0); // tilted plane x+y+z=1
        }
        gradients(skin);
    } while (std::next_permutation(face.begin(),face.end()));

    const auto base=buildDomain(mesh,Entity::Boundary);
    close(base.measure,0.5);
    gradients(base);

    for (auto& p:mesh.vertices) for (double& x:p) x*=1e-6;
    const auto micro=buildDomain(mesh,Entity::Region);
    close(micro.measure*1e18,0.5);
    const auto film=buildDomain(mesh,Entity::Interface);
    close(film.measure*1e12,std::sqrt(3.)/2);
}

void failures() {
    const auto v=pair();
    rejects([&]{ buildDomain(v,Entity::Vertex); });
    rejects([&]{ buildDomain(v,Entity::Region,std::array<Id,1>{2}); });
    rejects([&]{ buildDomain(v,Entity::Region,std::array<Id,2>{0,0}); });
    rejects([&]{ buildDomain(v,Entity::Boundary,{},2); });
    rejects([&]{ buildDomain(square(),Entity::Boundary,{},0); });
    rejects([&]{ buildDomain(square(),Entity::Interface,{},std::numeric_limits<double>::infinity()); });
    auto bad=v;
    bad.interfaces.clear();
    rejects([&]{ buildDomain(bad,Entity::Interface); });
    bad=v;
    bad.boundary[0]=bad.interfaces[0];
    rejects([&]{ buildDomain(bad,Entity::Boundary); });
    bad=v;
    bad.interfaces.push_back({{2,3,1},10});
    rejects([&]{ buildDomain(bad,Entity::Interface); });
    bad=v;
    bad.vertices[4]={0.2,0.2,0.2}; // two overlapping owners on the same side
    rejects([&]{ buildDomain(bad,Entity::Interface); });
    bad=v;
    bad.cells.push_back(bad.cells[1]);
    rejects([&]{ buildDomain(bad,Entity::Region); });
    bad=v;
    for (auto& p:bad.vertices) for (double& x:p) x*=1e-150;
    rejects([&]{ buildDomain(bad,Entity::Region); });
    struct Cancel {};
    try { buildDomain(v,Entity::Interface,{},1,[]{throw Cancel{};}); }
    catch (const Cancel&) { ++checks; return; }
    throw std::runtime_error("Cancellation was lost.");
}
} // namespace

int main() {
    try {
        planar();
        solid();
        failures();
        std::cout<<checks<<" domain checks passed.\n";
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
