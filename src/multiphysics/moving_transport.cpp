#include "penta/moving_transport.hpp"
#include "penta/interfaces.hpp"
#include <Eigen/SparseLU>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id=std::size_t;
using Matrix=Eigen::SparseMatrix<double>;
using Vector=Eigen::VectorXd;
using Entry=Eigen::Triplet<double>;
void require(bool ok,const char* msg) {
    if (!ok) throw std::invalid_argument(msg);
}
void poll(const Check& check,Id i=0) {
    if (check && i%64==0) check();
}
double dot(const Point& a,const Point& b) {
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}
double finite(double x) {
    require(std::isfinite(x),"Nonfinite moving transport value.");
    return x;
}
void validate(const MovingLaw& law,int d) {
    require(finite(law.diffusion)>=0 && finite(law.decay)>=0,"Negative moving diffusion or loss coefficient.");
    finite(law.source);
    for (auto q:law.relativeVelocity) finite(q);
    require(d==3 || !law.relativeVelocity[2],"Planar transport cannot use a z velocity.");
}
struct Block {
    Space old,now;
    Id start=0;
    Vector load;
};
void prepare(Block& block,const Component& previous,const Component& current,Entity location,
             const std::string& selection,Id start,const Check& check) {
    auto space=[&](const Component& c){return movingSpace(c,location,selection,check);};
    block.old=space(previous);
    block.now=space(current);
    block.start=start;
    const auto& a=block.old.domain;
    const auto& b=block.now.domain;
    require(a.vertices==b.vertices && a.thickness==b.thickness && a.elements.size()==b.elements.size(),
            "Changing support or thickness during a transport step. Transfer the field first.");
    for (Id i=0;i<a.elements.size();++i)
        require(a.elements[i].parent==b.elements[i].parent && a.elements[i].cell.nodes==b.elements[i].cell.nodes,
                "Moving transport requires corresponding cells or facets.");
    block.load=Vector::Zero(block.now.points.size());
}
void assemble(Block& block,const MovingLaw& law,const MotionTransport& study,double dt,
              const Block* bulk,std::vector<Entry>& entries,std::vector<Entry>& mass,const Check& check) {
    const auto& now=block.now;
    const auto d=now.domain.corners-1;
    const bool coupled=bulk && (study.adsorption || study.desorption);
    for (Id cell=0;cell<now.elements.size();++cell) {
        poll(check,cell);
        const auto& e=now.elements[cell];
        const auto& old=block.old.elements[cell];
        const int degree=(e.geometry.order==2 || old.geometry.order==2)?7:5;
        double a[4][4]{},before[4][4]{},exchange[4][4]{};
        for (auto& q:quadrature(d,degree)) {
            auto pt=evaluateSpace(e,q.bary);
            const double w=pt.measure*q.weight;
            const double prior=mapGeometry(old.geometry,q.bary).measure*q.weight;
            const Point flow=law.profile?law.profile(pt.point):law.relativeVelocity;
            for (double v:flow) finite(v);
            require(now.domain.dimension==3 || !flow[2],"Planar moving velocity has a z component.");
            Bary adv{};
            double scale=0,direction=0;
            for (int i=0;i<=d;++i) {
                adv[i]=dot(flow,pt.gradients[i]);
                direction+=adv[i]*adv[i];
                scale+=dot(pt.gradients[i],pt.gradients[i]);
            }
            // Streamline artificial diffusion. Its column sums vanish
            // because the P1 gradients sum to zero on every element.
            const double tau=study.stabilize?1./std::hypot(1./dt+law.decay,law.diffusion*scale,std::sqrt(direction)):0;
            for (int i=0;i<=d;++i) {
                block.load[e.nodes[i]]+=w*dt*pt.values[i]*law.source;
                for (int j=0;j<=d;++j) {
                    const double phi=pt.values[i]*pt.values[j];
                    before[i][j]+=prior*phi;
                    exchange[i][j]+=w*dt*phi;
                    a[i][j]+=w*(phi+dt*(law.decay*phi+law.diffusion*dot(pt.gradients[i],pt.gradients[j])-
                                      adv[i]*pt.values[j]+tau*adv[i]*adv[j]));
                }
            }
        }
        auto trace=[&](Id node) {
            const auto index=bulk->now.domain.local.at(now.domain.vertices.at(node));
            require(index<bulk->now.points.size(),"Moving membrane has no volume trace.");
            return bulk->start+index;
        };
        for (int i=0;i<=d;++i) for (int j=0;j<=d;++j) {
            const Id row=block.start+e.nodes[i],column=block.start+e.nodes[j];
            mass.emplace_back(row,column,finite(before[i][j]));
            entries.emplace_back(row,column,finite(a[i][j]));
            if (!coupled) continue;
            // A single quadrature rule deposits precisely opposite fluxes.
            const double up=finite(exchange[i][j]*study.adsorption);
            const double down=finite(exchange[i][j]*study.desorption);
            const Id r=trace(e.nodes[i]),c=trace(e.nodes[j]);
            entries.emplace_back(r,c,up);
            entries.emplace_back(row,c,-up);
            entries.emplace_back(row,column,down);
            entries.emplace_back(r,column,-down);
        }
    }
}
void assign(Vector& x,const std::vector<double>& data,Id start,Id count) {
    require(data.size()==1 || data.size()==count,"Specify one uniform initial value or one value per P1 node.");
    for (Id i=0;i<count;++i) x[start+i]=finite(data.size()==1?data[0]:data[i]);
}
double amount(const Space& space,const Vector& data,Id start) {
    long double result=0;
    for (Id i=0;i<space.weights.size();++i) result+=space.weights[i]*data[i+start];
    return finite(double(result));
}
} // namespace

