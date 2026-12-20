#include "flow_transport_internal.hpp"
#include <Eigen/SparseLU>
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id=std::size_t;
using Face=std::array<Id,3>;
using Triplet=Eigen::Triplet<double>;
using Sparse=Eigen::SparseMatrix<double>;

void require(bool ok,const char* msg) {
    if (!ok) throw std::invalid_argument(msg);
}
void poll(const Check& check,Id i) {
    if (check && !(i%128)) check();
}
double finite(double v) {
    require(std::isfinite(v),"Nonfinite transport datum, residual or derivative.");
    return v;
}
double dot(Point v,Point w) {
    return v[0]*w[0]+v[1]*w[1]+v[2]*w[2];
}
void add(Point& v,const Point& w,double factor) {
    for (int a=0;a<3;++a) v[a]+=factor*w[a];
}
void validate(const Component& c,const Space& s,std::span<const Point> velocity,
              const FlowTransport& f,std::span<const double> x,const TransportTime& t,const Check& check) {
    const auto n=s.domain.points.size(),m=s.elements.size();
    const int d=c.mesh.dimension;
    require((d==2 || d==3) && d==s.domain.dimension && s.domain.corners==d+1 &&
            s.domain.location==Entity::Region && s.order==2 && m && n &&
            m==s.domain.elements.size() && n==s.domain.vertices.size() &&
            s.points.size()==velocity.size() && s.points.size()>=n && n==x.size(),
            "Transport needs P2 volume velocity and a scalar on its P1 corner nodes.");
    require(n<=f.limits.maxDofs && m<=f.limits.maxCells && n<=1000000 && m<=1000000 &&
            s.points.size()<=10*m && f.boundaries.size()<=(d+1)*m &&
            n*256+m*512<=f.limits.maxBytes,"Flow transport exceeds the mesh or memory budget.");
    require(finite(f.capacity)>0 && finite(f.diffusion)>0 && finite(f.decay)>=0 &&
            finite(f.limits.tolerance)>0 && f.limits.tolerance<1,
            "Transport requires positive capacity and diffusion, nonnegative decay and a relative tolerance in (0,1).");
    finite(f.source);
    finite(f.mobility);
    for (auto a:f.drift) finite(a);
    require(d==3 || f.drift[2]==0,"Planar transport does not accept z drift.");
    require((!f.mobility && f.potential.empty()) || f.potential.size()==n,
            "Electric drift requires one potential per P1 corner.");
    require(finite(t.a0)>=0 && finite(t.a1)<=0 && finite(t.a2)>=0 &&
            std::abs(t.a0+t.a1+t.a2)<=1e-11*std::max(t.a0,t.a2) &&
            (!t.a1 || t.previous.size()==n) && (!t.a2 || t.older.size()==n),
            "Use stationary transport or consistent backward derivative coefficients and P1 histories.");
    for (Id i=0;i<velocity.size();++i) {
        poll(check,i);
        for (auto v:velocity[i]) finite(v);
        require(d==3 || velocity[i][2]==0,"Planar transport does not accept z velocity.");
        if (i<n) {
            finite(x[i]);
            if (t.a1) finite(t.previous[i]);
            if (t.a2) finite(t.older[i]);
            if (!f.potential.empty()) finite(f.potential[i]);
        }
    }
    for (const auto& e:s.elements) {
        require(e.order==2 && e.geometry.dim==d && e.count==(d+1)*(d+2)/2 && e.measure>0,
                "Transport requires a complete quadratic velocity space.");
        for (int i=0;i<e.count;++i)
            require(e.nodes[i]<(i<=d?n:velocity.size()),"Invalid velocity connectivity.");
    }
}

// Each specified facet is integrated from its owning volume element,
// independent of CAD winding and even on a curved, tagged interface.
struct Side { Id condition,cell=noDomainIndex; int opposite=0; };
struct Prescription { double value=0,measure=0; };
struct Piece { Id node,condition; double weight; };
struct Surface {
    std::vector<Side> sides;
    std::vector<Prescription> fixed;
    std::vector<Piece> shares;
};

