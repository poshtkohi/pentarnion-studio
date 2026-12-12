#pragma once

#include "ito_refinement.hpp"

namespace penta::ode::ito {

struct SystemRequest {
    // Driver zero is the drift. Drivers 1 to m return the diffusion columns.
    // A nonempty Jacobian buffer requests the row-major state derivative.
    using Field = std::function<void(std::size_t, double, std::span<const double>,
                                     std::span<double>, std::span<double>)>;
    std::span<const double> initial, constantDrift, constantDiffusion;
    std::span<const double> eventNormals, eventLevels;
    Field field;
    double duration = 0;
    std::size_t drivers = 0, fineSteps = 0, paths = 0, firstPath = 1;
    std::size_t maximumWork = 24'000'000;
    std::uint64_t seed = 0;
    // Multiple-driver Milstein assumes commuting diffusion fields.
    bool milstein = false;
    bool stratonovich = false;
    std::function<bool()> cancelled;
    std::function<void(std::size_t)> charge;
};

struct SystemResult {
    std::array<std::vector<double>,3> terminal;
    std::vector<double> brownian, mean, covariance, pairedRms, pairedBias, pairedStandardError;
    std::vector<double> eventSummary, eventBrackets, bridgeSummary;
    std::array<double,2> pairedNorm{};
    std::size_t work = 0;
    double pairedOrder = 0;
    bool orderAvailable = false;
};

namespace system_detail {
inline constexpr std::size_t maxDimension = 32, maxDrivers = 8, maxEvents = 8;
using State = std::array<double,maxDimension>;
using Noise = std::array<double,maxDrivers>;
constexpr std::size_t noEvent = std::numeric_limits<std::size_t>::max();
using refinement_detail::narrow;
using refinement_detail::Moments;

inline bool finite(std::span<const double> values) {
    return std::ranges::all_of(values, [](double value) { return std::isfinite(value); });
}

struct Simulation {
    const SystemRequest& request;
    SystemResult& result;
    const std::size_t n, m, eventCount;
    const long double fineStep;
    const bool constant;
    std::array<long double,maxEvents> projectionVariance{};
    std::vector<double> jacobians;
    std::array<State,maxDrivers> sigma{};

    void tick(std::size_t units) {
        if (request.cancelled && request.cancelled())
            throw Error(ErrorKind::Cancelled,"Stochastic system refinement cancelled.");
        if (units > request.maximumWork-result.work)
            throw Error(ErrorKind::Resource,"Stochastic system refinement exceeded its native work allowance.");
        result.work += units;
        if (request.charge) request.charge(units);
    }

    long double distance(std::size_t event, const State& state) const {
        long double projection = 0;
        for (std::size_t k=0; k<n; ++k)
            projection += static_cast<long double>(request.eventNormals[event*n+k])*state[k];
        const auto value=static_cast<long double>(request.eventLevels[event])-projection;
        if (!std::isfinite(value)) throw Error(ErrorKind::Arithmetic,"An event projection overflowed.");
        return value;
    }

    std::size_t stepWork() const {
        const auto derivatives=!constant && (request.milstein || request.stratonovich);
        return n*(2+m+eventCount)+m+(derivatives?n*n*m*(request.milstein?m+1:1):0);
    }

