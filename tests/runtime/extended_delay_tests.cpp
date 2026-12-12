#include "ode/linear_delay.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace delay = penta::ode::delay;

void require(bool condition, const char* message) {
    if(!condition) throw std::runtime_error(message);
}

void near(double actual, double expected, double tolerance, const char* message) {
    if(!(std::abs(actual-expected)<=tolerance)) {
        std::cerr.precision(17);
        std::cerr << "Expected " << expected << ", received " << actual << '\n';
        throw std::runtime_error(message);
    }
}

template<class Function>
void expectError(delay::ErrorKind kind, const Function& work) {
    try {
        work();
    } catch(const delay::Error& error) {
        if(error.kind!=kind) throw std::runtime_error(error.what());
        return;
    }
    throw std::runtime_error("Extended delay solver accepted an invalid request.");
}

double valueAt(const delay::LinearResult& result,double time) {
    const auto at=std::find_if(result.times.begin(),result.times.end(),[time](double point) {
        return std::abs(point-time)<1e-13;
    });
    require(at!=result.times.end(),"Expected propagated breakpoint is missing.");
    return result.values[static_cast<std::size_t>(at-result.times.begin())];
}

void variable() {
    const std::array schedule{0.,1.,2.,.5};
    const std::array history{1.,1.};
    delay::VariableRequest request;
    request.schedule=schedule;
    request.history=history;
    request.dimension=1;
    request.historyRows=history.size();
    request.t0=3;
    request.maximumStep=.19;
    request.rhs=[](double t,std::span<const double>,std::span<const double> past,std::span<double> slope) {
        require(t>=3&&t<=5,"Native callback did not receive physical time.");
        slope[0]=past[0];
    };
    const auto result=delay::solveVariable(request);
    near(valueAt(result,3.8),1.8,3e-14,"Incorrect value at first preimage of t0.");
    near(valueAt(result,4.44),2.696,3e-14,"Incorrect method-of-steps solution at second preimage.");
    near(result.minimumDelay,.5,0,"Incorrect minimum lag.");
    near(result.maximumDelay,1,0,"Incorrect maximum lag.");
    near(result.times.back(),5,0,"Final elapsed time did not shift by t0.");
    require(result.evaluations==1+4*(result.times.size()-1),"Wrong callback accounting.");

    const std::array kink{0.,2.,0.};
    request.history=kink;
    request.historyRows=kink.size();
    const auto kinkResult=delay::solveVariable(request);
    near(valueAt(kinkResult,3.4),.4,3e-14,"Variable-grid solver missed a history kink.");
    near(valueAt(kinkResult,3.8),.8,3e-14,"Variable-grid integral across a history kink was incorrect.");

    request.maximumStep=.6;
    expectError(delay::ErrorKind::Input,[&]{delay::solveVariable(request);});
    request.maximumStep=.19;
    request.maximumSteps=2;
    expectError(delay::ErrorKind::Resource,[&]{delay::solveVariable(request);});
    request.maximumSteps=99999;
    const std::array noncausal{0.,.5,1.,1.5};
    request.schedule=noncausal;
    expectError(delay::ErrorKind::Input,[&]{delay::solveVariable(request);});
    request.schedule=schedule;
    const std::array nonpositive{0.,1.,2.,0.};
    request.schedule=nonpositive;
    expectError(delay::ErrorKind::Input,[&]{delay::solveVariable(request);});
    request.schedule=schedule;
    request.maximumWork=100;
    expectError(delay::ErrorKind::Resource,[&]{delay::solveVariable(request);});
    request.maximumWork=100000000;
    request.cancelled=[] {return true;};
    expectError(delay::ErrorKind::Cancelled,[&]{delay::solveVariable(request);});
}

double exponentialError(std::size_t stepsPerDelay) {
    constexpr double lambda=.5,B=.4,C=.3;
    const std::array current{lambda-(B+C*lambda)*std::exp(-lambda)};
    const std::array delayed{B}, neutral{C};
    std::vector<double> history, derivatives;
    for(std::size_t j=0;j<=stepsPerDelay;++j) {
        const double t=-1+static_cast<double>(j)/static_cast<double>(stepsPerDelay);
        history.push_back(std::exp(lambda*t));
        derivatives.push_back(lambda*history.back());
    }
    delay::NeutralRequest request;
    request.dimension=1;
    request.delay=1;
    request.steps=2*stepsPerDelay;
    request.stepsPerDelay=stepsPerDelay;
    request.historyRows=history.size();
    request.history=history;
    request.historyDerivatives=derivatives;
    request.current=current;
    request.delayed=delayed;
    request.neutral=neutral;
    const auto result=delay::solveNeutral(request);
    near(result.derivatives.back(),lambda*std::exp(1.),1e-5,"Inaccurate reconstructed neutral slope.");
    return std::abs(result.values.back()-std::exp(1.));
}