Face canonical(Face f,int d) {
    if (d==2) f[2]=0;
    std::sort(f.begin(),f.end());
    return f;
}
double datum(const TransportBoundary& b,const Point& x) {
    return finite(b.profile?b.profile(x):b.value);
}
// A face quadrature weight in physical units is
// d * volume_measure * |grad(lambda_opposite)| times its reference weight.
template<class Fn>
void faceRule(const SpaceElement& e,int omit,Fn fn) {
    const int d=e.geometry.dim;
    for (const auto& q:quadrature(d-1,e.geometry.order==1?5:7)) {
        Bary b{};
        for (int i=0,k=0;i<=d;++i) if (i!=omit) b[i]=q.bary[k++];
        const auto g=mapGeometry(e.geometry,b);
        auto normal=g.gradients[omit];
        const double length=std::hypot(normal[0],normal[1],normal[2]);
        for (double& x:normal) x/=-length;
        fn(b,g,normal,q.weight*d*g.measure*length);
    }
}
Surface boundary(const Component& c,const Space& s,const FlowTransport& f,const Check& check) {
    const auto n=s.domain.points.size();
    const int d=c.mesh.dimension;
    Surface result;
    result.fixed.resize(n);
    std::map<Face,Side> requested;
    for (Id i=0;i<f.boundaries.size();++i) {
        poll(check,i);
        const auto& b=f.boundaries[i];
        const auto& facets=b.onInterface?c.mesh.interfaces:c.mesh.boundary;
        require(!b.facets.empty() && (b.type=="fixed" || b.type=="flux" || b.type=="insulated" ||
                b.type=="inlet" || b.type=="outlet" || b.type=="robin"),
                "A transport condition needs a known type and a nonempty facet selection.");
        require(finite(b.coefficient)>=0 && (b.type=="robin" || b.coefficient==0),
                "Only a Robin condition takes a nonnegative transfer coefficient.");
        finite(b.value);
        for (auto j:b.facets) {
            poll(check,requested.size());
            require(j<facets.size() && requested.size()<(d+1)*s.elements.size(),
                    "Transport boundary index outside its support.");
            require(requested.emplace(canonical(facets[j].nodes,d),Side{i}).second,
                    "Repeated transport boundary facet.");
        }
    }
    if (requested.empty()) return result;
    for (Id k=0;k<s.elements.size();++k) {
        poll(check,k);
        const auto& e=s.elements[k];
        for (int omit=0;omit<=d;++omit) {
            Face key{};
            for (int i=0,j=0;i<=d;++i)
                if (i!=omit) key[j++]=s.domain.vertices[e.nodes[i]];
            const auto it=requested.find(canonical(key,d));
            if (it==requested.end()) continue;
            auto& side=it->second;
            require(side.cell==noDomainIndex,"An internal transport face must border the fluid on one side only.");
            side.cell=k;
            side.opposite=omit;
        }
    }
    for (const auto& [key,side]:requested) {
        poll(check,result.sides.size()+result.shares.size());
        require(side.cell!=noDomainIndex,"A transport boundary does not border the fluid.");
        const auto& b=f.boundaries[side.condition];
        if (b.type=="insulated") continue;
        if (b.type!="fixed") {
            result.sides.push_back(side);
            continue;
        }
        const auto& e=s.elements[side.cell];
        Bary areas{};
        faceRule(e,side.opposite,[&](const Bary& phi,const auto&,const Point&,double w) {
            for (int j=0;j<=d;++j) areas[j]+=phi[j]*w;
        });
        for (int j=0;j<=d;++j) if (j!=side.opposite) {
            const auto node=e.nodes[j];
            auto& p=result.fixed[node];
            const auto value=datum(b,s.domain.points[node]);
            require(!p.measure || std::abs(value-p.value)<=1e-12*std::max({1.,std::abs(p.value),std::abs(value)}),
                    "Conflicting fixed transport values at a shared node.");
            p.value=value;
            p.measure+=areas[j];
            result.shares.push_back({node,side.condition,areas[j]});
        }
    }
    return result;
}

Point advection(const FlowTransport& f,const SpaceElement& e,std::span<const Point> velocity,
                const Basis& p2,const GeometryPoint& g) {
    Point w=f.drift;
    for (int k=0;k<e.count;++k) add(w,velocity[e.nodes[k]],p2.values[k]);
    if (f.mobility) for (int j=0;j<=e.geometry.dim;++j)
        add(w,g.gradients[j],-f.mobility*f.potential[e.nodes[j]]);
    return w;
}

