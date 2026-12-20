#include "penta/refinement.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Id=std::size_t;
using Face=std::array<Id,3>;
int checks=0;

void expect(bool ok,const char* reason) {
    ++checks;
    if (!ok) throw std::runtime_error(reason);
}
template<class Type>
void rejects(auto fn) {
    try { fn(); }
    catch (const Type&) { ++checks; return; }
    throw std::runtime_error("Expected refinement failure.");
}

Point diff(Point a,const Point& b) {
    for (Id i=0;i<3;++i) a[i]-=b[i];
    return a;
}
Point cross(const Point& a,const Point& b) {
    return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
}
double dot(const Point& a,const Point& b) {
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}
double determinant(const Mesh& m,const Cell& c) {
    const auto& nodes=c.nodes;
    const auto p=m.vertices[nodes[0]];
    const auto a=diff(m.vertices[nodes[1]],p);
    const auto b=diff(m.vertices[nodes[2]],p);
    return m.dimension==2?cross(a,b)[2]:dot(cross(a,b),diff(m.vertices[nodes[3]],p));
}
Point oriented(const Mesh& m,const Facet& f) {
    const auto x=m.vertices[f.nodes[0]];
    const auto a=diff(m.vertices[f.nodes[1]],x);
    return m.dimension==2?a:cross(a,diff(m.vertices[f.nodes[2]],x));
}
Face key(Face f) {
    std::sort(f.begin(),f.end());
    return f;
}
std::map<Face,int> owners(const Mesh& m) {
    std::map<Face,int> count;
    for (const auto& c:m.cells) for (int i=0;i<=m.dimension;++i) {
        Face f{};
        int j=0;
        for (int k=0;k<=m.dimension;++k) if (k!=i) f[j++]=c.nodes[k];
        ++count[key(f)];
    }
    return count;
}

// Six tetrahedra per cube. Tag every exterior and shared face, including
// otherwise invisible faces within a single material.
Mesh block() {
    Mesh mesh;
    mesh.dimension=3;
    for (int k=0;k<3;++k) for (int j=0;j<3;++j) for (int i=0;i<3;++i)
        mesh.vertices.push_back({i*0.9,j*1.2,k*0.7});
    for (Id k=0;k<2;++k) for (Id j=0;j<2;++j) for (Id i=0;i<2;++i) {
        const Id p=i+3*j+9*k;
        std::array<Id,3> s{1,3,9};
        do {
            mesh.cells.push_back({{p,p+s[0],p+s[0]+s[1],p+13},int(i)+1});
        } while (std::next_permutation(s.begin(),s.end()));
    }
    int tag=1;
    for (const auto& [face,n]:owners(mesh)) {
        auto f=face;
        if (tag%2) std::swap(f[0],f[1]);
        (n==1?mesh.boundary:mesh.interfaces).push_back({f,tag++});
    }
    return mesh;
}

void inspect(const Mesh& coarse,const Refinement& r) {
    const auto& fine=r.mesh;
    expect(fine.dimension==coarse.dimension && fine.vertices.size()==r.parents.size() &&
           fine.cells.size()==r.cellParents.size(),"Invalid refinement shapes.");
    std::set<std::array<Id,2>> parents;
    for (Id i=0;i<fine.vertices.size();++i) {
        const auto [a,b]=r.parents[i];
        expect(a<=b && b<coarse.vertices.size() && parents.insert(r.parents[i]).second,
               "Vertex parent mapping must be unique.");
        if (i<coarse.vertices.size()) expect(a==i && b==i,"Original ID changed.");
        for (int j=0;j<fine.dimension;++j)
            expect(fine.vertices[i][j]==std::midpoint(coarse.vertices[a][j],coarse.vertices[b][j]),
                   "Incorrect midpoint.");
    }
    std::vector<double> portion(coarse.cells.size());
    for (Id i=0;i<fine.cells.size();++i) {
        const auto p=r.cellParents[i];
        const auto& c=fine.cells[i];
        expect(p<coarse.cells.size() && c.tag==coarse.cells[p].tag,"Cell lost its physical group.");
        const auto ratio=determinant(fine,c)/determinant(coarse,coarse.cells[p]);
        expect(ratio>0 && ratio<=1,"Inverted or degenerate cell.");
        portion[p]+=ratio;
    }
    for (double sum:portion) expect(std::abs(sum-1)<1e-12,"Partition lost volume.");
    auto incidence=owners(fine);
    const auto facets=[&](const auto& old,const auto& rows,const auto& map,int count) {
        expect(rows.size()==map.size(),"Facet map length.");
        std::vector<double> total(old.size());
        for (Id i=0;i<rows.size();++i) {
            const Id p=map[i];
            const auto& f=rows[i];
            expect(p<old.size() && f.tag==old[p].tag,"Facet lost its group.");
            const auto u=oriented(coarse,old[p]),v=oriented(fine,f);
            expect(dot(u,v)>0,"Facet orientation changed.");
            total[p]+=dot(u,v)/dot(u,u);
            auto& n=incidence[key(f.nodes)];
            expect(n==count,"Broken incidence on a tagged facet.");
            n=0;
        }
        for (double sum:total) expect(std::abs(sum-1)<1e-12,"Facet measure changed.");
    };
    facets(coarse.boundary,fine.boundary,r.boundaryParents,1);
    facets(coarse.interfaces,fine.interfaces,r.interfaceParents,2);
    for (const auto& entry:incidence)
        expect(entry.second==0 || entry.second==2,"Hanging face or untagged crack.");
}

