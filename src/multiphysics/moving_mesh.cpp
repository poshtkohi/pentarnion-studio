#include "penta/moving_restart.hpp"
#include "penta/interfaces.hpp"
#include <Eigen/SparseCholesky>
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id=std::size_t;
using Jacobian=std::array<Point,3>; // derivative columns
void require(bool ok,const char* why) {
    if (!ok) throw std::invalid_argument(why);
}
void poll(const Check& check,Id row=0) {
    if (check && !(row%64)) check();
}
Point diff(Point a,const Point& b) {
    for (int i=0;i<3;++i) a[i]-=b[i];
    return a;
}
double dot(const Point& a,const Point& b) {
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}
double norm(const Point& a) {return std::hypot(a[0],a[1],a[2]);}
EdgeKey edge(Id a,Id b) { return {std::min(a,b),std::max(a,b)}; }
void budget(const Component& c,const MotionStudy& m) {
    const auto& l=m.limits;
    const auto& mesh=c.mesh;
    require((mesh.dimension==2 || mesh.dimension==3) && !mesh.cells.empty() &&
        mesh.cells.size()<=l.maxCells && mesh.vertices.size()<=l.maxDofs &&
        mesh.cells.size()<=1000000 && mesh.vertices.size()<=1000000 &&
        mesh.cells.size()*4096+mesh.vertices.size()*512<=l.maxBytes,
        "Motion exceeds the cell, DOF or memory budget.");
    require((m.method=="laplace" || m.method=="elastic") &&
            m.poisson>-1 && m.poisson<.5 && m.minJacobian>0 && m.minJacobian<=1 &&
            m.remeshQuality>=0 && m.remeshQuality<=1 && l.tolerance>0 && l.tolerance<1,
            "Invalid mesh smoothing method, Poisson ratio, quality, Jacobian or tolerance.");
}
Space p2(const Component& c,const Check& check) {
    return buildSpace(c,domainSupport(c,Entity::Region,"",check),2,check);
}

void freeze(Component& c,const Check& check) {
    for (auto& sel:c.selections) if (sel.box) {
        auto rows=select(c.mesh,sel,check);
        if (sel.entity==Entity::Vertex || sel.entity==Entity::Edge) {
            sel.box.reset();
            sel.tags.clear();
            for (auto i:rows) sel.tags.push_back(int(i+1));
        } else sel.inherited=std::move(rows);
    }
}

