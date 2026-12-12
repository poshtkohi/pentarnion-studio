#include "ode/ito_refinement.hpp"
#include "ode/ito_system.hpp"

#include <array>
#include <iostream>

namespace {
using namespace penta::ode::ito;

void require(bool condition,const char* problem) {
    if(!condition)throw std::runtime_error(problem);
}


void vectorConstantAndBridge() {
    const std::array initial{0.,0.}, drift{0.,0.}, levels{1.,1.};
    const std::array diffusion{1.,0.,1.,1.}, normals{1.,0.,-1.,1.};
    SystemRequest request;
    request.initial=initial;
    request.constantDrift=drift;
    request.constantDiffusion=diffusion;
    request.eventNormals=normals;
    request.eventLevels=levels;
    request.duration=1;
    request.drivers=2;
    request.fineSteps=16;
    request.paths=4000;
    request.seed=13;
    const auto result=refineSystem(request);
    const auto reflection=std::erfc(1/std::sqrt(2.));
    for (std::size_t event=0;event<2;++event)
        require(std::abs(result.bridgeSummary[2*event]-reflection)<.04&&
                result.eventSummary[7*event+2]<=result.bridgeSummary[2*event],
                "A projected Brownian bridge missed the reflection-principle benchmark.");
    require(std::abs(result.covariance[1]-1)<.12 && std::abs(result.covariance[3]-2)<.14 &&
            result.pairedNorm[0]<1e-14 && result.pairedNorm[1]<1e-14,
            "Additive vector noise lost its known covariance or coupled endpoint.");
    request.paths=1;
    request.firstPath=3;
    const auto resumed=refineSystem(request);
    require(resumed.terminal[2][0]==result.terminal[2][4] &&
            resumed.terminal[2][1]==result.terminal[2][5],
            "A replayed path changed when its index moved within the ensemble.");
}

void systemMilsteinAndGuards() {
    const std::array initial{1.,2.};
    SystemRequest request;
    request.initial=initial;
    request.duration=1;
    request.drivers=2;
    request.paths=2000;
    request.fineSteps=32;
    request.seed=21;
    request.milstein=true;
    request.field=[](std::size_t field,double,std::span<const double> state,
                     std::span<double> value,std::span<double> jacobian) {
        std::fill(value.begin(),value.end(),0.);
        std::fill(jacobian.begin(),jacobian.end(),0.);
        if (field) {
            const auto index=field-1;
            value[index]=.5*state[index];
            if (!jacobian.empty()) jacobian[index*2+index]=.5;
        }
    };
    const auto result=refineSystem(request);
    require(result.pairedNorm[0]>1.6*result.pairedNorm[1] && result.pairedNorm[1]>0 &&
            result.orderAvailable && result.pairedOrder>.67,
            "Commuting Milstein did not improve paired path accuracy under refinement.");
    require(result.bridgeSummary.empty(),"A nonlinear model claimed a constant-coefficient bridge law.");

    request.paths=12;
    request.fineSteps=8;
    request.milstein=false;
    request.stratonovich=true;
    const auto stratonovich=refineSystem(request);
    request.stratonovich=false;
    const auto fields=request.field;
    request.field=[&](std::size_t field,double time,std::span<const double> state,
                      std::span<double> value,std::span<double> jacobian) {
        fields(field,time,state,value,jacobian);
        if (field==0) {
            value[0]=.125*state[0];
            value[1]=.125*state[1];
        }
    };
    const auto ito=refineSystem(request);
    for (std::size_t k=0;k<ito.terminal[2].size();++k)
        require(std::abs(ito.terminal[2][k]-stratonovich.terminal[2][k])<1e-14,
                "Vector Stratonovich drift conversion disagrees with its analytic Itô form.");

    request.milstein=true;
    request.paths=1;
    request.fineSteps=4;
    request.field=[](std::size_t field,double,std::span<const double> state,
                     std::span<double> value,std::span<double> jacobian) {
        std::fill(value.begin(),value.end(),0.);
        std::fill(jacobian.begin(),jacobian.end(),0.);
        if (field==1) value[0]=1;
        if (field==2) {
            value[1]=state[0];
            if (!jacobian.empty()) jacobian[2]=1;
        }
    };
    const auto rejects=[&](ErrorKind kind) {
        try { (void)refineSystem(request); }
        catch (const Error& error) { return error.kind==kind; }
        return false;
    };
    require(rejects(ErrorKind::Arguments),"A noncommuting Milstein system was accepted.");
    request.milstein=false;
    require(!refineSystem(request).terminal[2].empty(),"Euler refused a noncommuting system.");
    request.cancelled=[] {return true;};
    require(rejects(ErrorKind::Cancelled),"Vector stochastic cancellation was ignored.");
}

void analyticCoupling() {
    constexpr std::array drift{0.,.15},diffusion{0.,.45};
    RefinementRequest q;
    q.drift=drift;
    q.diffusion=diffusion;
    q.initial=1;
    q.duration=1;
    q.fineSteps=128;
    q.paths=2048;
    q.seed=609;
    q.threads=1;
    q.method=RefinementMethod::Euler;
    const auto euler=refine(q);
    q.method=RefinementMethod::Milstein;
    const auto milstein=refine(q);
    require(euler.brownianTerminal==milstein.brownianTerminal&&euler.referenceTerminal==milstein.referenceTerminal,
        "Euler and Milstein did not use the same Brownian paths.");
    require(milstein.reference==ReferenceModel::Geometric&&std::abs(milstein.referenceMean-std::exp(.15))<1e-14&&
        std::abs(milstein.summary[4]-milstein.referenceMean)<.06,
        "The analytic geometric mean or sampled finest-grid mean is incorrect.");
    require(euler.strongOrderAvailable&&milstein.strongOrderAvailable&&
        euler.strongOrder>.28&&euler.strongOrder<.75&&milstein.strongOrder>.75&&milstein.strongOrder<1.25,
        "The measured Euler/Milstein strong refinement rates did not match the benchmark.");
    require(milstein.referenceErrors[0]>milstein.referenceErrors[3]&&
        milstein.referenceErrors[3]>milstein.referenceErrors[6]&&milstein.referenceErrors[6]<euler.referenceErrors[6],
        "The paired analytic errors did not improve with mesh or scheme refinement.");
    require(std::abs(milstein.referenceTerminal[0]-std::exp(.15-.45*.45/2+.45*milstein.brownianTerminal[0]))<2e-15,
        "The path reference does not agree with the exact geometric terminal formula.");

    q.threads=4;
    const auto parallel=refine(q);
    require(parallel.terminals==milstein.terminals&&parallel.paired==milstein.paired&&
        parallel.summary==milstein.summary&&parallel.referenceErrors==milstein.referenceErrors&&
        parallel.brownianTerminal==milstein.brownianTerminal,
        "Worker count changed samples or deterministic summary reductions.");
    q.firstPath=10;
    q.paths=23;
    const auto resumed=refine(q);
    require(std::equal(resumed.terminals.begin(),resumed.terminals.end(),parallel.terminals.begin()+27)&&
        std::equal(resumed.brownianTerminal.begin(),resumed.brownianTerminal.end(),parallel.brownianTerminal.begin()+9),
        "An independently resumed path slice disagrees with the original ensemble.");
}

void stratonovichConversion() {
    constexpr std::array<double,2> rawDrift{0,.125},effective{0,.25},diffusion{0,.5};
    RefinementRequest q;
    q.drift=rawDrift;
    q.diffusion=diffusion;
    q.initial=1;
    q.duration=1;
    q.fineSteps=64;
    q.paths=128;
    q.seed=1703;
    q.threads=1;
    q.interpretation=StochasticInterpretation::Stratonovich;
    for(const auto method:{RefinementMethod::Euler,RefinementMethod::Milstein}) {
        q.method=method;
        q.drift=rawDrift;
        q.interpretation=StochasticInterpretation::Stratonovich;
        const auto strato=refine(q);
        q.drift=effective;
        q.interpretation=StochasticInterpretation::Ito;
        const auto ito=refine(q);
        require(strato.itoDrift==std::vector<double>{0,.25}&&strato.terminals==ito.terminals&&
            strato.paired==ito.paired&&strato.brownianTerminal==ito.brownianTerminal&&
            strato.referenceTerminal==ito.referenceTerminal,
            "The Stratonovich and equivalent Itô formulations did not agree pathwise.");
        require(std::abs(strato.referenceMean-std::exp(.25))<1e-14&&
            std::abs(strato.referenceTerminal[0]-std::exp(.125+.5*strato.brownianTerminal[0]))<1e-14,
            "A Stratonovich geometric reference used the wrong mean or stochastic exponential.");
    }

    constexpr std::array<double,7> highDegree{0,0,0,0,0,0,.125};
    constexpr std::array<double,3> withCross{.25,0,.125};
    constexpr std::array<double,4> cancellation{0,-.03125,0,-.015625};
    q.interpretation=StochasticInterpretation::Stratonovich;
    q.drift=cancellation;
    q.diffusion=withCross;
    q.initial=.125;
    q.duration=.125;
    q.fineSteps=4;
    q.paths=8;
    require(refine(q).itoDrift==std::vector<double>{0},
        "The drift adjustment did not cancel the exact linear and cubic cross terms.");
    constexpr std::array<double,1> zero{0};
    q.drift=zero;
    q.diffusion=highDegree;
    const auto high=refine(q);
    require(high.itoDrift.size()==12&&high.itoDrift[11]==3./64,
        "A degree-six diffusion lost the induced eleventh-degree drift.");

    constexpr std::array<double,2> excessive{0,1e200};
    q.diffusion=excessive;
    bool rejected=false;
    try {(void)refine(q);}
    catch(const Error& error){rejected=error.kind==ErrorKind::Arithmetic;}
    require(rejected,"An unrepresentable corrected drift was silently accepted.");
}

void singleStepAndGuards() {
    constexpr std::array drift{.25};
    constexpr std::array diffusion{.25,.25,.125};
    RefinementRequest q;
    q.drift=drift;
    q.diffusion=diffusion;
    q.initial=.5;
    q.duration=.125;
    q.paths=1;
    q.fineSteps=4;
    q.seed=1;
    q.threads=1;
    std::size_t charged=0;
    q.charge=[&](std::size_t work){charged+=work;};
    const auto nonlinear=refine(q);
    const auto w=nonlinear.brownianTerminal[0];
    const double sigma=.25+.25*.5+.125*.25,derivative=.25+2*.125*.5;
    const auto coarse=.5+.25*.125+sigma*w+.5*sigma*derivative*(w*w-.125);
    require(nonlinear.reference==ReferenceModel::None&&nonlinear.referenceErrors.empty()&&
        std::abs(nonlinear.terminals[0]-coarse)<2e-15&&charged==nonlinear.work&&nonlinear.updates==7,
        "The nonlinear coarse Milstein step or work accounting is incorrect.");

    constexpr std::array additive{-.5};
    q.diffusion=additive;
    const auto constant=refine(q);
    require(constant.reference==ReferenceModel::Constant&&std::abs(constant.paired[0])<1e-15&&
        std::abs(constant.paired[3])<1e-15&&constant.referenceErrors[6]<1e-15,
        "The coupled constant-coefficient limit did not share its increments across grids.");
    const auto rejects=[&](ErrorKind kind) {
        try{(void)refine(q);}
        catch(const Error& error){return error.kind==kind;}
        return false;
    };
    q.fineSteps=6;
    require(rejects(ErrorKind::Arguments),"A grid without dyadic alignment was accepted.");
    q.fineSteps=4;
    q.maximumWork=1;
    require(rejects(ErrorKind::Resource),"The numerical work budget was ignored.");
    q.cancellation=std::make_shared<std::atomic_bool>(true);
    require(rejects(ErrorKind::Cancelled),"Cancellation was ignored.");
}
}

int main() {
    try {
        analyticCoupling();
        vectorConstantAndBridge();
        systemMilsteinAndGuards();
        singleStepAndGuards();
        stratonovichConversion();
        std::cout<<"Coupled Ito terminal refinement and path replay passed.\n";
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
