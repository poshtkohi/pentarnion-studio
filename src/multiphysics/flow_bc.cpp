#include "flow_internal.hpp"
#include <numeric>
#include <set>

namespace penta::mp::flow_detail {
namespace {
using Dofs=std::array<Id,6>;
struct Connected {
    std::vector<Id> links;
    explicit Connected(Id n):links(n) {std::iota(links.begin(),links.end(),0);}
    Id root(Id i) {
        while (links[i]!=i) i=links[i]=links[links[i]];
        return i;
    }
    void unite(Id a,Id b) {
        a=root(a); b=root(b);
        links[std::max(a,b)]=std::min(a,b);
    }
};

std::vector<Id> selected(const Component& c,const std::string& name,Entity kind,const Check& check) {
    const Selection* match=nullptr;
    for(auto& s:c.selections) if(s.name==name) {
        need(!match,"Ambiguous fluid selection.");
        match=&s;
    }
    if (!match || name.empty() || match->entity!=kind)
        throw std::invalid_argument("Missing or misplaced fluid selection "+name+".");
    auto rows=select(c.mesh,*match,check);
    need(!rows.empty(),"Empty fluid selection.");
    return rows;
}

void regions(const Component& c,const FlowStudy& study,System& sys,const Check& check) {
    need(!study.regions.empty(),"Specify density and viscosity on every fluid region.");
    sys.material.assign(sys.volume.elements.size(),noDomainIndex);
    for(Id i=0;i<study.regions.size();++i) {
        const auto& r=study.regions[i];
        for(double x:{r.density,r.viscosity,r.index,r.timeConstant,r.regularization})
            need(std::isfinite(x) && x>0,"Fluid density, viscosity, index, time constant and regularization must be positive.");
        for(double x:{r.infiniteViscosity,r.yieldStress})
            need(std::isfinite(x) && x>=0,"Infinite-shear viscosity and yield stress cannot be negative.");
        need(r.rheology=="newtonian" || r.rheology=="power_law" || r.rheology=="carreau" ||
             r.rheology=="bingham","Unknown fluid rheology.");
        auto addRegion=[&](Id j) {
            auto& index=sys.material.at(j);
            need(index==noDomainIndex,"Overlapping flow materials.");
            index=i;
        };
        if (r.selection.empty()) for(Id j=0;j<sys.material.size();++j) addRegion(j);
        else for (auto j:selected(c,r.selection,Entity::Region,check)) addRegion(j);
    }
    for(auto m:sys.material) need(m!=noDomainIndex,"A fluid cell has no material.");
}

void project(Point& n,const std::array<Point,3>& basis,int count) {
    for(int k=0;k<count;++k) add(n,-dot(n,basis[k]),basis[k]);
}
void constrain(Frame& f,Point n,double value) {
    const double delta=value-dot(n,f.value);
    for(int it=0;it<2;++it) project(n,f.fixed,f.nfixed);
    const double len=std::sqrt(dot(n,n));
    if (len<1e-11) {
        need(std::abs(delta)<1e-11*std::max({1e-6,std::abs(value),std::sqrt(dot(f.value,f.value))}),
             "Incompatible velocities at a shared fluid boundary node.");
        return;
    }
    for(double& x:n) x/=len;
    need(f.nfixed<3,"Too many velocity constraints.");
    f.fixed[f.nfixed++]=n;
    add(f.value,delta/len,n);
}
void finish(Frame& f,int d) {
    for(int j=0;j<d && f.nfixed+f.nfree<d;++j) {
        auto n=axis(j);
        for(int it=0;it<2;++it) {
            project(n,f.fixed,f.nfixed);
            project(n,f.free,f.nfree);
        }
        const double len=std::sqrt(dot(n,n));
        if (len<1e-11) continue;
        for(double& x:n) x/=len;
        f.free[f.nfree++]=n;
    }
    need(f.nfree+f.nfixed==d,"Unresolved flow boundary frame.");
}

// Match a translated P2 surface as a mesh, including its midpoint nodes.
// A matching corner cloud alone cannot justify tying different triangles.
void match(const System& s,const std::vector<Dofs>& dofs,const std::vector<Id>& a,
           const std::vector<Id>& b,Connected& periodic,const Check& check) {
    need(a.size()==b.size(),"Periodic flow boundaries differ in size.");
    const int count=s.dim==2?3:6;
    auto cloud=[&](const auto& faces) {
        std::set<Id> ids;
        for(auto f:faces) ids.insert(dofs[f].begin(),dofs[f].begin()+count);
        return ids;
    };
    const auto source=cloud(a),dest=cloud(b);
    need(source.size()==dest.size(),"Periodic flow boundaries differ in node count.");
    const auto& x=s.volume.points;
    auto lower=[&](const auto& ids) {
        auto origin=x[*ids.begin()];
        for(Id i:ids) for(int k=0;k<s.dim;++k) origin[k]=std::min(origin[k],x[i][k]);
        return origin;
    };
    const Point lo=lower(source),target=lower(dest);
    double width=0;
    for(Id i:source) for(int k=0;k<s.dim;++k) width=std::max(width,x[i][k]-lo[k]);
    const double tol=width*1e-9;
    need(std::isfinite(tol) && tol>0,"Degenerate periodic patch.");
    using Bin=std::array<long long,3>;
    auto bin=[&](Id i,const Point& base) {
        Bin key{};
        for(int k=0;k<s.dim;++k) {
            const double index=(x[i][k]-base[k])/tol;
            need(index>=0 && index<2e9,"Periodic flow patches must match by translation.");
            key[k]=static_cast<long long>(index);
        }
        return key;
    };
    std::map<Bin,Id> bins;
    for(Id i:dest) need(bins.emplace(bin(i,target),i).second,"Unresolved periodic boundary nodes.");
    std::map<Id,Id> image;
    for(Id i:source) {
        poll(check,i);
        auto key=bin(i,lo);
        Id partner=noDomainIndex;
        for(int j=-1;j<=1;++j) for(int k=-1;k<=1;++k) for(int l=-1;l<=1;++l) {
            auto it=bins.find({key[0]+j,key[1]+k,key[2]+l});
            if(it==bins.end()) continue;
            const Id p=it->second;
            Point delta=x[i]; add(delta,-1,lo); add(delta,-1,x[p]); add(delta,1,target);
            if (dot(delta,delta)>tol*tol) continue;
            need(partner==noDomainIndex,"Ambiguous periodic flow node.");
            partner=p;
        }
        need(partner!=noDomainIndex && partner!=i,"Periodic flow boundaries must be distinct matching translates.");
        need((i<s.volume.domain.points.size())==(partner<s.volume.domain.points.size()),"Periodic edge and vertex mismatch.");
        bins.erase(bin(partner,target));
        image[i]=partner;
        periodic.unite(i,partner);
    }
    std::set<Dofs> paired;
    for(Id i:b) {
        Dofs f=dofs[i]; std::sort(f.begin(),f.end()); paired.insert(f);
    }
    for(Id i:a) {
        Dofs f=dofs[i]; for(int j=0;j<count;++j) f[j]=image.at(f[j]);
        std::sort(f.begin(),f.end());
        need(paired.erase(f)==1,"Periodic flow facet connectivity mismatch.");
    }
}

// A rigid velocity has zero viscous stress. Test constraint rank per connected
// component even when a zero source makes the residual vanish identically.
struct Rigid {
    std::array<std::array<double,6>,6> basis{};
    Point origin{};
    double extent=0;
    int rank=0;
    void row(Point position,const Point& n,bool translated,int d) {
        if(rank==(d==2?3:6)) return;
        if(!translated) add(position,-1,origin);
        for(auto& x:position) x/=extent;
        const auto& r=position;
        std::array<double,6> a{n[0],n[1],n[2],r[1]*n[2]-r[2]*n[1],r[2]*n[0]-r[0]*n[2],r[0]*n[1]-r[1]*n[0]};
        if(translated) a[0]=a[1]=a[2]=0;
        for(int it=0;it<2;++it) for(int i=0;i<rank;++i) {
            const auto z=std::inner_product(a.begin(),a.end(),basis[i].begin(),0.);
            for(int k=0;k<6;++k) a[k]-=z*basis[i][k];
        }
        const double norm=std::sqrt(std::inner_product(a.begin(),a.end(),a.begin(),0.));
        if (norm<1e-11) return;
        for(double& x:a) x/=norm;
        basis[rank++]=a;
    }
};
void constraints(System& s,Connected& periodic,const std::vector<Point>& faceIntegral,bool steady) {
    const auto& nodes=s.volume.points;
    const auto nP=s.volume.domain.points.size();
    const int d=s.dim;
    Connected groups=periodic;
    for(const auto& e:s.volume.elements) for(int j=1;j<e.count;++j) groups.unite(e.nodes[0],e.nodes[j]);
    std::vector<Id> ids(nodes.size(),noDomainIndex);
    s.components.resize(nodes.size());
    std::vector<Rigid> bodies;
    for(Id i=0;i<nodes.size();++i) {
        auto& k=ids[groups.root(i)];
        if(k==noDomainIndex) {
            k=bodies.size();
            bodies.emplace_back().origin=nodes[i];
        }
        s.components[i]=k;
        auto& b=bodies[k];
        for(int j=0;j<d;++j) b.extent=std::max(b.extent,std::abs(nodes[i][j]-b.origin[j]));
        auto& frame=s.frames[i];
        const Id root=periodic.root(i);
        if(i==root) {
            finish(frame,d);
            frame.first=s.nv;
            s.nv+=frame.nfree;
        } else frame=s.frames[root];
    }
    s.groups=bodies.size();
    s.n=s.nv;
    s.pressureColumns.resize(nP);
    std::vector<Id> first(s.groups,noDomainIndex);
    for(Id i=0;i<nP;++i) {
        auto& k=first[s.components[i]];
        const Id root=periodic.root(i);
        if(k==noDomainIndex) k=s.n;
        s.pressureColumns[i]=(i==root?s.n++:s.pressureColumns[root]);
    }
    std::vector<double> scale(s.groups),maxFlow(s.groups),flow(s.groups),release(s.groups);
    std::vector<Point> combined(nodes.size());
    for(Id i=0;i<nodes.size();++i) {
        const Id k=s.components[i], root=periodic.root(i);
        const auto& f=s.frames[i];
        if(steady) {
            for(int j=0;j<f.nfixed;++j) bodies[k].row(nodes[i],f.fixed[j],false,d);
            if(root!=i) {
                Point delta=nodes[i]; add(delta,-1,nodes[root]);
                for(int j=0;j<d;++j) bodies[k].row(delta,axis(j),true,d);
            }
        }
        add(combined[root],1,faceIntegral[i]);
        const double a=std::sqrt(dot(faceIntegral[i],faceIntegral[i]));
        scale[k]=std::max(scale[k],a);
        flow[k]+=dot(faceIntegral[i],f.value);
        maxFlow[k]+=a*std::sqrt(dot(f.value,f.value));
    }
    for(Id i=0;i<nodes.size();++i) {
        const Id k=s.components[i]; const auto& f=s.frames[i];
        for(int j=0;j<f.nfree;++j) release[k]=std::max(release[k],std::abs(dot(combined[i],f.free[j])));
    }
    for(Id k=0;k<s.groups;++k) {
        need(!steady || bodies[k].rank==(d==2?3:6),"Unconstrained steady fluid rigid velocity. Specify a wall or velocity.");
        if(release[k]<=1e-11*scale[k]) {
            need(std::abs(flow[k])<=1e-9*maxFlow[k],"Incompatible prescribed velocity. Net flux must vanish in each closed component.");
            s.gauges.push_back(first[k]);
        }
    }
    need(s.nv>0 && s.nv>=s.n-s.nv-s.gauges.size(),"Too few free velocity directions for the pressure space. Refine the mesh.");
}
void boundaries(const Component& c,const FlowStudy& study,const FlowStep& step,System& s,bool solving,const Check& check) {
    const auto& skin=s.surface;
    const int d=s.dim;
    s.faces.resize(skin.elements.size());
    s.frames.resize(s.volume.points.size());
    s.loads.resize(s.frames.size());
    Connected periodic(s.frames.size());
    std::vector<Dofs> dofs(s.faces.size());
    std::vector<Id> local(skin.points.size());
    for(Id i=0;i<skin.domain.vertices.size();++i)
        local[i]=s.volume.domain.local.at(skin.domain.vertices[i]);
    for(const auto& [edge,i]:skin.edges) local[i]=s.volume.edges.at(edge);
    for(Id i=0;i<s.faces.size();++i) {
        poll(check,i);
        auto& f=s.faces[i];
        f.owner=skin.domain.elements[i].owners[0];
        const auto& e=skin.elements[i];
        const auto& vol=s.volume.elements.at(f.owner);
        for(int k=0;k<e.count;++k) dofs[i][k]=local.at(e.nodes[k]);
        for(int j=0;j<=d;++j) {
            bool found=false;
            for(int k=0;k<d;++k) if(vol.nodes[j]==dofs[i][k]) {f.local[k]=j;found=true;}
            if (!found) f.opposite=j;
        }
        need(f.opposite>=0,"Missing fluid facet owner.");
    }
    std::vector<const FlowBoundary*> bc(s.faces.size());
    for(const auto& condition:study.boundaries) {
        auto claim=[&](const std::string& name) {
            auto ids=selected(c,name,Entity::Boundary,check);
            for(Id i:ids) {
                need(!bc[i],"Overlapping flow boundary selections.");
                bc[i]=&condition;
            }
            return ids;
        };
        auto patch=claim(condition.selection);
        validate(condition.value,d);
        const auto& t=condition.type;
        need(t=="velocity" || t=="flow_rate" || t=="no_slip" || t=="slip" || t=="pressure" ||
             t=="moving_wall" || t=="normal_pressure" || t=="traction" || t=="periodic","Unknown flow boundary condition.");
        if(t=="moving_wall")
            need(!step.meshVelocity.empty(),"Use moving_wall only with a supplied ALE mesh velocity.");
        if(t=="periodic" || t=="no_slip" || t=="slip" || t=="moving_wall")
            need(condition.value==Point{} && !condition.profile,"Unexpected value on a homogeneous flow boundary.");
        if(t=="flow_rate") need(!condition.profile && condition.value[1]==0 && condition.value[2]==0,
            "Use a scalar inward flow_rate in cubic metres per second, or prescribe a velocity profile.");
        if(t=="periodic") match(s,dofs,patch,claim(condition.paired),periodic,check);
        else need(condition.paired.empty(),"Only periodic flow boundaries take a pair.");
    }
    std::vector<bool> wall(s.frames.size());
    for(Id i=0;i<s.faces.size();++i) if(!bc[i] || bc[i]->type=="no_slip") {
        for(int j=0;j<skin.elements[i].count;++j) wall[periodic.root(dofs[i][j])]=true;
    }
    for(Id i=0;i<wall.size();++i) if(wall[i])
        for(int k=0;k<d;++k) constrain(s.frames[i],axis(k),0);
    struct Rate { Point outward{}; double area=0; std::set<Id> nodes; };
    std::map<const FlowBoundary*,Rate> rates;
    std::vector<Point> faceIntegral(s.frames.size());
    for(Id i=0;i<s.faces.size();++i) {
        poll(check,i);
        const auto& f=s.faces[i];
        const auto& e=skin.elements[i];
        const auto& vol=s.volume.elements[f.owner];
        const auto* b=bc[i];
        const bool slip=b && b->type=="slip";
        const bool normal=b && b->type=="normal_pressure";
        const bool flux=b && b->type=="flow_rate";
        const bool pressure=normal || (b && b->type=="pressure");
        Point n{};
        for(const auto& qp:quadrature(d-1,s.degree)) {
            const auto q=f.evaluate(e,vol,qp.bary);
            const auto weight=q.measure*qp.weight;
            if(flux) {
                auto& r=rates[b];
                if(r.outward==Point{}) r.outward=q.normal;
                Point diff=r.outward; add(diff,-1,q.normal);
                need(dot(diff,diff)<1e-18,"Use parallel, consistently oriented planar facets for flow_rate.");
                for(int j=0;j<e.count;++j) {
                    const Id root=periodic.root(dofs[i][j]);
                    if(!wall[root]) {
                        r.area+=weight*q.values[j];
                        r.nodes.insert(root);
                    }
                }
            }
            if(slip || normal) {
                if(n==Point{}) n=q.normal;
                Point diff=n; add(diff,-1,q.normal);
                need(dot(diff,diff)<1e-18,"Use planar facets for slip and normal-pressure constraints.");
            }
            Point load{};
            if(pressure || (b && b->type=="traction")) {
                auto v=b->profile?b->profile(q.point,step.time):b->value;
                validate(v,pressure?1:d);
                if(pressure) add(load,-v[0],q.normal);
                else load=v;
            }
            for(int j=0;j<e.count;++j) {
                const Id k=dofs[i][j];
                add(s.loads[k],weight*q.values[j],load);
                add(faceIntegral[k],weight*q.values[j],q.normal);
            }
        }
        if(!b) continue;
        for(int j=0;j<e.count;++j) {
            const Id k=dofs[i][j], root=periodic.root(k);
            if(wall[root]) continue; // fixed walls have precedence at shared corner nodes
            auto& frame=s.frames[root];
            if(slip) constrain(frame,n,0);
            if(normal) for(int h=0;h<d;++h) {
                auto tangent=axis(h);
                add(tangent,-n[h],n);
                constrain(frame,tangent,0);
            }
            if(b->type=="velocity" || b->type=="moving_wall") {
                const auto v=b->type=="moving_wall"?
                             (step.wallVelocity.empty()?step.meshVelocity[k]:step.wallVelocity[k]):
                             (b->profile?b->profile(s.volume.points[k],step.time):b->value);
                validate(v,d);
                for(int h=0;h<d;++h) constrain(frame,axis(h),v[h]);
            }
        }
    }
    // Normalise the trace *after* applying no-slip corners. Its P2 integral
    // equals the requested inward rate, even on a very coarse inlet mesh.
    for(const auto& [condition,r]:rates) {
        need(r.area>0 && std::isfinite(r.area),"No unconstrained velocity area for flow_rate. Refine the inlet.");
        const double speed=-condition->value[0]/r.area;
        need(std::isfinite(speed),"Unrepresentable flow_rate.");
        for(Id i:r.nodes) for(int k=0;k<d;++k) constrain(s.frames[i],axis(k),speed*r.outward[k]);
    }
    constraints(s,periodic,faceIntegral,solving && step.bdf[0]==0);
}
// The generic mesh API permits omitted exterior facets. An incompressible
// study needs the entire skin to impose its default walls, conserve mass
// and identify pressure gauges. Mesh validation already checks incidence.
void completeSkin(const Mesh& mesh,const Check& check) {
    std::set<std::array<Id,3>> open;
    const int d=mesh.dimension;
    Id n=0;
    for(auto& e:mesh.cells) {
        poll(check,n++);
        for(int omit=0;omit<=d;++omit) {
            std::array<Id,3> nodes{};
            int pos=0;
            for(int j=0;j<=d;++j) if(j!=omit) nodes[pos++]=e.nodes[j];
            std::sort(nodes.begin(),nodes.end());
            auto [it,added]=open.insert(nodes);
            if(!added) open.erase(it);
        }
    }
    need(open.size()==mesh.boundary.size(),"Flow mesh must list every exterior facet exactly once.");
}
} // namespace

System prepare(const Component& c,const FlowStudy& study,const FlowStep& step,const Check& check,bool solving) {
    poll(check);
    System s;
    const auto& limits=study.limits;
    need(limits.maxIterations && limits.maxIterations<=100000 && limits.tolerance>0 && limits.tolerance<1 &&
        study.tolerance>0 && study.tolerance<1 && study.maxNewton>0 && study.maxNewton<=1000 &&
        study.continuation>0 && study.continuation<=100 && study.gradDiv>=0 && std::isfinite(study.gradDiv),
        "Invalid flow iteration, tolerance or stabilisation parameter.");
    need(study.method=="newton" || study.method=="picard","Use newton or picard for the flow iteration.");
    need(study.solver=="auto" || study.solver=="direct" || study.solver=="gmres",
        "Use auto, direct or gmres for the flow linear solver.");
    need(std::isfinite(step.time),"Nonfinite flow evaluation time.");
    const auto& a=step.bdf;
    need(a[0]>=0 && std::isfinite(a[0]) && a[1]<=0 && a[2]>=0 &&
        std::abs((a[0]+a[1])+a[2])<=1e-12*a[0] && (a[0]>0 || (a[1]==0 && a[2]==0)),
        "Invalid time derivative coefficients for flow.");
    s.dim=c.mesh.dimension;
    validate(study.bodyForce,s.dim);
    need(s.dim==2 || s.dim==3,"Use planar or 3D flow.");
    need(!c.mesh.cells.empty() && !c.mesh.boundary.empty(),"Flow requires a volume mesh with exterior faces.");
    s.degree=study.quadrature?study.quadrature:(c.mesh.midpoints.empty()?5:7);
    need(s.degree>=5 && s.degree<=12,"Use degree 5 to 12 for P2 flow quadrature.");
    const auto maxBytes=std::min<Id>(limits.maxBytes,512U*1024*1024);
    need(c.mesh.cells.size()<=std::min<Id>(100000,limits.maxCells) &&
        c.mesh.vertices.size()<=std::min<Id>(100000,limits.maxDofs) && c.mesh.boundary.size()<=400000 &&
        c.mesh.cells.size()*2400+c.mesh.boundary.size()*1800+c.mesh.vertices.size()*640<=maxBytes,
        "Flow mesh exceeds its cell, DOF or workspace budget.");
    Mesh mesh=c.mesh;
    const double length=scaleToSI(c.lengthUnit,"m");
    for(auto& p:mesh.vertices) {
        validate(p,s.dim);
        for(double& v:p) v*=length;
    }
    for(const auto& [pair,p]:mesh.midpoints) validate(p,s.dim);
    need(c.thickness.values.size()==1,"Use a single flow thickness.");
    const double h=convert(c.thickness.values[0],c.thickness.unit,"m");
    s.volume=buildSpace(c,buildDomain(mesh,Entity::Region,{},h,check),2,check);
    const Id nodes=s.volume.points.size(), n=nodes*s.dim+s.volume.domain.points.size();
    need(n<=std::min<Id>(100000,limits.maxDofs),"Flow degrees of freedom exceed max_dofs.");
    if(!step.wallVelocity.empty()) {
        need(step.wallVelocity.size()==nodes && !step.meshVelocity.empty(),"Expected ALE wall velocities in P2 row order.");
        for(const auto& v:step.wallVelocity) validate(v,s.dim);
    }
    if(!step.meshVelocity.empty()) {
        need(step.meshVelocity.size()==nodes,"ALE requires one mesh velocity per P2 node.");
        for(const auto& v:step.meshVelocity) validate(v,s.dim);
    }
    for(int j=1;j<=2;++j) {
        const auto field=j==1?step.previous:step.older;
        need(field.size()==nodes || (field.empty() && !a[j]),"Flow history requires one velocity per P2 node.");
        for(const auto& v:field) validate(v,s.dim);
    }
    s.surface=buildSpace(c,buildDomain(mesh,Entity::Boundary,{},h,check),2,check);
    completeSkin(mesh,check);
    regions(c,study,s,check);
    boundaries(c,study,step,s,solving,check);
    return s;
}
} // namespace penta::mp::flow_detail
