#include "penta/mp.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <string>

namespace {
using namespace penta::mp;

void expect(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void close(double actual, double expected) {
    if (!(std::abs(actual-expected) <= 1e-8*(1+std::abs(expected))))
        throw std::runtime_error("Expected " + std::to_string(expected) + ", got " + std::to_string(actual));
}

void rejects(const Problem& problem, const std::string& expected, const Check& check = {}) {
    try { solveStationary(problem,check); }
    catch (const std::runtime_error& e) {
        if (std::string(e.what()).find(expected) != std::string::npos) return;
        throw std::runtime_error("Expected diagnostic '" + expected + "', got '" + e.what() + "'.");
    }
    throw std::runtime_error("Expected rejection for " + expected);
}

Tensor isotropic(double k) { return {k,0,0, 0,k,0, 0,0,k}; }

// Two unit squares or cubes joined at x=1. The coordinate permutations
// generate all simplices along the body diagonal, in mixed orientations.
Problem slabs(int d) {
    Problem p;
    auto& mesh = p.mesh;
    mesh.dimension = d;
    for (int z=0; z<d-1; ++z) for (int y=0; y<2; ++y) for (int x=0; x<3; ++x)
        mesh.vertices.push_back({double(x),double(y),double(z)});
    for (std::size_t i=0; i<2; ++i) {
        std::array<int,3> axes{0,1,2};
        const int stride[] = {1,3,6};
        do {
            Cell cell;
            cell.tag = int(i+1);
            cell.nodes[0] = i;
            for (int j=0; j<d; ++j) cell.nodes[j+1] = cell.nodes[j]+stride[axes[j]];
            mesh.cells.push_back(cell);
            p.conductivity.push_back(isotropic(i ? 4 : 2));
            p.source.push_back(0);
            for (int j=0; j<=d; ++j) {
                Facet face;
                int n = 0;
                for (int k=0; k<=d; ++k) if (k!=j) face.nodes[n++] = cell.nodes[k];
                auto on = [&](int axis, int coord) {
                    for (int k=0; k<d; ++k)
                        if (mesh.vertices[face.nodes[k]][axis]!=coord) return false;
                    return true;
                };
                if (on(0,1) && i==0) mesh.interfaces.push_back(face);
                face.tag = on(0,0)?1 : on(0,2)?2 : on(1,0)?3 : on(1,1)?4 : 0;
                if (face.tag) mesh.boundary.push_back(face);
            }
        } while (std::next_permutation(axes.begin(),axes.begin()+d));
    }
    return p;
}

std::vector<std::size_t> side(const Problem& p, int tag) {
    std::vector<std::size_t> faces;
    for (std::size_t i=0; i<p.mesh.boundary.size(); ++i)
        if (p.mesh.boundary[i].tag==tag) faces.push_back(i);
    return faces;
}

void ends(Problem& p, double left = 10, double right = 1) {
    p.boundaries = {{BoundaryType::Fixed,side(p,1),{},left},
                    {BoundaryType::Fixed,side(p,2),{},right}};
}

void contact(Problem& p, double h) {
    std::vector<std::size_t> faces(p.mesh.interfaces.size());
    std::iota(faces.begin(),faces.end(),0);
    p.contacts.push_back({faces,h});
}

void twoMaterials(int d, bool split, bool periodic) {
    auto p = slabs(d);
    ends(p);
    if (split) contact(p,4);
    if (periodic) {
        auto paired = side(p,4);
        std::reverse(paired.begin(),paired.end());
        p.boundaries.push_back({BoundaryType::Periodic,side(p,3),paired});
    }
    // q = (10-1)/(1/2 + R_contact + 1/4).
    const double q = split ? 9 : 12;
    const auto s = solveStationary(p);
    expect(s.values.size()==p.mesh.vertices.size()+(split ? (d==2 ? 2 : 4) : 0), "Incorrect trace count.");
    close(s.measure,2);
    close(s.residual,0);
    close(s.balance,0);
    for (std::size_t i=0; i<s.cells.size(); ++i) {
        close(s.flux[i][0],q);
        close(s.flux[i][1],0);
        close(s.flux[i][2],0);
        for (int j=0; j<=d; ++j) {
            auto id = s.cells[i].nodes[j];
            expect(s.points[id]==p.mesh.vertices[p.mesh.cells[i].nodes[j]], "Altered physical point.");
            const double x = s.points[id][0];
            close(s.values[id],s.cells[i].tag==1 ? 10-q*x/2 : 1+q*(2-x)/4);
        }
    }
    double left = 0, right = 0;
    for (std::size_t i=0; i<s.reactions.size(); ++i) {
        if (s.points[i][0]==0) left += s.reactions[i];
        else if (s.points[i][0]==2) right += s.reactions[i];
        else close(s.reactions[i],0);
    }
    close(left,q);
    close(right,-q);
}

void mixed(int d) {
    auto p = slabs(d);
    // u=10-x, q=(2,1,0). Robin alone anchors these flux conditions.
    for (auto& k : p.conductivity) k = {2,1,0, 1,3,0, 0,0,1};
    p.boundaries = {{BoundaryType::Flux,side(p,1),{},2},
                    {BoundaryType::Robin,side(p,2),{},7,2},
                    {BoundaryType::Flux,side(p,3),{},1},
                    {BoundaryType::Flux,side(p,4),{},-1}};
    const auto s = solveStationary(p);
    close(s.balance,0);
    close(s.residual,0);
    for (std::size_t i=0; i<s.values.size(); ++i) close(s.values[i],10-s.points[i][0]);
    for (auto q : s.flux) { close(q[0],2); close(q[1],1); close(q[2],0); }
    p.limits.maxIterations = 1;
    rejects(p,"iteration limit");

    // Here q_y=1 crosses the periodic seam. Treating either side as an
    // insulated wall instead would change the potential and the flux.
    p.limits.maxIterations = 5000;
    ends(p,10,8);
    p.boundaries.push_back({BoundaryType::Periodic,side(p,3),side(p,4)});
    const auto paired = solveStationary(p);
    for (std::size_t i=0; i<paired.values.size(); ++i)
        close(paired.values[i],10-paired.points[i][0]);
    for (auto q : paired.flux) { close(q[0],2); close(q[1],1); close(q[2],0); }
    close(paired.balance,0);
}

void source() {
    auto p = slabs(2);
    ends(p,0,0);
    p.thickness = 0.5;
    for (auto& k : p.conductivity) k = isotropic(1);
    for (auto& f : p.source) f = 2;
    const auto s = solveStationary(p);
    close(s.measure,1);
    close(s.balance,0);
    close(std::accumulate(s.reactions.begin(),s.reactions.end(),0.0),-2);
    for (std::size_t i=0; i<s.values.size(); ++i)
        close(s.values[i],s.points[i][0]==1 ? 1 : 0);
}

void hostFields() {
    Component component;
    component.name="block";
    component.mesh=slabs(3).mesh;
    component.selections={{"all",Entity::Region,{},{}},{"left",Entity::Boundary,{1},{}},
                          {"right",Entity::Boundary,{2},{}}};
    component.materials={{"solid","all",{{"conductivity",{{3},"S/m"}}}}};
    component.fields={{"v","electric","V",FieldType::Algebra,4,"H",Entity::Region,{},{1,2,3,4}}};
    component.conditions={{"v","left","fixed",{{2,4,6,8},"V"},{},{}},
                          {"v","right","fixed",{{0},"V"},{},{}}};
    Model m{"host",{component}};
    Study s{"block","v",{}};
    for (auto kind : {FieldType::Algebra, FieldType::Vector, FieldType::Tensor}) {
        auto& f=m.components[0].fields[0];
        f.type=kind;
        f.algebra=kind==FieldType::Algebra?"H":"";
        const auto result=solve(m,s);
        expect(result.size()==4,"Expected four independent coordinates");
        for (int k=0;k<4;++k) {
            const auto& r=result[k];
            expect(r.iterations==0,"Exact initial estimate should pass without iterations");
            for (std::size_t i=0;i<r.points.size();++i)
                close(r.values[i],(k+1)*(2-r.points[i][0]));
            for (const auto& flux:r.flux) close(flux[0],3*(k+1));
            close(r.balance,0);
        }
    }
    s.limits.maxDofs=40;
    try { solve(m,s); }
    catch (const std::length_error&) { return; }
    throw std::runtime_error("Missing combined field limit");
}

void failures() {
    auto p = slabs(2);
    rejects(p,"Unanchored");
    ends(p);
    contact(p,0);
    const auto separate = solveStationary(p);
    for (auto q : separate.flux) close(q[0],0);
    p.boundaries.pop_back();
    rejects(p,"Unanchored");
    ends(p);
    p.limits.maxDofs = 6;
    rejects(p,"DOF limit");
    p.contacts.clear();
    const auto good = p;
    p.boundaries.push_back({BoundaryType::Fixed,side(p,3),{},3});
    rejects(p,"Conflicting");
    p = good;
    p.boundaries.push_back({BoundaryType::Periodic,side(p,3),side(p,4)});
    p.mesh.vertices[4][0] += 0.25;
    rejects(p,"Periodic");
    p = good;
    p.boundaries.push_back({BoundaryType::Periodic,side(p,3),side(p,4)});
    p.boundaries[0].type = BoundaryType::Flux;
    p.boundaries[1].type = BoundaryType::Flux;
    rejects(p,"Unanchored");
    p = good;
    p.mesh.cells[0].nodes[0] = 999;
    rejects(p,"index");
    p = good;
    p.mesh.cells[0].nodes[0] = p.mesh.cells[0].nodes[1];
    rejects(p,"Degenerate");
    p = good;
    p.mesh.cells[1] = p.mesh.cells[0];
    rejects(p,"Duplicate cells");
    p = good;
    p.conductivity[0][1] = 0.5;
    rejects(p,"symmetric");
    p.conductivity[0][1] = p.conductivity[0][3] = 3;
    rejects(p,"positive definite");
    p = good;
    p.source[1] = std::numeric_limits<double>::quiet_NaN();
    rejects(p,"Nonfinite");
    p = good;
    p.limits.maxBytes = 1;
    rejects(p,"memory limit");
    int calls = 0;
    rejects(good,"cancelled",[&] { if (++calls==5) throw std::runtime_error("cancelled"); });
}
} // namespace

int main() {
    try {
        for (int d : {2,3}) {
            for (bool split : {false,true})
                for (bool periodic : {false,true}) twoMaterials(d,split,periodic);
            mixed(d);
        }
        hostFields();
        source();
        failures();
        std::cout << "Stationary multiphysics FEM checks passed.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