void stateDependent() {
    const std::array history{.125,1.};
    delay::StateDependentRequest request;
    request.history=history;
    request.historyRows=history.size();
    request.dimension=1;
    request.t0=3;
    request.duration=2;
    request.minimumDelay=.5;
    request.maximumDelay=.875;
    request.maximumStep=.05;
    const auto lag=[](double t,std::span<const double> now) {
        const auto x=now[0];
        return .625+.125*std::sin(64*(t-3))+.0625*x/(1+x*x);
    };
    std::vector<double> delayedTimes;
    request.lag=[&](double t,std::span<const double> now) {
        require(t>=3&&t<=5,"The lag callback did not receive physical time.");
        const auto value=lag(t,now);
        delayedTimes.push_back(t-value);
        return value;
    };
    request.rhs=[&](double t,std::span<const double> now,std::span<const double> old,std::span<double> rate) {
        rate[0]=1+old[0]-now[0]+lag(t,now);
    };
    const auto result=delay::solveStateDependent(request);
    for(std::size_t j=0;j<result.times.size();++j) {
        const double expected=1+result.times[j]-request.t0;
        near(result.values[j],expected,2e-13,"Nonmonotone retarded history failed on an affine trajectory.");
        near(result.lags[j],lag(result.times[j],std::span<const double>(&expected,1)),2e-13,
            "The reported lag does not match its accepted state.");
    }
    require(std::adjacent_find(delayedTimes.begin(),delayedTimes.end(),std::greater<double>{})!=delayedTimes.end(),
        "The state-dependent fixture must exercise a nonmonotone delayed-time map.");
    require(result.lagEvaluations==1+4*(result.times.size()-1)&&
        result.lagEvaluations==delayedTimes.size()&&result.evaluations==result.lagEvaluations,
        "Expected independent lag checks at both midpoint stages, stage four and the accepted state.");
    require(result.breakpoints.size()==1&&result.breakpoints.front()==request.t0,
        "State-dependent breakpoint output included a time with no a-priori guarantee.");

    request.maximumStep=.6;
    expectError(delay::ErrorKind::Input,[&]{delay::solveStateDependent(request);});
    request.maximumStep=.05;
    request.maximumSteps=3;
    expectError(delay::ErrorKind::Resource,[&]{delay::solveStateDependent(request);});
    request.maximumSteps=99'999;
    request.maximumWork=100;
    expectError(delay::ErrorKind::Resource,[&]{delay::solveStateDependent(request);});
    request.maximumWork=100'000'000;
    delayedTimes.clear();
    request.cancelled=[&]{return delayedTimes.size()>8;};
    expectError(delay::ErrorKind::Cancelled,[&]{delay::solveStateDependent(request);});
    request.cancelled={};

    request.lag=[](double,std::span<const double> now) {return now[0]==1?.75:.9;};
    request.rhs=[](double,std::span<const double>,std::span<const double>,std::span<double> rate) {rate[0]=1;};
    expectError(delay::ErrorKind::Input,[&]{delay::solveStateDependent(request);});
    request.lag=[](double,std::span<const double>) {return std::numeric_limits<double>::quiet_NaN();};
    expectError(delay::ErrorKind::Arithmetic,[&]{delay::solveStateDependent(request);});
}