struct ElementBlock {
    Bary residual{};
    double A[4][4]{};
    Point B[4][10]{};
    void scatter(const SpaceElement& e,const Surface& surface,TransportResult& result,
                 const EmitTransportEntry& scalar,const EmitTransportEntry& velocity) const {
        const int d=e.geometry.dim;
        for (int i=0;i<=d;++i) {
            const auto row=e.nodes[i];
            result.residual[row]+=finite(residual[i]);
            if (surface.fixed[row].measure) continue;
            if (scalar) for (int j=0;j<=d;++j) if (A[i][j]) scalar(row,e.nodes[j],finite(A[i][j]));
            if (velocity) for (int j=0;j<e.count;++j) for (int a=0;a<d;++a)
                if (B[i][j][a]) velocity(row,e.nodes[j]*d+a,finite(B[i][j][a]));
        }
    }
};

// The test is P1, the same as the mixed flow pressure. Thus a constant
// inlet transported by a weakly incompressible velocity cancels the
// advective boundary term row by row without vertex averaging of velocity.
// The streamline residual and gradient terms sum to zero on each cell.
TransportResult assemble(const Space& s,std::span<const Point> velocity,const FlowTransport& f,
                         std::span<const double> x,const TransportTime& t,const Surface& surface,
                         const EmitTransportEntry& scalar,const EmitTransportEntry& momentum,const Check& check) {
    const double C=f.capacity,D=f.diffusion,lambda=f.decay;
    const int d=s.domain.dimension;
    TransportResult out;
    out.values.assign(x.begin(),x.end());
    out.residual.resize(x.size());
    out.boundaryFlux.resize(f.boundaries.size());
    long double storage=0,inventory=0,decay=0,source=0;
    for (Id cell=0;cell<s.elements.size();++cell) {
        poll(check,cell);
        const auto& e=s.elements[cell];
        ElementBlock block;
        for (const auto& q:quadrature(d,e.geometry.order==1?5:7)) {
            const auto& phi=q.bary;
            const auto g=mapGeometry(e.geometry,phi);
            const auto shape=lagrange(d,2,phi,g.gradients);
            const double weight=q.weight*g.measure;
            const auto u=advection(f,e,velocity,shape,g);
            double c=0,dt=0,scale=0;
            Point grad{};
            Bary adv{};
            for (int i=0;i<=d;++i) {
                const Id node=e.nodes[i];
                c+=phi[i]*x[node];
                if (t.a0) {
                    // Write the BDF combination in differences for nearly
                    // constant, high-background temperature histories.
                    dt+=phi[i]*(t.a0*(x[node]-t.previous[node])+
                          (t.a2?t.a2*(t.older[node]-t.previous[node]):0.));
                }
                add(grad,g.gradients[i],x[node]-x[e.nodes[0]]);
                scale+=dot(g.gradients[i],g.gradients[i]);
                adv[i]=dot(g.gradients[i],u);
            }
            inventory+=weight*C*c;
            storage+=weight*C*dt;
            decay+=weight*lambda*c;
            source+=weight*f.source;
            const double tau=f.stabilize?1./std::hypot(t.a0+lambda/C,D*scale/C,std::sqrt(dot(u,u)*scale)):0;
            const double base=C*dt+lambda*c-f.source;
            const double strong=base+C*dot(u,grad);
            for (int i=0;i<=d;++i) {
                const auto& gi=g.gradients[i];
                const double stream=tau*adv[i];
                block.residual[i]+=weight*(phi[i]*base + D*dot(gi,grad) - C*adv[i]*c + stream*strong);
                if (scalar) for (int j=0;j<=d;++j)
                    block.A[i][j]+=weight*((phi[i]+stream)*(C*t.a0+lambda)*phi[j]
                              + D*dot(gi,g.gradients[j]) + C*(stream*adv[j]-adv[i]*phi[j]));
                if (momentum) {
                    // Include the derivative of the streamline timescale.
                    Point dw{};
                    add(dw,gi,tau*strong-C*c);
                    add(dw,grad,C*stream);
                    add(dw,u,-scale*tau*tau*stream*strong);
                    for (int j=0;j<e.count;++j) add(block.B[i][j],dw,weight*shape.values[j]);
                }
            }
        }
        block.scatter(e,surface,out,scalar,momentum);
    }
    out.inventory=finite(double(inventory));
    out.storage=finite(double(storage));
    out.decay=finite(double(decay));
    out.source=finite(double(source));
    for (Id k=0;k<surface.sides.size();++k) {
        poll(check,k);
        const auto& side=surface.sides[k];
        const auto& b=f.boundaries[side.condition];
        const auto& e=s.elements[side.cell];
        ElementBlock block;
        faceRule(e,side.opposite,[&](const Bary& phi,const GeometryPoint& g,const Point& normal,double weight) {
            const auto shape=lagrange(d,2,phi,g.gradients);
            double c=0;
            for (int j=0;j<=d;++j) c+=phi[j]*x[e.nodes[j]];
            double flux=0,derivative=0,dnormal=0;
            if (b.type=="robin") {
                flux=b.coefficient*(c-datum(b,g.point));
                derivative=b.coefficient;
            } else if (b.type=="flux") flux=-datum(b,g.point);
            else {
                const auto u=advection(f,e,velocity,shape,g);
                const double speed=dot(normal,u);
                const bool prescribed=b.type=="inlet" && speed<0;
                dnormal=C*(prescribed?datum(b,g.point):c);
                flux=dnormal*speed;
                derivative=prescribed?0:C*speed;
            }
            out.boundaryFlux[side.condition]+=weight*flux;
            for (int i=0;i<=d;++i) if (phi[i]!=0) {
                const double w=weight*phi[i];
                block.residual[i]+=w*flux;
                if (scalar && derivative) for (int j=0;j<=d;++j)
                    block.A[i][j]+=w*derivative*phi[j];
                if (momentum && dnormal) for (int j=0;j<e.count;++j)
                    add(block.B[i][j],normal,w*dnormal*shape.values[j]);
            }
        });
        block.scatter(e,surface,out,scalar,momentum);
    }
    // Reactions are the missing boundary terms of the physical residual,
    // before replacing prescribed rows by identity rows.
    for (const auto& p:surface.shares)
        out.boundaryFlux[p.condition]-=out.residual[p.node]*p.weight/surface.fixed[p.node].measure;
    for (Id i=0;i<x.size();++i) {
        finite(out.residual[i]);
        if (surface.fixed[i].measure) {
            out.residual[i]=finite(x[i]-surface.fixed[i].value);
            if (scalar) scalar(i,i,1);
        }
    }
    for (Id i=0;i<out.boundaryFlux.size();++i) {
        const double rate=finite(out.boundaryFlux[i]);
        if (f.boundaries[i].type=="robin") out.uptake+=rate;
        else if (rate<0) out.inflow-=rate;
        else out.outflow+=rate;
    }
    out.balance=finite(out.storage+out.decay+out.uptake+out.outflow-out.inflow-out.source);
    if (check) check();
    return out;
}
} // namespace

