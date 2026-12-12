// Extended delay equations use an elapsed-time grid. The existing
// constant-retarded solvers retain their exact half-index grid.
#include "linear_delay.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <limits>
#include <numeric>
#include <set>
#include <utility>

namespace penta::ode::delay {
namespace {

using Time=long double;
constexpr std::size_t stepCapacity=250'000;
constexpr std::size_t historyCapacity=131'073;
constexpr std::size_t dimensionCapacity=32;

bool allFinite(std::span<const double> values) {
    return std::all_of(values.begin(),values.end(),[](double value){return std::isfinite(value);});
}

double finite(Time value) {
    if(!std::isfinite(value)||std::abs(value)>std::numeric_limits<double>::max())
        throw Error(ErrorKind::Arithmetic,"The extended delay solve exceeded its finite numerical range.");
    return static_cast<double>(value);
}

class Work {
public:
    explicit Work(const GridRequest& request):request_(request) {}
    void account(std::size_t count) {
        if(request_.cancelled&&request_.cancelled())
            throw Error(ErrorKind::Cancelled,"Extended delay solve cancelled.");
        if(count>request_.maximumWork-used_)
            throw Error(ErrorKind::Resource,"The extended delay solve exceeded its native work budget.");
        if(request_.charge)request_.charge(count);
        used_+=count;
    }
    std::uint64_t used() const {return used_;}
private:
    const GridRequest& request_;
    std::uint64_t used_=0;
};

Time timeAllowance(Time span) {
    return 32*std::numeric_limits<Time>::epsilon()*span;
}

struct Grid {
    std::vector<Time> nodes, breakpoints;
    Time historySpan=0, allowance=0;
};

class DelaySchedule {
public:
    explicit DelaySchedule(std::span<const double> table) {
        if(table.size()<4||table.size()%2||table.size()/2>1024||!allFinite(table)||table[0]!=0)
            throw Error(ErrorKind::Input,"Delay schedule requires 2..1024 [elapsed time, lag] rows, starting at elapsed time zero.");
        for(std::size_t i=0;i<table.size();i+=2) {
            const Time time=table[i], lag=table[i+1];
            const Time past=time-lag;
            if(lag<=0||(!times.empty()&&(time<=times.back()||past<=retarded.back())))
                throw Error(ErrorKind::Input,"Delay schedule times and delayed arguments must strictly increase, and lags must be positive.");
            times.push_back(time);
            retarded.push_back(past);
            minimum=std::min(minimum,lag);
            maximum=std::max(maximum,lag);
        }
    }

    Time evaluate(Time time) const {return interpolate(time,times,retarded);}
    Time inverse(Time reference) const {return interpolate(reference,retarded,times);}