void multipleStateDependent() {
    const std::array history{-.25,5.75,1.,2.};
    delay::StateDependentRequest request;
    request.history=history;
    request.historyRows=2;
    request.dimension=2;
    request.t0=3;
    request.duration=2;
    request.maximumStep=.125;
    const auto first=[](double,std::span<const double> x) {
        return .625+.125*x[0]/(1+x[0]*x[0]);
    };
    const auto second=[](double,std::span<const double> x) {
        return 1.125+.125*x[1]/(1+x[1]*x[1]);
    };
    std::array<delay::BoundedStateLag,2> terms{{{first,.5625,.6875},{second,1.,1.25}}};
    request.lagTerms=terms;
    request.rhs=[&](double t,std::span<const double> x,std::span<const double> past,std::span<double> rate) {
        require(past.size()==4,"The delayed state blocks were not fully packed.");
        const auto a=first(t,x),b=second(t,x);
        rate[0]=1+2*(past[0]-x[0]+a)-.5*(past[2]-x[0]+b);
        rate[1]=-3+.5*(past[1]-x[1]-3*a)+.25*(past[3]-x[1]-3*b);
    };
    const auto result=delay::solveStateDependent(request);
    require(result.lags.size()==result.times.size()*terms.size(),"The lag report needs every lag at every accepted sample.");
    require(result.lagEvaluations==terms.size()*result.evaluations&&
        result.evaluations==1+4*(result.times.size()-1),"Each RK state must evaluate the complete lag set.");
    for(std::size_t i=0;i<result.times.size();++i) {
        const auto elapsed=result.times[i]-request.t0;
        const std::array expected{1+elapsed,2-3*elapsed};
        near(result.values[2*i],expected[0],3e-13,"First coordinate failed the exact affine two-lag solution.");
        near(result.values[2*i+1],expected[1],3e-13,"Second coordinate failed the exact affine two-lag solution.");
        near(result.lags[2*i],first(result.times[i],expected),2e-14,"The first lag is in the wrong report column.");
        near(result.lags[2*i+1],second(result.times[i],expected),2e-14,"The second lag is in the wrong report column.");
    }

    // The second lag is inside the union of both bounds but outside its own.
    terms[1].callback=[](double,std::span<const double>){return .7;};
    expectError(delay::ErrorKind::Input,[&]{delay::solveStateDependent(request);});
    terms[1].callback=second;
    request.maximumStep=.75;
    expectError(delay::ErrorKind::Input,[&]{delay::solveStateDependent(request);});
    request.maximumStep=.125;

    const std::array oversized{terms[0],terms[1],terms[0]};
    request.lagTerms=oversized;
    request.maximumCoordinates=40;
    expectError(delay::ErrorKind::Resource,[&]{delay::solveStateDependent(request);});
    request.maximumCoordinates=2'000'000;
    request.lagTerms=terms;
    request.lag=first;
    expectError(delay::ErrorKind::Input,[&]{delay::solveStateDependent(request);});
    request.lag={};
    std::size_t lagCalls=0;
    terms[0].callback=[&](double t,std::span<const double> x){++lagCalls;return first(t,x);};
    request.cancelled=[&]{return lagCalls>4;};
    expectError(delay::ErrorKind::Cancelled,[&]{delay::solveStateDependent(request);});
}

void alignedHistoryKink() {
    // The first coordinate is a clock. u'=|(.75*t-.75)+.5| has its sole
    // history kink at t=1/3 while the delayed argument remains negative.
    const std::array history{-1.,.5,-.5,0.,0.,.5};
    delay::StateDependentRequest request;
    request.history=history;
    request.historyRows=3;
    request.dimension=2;
    request.t0=3;
    request.duration=.625;
    request.maximumStep=.625;
    request.minimumDelay=.75;
    request.maximumDelay=1;
    request.lag=[](double,std::span<const double> state){return .75+.25*state[0];};
    request.rhs=[](double,std::span<const double>,std::span<const double> past,std::span<double> rate) {
        rate[0]=1;
        rate[1]=past[1];
    };
    const auto fixed=delay::solveStateDependent(request);
    require(fixed.events.empty()&&fixed.times.size()==2&&fixed.breakpoints.size()==1,
        "Default state delay should retain its fixed-grid output.");
    require(std::abs(fixed.values.back()-881./1536)>1e-3,
        "The fixed-step control should cross the derivative kink without a split.");

    request.alignEvents=true;
    request.eventTolerance=1e-11;
    const auto aligned=delay::solveStateDependent(request);
    require(aligned.times.size()==3&&aligned.events.size()==3&&aligned.breakpoints.size()==2,
        "The first history knot should insert exactly one accepted time and ledger row.");
    near(aligned.values.back(),881./1536,1e-12,"An event split should integrate the piecewise-linear rate exactly.");
    near(aligned.events.front(),3+1./3,2e-11,"History-knot event time is incorrect.");
    near(aligned.events[1],1,0,"History event should report its one-based lag index.");
    near(aligned.events[2],2.5,0,"The history event should identify the original history knot.");
    near(aligned.times[1],aligned.events[0],0,"A reported event must be an accepted sample.");
    require(aligned.lagEvaluations==aligned.evaluations&&aligned.evaluations>9,
        "Event trial evaluations must be included in the callback counters.");

    request.maximumSteps=1;
    expectError(delay::ErrorKind::Resource,[&]{delay::solveStateDependent(request);});
    request.maximumSteps=99'999;
    request.maximumWork=1400;
    expectError(delay::ErrorKind::Resource,[&]{delay::solveStateDependent(request);});
    request.maximumWork=100'000'000;
    std::size_t probes=0;
    request.lag=[&](double,std::span<const double> state){++probes;return .75+.25*state[0];};
    request.cancelled=[&]{return probes>6;};
    expectError(delay::ErrorKind::Cancelled,[&]{delay::solveStateDependent(request);});
    request.cancelled={};
    request.eventScanSubsteps=0;
    expectError(delay::ErrorKind::Input,[&]{delay::solveStateDependent(request);});
}

