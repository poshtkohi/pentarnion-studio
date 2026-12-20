#include "penta/membrane.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace penta::mp::cell {
namespace {
void require(bool ok,const char* message) {
    if (!ok) throw std::invalid_argument(message);
}
bool finite(std::span<const double> values) {
    return std::all_of(values.begin(),values.end(),[](double v){return std::isfinite(v);});
}
bool probability(double v) {return v>=0 && v<=1;}
double total(std::span<const double> v) {return std::accumulate(v.begin(),v.end(),0.0);}

void validate(const MembraneParameters& p,const MembraneState& s,double t,double strain) {
    const double base[]{p.cm,p.v0,p.g_leak,p.e_leak,p.density,s.voltage,t,strain};
    require(finite(base) && p.cm>0 && p.g_leak>=0 && p.density>=0,
            "Membrane needs finite inputs, positive capacitance and nonnegative leak and density.");
    switch (p.kind) {
    case MembraneKind::passive: break;
    case MembraneKind::hodgkin_huxley: {
        const double hh[]{p.g_na,p.e_na,p.g_k,p.e_k};
        require(finite(hh) && p.g_na>=0 && p.g_k>=0 &&
                probability(s.m) && probability(s.h) && probability(s.n),
                "Invalid Hodgkin-Huxley conductance, reversal potential or gate.");
        break;
    }
    case MembraneKind::markov: {
        const auto n=s.probabilities.size();
        require(n>=2 && n<=256 && p.transitions.size()<=4096 &&
                (p.open_weights.size()==n || (p.open_weights.empty() && n==2)) &&
                std::all_of(p.open_weights.begin(),p.open_weights.end(),probability) &&
                std::all_of(s.probabilities.begin(),s.probabilities.end(),probability) &&
                std::abs(total(s.probabilities)-1)<1e-12,
                "Markov channels require 2..256 states with unit probability and one open weight per state.");
        require(std::isfinite(p.g_max) && p.g_max>=0 && std::isfinite(p.e_rev),
                "Invalid Markov conductance or reversal potential.");
        for (const auto& e:p.transitions)
            require(e.from<n && e.to<n && e.from!=e.to && e.rate>=0 &&
                    std::isfinite(e.rate) && std::isfinite(e.slope),
                    "Invalid Markov transition index or rate.");
        break;
    }
    case MembraneKind::custom:
        require(p.custom.advance && p.custom.evaluate && s.channel.size()==p.custom.initial.size() &&
                finite(s.channel),"Invalid user membrane kinetics callbacks or state.");
        break;
    default: throw std::invalid_argument("Unknown membrane kinetics.");
    }
}

// Hodgkin-Huxley (1952) rates at 6.3 degrees C in the -65 mV resting
// convention. Evaluate the removable singularities at -40 and -55 exactly.
void gates(MembraneState& s,double dt,bool initialise=false) {
    const auto phi=[](double x){return x==0?1.0:-x/std::expm1(-x);};
    const auto next=[&](double& g,double a,double b){
        const double r=a+b;
        require(std::isfinite(r) && r>0,"Hodgkin-Huxley rates out of range. Reduce the time step or stimulus.");
        g=initialise?a/r:std::lerp(g,a/r,-std::expm1(-dt*r));
    };
    const double v=s.voltage;
    next(s.m,phi((v+40)/10),4*std::exp(-(v+65)/18));
    next(s.h,0.07*std::exp(-(v+65)/20),1/(1+std::exp(-(v+35)/10)));
    next(s.n,0.1*phi((v+55)/10),0.125*std::exp(-(v+65)/80));
}

// For any directed transition graph use uniformisation: a nonnegative
// Poisson mixture of powers of the stochastic matrix I+Q/lambda. Split
// large Poisson means to avoid underflow. The two-state case is analytic.
void markov(const MembraneParameters& p,MembraneState& s,double dt) {
    auto& y=s.probabilities;
    const auto n=y.size();
    const auto rate=[&](const Transition& e) {
        if (e.rate==0 || e.slope==0) return e.rate;
        return e.rate*std::exp(e.slope*(s.voltage-p.v0));
    };
    if (n==2) {
        double a=0,b=0;
        if (p.transitions.empty()) {a=0.4;b=0.1;}
        else for (const auto& e:p.transitions) (e.from==0?a:b)+=rate(e);
        require(std::isfinite(a+b),"Markov rates out of range.");
        if (a+b>0) y[1]=std::lerp(y[1],a/(a+b),-std::expm1(-dt*(a+b)));
        y[0]=1-y[1];
        return;
    }
    std::vector<double> exits(n),rates;
    rates.reserve(p.transitions.size());
    for (const auto& e:p.transitions) {
        const double r=rate(e);
        require(std::isfinite(r),"Markov rates out of range.");
        exits[e.from]+=r;
        rates.push_back(r);
    }
    const double lambda=*std::max_element(exits.begin(),exits.end());
    if (lambda==0) return;
    const double mean=dt*lambda;
    require(mean<=1024,"Markov step too stiff. Reduce dt.");
    const int pieces=std::max(1,static_cast<int>(std::ceil(mean/8)));
    const double mu=mean/pieces;
    for (auto& r:exits) r=1-r/lambda;
    for (auto& r:rates) r/=lambda;
    std::vector<double> power(n),next(n);
    for (int part=0;part<pieces;++part) {
        power=y;
        double w=std::exp(-mu);
        for (auto& v:y) v*=w;
        for (int k=1;k<=64;++k) {
            for (std::size_t j=0;j<n;++j) next[j]=power[j]*exits[j];
            for (std::size_t j=0;j<rates.size();++j) {
                const auto& e=p.transitions[j];
                next[e.to]+=power[e.from]*rates[j];
            }
            power.swap(next);
            w*=mu/k;
            for (std::size_t j=0;j<n;++j) y[j]+=power[j]*w;
            if (k>mu && w<1e-17) break;
        }
        const double sum=total(y);
        require(std::abs(sum-1)<1e-11,"Markov step lost probability.");
        for (auto& v:y) v/=sum;
    }
}

void advance(const MembraneParameters& p,MembraneState& s,double t,double dt,double strain) {
    switch (p.kind) {
    case MembraneKind::passive: break;
    case MembraneKind::hodgkin_huxley: gates(s,dt); break;
    case MembraneKind::markov: markov(p,s,dt); break;
    case MembraneKind::custom:
        p.custom.advance({t,s.voltage,strain},dt,s.channel);
        require(finite(s.channel),"User membrane kinetics returned a nonfinite state.");
        break;
    }
}

struct Law {
    double conductance;
    MembraneCurrents c;
};
Law evaluate(const MembraneParameters& p,const MembraneState& s,double t,double strain) {
    Law law{p.g_leak,{}};
    auto& c=law.c;
    const double v=s.voltage;
    c.leak=p.g_leak*(v-p.e_leak);
    if (p.kind==MembraneKind::hodgkin_huxley) {
        c.open_probability=s.m*s.m*s.m*s.h;
        const double gNa=p.density*p.g_na*c.open_probability;
        const double gK=p.density*p.g_k*s.n*s.n*s.n*s.n;
        c.sodium=gNa*(v-p.e_na);
        c.potassium=gK*(v-p.e_k);
        law.conductance+=gNa+gK;
    } else if (p.kind==MembraneKind::markov || p.kind==MembraneKind::custom) {
        ChannelResponse r;
        if (p.kind==MembraneKind::custom) {
            r=p.custom.evaluate({t,v,strain},s.channel);
            require(probability(r.open_probability) && r.conductance>=0,
                    "User membrane kinetics returned an invalid conductance or open probability.");
        } else {
            const auto& y=s.probabilities;
            r.open_probability=p.open_weights.empty()?y[1]:
                std::inner_product(y.begin(),y.end(),p.open_weights.begin(),0.0);
            r.conductance=p.g_max*r.open_probability;
            r.reversal=p.e_rev;
        }
        c.open_probability=r.open_probability;
        c.channel=p.density*(r.conductance*(v-r.reversal)+r.extra);
        law.conductance+=p.density*r.conductance;
    }
    c.ionic=c.leak+c.sodium+c.potassium+c.channel;
    require(std::isfinite(c.ionic) && std::isfinite(law.conductance),
            "Membrane current or conductance out of range.");
    return law;
}
} // namespace

