#pragma once

#include "linear_ito.hpp"
#include "runtime/thread_budget.hpp"

#include <array>
#include <cstdio>
#include <span>

namespace penta::ode::ito {

enum class RefinementMethod { Euler, Milstein };
enum class StochasticInterpretation { Ito, Stratonovich };
enum class ReferenceModel { None, Constant, Geometric };

struct RefinementRequest {
    std::span<const double> drift,diffusion; // Coefficients in ascending degree.
    double initial=0,duration=0;
    std::size_t fineSteps=0,paths=0,firstPath=1,threads=0,maximumWork=10'000'000;
    std::uint64_t seed=0;
    RefinementMethod method=RefinementMethod::Milstein;
    StochasticInterpretation interpretation=StochasticInterpretation::Ito;
    std::shared_ptr<std::atomic_bool> cancellation;
    std::function<void(std::size_t)> charge;
};

struct RefinementResult {
    std::vector<double> terminals,brownianTerminal,referenceTerminal,referenceErrors,itoDrift;
    std::array<double,6> summary{},paired{};
    std::size_t updates=0,work=0,threadsUsed=1;
    double strongOrder=0,referenceMean=0;
    bool strongOrderAvailable=false;
    ReferenceModel reference=ReferenceModel::None;
};

namespace refinement_detail {

std::vector<double> stratonovichDrift(std::span<const double> drift,std::span<const double> diffusion);

inline double narrow(long double x) {
    if(!std::isfinite(x)||std::abs(x)>std::numeric_limits<double>::max())
        throw Error(ErrorKind::Arithmetic,"A coupled Itô state or statistic exceeded binary64 range.");
    return static_cast<double>(x);
}

inline std::span<const double> withoutTrailingZeros(std::span<const double> p) {
    while(p.size()>1&&p.back()==0)p=p.first(p.size()-1);
    return p;
}

inline long double evaluate(std::span<const double> coefficients,long double x) {
    long double value=0;
    for(auto it=coefficients.rbegin();it!=coefficients.rend();++it)value=value*x+*it;
    return value;
}

inline long double derivative(std::span<const double> coefficients,long double x) {
    long double result=0;
    for(std::size_t i=coefficients.size()-1;i>0;--i)
        result=result*x+i*static_cast<long double>(coefficients[i]);
    return result;
}

struct Moments {
    long double mean=0,sumSquares=0,norm=0;
    std::size_t count=0;
    void add(long double x,bool normRequested=false) {
        const auto difference=x-mean;
        mean+=difference/++count;
        sumSquares+=difference*(x-mean);
        if(normRequested)norm=std::hypot(norm,x);
    }
    long double variance()const {
        if(!std::isfinite(sumSquares))
            throw Error(ErrorKind::Arithmetic,"An Itô sample variance exceeded the finite numerical range.");
        return count>1?std::max(0.L,sumSquares)/(count-1):0;
    }
    double rms()const {return narrow(norm/std::sqrt(static_cast<long double>(count)));}
    double se()const {return narrow(std::sqrt(variance()/count));}
};

struct Run {
    const RefinementRequest& request;
    std::span<const double> drift,diffusion,originalDrift;
    long double step,noiseScale;
    RefinementResult& result;

