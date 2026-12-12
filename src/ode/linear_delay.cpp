#include "linear_delay.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace penta::ode::delay {
namespace {

constexpr std::size_t maximumDimension = 32;
constexpr std::size_t maximumSteps = 250'000;
constexpr std::size_t maximumStepsPerDelay = 131'072;

double finite(long double value) {
    if (!std::isfinite(value) || std::abs(value)>std::numeric_limits<double>::max())
        throw Error(ErrorKind::Arithmetic,"The delay solve exceeded its finite numerical range.");
    return static_cast<double>(value);
}

bool allFinite(std::span<const double> values) {
    return std::all_of(values.begin(),values.end(),[](double value){return std::isfinite(value);});
}

void checkGrid(const GridRequest& q) {
    if (!q.dimension||q.dimension>maximumDimension||!q.steps||q.steps>maximumSteps||
        !q.stepsPerDelay||q.stepsPerDelay>maximumStepsPerDelay||q.historyRows<2||
        q.historyRows>q.stepsPerDelay+1||q.stepsPerDelay%(q.historyRows-1)!=0)
        throw Error(ErrorKind::Input,"Use 1..32 coordinates, 1..250000 steps and a steps_per_delay multiple of the history interval count.");
    if (q.history.size()!=q.historyRows*q.dimension||!allFinite(q.history))
        throw Error(ErrorKind::Input,"The finite history rows must have the complete state coordinate width.");
    if (!std::isfinite(q.t0)||!(q.delay>0)||!std::isfinite(q.delay))
        throw Error(ErrorKind::Input,"The delay solve requires finite initial time and a finite positive delay.");
    if (q.steps+1>q.maximumCoordinates/q.dimension || q.historyRows>q.maximumCoordinates/q.dimension)
        throw Error(ErrorKind::Resource,"The delay sample coordinates exceed the configured limit.");
}

std::span<double> row(std::vector<double>& matrix,std::size_t index,std::size_t width) {
    return std::span<double>(matrix).subspan(index*width,width);
}

class MethodOfSteps {
public:
    MethodOfSteps(const GridRequest& request, const DelayRhs& evaluator, bool timed,
                  std::size_t setupWork, std::size_t stepWork)
        : q(request), evaluate(evaluator), timed(timed), setupWork(setupWork), stepWork(stepWork),
          n(q.dimension), midpoint(n), endpoint(n), stage(n), k2(n), k3(n), k4(n) {}

    LinearResult solve() {
        const auto stride=q.stepsPerDelay/(q.historyRows-1);
        const long double step=static_cast<long double>(q.delay)/q.stepsPerDelay;
        result.step=finite(step);
        if (!(result.step>0)||!(finite(static_cast<long double>(q.t0)-q.delay)<q.t0))
            throw Error(ErrorKind::Input,"The initial time and delay cannot be represented on distinct history points.");

        if (setupWork>q.maximumWork || q.steps>(q.maximumWork-setupWork)/stepWork)
            throw Error(ErrorKind::Resource,"The fixed delay grid exceeds the configured native work limit.");
        account(setupWork);
        result.times.resize(q.steps+1);
        result.values.resize((q.steps+1)*n);
        result.derivatives.resize((q.steps+1)*n);
        result.initialDerivativeJump.resize(n);

        const auto initial=q.history.last(n);
        std::ranges::copy(initial,row(result.values,0,n).begin());
        result.times[0]=q.t0;
        result.breakpoints.push_back(q.t0);
        rhs(q.t0,initial,q.history.first(n),row(result.derivatives,0,n));
        const auto historyStep=static_cast<long double>(q.delay)/(q.historyRows-1);
        const auto previous=q.history.subspan((q.historyRows-2)*n,n);
        for (std::size_t k=0;k<n;++k)
            result.initialDerivativeJump[k]=finite(static_cast<long double>(result.derivatives[k])-
                (static_cast<long double>(initial[k])-previous[k])/historyStep);

        for (std::size_t j=0;j<q.steps;++j) {
            account(stepWork);
            result.times[j+1]=finite(static_cast<long double>(q.t0)+(j+1)*step);
            if (!(result.times[j+1]>result.times[j]))
                throw Error(ErrorKind::Input,"The delay sample times cannot be represented as an increasing grid.");
            if ((j+1)%stride==0) result.breakpoints.push_back(result.times[j+1]);
            advance(j,step);
        }
        return std::move(result);
    }

private:
    void account(std::size_t units) {
        if (q.cancelled&&q.cancelled()) throw Error(ErrorKind::Cancelled,"Delay solve cancelled.");
        if (q.charge) q.charge(units);
        result.work+=units;
    }

