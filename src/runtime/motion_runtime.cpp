#include "motion_runtime.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <set>
#include <penta/interfaces.hpp>
#include <penta/moving_restart.hpp>
#include <penta/motion_restart.hpp>
#include <penta/expression.hpp>

namespace penta::runtime::motion {
using namespace mp;
using Points=std::vector<Point>;
using Vec=std::vector<double>;
using Size=std::size_t;
void require(bool valid,const std::string& what) {
    if (!valid) throw std::invalid_argument(what);
}
std::string Request::option(const std::string& k,std::string fallback) const {
    require(!data.contains(k),"Expected text for "+k);
    if (text.contains(k)) {
        require(!text.at(k).empty(),"Empty value for "+k);
        return text.at(k);
    }
    return fallback;
}
double Request::number(const std::string& k,double fallback) const {
    require(!text.contains(k),"Expected scalar for "+k);
    if (!data.contains(k)) return fallback;
    const auto& v=data.at(k).values;
    require(v.size()==1 && std::isfinite(v.front()),"Expected finite scalar for "+k);
    return v.front();
}
int Request::integer(const std::string& k,int fallback,int maximum,int minimum) const {
    const auto x=number(k,fallback);
    require(x>=minimum && x<=maximum && x==std::floor(x),"Integer outside supported bounds for "+k);
    return int(x);
}
Vec Request::list(const std::string& k,Size limit) const {
    require(data.contains(k) && data.at(k).values.size()<=limit,"Missing or oversized numeric option: "+k);
    return data.at(k).values;
}
namespace {
void allowed(const Request& r,std::initializer_list<std::string_view> keys) {
    auto valid=[&](const auto& map) {
        for(auto& [k,v]:map) require(std::find(keys.begin(),keys.end(),k)!=keys.end(),"Unknown option for "+r.command+": "+k);
    };
    valid(r.text); valid(r.data);
}
void timesOk(const Vec& times) {
    require(times.size()>=2 && times.size()<=120 && times[0]>=0,"Provide 2 to 120 nonnegative output times.");
    for(Size k=1;k<times.size();++k)
        require(times[k]>times[k-1],"Times must increase strictly.");
}
double norm3(Point p) { return std::hypot(p[0],p[1],p[2]); }
double distance(Point a,Point b) {
    for(int j=0;j<3;++j) a[j]-=b[j];
    return norm3(a);
}
Vec magnitude(const Points& v) {
    Vec a;
    for(auto x:v) a.push_back(norm3(x));
    return a;
}
Table xyz(const Points& v,int d) {
    Table t{{},Size(d)};
    t.values.reserve(v.size()*d);
    for(auto& x:v) t.values.insert(t.values.end(),x.begin(),x.begin()+d);
    return t;
}
void append(Table& t,const Vec& v) {
    if(v.empty()) return;
    if(!t.values.empty()) require(v.size()==t.cols,"Changed motion field width.");
    t.cols=v.size();
    t.values.insert(t.values.end(),v.begin(),v.end());
}
void append(Table& t,Point x,int d) { append(t,Vec(x.begin(),x.begin()+d)); }
Table columns(const MovingValues& data) {
    Table t{{},data.size()};
    if (!data.empty()) for(Size i=0;i<data.front().size();++i)
        for(const auto& v:data) t.values.push_back(v.at(i));
    return t;
}
void grid(Data& f,const Space& s,std::string prefix={}) {
    const int d=s.domain.dimension;
    f.count[prefix+"order"]=s.order;
    f.count[prefix+"corners"]=s.domain.points.size();
    f.count["dimension"]=d;
    f.count[prefix+"dofs"]=s.points.size();
    f.tables[prefix+"points"]=xyz(s.points,d);
    Table t{{},Size(s.domain.corners)};
    Table edges{{},Size(d+2)};
    std::set<EdgeKey> seen;
    for (auto& e:s.elements) {
        for(int j=0;j<s.domain.corners;++j) t.values.push_back(double(e.nodes[j]+1));
        if (e.geometry.order==2) {
            int k=s.domain.corners;
            for(int i=0;i<s.domain.corners;++i) for(int j=i+1;j<s.domain.corners;++j,++k) {
                EdgeKey pair{std::min(e.nodes[i],e.nodes[j]),std::max(e.nodes[i],e.nodes[j])};
                if(!seen.insert(pair).second) continue;
                edges.values.push_back(double(pair[0]+1)); edges.values.push_back(double(pair[1]+1));
                auto p=e.geometry.nodes[k];
                edges.values.insert(edges.values.end(),p.begin(),p.begin()+d);
            }
        }
    }
    f.tables[prefix+"cells"]=std::move(t);
    if(!edges.values.empty()) f.tables[prefix+"geometry"]=std::move(edges);
}
void budget(Size nodes,Size cells,Size frames,Size extra=0) {
    require(nodes && cells && nodes<=150000 && cells<=100000 && frames<=120 &&
            (double(nodes)*(16+extra)+cells*9)*frames<=6.e6,
            "Reduce the motion mesh, field width or number of frames.");
}
Space volume(const Component& c,int order,const Check& check) {
    return buildSpace(c,domainSupport(c,Entity::Region,"",check),order,check);
}
void field(Data& f,const std::string& name,const std::string& unit,Table v) {
    f.text["field"]=name; f.text["unit"]=unit;
    f.count["width"]=v.cols;
    f.tables["values"]=std::move(v);
}
void start(Result& out,const Vec& ts,const std::string& mode) {
    if(mode=="transient") {
        timesOk(ts);
        out.summary.tables["times"]={ts};
        out.summary.count["steps"]=ts.size()-1;
    }
    out.summary.text["mode"]=mode;
}
void settings(const Request& r,MotionStudy& m) {
    m.method=r.option("smoothing",m.method);
    m.poisson=r.number("poisson",m.poisson);
    m.minJacobian=r.number("min_jacobian",m.minJacobian);
    if(r.profile) m.boundaries.push_back({r.option("boundary"),{},r.profile,{}});
}
void quality(const MovedMesh& m,Data& f,Data& summary) {
    f.scalar["min_jacobian"]=m.minJacobian; f.scalar["min_quality"]=m.minQuality;
    f.scalar["swept_volume"]=m.sweptVolume; f.scalar["gcl_error"]=m.gclError;
    f.scalar["measure"]=m.measure;
    f.tables["quality"]={m.quality}; f.tables["jacobian"]={m.jacobian};
    append(summary.tables["quality_history"],{m.minJacobian,m.minQuality,m.gclError,m.measure});
}
void initial(const Request& r,MotionTransport& p,const Component& c,const Check& check) {
    auto law=[&](MovingLaw& a,std::string key) {
        a.diffusion=r.number(key+"diffusion"); a.decay=r.number(key+"decay"); a.source=r.number(key+"source");
        auto k=key+"relative_velocity";
        if(r.data.contains(k) || r.text.contains(k)) {
            auto v=r.list(k,3);
            require(v.size()==Size(c.mesh.dimension),"Velocity dimension mismatch.");
            std::copy(v.begin(),v.end(),a.relativeVelocity.begin());
        }
    };
    law(p.bulk,""); law(p.membrane,"surface_");
    p.surface=r.option("surface");
    auto loc=r.option("location","boundary");
    require(loc=="boundary" || loc=="interface","Choose boundary or interface.");
    p.location=loc=="interface"?Entity::Interface:Entity::Boundary;
    p.adsorption=r.number("adsorption"); p.desorption=r.number("desorption");
    p.stabilize=r.integer("stabilize",1,1,0);
    auto fill=[&](MovingValues& v,Entity e,std::string sel,std::string k) {
        if(!r.data.contains(k) && !r.text.contains(k)) return;
        auto s=movingSpace(c,e,sel,check);
        if(r.text.contains(k)) {
            Expression fn(r.option(k),{"x","y","z"});
            auto& samples=v.emplace_back();
            for(auto& x:s.points) samples.push_back(fn.evaluate(x));
        } else for(double x:r.list(k,64)) v.emplace_back(s.points.size(),x);
    };
    fill(p.bulkValues,Entity::Region,"","initial"); fill(p.surfaceValues,p.location,p.surface,"surface_initial");
    require(!p.bulkValues.empty() || !p.surfaceValues.empty(),"Supply initial or surface_initial.");
    const auto w=std::max(p.bulkValues.size(),p.surfaceValues.size());
    const auto algebra=r.option("algebra");
    const std::map<std::string,Size> widths{{"H",4},{"O",8},{"P",5},{"C",2},{"R",1}};
    if(widths.contains(algebra)) require(widths.at(algebra)==w,"Inconsistent algebra coordinate count.");
    if(p.bulkValues.empty()) for(auto key:{"relative_velocity","source","diffusion","decay"})
        require(!r.text.contains(key) && !r.data.contains(key),"Set initial to activate bulk transport.");
    if(p.surfaceValues.empty()) for(auto key:{"surface","location","surface_relative_velocity","surface_diffusion","surface_source","surface_decay"})
        require(!r.text.contains(key) && !r.data.contains(key),"Set surface_initial to activate membrane transport.");
}
void moving(const Request& r,Result& out,const Check& check) {
    const bool transport=r.command=="mpmovingtransport";
    if(transport) allowed(r,{"times","smoothing","boundary","poisson","min_jacobian","remesh_quality","max_remeshes","x","y","z",
        "surface","location","diffusion","decay","source","relative_velocity","surface_diffusion","surface_decay","surface_source",
        "surface_relative_velocity","adsorption","desorption","initial","surface_initial","algebra","stabilize"});
    else allowed(r,{"times","smoothing","boundary","poisson","min_jacobian","remesh_quality","max_remeshes","x","y","z"});
    MotionStudy study;
    settings(r,study);
    require(bool(r.profile),"Provide a boundary displacement x, y or z.");
    study.remeshQuality=r.number("remesh_quality");
    auto limit=Size(r.integer("max_remeshes",1,4));
    const auto times=r.list("times");
    start(out,times,"transient");
    require(times.front()==0 || r.restart,"Begin prescribed motion at time zero.");
    auto ref=r.primary;
    Component previous;
    MotionTransport p;
    Size remeshes=0;
    auto& summary=out.summary;
    auto history=times;
    MotionRestart restored;
    if(r.restart) {
        auto& old=r.restart->tables.at("material_times").values;
        require(!old.empty() && old.front()==0 && old.back()==times.front() && old.size()+times.size()<=10001,
                "Mismatched material times or too many accumulated steps.");
        if(study.remeshQuality>0) {
            restored=restoreMotion(ref,study,old,limit,check);
            ref=std::move(restored.reference); remeshes=restored.remeshes;
        } else restored.accepted=moveMesh(ref,study,old.back(),nullptr,old.back(),check);
        history.insert(history.begin(),old.begin(),old.end()-1);
    }
    summary.tables["material_times"]={std::move(history)};
    for(Size k=0;k<times.size();++k) {
        auto m=!k && r.restart?std::move(restored.accepted):moveMesh(ref,study,times[k],k?&previous:nullptr,k?times[k-1]:0,check);
        auto& c=m.component;
        const int d=c.mesh.dimension;
        if(transport && !k) {
            initial(r,p,c,check);
            if(r.restart) {
                auto read=[&](MovingValues& data,const std::string& key) {
                    if(data.empty()) return;
                    const auto& t=r.restart->tables.at(key);
                    require(t.cols==data.size() && t.rows()==data.front().size(),"Incompatible transport restart.");
                    for(Size j=0;j<t.cols;++j) for(Size i=0;i<t.rows();++i)
                        data[j][i]=t.values.at(i*t.cols+j);
                };
                read(p.bulkValues,"values"); read(p.surfaceValues,"surface_values");
            }
        }
        Size w=std::max(p.bulkValues.size(),p.surfaceValues.size());
        budget(c.mesh.vertices.size(),c.mesh.cells.size(),times.size(),2*w);
        auto& f=out.frames.emplace_back();
        f.scalar["time"]=times[k]; f.count["remeshes"]=remeshes;
        auto s=movingSpace(c,Entity::Region,"",check);
        grid(f,s);
        quality(m,f,summary);
        Points u,v;
        for(auto i:s.domain.vertices) {u.push_back(m.displacement.at(i)); v.push_back(m.velocity.at(i));}
        f.tables["displacement"]=xyz(u,d); f.tables["mesh_velocity"]=xyz(v,d);
        field(f,"displacement","m",{magnitude(u)});
        if(transport) {
            MovingTransportResult a;
            if(k) {
                a=moveTransport(previous,c,p,times[k]-times[k-1],check);
                p.bulkValues=std::move(a.bulkValues); p.surfaceValues=std::move(a.surfaceValues);
            } else {
                require((p.bulkValues.empty() || p.bulkValues.size()==w) && (p.surfaceValues.empty() || p.surfaceValues.size()==w),
                        "Volume and surface coordinates must have equal width.");
                a.balance=a.surfaceAfter=a.bulkAfter=a.exchange=Vec(w);
                for(Size j=0;j<p.bulkValues.size();++j) a.bulkAfter[j]=integrate(s,p.bulkValues[j],check);
            }
            const bool membrane=!p.surfaceValues.empty();
            if(membrane) {
                auto skin=movingSpace(c,p.location,p.surface,check);
                if(!k) for(Size j=0;j<w;++j) a.surfaceAfter[j]=integrate(skin,p.surfaceValues[j],check);
                grid(f,skin,"surface_");
                f.tables["surface_values"]=columns(p.surfaceValues);
            }
            if(!p.bulkValues.empty()) field(f,"bulk","1",columns(p.bulkValues));
            else {
                f.text["field"]="surface"; f.text["unit"]="1";
                f.tables["values"]=f.tables.at("surface_values"); f.count["width"]=w;
            }
            f.text["algebra"]=r.option("algebra");
            append(summary.tables["bulk_inventory"],a.bulkAfter); append(summary.tables["surface_inventory"],a.surfaceAfter);
            append(summary.tables["balance_history"],a.balance); append(summary.tables["exchange"],a.exchange);
            double balance=0;
            for(auto x:a.balance) balance=std::max(balance,std::abs(x));
            f.scalar["balance"]=balance;
        }
        if(!k && r.restart) {
            f=*r.restart;
            f.tables.erase("material_times");
        }
        // Remesh between accepted frames only. Transfer both concentrations
        // and keep a matching material reference for total displacement.
        if(m.needsRemesh && k+1<times.size() && remeshes<limit) {
            std::vector<RemeshField> fields;
            for(auto& v:p.bulkValues) fields.push_back({Entity::Region,"",v});
            for(auto& v:p.surfaceValues) fields.push_back({p.location,p.surface,v});
            auto split=remeshMoving(m,study,fields,check,&ref);
            if(split.remeshed) {
                ++remeshes;
                Size i=0;
                for(auto& v:p.bulkValues) v=std::move(split.fields.at(i++).values);
                for(auto& v:p.surfaceValues) v=std::move(split.fields.at(i++).values);
                ref=std::move(split.reference);
                previous=std::move(split.component);
                continue;
            }
        }
        previous=std::move(c);
    }
}
void solidFrame(Data& f,const SolidSolution& a,const Points& v,const Points& acc,bool coupled,double kinetic) {
    const int d=a.space.domain.dimension;
    const std::string prefix=coupled?"solid_":"";
    grid(f,a.space,prefix);
    f.tables["displacement"]=xyz(a.displacement,d);
    f.tables[prefix+"velocity"]=xyz(v,d);
    f.tables[prefix+"acceleration"]=xyz(acc,d);
    f.scalar["strain_energy"]=a.energy; f.scalar["kinetic_energy"]=kinetic;
    append(f.tables["reaction_force"],a.reaction,d);
    if(!a.stress.empty()) {
        for(auto& t:a.stress) append(f.tables["stress"],Vec(t.begin(),t.end()));
        if(!a.strain.empty()) f.tables["von_mises"]={deriveFields(a.stress,a.strain).mises};
    }
    if(!coupled) {
        field(f,"displacement","m",{magnitude(a.displacement)});
        f.scalar["residual"]=a.residual;
        f.count["iterations"]=a.iterations;
    }
}
void dynamics(const Request& r,Result& out,const Check& check) {
    DynamicStudy p;
    auto& m=p.solid;
    m=r.solid;
    const auto mode=r.option("type","transient");
    if(mode=="modal") allowed(r,{"type","order","tension","count"});
    else if(mode=="harmonic") allowed(r,{"type","order","tension","mass_damping","stiffness_damping","relaxation_fraction","relaxation_time","frequencies"});
    else {
        require(mode=="transient","Choose transient, modal or harmonic.");
        allowed(r,{"type","order","tension","times","spectral_radius","mass_damping","stiffness_damping",
                   "relaxation_fraction","relaxation_time","initial_x","initial_y","initial_z","velocity_x","velocity_y",
                   "velocity_z","load","max_iterations","tolerance"});
    }
    const auto& c=r.primary;
    m.order=r.integer("order",2,2);
    m.maxNewton=r.integer("max_iterations",30,500); m.tolerance=r.number("tolerance",1.e-8);
    p.tension=r.number("tension");
    p.spectralRadius=r.number("spectral_radius",1);
    p.massDamping=r.number("mass_damping"); p.stiffnessDamping=r.number("stiffness_damping");
    p.relaxationTime=r.number("relaxation_time"); p.relaxationFraction=r.number("relaxation_fraction");
    const auto s=volume(c,m.order,check);
    const int d=c.mesh.dimension;
    auto& sum=out.summary;
    auto amplitude=[&](const Points& u,const Points& b=Points{}) {
        double a=0;
        for(Size i=0;i<u.size();++i) a=std::max(a,std::hypot(norm3(u[i]),b.empty()?0:norm3(b.at(i))));
        sum.tables["amplitude"].values.push_back(a);
    };
    if(mode!="transient") {
        start(out,{},mode);
        auto write=[&](double hz,double residual,const Points& u,const Points& b) {
            auto& f=out.frames.emplace_back();
            grid(f,s);
            f.scalar["residual"]=residual;
            f.tables["displacement"]=xyz(u,d); f.tables["imaginary"]=xyz(b,d);
            f.tables["frequency"]={{hz}};
            auto mag=magnitude(u);
            if(!b.empty()) for(Size i=0;i<mag.size();++i) mag[i]=std::hypot(mag[i],norm3(b.at(i)));
            field(f,p.tension>0?"membrane":"displacement",b.empty()?"mass normalised":"m",{mag});
            sum.tables["frequency"].values.push_back(hz);
            amplitude(u,b);
        };
        if(mode=="modal") {
            const int n=r.integer("count",3,64);
            budget(s.points.size(),s.elements.size(),n);
            for(auto& a:modalDynamics(c,p,n,check)) write(a.frequency,a.residual,a.displacement,{});
        } else {
            auto list=r.list("frequencies");
            budget(s.points.size(),s.elements.size(),list.size());
            for(auto hz:list) {
                auto a=harmonicDynamics(c,p,hz,check);
                write(hz,a.residual,a.real,a.imaginary);
            }
        }
        return;
    }
    auto times=r.list("times");
    start(out,times,mode);
    budget(s.points.size(),s.elements.size(),times.size(),12);
    if(r.displacement) for(auto x:s.points) p.displacement.push_back(r.displacement(x,times.front()));
    if(r.velocity) for(auto x:s.points) p.velocity.push_back(r.velocity(x,times.front()));
    Expression load(r.option("load","1"),{"t"});
    DynamicState state;
    for(Size i=0;i<times.size();++i) {
        const double factor=load.evaluate(std::array<double,1>{times[i]});
        m.bodyForce=r.solid.bodyForce; m.boundaries=r.solid.boundaries;
        for(auto& x:m.bodyForce) x*=factor;
        for(auto& b:m.boundaries) if(b.type=="traction" || b.type=="pressure") for(auto& x:b.value) x*=factor;
        if(!i && r.restart) {
            const auto& saved=*r.restart;
            state.time=saved.scalar.at("time");
            require(state.time==times[0],"Mismatched saved time.");
            state.solid.space=s;
            auto read=[&](std::string k){return points(saved.tables.at(k));};
            state.solid.displacement=read("displacement");
            state.velocity=read("velocity"); state.acceleration=read("acceleration");
            state.imbalance=read("imbalance");
            if(p.relaxationFraction) state.relaxed=read("relaxed");
            state.solid.energy=saved.scalar.at("strain_energy"); state.kinetic=saved.scalar.at("kinetic_energy");
            state.solid.reaction=read("reaction_force").at(0);
        } else if(!i) { state=initialDynamics(c,p,check); state.time=times[0]; }
        else state=stepDynamics(c,p,state,times[i]-times[i-1],check);
        auto& f=out.frames.emplace_back();
        f.scalar["time"]=times[i];
        solidFrame(f,state.solid,state.velocity,state.acceleration,false,state.kinetic);
        f.tables["imbalance"]=xyz(state.imbalance,d); f.tables["relaxed"]=xyz(state.relaxed,d);
        if(!i && r.restart) f=*r.restart;
        if(p.tension>0) {
            f.text["field"]="membrane";
            for(Size j=0;j<state.solid.displacement.size();++j) f.tables["values"].values[j]=state.solid.displacement[j][0];
        }
        amplitude(state.solid.displacement);
        append(sum.tables["energy_history"],{state.kinetic,state.solid.energy});
    }
}
void fluid(Data& f,const FlowSolution& a,const MovedMesh& m,double time,Data& sum) {
    const int d=a.space.domain.dimension;
    grid(f,a.space);
    quality(m,f,sum);
    f.tables["velocity"]=xyz(a.velocity,d); f.tables["mesh_velocity"]=xyz(m.p2Velocity,d);
    f.tables["mesh_displacement"]=xyz(m.p2Displacement,d);
    f.tables["pressure"]={a.pressure}; f.tables["flow_rate"]={a.flowRate};
    f.tables["pressure_points"]=xyz(a.space.domain.points,d);
    f.tables["speed"]={magnitude(a.velocity)};
    field(f,"speed","m/s",f.tables["speed"]);
    f.scalar["max_speed"]=*std::max_element(f.tables["speed"].values.begin(),f.tables["speed"].values.end());
    f.scalar["time"]=time; f.scalar["divergence_l2"]=a.divergenceL2; f.scalar["residual"]=a.residual;
    f.count["iterations"]=a.iterations;
    double in=0,ex=0;
    for(auto x:a.flowRate) {in-=std::min(x,0.); ex+=std::max(x,0.);}
    f.scalar["inflow"]=in; f.scalar["outflow"]=ex;
}
void ale(const Request& r,Result& out,const Check& check) {
    allowed(r,{"times","boundary","x","y","z","smoothing","poisson","min_jacobian","scheme","solver","tolerance"});
    AleFlowPlan p;
    settings(r,p.motion);
    require(bool(r.profile),"Supply the imposed wall displacement.");
    p.fluid=r.flow; p.initialVelocity=r.initialVelocity;
    p.times=r.list("times"); p.method=r.option("scheme","be");
    p.fluid.solver=r.option("solver","auto");
    p.fluid.tolerance=r.number("tolerance",1.e-8);
    start(out,p.times,"transient");
    budget(volume(r.primary,2,check).points.size(),r.primary.mesh.cells.size(),p.times.size(),6);
    auto runFlow=[&]() {
        if(!r.restart) return solveAleFlow(r.primary,p,check);
        auto load=[&](std::string prefix) {
            AleFlowFrame state;
            auto& saved=*r.restart;
            state.time=saved.scalar.at(prefix+"time");
            state.flow.velocity=points(saved.tables.at(prefix+"velocity"));
            state.flow.pressure=saved.tables.at(prefix+"pressure").values;
            state.mesh.p2Displacement=points(saved.tables.at(prefix+"mesh_displacement"));
            return state;
        };
        auto a=load(""),b=load("prior_");
        return solveAleFlowFrom(r.primary,p,a,&b,check);
    };
    auto history=runFlow();
    for(auto& state:history.frames) {
        auto& f=out.frames.emplace_back();
        if(r.restart && out.frames.size()==1) {
            f=*r.restart;
            for(auto k:{"prior_velocity","prior_pressure","prior_mesh_displacement"}) f.tables.erase(k);
            f.scalar.erase("prior_time");
            append(out.summary.tables["quality_history"],{f.scalar.at("min_jacobian"),f.scalar.at("min_quality"),
                f.scalar.at("gcl_error"),f.scalar.at("measure")});
            continue;
        }
        fluid(f,state.flow,state.mesh,state.time,out.summary);
        f.tables["displacement"]=f.tables["mesh_displacement"];
        f.tables["force"]=xyz(state.flow.force,r.primary.mesh.dimension);
    }
}
void coupling(Request& r,Result& out,const Check& check) {
    FsiPlan p;
    auto& sum=out.summary;
    const bool reference=r.command=="mpfsibenchmark";
    if(reference) {
        allowed(r,{"level","times","method","tolerance","absolute_tolerance","max_iterations","relaxation","solver","smoothing"});
        require(r.benchmark=="FSI1" || r.benchmark=="FSI2","Choose FSI1 or FSI2.");
        require(r.benchmark!="FSI1" || !(r.data.contains("times") || r.text.contains("times")),"FSI1 is stationary.");
        auto h=turekHron(r.benchmark=="FSI1"?1:2,r.integer("level",0,2,0));
        r.primary=std::move(h.fluid); r.structure=std::move(h.solid); p=std::move(h.plan);
    } else {
        allowed(r,{"fluid_boundary","solid_boundary","times","method","tolerance","absolute_tolerance","max_iterations",
                   "relaxation","smoothing","poisson","min_jacobian","order","mass_damping","stiffness_damping","solver","probe"});
        p.fluid=r.flow; p.solid=r.solid; p.initialVelocity=r.initialVelocity;
        p.fluidBoundary=r.option("fluid_boundary"); p.solidBoundary=r.option("solid_boundary");
        p.solid.order=r.integer("order",2,2);
        p.massDamping=r.number("mass_damping"); p.stiffnessDamping=r.number("stiffness_damping");
    }
    settings(r,p.motion);
    p.fluid.solver=r.option("solver",p.fluid.solver);
    p.method=r.option("method",p.method);
    p.relaxation=r.number("relaxation",p.relaxation); p.tolerance=r.number("tolerance",p.tolerance);
    p.absoluteTolerance=r.number("absolute_tolerance",p.absoluteTolerance);
    p.maxIterations=r.integer("max_iterations",int(p.maxIterations),200);
    if(r.data.contains("times") || r.text.contains("times")) p.times=r.list("times");
    start(out,p.times,p.times.empty()?"stationary":"transient");
    budget(volume(r.primary,2,check).points.size()+volume(r.structure,p.solid.order,check).points.size(),
           r.primary.mesh.cells.size()+r.structure.mesh.cells.size(),std::max<Size>(1,p.times.size()),10);
    const int d=r.primary.mesh.dimension;
    Vec probeAt;
    if(reference) probeAt={.6,.2};
    else if(r.data.contains("probe") || r.text.contains("probe")) probeAt=r.list("probe",3);
    require(probeAt.empty() || probeAt.size()==Size(d),"Supply one probe point in reference metres.");
    const auto runCoupled=[&](){
        if(!r.restart) return solveFsi(r.primary,r.structure,p,check);
        FsiFrame a;
        auto& saved=*r.restart;
        a.time=saved.scalar.at("time");
        a.flow.velocity=points(saved.tables.at("velocity"));
        a.flow.pressure=saved.tables.at("pressure").values;
        a.mesh.p2Displacement=points(saved.tables.at("mesh_displacement"));
        a.solid.displacement=points(saved.tables.at("displacement"));
        a.solidVelocity=points(saved.tables.at("solid_velocity"));
        a.solidAcceleration=points(saved.tables.at("solid_acceleration"));
        return solveFsiFrom(r.primary,r.structure,p,a,check);
    };
    const auto result=runCoupled();
    for(auto& a:result.frames) {
        auto& f=out.frames.emplace_back();
        if(r.restart && out.frames.size()==1) {
            f=*r.restart;
            append(sum.tables["quality_history"],{f.scalar.at("min_jacobian"),f.scalar.at("min_quality"),
                f.scalar.at("gcl_error"),f.scalar.at("measure")});
            Vec force=f.tables.at("force").values;
            force.at(0)=f.scalar.at("drag"); force.at(1)=f.scalar.at("lift");
            append(sum.tables["force_history"],force);
            append(sum.tables["work_history"],{f.scalar.at("work"),f.scalar.at("transferred_work")});
            append(sum.tables["energy_history"],{f.scalar.at("kinetic_energy"),f.scalar.at("strain_energy")});
            sum.tables["residual_history"].values.push_back(f.scalar.at("residual"));
            sum.tables["iterations_per_step"].values.push_back(double(f.count.at("iterations")));
            if(!probeAt.empty()) append(sum.tables["tip_history"],f.tables.at("tip").values);
            continue;
        }
        fluid(f,a.flow,a.mesh,a.time,sum);
        solidFrame(f,a.solid,a.solidVelocity,a.solidAcceleration,true,a.kinetic);
        f.text["method"]=p.method;
        f.scalar["residual"]=a.residual; f.scalar["velocity_mismatch"]=a.velocityMismatch;
        f.count["iterations"]=a.iterations;
        f.tables["history"]={a.history}; f.tables["relaxations"]={a.relaxations};
        append(f.tables["force"],a.force,d); append(f.tables["transferred_force"],a.transferred,d);
        f.scalar["work"]=a.work; f.scalar["transferred_work"]=a.transferredWork;
        f.scalar["force_error"]=distance(a.force,a.transferred); f.scalar["work_error"]=std::abs(a.work-a.transferredWork);
        Point total=a.force;
        if(reference) {
            total={};
            for(Size j=0;j<a.mesh.component.mesh.boundary.size();++j)
                if(a.mesh.component.mesh.boundary[j].tag>=4)
                    for(int k=0;k<d;++k) total[k]+=a.flow.force.at(j)[k];
        }
        f.scalar["drag"]=total[0]; f.scalar["lift"]=total[1];
        append(sum.tables["force_history"],total,d);
        append(sum.tables["work_history"],{a.work,a.transferredWork});
        append(sum.tables["energy_history"],{a.kinetic,a.solid.energy});
        sum.tables["residual_history"].values.push_back(a.residual);
        sum.tables["iterations_per_step"].values.push_back(double(a.iterations));
        if(!probeAt.empty()) {
            Point x{},tip{};
            std::copy(probeAt.begin(),probeAt.end(),x.begin());
            auto [k,b]=locate(a.solid.space,x,check);
            auto& e=a.solid.space.elements.at(k);
            auto phi=evaluateSpace(e,b);
            for(int i=0;i<e.count;++i) for(int l=0;l<d;++l) tip[l]+=phi.values[i]*a.solid.displacement.at(e.nodes[i])[l];
            append(f.tables["tip"],tip,d); append(sum.tables["tip_history"],tip,d);
        }
    }
}
} // namespace

Result run(Request r,const Check& check) {
    Result out;
    if(r.command=="mpmotion" || r.command=="mpmovingtransport") moving(r,out,check);
    else if(r.command=="mpdynamics") dynamics(r,out,check);
    else if(r.command=="mpale") ale(r,out,check);
    else coupling(r,out,check);
    require(!out.frames.empty(),"The motion study produced no frames.");
    for(auto& f:out.frames) {
        f.text["mode"]=out.summary.text.at("mode");
        f.text["component"]=r.primary.name;
    }
    return out;
}
Points points(const Table& a) {
    require((a.cols==2 || a.cols==3) && a.values.size()%a.cols==0,"Malformed point matrix.");
    Points v(a.rows());
    for(Size j=0;j<a.rows();++j) std::copy_n(a.values.begin()+j*a.cols,a.cols,v[j].begin());
    return v;
}
Space restoreSpace(const Data& f,const std::string& prefix,const Check& check) {
    const auto& a=f.tables.at(prefix+"points");
    const auto& t=f.tables.at(prefix+"cells");
    const auto n=f.count.at(prefix+"corners"),order=f.count.at(prefix+"order");
    require(n && n<=a.rows() && a.rows()<=150000 && t.cols==a.cols+1 && t.rows()<=100000 &&
            (order==1 || order==2),"Invalid saved volume dimensions.");
    Component c;
    auto& mesh=c.mesh;
    mesh.vertices=points(a); mesh.vertices.resize(n);
    mesh.dimension=int(a.cols);
    auto id=[&](double x) {
        require(x>=1 && x<=n && std::floor(x)==x,"Bad motion connectivity.");
        return Size(x-1);
    };
    for(Size i=0;i<t.rows();++i) {
        auto& cell=mesh.cells.emplace_back();
        for(Size j=0;j<t.cols;++j) cell.nodes[j]=id(t.values.at(i*t.cols+j));
    }
    if(f.tables.contains(prefix+"geometry")) {
        auto& b=f.tables.at(prefix+"geometry");
        require(b.cols==a.cols+2,"Invalid edge map.");
        for(Size i=0;i<b.rows();++i) {
            const auto k=i*b.cols;
            auto& p=mesh.midpoints[{id(b.values[k]),id(b.values[k+1])}];
            for(Size j=0;j<a.cols;++j) p[j]=b.values[k+2+j];
        }
    }
    auto s=buildSpace(c,buildDomain(mesh,Entity::Region,{},1,check),int(order),check);
    require(s.points.size()==a.rows(),"Inconsistent saved order.");
    return s;
}

namespace {
struct DisplayField {
    Space space;
    Vec values;
    std::string key,unit;
    bool cell=false,solid=false;
};
DisplayField displayField(const Data& f,const View& v,const Check& check) {
    DisplayField a;
    const auto& q=v.quantity;
    const auto& t=f.tables;
    a.solid=t.contains("solid_points") && (q=="displacement" || q=="solid_velocity" || q=="solid_acceleration" || q=="von_mises");
    a.space=restoreSpace(f,a.solid?"solid_":"",check);
    a.key=q;
    if(q=="values") a.unit=f.text.at("unit");
    else if(q=="pressure" || q=="von_mises") a.unit="Pa";
    else if(q=="displacement" || q=="imaginary" || q=="mesh_displacement") a.unit="m";
    else if(q=="acceleration" || q=="solid_acceleration") a.unit="m/s^2";
    else if(q=="speed" || q=="velocity" || q=="mesh_velocity" || q=="solid_velocity") a.unit="m/s";
    else if(q=="quality" || q=="jacobian") a.unit="1";
    else throw std::invalid_argument("Unknown motion quantity: "+q);
    require(t.contains(q),"This frame has no "+q+" data.");
    const auto& src=t.at(q);
    a.cell=q=="quality" || q=="jacobian" || q=="von_mises";
    require(v.coordinate<=src.cols,"Invalid motion coordinate.");
    if(src.cols>1 && !v.coordinate && q!="values") a.values=magnitude(points(src));
    else for(Size i=0;i<src.rows();++i) a.values.push_back(src.values.at(i*src.cols+(v.coordinate?v.coordinate-1:0)));
    if(q=="pressure") {
        require(a.values.size()==a.space.domain.points.size(),"Inconsistent pressure space.");
        a.values.resize(a.space.points.size());
        for(auto [edge,i]:a.space.edges)
            a.values.at(i)=std::midpoint(a.values.at(a.space.domain.local.at(edge[0])),a.values.at(a.space.domain.local.at(edge[1])));
    }
    require(a.values.size()==(a.cell?a.space.elements.size():a.space.points.size()),"Inconsistent motion field size.");
    return a;
}
}
FieldView render(const Data& f,View view,std::string& unit,const Check& check) {
    auto a=displayField(f,view,check);
    unit=a.unit;
    auto& opt=view.options;
    const auto& t=f.tables;
    opt.cellValues=a.cell;
    Points arrows,u;
    if(!view.vectors.empty()) {
        require(view.vectors=="velocity" || view.vectors=="mesh_velocity" || view.vectors=="solid_velocity" ||
            view.vectors=="displacement" || view.vectors=="acceleration","Invalid motion vector field.");
        arrows=points(t.at(view.vectors));
    }
    if(a.solid || f.text.at("motion_kind")=="mpdynamics") {
        if(f.text.at("field")!="membrane") u=points(t.at("displacement"));
        else opt.scale=0;
    } else {
        // Fluid and transported fields already use current spatial points.
        opt.scale=0;
        if(opt.original) {
            auto it=t.find(t.contains("mesh_displacement")?"mesh_displacement":"displacement");
            require(it!=t.end(),"Cannot recover the material mesh.");
            u=points(it->second);
            require(u.size()==a.space.points.size(),"Incompatible displacement.");
            for(auto& x:u) for(auto& y:x) y=-y;
            opt.original=false;
        }
    }
    auto grid=sampleField(a.space,a.values,opt,u,arrows,check);
    if(view.options.scale==0 && !u.empty() && !a.solid && f.text.at("motion_kind")!="mpdynamics") {
        auto base=opt;
        base.scale=1;
        auto original=sampleField(a.space,a.values,base,u,{},check);
        for(auto tri:original.triangles) for(int k=0;k<3;++k)
            grid.lines.push_back({original.points.at(tri[k]),original.points.at(tri[(k+1)%3])});
    }
    if(view.overlay && t.contains("solid_points") && !a.solid && opt.section==Section::Full) {
        SolidSolution wall;
        wall.space=restoreSpace(f,"solid_",check);
        wall.displacement=points(t.at("displacement"));
        overlaySolid(grid,wall,1,check);
    }
    require(!grid.scalars.empty(),"Section misses this mesh.");
    return grid;
}
Table probe(const Data& f,const Table& positions,const View& view,const Check& check) {
    auto a=displayField(f,view,check);
    require(positions.cols==Size(a.space.domain.dimension) && positions.rows()<=50000000/a.space.elements.size(),
            "Supply bounded probe positions in metres.");
    Table out;
    for(auto x:points(positions)) {
        if(a.cell) out.values.push_back(a.values.at(locate(a.space,x,check).first));
        else out.values.push_back(mp::probe(a.space,a.values,x,check));
    }
    return out;
}
} // namespace penta::runtime::motion