// Reduced P2 Dirichlet problem. Explicitly moving boundaries take priority
// over the default stationary exterior, including shared edge DOFs.
std::vector<Point> smooth(const Component& c,const Space& s,const MotionStudy& m,
                          double time,const Check& check) {
    const int d=c.mesh.dimension;
    const Id n=s.points.size();
    require(d*n<=m.limits.maxDofs && m.boundaries.size()<=10000,"Too many mesh motion DOFs or boundary conditions.");
    std::vector<Point> x(n);
    std::vector<bool> fixed(n);
    auto visit=[&](const Facet& face,auto apply) {
        for (int i=0;i<d;++i) {
            apply(s.domain.local.at(face.nodes[i]));
            for (int j=i+1;j<d;++j) apply(s.edges.at(edge(face.nodes[i],face.nodes[j])));
        }
    };
    for (const auto& b:m.boundaries) {
        poll(check);
        require(b.p2Displacement.empty() || (b.p2Displacement.size()==n && !b.profile),
                "Expected a complete P2 displacement or a prescribed motion profile.");
        auto prescribe=[&](Id i) {
            const auto& p=s.points.at(i);
            Point value=!b.p2Displacement.empty()?b.p2Displacement.at(i):
                b.profile?b.profile(p,time):b.displacement;
            require(std::isfinite(norm(value)) && (d==3 || !value[2]),"Invalid mesh displacement.");
            if (fixed[i]) require(norm(diff(value,x[i]))<=1.e-12*std::max({1.e-10,norm(value),norm(x[i]),norm(p)}),
                                  "Inconsistent prescribed mesh motion on a shared node.");
            fixed[i]=true;
            x[i]=value;
        };
        if (b.selection.empty()) {
            for (const auto& face:c.mesh.boundary) visit(face,prescribe);
        } else {
            const Selection* selection=nullptr;
            for (const auto& a:c.selections) if (a.name==b.selection) {
                require(!selection,"Ambiguous mesh motion selection.");
                selection=&a;
            }
            require(selection && (selection->entity==Entity::Boundary || selection->entity==Entity::Interface),
                    "A moving selection must name a boundary or interface.");
            const auto& faces=selection->entity==Entity::Boundary?c.mesh.boundary:c.mesh.interfaces;
            for (auto row:select(c.mesh,*selection,check)) visit(faces.at(row),prescribe);
        }
    }
    for (const auto& face:c.mesh.boundary) visit(face,[&](Id i){fixed.at(i)=true;});
    std::vector<Id> unknown(n);
    Id k=0;
    for (Id i=0;i<n;++i) if (!fixed[i]) {unknown[i]=k; k+=d;}
    if (!k) return x;
    require(k<d*n,"Mesh smoothing needs prescribed motion or a fixed boundary.");
    const bool elastic=m.method=="elastic";
    const double lambda=2*m.poisson/(1-2*m.poisson);
    const Id width=d==2?6:10;
    const Id count=s.elements.size()*width*width*d*(elastic?d:1);
    require(64.*count+32.*std::pow(double(k),d==2?1.35:1.55)<=m.limits.maxBytes,
            "Mesh smoothing factorisation exceeds its memory budget.");
    std::vector<Eigen::Triplet<double>> triplets;
    triplets.reserve(count);
    Eigen::VectorXd rhs=Eigen::VectorXd::Zero(k);
    for (Id cell=0;cell<s.elements.size();++cell) {
        poll(check,cell);
        const auto& e=s.elements[cell];
        double local[30][30]{};
        for (const auto& q:quadrature(d,e.geometry.order==1?2:5)) {
            const auto pt=evaluateSpace(e,q.bary);
            const double w=pt.measure*q.weight;
            for (int i=0;i<e.count;++i) if (!fixed[e.nodes[i]]) for (int j=0;j<e.count;++j) {
                const auto& a=pt.gradients[i];
                const auto& b=pt.gradients[j];
                for (int r=0;r<d;++r) {
                    local[i*d+r][j*d+r]+=w*dot(a,b);
                    if (elastic) for (int t=0;t<d;++t)
                        local[i*d+r][j*d+t]+=w*(a[t]*b[r]+lambda*a[r]*b[t]);
                }
            }
        }
        for (int i=0;i<e.count;++i) if (!fixed[e.nodes[i]]) for (int r=0;r<d;++r) {
            const Id row=unknown[e.nodes[i]]+r;
            for (int j=0;j<e.count;++j) for (int t=0;t<d;++t) {
                const double v=local[i*d+r][j*d+t];
                const Id node=e.nodes[j];
                if (!v) continue;
                if (fixed[node]) rhs[row]-=v*x[node][t];
                else triplets.emplace_back(row,unknown[node]+t,v);
            }
        }
    }
    using Matrix=Eigen::SparseMatrix<double>;
    Matrix a(k,k);
    a.setFromTriplets(triplets.begin(),triplets.end());
    std::vector<Eigen::Triplet<double>>().swap(triplets);
    poll(check);
    Eigen::SimplicialLDLT<Matrix> solver(a);
    require(solver.info()==Eigen::Success && solver.vectorD().minCoeff()>0,
            "Mesh motion has an unconstrained or singular component.");
    const Eigen::VectorXd result=solver.solve(rhs);
    require(result.allFinite() && (a*result-rhs).norm()<=m.limits.tolerance*rhs.norm(),
            "Mesh motion did not reach the requested tolerance.");
    for (Id i=0;i<n;++i) if (!fixed[i]) for (int j=0;j<d;++j) x[i][j]=result[unknown[i]+j];
    return x;
}
Jacobian jacobian(const Geometry& g,const Bary& b) {
    const std::array<Point,4> derivative{{{-1,-1,-1},{1,0,0},{0,1,0},{0,0,1}}};
    const auto h=lagrange(g.dim,g.order,b,derivative);
    Jacobian a{};
    const int count=g.order==1?g.dim+1:(g.dim+1)*(g.dim+2)/2;
    for (int k=1;k<count;++k) {
        const auto offset=diff(g.nodes[k],g.nodes[0]);
        for (int j=0;j<g.dim;++j) for (int i=0;i<g.dim;++i)
            a[j][i]+=h.gradients[k][j]*offset[i];
    }
    return a;
}
double det(const Jacobian& j,int d) {
    const auto& [a,b,c]=j;
    const double z=a[0]*b[1]-a[1]*b[0];
    if (d==2) return z;
    return z*c[2]+(a[1]*b[2]-a[2]*b[1])*c[0]+(a[2]*b[0]-a[0]*b[2])*c[1];
}
double quality(const Jacobian& j,int d) {
    double sum=0;
    for (int i=0;i<d;++i) {
        sum+=dot(j[i],j[i]);
        for (int l=0;l<i;++l) {
            const auto edge=diff(j[i],j[l]);
            sum+=dot(edge,edge);
        }
    }
    const double volume=std::abs(det(j,d));
    return (d==2?2*std::sqrt(3.)*volume:12*std::pow(.5*volume,2./3))/sum;
}

