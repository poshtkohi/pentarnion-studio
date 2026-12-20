#include "penta/refinement.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace penta::mp {
namespace {
using Id = std::size_t;
using Edge = std::array<Id,2>;
using Cuts = std::map<Edge,Id>;

void poll(const Check& check, Id i) {
    if (check && i%512==0) check();
}

struct Budget {
    Id left;
    void take(Id count,Id bytes) {
        if (count>left/bytes) throw std::length_error("Spatial refinement exceeds the memory budget.");
        left-=count*bytes;
    }
};

Edge edge(Id a,Id b) { return {std::min(a,b),std::max(a,b)}; }

template<class Fn>
void visitEdges(const auto& nodes,int count,Fn fn) {
    for (int i=0;i<count;++i) for (int j=i+1;j<count;++j)
        fn(edge(nodes[i],nodes[j]));
}

double length(const Mesh& mesh,Id a,Id b) {
    const auto& x=mesh.vertices[a];
    const auto& y=mesh.vertices[b];
    return std::hypot(x[0]-y[0],x[1]-y[1],x[2]-y[2]);
}

// Tetrahedra with four or five marked edges become fully marked. This
// closure leaves just one partial pattern with a fully split face, namely
// the cone over that face. Consequently red faces always agree on both
// sides. An edge goes on the queue once, even around a high-valence star.
Cuts markEdges(const Mesh& mesh,std::span<const Id> marked,const Limits& limits,
               Budget& budget,const Check& check) {
    const Id n=mesh.cells.size();
    const bool local=!marked.empty() && marked.size()<n;
    std::vector<unsigned char> flags(n,marked.empty()?1:0);
    for (Id i=0;i<marked.size();++i) {
        poll(check,i);
        const Id id=marked[i];
        if (id>=n || flags[id]) throw std::invalid_argument("Invalid or repeated marked cell.");
        flags[id]=1;
    }
    Cuts cuts;
    std::vector<Edge> queue;
    const auto mark=[&](Edge e) {
        if (cuts.contains(e)) return;
        if (cuts.size()>=limits.maxDofs-mesh.vertices.size())
            throw std::length_error("Refined mesh exceeds the vertex limit.");
        budget.take(1,128+sizeof(Point)+sizeof(Edge));
        cuts.emplace(e,0);
        if (local) queue.push_back(e);
    };
    for (Id i=0;i<n;++i) {
        poll(check,i);
        if (flags[i]) visitEdges(mesh.cells[i].nodes,mesh.dimension+1,mark);
    }
    if (!local) return cuts;

    // Edge stars in map order, stored only for cells which
    // have not already been completely marked.
    const int count=mesh.dimension+1;
    budget.take(n-marked.size(),mesh.dimension==3?6*144:3*144);
    std::map<Edge,std::vector<Id>> stars;
    for (Id i=0;i<n;++i) {
        poll(check,i);
        if (!flags[i]) visitEdges(mesh.cells[i].nodes,count,[&](Edge e){stars[e].push_back(i);});
    }
    std::fill(flags.begin(),flags.end(),0);
    for (Id j=0;j<queue.size();++j) {
        poll(check,j);
        const auto current=queue[j];
        const auto it=stars.find(current);
        if (it==stars.end()) continue;
        const double h=length(mesh,current[0],current[1]);
        for (Id i:it->second) {
            const auto& nodes=mesh.cells[i].nodes;
            if (mesh.dimension==3 && ++flags[i]==4) {
                visitEdges(nodes,count,mark);
                continue;
            }
            // A repeatedly bisected short edge beside an uncut long edge
            // creates increasingly slender transition cells. Grade nearby
            // cells without forcing distant, similarly sized ones to split.
            visitEdges(nodes,count,[&](Edge e) {
                if (length(mesh,e[0],e[1])>3.0*h) mark(e);
            });
        }
    }
    return cuts;
}

struct Subdivision {
    const Mesh& mesh; // new vertex array includes all old nodes
    const Cuts& cuts;

    Id mid(Id a,Id b) const { return cuts.at(edge(a,b)); }

    // Applying this substitution in the parent's corner order preserves
    // winding even for a face opposite an arbitrary tetrahedral vertex.
    template<class Item,class Emit>
    void redFace(const Item& in,int i,int j,int k,Emit emit) const {
        const auto a=in.nodes[i], b=in.nodes[j], c=in.nodes[k];
        const Id ab=mid(a,b), bc=mid(b,c), ca=mid(c,a);
        auto make=[&](Id x,Id y,Id z) {
            auto child=in;
            child.nodes[i]=x; child.nodes[j]=y; child.nodes[k]=z;
            emit(child);
        };
        make(a,ab,ca);
        make(ab,b,bc);
        make(ca,bc,c);
        make(ab,bc,ca);
    }

    template<class Emit>
    void redTet(const Cell& in,Emit emit) const {
        const auto& v=in.nodes;
        for (int i=0;i<4;++i) {
            Cell child=in;
            for (int j=0;j<4;++j) if (i!=j) child.nodes[j]=mid(v[i],v[j]);
            emit(child);
        }
        // Split the remaining octahedron on its shortest diagonal.
        // Cycling i,j,k keeps each child's oriented volume positive
        // relative to its parent. This choice cannot affect a shared face.
        int axis=1;
        double best=0;
        for (int i=1;i<=3;++i) {
            const int j=i%3+1,k=j%3+1;
            const double d=length(mesh,mid(v[0],v[i]),mid(v[j],v[k]));
            if (i==1 || d<best) { best=d; axis=i; }
        }
        const int i=axis,j=i%3+1,k=j%3+1;
        const Id a=mid(v[0],v[i]),b=mid(v[j],v[k]);
        const Id ring[4]={mid(v[0],v[j]),mid(v[0],v[k]),mid(v[i],v[k]),mid(v[i],v[j])};
        for (int p=0;p<4;++p) emit(Cell{{a,b,ring[p],ring[(p+1)%4]},in.tag});
    }