TransportResult linearizeTransport(const Component& c,const Space& s,std::span<const Point> velocity,
    const FlowTransport& f,std::span<const double> x,const TransportTime& time,
    const EmitTransportEntry& scalar,const EmitTransportEntry& momentum,const Check& check) {
    validate(c,s,velocity,f,x,time,check);
    const auto surface=boundary(c,s,f,check);
    return assemble(s,velocity,f,x,time,surface,scalar,momentum,check);
}

// With no storage or decay, an insulated component has an unspecified
// total amount. Its scalar tangent has a left null vector of ones because
// conservative cell terms sum to zero. Check each connected component,
// including when the initial residual is zero and no solve would be needed.
void flow_detail::requireTransportAnchors(const Space& s,std::span<const Triplet> entries,const Check& check) {
    const Id n=s.domain.points.size();
    std::vector<Id> parent(n);
    for (Id i=0;i<n;++i) parent[i]=i;
    auto root=[&](Id i) {
        while (parent[i]!=i) {parent[i]=parent[parent[i]];i=parent[i];}
        return i;
    };
    for (Id i=0;i<s.elements.size();++i) {
        poll(check,i);
        const auto& e=s.elements[i];
        for (int j=1;j<s.domain.corners;++j) parent[root(e.nodes[j])]=root(e.nodes[0]);
    }
    std::vector<long double> net(n),scale(n);
    std::vector<bool> unit(n),other(n),constrained(n);
    for (Id i=0;i<entries.size();++i) {
        poll(check,i);
        const auto& e=entries[i];
        const Id row=e.row(),col=e.col();
        if (row>=n || col>=n) continue;
        net[col]+=e.value();
        scale[col]+=std::abs(e.value());
        // Essential rows emit exactly one unit entry. Even at a very
        // large conductivity that unit must count as a constraint.
        if (row==col && e.value()==1.) unit[row]=true;
        else other[row]=true;
    }
    for (Id i=0;i<n;++i)
        if ((unit[i] && !other[i]) || std::abs(net[i])>1.e-13*scale[i])
            constrained[root(i)]=true;
    for (Id i=0;i<n;++i) if (!constrained[root(i)])
        throw std::invalid_argument("Unanchored steady transport component. Prescribe a value, open an outlet or use a transient.");
}