// On a straight trajectory between geometry frames, det(J) is a polynomial
// in the interpolation fraction. Test the endpoints and its stationary
// points, including a possible orientation loss between two valid frames.
// Integrating its derivative gives the signed swept volume (discrete GCL).
double sweep(const Jacobian& a,const Jacobian& b,int d,double sign) {
    Jacobian delta{};
    for (int i=0;i<d;++i) delta[i]=diff(b[i],a[i]);
    double c[4]{};
    for (int mask=0;mask<(1<<d);++mask) {
        Jacobian term=a;
        int count=0;
        for (int i=0;i<d;++i) if (mask&(1<<i)) {term[i]=delta[i]; ++count;}
        c[count]+=sign*det(term,d);
    }
    auto validate=[&](double x) {
        if (x>=0 && x<=1) require(((c[3]*x+c[2])*x+c[1])*x+c[0]>0,
             "A moving element inverts inside the step. Reduce the time step or displacement.");
    };
    validate(0); validate(1);
    if (c[3]) {
        const double discriminant=c[2]*c[2]-3*c[1]*c[3];
        if (discriminant>=0) {
            const double q=-c[2]-std::copysign(std::sqrt(discriminant),c[2]);
            if (q) {validate(q/(3*c[3])); validate(c[1]/q);}
        }
    } else if (c[2]) validate(-c[1]/(2*c[2]));
    return c[1]+c[2]+c[3];
}
void inspect(const Space& original,const Space& previous,MovedMesh& out,const MotionStudy& m,const Check& check) {
    const auto& current=out.p2;
    const int d=current.domain.dimension;
    const double factor=d==2?current.domain.thickness/2:1./6;
    out.minJacobian=std::numeric_limits<double>::infinity();
    out.measure=current.measure;
    out.previousMeasure=previous.measure;
    long double total=0;
    for (Id i=0;i<current.elements.size();++i) {
        poll(check,i);
        const auto& g0=original.elements[i].geometry;
        const auto& ga=previous.elements[i].geometry;
        const auto& gb=current.elements[i].geometry;
        const bool curved=g0.order==2 || ga.order==2 || gb.order==2;
        double ratio=std::numeric_limits<double>::infinity(),qmin=1;
        auto sample=[&](const Bary& p) {
            const auto ref=det(jacobian(g0,p),d);
            auto a=jacobian(ga,p),b=jacobian(gb,p);
            const auto r=det(b,d)/ref;
            require(std::isfinite(r) && r>=m.minJacobian,
                    "Moving mesh inversion or Jacobian below the motion limit.");
            ratio=std::min(ratio,r);
            qmin=std::min(qmin,quality(b,d));
            return sweep(a,b,d,std::copysign(1.,ref));
        };
        long double swept=0;
        for (const auto& q:quadrature(d,curved?5:1)) swept+=factor*q.weight*sample(q.bary);
        if (curved) for (int j=0;j<=d;++j) {
            Bary b{}; b[j]=1;
            sample(b);
        }
        out.jacobian.push_back(ratio); out.quality.push_back(qmin);
        out.minJacobian=std::min(out.minJacobian,ratio);
        out.minQuality=std::min(out.minQuality,qmin);
        const double old=previous.elements[i].measure,now=current.elements[i].measure;
        const double error=std::abs(double(now-old-swept))/std::max(now,old);
        require(std::isfinite(error),"Nonfinite discrete geometric conservation error.");
        out.gclError=std::max(out.gclError,error);
        total+=swept;
    }
    out.sweptVolume=double(total);
    out.needsRemesh=out.minQuality<m.remeshQuality;
}
void compatible(const Component& ref,const Component& old) {
    auto same=[](const auto& a,const auto& b) {
        return a.size()==b.size() && std::equal(a.begin(),a.end(),b.begin(),[](auto& x,auto& y) {
            return x.tag==y.tag && x.nodes==y.nodes;
        });
    };
    const auto& a=ref.mesh;
    const auto& b=old.mesh;
    require(a.dimension==b.dimension && a.vertices.size()==b.vertices.size() &&
            same(a.cells,b.cells) && same(a.boundary,b.boundary) && same(a.interfaces,b.interfaces),
            "Mesh motion requires identical reference and previous topology.");
}
} // namespace