void alignedPropagatedEvents() {
    const std::array history{-1.25,0.};
    const auto shortLag=[](double,std::span<const double> x){return .625+.125*x[0];};
    const auto longLag=[](double,std::span<const double> x){return .9375+.125*x[0];};
    std::array<delay::BoundedStateLag,2> terms{{{shortLag,.625,.875},{longLag,.9375,1.25}}};
    delay::StateDependentRequest request;
    request.history=history;
    request.historyRows=2;
    request.dimension=1;
    request.t0=3;
    request.duration=2;
    request.maximumStep=.375;
    request.lagTerms=terms;
    request.alignEvents=true;
    request.eventTolerance=1e-11;
    request.rhs=[&](double t,std::span<const double> x,std::span<const double> past,std::span<double> y) {
        y[0]=1+2*(past[0]-x[0]+terms[0].callback(t,x))+.5*(past[1]-x[0]+terms[1].callback(t,x));
    };
    const auto result=delay::solveStateDependent(request);
    const std::array expectedTimes{5./7,15./14,75./49,185./98,95./49};
    const std::array expectedSources{0.,0.,5./7,5./7,15./14};
    const std::array expectedLags{1.,2.,1.,2.,1.};
    require(result.events.size()==15&&result.breakpoints.size()==6,"Two lags should propagate five distinct events.");
    for(std::size_t i=0;i<expectedTimes.size();++i) {
        const auto time=result.events[3*i];
        near(time,request.t0+expectedTimes[i],4e-11,"A propagated two-lag event has the wrong time.");
        near(result.events[3*i+1],expectedLags[i],0,"A propagated event has the wrong lag.");
        near(result.events[3*i+2],request.t0+expectedSources[i],4e-11,"A propagated event has the wrong source.");
        const auto onGrid=std::lower_bound(result.times.begin(),result.times.end(),time);
        require(onGrid!=result.times.end()&&*onGrid==time,"A propagated event is absent from the accepted grid.");
        const auto row=static_cast<std::size_t>(onGrid-result.times.begin());
        near(time-result.lags[2*row+static_cast<std::size_t>(expectedLags[i]-1)],
             result.events[3*i+2],4e-11,"A propagated event does not satisfy the delayed-time crossing.");
    }
    near(result.values.back(),2,1e-13,"Event propagation corrupted the affine exact solution.");

    // Exact simultaneous node landings share one step and each keep its own lag identity.
    terms[0]={[](double,std::span<const double>){return .5;},.5,.5};
    terms[1]=terms[0];
    const std::array simultaneousHistory{-.5,0.};
    request.history=simultaneousHistory;
    request.duration=1.25;
    request.maximumStep=.125;
    const auto simultaneous=delay::solveStateDependent(request);
    require(simultaneous.events.size()==12&&simultaneous.breakpoints.size()==3&&simultaneous.times.size()==11,
        "Simultaneous crossings must share a node without losing either lag's event.");
    near(simultaneous.events[0],3.5,0,"The simultaneous event must land at the existing sample.");
    near(simultaneous.events[6],4,0,"A simultaneous event must propagate only once as a source.");
    near(simultaneous.events[1],1,0,"Coincident event rows must keep deterministic lag order.");
    near(simultaneous.events[4],2,0,"Coincident event rows must keep deterministic lag order.");

    request.duration=1.5;
    request.maximumStep=.5;
    const auto firstStep=delay::solveStateDependent(request);
    require(firstStep.times.size()==4&&firstStep.events.size()==18,
        "A retarded argument landing at t0 on the first possible endpoint should share that node.");
    near(firstStep.times[1],firstStep.events[0],0,"The first eligible t0 landing should be retained.");
}

