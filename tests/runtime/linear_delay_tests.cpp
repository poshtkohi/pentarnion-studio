#include "ode/linear_delay.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {
using namespace penta::ode::delay;

void check(bool condition,const char* message) {
    if (!condition) throw std::runtime_error(message);
}

LinearRequest request(const std::vector<double>& a,const std::vector<double>& b,
                      const std::vector<double>& history,std::size_t n,std::size_t perDelay,
                      std::size_t steps) {
    LinearRequest q;
    q.current=a;
    q.delayed=b;
    q.history=history;
    q.dimension=n;
    q.historyRows=history.size()/n;
    q.stepsPerDelay=perDelay;
    q.steps=steps;
    q.delay=1;
    return q;
}

void knownDelaySolution() {
    const std::vector<double> a{0},b{1},history{1,1};
    const auto coarse=solveLinear(request(a,b,history,1,4,20));
    const auto fine=solveLinear(request(a,b,history,1,8,40));
    check(std::abs(coarse.values[4]-2.0)<2e-14&&std::abs(coarse.values[8]-3.5)<2e-14&&
          std::abs(coarse.values[12]-37.0/6.0)<2e-14,
          "Initial method-of-steps intervals disagree with the analytic polynomial.");
    check(coarse.breakpoints==std::vector<double>({0,1,2,3,4,5})&&
          coarse.initialDerivativeJump==std::vector<double>({1}),
          "Delay-multiple candidates or initial history mismatch were omitted.");
    const double exact=19.175;
    const auto error=std::abs(coarse.values.back()-exact);
    const auto refined=std::abs(fine.values.back()-exact);
    check(refined>0&&error/refined>14&&error/refined<18,
          "Delay refinement did not exhibit fourth-order error decay for the given history.");
    check(fine.times.back()==5&&fine.derivatives.size()==fine.values.size()&&fine.work>coarse.work,
          "Grid shape or deterministic work diagnostics are inconsistent.");
}

void reproducesHistoryKnots() {
    const std::vector<double> a{0},b{1},history{0,2,0};
    auto q=request(a,b,history,1,8,8);
    q.t0=10;
    const auto result=solveLinear(q);
    check(result.breakpoints==std::vector<double>({10,10.5,11})&&
          result.times.back()==11&&result.values[4]==0.5&&result.values.back()==1.0,
          "Piecewise-linear history was not integrated on its aligned grid.");
    check(result.initialDerivativeJump[0]==4.0,
          "The reported right-minus-left derivative does not match the history slope.");
}

void respectsCoordinateOrder() {
    const std::vector<double> a{0,0,0,0}, b{0,1,2,0}, history{1,2,1,2};
    const auto first=solveLinear(request(a,b,history,2,8,8));
    check(first.values[16]==3&&first.values[17]==4&&
          first.derivatives[16]==2&&first.derivatives[17]==2,
          "Delayed matrix action did not respect row-major coordinate order.");
    const std::vector<double> coupled{0,2,0,0}, zero{0,0,0,0};
    const auto ordinary=solveLinear(request(coupled,zero,history,2,8,8));
    check(ordinary.values[16]==5&&ordinary.values[17]==2,
          "A zero delayed coefficient did not reduce to the correct ordinary linear system.");
}