    std::vector<Time> times, retarded;
    Time minimum=std::numeric_limits<Time>::max();
    Time maximum=0;
private:
    static Time interpolate(Time value,const std::vector<Time>& keys,const std::vector<Time>& values) {
        if(value<=keys.front())return values.front();
        if(value>=keys.back())return values.back();
        const auto right=static_cast<std::size_t>(std::upper_bound(keys.begin(),keys.end(),value)-keys.begin());
        const auto left=right-1;
        return std::lerp(values[left],values[right],(value-keys[left])/(keys[right]-keys[left]));
    }
};

void validateHistory(const GridRequest& request,Time historySpan) {
    const auto n=request.dimension;
    if(!n||n>dimensionCapacity||request.historyRows<2||request.historyRows>historyCapacity||
       request.history.size()!=request.historyRows*n||!allFinite(request.history)||
       !std::isfinite(request.t0)||!(historySpan>0))
        throw Error(ErrorKind::Input,"Extended delay integration requires finite complete history rows and 1..32 state coordinates.");
    if(request.historyRows>request.maximumCoordinates/n)
        throw Error(ErrorKind::Resource,"The extended delay history exceeds the coordinate allowance.");
    if(!(finite(static_cast<Time>(request.t0)-historySpan)<request.t0))
        throw Error(ErrorKind::Input,"History cannot be represented at this initial time and delay.");
}

Grid variableGrid(const VariableRequest& request,const DelaySchedule& schedule,Work& work) {
    const Time duration=schedule.times.back(), step=request.maximumStep;
    const auto capacity=std::min(request.maximumSteps,request.maximumCoordinates/request.dimension-1);
    if(!request.maximumSteps||request.maximumSteps>stepCapacity||!std::isfinite(step)||step<=0||step>schedule.minimum)
        throw Error(ErrorKind::Input,"Variable delay integration requires a positive step no greater than the minimum delay and a bounded step limit.");
    if(!capacity||duration/step>capacity)
        throw Error(ErrorKind::Resource,"The initial variable-delay grid exceeds its step or coordinate allowance.");

    Grid grid;
    grid.historySpan=-schedule.retarded.front();
    grid.allowance=timeAllowance(duration);
    std::set<Time> points(schedule.times.begin(),schedule.times.end());
    // All history knots and schedule knots can change derivatives. Since
    // the retarded map is increasing, each can propagate to one later time.
    const auto intervals=request.historyRows-1;
    for(std::size_t i=0;i<intervals;++i) {
        work.account(16);
        points.insert(-grid.historySpan*static_cast<Time>(intervals-i)/intervals);
    }
    for(auto it=points.begin();it!=points.end();++it) {
        work.account(64);
        if(*it<schedule.retarded.front()||*it>schedule.retarded.back())continue;
        const Time next=schedule.inverse(*it);
        if(next<=*it)
            throw Error(ErrorKind::Input,"The positive causal shift cannot be resolved on the elapsed-time grid.");
        const auto similar=points.lower_bound(next);
        if((similar!=points.end()&&*similar-next<=grid.allowance)||
           (similar!=points.begin()&&next-*std::prev(similar)<=grid.allowance))continue;
        if(points.size()>=request.historyRows+capacity)
            throw Error(ErrorKind::Resource,"Variable-delay breakpoint propagation exceeded the grid allowance.");
        points.emplace_hint(similar,next);
    }

    grid.breakpoints.assign(points.lower_bound(0),points.end());
    grid.nodes.push_back(0);
    for(std::size_t i=1;i<grid.breakpoints.size();++i) {
        const Time left=grid.breakpoints[i-1], right=grid.breakpoints[i];
        const Time width=right-left;
        const Time ratio=width/step;
        // Avoid a redundant split from finite rounding at an integer ratio.
        const Time nearest=std::round(ratio);
        const Time pieces=std::abs(nearest-ratio)<=timeAllowance(std::max<Time>(1,ratio))?
            std::max<Time>(1,nearest):std::ceil(ratio);
        if(pieces>capacity-(grid.nodes.size()-1))
            throw Error(ErrorKind::Resource,"Breakpoint alignment exceeded the variable-delay step or coordinate allowance.");
        const auto count=static_cast<std::size_t>(pieces);
        work.account(count);
        for(std::size_t k=1;k<=count;++k)grid.nodes.push_back(std::lerp(left,right,static_cast<Time>(k)/count));
    }
    return grid;
}

Grid stateDependentGrid(const StateDependentRequest& request,double maximumLag,
                        std::size_t lagCount,Work& work) {
    const Time duration=request.duration;
    const Time cells=std::max<Time>(1,std::ceil(duration/static_cast<Time>(request.maximumStep)));
    const auto outputWidth=std::max(request.dimension,lagCount);
    const auto availableRows=request.maximumCoordinates/outputWidth;
    const auto capacity=std::min(request.maximumSteps,availableRows?availableRows-1:0);
    if(cells>capacity)
        throw Error(ErrorKind::Resource,"The state-dependent delay grid exceeds its step or coordinate allowance.");
    const auto steps=static_cast<std::size_t>(cells);
    work.account(steps+1);
    Grid grid;
    grid.historySpan=maximumLag;
    grid.allowance=timeAllowance(std::max(duration,grid.historySpan));
    grid.nodes.reserve(steps+1);
    for(std::size_t i=0;i<=steps;++i)
        grid.nodes.push_back(duration*(static_cast<Time>(i)/steps));
    // Later preimages depend on the solution and are not known a priori.
    grid.breakpoints.push_back(0);
    return grid;
}

Grid neutralGrid(const NeutralRequest& request,Work& work) {
    const auto intervals=request.historyRows-1;
    if(!request.steps||request.steps>stepCapacity||!request.stepsPerDelay||
       request.stepsPerDelay>historyCapacity-1||request.stepsPerDelay%intervals!=0)
        throw Error(ErrorKind::Input,"Neutral delay requires bounded steps and steps_per_delay aligned with the history intervals.");
    if(request.steps+1>request.maximumCoordinates/request.dimension)
        throw Error(ErrorKind::Resource,"Neutral-delay samples exceed the coordinate allowance.");
    Grid grid;
    grid.historySpan=request.delay;
    const Time h=grid.historySpan/request.stepsPerDelay;
    grid.allowance=timeAllowance(std::max(grid.historySpan,request.steps*h));
    const auto stride=request.stepsPerDelay/intervals;
    work.account(request.steps+1);
    grid.nodes.reserve(request.steps+1);
    for(std::size_t i=0;i<=request.steps;++i) {
        const Time time=grid.historySpan*static_cast<Time>(i)/request.stepsPerDelay;
        grid.nodes.push_back(time);
        if(i%stride==0)grid.breakpoints.push_back(time);
    }
    return grid;
}

std::span<double> row(std::vector<double>& data,std::size_t index,std::size_t width) {
    return std::span<double>(data).subspan(index*width,width);
}

void hermite(std::span<const double> a,std::span<const double> b,std::span<const double> da,
             std::span<const double> db,Time length,Time t,std::span<double> values,std::span<double> slopes,
             bool roundoffSafeSlope) {
    const Time r=1-t, s=t*t, rr=r*r;
    for(std::size_t i=0;i<a.size();++i) {
        values[i]=finite((1+2*t)*rr*a[i]+t*rr*length*da[i]+s*(3-2*t)*b[i]-s*r*length*db[i]);
        if(!slopes.empty()) {
            const Time difference=static_cast<Time>(b[i])-a[i];
            const Time timeScale=std::max(std::abs(difference),length*std::max(std::abs(da[i]),std::abs(db[i])));
            const Time stateScale=std::max(std::abs(a[i]),std::abs(b[i]));
            // Very short event-aligned panels can amplify rounding of the
            // stored states in (b-a)/h. Their sampled slopes remain well scaled.
            const bool unresolvedDifference=roundoffSafeSlope&&
                timeScale<=16*std::sqrt(std::numeric_limits<double>::epsilon())*stateScale;
            slopes[i]=unresolvedDifference?finite(std::lerp(static_cast<Time>(da[i]),static_cast<Time>(db[i]),t)):
                finite(6*t*r*difference/length+r*(1-3*t)*da[i]+t*(3*t-2)*db[i]);
        }
    }
}

class Trajectory {
public:
    Trajectory(const GridRequest& request,const Grid& grid,const std::vector<Time>& nodes,
               LinearResult& result,std::span<const double> historySlopes,bool roundoffSafeSlope)
        :request_(request),grid_(grid),nodes_(nodes),result_(result),historySlopes_(historySlopes),
         n_(request.dimension),roundoffSafeSlope_(roundoffSafeSlope) {}