    void advance(State& state, const Noise& increment, double time, long double step) {
        const bool derivatives = !constant && (request.milstein || request.stratonovich);
        tick(stepWork());
        State drift{}, next{};
        const std::span<const double> point(state.data(),n);
        if (constant) std::copy(request.constantDrift.begin(),request.constantDrift.end(),drift.begin());
        else request.field(0,time,point,{drift.data(),n},{});
        for (std::size_t j=0; j<m; ++j) {
            if (constant) {
                for (std::size_t k=0; k<n; ++k) sigma[j][k]=request.constantDiffusion[k*m+j];
            } else {
                auto gradient = derivatives ? std::span<double>(jacobians).subspan(j*n*n,n*n) : std::span<double>{};
                request.field(j+1,time,point,{sigma[j].data(),n},gradient);
                if (!finite(gradient)) throw Error(ErrorKind::Arithmetic,"A diffusion Jacobian is nonfinite.");
            }
            if (!finite({sigma[j].data(),n})) throw Error(ErrorKind::Arithmetic,"A diffusion field is nonfinite.");
        }
        const auto directional = [&](std::size_t driver, std::size_t along, std::size_t component) {
            long double derivative=0;
            for (std::size_t k=0; k<n; ++k)
                derivative+=static_cast<long double>(jacobians[(driver*n+component)*n+k])*sigma[along][k];
            return derivative;
        };
        for (std::size_t k=0; k<n; ++k) {
            long double value=state[k]+step*drift[k];
            for (std::size_t j=0; j<m; ++j)
                value+=static_cast<long double>(sigma[j][k])*increment[j];
            if (derivatives) {
                for (std::size_t j=0; j<m; ++j) {
                    const auto w=static_cast<long double>(increment[j]);
                    const auto diagonal=directional(j,j,k);
                    if (request.stratonovich) value+=diagonal*step/2;
                    if (!request.milstein) continue;
                    value+=diagonal*(w*w-step)/2;
                    for (std::size_t l=j+1; l<m; ++l) {
                        const auto a=directional(j,l,k), b=directional(l,j,k);
                        if (!std::isfinite(a) || !std::isfinite(b) ||
                            std::abs(a-b)>1e-10L*(1+std::max(std::abs(a),std::abs(b))))
                            throw Error(ErrorKind::Arguments,"Sampled diffusion fields violate the commuting Milstein assumption. Use Euler.");
                        value+=(a+b)*w*increment[l]/2;
                    }
                }
            }
            next[k]=narrow(value);
        }
        state=next;
    }

    struct EventsAtLevel {
        std::array<std::size_t,maxEvents> hit{};
        std::array<long double,maxEvents> logSurvival{};
        std::array<long double,maxEvents> before{};
        explicit EventsAtLevel(const Simulation& simulation, const State& initial) {
            hit.fill(noEvent);
            for (std::size_t i=0; i<simulation.eventCount; ++i) {
                before[i]=simulation.distance(i,initial);
                if (before[i]<=0) hit[i]=0;
            }
        }
    };

    void step(State& state, EventsAtLevel& events, const Noise& increment,
              std::size_t start, std::size_t stride, bool bridge) {
        advance(state,increment,narrow(start*fineStep),stride*fineStep);
        for (std::size_t i=0; i<eventCount; ++i) {
            const auto after=distance(i,state);
            if (events.hit[i]==noEvent && after<=0) events.hit[i]=start+stride;
            if (bridge && events.hit[i]==noEvent && projectionVariance[i]>0) {
                const auto exponent=-2*events.before[i]*after/(projectionVariance[i]*stride*fineStep);
                events.logSurvival[i]+=std::log1p(-std::exp(exponent));
            }
            events.before[i]=after;
        }
    }