namespace {
MovedMesh placeMesh(const Component& ref,const MotionStudy& m,const Space& original,
                    const Space* previous,double dt,std::vector<Point> displacement,const Check& check) {
    MovedMesh out;
    out.component=ref;
    auto& mesh=out.component.mesh;
    freeze(out.component,check);
    out.p2Displacement=std::move(displacement);
    const double unit=scaleToSI(ref.lengthUnit,"m");
    auto moved=[&](Id i) {
        Point p{};
        for (int k=0;k<3;++k) p[k]=(original.points[i][k]+out.p2Displacement[i][k])/unit;
        return p;
    };
    require(original.domain.vertices.size()==mesh.vertices.size(),"Unused moving mesh vertex.");
    out.displacement.resize(mesh.vertices.size());
    for (Id v=0;v<mesh.vertices.size();++v) {
        const auto i=original.domain.local.at(v);
        mesh.vertices[v]=moved(i);
        out.displacement[v]=out.p2Displacement.at(i);
    }
    for (const auto& [key,i]:original.edges) {
        const auto p=moved(i);
        const auto& a=mesh.vertices[key[0]];
        const auto& b=mesh.vertices[key[1]];
        Point middle{};
        for (int k=0;k<3;++k) middle[k]=std::midpoint(a[k],b[k]);
        if (norm(diff(p,middle))>1.e-13*norm(diff(b,a)) || mesh.midpoints.contains(key))
            mesh.midpoints[key]=p;
    }
    out.p2=p2(out.component,check);
    const Space& old=previous?*previous:out.p2;
    inspect(original,old,out,m,check);
    for (Id i=0;i<out.p2.points.size();++i) {
        auto v=diff(out.p2.points[i],old.points[i]);
        if (dt) for (auto& x:v) x/=dt;
        else v={};
        require(std::isfinite(norm(v)),"Nonfinite mesh velocity.");
        out.p2Velocity.push_back(v);
    }
    for (auto i:original.domain.local) out.velocity.push_back(out.p2Velocity.at(i));
    poll(check);
    return out;
}
} // namespace

MovedMesh restoreMesh(const Component& ref,const MotionStudy& m,std::span<const Point> displacement,
                      const Check& check) {
    poll(check);
    budget(ref,m);
    const auto original=p2(ref,check);
    const int d=ref.mesh.dimension;
    require(displacement.size()==original.points.size() && d*displacement.size()<=m.limits.maxDofs,
            "Stored mesh displacement must match the complete reference P2 space.");
    for (const auto& p:displacement)
        require(std::isfinite(norm(p)) && (d==3 || !p[2]),"Invalid saved mesh displacement.");
    return placeMesh(ref,m,original,nullptr,0.,{displacement.begin(),displacement.end()},check);
}

