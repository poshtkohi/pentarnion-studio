#include "penta/resolved_ions.hpp"
#include <Eigen/Geometry>
#include <Eigen/SparseCholesky>
#include <algorithm>
#include <limits>
#include <numeric>

namespace penta::mp::cell {
namespace {
using Vector=Eigen::VectorXd;
using Matrix=Eigen::SparseMatrix<double>;
using Point=Eigen::Vector3d;
constexpr double faraday=96485.33212,gas=8.31446261815324;
void require(bool valid,const char* why) {
    if (!valid) throw std::invalid_argument(why);
}
double positive(double x) {
    require(x>0 && std::isfinite(x),"Resolved transport needs finite, positive physical scales.");
    return x;
}
int count(double x,int low,int high) {
    require(x>=low && x<=high && x==std::floor(x),"Invalid resolved transport step or frame count.");
    return static_cast<int>(x);
}

// Scale coordinates by the electrode gap, concentrations by the bulk value,
// potential by RT/F. This keeps the Poisson factorisation independent of
// SI mesh size and electrolyte concentration.
struct Config {
    double xmin,width,length,bulk,fixed,thermal,bias,eta,dPlus,dMinus,dt,moles;
    int steps,frames;
    explicit Config(const Input& in) {
        require(in.mode=="resolved","Expected resolved transport mode.");
        in.keys({"length_scale","voltage","bulk","fixed_charge","temperature","permittivity",
                 "diffusion","counter_diffusion","duration","steps","frames"});
        const auto& mesh=in.mesh;
        require(mesh.dimension==3 && mesh.points.size()>=4 && mesh.points.size()<=30000 &&
                !mesh.cells.empty() && mesh.cells.size()<=180000,
                "Use a 3D tetrahedral mesh with at most 30000 nodes and 180000 cells.");
        steps=count(in.get("steps",40),1,100000);
        frames=count(in.get("frames",11),2,2001);
        require(steps%(frames-1)==0 && mesh.points.size()*frames<=1000000,
                "Use steps divisible by frames minus one and at most one million node samples.");
        dt=positive(in.get("duration",1e-7)/steps);
        double xmax=xmin=mesh.points.front()[0];
        for (const auto& point:mesh.points) {
            require(Eigen::Map<const Point>(point.data()).allFinite(),"Nonfinite electrolyte coordinate.");
            xmin=std::min(xmin,point[0]);
            xmax=std::max(xmax,point[0]);
        }
        width=positive(xmax-xmin);
        length=positive(width*in.get("length_scale",1e-9));
        bulk=positive(in.get("bulk",1));
        moles=positive(bulk*length*length*length);
        fixed=in.get("fixed_charge",0)/(faraday*bulk);
        thermal=positive(gas*in.get("temperature",298.15)/faraday);
        bias=in.get("voltage",0.025)/thermal;
        eta=positive(faraday*bulk*length*length/(positive(in.get("permittivity",6.95e-10))*thermal));
        dPlus=positive(in.get("diffusion",1e-9)/(length*length));
        dMinus=positive(in.get("counter_diffusion",1e-9)/(length*length));
        require(std::isfinite(fixed) && std::isfinite(bias),"Invalid charge or bias scale.");
    }
};

struct Edge {
    int i,j;
    double weight;
};
struct Grid {
    Vector volume,load,source,external;
    Matrix stiffness;
    Eigen::SimplicialLDLT<Matrix> factor;
    std::vector<Edge> edges;
    std::size_t corrected=0;
    double maxResidual=0;
    Grid(const Input& in,const Config& p) {
        const auto& mesh=in.mesh;
        const int n=static_cast<int>(mesh.points.size());
        const Point origin=Eigen::Map<const Point>(mesh.points.front().data());
        std::vector<Point> points;
        std::vector<int> side;
        for (const auto& v:mesh.points) {
            points.push_back((Eigen::Map<const Point>(v.data())-origin)/p.width);
            const double x=(v[0]-p.xmin)/p.width;
            side.push_back(x<1e-11?-1:x>1-1e-11?1:0);
        }
        bool left=false,right=false;
        volume=Vector::Zero(n);
        std::vector<Eigen::Triplet<double>> entries;
        entries.reserve(16*mesh.cells.size());
        for (std::size_t k=0;k<mesh.cells.size();++k) {
            if (k%512==0) in.poll();
            const auto& c=mesh.cells[k];
            int minus=0,plus=0;
            for (auto a:c) {
                require(a<points.size(),"Tetrahedron vertex out of range.");
                minus+=side[a]==-1;
                plus+=side[a]==1;
            }
            left|=minus==3;
            right|=plus==3;
            const Point a=points[c[1]]-points[c[0]],b=points[c[2]]-points[c[0]],d=points[c[3]]-points[c[0]];
            const double det=a.dot(b.cross(d));
            const double vol=std::abs(det)/6;
            require(std::isfinite(det) && std::abs(det)>1e-12*a.norm()*b.norm()*d.norm(),
                    "Degenerate tetrahedron in the electrolyte mesh.");
            Point grad[4];
            grad[1]=b.cross(d)/det;
            grad[2]=d.cross(a)/det;
            grad[3]=a.cross(b)/det;
            grad[0]=-grad[1]-grad[2]-grad[3];
            for (int i=0;i<4;++i) {
                volume[c[i]]+=vol/4;
                for (int j=0;j<4;++j)
                    entries.emplace_back(c[i],c[j],vol*grad[i].dot(grad[j]));
            }
        }
        require(left && right && std::find(side.begin(),side.end(),0)!=side.end(),
                "Mesh both planar x electrodes with faces and include nodes between them.");
        require(volume.minCoeff()>0 && std::isfinite(volume.sum()),"Unusable electrolyte nodal volume.");
        Matrix full(n,n);
        full.setFromTriplets(entries.begin(),entries.end());
        entries.clear();
        // Keep the unmodified P1 stiffness in Poisson. Transport uses the
        // assembled edge weights. Suppress negative transmissibilities from
        // obtuse elements to keep all directional jump rates nonnegative.
        std::vector<int> parent(n);
        std::iota(parent.begin(),parent.end(),0);
        auto root=[&](int j) {
            while (parent[j]!=j) {parent[j]=parent[parent[j]];j=parent[j];}
            return j;
        };
        source=p.eta*volume;
        load=Vector::Zero(n);
        for (int j=0;j<n;++j) {
            if (j%512==0) in.poll();
            if (side[j]) {
                entries.emplace_back(j,j,1.);
                load[j]=side[j]>0?p.bias:0;
                source[j]=0;
            }
            for (Matrix::InnerIterator it(full,j);it;++it) {
                const auto i=static_cast<int>(it.row());
                const double v=it.value();
                require(std::isfinite(v),"Nonfinite electrolyte stiffness.");
                if (i<j) {
                    if (v<0) {
                        edges.push_back({i,j,-v});
                        parent[root(i)]=root(j);
                    } else if (v>1e-13*std::sqrt(full.coeff(i,i)*full.coeff(j,j))) ++corrected;
                }
                if (side[i]) continue;
                if (side[j]>0) load[i]-=v*p.bias;
                else if (!side[j]) entries.emplace_back(i,j,v);
            }
        }
        for (int i=1;i<n;++i)
            require(root(i)==root(0),"Resolve one connected electrolyte volume at a time.");
        stiffness.resize(n,n);
        stiffness.setFromTriplets(entries.begin(),entries.end());
        in.poll();
        factor.compute(stiffness);
        require(factor.info()==Eigen::Success && factor.vectorD().minCoeff()>0,
                "Singular electrolyte Poisson matrix. Check the mesh and electrodes.");
        external=poisson(load);
    }
    Vector poisson(const Vector& rhs) {
        Vector psi=factor.solve(rhs);
        const double residual=(stiffness*psi-rhs).cwiseAbs().maxCoeff()/(1+rhs.cwiseAbs().maxCoeff());
        if (factor.info()!=Eigen::Success || !psi.allFinite() || !(residual<=1e-9))
            throw std::runtime_error("Resolved Poisson residual too large. Check the mesh quality.");
        maxResidual=std::max(maxResidual,residual);
        return psi;
    }
};
struct State {
    Vector plus,minus,psi;
    double energy=0;
    explicit State(Eigen::Index n):plus(Vector::Ones(n)),minus(Vector::Ones(n)) {}
    void solve(Grid& g,const Config& p) {
        const Vector charge=(plus-minus).array()+p.fixed;
        psi=g.poisson(g.load+g.source.cwiseProduct(charge));
        // Free energy relative to a uniform ideal solution. The electrode
        // field is external, so it enters with unit rather than half weight.
        energy=0;
        for (Eigen::Index j=0;j<plus.size();++j) {
            const auto entropy=[](double c){return c*std::log(c)-c+1;};
            energy+=g.volume[j]*(entropy(plus[j])+entropy(minus[j])
                               +0.5*charge[j]*(psi[j]+g.external[j]));
        }
        if (!std::isfinite(energy)) throw std::runtime_error("Nonfinite electrolyte energy.");
    }
    double equilibrium() const {
        const auto range=[](const Vector& mu){return mu.maxCoeff()-mu.minCoeff();};
        return std::max(range(plus.array().log()+psi.array()),range(minus.array().log()-psi.array()));
    }
};

// Scharfetter-Gummel flux from node i to j. B(-u)=exp(u)B(u).
// Compute only B(|u|); B(-|u|)=B(|u|)+|u| avoids overflow at strong bias.
double weight(double u) {
    if (u<1e-6) return 1-u/2+u*u/12;
    return u>700?0:u/std::expm1(u);
}
struct Transport {
    Vector plus,minus,outPlus,outMinus;
    int accepted=0,attempted=0;
    explicit Transport(Eigen::Index n):plus(n),minus(n),outPlus(n),outMinus(n) {}
    double rates(const Input& in,const State& s,const Grid& g,const Config& p) {
        plus.setZero(); minus.setZero(); outPlus.setZero(); outMinus.setZero();
        for (std::size_t k=0;k<g.edges.size();++k) {
            if (k%8192==0) in.poll();
            const auto [i,j,w]=g.edges[k];
            const double u=s.psi[j]-s.psi[i],b=weight(std::abs(u));
            const double a=w*(b+std::max(0.,-u)),r=w*(b+std::max(0.,u));
            const double fp=a*s.plus[i]-r*s.plus[j],fn=r*s.minus[i]-a*s.minus[j];
            plus[i]-=fp; plus[j]+=fp;
            minus[i]-=fn; minus[j]+=fn;
            outPlus[i]+=a; outPlus[j]+=r;
            outMinus[i]+=r; outMinus[j]+=a;
        }
        // The diagonal loss bound leaves at least 20% of every old nodal
        // mass before incoming fluxes. Also resolve charge relaxation.
        double rate=0;
        for (Eigen::Index i=0;i<plus.size();++i) {
            const double a=p.dPlus/g.volume[i],b=p.dMinus/g.volume[i];
            plus[i]*=a;
            minus[i]*=b;
            rate=std::max({rate,a*outPlus[i],b*outMinus[i],
                           p.eta*(p.dPlus*s.plus[i]+p.dMinus*s.minus[i])});
        }
        return positive(0.8/positive(rate));
    }
    void advance(const Input& in,State& s,State& next,Grid& g,const Config& p) {
        double remaining=p.dt;
        while (remaining>0) {
            double dt=std::min(remaining,rates(in,s,g,p));
            for (int retry=0;;++retry) {
                in.poll();
                if (++attempted>250000 || attempted*(g.edges.size()+g.stiffness.rows())>200000000 ||
                    retry>20 || remaining-dt==remaining)
                    throw std::runtime_error("Resolved transport step budget exceeded. Shorten the study or improve the mesh quality.");
                next.plus=s.plus+dt*plus;
                next.minus=s.minus+dt*minus;
                if (next.plus.allFinite() && next.minus.allFinite() &&
                    next.plus.minCoeff()>0 && next.minus.minCoeff()>0) {
                    next.solve(g,p);
                    const double slack=1e-12*(std::abs(s.energy)+g.volume.sum());
                    if (next.energy<=s.energy+slack) break;
                }
                dt*=0.5;
            }
            std::swap(s,next);
            ++accepted;
            remaining-=dt;
        }
    }
};

std::vector<double> values(const Vector& v,double scale) {
    std::vector<double> y(v.size());
    for (Eigen::Index i=0;i<v.size();++i) {
        y[i]=v[i]*scale;
        if (!std::isfinite(y[i])) throw std::runtime_error("Electrolyte output scale out of range.");
    }
    return y;
}
} // namespace

Output resolved(const Input& in) {
    in.poll();
    const Config p(in);
    Grid grid(in,p);
    const auto n=grid.volume.size();
    State state(n),next(n);
    Transport flux(n);
    state.solve(grid,p);
    Output out;
    for (const auto& [name,unit]:{std::pair{"positive","mol/m^3"},{"negative","mol/m^3"},
                                  {"potential","V"},{"charge","C/m^3"}}) {
        auto& f=out.fields.emplace_back();
        f.name=name;
        f.unit=unit;
    }
    const double volume=grid.volume.sum(),mass=positive(volume*p.moles);
    double massError=0,low=1,high=1;
    const int stride=p.steps/(p.frames-1);
    for (int k=0;k<=p.steps;++k) {
        if (k) flux.advance(in,state,next,grid,p);
        const double a=grid.volume.dot(state.plus),b=grid.volume.dot(state.minus);
        massError=std::max({massError,std::abs(a/volume-1),std::abs(b/volume-1)});
        if (massError>1e-9) throw std::runtime_error("Closed electrolyte mass balance failed.");
        low=std::min({low,state.plus.minCoeff(),state.minus.minCoeff()});
        high=std::max({high,state.plus.maxCoeff(),state.minus.maxCoeff()});
        if (k%stride!=0) continue;
        for (auto& f:out.fields) f.times.push_back(k*p.dt);
        out.fields[0].values.push_back(values(state.plus,p.bulk));
        out.fields[1].values.push_back(values(state.minus,p.bulk));
        out.fields[2].values.push_back(values(state.psi,p.thermal));
        out.fields[3].values.push_back(values((state.plus-state.minus).array()+p.fixed,faraday*p.bulk));
        out.traces["positive_mass"].push_back(a*p.moles);
        out.traces["negative_mass"].push_back(b*p.moles);
        out.traces["free_energy"].push_back(state.energy*p.moles*faraday*p.thermal);
        out.traces["equilibrium_error"].push_back(state.equilibrium());
    }
    out.metrics={{"initial_mass",mass},{"mass_error",massError},{"minimum_concentration",low*p.bulk},
                 {"maximum_concentration",high*p.bulk},{"debye",p.length/std::sqrt(2*p.eta)},
                 {"equilibrium_error",state.equilibrium()},{"potential_min",state.psi.minCoeff()*p.thermal},
                 {"potential_max",state.psi.maxCoeff()*p.thermal},{"substeps",double(flux.accepted)},
                 {"corrected_edges",double(grid.corrected)},{"poisson_error",grid.maxResidual}};
    return out;
}
} // namespace penta::mp::cell