Mesh square() {
    return {2,{{0,0},{2,0},{2,1},{0,1}},{{{0,1,2},2},{{3,2,0},4}},
            {{{1,0},1},{{1,2},2},{{3,2},3},{{0,3},4}},{{{2,0},5}}};
}

void triangles() {
    Mesh mesh=square();
    const auto local=refineMesh(mesh,std::array<Id,1>{0});
    inspect(mesh,local);
    expect(local.mesh.cells.size()==6 && local.mesh.vertices.size()==7,"Wrong green closure.");
    expect(local.mesh.interfaces.size()==2 && local.mesh.boundary.size()==6,"Edge split counts.");
    for (int level=0;level<3;++level) {
        auto all=refineMesh(mesh);
        inspect(mesh,all);
        expect(all.mesh.cells.size()==4*mesh.cells.size(),"Uniform triangle count.");
        mesh=std::move(all.mesh);
    }
}

void tetrahedra() {
    Mesh cube=block();
    const auto local=refineMesh(cube,std::array<Id,1>{0});
    inspect(cube,local);
    expect(local.mesh.cells.size()<8*cube.cells.size(),"Local refinement became global.");
    expect(std::count(local.cellParents.begin(),local.cellParents.end(),Id(0))==8,"Marked tetrahedron not red.");
    expect(std::count(local.cellParents.begin(),local.cellParents.end(),Id(47))==1,"Far tetrahedron changed.");
    const auto a=refineMesh(cube,std::array<Id,3>{0,17,30});
    const auto b=refineMesh(cube,std::array<Id,3>{30,17,0});
    expect(a.parents==b.parents && a.cellParents==b.cellParents,"Order-dependent refinement.");
    for (Id i=0;i<a.cellParents.size();++i)
        expect(a.mesh.cells[i].nodes==b.mesh.cells[i].nodes,"Child connectivity depends on input order.");
    std::vector<Id> active;
    for (Id i=0;i<cube.cells.size();++i) {
        active.push_back((i*17)%cube.cells.size());
        if (i<7 || i%7==5) inspect(cube,refineMesh(cube,active));
    }
    for (int k=0;k<2;++k) {
        auto all=refineMesh(cube);
        inspect(cube,all);
        expect(all.mesh.cells.size()==8*cube.cells.size(),"Uniform tetrahedron count.");
        cube=std::move(all.mesh);
    }
    // Repeatedly refine a very small patch. Grading must keep the
    // neighbouring tetrahedra from turning into thin slivers.
    auto patch=block();
    for (int k=0;k<8;++k) {
        auto r=refineMesh(patch,std::array<Id,3>{0,1,2});
        patch=std::move(r.mesh);
    }
    double quality=1;
    for (const auto& cell:patch.cells) {
        double h2=0;
        for (int i=0;i<4;++i) for (int j=0;j<i;++j) {
            const auto edge=diff(patch.vertices[cell.nodes[i]],patch.vertices[cell.nodes[j]]);
            h2=std::max(h2,dot(edge,edge));
        }
        quality=std::min(quality,std::abs(determinant(patch,cell))/(h2*std::sqrt(h2)));
    }
    expect(quality>0.005,"Repeated local refinement lost shape quality.");

    // Test repeated closure on a changing set of parents.
    for (int k=0;k<3;++k) {
        auto r=refineMesh(cube,std::array<Id,3>{0,7,49});
        inspect(cube,r);
        cube=std::move(r.mesh);
    }
}

void guards() {
    auto mesh=square();
    rejects<std::invalid_argument>([&]{ refineMesh(mesh,std::array<Id,2>{1,1}); });
    rejects<std::invalid_argument>([&]{ refineMesh(mesh,std::array<Id,1>{2}); });
    Limits budget;
    budget.maxCells=7;
    rejects<std::length_error>([&]{ refineMesh(mesh,{},budget); });
    budget.maxCells=8;
    budget.maxDofs=8;
    rejects<std::length_error>([&]{ refineMesh(mesh,{},budget); });
    budget.maxDofs=9;
    inspect(mesh,refineMesh(mesh,{},budget));
    budget.maxBytes=1024;
    rejects<std::length_error>([&]{ refineMesh(mesh,{},budget); });
    int n=0;
    rejects<std::runtime_error>([&]{
        refineMesh(mesh,{},Limits{},[&]{if (++n==5) throw std::runtime_error("Stop.");});
    });
    expect(mesh.cells.size()==2 && mesh.vertices.size()==4,"Failed request changed the mesh.");
    mesh.interfaces[0].nodes={1,2};
    rejects<std::invalid_argument>([&]{refineMesh(mesh);});
    const auto eps=std::numeric_limits<double>::epsilon();
    Mesh tiny{2,{{1,1},{1+eps,1},{1,1+eps}},{{{0,1,2},1}},{},{}};
    rejects<std::invalid_argument>([&]{refineMesh(tiny);});
}
} // namespace

int main() {
    try {
        triangles();
        tetrahedra();
        guards();
        std::cout<<"Conforming 2D and 3D refinement passed ("<<checks<<" invariants).\n";
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