MovedMesh moveMesh(const Component& ref,const MotionStudy& m,double time,
                   const Component* previous,double previousTime,const Check& check) {
    poll(check);
    budget(ref,m);
    require(std::isfinite(time) && std::isfinite(previousTime) && std::isfinite(time-previousTime)
            && (time>previousTime || (!previous && time==previousTime)),
            "Invalid mesh motion time interval.");
    if (previous) compatible(ref,*previous);
    const auto original=p2(ref,check);
    Space saved;
    if (previous) saved=p2(*previous,check);
    const auto& old=previous?saved:original;
    require(original.points.size()==old.points.size() && original.domain.thickness==old.domain.thickness,
            "Changed P2 topology or thickness in motion history.");
    // An instantaneous placement (initial condition or checkpoint) has
    // no prescribed path from the original geometry and sweeps no volume.
    return placeMesh(ref,m,original,time>previousTime?&old:nullptr,time-previousTime,
                     smooth(ref,original,m,time,check),check);
}
namespace {
void inherit(Component& c,const Refinement& r) {
    for (auto& sel:c.selections) {
        require(sel.entity!=Entity::Edge,"Cannot carry an indexed edge selection across mesh refinement.");
        if (sel.inherited.empty()) continue;
        const auto& parents=sel.entity==Entity::Region?r.cellParents:
                            sel.entity==Entity::Boundary?r.boundaryParents:r.interfaceParents;
        std::vector<Id> selected;
        for (Id i=0;i<parents.size();++i)
            if (std::binary_search(sel.inherited.begin(),sel.inherited.end(),parents[i])) selected.push_back(i);
        sel.inherited=std::move(selected);
    }
}

// Curved surface quadrature can change under subdivision. Correct the
// small discrepancy separately on every connected membrane. Weight by the
// local absolute concentration to avoid creating tracer at empty nodes.
void conserveMembranes(const Space& coarse,const Space& fine,const std::vector<double>& values,
                       std::vector<double>& next,const Check& check) {
    std::vector<Id> parent(next.size());
    std::iota(parent.begin(),parent.end(),0);
    auto root=[&](Id i) {
        while (parent[i]!=i) {parent[i]=parent[parent[i]];i=parent[i];}
        return i;
    };
    for (Id i=0;i<fine.elements.size();++i) {
        poll(check,i);
        const auto& e=fine.elements[i];
        for (int j=1;j<e.count;++j) parent[root(e.nodes[j])]=root(e.nodes[0]);
    }
    std::vector<long double> defect(next.size()),mass(next.size());
    for (Id i=0;i<values.size();++i) {
        const Id node=fine.domain.local.at(coarse.domain.vertices[i]);
        require(node<next.size(),"A curved remesh lost a parent membrane node.");
        defect[root(node)]+=coarse.weights[i]*values[i];
    }
    for (Id i=0;i<next.size();++i) {
        const auto amount=fine.weights[i]*next[i];
        defect[root(i)]-=amount;
        mass[root(i)]+=std::abs(amount);
    }
    for (Id i=0;i<next.size();++i) {
        const auto k=root(i);
        if (mass[k]) next[i]+=double(std::abs(next[i])*defect[k]/mass[k]);
    }
}

// Rezone free interior nodes only on affine single-material stars.
// Accept only an improvement of the worst mean ratio in the star. The
// local P1 correction below preserves each field's integral on that star.
void improve(Mesh& m,std::vector<RemeshField>& fields,const Check& check) {
    if (!m.midpoints.empty()) return;
    const int d=m.dimension;
    const Id n=m.vertices.size();
    std::vector<bool> fixed(n);
    for (const auto* faces:{&m.interfaces,&m.boundary})
        for (const auto& f:*faces) for (int j=0;j<d;++j) fixed[f.nodes[j]]=true;
    std::vector<std::vector<Id>> incident(n);
    for (Id i=0;i<m.cells.size();++i) for (int j=0;j<=d;++j)
        incident[m.cells[i].nodes[j]].push_back(i);
    // Whole-volume fields have common ordering. Restrict rezoning to
    // that case so a separately selected material cannot drift.
    for (const auto& field:fields) if (field.location==Entity::Region && !field.selection.empty()) return;
    const auto local=buildDomain(m,Entity::Region,{},1,check).local;
    auto gradient=[&](const Cell& e) {
        Jacobian j{};
        for (int l=0;l<d;++l) j[l]=diff(m.vertices[e.nodes[l+1]],m.vertices[e.nodes[0]]);
        return j;
    };
    for (Id i=0;i<n;++i) {
        poll(check,i);
        const auto& star=incident[i];
        if (fixed[i] || star.empty()) continue;
        auto tag=m.cells[star.front()].tag;
        Point trial{};
        std::vector<double> start;
        double before=1;
        bool same=true;
        for (auto row:star) {
            const auto& e=m.cells[row];
            same&=e.tag==tag;
            const auto j=gradient(e);
            start.push_back(det(j,d));
            before=std::min(before,quality(j,d));
            for (int k=0;k<=d;++k) if (e.nodes[k]!=i)
                for (int a=0;a<d;++a) trial[a]+=m.vertices[e.nodes[k]][a]/(d*star.size());
        }
        if (!same) continue;
        auto old=m.vertices[i];
        m.vertices[i]=trial;
        double after=1,volume=0;
        std::vector<double> change;
        for (Id k=0;k<star.size();++k) {
            auto j=gradient(m.cells[star[k]]);
            auto v=det(j,d);
            if (!(v/start[k]>0)) {after=0;break;}
            after=std::min(after,quality(j,d));
            change.push_back(std::abs(start[k])-std::abs(v));
            volume+=std::abs(v);
        }
        if (!(after>before+1e-10)) {m.vertices[i]=old;continue;}
        for (auto& f:fields) if (f.location==Entity::Region) {
            long double amount=0;
            for (Id k=0;k<star.size();++k) for (int l=0;l<=d;++l)
                amount+=change[k]*f.values.at(local.at(m.cells[star[k]].nodes[l]));
            f.values.at(local.at(i))+=double(amount/volume);
        }
    }
}
} // namespace