TransportResult solveTransport(const Component& c,const Space& s,std::span<const Point> velocity,
                               const FlowTransport& f,const TransportTime& time,const Check& check) {
    const Id n=s.domain.points.size();
    require(n<=f.limits.maxDofs && n<=1000000,"Transport DOF limit exceeded.");
    std::vector<double> x(n);
    validate(c,s,velocity,f,x,time,check);
    const auto surface=boundary(c,s,f,check);
    const Id corners=s.domain.corners;
    const Id entries=s.elements.size()*corners*corners+surface.sides.size()*(corners-1)*(corners-1)+n;
    const double fill=std::pow(double(n),s.domain.dimension==2?1.35:1.55);
    require(80.*entries+32*fill+640.*n<=f.limits.maxBytes,
            "Transport sparse solve exceeds its estimated memory budget. Use a coarser mesh.");
    std::vector<Triplet> data;
    data.reserve(entries);
    const auto rhs=assemble(s,velocity,f,x,time,surface,
        [&](Id i,Id j,double a) {data.emplace_back(int(i),int(j),a);},{},check);
    if (!time.a0 && !f.decay) flow_detail::requireTransportAnchors(s,data,check);
    Sparse matrix(n,n);
    matrix.setFromTriplets(data.begin(),data.end());
    std::vector<Triplet>().swap(data);
    // Scale rows to avoid mixing a unit diagonal on prescribed rows with
    // SI rates that can be many orders of magnitude smaller.
    Eigen::VectorXd scale=Eigen::VectorXd::Zero(n),load(n);
    for (int j=0;j<matrix.cols();++j) for (Sparse::InnerIterator it(matrix,j);it;++it)
        scale[it.row()]=std::max(scale[it.row()],std::abs(finite(it.value())));
    for (Id i=0;i<n;++i) {
        require(scale[i]>0,"Transport matrix contains an undetermined node.");
        load[i]=finite(-rhs.residual[i]/scale[i]);
    }
    for (int j=0;j<matrix.cols();++j) for (Sparse::InnerIterator it(matrix,j);it;++it)
        it.valueRef()/=scale[it.row()];
    if (check) check();
    Eigen::SparseLU<Sparse> factor;
    factor.compute(matrix);
    require(factor.info()==Eigen::Success,"Cannot factor the transport system. Check scalar constraints.");
    if (check) check();
    Eigen::VectorXd solution=factor.solve(load);
    require(factor.info()==Eigen::Success && solution.allFinite(),"Transport solve failed.");
    std::copy_n(solution.data(),n,x.data());
    auto result=assemble(s,velocity,f,x,time,surface,{},{},check);
    for (int iteration=0;;++iteration) {
        Eigen::VectorXd defect(n);
        for (Id i=0;i<n;++i) defect[i]=-result.residual[i]/scale[i];
        if (defect.lpNorm<Eigen::Infinity>()<=f.limits.tolerance*
            std::max(load.lpNorm<Eigen::Infinity>(),solution.lpNorm<Eigen::Infinity>())) return result;
        require(iteration<2,"Transport solve could not reach the requested residual tolerance.");
        solution+=factor.solve(defect);
        require(solution.allFinite(),"Transport iterative refinement failed.");
        std::copy_n(solution.data(),n,x.data());
        result=assemble(s,velocity,f,x,time,surface,{},{},check);
    }
}

} // namespace penta::mp
