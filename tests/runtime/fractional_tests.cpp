#include "ode/fractional.hpp"

#include <boost/multiprecision/cpp_dec_float.hpp>
#include <cmath>
#include <iostream>

namespace {
using namespace penta::ode::fractional;
using High=boost::multiprecision::cpp_dec_float_100;
void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

void stableWeights() {
    const auto close=[](long double actual,const High& expected) {
        return actual>0 && abs((High(actual)-expected)/expected)<High("1e-14");
    };
    for(long double a:{.01L,.1L,.5L,.9L,.999999L}) {
        const High alpha(a);
        for(std::size_t i:{1,2,10,1000,100000}) {
            const High k(i),one(1);
            check(close(predictorWeight(a,i),pow(k+one,alpha)-pow(k,alpha)),
                  "Stable predictor weights disagreed with independent high precision.");
            check(close(interiorWeight(a,i),pow(k+one,alpha+one)+pow(k-one,alpha+one)-2*pow(k,alpha+one)),
                  "Stable corrector weights disagreed with independent high precision.");
            check(close(initialWeight(a,i),pow(k,alpha+one)-(k-alpha)*pow(k+one,alpha)),
                  "The changing initial endpoint weight lost accuracy.");
        }
        constexpr std::size_t n=400;
        long double predictor=0,constant=initialWeight(a,n)+1,linear=n+1;
        for(std::size_t j=0;j<=n;++j) {
            predictor+=predictorWeight(a,n-j);
            if(j) {
                const auto weight=interiorWeight(a,n-j+1);
                constant+=weight;
                linear+=j*weight;
            }
        }
        check(std::abs(predictor/std::pow(n+1.L,a)-1)<2e-14L &&
              std::abs(constant/((a+1)*std::pow(n+1.L,a))-1)<2e-14L &&
              std::abs(linear/std::pow(n+1.L,a+1)-1)<2e-14L,
              "The constant/linear product-integration moments did not normalize.");
    }
    check(parseOrder("1/2")==.5 && parseOrder("1.000e0")==1,"Exact order parsing failed.");
    const auto fails=[](const char* value) {
        try {(void)parseOrder(value);}
        catch(const Error& error){return error.kind==ErrorKind::Input;}
        return false;
    };
    check(fails("0.99999999999999999999")&&fails("0")&&fails("3/2")&&fails("1/0"),
          "An invalid or rounded-to-one fractional order was accepted.");
}

void verifyReferences() {
    Settings settings;
    settings.lower=2;
    settings.step=1./64;
    const std::vector<double> initial{3};
    const auto integrate=[&](const Field& field) { return solve(settings,field,initial,64); };
    auto constant=integrate([](double,std::span<const double>,auto rhs,auto){rhs[0]=2;});
    check(constant.status=="completed"&&std::abs(constant.history.values.back()-3-2/std::tgamma(1.5))<2e-14,
          "Nonzero constant forcing at a positive lower terminal was inaccurate.");
    settings.method=Method::Implicit;
    auto linear=integrate([](double time,std::span<const double>,auto rhs,auto jac) {
        rhs[0]=time-2;
        if(!jac.empty())jac[0]=0;
    });
    check(linear.status=="completed"&&std::abs(linear.history.values.back()-3-1/std::tgamma(2.5))<3e-14 &&
          linear.jacobianCalls>0,"Implicit product integration did not integrate a linear forcing.");
    settings.lower=0;
    settings.method=Method::Pece;
    for(double sign:{-1,1}) {
        const Field field=[sign](double,auto state,auto rhs,auto){rhs[0]=sign*state[0];};
        const double reference=std::exp(1.)*std::erfc(-sign);
        const auto error=[&](std::size_t steps) {
            settings.step=1./static_cast<double>(steps);
            const auto result=solve(settings,field,std::vector<double>{1},steps);
            check(result.status=="completed","Half-order relaxation or growth failed to complete.");
            return std::abs(result.history.values.back()-reference);
        };
        const double coarse=error(1024),fine=error(2048);
        check(fine<1e-4&&fine<0.5*coarse,
              "Refinement did not approach the independent half-order erfc reference.");
    }
    settings.alpha=1;
    settings.step=1./64;
    auto ordinary=solve(settings,[](double,auto state,auto rhs,auto){rhs[0]=-state[0];},std::vector<double>{1},64);
    check(ordinary.status=="completed" && std::abs(ordinary.history.values.back()-std::exp(-1.))<1e-8,
          "The exact unit-order path missed the ordinary RK4 benchmark.");
}

void memoryAndFailure() {
    Settings settings;
    settings.step=1./64;
    std::vector<double> initial{1};
    const Field field=[](double,auto state,auto rhs,auto jac) {
        rhs[0]=-state[0];
        if(!jac.empty())jac[0]=-1;
    };
    auto whole=solve(settings,field,initial,64);
    auto split=solve(settings,field,initial,31);
    auto resumed=solve(settings,field,initial,64,std::move(split.history));
    check(whole.history.values==resumed.history.values&&whole.history.rhs==resumed.history.rhs,
          "Resuming the exact uniform history changed the result.");
    const std::vector<double> time{settings.step/2,settings.step};
    auto samples=sample(settings,whole.history,time,1);
    check(samples.interpolated&&samples.values[0]==std::lerp(whole.history.values[0],whole.history.values[1],.5),
          "Off-grid sampling did not use the declared linear state interpolant.");
    settings.method=Method::Implicit;
    settings.step=1;
    const Field sqrtField=[](double t,auto y,auto rhs,auto jac) {
        if(t==0) {rhs[0]=-2.6;return;}
        if(y[0]<=0)throw MathDomain("Positive square-root trial required.");
        rhs[0]=-std::sqrt(y[0]);
        if(!jac.empty())jac[0]=-.5/std::sqrt(y[0]);
    };
    const auto recovered=solve(settings,sqrtField,initial,1);
    check(recovered.status=="completed"&&recovered.rejectedTrials>=2 &&
          recovered.history.values.back()>0&&recovered.residual<=1,
          "Newton did not recover from a negative domain trial by damping.");
    settings.maxNonlinear=1;
    const auto limited=solve(settings,sqrtField,initial,1);
    check(limited.status=="nonlinear_iteration_limit"&&limited.history.rows()==1,
          "A nonlinear iteration limit incorrectly produced a completed result.");
    bool host=false;
    try {(void)solve(settings,[](double t,auto,auto rhs,auto) {
        if(t>0)throw std::logic_error("host quota");
        rhs[0]=0;
    },initial,1);}
    catch(const std::logic_error&){host=true;}
    check(host,"A non-mathematical host exception was swallowed.");
    settings.cancelled=[] {return true;};
    bool cancelled=false;
    try {(void)solve(settings,field,initial,1);}
    catch(const Error& error){cancelled=error.kind==ErrorKind::Cancelled;}
    check(cancelled,"A cancellation did not escape fractional history propagation.");
}
}

int main() {
    try {
        stableWeights();
        verifyReferences();
        memoryAndFailure();
        std::cout<<"Stable Caputo weights, independent trajectories, damping and replay passed.\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