void nonlinearFeedbackAndStageTimes() {
    const std::vector<double> history{1,1};
    NonlinearRequest q;
    q.history=history;
    q.dimension=1;
    q.historyRows=2;
    q.stepsPerDelay=8;
    q.steps=16;
    q.delay=1;
    q.t0=3;
    std::size_t calls=0;
    q.rhs=[&](double time,std::span<const double> present,std::span<const double> delayed,
              std::span<double> value) {
        check(time>=3&&time<=5&&present.size()==1&&delayed.size()==1,"Incorrect sampled delay callback frame.");
        if(calls==1||calls==2)check(time==3.0625,"RK4 callbacks did not use the midpoint time.");
        ++calls;
        value[0]=delayed[0]*delayed[0];
    };
    const auto result=solveNonlinear(q);
    check(calls==65&&result.evaluations==65,"Nonlinear callback evaluation totals are incorrect.");
    check(std::abs(result.values[8]-2.0)<2e-14&&std::abs(result.values.back()-13.0/3.0)<2e-14,
          "Nonlinear delayed square disagrees with the exact first two method-of-steps intervals.");
    check(result.breakpoints==std::vector<double>({3,4,5})&&result.initialDerivativeJump[0]==1,
          "Nonlinear delay history/solution transition diagnostics are incorrect.");
    q.rhs=[](double time,std::span<const double>,std::span<const double>,std::span<double> value) {
        value[0]=2*(time-3);
    };
    check(std::abs(solveNonlinear(q).values.back()-5)<2e-14,
          "The nonlinear delay path did not evaluate a nonautonomous RHS at the right times.");

    const auto rejects=[&](ErrorKind kind) {
        try { (void)solveNonlinear(q); }
        catch(const Error& failure) {return failure.kind==kind;}
        return false;
    };
    q.maximumWork=20;
    check(rejects(ErrorKind::Resource),"The nonlinear grid was created despite a tight work budget.");
    q.maximumWork=1000000;
    q.rhs={};
    check(rejects(ErrorKind::Input),"The nonlinear delay solver accepted a missing evaluator.");
    q.rhs=[](double,std::span<const double>,std::span<const double>,std::span<double> value) {
        value[0]=std::numeric_limits<double>::infinity();
    };
    check(rejects(ErrorKind::Arithmetic),"The nonlinear delay solver accepted an infinite derivative.");
    q.cancelled=[] {return true;};
    check(rejects(ErrorKind::Cancelled),"Nonlinear delay cancellation was not propagated.");
}

void rejectsInvalidOrUnboundedInputs() {
    const std::vector<double> a{0},b{1},history{0,2,0};
    const auto base=request(a,b,history,1,8,8);
    const auto expect=[](const LinearRequest& q,ErrorKind kind) {
        try { (void)solveLinear(q); }
        catch (const Error& error) { return error.kind==kind; }
        return false;
    };
    auto invalid=base;
    invalid.stepsPerDelay=3;
    check(expect(invalid,ErrorKind::Input),"Accepted a step that straddles a history knot.");
    invalid=base;
    invalid.delay=0;
    check(expect(invalid,ErrorKind::Input),"Accepted a zero delay.");
    invalid=base;
    invalid.t0=1.e40;
    check(expect(invalid,ErrorKind::Input),"Accepted a collapsed numerical time grid.");
    invalid=base;
    invalid.maximumCoordinates=3;
    check(expect(invalid,ErrorKind::Resource),"Did not enforce the output coordinate budget.");
    invalid=base;
    invalid.maximumWork=8;
    check(expect(invalid,ErrorKind::Resource),"Did not enforce the fixed-grid work budget.");

    invalid=base;
    std::size_t calls=0,charged=0;
    invalid.cancelled=[&] {return ++calls>4;};
    invalid.charge=[&](std::size_t units) {charged+=units;};
    check(expect(invalid,ErrorKind::Cancelled)&&charged>0,"Did not interrupt a running delay solve.");

    const std::vector<double> wide{std::numeric_limits<double>::max()}, heights{2,2};
    const auto overflow=request(a,wide,heights,1,8,8);
    check(expect(overflow,ErrorKind::Arithmetic),"Accepted a non-finite delayed derivative.");
}
}

int main() {
    try {
        knownDelaySolution();
        reproducesHistoryKnots();
        respectsCoordinateOrder();
        nonlinearFeedbackAndStageTimes();
        rejectsInvalidOrUnboundedInputs();
        std::cout<<"Verified method-of-steps delay integration, order refinement, history knots and native limits.\n";
    } catch (const std::exception& failure) {
        std::cerr<<failure.what()<<'\n';
        return 1;
    }
}