    void run(std::vector<std::array<std::size_t,5>>& hits, std::vector<Moments>& bridgeMoments) {
        const long double deviation=std::sqrt(fineStep);
        for (std::size_t path=0; path<request.paths; ++path) {
            std::mt19937_64 random(inference::noise::mix(request.seed^inference::noise::mix(request.firstPath+path-1)));
            State initial{};
            std::copy(request.initial.begin(),request.initial.end(),initial.begin());
            std::array<State,3> state{initial,initial,initial};
            std::array<EventsAtLevel,3> events{
                EventsAtLevel(*this,initial),EventsAtLevel(*this,initial),EventsAtLevel(*this,initial)};
            std::array<long double,maxDrivers> total{};
            for (std::size_t offset=0; offset<request.fineSteps; offset+=4) {
                std::array<Noise,4> increments{};
                Noise first{}, second{}, pair{};
                for (std::size_t j=0; j<m; ++j) {
                    for (auto& sample:increments) sample[j]=narrow(deviation*inference::noise::normal(random));
                    first[j]=increments[0][j]+increments[1][j];
                    second[j]=increments[2][j]+increments[3][j];
                    pair[j]=first[j]+second[j];
                    total[j]+=pair[j];
                }
                for (std::size_t i=0; i<4; ++i) step(state[2],events[2],increments[i],offset+i,1,constant);
                step(state[1],events[1],first,offset,2,false);
                step(state[1],events[1],second,offset+2,2,false);
                step(state[0],events[0],pair,offset,4,false);
            }
            for (std::size_t level=0; level<3; ++level)
                std::copy_n(state[level].begin(),n,result.terminal[level].begin()+path*n);
            for (std::size_t j=0; j<m; ++j) result.brownian[path*m+j]=narrow(total[j]);
            for (std::size_t i=0; i<eventCount; ++i) {
                const bool coarse=events[0].hit[i]!=noEvent,middle=events[1].hit[i]!=noEvent,
                           fine=events[2].hit[i]!=noEvent;
                hits[i][0]+=coarse;
                hits[i][1]+=middle;
                hits[i][2]+=fine;
                hits[i][3]+=coarse!=middle;
                hits[i][4]+=middle!=fine;
                const auto index=events[2].hit[i];
                const auto column=(path*eventCount+i)*2;
                result.eventBrackets[column]=fine?narrow((index?index-1:0)*fineStep):-1;
                result.eventBrackets[column+1]=fine?narrow(index*fineStep):-1;
                if (constant) bridgeMoments[i].add(fine?1:-std::expm1(events[2].logSurvival[i]));
            }
        }
    }
};
} // namespace system_detail

inline SystemResult refineSystem(const SystemRequest& request) {
    using namespace system_detail;
    const auto n=request.initial.size(), m=request.drivers, events=request.eventLevels.size();
    const bool constant=!request.field;
    if (!n || n>maxDimension || !m || m>maxDrivers || request.fineSteps<4 ||
        request.fineSteps>250000 || request.fineSteps%4 || !request.paths || request.paths>100000 ||
        !request.firstPath || request.firstPath>1'000'000'000 || !std::isfinite(request.duration) ||
        request.duration<=0 || request.duration/request.fineSteps<=0 || !finite(request.initial) ||
        events>maxEvents || request.eventNormals.size()!=events*n ||
        !finite(request.eventNormals) || !finite(request.eventLevels) ||
        (constant && (request.constantDrift.size()!=n || request.constantDiffusion.size()!=n*m ||
                      !finite(request.constantDrift) || !finite(request.constantDiffusion))))
        throw Error(ErrorKind::Arguments,"Invalid Itô system dimensions, options, or nonfinite data.");
    for (std::size_t i=0; i<events; ++i)
        if (std::ranges::all_of(request.eventNormals.subspan(i*n,n),[](double value){return value==0;}))
            throw Error(ErrorKind::Arguments,"Every stochastic event needs a nonzero normal.");
    const auto steps=request.fineSteps+request.fineSteps/2+request.fineSteps/4;
    SystemResult result;
    Simulation solve{request,result,n,m,events,static_cast<long double>(request.duration)/request.fineSteps,
                     constant,{},{},{}};
    const auto cost=solve.stepWork();
    if (steps>request.maximumWork/cost || request.paths>request.maximumWork/(cost*steps))
        throw Error(ErrorKind::Resource,"The requested stochastic systems exceed the native work allowance.");

    for (auto& level:result.terminal) level.resize(request.paths*n);
    result.brownian.resize(request.paths*m);
    result.eventBrackets.resize(request.paths*events*2);
    if ((request.milstein||request.stratonovich)&&!constant) solve.jacobians.resize(m*n*n);
    if (constant) {
        for (std::size_t i=0; i<events; ++i) {
            long double variance=0;
            for (std::size_t j=0; j<m; ++j) {
                long double projection=0;
                for (std::size_t k=0; k<n; ++k)
                    projection+=static_cast<long double>(request.eventNormals[i*n+k])*request.constantDiffusion[k*m+j];
                variance+=projection*projection;
            }
            if (!std::isfinite(variance)) throw Error(ErrorKind::Arithmetic,"An event projection variance overflowed.");
            solve.projectionVariance[i]=variance;
        }
    }
    std::vector<std::array<std::size_t,5>> hits(events);
    std::vector<Moments> bridgeMoments(events);
    solve.run(hits,bridgeMoments);
    solve.tick(request.paths*(3*n+2*n+n*n+events));
    const long double paths=request.paths;
    result.mean.resize(3*n);
    result.covariance.resize(n*n);
    result.pairedRms.resize(2*n);
    result.pairedBias.resize(2*n);
    result.pairedStandardError.resize(2*n);
    std::vector<Moments> moments(3*n), paired(2*n);
    for (std::size_t p=0; p<request.paths; ++p)
        for (std::size_t i=0; i<n; ++i) {
            for (std::size_t level=0; level<3; ++level)
                moments[level*n+i].add(result.terminal[level][p*n+i]);
            for (std::size_t level=0; level<2; ++level)
                paired[level*n+i].add(static_cast<long double>(result.terminal[level+1][p*n+i])-
                                      result.terminal[level][p*n+i],true);
        }
    for (std::size_t k=0; k<3*n; ++k) result.mean[k]=narrow(moments[k].mean);
    for (std::size_t k=0; k<2*n; ++k) {
        result.pairedRms[k]=paired[k].rms();
        result.pairedBias[k]=narrow(paired[k].mean);
        result.pairedStandardError[k]=paired[k].se();
        result.pairedNorm[k/n]=std::hypot(result.pairedNorm[k/n],result.pairedRms[k]);
    }
    if (request.paths>1) {
        const auto& fine=result.terminal[2];
        for (std::size_t i=0; i<n; ++i) for (std::size_t j=0; j<=i; ++j) {
            long double sum=0;
            for (std::size_t p=0; p<request.paths; ++p)
                sum+=(fine[p*n+i]-moments[2*n+i].mean)*(fine[p*n+j]-moments[2*n+j].mean);
            result.covariance[i*n+j]=result.covariance[j*n+i]=narrow(sum/(paths-1));
        }
    }
    double scale=1;
    for (std::size_t i=0; i<n; ++i) {
        scale=std::max(scale,std::abs(result.mean[2*n+i]));
        scale=std::max(scale,std::sqrt(result.covariance[i*n+i]));
    }
    const double floor=64*std::numeric_limits<double>::epsilon()*scale;
    result.orderAvailable=!constant && request.paths>1 &&
                          std::min(result.pairedNorm[0],result.pairedNorm[1])>floor;
    if (result.orderAvailable)
        result.pairedOrder=(std::log(result.pairedNorm[0])-std::log(result.pairedNorm[1]))/std::log(2.);
    for (std::size_t i=0; i<events; ++i) {
        const long double probability=hits[i][2]/paths, z=1.959963984540054L;
        const auto denominator=1+z*z/paths;
        const auto center=(probability+z*z/(2*paths))/denominator;
        const auto half=z*std::sqrt((probability*(1-probability)+z*z/(4*paths))/paths)/denominator;
        for (std::size_t level=0; level<3; ++level) result.eventSummary.push_back(narrow(hits[i][level]/paths));
        result.eventSummary.push_back(narrow(std::max(0.L,center-half)));
        result.eventSummary.push_back(narrow(std::min(1.L,center+half)));
        result.eventSummary.push_back(narrow(hits[i][3]/paths));
        result.eventSummary.push_back(narrow(hits[i][4]/paths));
        if (constant) {
            result.bridgeSummary.push_back(narrow(bridgeMoments[i].mean));
            result.bridgeSummary.push_back(bridgeMoments[i].se());
        }
    }
    return result;
}
} // namespace penta::ode::ito