void alignedCloseAcrossPanel() {
    // The two roots straddle a scan-panel boundary, but belong to the
    // same time-tolerance group. The group is a single propagated source.
    constexpr double center=.546875,delta=1./16'777'216;
    constexpr double firstLag=center-delta,secondLag=center+delta;
    const std::array history{-secondLag,0.};
    const std::array<delay::BoundedStateLag,2> terms{{
        {[](double,std::span<const double>){return firstLag;},firstLag,firstLag},
        {[](double,std::span<const double>){return secondLag;},secondLag,secondLag}
    }};
    delay::StateDependentRequest request;
    request.history=history;
    request.historyRows=2;
    request.dimension=1;
    request.duration=1.25;
    request.maximumStep=.125;
    request.lagTerms=terms;
    request.alignEvents=true;
    request.eventTolerance=1e-6;
    request.rhs=[](double,std::span<const double> x,std::span<const double> past,std::span<double> y) {
        y[0]=1+(past[0]-x[0]+firstLag)+(past[1]-x[0]+secondLag);
    };
    const auto result=delay::solveStateDependent(request);
    require(result.times.size()==13&&result.events.size()==12&&result.breakpoints.size()==3,
        "Near-coincident roots on either side of a panel must share one node and propagate once.");
    near(result.events[0],result.events[3],0,"The initial event group must report one accepted sample.");
    near(result.events[6],result.events[9],0,"The propagated group must report one accepted sample.");
    near(result.events[8],result.events[0],0,"The propagated event must retain the group's source time.");
    near(result.values.back(),request.duration,2e-13,"Close event alignment corrupted the exact state.");
    for(std::size_t i=1;i<result.times.size();++i)
        require(result.times[i]-result.times[i-1]>.01,"Close crossing events introduced an artificial tiny step.");
}

void alignedNonmonotone() {
    const std::array history{-.875,0.};
    delay::StateDependentRequest request;
    request.history=history;
    request.historyRows=2;
    request.dimension=1;
    request.duration=.875;
    request.maximumStep=.125;
    request.minimumDelay=.625;
    request.maximumDelay=.875;
    request.alignEvents=true;
    request.lag=[](double t,std::span<const double>){return .75+.125*std::sin(32*t);};
    request.rhs=[&](double t,std::span<const double> x,std::span<const double> past,std::span<double> y) {
        y[0]=1+past[0]-x[0]+request.lag(t,x);
    };
    const auto result=delay::solveStateDependent(request);
    require(result.events.size()==9,"A nonmonotone delayed argument crosses the initial time three times.");
    for(std::size_t i=0;i<result.events.size();i+=3) {
        const auto event=result.events[i];
        near(event-request.lag(event,{}),0,2e-10,"The repeated crossing did not satisfy its source equation.");
        near(result.events[i+2],0,0,"The repeated crossing must retain the same initial source.");
    }
    near(result.values.back(),request.duration,1e-13,"Nonmonotone event alignment corrupted the manufactured solution.");
}

double smoothStateError(double step) {
    constexpr auto lambda=.5;
    const auto lag=[](double,std::span<const double> x) {
        return .75+.125*x[0]/(1+x[0]*x[0]);
    };
    constexpr std::size_t intervals=4096;
    std::vector<double> history(intervals+1);
    for(std::size_t i=0;i<=intervals;++i)
        history[i]=std::exp(-lambda*.8125*static_cast<double>(intervals-i)/intervals);
    delay::StateDependentRequest request;
    request.history=history;
    request.historyRows=history.size();
    request.dimension=1;
    request.duration=2;
    request.minimumDelay=.6875;
    request.maximumDelay=.8125;
    request.maximumStep=step;
    request.lag=lag;
    request.rhs=[&](double t,std::span<const double> now,std::span<const double> old,std::span<double> rate) {
        rate[0]=lambda*std::exp(lambda*lag(t,now))*old[0];
    };
    const auto result=delay::solveStateDependent(request);
    return std::abs(result.values.back()-std::exp(2*lambda));
}