    void poll()const {
        if(request.cancellation&&request.cancellation->load(std::memory_order_relaxed))
            throw Error(ErrorKind::Cancelled,"Coupled Itô refinement cancelled.");
    }
    long double advance(long double x,long double h,long double increment)const {
        const auto sigma=evaluate(diffusion,x);
        auto updated=x+h*evaluate(drift,x)+sigma*increment;
        if(request.method==RefinementMethod::Milstein&&diffusion.size()>1)
            updated+=.5L*sigma*derivative(diffusion,x)*(increment*increment-h);
        (void)narrow(updated);
        return updated;
    }
    long double geometricMeanRate()const {
        if(request.interpretation==StochasticInterpretation::Ito)return drift.size()>1?drift[1]:0;
        const long double originalRate=originalDrift.size()>1?originalDrift[1]:0;
        const long double sigma=diffusion.size()>1?diffusion[1]:0;
        return originalRate+sigma*sigma/2;
    }
    double exact(long double w)const {
        if(result.reference==ReferenceModel::Constant)
            return narrow(request.initial+drift.front()*static_cast<long double>(request.duration)+diffusion.front()*w);
        if(request.initial==0)return 0;
        const long double rate=drift.size()>1?drift[1]:0,sigma=diffusion.size()>1?diffusion[1]:0;
        const long double logRate=request.interpretation==StochasticInterpretation::Stratonovich?
            (originalDrift.size()>1?originalDrift[1]:0):rate-sigma*sigma/2;
        return narrow(request.initial*std::exp(logRate*request.duration+sigma*w));
    }
    void simulate(std::size_t path)const {
        poll();
        std::mt19937_64 random(inference::noise::mix(request.seed^inference::noise::mix(request.firstPath+path-1)));
        long double coarse=request.initial,middle=request.initial,fine=request.initial,w=0;
        for(std::size_t i=0;i<request.fineSteps;i+=4) {
            if((i&255u)==0)poll();
            const auto first=noiseScale*inference::noise::normal(random);
            const auto second=noiseScale*inference::noise::normal(random);
            const auto third=noiseScale*inference::noise::normal(random);
            const auto fourth=noiseScale*inference::noise::normal(random);
            const auto begin=first+second,end=third+fourth;
            fine=advance(fine,step,first);
            fine=advance(fine,step,second);
            fine=advance(fine,step,third);
            fine=advance(fine,step,fourth);
            middle=advance(middle,2*step,begin);
            middle=advance(middle,2*step,end);
            coarse=advance(coarse,4*step,begin+end);
            w+=begin+end;
        }
        result.terminals[3*path]=narrow(coarse);
        result.terminals[3*path+1]=narrow(middle);
        result.terminals[3*path+2]=narrow(fine);
        result.brownianTerminal[path]=narrow(w);
        if(result.reference!=ReferenceModel::None)result.referenceTerminal[path]=exact(w);
    }
    static int worker(void* raw,std::uint64_t first,std::uint64_t last,char* error,std::uint64_t capacity) noexcept {
        try {
            const auto& run=*static_cast<Run*>(raw);
            for(auto path=first;path<last;++path)run.simulate(static_cast<std::size_t>(path));
        } catch(const Error& failure) {
            if(error&&capacity)std::snprintf(error,static_cast<std::size_t>(capacity),"%s",failure.what());
            return failure.kind==ErrorKind::Cancelled?PENTA_NUMERIC_CANCELLED:PENTA_NUMERIC_DOMAIN;
        } catch(...) {
            if(error&&capacity)std::snprintf(error,static_cast<std::size_t>(capacity),"Unexpected Itô worker failure.");
            return PENTA_NUMERIC_INTERNAL;
        }
        return PENTA_NUMERIC_OK;
    }
};

} // namespace refinement_detail

inline RefinementResult refine(const RefinementRequest& request) {
    using namespace refinement_detail;
    const auto valid=[](std::span<const double> values){
        return !values.empty()&&values.size()<=7&&
            std::all_of(values.begin(),values.end(),[](double value){return std::isfinite(value);});
    };
    if(!valid(request.drift)||!valid(request.diffusion)||!std::isfinite(request.initial)||
       !std::isfinite(request.duration)||request.duration<=0||request.fineSteps<4||request.fineSteps>250'000||
       request.fineSteps%4||request.paths<1||request.paths>100'000||request.firstPath<1||
       request.firstPath>1'000'000'000-request.paths+1||request.threads>runtime::ParallelSettings::maximumThreads||
       (request.method!=RefinementMethod::Euler&&request.method!=RefinementMethod::Milstein)||
       (request.interpretation!=StochasticInterpretation::Ito&&
        request.interpretation!=StochasticInterpretation::Stratonovich))
        throw Error(ErrorKind::Arguments,"Use finite polynomial coefficients, positive duration, bounded paths and fine steps divisible by four.");
    if(request.cancellation&&request.cancellation->load(std::memory_order_relaxed))
        throw Error(ErrorKind::Cancelled,"Coupled stochastic refinement cancelled.");
    const auto originalDrift=withoutTrailingZeros(request.drift),diffusion=withoutTrailingZeros(request.diffusion);
    RefinementResult result;
    if(request.interpretation==StochasticInterpretation::Stratonovich)
        result.itoDrift=stratonovichDrift(originalDrift,diffusion);
    else result.itoDrift.assign(originalDrift.begin(),originalDrift.end());
    const std::span<const double> drift=result.itoDrift;
    const long double step=static_cast<long double>(request.duration)/request.fineSteps;
    if(static_cast<double>(step)==0)
        throw Error(ErrorKind::Arguments,"The finest Itô step size rounds to zero.");
    Run run{request,drift,diffusion,originalDrift,step,std::sqrt(step),result};
    run.poll();
    const auto updatesPerPath=7*(request.fineSteps/4);
    const auto evaluationsPerUpdate=1+drift.size()+diffusion.size()+
        (request.method==RefinementMethod::Milstein?diffusion.size()-1:0);
    const auto workPerPath=updatesPerPath*evaluationsPerUpdate;
    if(request.paths>std::min<std::size_t>(24'000'000,request.maximumWork)/workPerPath)
        throw Error(ErrorKind::Resource,"Coupled Itô refinement exceeds the native work budget.");
    result.updates=updatesPerPath*request.paths;
    result.work=workPerPath*request.paths;
    if(request.charge)request.charge(result.work);
    run.poll();
    result.terminals.resize(3*request.paths);
    result.brownianTerminal.resize(request.paths);
    if(drift.size()==1&&diffusion.size()==1) {
        result.reference=ReferenceModel::Constant;
        result.referenceMean=run.exact(0);
    } else if(drift.size()<=2&&diffusion.size()<=2&&drift.front()==0&&diffusion.front()==0) {
        result.reference=ReferenceModel::Geometric;
        if(request.initial!=0)result.referenceMean=narrow(request.initial*std::exp(run.geometricMeanRate()*request.duration));
    }
    if(result.reference!=ReferenceModel::None)result.referenceTerminal.resize(request.paths);
    runtime::ParallelStatistics statistics;
    std::string error;
    runtime::ParallelSettings settings;
    settings.threads=request.threads;
    if(request.threads>1)settings.serialThreshold=1;
    const auto status=runtime::ThreadBudget::instance().run(request.paths,workPerPath,&Run::worker,&run,
        settings,request.cancellation,statistics,error);
    if(status)throw Error(status==PENTA_NUMERIC_CANCELLED?ErrorKind::Cancelled:ErrorKind::Arithmetic,
                          error.empty()?"Coupled Itô refinement failed.":error.c_str());
    result.threadsUsed=statistics.threadsUsed;

    // Fixed path-index reduction order makes summary statistics independent of scheduling.
    std::array<Moments,3> terminal,reference;
    std::array<Moments,2> paired;
    for(std::size_t path=0;path<request.paths;++path) {
        if((path&255u)==0)run.poll();
        const auto* values=result.terminals.data()+3*path;
        for(std::size_t level=0;level<3;++level) {
            terminal[level].add(values[level]);
            if(result.reference!=ReferenceModel::None)
                reference[level].add(static_cast<long double>(values[level])-result.referenceTerminal[path],true);
            if(level>0)paired[level-1].add(static_cast<long double>(values[level])-values[level-1],true);
        }
    }
    for(std::size_t level=0;level<3;++level) {
        result.summary[2*level]=narrow(terminal[level].mean);
        result.summary[2*level+1]=narrow(terminal[level].variance());
        if(result.reference!=ReferenceModel::None) {
            result.referenceErrors.push_back(reference[level].rms());
            result.referenceErrors.push_back(narrow(reference[level].mean));
            result.referenceErrors.push_back(reference[level].se());
        }
    }
    for(std::size_t i=0;i<2;++i) {
        result.paired[3*i]=paired[i].rms();
        result.paired[3*i+1]=narrow(paired[i].mean);
        result.paired[3*i+2]=paired[i].se();
    }
    if(result.paired[0]>0&&result.paired[3]>0) {
        result.strongOrder=std::log2(result.paired[0])-std::log2(result.paired[3]);
        result.strongOrderAvailable=true;
    }
    run.poll();
    return result;
}

} // namespace penta::ode::ito