MembraneState initialMembrane(const MembraneParameters& p) {
    MembraneState s;
    s.voltage=p.v0;
    if (p.kind==MembraneKind::hodgkin_huxley) gates(s,0,true);
    if (p.kind==MembraneKind::markov) {
        s.probabilities=p.initial;
        if (s.probabilities.empty()) s.probabilities={1,0};
    }
    if (p.kind==MembraneKind::custom) s.channel=p.custom.initial;
    validate(p,s,0,0);
    return s;
}

MembraneCurrents membraneCurrents(const MembraneParameters& p,const MembraneState& s,
                                  double time,double strain) {
    validate(p,s,time,strain);
    return evaluate(p,s,time,strain).c;
}

MembraneCurrents stepMembrane(const MembraneParameters& p,MembraneState& s,double time,
                              double dt,double current,std::optional<double> command,double strain) {
    validate(p,s,time,strain);
    require(dt>0 && std::isfinite(time+dt) && time+dt>time && std::isfinite(current) &&
            (!command || std::isfinite(*command)),"Invalid membrane time step or command.");
    // Strang splitting: half gate step, exact RC flow with frozen gates,
    // then another half gate step at the new voltage.
    MembraneState next=s;
    if (command) next.voltage=*command;
    advance(p,next,time,dt/2,strain);
    const auto law=evaluate(p,next,time+dt/2,strain);
    double mean=law.c.ionic;
    if (!command) {
        const double q=law.conductance*dt/p.cm;
        const double factor=q==0?1:-std::expm1(-q)/q;
        const double drive=current-mean;
        next.voltage+=drive*(dt/p.cm)*factor;
        mean+=drive*(1-factor);
        require(std::isfinite(q) && std::isfinite(next.voltage),"Membrane voltage out of range.");
    }
    advance(p,next,time+dt/2,dt/2,strain);
    auto c=evaluate(p,next,time+dt,strain).c;
    c.capacitive=p.cm*(next.voltage-s.voltage)/dt;
    c.mean_ionic=mean;
    c.clamp=command?mean+c.capacitive:current;
    require(std::isfinite(c.capacitive) && std::isfinite(c.clamp) && std::isfinite(mean),
            "Membrane charge out of range.");
    s=std::move(next);
    return c;
}