Space movingSpace(const Component& c,Entity location,const std::string& selection,const Check& check) {
    require(location==Entity::Region || location==Entity::Boundary || location==Entity::Interface,
            "Moving fields require a domain or a surface.");
    if (location==Entity::Region || !selection.empty())
        return buildSpace(c,domainSupport(c,location,selection,check),1,check);
    Component membrane;
    membrane.lengthUnit=c.lengthUnit;
    membrane.thickness=c.thickness;
    membrane.mesh=c.mesh;
    membrane.selections.push_back({"membrane",location,{},{}});
    return buildSpace(c,domainSupport(membrane,location,"membrane",check),1,check);
}

MovingRemesh remeshMoving(const MovedMesh& motion,const MotionStudy& m,
                          std::span<const RemeshField> data,const Check& check,const Component* reference) {
    poll(check);
    const auto& c=motion.component;
    budget(c,m);
    require(motion.quality.size()==c.mesh.cells.size() && data.size()<=128,"Invalid remesh data.");
    MovingRemesh out;
    out.component=c;
    freeze(out.component,check);
    if (reference) {
        compatible(c,*reference);
        out.reference=*reference;
        freeze(out.reference,check);
    }
    std::vector<Id> marked;
    for (Id i=0;i<motion.quality.size();++i) {
        const double q=motion.quality[i];
        require(q>0 && q<=1,"Only valid moving meshes can be refined.");
        if (q<m.remeshQuality) marked.push_back(i);
    }
    Refinement r;
    if (!marked.empty()) {
        r=refineMesh(c.mesh,marked,m.limits,check);
        require(4096*r.mesh.cells.size()+r.mesh.vertices.size()*(512+data.size()*32)<=m.limits.maxBytes,
                "Moving mesh refinement exceeds its memory budget.");
        if (reference) {
            // Use the very same split diagonals in material coordinates.
            // A fresh call to refineMesh could choose a different diagonal.
            for (Id i=0;i<r.parents.size();++i) {
                auto [a,b]=r.parents[i];
                for (int j=0;j<3;++j) r.mesh.vertices[i][j]=std::midpoint(
                    reference->mesh.vertices[a][j],reference->mesh.vertices[b][j]);
            }
            curveChildren(reference->mesh,r,check);
            inherit(out.reference,r);
            out.reference.mesh=r.mesh;
            r.mesh.midpoints.clear();
            for (Id i=0;i<r.parents.size();++i) {
                auto [a,b]=r.parents[i];
                for (int j=0;j<3;++j) r.mesh.vertices[i][j]=std::midpoint(c.mesh.vertices[a][j],c.mesh.vertices[b][j]);
            }
        }
        curveChildren(c.mesh,r,check);
        inherit(out.component,r);
        out.component.mesh=std::move(r.mesh);
        out.remeshed=true;
    }
    auto support=[&](const Component& comp,const RemeshField& field) {
        return movingSpace(comp,field.location,field.selection,check);
    };
    Id dofs=0;
    for (const auto& field:data) {
        auto coarse=support(c,field);
        auto fine=support(out.component,field);
        dofs+=fine.points.size();
        require(dofs<=m.limits.maxDofs,"Remeshed scalar fields exceed the DOF budget.");
        out.before.push_back(integrate(coarse,field.values,check));
        // Refinement is constructed here on the parent map. Its new
        // vertices are material midpoints even when a boundary bows in
        // space. Use exact reference P1 weights to avoid a spatial search.
        require(field.values.size()==coarse.points.size(),"Wrong number of values to transfer.");
        std::vector<double> next;
        next.reserve(fine.points.size());
        for (auto v:fine.domain.vertices) {
            const auto [a,b]=out.remeshed?r.parents.at(v):EdgeKey{v,v};
            const Id i=coarse.domain.local.at(a),j=coarse.domain.local.at(b);
            require(i<field.values.size() && j<field.values.size(),"Inconsistent remeshed field support.");
            next.push_back(std::midpoint(field.values[i],field.values[j]));
        }
        if (out.remeshed && field.location!=Entity::Region && !c.mesh.midpoints.empty())
            conserveMembranes(coarse,fine,field.values,next,check);
        out.fields.push_back({field.location,field.selection,std::move(next)});
    }
    if (out.remeshed && !reference) improve(out.component.mesh,out.fields,check);
    for (Id i=0;i<out.fields.size();++i) {
        auto& field=out.fields[i];
        auto fine=support(out.component,field);
        const double amount=integrate(fine,field.values,check);
        out.after.push_back(amount);
        long double mass=0;
        for (Id j=0;j<field.values.size();++j) mass+=std::abs(fine.weights[j]*field.values[j]);
        require(std::abs(amount-out.before[i])<=1.e-10L*std::max(mass,std::abs((long double)out.before[i])),
                "Conservative transfer failed the mass balance check.");
    }
    poll(check);
    return out;
}

MotionRestart restoreMotion(const Component& reference,const MotionStudy& study,
                            std::span<const double> times,Id maxRemeshes,const Check& check) {
    poll(check);
    require(!times.empty() && times.size()<=100000 && times.front()==0.,
            "Motion restart needs an accepted time history starting at zero.");
    for (Id i=1;i<times.size();++i)
        require(std::isfinite(times[i]) && times[i]>times[i-1],
                "Saved motion times must be finite and strictly increasing.");
    budget(reference,study);
    MotionRestart state;
    state.reference=reference;
    Component previous;
    for (Id i=0;i<times.size();++i) {
        auto current=moveMesh(state.reference,study,times[i],i?&previous:nullptr,i?times[i-1]:0.,check);
        // A checkpoint contains fields on this mesh. Leave its pending
        // trigger for the next step, when the host supplies those fields.
        if (i+1==times.size()) {
            state.accepted=std::move(current);
            break;
        }
        if (current.needsRemesh && state.remeshes<maxRemeshes) {
            auto split=remeshMoving(current,study,{},check,&state.reference);
            state.reference=std::move(split.reference);
            previous=std::move(split.component);
            ++state.remeshes;
        } else previous=std::move(current.component);
    }
    return state;
}
} // namespace penta::mp