    template<class Item,class Emit>
    void split(const Item& in,int count,Emit emit) const {
        struct Cut { Edge ends; Id vertex; double size; };
        std::array<Cut,6> selected{};
        int n=0;
        visitEdges(in.nodes,count,[&](Edge e) {
            if (const auto it=cuts.find(e);it!=cuts.end())
                selected[n++]={e,it->second,length(mesh,e[0],e[1])};
        });
        if (!n) { emit(in); return; }
        if constexpr (std::is_same_v<Item,Cell>) {
            if (n==6) { redTet(in,emit); return; }
        }
        if (n==3) {
            int ids[4]{},size=0;
            for (int i=0;i<count;++i) {
                for (int j=0;j<n;++j) {
                    const auto e=selected[j].ends;
                    if (in.nodes[i]!=e[0] && in.nodes[i]!=e[1]) continue;
                    ids[size++]=i;
                    break;
                }
            }
            if (size==3) { redFace(in,ids[0],ids[1],ids[2],emit); return; }
        }
        // Neighbours process matching edges in a common order. Bisecting
        // an edge outside a face leaves its induced triangulation intact.
        if (n>3) throw std::logic_error("Incomplete tetrahedral closure.");
        for (int i=1;i<n;++i) for (int j=i;j>0;--j) {
            const auto& a=selected[j-1]; const auto& b=selected[j];
            if (a.size>b.size || (a.size==b.size && a.ends<b.ends)) break;
            std::swap(selected[j],selected[j-1]);
        }
        std::array<Item,8> children{};
        children[0]=in;
        int size=1;
        for (int k=0;k<n;++k) {
            const int current=size;
            for (int id=0;id<current;++id) {
                auto& v=children[id].nodes;
                int a=-1,b=-1;
                for (int i=0;i<count;++i) {
                    if (v[i]==selected[k].ends[0]) a=i;
                    if (v[i]==selected[k].ends[1]) b=i;
                }
                if (a==-1 || b==-1) continue;
                children[size]=children[id];
                v[b]=selected[k].vertex;
                children[size++].nodes[a]=selected[k].vertex;
            }
        }
        for (int id=0;id<size;++id) emit(children[id]);
    }
};

} // namespace

Refinement refineMesh(const Mesh& mesh,std::span<const Id> marked,const Limits& limits,const Check& check) {
    if (check) check();
    if (mesh.vertices.size()>limits.maxDofs || mesh.cells.size()>limits.maxCells)
        throw std::length_error("Input mesh exceeds spatial refinement limits.");
    if (marked.size()>mesh.cells.size()) throw std::invalid_argument("Too many marked cells.");
    // Include the scratch storage of mesh validation. Account before
    // allocation, using division to avoid overflow on untrusted sizes.
    Budget budget{limits.maxBytes};
    budget.take(mesh.cells.size(),368);
    budget.take(mesh.vertices.size(),144);
    budget.take(mesh.boundary.size(),48);
    budget.take(mesh.interfaces.size(),48);
    select(mesh,{"parents",Entity::Region,{},{}},check);
    Cuts cuts=markEdges(mesh,marked,limits,budget,check);

    Refinement out;
    auto& result=out.mesh;
    result.dimension=mesh.dimension;
    const Id vertices=mesh.vertices.size()+cuts.size();
    budget.take(vertices,96);
    result.vertices.reserve(vertices);
    out.parents.reserve(vertices);
    for (Id i=0;i<mesh.vertices.size();++i) {
        poll(check,i);
        result.vertices.push_back(mesh.vertices[i]);
        out.parents.push_back({i,i});
    }
    for (auto& [e,id]:cuts) {
        id=result.vertices.size();
        poll(check,id);
        const auto& a=mesh.vertices[e[0]];
        const auto& b=mesh.vertices[e[1]];
        Point p{};
        for (Id k=0;k<p.size();++k) p[k]=std::midpoint(a[k],b[k]);
        if (p==a || p==b) throw std::invalid_argument("Edge midpoint is below mesh coordinate resolution.");
        result.vertices.push_back(p);
        out.parents.push_back(e);
    }

    const Subdivision split{result,cuts};
    const auto refine=[&](const auto& input,int corners,auto& rows,auto& parents, bool volume) {
        // Count first so even a rejected level stays within its budget.
        Id n=0;
        for (Id i=0;i<input.size();++i) {
            poll(check,i);
            split.split(input[i],corners,[&](const auto&) {
                if (volume && n>=limits.maxCells)
                    throw std::length_error("Refined mesh exceeds the element limit.");
                budget.take(1,volume?416:64);
                ++n;
            });
        }
        rows.reserve(n);
        parents.reserve(n);
        for (Id i=0;i<input.size();++i) {
            poll(check,i);
            split.split(input[i],corners,[&](const auto& child) {
                rows.push_back(child);
                parents.push_back(i);
            });
        }
    };
    const int d=mesh.dimension;
    refine(mesh.cells,d+1,result.cells,out.cellParents,true);
    refine(mesh.boundary,d,result.boundary,out.boundaryParents,false);
    refine(mesh.interfaces,d,result.interfaces,out.interfaceParents,false);
    select(result,{"children",Entity::Region,{},{}},check);
    if (check) check();
    return out;
}

} // namespace penta::mp