    void sample(Time elapsed,std::size_t latest,std::span<double> values,std::span<double> slopes) {
        if(elapsed < -grid_.historySpan-grid_.allowance||elapsed>nodes_[latest]+grid_.allowance)
            throw Error(ErrorKind::Arithmetic,"A delay stage would interpolate outside the completed solution or history.");
        if(elapsed<0) {
            history(std::max(elapsed,-grid_.historySpan),values,slopes);
            return;
        }
        if(elapsed>=nodes_[latest]) {
            copy(latest,values,slopes);
            return;
        }
        const auto bound=nodes_.begin()+static_cast<std::ptrdiff_t>(latest+1);
        const auto right=static_cast<std::size_t>(std::upper_bound(nodes_.begin(),bound,elapsed)-nodes_.begin());
        const auto left=right-1;
        if(elapsed==nodes_[left]) {
            copy(left,values,slopes);
            return;
        }
        const Time length=nodes_[right]-nodes_[left];
        hermite(row(result_.values,left,n_),row(result_.values,right,n_),
            row(result_.derivatives,left,n_),row(result_.derivatives,right,n_),length,
            (elapsed-nodes_[left])/length,values,slopes,roundoffSafeSlope_);
    }
private:
    void copy(std::size_t index,std::span<double> values,std::span<double> slopes) {
        std::ranges::copy(row(result_.values,index,n_),values.begin());
        if(!slopes.empty())std::ranges::copy(row(result_.derivatives,index,n_),slopes.begin());
    }

    void history(Time time,std::span<double> values,std::span<double> slopes) const {
        const auto intervals=request_.historyRows-1;
        const Time length=grid_.historySpan/intervals;
        const Time coordinate=(time+grid_.historySpan)/length;
        const auto left=std::min(static_cast<std::size_t>(coordinate),intervals-1),right=left+1;
        const Time fraction=std::clamp(coordinate-left,Time(0),Time(1));
        const auto a=request_.history.subspan(left*n_,n_),b=request_.history.subspan(right*n_,n_);
        if(historySlopes_.empty()) {
            for(std::size_t i=0;i<n_;++i)values[i]=finite(std::lerp(static_cast<Time>(a[i]),static_cast<Time>(b[i]),fraction));
        } else {
            hermite(a,b,historySlopes_.subspan(left*n_,n_),historySlopes_.subspan(right*n_,n_),
                    length,fraction,values,slopes,roundoffSafeSlope_);
        }
    }

    const GridRequest& request_;
    const Grid& grid_;
    const std::vector<Time>& nodes_;
    LinearResult& result_;
    std::span<const double> historySlopes_;
    std::size_t n_;
    bool roundoffSafeSlope_;
};

void neutralAdd(std::span<double> target,std::span<const double> source,
                std::span<const double> matrix,Time sign) {
    if(matrix.empty())return;
    const auto n=source.size();
    for(std::size_t i=0;i<n;++i) {
        Time value=target[i];
        for(std::size_t j=0;j<n;++j)value+=sign*static_cast<Time>(matrix[i*n+j])*source[j];
        target[i]=finite(value);
    }
}

struct DelayReading {
    Time argument;
    double lag=0;
    double slope=0;
};

using LagReadings=std::array<DelayReading,maximumStateDependentLags>;

struct EventSettings {
    const StateDependentRequest& request;
    std::span<const BoundedStateLag> terms;
    StateDependentResult& report;

    bool stationary() const {return request.eventSearch==DelayEventSearch::Stationary;}
};

struct EventLocation {
    Time time, residual, width;
    DelayEventEvidence evidence;
};

struct Crossing {
    Time time,source;
    std::size_t lag;
    EventLocation location;
};

Time physicalTime(const GridRequest& request,Time elapsed) {
    return static_cast<Time>(request.t0)+elapsed;
}

bool representableStep(const GridRequest& request,Time a,Time b) {
    if(!(a<b))return false;
    const auto middle=finite(physicalTime(request,std::midpoint(a,b)));
    return finite(physicalTime(request,a))<middle&&middle<finite(physicalTime(request,b));
}

class DelayEvents {
public:
    DelayEvents(const EventSettings& settings,const Grid& grid,Work& work)
        :settings_(settings),grid_(grid),work_(work) {
        const auto intervals=settings_.request.historyRows-1;
        work_.account(intervals);
        // The first history endpoint cannot be crossed within the bounded history domain.
        for(std::size_t i=1;i<intervals;++i)
            sources_.insert(-grid_.historySpan*static_cast<Time>(intervals-i)/intervals);
        sources_.insert(0);
    }