namespace {
struct Protocol {
    MembraneParameters patch;
    double duration, dt, onset, offset, drive, cmGradient, densityGradient;
    bool clamp;
    double stimulus(double t) const {
        return t>=onset && t<offset ? drive : (clamp?patch.v0:0);
    }
};

Protocol protocol(const Input& in) {
    const bool clamp=in.mode=="voltage_clamp";
    const bool hh=clamp || in.mode=="hodgkin_huxley";
    const bool chain=in.mode=="markov";
    if (clamp)
        in.keys({"duration","dt","onset","offset","v0","command","cm","cm_gradient",
                 "g_leak","e_leak","density","density_gradient","g_na","e_na","g_k","e_k"});
    else if (hh)
        in.keys({"duration","dt","onset","offset","v0","current","cm","cm_gradient",
                 "g_leak","e_leak","density","density_gradient","g_na","e_na","g_k","e_k"});
    else if (chain)
        in.keys({"duration","dt","onset","offset","v0","current","cm","cm_gradient",
                 "g_leak","e_leak","density","density_gradient","g_max","e_rev","alpha",
                 "beta","alpha_slope","beta_slope","open0","inactivate","recover"});
    else if (in.mode=="passive")
        in.keys({"duration","dt","onset","offset","v0","current","cm","cm_gradient","g_leak","e_leak"});
    else throw std::invalid_argument("Unknown membrane mode.");

    Protocol q{};
    q.clamp=clamp;
    q.duration=in.get("duration",10);
    q.dt=in.get("dt",0.01);
    q.onset=in.get("onset",hh?1:0);
    q.offset=in.get("offset",clamp?6:(hh?2:q.duration));
    q.drive=clamp?in.get("command",-20):in.get("current",hh?20:(chain?0:1));
    require(q.duration>0 && q.dt>0 && q.onset>=0 && q.offset>q.onset &&
            q.duration/q.dt<=100000,"Expected positive membrane duration and dt, 0 <= onset < offset and at most 100000 steps.");
    auto& p=q.patch;
    p.cm=in.get("cm",1);
    p.v0=in.get("v0",-65);
    p.e_leak=in.get("e_leak",hh?-54.387:-65);
    p.g_leak=in.get("g_leak",hh?0.3:0.1);
    p.density=in.get("density",1);
    q.cmGradient=in.get("cm_gradient",0);
    q.densityGradient=in.get("density_gradient",0);
    if (hh) {
        p.kind=MembraneKind::hodgkin_huxley;
        p.g_na=in.get("g_na",120);
        p.e_na=in.get("e_na",50);
        p.g_k=in.get("g_k",36);
        p.e_k=in.get("e_k",-77);
    } else if (chain) {
        p.kind=MembraneKind::markov;
        p.g_max=in.get("g_max",1);
        p.e_rev=in.get("e_rev",0);
        const double open=in.get("open0",0);
        p.initial={1-open,open};
        p.open_weights={0,1};
        p.transitions={{0,1,in.get("alpha",0.4),in.get("alpha_slope",0)},
                       {1,0,in.get("beta",0.1),in.get("beta_slope",0)}};
        const double a=in.get("inactivate",0),b=in.get("recover",0);
        if (a!=0 || b!=0) {
            p.initial.push_back(0);
            p.open_weights.push_back(0);
            p.transitions.push_back({1,2,a});
            p.transitions.push_back({2,1,b});
        }
    }
    return q;
}

// Split precisely at both pulse edges, including when they fall between
// requested time steps. Report every step at the probe; thin scene frames.
struct Schedule {
    std::vector<double> time{0};
    std::vector<std::size_t> frames;
    Schedule(const Protocol& q,std::size_t count,std::size_t fields) {
        for (double end:{std::min(q.onset,q.duration),std::min(q.offset,q.duration),q.duration}) {
            const double start=time.back();
            if (end<=start) continue;
            const double ratio=(end-start)/q.dt;
            const int n=std::max(1,static_cast<int>(std::ceil(std::nextafter(ratio,0.0))));
            for (int j=1;j<=n;++j) {
                const double t=std::lerp(start,end,double(j)/n);
                require(t>time.back(),"Membrane time grid exceeds floating point resolution.");
                time.push_back(t);
            }
        }
        const auto steps=time.size()-1;
        require(count<=20000000/steps && count<=2000000/(4*fields),
                "Membrane study too large. Coarsen the mesh or shorten the study.");
        const auto limit=std::min<std::size_t>(101,2000000/(count*fields)-2);
        const auto stride=(steps+limit-2)/(limit-1);
        for (std::size_t k=0;k<=steps;++k)
            if (k%stride==0 || k==steps || time[k]==q.onset || time[k]==q.offset)
                frames.push_back(k);
    }
};
} // namespace