MovingTransportResult moveTransport(const Component& previous,const Component& current,
                                    const MotionTransport& study,double dt,const Check& check) {
    poll(check);
    const auto& l=study.limits;
    const auto& mesh=current.mesh;
    const int d=mesh.dimension;
    const Id b=study.bulkValues.size(),s=study.surfaceValues.size(),width=std::max(b,s);
    require(width && width<=64 && (!b || !s || b==s),"Supply matching moving field coordinates.");
    require(finite(dt)>0 && finite(1./dt)>0 && finite(l.tolerance)>0 && l.tolerance<1,
            "Invalid moving transport time step or tolerance.");
    require((d==2 || d==3) && previous.mesh.dimension==d && mesh.cells.size()==previous.mesh.cells.size() &&
            mesh.vertices.size()==previous.mesh.vertices.size() &&
            mesh.vertices.size()<=l.maxDofs && mesh.cells.size()<=l.maxCells && mesh.cells.size()<=1000000 &&
            mesh.cells.size()*4096+mesh.vertices.size()*512<=l.maxBytes,
            "Moving transport needs compatible meshes within the size budget.");
    require(study.location==Entity::Boundary || study.location==Entity::Interface,
            "The membrane must be a boundary or interface.");
    require(finite(study.adsorption)>=0 && finite(study.desorption)>=0 &&
            ((b && s) || (!study.adsorption && !study.desorption)),
            "Exchange requires both volume and surface fields, with nonnegative rates.");
    validate(study.bulk,d);
    validate(study.membrane,d);
    Block volume,surface;
    if (b) prepare(volume,previous,current,Entity::Region,"",0,check);
    const Id nv=volume.now.points.size();
    if (s) prepare(surface,previous,current,study.location,study.surface,nv,check);
    const Id ns=surface.now.points.size(),n=nv+ns;
    const Id count=volume.now.elements.size()*16+surface.now.elements.size()*45;
    require(n*width<=l.maxDofs && 80.*count+32.*std::pow(double(n),d==2?1.35:1.55)+
            n*(640.+width*32.)<=l.maxBytes,"Moving transport solve exceeds its DOF or workspace budget.");
    std::vector<Entry> entries,mass;
    entries.reserve(count); mass.reserve(count);
    if (b) assemble(volume,study.bulk,study,dt,nullptr,entries,mass,check);
    if (s) assemble(surface,study.membrane,study,dt,b?&volume:nullptr,entries,mass,check);
    Matrix a(n,n),old(n,n);
    a.setFromTriplets(entries.begin(),entries.end());
    old.setFromTriplets(mass.begin(),mass.end());
    std::vector<Entry>().swap(entries);
    std::vector<Entry>().swap(mass);
    // Equilibrate separate area and volume equations before factorisation.
    Vector scale=Vector::Zero(n);
    for (int j=0;j<a.cols();++j) for (Matrix::InnerIterator v(a,j);v;++v)
        scale[v.row()]=std::max(scale[v.row()],std::abs(finite(v.value())));
    require(scale.minCoeff()>0,"Unconstrained moving field row.");
    for (int j=0;j<a.cols();++j) for (Matrix::InnerIterator v(a,j);v;++v) v.valueRef()/=scale[v.row()];
    poll(check);
    Eigen::SparseLU<Matrix> solver;
    solver.compute(a);
    require(solver.info()==Eigen::Success,"Moving transport factorisation failed.");
    MovingTransportResult out;
    for (Id k=0;k<width;++k) {
        poll(check);
        Vector x(n);
        if (b) assign(x,study.bulkValues[k],0,nv);
        if (s) assign(x,study.surfaceValues[k],nv,ns);
        Vector rhs=old*x;
        if (b) rhs.head(nv)+=volume.load;
        if (s) rhs.tail(ns)+=surface.load;
        rhs.array()/=scale.array();
        const Vector y=solver.solve(rhs);
        require(solver.info()==Eigen::Success && y.allFinite() && rhs.allFinite() &&
                (a*y-rhs).lpNorm<Eigen::Infinity>()<=l.tolerance*std::max(
                    rhs.lpNorm<Eigen::Infinity>(),y.lpNorm<Eigen::Infinity>()),
                "Moving transport did not meet the specified residual tolerance.");
        if (b) out.bulkValues.emplace_back(y.data(),y.data()+nv);
        if (s) out.surfaceValues.emplace_back(y.data()+nv,y.data()+n);
        out.bulkBefore.push_back(amount(volume.old,x,0));
        out.surfaceBefore.push_back(amount(surface.old,x,nv));
        out.bulkAfter.push_back(amount(volume.now,y,0));
        out.surfaceAfter.push_back(amount(surface.now,y,nv));
        long double exchange=0;
        if (b && s) for (Id i=0;i<ns;++i) {
            const Id v=volume.now.domain.local.at(surface.now.domain.vertices[i]);
            exchange+=surface.now.weights[i]*(study.adsorption*y[v]-study.desorption*y[nv+i]);
        }
        out.exchange.push_back(finite(double(dt*exchange)));
        out.production.push_back(finite(dt*(volume.now.measure*study.bulk.source+surface.now.measure*study.membrane.source-
            study.bulk.decay*out.bulkAfter[k]-study.membrane.decay*out.surfaceAfter[k])));
        out.balance.push_back(finite((out.bulkAfter[k]-out.bulkBefore[k])+
            (out.surfaceAfter[k]-out.surfaceBefore[k])-out.production[k]));
    }
    poll(check);
    return out;
}
} // namespace penta::mp