void nonlinearNeutral() {
    const auto exact=[](double t){return 1+t+.25*t*t;};
    const auto derivative=[](double t){return 1+.5*t;};
    const auto soft=[](double value){return value/(1+value*value);};
    const auto softDerivative=[](double value){
        const auto factor=1+value*value;
        return (1-value*value)/(factor*factor);
    };
    std::vector<double> history,slopes;
    for(double time:{-.75,-.5,-.25,0.}) {
        history.push_back(exact(time));
        slopes.push_back(derivative(time));
    }
    const std::array<delay::BoundedStateLag,2> fixed{{
        {[](double,std::span<const double>){return .5;},.5,.5},
        {[](double,std::span<const double>){return .75;},.75,.75}
    }};
    delay::NonlinearNeutralRequest request;
    request.dimension=1;
    request.duration=1.5;
    request.maximumStep=.125;
    request.historyRows=history.size();
    request.history=history;
    request.historyDerivatives=slopes;
    request.lagTerms=fixed;
    request.alignEvents=true;
    request.neutralRhs=[&](double t,std::span<const double> now,std::span<const double> past,
                           std::span<const double> pastDerivative,std::span<double> out) {
        const auto first=pastDerivative[0]-derivative(t-.5);
        const auto second=pastDerivative[1]-derivative(t-.75);
        (void)now;
        const auto displaced=past[0]-exact(t-.5);
        out[0]=derivative(t)+.2*soft(first)+.15*soft(second)+.05*displaced*displaced;
        return .2*std::abs(softDerivative(first))+.15*std::abs(softDerivative(second));
    };
    const auto fixedResult=delay::solveNonlinearNeutral(request);
    near(fixedResult.values.back(),exact(1.5),1e-11,"Nonlinear neutral method of steps missed an exact quadratic.");
    near(fixedResult.derivatives.back(),derivative(1.5),1e-11,"Accepted slope used a predicted instead of accepted stage.");
    near(fixedResult.sampledNeutralGain,.35,1e-12,"Incorrect maximum combined delayed-derivative gain.");
    require(!fixedResult.events.empty()&&fixedResult.lags.size()==2*fixedResult.times.size(),
            "Nonlinear neutral alignment lost lag tracks.");
    request.neutralGainLimit=.3;
    expectError(delay::ErrorKind::Input,[&]{delay::solveNonlinearNeutral(request);});
    request.neutralGainLimit=.95;
    slopes.back()+=.01;
    expectError(delay::ErrorKind::Input,[&]{delay::solveNonlinearNeutral(request);});
    slopes.back()-=.01;

    const auto lag=[](double y){return .75+.125*y/(1+y*y);};
    request.lagTerms={};
    request.minimumDelay=.6875;
    request.maximumDelay=.8125;
    request.lag=[&](double,std::span<const double> state){return lag(state[0]);};
    request.alignEvents=false;
    request.neutralRhs=[&](double t,std::span<const double> now,std::span<const double> past,
                           std::span<const double> pastDerivative,std::span<double> out) {
        const double q=t-lag(exact(t)), rateDifference=pastDerivative[0]-derivative(q);
        out[0]=derivative(t)+.2*soft(rateDifference)+.05*(now[0]-exact(t))*(past[0]-exact(q));
        return .2*std::abs(softDerivative(rateDifference));
    };
    history.clear();
    slopes.clear();
    for(std::size_t i=0;i<9;++i) {
        const auto time=-.8125*(8-i)/8;
        history.push_back(exact(time));
        slopes.push_back(derivative(time));
    }
    request.history=history;
    request.historyRows=history.size();
    request.historyDerivatives=slopes;
    const auto variableResult=delay::solveNonlinearNeutral(request);
    near(variableResult.values.back(),exact(1.5),1e-7,"State-dependent nonlinear neutral trajectory is incorrect.");
    near(variableResult.lags.back(),lag(variableResult.values.back()),1e-15,"State-dependent lag did not use the accepted state.");
    require(variableResult.evaluations==1+4*(variableResult.times.size()-1),"Neutral evaluation accounting changed.");
    request.maximumWork=100;
    expectError(delay::ErrorKind::Resource,[&]{delay::solveNonlinearNeutral(request);});
    request.maximumWork=100'000'000;
    request.cancelled=[] {return true;};
    expectError(delay::ErrorKind::Cancelled,[&]{delay::solveNonlinearNeutral(request);});
}

void nonlinearNeutralOffset() {
    const std::array history{1e10-.15,1e10-.075,1e10};
    const std::array slopes{.3,.3,.3};
    delay::NonlinearNeutralRequest request;
    request.dimension=1;
    request.duration=.625;
    request.maximumStep=.0625;
    request.historyRows=history.size();
    request.history=history;
    request.historyDerivatives=slopes;
    request.minimumDelay=request.maximumDelay=.5;
    request.lag=[](double,std::span<const double>){return .5;};
    request.neutralRhs=[](double,std::span<const double>,std::span<const double>,
                          std::span<const double> derivative,std::span<double> out) {
        out[0]=.3+.2*(derivative[0]-.3);
        return .2;
    };
    const auto result=delay::solveNonlinearNeutral(request);
    for(const auto value:result.derivatives)
        near(value,.3,1e-13,"Differencing quantized states corrupted sampled delayed slopes.");
    near(result.values.back(),1e10+.625*.3,1e-5,"Incorrect accumulated state at a large offset.");
}