Output membrane(const Input& in) {
    in.poll();
    const auto q=protocol(in);
    const bool hh=q.patch.kind==MembraneKind::hodgkin_huxley;
    const bool chain=q.patch.kind==MembraneKind::markov;
    const auto& points=in.mesh.points;
    require(!points.empty(),"A membrane study requires mesh nodes.");
    std::size_t probe=0;
    double xmax=points.front()[0];
    for (std::size_t j=0;j<points.size();++j) {
        if (j%1024==0) in.poll();
        require(finite(points[j]),"Membrane coordinates must be finite.");
        if (points[j][0]<points[probe][0]) probe=j;
        xmax=std::max(xmax,points[j][0]);
    }
    const double xmin=points[probe][0],width=xmax-xmin;
    require(std::isfinite(width) && (width>0 || (q.cmGradient==0 && q.densityGradient==0)),
            "A membrane gradient needs a finite nonzero x extent.");

    Output out;
    const Schedule clock(q,points.size(),hh?6:chain?4:3);
    auto addField=[&](const char* name,const char* unit) {
        scene::Field f;
        f.name=name;
        f.unit=unit;
        for (auto k:clock.frames) {
            const double t=clock.time[k]*0.001;
            require(f.times.empty() || t>f.times.back(),"Membrane frame time below resolution.");
            f.times.push_back(t);
            f.values.emplace_back(points.size());
        }
        out.fields.push_back(std::move(f));
    };
    addField("voltage","mV");
    addField("ionic_current","uA/cm^2");
    addField("clamp_current","uA/cm^2");
    if (hh) {addField("m","1");addField("h","1");addField("n","1");}
    if (chain) addField("open_probability","1");

    auto& log=out.traces;
    auto& metrics=out.metrics;
    log["time_ms"]=clock.time;
    double maxBalance=0,maxProbability=0,peak=q.patch.v0,minimum=q.patch.v0;
    double peakCurrent=0,peakClamp=0;
    std::size_t spikes=0;
    for (std::size_t node=0;node<points.size();++node) {
        if (node%64==0) in.poll();
        auto p=q.patch;
        const double x=width>0?(points[node][0]-xmin)/width:0;
        p.cm+=q.cmGradient*x;
        p.density+=q.densityGradient*x;
        auto s=initialMembrane(p);
        std::size_t frame=0;
        for (std::size_t k=0;k<clock.time.size();++k) {
            if (k%256==0) in.poll();
            const double t=clock.time[k],prev=k?clock.time[k-1]:0;
            const double dt=k?t-prev:clock.time[1];
            const double old=s.voltage;
            MembraneCurrents c;
            if (k) {
                c=stepMembrane(p,s,prev,dt,q.clamp?0:q.stimulus(prev),
                               q.clamp?std::optional<double>(s.voltage):std::nullopt);
                maxBalance=std::max(maxBalance,std::abs(c.clamp-c.capacitive-c.mean_ionic));
            } else c=membraneCurrents(p,s,0);
            // Samples show the right-hand command at each edge. For an ideal
            // voltage step report its impulse as charge / preceding interval
            // (the first interval for t=0), without advancing the gates twice.
            const double input=q.stimulus(t);
            if (q.clamp && s.voltage!=input) {
                s.voltage=input;
                c=membraneCurrents(p,s,t);
            }
            const double capacitive=q.clamp?p.cm*(s.voltage-old)/dt:input-c.ionic;
            const double clamp=q.clamp?c.ionic+capacitive:input;
            require(std::isfinite(capacitive) && std::isfinite(clamp),"Membrane clamp current out of range.");
            if (chain) maxProbability=std::max(maxProbability,std::abs(total(s.probabilities)-1));
            if (frame<clock.frames.size() && clock.frames[frame]==k) {
                const double data[]{s.voltage,c.ionic,clamp,chain?c.open_probability:s.m,s.h,s.n};
                for (std::size_t f=0;f<out.fields.size();++f)
                    out.fields[f].values[frame][node]=data[f];
                ++frame;
            }
            if (node!=probe) continue;
            peak=std::max(peak,s.voltage);
            minimum=std::min(minimum,s.voltage);
            peakCurrent=std::max(peakCurrent,std::abs(c.ionic));
            peakClamp=std::max(peakClamp,std::abs(clamp));
            if (k && !q.clamp && old<0 && s.voltage>=0) ++spikes;
            log["voltage"].push_back(s.voltage);
            log["ionic_current"].push_back(c.ionic);
            log["clamp_current"].push_back(clamp);
            log["capacitive_current"].push_back(capacitive);
            log["leak_current"].push_back(c.leak);
            if (hh) {
                log["m"].push_back(s.m);
                log["h"].push_back(s.h);
                log["n"].push_back(s.n);
                log["sodium_current"].push_back(c.sodium);
                log["potassium_current"].push_back(c.potassium);
            }
            if (chain) {
                log["channel_current"].push_back(c.channel);
                log["closed_probability"].push_back(s.probabilities[0]);
                log["open_probability"].push_back(s.probabilities[1]);
                log["inactive_probability"].push_back(s.probabilities.size()==3?s.probabilities[2]:0);
            }
            if (k+1==clock.time.size()) {
                metrics["final_voltage"]=s.voltage;
                if (chain) metrics["final_open"]=c.open_probability;
            }
        }
    }
    metrics["probe_node"]=double(probe+1);
    metrics["peak_voltage"]=peak;
    metrics["minimum_voltage"]=minimum;
    metrics["peak_current"]=peakCurrent;
    metrics["peak_clamp"]=peakClamp;
    metrics["spikes"]=double(spikes);
    metrics["balance_error"]=maxBalance;
    metrics["probability_error"]=maxProbability;
    return out;
}
} // namespace penta::mp::cell