    void sampleDelay(std::int64_t halfIndex,long double step,std::span<double> target) {
        if (halfIndex<=0) {
            const auto units=static_cast<std::size_t>(halfIndex+2*static_cast<std::int64_t>(q.stepsPerDelay));
            const auto stride=2*q.stepsPerDelay/(q.historyRows-1);
            const auto left=units/stride, remainder=units%stride;
            const auto y0=q.history.subspan(left*n,n);
            if (!remainder) {
                std::ranges::copy(y0,target.begin());
                return;
            }
            const auto y1=q.history.subspan((left+1)*n,n);
            const auto weight=static_cast<long double>(remainder)/stride;
            for (std::size_t k=0;k<n;++k)
                target[k]=finite((1-weight)*static_cast<long double>(y0[k])+weight*y1[k]);
            return;
        }
        const auto left=static_cast<std::size_t>(halfIndex/2);
        const auto y0=row(result.values,left,n);
        if (halfIndex%2==0) {
            std::ranges::copy(y0,target.begin());
            return;
        }
        const auto y1=row(result.values,left+1,n);
        const auto d0=row(result.derivatives,left,n), d1=row(result.derivatives,left+1,n);
        // The only off-grid query is a midpoint of a completed solution step.
        for (std::size_t k=0;k<n;++k)
            target[k]=finite((static_cast<long double>(y0[k])+y1[k])/2+
                             step*(static_cast<long double>(d0[k])-d1[k])/8);
    }

    void rhs(double time,std::span<const double> present,std::span<const double> past,
             std::span<double> value) {
        evaluate(time,present,past,value);
        if(timed&&!allFinite(value))
            throw Error(ErrorKind::Arithmetic,"The nonlinear delay callback produced a nonfinite derivative.");
        ++result.evaluations;
    }

    void estimate(std::span<const double> y,std::span<const double> derivative,long double scale) {
        for (std::size_t k=0;k<n;++k)
            stage[k]=finite(static_cast<long double>(y[k])+scale*derivative[k]);
    }

    void advance(std::size_t index,long double step) {
        const auto delayedHalf=2*(static_cast<std::int64_t>(index)-static_cast<std::int64_t>(q.stepsPerDelay));
        sampleDelay(delayedHalf+1,step,midpoint);
        sampleDelay(delayedHalf+2,step,endpoint);
        const auto y=row(result.values,index,n), k1=row(result.derivatives,index,n);
        const double endTime=result.times[index+1];
        const double middleTime=timed?finite(static_cast<long double>(q.t0)+(index+0.5L)*step):0;
        if(timed&&!(result.times[index]<middleTime&&middleTime<endTime))
            throw Error(ErrorKind::Input,"The nonlinear delay midpoint time cannot be represented between samples.");
        estimate(y,k1,step/2);
        rhs(middleTime,stage,midpoint,k2);
        estimate(y,k2,step/2);
        rhs(middleTime,stage,midpoint,k3);
        estimate(y,k3,step);
        rhs(endTime,stage,endpoint,k4);
        const auto next=row(result.values,index+1,n);
        for (std::size_t k=0;k<n;++k) {
            const long double slope=static_cast<long double>(k1[k])+2.0L*k2[k]+2.0L*k3[k]+k4[k];
            next[k]=finite(static_cast<long double>(y[k])+(step/6)*slope);
        }
        rhs(endTime,next,endpoint,row(result.derivatives,index+1,n));
    }

    const GridRequest& q;
    const DelayRhs& evaluate;
    bool timed;
    std::size_t setupWork,stepWork,n;
    std::vector<double> midpoint,endpoint,stage,k2,k3,k4;
    LinearResult result;
};

} // namespace

LinearResult solveLinear(const LinearRequest& request) {
    if(request.cancelled&&request.cancelled())throw Error(ErrorKind::Cancelled,"Linear delay solve cancelled.");
    checkGrid(request);
    const auto n=request.dimension;
    if(request.current.size()!=n*n||request.delayed.size()!=n*n||
       !allFinite(request.current)||!allFinite(request.delayed))
        throw Error(ErrorKind::Input,"The two coefficient matrices must be finite, square and match the history row width.");
    long double largest=0;
    for(std::size_t i=0;i<n;++i) {
        long double scale=0;
        for(std::size_t j=0;j<n;++j)
            scale+=std::abs(static_cast<long double>(request.current[i*n+j]))+
                   std::abs(static_cast<long double>(request.delayed[i*n+j]));
        largest=std::max(largest,scale);
    }
    const auto operatorScale=finite((static_cast<long double>(request.delay)/request.stepsPerDelay)*largest);
    const DelayRhs rhs=[&](double,std::span<const double> present,std::span<const double> past,
                           std::span<double> derivative) {
        for(std::size_t i=0;i<n;++i) {
            long double sum=0;
            for(std::size_t j=0;j<n;++j)
                sum+=static_cast<long double>(request.current[i*n+j])*present[j]+
                     static_cast<long double>(request.delayed[i*n+j])*past[j];
            derivative[i]=finite(sum);
        }
    };
    auto result=MethodOfSteps(request,rhs,false,4*n*n+(request.historyRows+10)*n+8,8*n*n+32*n+12).solve();
    result.stepOperatorScale=operatorScale;
    return result;
}

LinearResult solveNonlinear(const NonlinearRequest& request) {
    if(request.cancelled&&request.cancelled())throw Error(ErrorKind::Cancelled,"Nonlinear delay solve cancelled.");
    checkGrid(request);
    if(!request.rhs)throw Error(ErrorKind::Input,"A nonlinear delay solve requires a native right-hand side.");
    const auto n=request.dimension;
    return MethodOfSteps(request,request.rhs,true,(request.historyRows+10)*n+8,32*n+12).solve();
}

} // namespace penta::ode::delay