double nonlinearNeutralError(std::size_t subdivisions) {
    std::vector<double> history, slopes;
    for(std::size_t i=0;i<=subdivisions;++i) {
        const double time=-.5+.5*i/subdivisions;
        history.push_back(std::exp(time));
        slopes.push_back(history.back());
    }
    delay::NonlinearNeutralRequest request;
    request.dimension=1;
    request.duration=1.5;
    request.maximumStep=.5/subdivisions;
    request.historyRows=history.size();
    request.history=history;
    request.historyDerivatives=slopes;
    request.minimumDelay=request.maximumDelay=.5;
    request.lag=[](double,std::span<const double>){return .5;};
    request.neutralRhs=[](double,std::span<const double> now,std::span<const double> past,
                          std::span<const double> derivative,std::span<double> out) {
        const auto difference=derivative[0]-past[0], scale=1+difference*difference;
        out[0]=now[0]+.25*difference/scale;
        return .25*std::abs(1-difference*difference)/(scale*scale);
    };
    const auto solution=delay::solveNonlinearNeutral(request);
    return std::abs(solution.values.back()-std::exp(1.5));
}

void neutral() {
    const std::array history{0.,.5,1.}, derivatives{1.,1.,1.};
    const std::array current{.75},delayed{-.75},neutral{.25};
    delay::NeutralRequest request;
    request.history=history;
    request.historyRows=history.size();
    request.historyDerivatives=derivatives;
    request.current=current;
    request.delayed=delayed;
    request.neutral=neutral;
    request.dimension=1;
    request.delay=1;
    request.stepsPerDelay=8;
    request.steps=24;
    const auto result=delay::solveNeutral(request);
    near(result.times.back(),3,0,"Neutral duration is wrong.");
    near(result.neutralNorm,.25,0,"Incorrect neutral coefficient diagnostic.");
    near(result.initialDerivativeJump[0],0,0,"A compatible neutral history should give no initial derivative jump.");
    for(std::size_t i=0;i<result.times.size();++i) {
        near(result.values[i],1+result.times[i],6e-14,"Neutral transform failed for an affine exact solution.");
        near(result.derivatives[i],1,6e-14,"Neutral derivative reconstruction failed for an affine exact solution.");
    }
    const auto coarse=exponentialError(8),fine=exponentialError(16);
    require(fine<1e-6&&fine<coarse/4,"Step refinement failed on the analytic exponential neutral solution.");

    const std::array incompatible{1.,1.,1.1};
    request.historyDerivatives=incompatible;
    expectError(delay::ErrorKind::Input,[&]{delay::solveNeutral(request);});
    request.historyDerivatives=derivatives;
    const std::array tooLarge{1.};
    request.neutral=tooLarge;
    expectError(delay::ErrorKind::Input,[&]{delay::solveNeutral(request);});
    request.neutral=neutral;
    request.stepsPerDelay=7;
    expectError(delay::ErrorKind::Input,[&]{delay::solveNeutral(request);});
    request.stepsPerDelay=8;
    request.maximumCoordinates=22;
    expectError(delay::ErrorKind::Resource,[&]{delay::solveNeutral(request);});
}