    template<class Probe>
    std::vector<Crossing> first(Time a,Time b,LagReadings left,Probe&& probe) {
        const auto& request=settings_.request;
        const Time requested=(request.eventTolerance>0)?static_cast<Time>(request.eventTolerance):
            1e-10L*std::min<Time>(1,request.maximumStep);
        const Time scale=std::max({std::abs(physicalTime(request,a)),std::abs(physicalTime(request,b)),b-a});
        const auto tolerance=std::max({requested,grid_.allowance,8*std::numeric_limits<double>::epsilon()*scale});
        // Use the individual lag bounds to skip a step with no reachable source.
        bool reachable=false;
        for(const auto& term:settings_.terms) {
            const auto it=sources_.lower_bound(a-term.maximum);
            if(it!=sources_.end()&&*it<=b-term.minimum) {reachable=true;break;}
        }
        if(!reachable)return {};
        Time t=a,earliest=b;
        std::vector<Crossing> hits;
        const auto append=[&](Time source,std::size_t lag,const EventLocation& location) {
            // A simultaneous bracket can be displaced by one tolerance after the split.
            if(location.time-a<=2*tolerance&&std::ranges::any_of(last_,[&](const Crossing& hit) {
                return hit.lag==lag&&hit.source==source;
            }))return;
            hits.push_back({location.time,source,lag,location});
            earliest=std::min(earliest,location.time);
        };
        const auto argumentRounding=[&](Time probeTime,Time argument) {
            // Subtracting the real lag from elapsed time carries the rounding of the lag callback.
            return std::max(grid_.allowance,8*std::numeric_limits<double>::epsilon()*std::abs(argument-probeTime));
        };
        const auto scanSegment=[&](Time begin,Time end,Time lowerArgument,Time upperArgument,
                                   std::size_t lag,Time stationaryRounding,bool stationAtEnd) {
            if(lowerArgument==upperArgument)return;
            const auto [lower,upper]=std::minmax(lowerArgument,upperArgument);
            for(auto it=sources_.lower_bound(lower);it!=sources_.end()&&*it<=upper;++it) {
                if(*it==lowerArgument)continue; // The preceding segment owns its right endpoint.
                // A one-ulp departure after a recorded contact supplies no new sign evidence.
                // Subsequent segments and distinct sources are still searched normally.
                if(settings_.stationary()&&begin==a&&*it!=upperArgument&&
                   std::abs(*it-lowerArgument)<=argumentRounding(begin,lowerArgument)&&
                   std::ranges::any_of(last_,[&](const Crossing& hit) {
                       return hit.lag==lag&&hit.source==*it&&hit.location.evidence==DelayEventEvidence::StationaryCandidate;
                   }))continue;
                const Time stationArgument=stationAtEnd?upperArgument:lowerArgument;
                const bool sampledOutsideStation=!stationAtEnd&&*it==upperArgument;
                // A stationary value inside its rounding band cannot reliably separate two crossings.
                if(stationaryRounding>0&&!sampledOutsideStation&&std::abs(*it-stationArgument)<=stationaryRounding)
                    continue;
                work_.account(32);
                append(*it,lag,crossingTime(a,begin,end,lowerArgument,*it,upperArgument,lag,tolerance/4,probe));
            }
        };
        for(std::size_t sample=1;sample<=request.eventScanSubsteps;++sample) {
            work_.account(16+settings_.terms.size());
            const Time next=std::lerp(a,b,static_cast<Time>(sample)/request.eventScanSubsteps);
            if(next!=b&&!representableStep(request,a,next))continue;
            const auto right=probe(next);
            for(std::size_t lag=0;lag<settings_.terms.size();++lag) {
                const auto old=left[lag].argument,newer=right[lag].argument;
                const bool inspectTurningPoint=settings_.stationary()&&left[lag].slope!=0&&
                    (right[lag].slope==0||std::signbit(left[lag].slope)!=std::signbit(right[lag].slope));
                if(!inspectTurningPoint) {
                    scanSegment(t,next,old,newer,lag,0,false);
                    continue;
                }
                const auto turn=locateStationary(a,t,next,left[lag],right[lag],lag,tolerance/4,probe);
                const auto turningArgument=turn.argument;
                const Time requestedContact=(request.eventContactTolerance>0)?
                    static_cast<Time>(request.eventContactTolerance):1e-10L*std::min<Time>(1,request.maximumStep);
                const Time stationaryRounding=argumentRounding(turn.time,turningArgument);
                const Time contactTolerance=std::max(requestedContact,stationaryRounding);
                scanSegment(t,turn.time,old,turningArgument,lag,stationaryRounding,true);
                scanSegment(turn.time,next,turningArgument,newer,lag,stationaryRounding,false);
                for(auto it=sources_.lower_bound(turningArgument-contactTolerance);
                    it!=sources_.end()&&*it<=turningArgument+contactTolerance;++it) {
                    work_.account(32);
                    const auto crosses=[&](Time argument) {
                        return (*it<turningArgument&&*it>argument)||(*it>turningArgument&&*it<argument);
                    };
                    // Keep value-bracket evidence when either arm crosses. The residual test alone is ambiguous.
                    const Time residual=std::abs(turningArgument-*it);
                    if(*it==old||(*it==newer&&turn.time!=next))continue;
                    if(residual>stationaryRounding&&(crosses(old)||crosses(newer)))continue;
                    append(*it,lag,{turn.time,residual,turn.width,
                        DelayEventEvidence::StationaryCandidate});
                }
            }
            // A simultaneous group can straddle the end of a scan panel.
            if(!hits.empty()&&next-earliest>=tolerance)break;
            t=next;
            left=right;
        }
        std::ranges::sort(hits,[](const Crossing& first,const Crossing& second) {
            if(first.time!=second.time)return first.time<second.time;
            if(first.lag!=second.lag)return first.lag<second.lag;
            return first.source<second.source;
        });
        const auto keep=std::ranges::find_if(hits,[&](const Crossing& hit){
            return hit.time-earliest>tolerance;
        });
        hits.erase(keep,hits.end());
        return hits;
    }

