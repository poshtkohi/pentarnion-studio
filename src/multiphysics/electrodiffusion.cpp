#include "penta/electrodiffusion.hpp"
#include <algorithm>
#include <limits>
#include <numeric>

namespace penta::mp::cell {
namespace {
constexpr double R=8.31446261815324, F=96485.33212;
using Line=std::vector<double>;
using Row=std::array<double,3>; // positive, negative, reduced potential
using Block=std::array<Row,3>;
struct Equation {
    Block left{},diag{},right{};
    Row rhs{};
};

void require(bool ok,const char* why) {
    if (!ok) throw std::invalid_argument(why);
}
double positive(double a) {
    require(std::isfinite(a) && a>0,"Expected a positive finite electrochemical parameter");
    return a;
}
int integer(double a,int lo,int hi) {
    require(a>=lo && a<=hi && std::floor(a)==a,"Invalid ion valence or discretization count");
    return static_cast<int>(a);
}

// Solve a block tridiagonal system by factoring one 3x3 pivot block at a time.
// Local partial pivoting acts on both the next block and the load vector.
void eliminate(std::vector<Equation>& equations) {
    for (std::size_t i=0;i<equations.size();++i) {
        auto& e=equations[i];
        if (i) {
            const auto& prev=equations[i-1];
            for (int j=0;j<3;++j) for (int k=0;k<3;++k) {
                e.rhs[j]-=e.left[j][k]*prev.rhs[k];
                for (int m=0;m<3;++m) e.diag[j][m]-=e.left[j][k]*prev.right[k][m];
            }
        }
        for (int j=0;j<3;++j) {
            int p=j;
            for (int k=j+1;k<3;++k) if (std::abs(e.diag[k][j])>std::abs(e.diag[p][j])) p=k;
            std::swap(e.diag[j],e.diag[p]); std::swap(e.right[j],e.right[p]); std::swap(e.rhs[j],e.rhs[p]);
            const double pivot=e.diag[j][j];
            if (!std::isfinite(pivot) || pivot==0) throw std::runtime_error("Singular ionic transport Jacobian");
            e.rhs[j]/=pivot;
            for (int k=0;k<3;++k) { e.diag[j][k]/=pivot; e.right[j][k]/=pivot; }
            for (int k=0;k<3;++k) if (k!=j) {
                const double a=e.diag[k][j];
                e.rhs[k]-=a*e.rhs[j];
                for (int m=0;m<3;++m) {
                    e.diag[k][m]-=a*e.diag[j][m];
                    e.right[k][m]-=a*e.right[j][m];
                }
            }
        }
    }
    for (std::size_t i=equations.size()-1;i>0;--i)
        for (int j=0;j<3;++j) for (int k=0;k<3;++k)
            equations[i-1].rhs[j]-=equations[i-1].right[j][k]*equations[i].rhs[k];
}

// B(x)=x/(exp(x)-1) and B'(x). Avoid loss of digits at zero drift.
struct Weight {double b,d;};
Weight bernoulli(double x) {
    if (std::abs(x)<1e-3) {
        const double y=x*x;
        return {1-x/2+y*(1./12-y/720),-0.5+x*(1./6-y/180)};
    }
    const double b=x>700?0:x/std::expm1(x);
    return {b,b*((1-b)/x-1)};
}
double average(const Line& y) {
    return (std::accumulate(y.begin()+1,y.end()-1,0.)+(y.front()+y.back())/2)/double(y.size()-1);
}
double error(double a,double b,double scale) {
    return std::abs(a-b)/std::max({scale,std::abs(a),std::abs(b)});
}
} // namespace

Transport solveIons(const Electrolyte& el,const IonProfile& state,double dt,
                    std::span<const double> fixed,const scene::Check& check) {
    if (check) check();
    const auto count=state.potential.size();
    require(count>=3 && count<=100001 && state.positive.size()==count && state.negative.size()==count &&
            (fixed.empty() || fixed.size()==count),"Inconsistent ionic channel grid");
    require(dt>=0 && std::isfinite(dt),"Time increment must be finite and nonnegative");
    const std::size_t n=count-1;
    const double h=positive(el.length)/double(n),vt=R*positive(el.temperature)/F;
    const double z[]={double(integer(el.zPlus,1,8)),double(integer(el.zMinus,-8,-1))};
    const double d[]={positive(el.dPlus),positive(el.dMinus)};
    const double c0=positive(std::max(average(state.positive),average(state.negative)));
    const double g=positive(positive(el.permittivity)*vt/(F*c0*h*h));
    const double mass[]={dt?positive(h*h/(d[0]*dt)):0,dt?positive(h*h/(d[1]*dt)):0};
    std::vector<Row> u(count),initial(count);
    for (std::size_t i=0;i<count;++i) {
        require(std::isfinite(state.potential[i]/vt) && (fixed.empty() || std::isfinite(fixed[i])),
                "Expected finite voltage and fixed charge");
        initial[i]=u[i]={positive(state.positive[i]/c0),positive(state.negative[i]/c0),state.potential[i]/vt};
    }

    Transport out;
    out.fluxPlus.resize(n);
    out.fluxMinus.resize(n);
    std::vector<Equation> eq(count);
    // Newton's method solves both continuity equations and Poisson together.
    // Each face flux is assembled once with opposite signs in adjacent rows.
    auto assemble=[&] {
        if (check) check();
        std::fill(eq.begin(),eq.end(),Equation{});
        for (std::size_t i=0;i<=n;++i) {
            auto& e=eq[i];
            const bool wall=!i || i==n;
            for (int k=0;k<2;++k) {
                e.diag[k][k]=mass[k]*(wall?0.5:1);
                e.rhs[k]=e.diag[k][k]*(initial[i][k]-u[i][k]);
            }
            if (wall) {
                e.diag[2][2]=1;
                e.rhs[2]=initial[i][2]-u[i][2];
            } else {
                e.diag[2]={-z[0],-z[1],2*g};
                e.left[2][2]=e.right[2][2]=-g;
                e.rhs[2]=g*((u[i-1][2]-u[i][2])+(u[i+1][2]-u[i][2]))
                    +z[0]*u[i][0]+z[1]*u[i][1]+(fixed.empty()?0:fixed[i]/(F*c0));
            }
        }
        for (std::size_t i=0;i<n;++i) for (int k=0;k<2;++k) {
            const double drop=z[k]*(u[i+1][2]-u[i][2]);
            const auto a=bernoulli(drop),b=bernoulli(-drop);
            const double f=a.b*u[i][k]-b.b*u[i+1][k];
            (k?out.fluxMinus:out.fluxPlus)[i]=d[k]*c0*f/h;
            const double df=z[k]*(a.d*u[i][k]+b.d*u[i+1][k]);
            auto& l=eq[i]; auto& r=eq[i+1];
            l.rhs[k]-=f;             r.rhs[k]+=f;
            l.diag[k][k]+=a.b;       r.left[k][k]-=a.b;
            l.right[k][k]-=b.b;      r.diag[k][k]+=b.b;
            l.diag[k][2]-=df;        r.left[k][2]+=df;
            l.right[k][2]+=df;       r.diag[k][2]-=df;
        }
        if (!dt) for (auto i:{std::size_t(0),n}) for (int k=0;k<2;++k) {
            eq[i].left[k]=eq[i].right[k]=eq[i].diag[k]={};
            eq[i].diag[k][k]=1;
            eq[i].rhs[k]=initial[i][k]-u[i][k];
        }
        double norm=0;
        // The Laplacian scales as h^-2. At very fine resolutions the
        // subtraction of neighbouring potentials limits its attainable
        // absolute residual. Account for roundoff in each row separately.
        for (std::size_t i=0;i<count;++i) for (int k=0;k<3;++k) {
            const double v=eq[i].rhs[k];
            if (!std::isfinite(v)) return std::numeric_limits<double>::infinity();
            const double coeff=k==2?(i && i<n?4*g:1):mass[k];
            const double roundoff=8*std::numeric_limits<double>::epsilon()*coeff*std::abs(u[i][k]);
            norm=std::max(norm,std::abs(v)/(1+roundoff/1e-12));
        }
        return norm;
    };
    out.residual=assemble();
    std::vector<Row> prior(count),step(count);
    while (out.residual>1e-12) {
        if (++out.iterations>100) throw std::runtime_error("Ionic transport did not converge");
        eliminate(eq);
        prior=u;
        double scale=1;
        for (std::size_t i=0;i<count;++i) {
            step[i]=eq[i].rhs;
            for (int k=0;k<2;++k) if (step[i][k]<0)
                scale=std::min(scale,-0.95*prior[i][k]/step[i][k]);
        }
        for (;;) {
            if (scale<1e-12) throw std::runtime_error("Ionic Newton step failed. Reduce voltage or time step");
            for (std::size_t i=0;i<count;++i) for (int k=0;k<3;++k)
                u[i][k]=prior[i][k]+scale*step[i][k];
            const double norm=assemble();
            if (norm<out.residual) { out.residual=norm; break; }
            scale*=0.5;
        }
    }
    auto& p=out.profile;
    Line rho(count);
    for (std::size_t i=0;i<count;++i) {
        p.positive.push_back(positive(c0*u[i][0]));
        p.negative.push_back(positive(c0*u[i][1]));
        p.potential.push_back(vt*u[i][2]);
        rho[i]=F*c0*(z[0]*u[i][0]+z[1]*u[i][1])+(fixed.empty()?0:fixed[i]);
        require(std::isfinite(p.potential.back()) && std::isfinite(rho[i]) &&
                (i==n || (std::isfinite(out.fluxPlus[i]) && std::isfinite(out.fluxMinus[i]))),
                "Nonfinite ion transport state");
    }
    // Include the half control volumes touching the two Dirichlet boundaries.
    out.leftCharge=el.permittivity*(p.potential[0]-p.potential[1])/h-h*rho[0]/2;
    out.rightCharge=el.permittivity*(p.potential[n]-p.potential[n-1])/h-h*rho[n]/2;
    out.balance=error(out.leftCharge+out.rightCharge,-average(rho)*el.length,F*c0*el.length);
    if (dt) {
        out.balance=std::max({out.balance,error(average(state.positive),average(p.positive),c0),
            error(average(state.negative),average(p.negative),c0)});
    } else for (int k=0;k<2;++k) {
        const auto& rates=k?out.fluxMinus:out.fluxPlus;
        for (double v:rates) out.balance=std::max(out.balance,error(v,rates[0],c0*d[k]/el.length));
    }
    require(std::isfinite(out.leftCharge) && std::isfinite(out.rightCharge) && std::isfinite(out.balance),
            "Nonfinite electrode charge or balance");
    return out;
}

namespace {
// The host may draw the same solution on different meshes. Retain the actual
// one-dimensional samples as traces so very thin layers can be inspected.
struct Section {
    const Input& in;
    Output out;
    int n;
    double length,vt;
    Line x;
    struct Sample {std::size_t i; double f;};
    std::vector<Sample> samples;
    Section(const Input& input,double defaultLength,int axis=0,bool split=false)
        :in(input),n(integer(in.get("intervals",160),4,4096)),
        length(positive(in.get("length",defaultLength))),vt(R*positive(in.get("temperature",298.15))/F) {
        require(!in.mesh.points.empty(),"Ionic transport needs a display mesh");
        double lo=in.mesh.points.front()[axis],hi=lo;
        for (const auto& p:in.mesh.points) {
            require(std::isfinite(p[axis]),"Nonfinite display coordinate");
            lo=std::min(lo,p[axis]); hi=std::max(hi,p[axis]);
        }
        require(std::isfinite(hi-lo) && hi>lo,"Ionic projection has zero or invalid coordinate range");
        // Two separate traces at the interface keep a membrane jump sharp.
        for (int i=0;i<=n;++i) x.push_back(double(i)/n);
        if (split) {
            auto it=std::lower_bound(x.begin(),x.end(),0.5);
            x.insert(it,n%2?2:1,0.5);
        }
        for (auto a:x) out.traces["distance"].push_back(length*a);
        samples.reserve(in.mesh.points.size());
        for (const auto& p:in.mesh.points) {
            const double a=(p[axis]-lo)/(hi-lo);
            auto j=std::min<std::size_t>(std::upper_bound(x.begin(),x.end(),a)-x.begin(),x.size()-1);
            samples.push_back({j-1,(a-x[j-1])/(x[j]-x[j-1])});
        }
    }
    void put(const std::string& name,const std::string& unit,const Line& data,double time=0) {
        in.poll();
        require(data.size()==x.size(),"Ion profile length mismatch");
        auto it=std::find_if(out.fields.begin(),out.fields.end(),[&](const auto& f){return f.name==name;});
        if (it==out.fields.end()) {
            it=out.fields.emplace(it);
            it->name=name; it->unit=unit;
        }
        it->times.push_back(time);
        auto& values=it->values.emplace_back();
        values.reserve(samples.size());
        for (auto [i,f]:samples) values.push_back(std::lerp(data[i],data[i+1],f));
        out.traces[name+"_profile"]=data;
    }
    Output finish() {
        for (const auto& [key,m]:out.metrics) require(std::isfinite(m),"Nonfinite ionic diagnostic");
        for (const auto& [key,row]:out.traces)
            for (double v:row) require(std::isfinite(v),"Nonfinite ionic profile");
        return std::move(out);
    }
};

Output nernst(const Input& in) {
    in.keys({"left","right","valence","diffusivity","voltage","length","temperature","intervals"});
    Section s(in,1e-5);
    const double a=positive(in.get("left",100)),b=positive(in.get("right",10));
    const double z=integer(in.get("valence",1),-8,8),d=positive(in.get("diffusivity",1e-9));
    require(z!=0,"Nernst valence cannot be zero");
    const double equilibrium=s.vt*std::log(a/b)/z,voltage=in.get("voltage",equilibrium);
    const double u=z*voltage/s.vt;
    require(std::abs(u)<=500,"Excessive reduced Nernst voltage");
    const double rate=d/s.length*(a*bernoulli(u).b-b*bernoulli(-u).b);
    Line phi,c;
    double balance=0;
    for (double x:s.x) {
        phi.push_back(voltage*x);
        c.push_back(std::lerp(a,b,u==0?x:std::expm1(-u*x)/std::expm1(-u)));
        if (c.size()>1) {
            double face=d*s.n/s.length*(c[c.size()-2]*bernoulli(u/s.n).b-c.back()*bernoulli(-u/s.n).b);
            balance=std::max(balance,error(face,rate,d*std::max(a,b)/s.length));
        }
    }
    s.put("potential","V",phi);
    s.put(z>0?"positive":"negative","mol/m^3",c);
    s.out.metrics={{"equilibrium",equilibrium},{"voltage",voltage},{"flux",rate},{"current",F*z*rate},
                   {"mobility",std::abs(z)*d/s.vt},{"balance",balance}};
    return s.finish();
}

Output diffusion(const Input& in) {
    in.keys({"left","right","d_plus","d_minus","permeability_plus","permeability_minus",
             "length","temperature","intervals"});
    const bool membrane=in.parameters.contains("permeability_plus");
    require(membrane==in.parameters.contains("permeability_minus"),"Set both ion permeabilities");
    Section s(in,1e-5,0,membrane);
    const double a=positive(in.get("left",100)),b=positive(in.get("right",10));
    const double dp=positive(in.get("d_plus",2e-9)),dm=positive(in.get("d_minus",1e-9));
    const double pp=positive(in.get("permeability_plus",1)),pm=positive(in.get("permeability_minus",1));
    // Open circuit in an electroneutral 1:1 salt means identical molar rates.
    // The two half-baths and the selective layer carry these rates in series.
    const double da=2/(1/dp+1/dm),resistance=s.length/da;
    const double layer=membrane?(1/pp+1/pm)/2:0;
    const double rate=(a-b)/(resistance+layer);
    const double edgeA=std::lerp(a,b,resistance/(2*(resistance+layer)));
    const double edgeB=std::lerp(b,a,resistance/(2*(resistance+layer)));
    const double slope=s.vt*(dp-dm)/(dp+dm);
    const double jump=membrane?s.vt*(pp-pm)/(pp+pm)*std::log(edgeA/edgeB):0;
    const double v1=slope*std::log(a/edgeA),v2=slope*std::log(edgeB/b);
    Line phi,c;
    for (std::size_t i=0;i<s.x.size();++i) {
        const double x=s.x[i];
        const bool left=x<0.5 || (x==0.5 && s.x[i+1]==0.5);
        c.push_back(left?std::lerp(a,edgeA,2*x):std::lerp(edgeB,b,2*x-1));
        phi.push_back(left?slope*std::log(a/c.back()):v1+jump+slope*std::log(edgeB/c.back()));
    }
    // Independently reconstruct each Nernst-Planck flux using its exact
    // logarithmic-mean concentration over a homogeneous layer.
    double balance=0,current=0;
    auto check=[&](double l,double r,double drop,double gp,double gm) {
        const double drift=(l==r?l:(l-r)/std::log(l/r))*drop/s.vt;
        const double jp=gp*(l-r-drift),jm=gm*(l-r+drift);
        balance=std::max({balance,error(jp,rate,da*std::max(a,b)/s.length),
                          error(jm,rate,da*std::max(a,b)/s.length)});
        current=F*(jp-jm);
    };
    check(a,edgeA,v1,2*dp/s.length,2*dm/s.length);
    if (membrane) check(edgeA,edgeB,jump,pp,pm);
    check(edgeB,b,v2,2*dp/s.length,2*dm/s.length);
    s.put("positive","mol/m^3",c); s.put("negative","mol/m^3",c); s.put("potential","V",phi);
    s.out.metrics={{"voltage",phi.back()},{"jump",jump},{"flux",rate},{"current",current},
                   {"ambipolar",da},{"balance",balance}};
    return s.finish();
}

Output electrode(const Input& in) {
    in.keys({"oxidized","reduced","overpotential","exchange","alpha","d_plus","d_minus",
             "length","temperature","intervals"});
    Section s(in,1e-5);
    const double ox=positive(in.get("oxidized",1)),red=positive(in.get("reduced",1));
    const double dp=positive(in.get("d_plus",2e-9)),dm=positive(in.get("d_minus",1e-9));
    const double alpha=in.get("alpha",0.5),u=in.get("overpotential",0.05)/s.vt;
    const double j0=positive(in.get("exchange",1));
    require(alpha>0 && alpha<1 && std::abs(u)<=500,"Invalid transfer coefficient or overpotential");
    // One-electron Butler-Volmer, with mass-transfer resistances of both
    // dissolved forms. Positive current oxidizes Red at x=0.
    const double an=j0*std::exp((1-alpha)*u),cat=j0*std::exp(-alpha*u);
    const double ia=F*dm*red/s.length,ic=F*dp*ox/s.length,den=1+an/ia+cat/ic;
    const double j=(an-cat)/den;
    const double oxWall=ox*(1+an*(1/ia+1/ic))/den;
    const double redWall=red*(1+cat*(1/ia+1/ic))/den;
    Line co,cr;
    for (double x:s.x) {co.push_back(std::lerp(oxWall,ox,x)); cr.push_back(std::lerp(redWall,red,x));}
    const double balance=std::max({error(j,an*redWall/red-cat*oxWall/ox,j0),
        error(j,F*dp*(oxWall-ox)/s.length,ic),error(j,F*dm*(red-redWall)/s.length,ia)});
    s.put("oxidized","mol/m^3",co); s.put("reduced","mol/m^3",cr);
    s.out.metrics={{"current",j},{"limiting_current",j>=0?ia:-ic},{"flux",j/F},{"balance",balance}};
    return s.finish();
}

Output pnp(const Input& in) {
    const bool transient=in.mode=="pnp",flow=in.mode=="electroosmosis";
    if (transient)
        in.keys({"length","temperature","permittivity","intervals","bulk","d_plus","d_minus",
                 "z_plus","z_minus","steps","duration","voltage"});
    else if (flow)
        in.keys({"length","temperature","permittivity","intervals","bulk","d_plus","d_minus",
                 "zeta","field","viscosity","pressure_gradient"});
    else
        in.keys({"length","temperature","permittivity","intervals","bulk","d_plus","d_minus","zeta","bias"});
    Section s(in,flow?2e-7:8e-8,flow?1:0);
    const int steps=transient?integer(in.get("steps",40),1,2000):1;
    const double dt=transient?positive(in.get("duration",2e-6)/steps):0;
    require(in.mesh.points.size()<=5000000u/(steps+1),"Reduce the ion display mesh or the time step count");
    const Electrolyte el{s.length,in.get("temperature",298.15),positive(in.get("permittivity",6.95e-10)),
        integer(in.get("z_plus",1),1,8),integer(in.get("z_minus",-1),-8,-1),
        positive(in.get("d_plus",2e-9)),positive(in.get("d_minus",1e-9))};
    const double bulk=positive(in.get("bulk",1)),anion=-bulk*el.zPlus/el.zMinus;
    const double debye=std::sqrt(el.permittivity*s.vt/(F*(bulk*el.zPlus*el.zPlus+anion*el.zMinus*el.zMinus)));
    const double left=transient?0:in.get("zeta",-0.025);
    const double right=transient?in.get("voltage",0.05):(flow?left:in.get("bias",0));
    require(std::max(std::abs(left),std::abs(right))<=40*s.vt,"Excessive reduced PNP voltage");
    IonProfile p;
    for (double x:s.x) {
        const double u=std::lerp(left,flow?right:0.,x)/s.vt;
        p.positive.push_back(bulk*std::exp(-u));
        p.negative.push_back(anion*std::exp(u));
        p.potential.push_back(std::lerp(left,right,x));
    }
    auto& m=s.out.metrics;
    m["debye"]=debye;
    const double h=s.length/s.n;
    Line rho(s.x.size());
    auto save=[&](double t,double wall) {
        for (std::size_t i=0;i<rho.size();++i)
            rho[i]=F*(el.zPlus*p.positive[i]+el.zMinus*p.negative[i]);
        s.put("potential","V",p.potential,t); s.put("positive","mol/m^3",p.positive,t);
        s.put("negative","mol/m^3",p.negative,t); s.put("charge","C/m^3",rho,t);
        s.out.traces["wall_history"].push_back(wall);
        s.out.traces["positive_history"].push_back(average(p.positive));
        s.out.traces["negative_history"].push_back(average(p.negative));
    };
    if (transient) save(0,-el.permittivity*right/s.length);
    for (int j=1;j<=steps;++j) {
        auto a=solveIons(el,p,dt,{},in.check);
        p=std::move(a.profile);
        m["iterations"]+=a.iterations;
        m["residual"]=std::max(m["residual"],a.residual);
        m["balance"]=std::max(m["balance"],a.balance);
        m["wall_charge"]=a.leftCharge; m["right_charge"]=a.rightCharge;
        if (transient) m["balance"]=std::max({m["balance"],error(average(p.positive),bulk,bulk),
                                               error(average(p.negative),anion,anion)});
        if (!transient) m["current"]=F*(el.zPlus*a.fluxPlus.front()+el.zMinus*a.fluxMinus.front());
        save(j*dt,a.leftCharge);
    }
    if (flow) {
        // Fully developed slit, no normal convection. Solve -mu*v''=rho*E-dp/dx
        // with no slip. The axial current includes migration and advection.
        const double mu=positive(in.get("viscosity",0.001)),field=in.get("field",1000);
        const double grad=in.get("pressure_gradient",0);
        Line v(rho.size()),current(rho.size());
        for (int i=1;i<s.n;++i)
            v[i]=(h*h*(rho[i]*field-grad)/mu+v[i-1])*i/(i+1);
        for (int i=s.n-1;i>0;--i) v[i]+=v[i+1]*i/(i+1);
        for (std::size_t i=0;i<v.size();++i)
            current[i]=rho[i]*v[i]+F*field*(el.dPlus*p.positive[i]+el.dMinus*p.negative[i])/s.vt;
        s.put("velocity","m/s",v);
        s.put("current_density","A/m^2",current);
        m["mean_velocity"]=average(v);
        m["peak_velocity"]=*std::max_element(v.begin(),v.end(),
                                    [](double a,double b){return std::abs(a)<std::abs(b);});
        m["current"]=average(current);
    }
    return s.finish();
}
} // namespace

Output ions(const Input& in) {
    in.poll();
    if (in.mode=="nernst") return nernst(in);
    if (in.mode=="diffusion") return diffusion(in);
    if (in.mode=="electrode") return electrode(in);
    if (in.mode=="pnp" || in.mode=="double_layer" || in.mode=="electroosmosis") return pnp(in);
    throw std::invalid_argument("Unknown ionic study mode "+in.mode);
}
} // namespace penta::mp::cell
