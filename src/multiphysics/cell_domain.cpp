#include "penta/cell_domain.hpp"

#include <algorithm>
#include <numeric>
#include <set>
#include <utility>

namespace penta::mp::cell {
namespace {
using scene::Point;
using Vector=std::vector<double>;
using Face=std::array<std::size_t,3>;
constexpr double faraday=96485.33212, gas=8.31446261815324;
void require(bool ok,const char* msg) {
    if (!ok) throw std::invalid_argument(msg);
}
Point minus(Point a,const Point& b) {
    for(int d=0;d<3;++d) a[d]-=b[d];
    return a;
}
Point scaled(Point a,double s) {
    for (auto& v:a) v*=s;
    return a;
}
double dot(Point a,Point b) {return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
double length(Point p) {return std::sqrt(dot(p,p));}
Point cross(Point a,Point b) {
    return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
}

struct Config {
    bool nucleus,coupled,moving,active,bath;
    double lengthScale,diffusion,counter,initial,gradient,permeability,nuclearInitial,
           bathInitial,bathRatio,capacitance,conductance,voltage,heterogeneity,
           applied,thermal,stretch,duration,dt;
    int frames,steps;
    explicit Config(const Input& in) {
        nucleus=in.mode=="nucleus";
        coupled=in.mode=="coupled";
        moving=in.mode=="swelling";
        bath=in.mode=="branched" || moving;
        active=coupled || bath;
        require(active || nucleus || in.mode=="calcium","Unknown spatial cell mode.");
        if (nucleus)
            in.keys({"length_scale","diffusion","initial","gradient","steps","frames","duration",
                     "nuclear_initial","permeability"});
        else if (!active)
            in.keys({"length_scale","diffusion","initial","gradient","steps","frames","duration"});
        else if (!moving) {
            in.keys({"length_scale","diffusion","initial","gradient","steps","frames","duration",
                     "bath_initial","bath_ratio","capacitance","conductance","voltage_initial",
                     "heterogeneity","applied","temperature","counter_diffusion"});
            require(!coupled || !in.parameters.contains("bath_ratio"),"The extracellular mesh sets the bath volume.");
        }
        lengthScale=in.get("length_scale",1e-6);
        diffusion=in.get("diffusion",2e-10);
        counter=in.get("counter_diffusion",1.5e-10);
        initial=in.get("initial",active?10:1);
        gradient=in.get("gradient",active?.2:nucleus?0:.8);
        permeability=in.get("permeability",1e-5);
        nuclearInitial=in.get("nuclear_initial",.1);
        bathInitial=in.get("bath_initial",20);
        bathRatio=in.get("bath_ratio",5);
        capacitance=in.get("capacitance",.01);
        conductance=in.get("conductance",1);
        voltage=in.get("voltage_initial",-.065);
        heterogeneity=in.get("heterogeneity",.6);
        applied=in.get("applied",0);
        thermal=gas*in.get("temperature",300)/faraday;
        stretch=in.get("stretch_gain",20);
        duration=in.get("duration",moving?.15:.05);
        const auto count=[](double v,int low,int high){
            require(v>=low && v<=high && v==std::floor(v),"Invalid cell step or output count.");
            return static_cast<int>(v);
        };
        steps=count(in.get("steps",60),1,100000);
        frames=count(in.get("frames",11),2,2001);
        require(steps%(frames-1)==0,"Use steps divisible by frames minus one.");
        dt=duration/steps;
        require(lengthScale>0 && dt>0 && diffusion>0 && counter>0 && initial>0 && std::abs(gradient)<1 &&
                nuclearInitial>=0 && permeability>=0 && bathInitial>0 && bathRatio>0 &&
                capacitance>0 && conductance>=0 && std::abs(heterogeneity)<1 && thermal>0,
                "Check cell dimensions, time, concentrations, transport parameters and gradients.");
    }
};

struct Link {
    std::size_t a,b;
    double weight; // reference area / distance, or area for a nuclear envelope
    bool envelope=false;
};
struct Patch {
    std::size_t a,b; // oriented from the cell to the bath
    Face face;
    double area,coordinate,voltage,gate;
    ChannelKinetics kinetics;
};
struct Grid {
    std::vector<Point> centres;
    Vector volume,weights;
    std::vector<bool> cytoplasm;
    std::vector<Link> links;
    std::vector<Patch> patches;
    double cellVolume=0,otherVolume=0,membraneArea=0,envelopeArea=0;
    Point centre{};
    double x0,x1;
    double coordinate(double x) const {return 2*(x-x0)/(x1-x0)-1;}
    Grid(const Input& in,const Config& c,const PatchKinetics& factory) {
        const auto& m=in.mesh;
        const auto n=m.cells.size();
        require(m.dimension==3 && n && !m.points.empty(),"Expected a nonempty tetrahedral cell mesh.");
        require(n<=200000 && m.points.size()<=200000 && m.points.size()*c.frames<=2000000 &&
                n*std::size_t(c.steps)<=(c.active?4000000u:30000000u),"Cell study exceeds its storage or work limit.");
        require(m.regions.empty() || m.regions.size()==n,"Expected a region tag per tetrahedron.");
        auto tag=[&](std::size_t i){return m.regions.empty()?1:m.regions[i];};
        auto pt=[&](std::size_t i){return scaled(m.points.at(i),c.lengthScale);};
        // Reconstruct every face. A tagged geometry may supply only its outer
        // boundary in m.faces; membrane exchange needs both owner indices.
        std::map<Face,std::pair<std::size_t,std::size_t>> owners;
        std::set<int> regions,outer;
        weights.assign(m.points.size(),0);
        for(std::size_t i=0;i<n;++i) {
            if (i%512==0) in.poll();
            const auto& t=m.cells[i];
            regions.insert(tag(i));
            Point mid{};
            for (auto j:t) {
                require(j<m.points.size(),"Invalid vertex in cell mesh.");
                for (int d=0;d<3;++d) mid[d]+=.25*pt(j)[d];
            }
            centres.push_back(mid);
            const auto a=pt(t[0]),b=minus(pt(t[1]),a),d=minus(pt(t[2]),a),e=minus(pt(t[3]),a);
            const double v=std::abs(dot(b,cross(d,e)))/6;
            require(std::isfinite(v) && v>0,"Invalid tetrahedron in cell mesh.");
            volume.push_back(v);
            for (int j=0;j<4;++j) {
                weights[t[j]]+=v;
                Face f{t[(j+1)%4],t[(j+2)%4],t[(j+3)%4]};
                std::sort(f.begin(),f.end());
                auto [it,inserted]=owners.try_emplace(f,i,n);
                if (!inserted) {
                    require(it->second.second==n,"Nonmanifold cell face.");
                    it->second.second=i;
                }
            }
        }
        require(*std::min_element(weights.begin(),weights.end())>0,"Unused cell mesh vertex.");
        for (const auto& [f,pair]:owners)
            if (pair.second==n) outer.insert(tag(pair.first));
        const bool nested=c.nucleus || c.coupled;
        require(outer.size()==1 && regions.size()==(nested?2u:1u),
                "Use two nested, conforming tagged regions for nucleus or coupled, otherwise one region.");
        for (std::size_t i=0;i<n;++i) {
            const bool inside=(tag(i)==*outer.begin())!=c.coupled;
            cytoplasm.push_back(inside);
            if (inside) {
                cellVolume+=volume[i];
                for(int d=0;d<3;++d)centre[d]+=volume[i]*centres[i][d];
            } else otherVolume+=volume[i];
        }
        centre=scaled(centre,1/cellVolume);
        if (c.bath) {
            cytoplasm.push_back(false);
            otherVolume=c.bathRatio*cellVolume;
            volume.push_back(otherVolume);
        }
        // One voltage reference fixes the gauge only if every control volume
        // belongs to a single electrical component. Capacitive interfaces
        // connect their owners even if the ionic conductance vanishes. For a
        // mixed bath, index n connects exposed faces to the same reservoir.
        if(c.active) {
            std::vector<std::size_t> parent(volume.size()),size(volume.size(),1);
            std::iota(parent.begin(),parent.end(),std::size_t{0});
            auto root=[&](std::size_t i) {
                while(parent[i]!=i) {
                    parent[i]=parent[parent[i]];
                    i=parent[i];
                }
                return i;
            };
            for(const auto& [face,pair]:owners) {
                if(pair.second==n && !c.bath) continue;
                auto a=root(pair.first),b=root(pair.second);
                if(a==b) continue;
                if(size[a]<size[b]) std::swap(a,b);
                parent[b]=a;
                size[a]+=size[b];
            }
            require(size[root(0)]==volume.size(),
                    "A single voltage reference requires a connected electrical mesh. Check shared tetrahedral faces.");
        }
        x0=x1=centre[0];
        for (std::size_t i=0;i<n;++i) if (cytoplasm[i])
            for (auto j:m.cells[i]) {x0=std::min(x0,pt(j)[0]);x1=std::max(x1,pt(j)[0]);}
        require(x1>x0 && cellVolume>0 && std::isfinite(cellVolume+otherVolume),"Invalid cell extent.");
        std::size_t states=0;
        for (const auto& [face,adjacent]:owners) {
            auto [i,j]=adjacent;
            if (j==n && !c.bath) continue;
            const auto a=pt(face[0]),b=pt(face[1]),d=pt(face[2]);
            const double area=.5*length(cross(minus(b,a),minus(d,a)));
            require(area>0 && std::isfinite(area),"Invalid surface area in cell mesh.");
            if (cytoplasm[i]==cytoplasm[j]) {
                const auto dist=length(minus(centres[i],centres[j]));
                require(dist>0,"Coincident tetrahedral centres.");
                links.push_back({i,j,area/dist});
            } else if (c.nucleus) {
                envelopeArea+=area;
                links.push_back({i,j,area,true});
            } else {
                if (!cytoplasm[i]) std::swap(i,j);
                const Point mid{(a[0]+b[0]+d[0])/3,(a[1]+b[1]+d[1])/3,(a[2]+b[2]+d[2])/3};
                Patch patch{i,j,face,area,coordinate(mid[0]),c.voltage,0,{}};
                if (factory) {
                    patch.kinetics=factory(mid);
                    states+=patch.kinetics.initial.size();
                    require(patch.kinetics.evaluate && patch.kinetics.advance && states<=4000000,
                            "Supply both channel callbacks and keep patch state bounded.");
                }
                patches.push_back(std::move(patch));
                membraneArea+=area;
            }
        }
        require((!c.active || membraneArea>0) && (!c.nucleus || envelopeArea>0),
                "Expected a shared surface between cell compartments.");
    }
};

// For a monovalent binary electrolyte, u = phi + beta*(RT/F)*log(c),
// beta=(Dp-Dm)/(Dp+Dm). Bulk current is g*(u_i-u_j). Its divergence
// balances the ionic, applied and capacitive currents at each face.
struct Edge {std::size_t a,b;double g;};
double product(const Vector& a,const Vector& b) {
    return std::inner_product(a.begin(),a.end(),b.begin(),0.);
}
void project(Vector& a) {
    const double mean=std::accumulate(a.begin(),a.end(),0.)/double(a.size());
    for(auto& x:a) x-=mean;
}
void balance(const Input& in,const Grid& grid,const std::vector<Edge>& edges,
             const Vector& rhs,Vector& u) {
    // Eliminate the potential gauge. A compartment correction in addition
    // to Jacobi captures the low-conductance membrane mode.
    const auto n=rhs.size();
    Vector r(n),z(n),p(n),ap(n),diag(n);
    double coarse=0;
    for (const auto& e:edges) {
        diag[e.a]+=e.g;
        diag[e.b]+=e.g;
        if (grid.cytoplasm[e.a]!=grid.cytoplasm[e.b]) coarse+=e.g;
    }
    require(coarse>0 && std::isfinite(coarse) && *std::min_element(diag.begin(),diag.end())>0,
            "Invalid conductance or isolated mesh cell.");
    auto apply=[&](const Vector& x){
        std::fill(ap.begin(),ap.end(),0.);
        for (const auto& e:edges) {
            const auto flow=e.g*(x[e.a]-x[e.b]);
            ap[e.a]+=flow;
            ap[e.b]-=flow;
        }
    };
    project(u);
    apply(u);
    for(std::size_t i=0;i<n;++i) r[i]=rhs[i]-ap[i];
    project(r);
    const double target=std::max({1e-54,product(rhs,rhs)*1e-20,product(r,r)*1e-25});
    double old=0;
    for (int k=0;k<2000;++k) {
        if (product(r,r)<=target) return;
        if (k%16==0) in.poll();
        double shift=0;
        for(std::size_t i=0;i<n;++i) if (grid.cytoplasm[i]) shift+=r[i];
        shift/=coarse;
        for(std::size_t i=0;i<n;++i) z[i]=r[i]/diag[i]+(grid.cytoplasm[i]?shift:0);
        project(z);
        const double rz=product(r,z);
        for (std::size_t i=0;i<n;++i) p[i]=z[i]+(k?rz/old:0)*p[i];
        apply(p);
        const double pap=product(p,ap);
        require(pap>0 && std::isfinite(rz) && std::isfinite(pap),"Cell current system is singular.");
        const double alpha=rz/pap;
        for (std::size_t i=0;i<n;++i) {
            u[i]+=alpha*p[i];
            r[i]-=alpha*ap[i];
        }
        project(r);
        old=rz;
    }
    throw std::runtime_error("Membrane current balance did not converge. Check geometry and time step.");
}

double probability(Patch& p,const Config& c,double time,double dt,double strain) {
    if (p.kinetics.evaluate) {
        auto& state=p.kinetics.initial;
        ChannelContext context{time*1000,p.voltage*1000,strain};
        if (dt>0) p.kinetics.advance(context,dt*1000,state);
        context.time+=dt*1000;
        for (const double x:state) require(std::isfinite(x),"Nonfinite patch state.");
        const double gate=p.kinetics.evaluate(context,state).open_probability;
        require(gate>=0 && gate<=1,"Open probability must be between zero and one.");
        return gate;
    }
    const double argument=(p.voltage+.050)/.010+.6*p.coordinate*c.heterogeneity+c.stretch*strain;
    const double steady=1/(1+std::exp(-std::clamp(argument,-60.,60.)));
    return dt==0?steady:steady+(p.gate-steady)*std::exp(-dt/.006);
}

struct Study {
    const Input& in;
    Config c;
    Grid grid;
    Vector amount,volume,phi,u;
    Output out;
    double mass0=0,ratio=1,speed=0,peakStrain=0,chargeError=0;
    Study(const Input& input,const PatchKinetics& factory)
        :in(input),c(input),grid(input,c,factory),amount(grid.volume.size()),volume(grid.volume),
         phi(amount.size()),u(amount.size()) {
        for(std::size_t i=0;i<amount.size();++i) {
            const bool inside=grid.cytoplasm[i];
            const double x=inside?c.initial*(1+c.gradient*grid.coordinate(grid.centres[i][0])):
                                  (c.nucleus?c.nuclearInitial:c.bathInitial);
            mass0+=(amount[i]=volume[i]*x);
            if (inside) phi[i]=c.voltage;
        }
        for (auto& p:grid.patches) p.gate=probability(p,c,0,0,0);
        require(std::isfinite(mass0) && mass0>0,"Invalid initial solute amount.");
        auto field=[&](std::string name,std::string unit,bool displace=false){
            out.fields.push_back({std::move(name),std::move(unit),{},{},{},displace});
        };
        field("concentration","mol/m^3");
        if(c.active){field("voltage","V");field("gate","1");}
        if(c.moving)field("displacement","mesh",true);
    }
    double mean(bool inside,const Vector* values=nullptr) const {
        double sum=0,weight=0;
        for(std::size_t i=0;i<amount.size();++i)
            if(grid.cytoplasm[i]==inside) {
                sum+=values?(*values)[i]*volume[i]:amount[i];
                weight+=volume[i];
            }
        return sum/weight;
    }
    void water(const cell_detail::WaterLaw& law) {
        const auto result=law(ratio,grid.cellVolume,grid.membraneArea,mean(true),mean(false),c.dt);
        ratio=result.ratio;
        speed=result.speed;
        peakStrain=std::max(peakStrain,std::abs(std::cbrt(ratio)-1));
        for (std::size_t i=0;i<grid.centres.size();++i) volume[i]=grid.volume[i]*ratio;
        volume.back()=grid.otherVolume+grid.cellVolume*(1-ratio);
        require(volume.back()>0,"Exhausted the extracellular water reservoir.");
    }

    void electric(double time,double oldScale,double scale) {
        const double beta=(c.diffusion-c.counter)/(c.diffusion+c.counter);
        const double areaFactor=scale*scale;
        Vector concentration(amount.size()),sources(amount.size());
        for(std::size_t i=0;i<amount.size();++i) concentration[i]=amount[i]/volume[i];
        std::vector<Edge> edges;
        edges.reserve(grid.links.size()+grid.patches.size());
        for(const auto& l:grid.links){
            const auto a=concentration[l.a],b=concentration[l.b];
            const double logMean=std::abs(a-b)<=1e-7*(a+b)?.5*(a+b):(a-b)/(std::log(a)-std::log(b));
            const double conductance=faraday*(c.diffusion+c.counter)*logMean/c.thermal;
            edges.push_back({l.a,l.b,conductance*scale*l.weight});
        }
        // Charge follows moving patches by differencing C*A*V.
        const double cap=c.capacitance/c.dt;
        auto density=[&](const Patch& p){
            return c.conductance*(1+c.heterogeneity*p.coordinate)*p.gate;
        };
        auto nernst=[&](const Patch& p){
            return c.thermal*std::log(concentration[p.b]/concentration[p.a]);
        };
        for(auto& p:grid.patches){
            p.gate=probability(p,c,time,c.dt,scale-1);
            const auto g=density(p);
            const double drive=p.area*(areaFactor*(c.applied+(g-(cap+g)*beta)*nernst(p))
                              +cap*oldScale*oldScale*p.voltage);
            edges.push_back({p.a,p.b,p.area*areaFactor*(g+cap)});
            sources[p.a]+=drive;
            sources[p.b]-=drive;
        }
        balance(in,grid,edges,sources,u);
        for(std::size_t i=0;i<phi.size();++i) phi[i]=u[i]-beta*c.thermal*std::log(concentration[i]);
        const auto datum=mean(false,&phi);
        for(auto& v:phi) v-=datum;

        // Bulk cation flux = ambipolar flux + t+*I/F. The capacitive
        // layer and stimulus share current by transference number t+.
        // Discrete current balance cancels those terms, leaving t-*Iion/F
        // through the selective membrane and ambipolar diffusion in bulk.
        double residual=0;
        for(auto& p:grid.patches){
            const double v=phi[p.a]-phi[p.b];
            const double ionic=density(p)*(v-nernst(p));
            const double delta=c.dt*p.area*areaFactor*ionic/faraday*(1-beta)/2;
            amount[p.a]-=delta;
            amount[p.b]+=delta;
            residual+=p.area*(c.capacitance*(areaFactor*v-oldScale*oldScale*p.voltage)
                             +c.dt*areaFactor*(ionic-c.applied));
            p.voltage=v;
        }
        chargeError+=std::abs(residual);
        for(const auto n:amount) require(n>0 && std::isfinite(n),
            "Cell step depleted a control volume. Decrease the time step or channel density.");
    }
    void diffusion(double scale) {
        // Exact two-volume relaxation on each edge. A symmetric sweep
        // preserves nonnegativity and equal/opposite exchange on every face.
        const double d=c.active?2*c.diffusion*c.counter/(c.diffusion+c.counter):c.diffusion;
        auto relax=[&](const Link& l) {
            const double a=volume[l.a],b=volume[l.b];
            const double rate=l.weight*(l.envelope?c.permeability:d*scale);
            const double delta=(amount[l.a]*b-amount[l.b]*a)/(a+b)*
                               -std::expm1(-.5*c.dt*rate*(1/a+1/b));
            amount[l.a]-=delta;
            amount[l.b]+=delta;
        };
        for (const auto& l:grid.links) relax(l);
        for(auto it=grid.links.rbegin();it!=grid.links.rend();++it) relax(*it);
    }

    void record(double time) {
        const auto& m=in.mesh;
        for(auto& f:out.fields){
            f.times.push_back(time);
            f.values.emplace_back(m.points.size(),0.);
        }
        auto& con=out.fields[0].values.back();
        double low=amount[0]/volume[0],high=low;
        for (std::size_t i=0;i<m.cells.size();++i){
            const auto ci=amount[i]/volume[i];
            low=std::min(ci,low);
            high=std::max(ci,high);
            for(auto j:m.cells[i]) {
                const double weight=grid.volume[i]/grid.weights[j];
                con[j]+=weight*ci;
                if(c.active) out.fields[1].values.back()[j]+=weight*phi[i];
            }
        }
        auto& a=out.metrics;
        auto& traces=out.traces;
        a[time==0?"initial_range":"final_range"]=high-low;
        a["initial_mass"]=mass0;
        const double mass=std::accumulate(amount.begin(),amount.end(),0.);
        traces["mass"].push_back(a["final_mass"]=mass);
        a["mass_error"]=std::max(a["mass_error"],std::abs(mass/mass0-1));
        traces["cytoplasm"].push_back(a["cytoplasm_mean"]=mean(true));
        if(c.nucleus) {
            a["envelope_area"]=grid.envelopeArea;
            traces["nucleus"].push_back(a["nucleus_mean"]=mean(false));
        }
        if(!c.active) return;
        Vector area(m.points.size());
        auto& gate=out.fields[2].values.back();
        double gateLow=1,gateHigh=0,sumGate=0,sumVoltage=0;
        for(const auto& p:grid.patches) {
            for(auto j:p.face) {gate[j]+=p.gate*p.area; area[j]+=p.area;}
            sumGate+=p.gate*p.area;
            sumVoltage+=p.voltage*p.area;
            gateLow=std::min(gateLow,p.gate);
            gateHigh=std::max(gateHigh,p.gate);
        }
        for(std::size_t i=0;i<gate.size();++i) if(area[i]>0) gate[i]/=area[i];
        const auto scale=std::cbrt(ratio);
        a["gate_min"]=gateLow;
        a["gate_max"]=gateHigh;
        a["membrane_area"]=grid.membraneArea*scale*scale;
        a["charge_error"]=chargeError;
        traces["membrane_voltage"].push_back(a["voltage_mean"]=sumVoltage/grid.membraneArea);
        traces["mean_gate"].push_back(a["gate_mean"]=sumGate/grid.membraneArea);
        traces["bath"].push_back(a["bath_mean"]=mean(false));
        if (c.moving) {
            auto& field=out.fields[3];
            auto& vec=field.vectors.emplace_back();
            const Point origin=scaled(grid.centre,1/c.lengthScale);
            for(std::size_t j=0;j<m.points.size();++j) {
                vec.push_back(scaled(minus(m.points[j],origin),scale-1));
                field.values.back()[j]=length(vec.back());
            }
            a["peak_strain"]=peakStrain;
            a["radius_ratio"]=scale;
            traces["relative_volume"].push_back(a["volume_ratio"]=ratio);
            traces["water_speed"].push_back(speed);
        }
    }
};
} // namespace

Output cell_detail::evolve(const Input& in,const PatchKinetics& factory,const WaterLaw& law) {
    in.poll();
    require((in.mode=="swelling")==bool(law),"Use motion for swelling, domain for fixed geometry.");
    require(!factory || (in.mode=="branched" || in.mode=="coupled" || in.mode=="swelling"),
            "Channel kinetics require a membrane.");
    Study model(in,factory);
    model.record(0);
    const auto& c=model.c;
    for(int i=1;i<=c.steps;++i) {
        in.poll();
        const auto oldScale=std::cbrt(model.ratio);
        if(c.moving) model.water(law);
        const auto scale=std::cbrt(model.ratio);
        if(c.active) model.electric((i-1)*c.dt,oldScale,scale);
        model.diffusion(scale);
        if(i%(c.steps/(c.frames-1))==0) model.record(c.dt*i);
    }
    return std::move(model.out);
}

Output domainWithKinetics(const Input& in,const PatchKinetics& factory) {
    return cell_detail::evolve(in,factory,{});
}
Output domain(const Input& in) {return domainWithKinetics(in,{});}
} // namespace penta::mp::cell