void stationaryDelayEvents() {
    const std::array history{0.,0.,0.};
    double centre=.1875,offset=0;
    delay::StateDependentRequest request;
    request.dimension=1;
    request.history=history;
    request.historyRows=history.size();
    request.duration=.5;
    request.maximumStep=.5;
    request.minimumDelay=.875;
    request.maximumDelay=2;
    request.alignEvents=true;
    request.eventScanSubsteps=1;
    request.rhs=[](double,std::span<const double>,std::span<const double>,std::span<double> derivative){
        derivative[0]=1;
    };
    request.lag=[&](double t,std::span<const double> state) {
        const double u=state[0]-centre;
        return t+1+u*u+offset;
    };
    const auto plain=delay::solveStateDependent(request);
    require(plain.events.empty()&&plain.eventEvidence.empty()&&plain.eventRateEvaluations==0,
        "The default scan must preserve its passive treatment of unbracketed contacts.");

    request.eventSearch=delay::DelayEventSearch::Stationary;
    expectError(delay::ErrorKind::Input,[&]{delay::solveStateDependent(request);});
    request.lagRate=[&](double,std::span<const double> state,std::span<const double> derivative) {
        return 1+2*(state[0]-centre)*derivative[0];
    };
    request.alignEvents=false;
    expectError(delay::ErrorKind::Input,[&]{delay::solveStateDependent(request);});
    request.alignEvents=true;

    const auto tangent=delay::solveStateDependent(request);
    require(tangent.events.size()==3&&tangent.eventEvidence.size()==3&&tangent.eventRateEvaluations>0,
        "The stationary scan should find one grazing event.");
    near(tangent.events[0],centre,4e-11,"Grazing event time is wrong.");
    near(tangent.events[2],-1,0,"Grazing event did not identify the interior knot.");
    near(tangent.eventEvidence[0],static_cast<double>(delay::DelayEventEvidence::StationaryCandidate),0,
        "A numerical tangency needs contact-candidate evidence.");
    near(tangent.eventEvidence[1],0,1e-13,"Unexpected stationary residual.");
    require(tangent.eventEvidence[2]<5e-11,"Stationary slope bracket is too wide.");
    near(tangent.values.back(),.5,8e-15,"Adding a grazing event changed the manufactured solution.");

    centre=.25;
    offset=-1./256;
    const auto pair=delay::solveStateDependent(request);
    require(pair.events.size()==6&&pair.eventEvidence.size()==6,"Both hidden crossings should be located in order.");
    near(pair.events[0],.1875,4e-11,"First hidden crossing is inaccurate.");
    near(pair.events[3],.3125,4e-11,"Second hidden crossing is inaccurate.");
    near(pair.eventEvidence[0],static_cast<double>(delay::DelayEventEvidence::SignBracket),0,
        "The first sign-changing sub-bracket was not reported.");
    near(pair.eventEvidence[3],static_cast<double>(delay::DelayEventEvidence::SignBracket),0,
        "The second sign-changing sub-bracket was not reported.");
    request.eventContactTolerance=.01;
    require(delay::solveStateDependent(request).events.size()==6,
        "A contact threshold must not turn a detected pair into a third event.");

    offset=1./512;
    request.eventContactTolerance=0;
    const auto miss=delay::solveStateDependent(request);
    require(miss.events.empty()&&miss.eventEvidence.empty(),"A stationary point far from the source is not an event.");
    request.eventContactTolerance=.01;
    const auto candidate=delay::solveStateDependent(request);
    require(candidate.events.size()==3&&candidate.eventEvidence.size()==3,"Explicit tolerance should admit the near contact.");
    near(candidate.eventEvidence[1],offset,1e-13,"Contact evidence needs the nonzero retarded-time residual.");

    request.duration=.517;
    request.maximumStep=.517;
    request.eventContactTolerance=0;
    centre=4./97;
    offset=0;
    const auto nonDyadic=delay::solveStateDependent(request);
    require(nonDyadic.events.size()==3,"Rounding on departure from a grazing contact created a duplicate crossing.");
    near(nonDyadic.events[0],centre,4e-11,"Non-dyadic grazing time is inaccurate.");

    constexpr double futureRoot=.41;
    centre=.2;
    request.eventScanSubsteps=2;
    request.lag=[&](double t,std::span<const double> state) {
        const double u=state[0]-centre;
        return t+1+u*u*(state[0]-futureRoot);
    };
    request.lagRate=[&](double,std::span<const double> state,std::span<const double> derivative) {
        const double u=state[0]-centre;
        return 1+(2*u*(state[0]-futureRoot)+u*u)*derivative[0];
    };
    const auto subsequent=delay::solveStateDependent(request);
    require(subsequent.events.size()==6,"A real crossing of the same source after a contact should still be located.");
    near(subsequent.events[0],centre,4e-11,"The first, isolated contact was missed.");
    near(subsequent.events[3],futureRoot,4e-11,"The later crossing of the same source was missed.");
}

int main() {
    try {
        variable();
        neutral();
        nonlinearNeutral();
        nonlinearNeutralOffset();
        const auto coarseNeutral=nonlinearNeutralError(8),fineNeutral=nonlinearNeutralError(32);
        require(fineNeutral<1e-7&&fineNeutral<coarseNeutral/8,
                "Refining the mesh did not converge on an independent nonlinear neutral solution.");
        stateDependent();
        multipleStateDependent();
        alignedHistoryKink();
        alignedPropagatedEvents();
        alignedCloseAcrossPanel();
        alignedNonmonotone();
        stationaryDelayEvents();
        const auto coarse=smoothStateError(.25),fine=smoothStateError(.125);
        require(fine<2e-6&&fine<coarse/4,
            "Step refinement did not improve the manufactured exponential state-dependent solution.");
    } catch(const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