    void commit(Time accepted,std::vector<Crossing> hits,LinearResult& result) {
        last_=std::move(hits);
        if(last_.empty())return;
        auto& ledger=settings_.report.events;
        const auto coordinates=settings_.stationary()?6u:3u;
        const auto capacity=std::min<std::size_t>(100'000,settings_.request.maximumCoordinates/coordinates);
        if(last_.size()>capacity-ledger.size()/3)
            throw Error(ErrorKind::Resource,"The state-delay event ledger exceeds its coordinate allowance.");
        const auto time=finite(physicalTime(settings_.request,accepted));
        sources_.insert(accepted);
        result.breakpoints.push_back(time);
        for(const auto& hit:last_) {
            ledger.push_back(time);
            ledger.push_back(static_cast<double>(hit.lag+1));
            ledger.push_back(finite(physicalTime(settings_.request,hit.source)));
            if(settings_.stationary()) {
                auto& evidence=settings_.report.eventEvidence;
                evidence.push_back(static_cast<double>(hit.location.evidence));
                evidence.push_back(finite(hit.location.residual));
                evidence.push_back(finite(hit.location.width));
            }
        }
    }

private:
    template<class Probe>
    EventLocation crossingTime(Time start,Time left,Time right,Time old,Time source,Time newer,
                               std::size_t lag,Time tolerance,Probe& probe) {
        if(newer==source)return {right,0,0,DelayEventEvidence::Sampled};
        const bool leftBelow=old<source;
        while(right-left>tolerance) {
            const Time middle=std::midpoint(left,right);
            if(!(left<middle&&middle<right)||!representableStep(settings_.request,start,middle))break;
            work_.account(16);
            const auto retarded=probe(middle)[lag].argument;
            if(retarded==source)return {middle,0,0,DelayEventEvidence::SignBracket};
            if((retarded<source)==leftBelow)left=middle;
            else {right=middle;newer=retarded;}
        }
        return {right,std::abs(newer-source),right-left,DelayEventEvidence::SignBracket};
    }

    struct StationaryPoint {Time time,argument,width;};

    template<class Probe>
    StationaryPoint locateStationary(Time start,Time left,Time right,DelayReading previous,
                                     DelayReading next,std::size_t lag,Time tolerance,Probe& probe) {
        if(next.slope==0)return {right,next.argument,0};
        while(right-left>tolerance) {
            const Time middle=std::midpoint(left,right);
            if(!(left<middle&&middle<right)||!representableStep(settings_.request,start,middle))break;
            work_.account(16);
            const auto reading=probe(middle)[lag];
            if(reading.slope==0)return {middle,reading.argument,0};
            if(std::signbit(reading.slope)==std::signbit(previous.slope))left=middle;
            else {right=middle;next=reading;}
        }
        return {right,next.argument,right-left};
    }

    const EventSettings& settings_;
    const Grid& grid_;
    Work& work_;
    std::set<Time> sources_;
    std::vector<Crossing> last_;
};

template<class DelayMap>
void integrate(const GridRequest& request,const Grid& grid,const DelayMap& delayMap,const DelayRhs& rhs,
               Work& work,LinearResult& result,std::span<const double> neutral={},
               std::span<const double> historySlopes={},double compatibilityTolerance=0,
               std::vector<double>* acceptedLags=nullptr,std::size_t lagCount=1,
               const EventSettings* eventSettings=nullptr,const NonlinearNeutralRequest* nonlinearNeutral=nullptr,
               double* sampledNeutralGain=nullptr) {
    const auto n=request.dimension;
    const auto count=grid.nodes.size();
    const bool isNeutral=!neutral.empty()||nonlinearNeutral!=nullptr;
    const auto neutralWork=nonlinearNeutral?lagCount*(96*n+16*n*n):isNeutral?16*n*n:0;
    const std::size_t stageWork=192+144*n+neutralWork+(acceptedLags?lagCount*(64+32*n):0);
    if(count-1>(request.maximumWork-work.used())/stageWork)
        throw Error(ErrorKind::Resource,"The extended delay grid exceeds its remaining native work allowance.");
    work.account(request.history.size()+count+32*n+16+(lagCount-1)*(16+8*n));
    result.times.reserve(count);
    const auto recordTime=[&](Time elapsed) {
        const auto time=finite(physicalTime(request,elapsed));
        if(!result.times.empty()&&time<=result.times.back())
            throw Error(ErrorKind::Input,"Extended delay times cannot be represented as an increasing grid.");
        result.times.push_back(time);
    };
    std::vector<Time> acceptedNodes;
    if(eventSettings) {
        acceptedNodes.reserve(count);
        acceptedNodes.push_back(0);
        recordTime(0);
        result.values.reserve(count*n);
        result.derivatives.reserve(count*n);
    } else for(const auto elapsed:grid.nodes)recordTime(elapsed);
    const auto& nodes=eventSettings?acceptedNodes:grid.nodes;
    result.values.resize(nodes.size()*n);
    result.derivatives.resize(nodes.size()*n);
    result.initialDerivativeJump.resize(n);
    for(const auto elapsed:grid.breakpoints)result.breakpoints.push_back(finite(static_cast<Time>(request.t0)+elapsed));
    const auto initial=request.history.last(n);
    std::ranges::copy(initial,result.values.begin());
    Trajectory trajectory(request,grid,nodes,result,historySlopes,nonlinearNeutral!=nullptr);

    std::vector<double> past(lagCount*n),pastSlopes(isNeutral?lagCount*n:0),physical(n),integrated(initial.begin(),initial.end()),
        stage(n),k1(n),k2(n),k3(n),k4(n),candidate(n),endDerivative(n);
    LagReadings sampledLags{};
    const auto evaluateRhs=[&](double time,std::span<const double> state,std::span<double> output) {
        if(nonlinearNeutral) {
            const auto gain=nonlinearNeutral->neutralRhs(time,state,past,pastSlopes,output);
            if(!std::isfinite(gain)||gain<0)
                throw Error(ErrorKind::Arithmetic,"The neutral callback returned an invalid derivative gain.");
            if(gain>nonlinearNeutral->neutralGainLimit)
                throw Error(ErrorKind::Input,"The delayed-derivative gain exceeded its limit at a sampled stage.");
            *sampledNeutralGain=std::max(*sampledNeutralGain,gain);
        } else rhs(time,state,past,output);
        if(!allFinite(output))throw Error(ErrorKind::Arithmetic,"Extended delay callback produced a nonfinite derivative.");
        ++result.evaluations;
    };
    const auto eval=[&](Time elapsed,std::span<const double> state,std::span<double> output) {
        std::ranges::copy(state,physical.begin());
        neutralAdd(physical,past,neutral,1);
        evaluateRhs(finite(physicalTime(request,elapsed)),physical,output);
    };
    const std::span<double> callbackSlopes=nonlinearNeutral?std::span<double>(pastSlopes):std::span<double>{};

    const auto readPast=[&](Time elapsed,std::span<const double> state,std::size_t latest,
                            std::span<double> slopes={},bool retain=false) {
        for(std::size_t i=0;i<lagCount;++i) {
            const auto reading=delayMap(i,elapsed,state);
            trajectory.sample(reading.argument,latest,std::span<double>(past).subspan(i*n,n),
                slopes.empty()?slopes:slopes.subspan(i*n,n));
            if(retain&&acceptedLags)acceptedLags->push_back(reading.lag);
            if(eventSettings)sampledLags[i]=reading;
        }
    };
    const auto readLagSlopes=[&](Time elapsed,std::span<const double> state,std::span<const double> derivative) {
        if(!eventSettings||!eventSettings->stationary())return;
        const double time=finite(physicalTime(request,elapsed));
        for(std::size_t i=0;i<lagCount;++i) {
            work.account(32+4*n);
            const auto lagRate=eventSettings->terms[i].rate(time,state,derivative);
            if(!std::isfinite(lagRate))
                throw Error(ErrorKind::Arithmetic,"A state-dependent lag returned a nonfinite event derivative.");
            sampledLags[i].slope=finite(1-static_cast<Time>(lagRate));
            ++eventSettings->report.eventRateEvaluations;
        }
    };
    if(acceptedLags)acceptedLags->reserve(count*lagCount);
    readPast(0,initial,0,pastSlopes,true);
    neutralAdd(integrated,past,neutral,-1);
    // Use the history endpoint directly. The transform is for stepping
    // z=x-C*x_delay; initial RHS compatibility is checked for x itself.
    evaluateRhs(request.t0,initial,k1);
    readLagSlopes(0,initial,k1);
    auto slopes=row(result.derivatives,0,n);
    std::ranges::copy(k1,slopes.begin());
    neutralAdd(slopes,pastSlopes,neutral,1);
    for(std::size_t i=0;i<n;++i) {
        const auto historyPrevious=request.history[(request.historyRows-2)*n+i];
        const double left=isNeutral?historySlopes[(request.historyRows-1)*n+i]:
            finite((static_cast<Time>(initial[i])-historyPrevious)*(request.historyRows-1)/grid.historySpan);
        result.initialDerivativeJump[i]=finite(static_cast<Time>(slopes[i])-left);
        if(isNeutral&&std::abs(result.initialDerivativeJump[i])>
           compatibilityTolerance*std::max({1.0,std::abs(left),std::abs(slopes[i])}))
            throw Error(ErrorKind::Input,"Neutral history's final derivative is incompatible with the right-hand equation at t0.");
    }

    const auto trialStep=[&](std::size_t index,Time a,Time b,bool retain) {
        work.account(stageWork);
        const Time m=std::midpoint(a,b),h=b-a;
        if(!representableStep(request,a,b))
            throw Error(ErrorKind::Input,"The RK4 midpoint cannot be represented between these delay samples.");
        const auto predict=[&](std::span<const double> k,Time scale) {
            for(std::size_t i=0;i<n;++i)stage[i]=finite(static_cast<Time>(integrated[i])+scale*k[i]);
        };
        predict(k1,h/2);
        readPast(m,stage,index,callbackSlopes);
        eval(m,stage,k2);
        predict(k2,h/2);
        // Two RK midpoint stages have the same time but different states.
        if(acceptedLags)readPast(m,stage,index,callbackSlopes);
        eval(m,stage,k3);
        predict(k3,h);
        readPast(b,stage,index,pastSlopes);
        eval(b,stage,k4);
        for(std::size_t i=0;i<n;++i)
            candidate[i]=finite(static_cast<Time>(integrated[i])+
                (h/6)*(static_cast<Time>(k1[i])+2*static_cast<Time>(k2[i])+2*static_cast<Time>(k3[i])+k4[i]));

        if(acceptedLags)readPast(b,candidate,index,callbackSlopes,retain);
        eval(b,candidate,endDerivative);
        readLagSlopes(b,candidate,endDerivative);
    };

    const auto commit=[&](std::size_t index,Time a,Time b) {
        result.step=std::max(result.step,finite(b-a));
        integrated.swap(candidate);
        k1.swap(endDerivative);
        // eval reconstructed x for the accepted node before evaluating z'.
        std::ranges::copy(physical,row(result.values,index+1,n).begin());
        auto nextSlope=row(result.derivatives,index+1,n);
        std::ranges::copy(k1,nextSlope.begin());
        neutralAdd(nextSlope,pastSlopes,neutral,1);
    };

    if(eventSettings) {
        DelayEvents events(*eventSettings,grid,work);
        auto startReadings=sampledLags;
        const auto maxRows=request.maximumCoordinates/std::max(n,lagCount);
        for(std::size_t nominal=1;nominal<count;++nominal) {
            const auto end=grid.nodes[nominal];
            while(acceptedNodes.back()<end) {
                const auto index=acceptedNodes.size()-1;
                if(index>=eventSettings->request.maximumSteps||acceptedNodes.size()>=maxRows)
                    throw Error(ErrorKind::Resource,"Event-aligned delay steps exceed the step or coordinate allowance.");
                const auto a=acceptedNodes.back();
                auto turns=events.first(a,end,startReadings,[&](Time b) {
                    trialStep(index,a,b,false);
                    return sampledLags;
                });
                const auto b=turns.empty()||!representableStep(request,turns.front().time,end)?
                    end:turns.front().time;
                trialStep(index,a,b,true);
                startReadings=sampledLags;
                recordTime(b);
                acceptedNodes.push_back(b);
                result.values.resize(acceptedNodes.size()*n);
                result.derivatives.resize(acceptedNodes.size()*n);
                commit(index,a,b);
                events.commit(b,std::move(turns),result);
            }
        }
    } else for(std::size_t index=0;index+1<count;++index) {
        const Time a=grid.nodes[index],b=grid.nodes[index+1];
        trialStep(index,a,b,true);
        commit(index,a,b);
    }
    result.work=work.used();
}

} // namespace

VariableResult solveVariable(const VariableRequest& request) {
    Work work(request);
    work.account(0);
    const DelaySchedule schedule(request.schedule);
    validateHistory(request,-schedule.retarded.front());
    if(!request.rhs)throw Error(ErrorKind::Input,"Variable-delay integration needs a native retarded RHS.");
    const auto grid=variableGrid(request,schedule,work);
    VariableResult result;
    result.minimumDelay=finite(schedule.minimum);
    result.maximumDelay=finite(schedule.maximum);
    const auto map=[&](std::size_t,Time time,std::span<const double>) {return DelayReading{schedule.evaluate(time)};};
    integrate(request,grid,map,request.rhs,work,result);
    return result;
}

static StateDependentResult integrateStateDependent(const StateDependentRequest& request,
                                                     const NonlinearNeutralRequest* nonlinearNeutral) {
    Work work(request);
    work.account(0);
    const bool hasLegacy=bool(request.lag), hasLagTerms=!request.lagTerms.empty();
    if((!request.rhs&&!nonlinearNeutral)||hasLegacy==hasLagTerms||
       request.lagTerms.size()>maximumStateDependentLags||
       !std::isfinite(request.duration)||request.duration<=0||
       !std::isfinite(request.maximumStep)||request.maximumStep<=0||
       !request.maximumSteps||request.maximumSteps>stepCapacity)
        throw Error(ErrorKind::Input,"State-dependent delay requires an RHS, one to eight lags, a positive duration and a bounded positive step.");
    const BoundedStateLag legacy{[&](double time,std::span<const double> state){
        return request.lag(time,state);
    },request.minimumDelay,request.maximumDelay,request.lagRate};
    const auto terms=request.lagTerms.empty()?std::span<const BoundedStateLag>(&legacy,1):request.lagTerms;
    double maximumLag=0;
    for(const auto& term:terms) {
        if(!term.callback||!std::isfinite(term.minimum)||term.minimum<=0||
           !std::isfinite(term.maximum)||term.maximum<term.minimum||request.maximumStep>term.minimum)
            throw Error(ErrorKind::Input,"Every state-dependent lag needs positive ordered bounds, and step cannot exceed any lower bound.");
        maximumLag=std::max(maximumLag,term.maximum);
    }
    validateHistory(request,maximumLag);
    if(nonlinearNeutral) {
        if(!nonlinearNeutral->neutralRhs||nonlinearNeutral->historyDerivatives.size()!=request.history.size()||
           !allFinite(nonlinearNeutral->historyDerivatives)||
           !std::isfinite(nonlinearNeutral->neutralGainLimit)||nonlinearNeutral->neutralGainLimit<0||
           nonlinearNeutral->neutralGainLimit>=1||!std::isfinite(nonlinearNeutral->compatibilityTolerance)||
           nonlinearNeutral->compatibilityTolerance<0||nonlinearNeutral->compatibilityTolerance>1e-3)
            throw Error(ErrorKind::Input,"A nonlinear neutral delay requires matching finite derivative history, gain limit in [0,1) and compatibility tolerance in [0,0.001].");
        work.account(nonlinearNeutral->historyDerivatives.size());
    }
    const auto grid=stateDependentGrid(request,maximumLag,terms.size(),work);
    StateDependentResult result;
    const auto map=[&](std::size_t index,Time elapsed,std::span<const double> state) {
        const auto& term=terms[index];
        const auto lag=term.callback(finite(static_cast<Time>(request.t0)+elapsed),state);
        ++result.lagEvaluations;
        if(!std::isfinite(lag))
            throw Error(ErrorKind::Arithmetic,"A state-dependent lag is nonfinite.");
        if(lag<term.minimum||lag>term.maximum)
            throw Error(ErrorKind::Input,"A state-dependent lag left its own declared bounds.");
        const Time delayed=elapsed-lag;
        if(!(delayed<elapsed))
            throw Error(ErrorKind::Arithmetic,"A positive state-dependent lag cannot be resolved at this elapsed time.");
        return DelayReading{delayed,lag};
    };
    if(request.alignEvents&&(!std::isfinite(request.eventTolerance)||request.eventTolerance<0||
       (request.eventTolerance>request.maximumStep/4)||!request.eventScanSubsteps||request.eventScanSubsteps>64))
        throw Error(ErrorKind::Input,"Delay event alignment requires a tolerance no larger than step/4 and 1 to 64 scan substeps.");
    if(request.eventSearch==DelayEventSearch::Stationary) {
        if(!request.alignEvents||!std::ranges::all_of(terms,[](const BoundedStateLag& term){return bool(term.rate);}))
            throw Error(ErrorKind::Input,"Stationary delay event search requires alignment and a rate for each lag.");
        if(!std::isfinite(request.eventContactTolerance)||request.eventContactTolerance<0)
            throw Error(ErrorKind::Input,"The stationary contact residual tolerance must be finite and nonnegative.");
    } else if(request.eventContactTolerance!=0) {
        throw Error(ErrorKind::Input,"Contact residual tolerance requires stationary delay event search.");
    }
    EventSettings events{request,terms,result};
    integrate(request,grid,map,request.rhs,work,result,{},
        nonlinearNeutral?nonlinearNeutral->historyDerivatives:std::span<const double>{},
        nonlinearNeutral?nonlinearNeutral->compatibilityTolerance:0,&result.lags,terms.size(),
        request.alignEvents?&events:nullptr,nonlinearNeutral,&result.sampledNeutralGain);
    return result;
}

StateDependentResult solveStateDependent(const StateDependentRequest& request) {
    return integrateStateDependent(request,nullptr);
}

StateDependentResult solveNonlinearNeutral(const NonlinearNeutralRequest& request) {
    return integrateStateDependent(request,&request);
}

NeutralResult solveNeutral(const NeutralRequest& request) {
    Work work(request);
    work.account(0);
    if(!std::isfinite(request.delay)||!(request.delay>0))
        throw Error(ErrorKind::Input,"A neutral delay must be finite and strictly positive.");
    validateHistory(request,request.delay);
    const auto n=request.dimension;
    if(request.current.size()!=n*n||request.delayed.size()!=n*n||request.neutral.size()!=n*n||
       request.historyDerivatives.size()!=request.history.size()||
       !allFinite(request.current)||!allFinite(request.delayed)||!allFinite(request.neutral)||
       !allFinite(request.historyDerivatives)||!std::isfinite(request.compatibilityTolerance)||
       request.compatibilityTolerance<0||request.compatibilityTolerance>1e-3)
        throw Error(ErrorKind::Input,"Neutral integration needs finite square coefficients, matching derivative history and compatibility tolerance in [0,0.001].");
    work.account(5*n*n+request.historyDerivatives.size());
    Time norm=0,scale=0;
    for(std::size_t i=0;i<n;++i) {
        Time rowNorm=0,rowScale=0;
        for(std::size_t j=0;j<n;++j) {
            rowNorm+=std::abs(static_cast<Time>(request.neutral[i*n+j]));
            rowScale+=std::abs(static_cast<Time>(request.current[i*n+j]))+
                std::abs(static_cast<Time>(request.delayed[i*n+j]));
        }
        norm=std::max(norm,rowNorm);
        scale=std::max(scale,rowScale);
    }
    if(!(norm<1))
        throw Error(ErrorKind::Input,"The neutral coefficient must have infinity norm strictly less than one.");
    const DelayRhs rhs=[&](double,std::span<const double> now,std::span<const double> past,std::span<double> output) {
        for(std::size_t i=0;i<n;++i) {
            Time value=0;
            for(std::size_t j=0;j<n;++j)value+=static_cast<Time>(request.current[i*n+j])*now[j]+
                static_cast<Time>(request.delayed[i*n+j])*past[j];
            output[i]=finite(value);
        }
    };
    const auto grid=neutralGrid(request,work);
    NeutralResult result;
    result.neutralNorm=finite(norm);
    const auto tau=static_cast<Time>(request.delay);
    const auto map=[tau](std::size_t,Time time,std::span<const double>) {return DelayReading{time-tau};};
    integrate(request,grid,map,rhs,work,result,request.neutral,request.historyDerivatives,
              request.compatibilityTolerance);
    result.stepOperatorScale=finite(scale*result.step);
    return result;
}

} // namespace penta::ode::delay
