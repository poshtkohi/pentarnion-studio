#include "mechanics_internal.hpp"
#include "penta/interfaces.hpp"
#include <numeric>

namespace penta::mp::solid_detail {
namespace {
Point axis(int j) {
    Point n{}; n[j]=1;
    return n;
}
void project(Point& v,const std::array<Point,3>& directions,int n) {
    for (int j=0;j<n;++j) add(v,-dot(v,directions[j]),directions[j]);
}
void constrain(Frame& f,Point n,double g) {
    const double delta=g-dot(n,f.prescribed);
    project(n,f.fixed,f.nfixed);
    const double length=std::sqrt(dot(n,n));
    if (length<1e-11) {
        const double scale=std::max(std::abs(g),std::sqrt(dot(f.prescribed,f.prescribed)));
        need(std::abs(delta)<=1e-11*scale,"Conflicting solid displacements at a shared node.");
        return;
    }
    need(f.nfixed<3,"Too many independent displacement constraints.");
    for (double& x:n) x/=length;
    f.fixed[f.nfixed++]=n;
    add(f.prescribed,delta/length,n);
}
void prescribe(Frame& f,const SolidBoundary& bc,int d,const Point& normal={}) {
    if (bc.type=="roller" && bc.axis==-1) {
        constrain(f,normal,0);
        return;
    }
    for (int j=0;j<d;++j) if (bc.axis<0 || bc.axis==j)
        constrain(f,axis(j),bc.type=="prescribed"?bc.value[j]:0);
}
void complete(Frame& f,int d) {
    for (int j=0;j<d && f.nfree+f.nfixed<d;++j) {
        Point n=axis(j);
        for (int pass=0;pass<2;++pass) {
            project(n,f.fixed,f.nfixed);
            project(n,f.free,f.nfree);
        }
        const double s=std::sqrt(dot(n,n));
        if (s<1e-11) continue;
        for (double& x:n) x/=s;
        f.free[f.nfree++]=n;
    }
    need(f.nfixed+f.nfree==d,"Could not resolve solid constraint directions.");
}
struct Modes {
    Point origin{};
    double size=0;
    int rank=0;
    std::array<std::array<double,6>,6> rows{};
    void insert(const Point& x,const Point& n,int d) {
        const int target=d==2?3:6;
        if (rank==target) return;
        auto r=x;
        add(r,-1,origin);
        for (double& coordinate:r) coordinate/=size;
        const auto m=cross(r,n);
        std::array<double,6> a{n[0],n[1],n[2],m[0],m[1],m[2]};
        for (int pass=0;pass<2;++pass) for (int j=0;j<rank;++j) {
            const double t=std::inner_product(a.begin(),a.end(),rows[j].begin(),0.);
            for (int k=0;k<6;++k) a[k]-=t*rows[j][k];
        }
        const double h=std::sqrt(std::inner_product(a.begin(),a.end(),a.begin(),0.));
        if (h>1e-11) {
            for (double& v:a) v/=h;
            rows[rank++]=a;
        }
    }
};
// Count constrained translations and rotations separately on disconnected
// bodies. Centre and scale the rotational columns for metre and micron meshes.
void rigidModes(const Space& space,Support& out,const Check& check) {
    const auto count=space.points.size();
    std::vector<Id> parent(count);
    std::iota(parent.begin(),parent.end(),0);
    auto root=[&](Id a) {
        while (parent[a]!=a) a=parent[a]=parent[parent[a]];
        return a;
    };
    for (const auto& e:space.elements) {
        const auto first=root(e.nodes[0]);
        for (int i=1;i<e.count;++i) parent[root(e.nodes[i])]=first;
    }
    std::vector<Modes> bodies;
    std::vector<Id> group(count,noDomainIndex);
    out.component.resize(count);
    for (Id i=0;i<count;++i) {
        poll(check,i);
        auto& k=group[root(i)];
        if (k==noDomainIndex) {
            k=bodies.size();
            bodies.emplace_back().origin=space.points[i];
        }
        out.component[i]=k;
        Point r=space.points[i];
        add(r,-1,bodies[k].origin);
        bodies[k].size=std::max(bodies[k].size,std::sqrt(dot(r,r)));
    }
    out.count=bodies.size();
    const auto d=space.domain.dimension;
    for (Id i=0;i<count;++i) {
        auto& body=bodies[out.component[i]];
        const auto& frame=out.frames[i];
        for (int j=0;j<frame.nfixed;++j) body.insert(space.points[i],frame.fixed[j],d);
    }
    for (Id i=0;i<bodies.size();++i) {
        const int missing=(d==2?3:6)-bodies[i].rank;
        need(!missing,"Solid component "+std::to_string(i+1)+" has "+std::to_string(missing)+
             " unconstrained rigid mode(s). Restrain translations and rotations.");
    }
}
void boundary(const Component& c,const SolidStudy& study,const Space& space,
              const SolidBoundary& bc,Support& out,const Check& check) {
    const int d=c.mesh.dimension;
    const auto& selected=selection(c,bc.selection);
    const bool load=bc.type=="pressure" || bc.type=="traction";
    const bool normalRoller=bc.type=="roller" && bc.axis<0;
    need(load || bc.type=="fixed" || bc.type=="prescribed" || bc.type=="roller",
         "Unknown solid boundary condition "+bc.type+".");
    vectorInput(bc.value,d);
    need(bc.axis>=-1 && bc.axis<d && (!load || bc.axis==-1),"Invalid solid boundary axis.");
    if (bc.type=="fixed" || bc.type=="roller")
        need(bc.value==Point{},"Use prescribed for nonzero solid displacements.");
    if (bc.type=="pressure")
        need(!bc.value[1] && !bc.value[2],"Solid pressure must be scalar.");
    if (bc.axis>=0) for (int j=0;j<d;++j) if (j!=bc.axis)
        need(!bc.value[j],"Displacement vector contains a value outside its selected axis.");
    if (selected.entity==Entity::Vertex) {
        need(!load && !normalRoller,"A solid pressure, traction or normal roller requires a boundary.");
        auto rows=select(c.mesh,selected,check);
        need(!rows.empty(),"Empty solid vertex selection.");
        for (Id i:rows) prescribe(out.frames.at(space.domain.local.at(i)),bc,d);
        return;
    }
    const auto side=buildSpace(c,domainSupport(c,Entity::Boundary,bc.selection,check),study.order,check);
    std::vector<Id> index(side.points.size());
    for (Id i=0;i<side.domain.vertices.size();++i) index[i]=space.domain.local.at(side.domain.vertices[i]);
    for (auto& [edge,i]:side.edges) index[i]=space.edges.at(edge);
    Point normal{};
    if (load || normalRoller) for (Id row=0;row<side.elements.size();++row) {
        poll(check,row);
        const auto& e=side.elements[row];
        const auto owner=side.domain.elements[row].owners[0];
        const auto& cell=space.elements.at(space.domain.elementOf.at(owner));
        std::array<int,4> face{-1,-1,-1,-1};
        int opposite=-1;
        for (int i=0;i<=d;++i) {
            for (int j=0;j<d;++j) if (cell.nodes[i]==index[e.nodes[j]]) face[i]=j;
            if (face[i]<0) opposite=i;
        }
        need(opposite>=0,"Invalid owner of solid boundary.");
        for (const auto& node:quadrature(d-1,study.quadrature?study.quadrature:5)) {
            auto q=evaluateSpace(e,node.bary);
            // On curved faces the inward barycentric gradient varies. Use it
            // at the integration point to orient the normal independent of winding.
            Bary b{};
            for (int i=0;i<=d;++i) if (face[i]>=0) b[i]=node.bary[face[i]];
            auto inward=mapGeometry(cell.geometry,b).gradients[opposite];
            if (dot(inward,q.normal)>0) for (double& x:q.normal) x=-x;
            if (normalRoller) {
                if (normal==Point{}) normal=q.normal;
                const auto tilt=cross(normal,q.normal);
                need(dot(tilt,tilt)<1e-18,"Use one normal roller per planar orientation or specify a Cartesian axis.");
                continue;
            }
            Point t=bc.value;
            if (bc.type=="pressure") { t={}; add(t,-bc.value[0],q.normal); }
            for (int j=0;j<e.count;++j)
                add(out.loads[index[e.nodes[j]]],q.values[j]*q.measure*node.weight,t);
        }
    }
    if (!load) for (Id i:index) prescribe(out.frames.at(i),bc,d,normal);
}
} // namespace
Support supports(const Component& c,const SolidStudy& study,const Space& space,const Check& check,bool requireAnchors) {
    Support out;
    out.frames.resize(space.points.size());
    out.loads.resize(space.points.size());
    if (!study.nodalLoads.empty()) {
        need(study.nodalLoads.size()==out.loads.size(),"Incorrect solid force vector length.");
        for (auto& force:study.nodalLoads) vectorInput(force,c.mesh.dimension);
        out.loads=study.nodalLoads;
    }
    for (const auto& bc:study.boundaries) {
        poll(check);
        boundary(c,study,space,bc,out,check);
    }
    if (requireAnchors) rigidModes(space,out,check);
    for (auto& f:out.frames) {
        complete(f,c.mesh.dimension);
        f.start=out.dofs;
        out.dofs+=f.nfree;
    }
    return out;
}
} // namespace penta::mp::solid_detail
