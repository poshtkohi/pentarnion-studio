#include "penta/expression.hpp"

#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <numbers>
#include <stdexcept>

namespace {
using penta::mp::Expression;
using One = std::array<double,1>;
int checks = 0;

void check(bool ok, const std::string& what) {
    if (!ok) throw std::runtime_error(what);
    ++checks;
}
void near(double x, double y, double tol=1e-12) {
    check(std::abs(x-y) <= tol*(1+std::abs(y)),
          "Expected " + std::to_string(y) + ", got " + std::to_string(x));
}
template<class Error>
void rejects(const auto& operation) {
    try { operation(); }
    catch (const Error& e) {
        check(*e.what() != '\0',"Missing error description");
        return;
    }
    throw std::runtime_error("Unexpectedly accepted expression or arguments");
}

void basics() {
    near(Expression(" -2^2 + 3 * (2^-1 + .5) + 2^3^2 ",{}).evaluate({}),511);
    near(Expression("1.e+2 / 2 / 5 - 4 - 1.2E-1",{}).evaluate({}),5.88);
    near(Expression("sin(pi/2)+cos(pi) - -3 + +1",{}).evaluate({}),4);

    std::string source = "sigma * (V_x^2 + V_y^2) / (1 + alpha*(T-300))";
    std::vector<std::string> symbols{"T","V","V_x","V_y","sigma","alpha"};
    const Expression joule(source,symbols);
    source.clear();
    symbols.clear();
    const auto copy = joule;
    check(copy.uses(0) && !copy.uses(1) && copy.uses(5),"Symbol dependencies");
    std::array<double,6> data{310,1,3,-4,8,.1};
    std::array<double,6> gradient{9,9,9,9,9,9};
    const std::array<double,6> expected{-5,0,24,-32,12.5,-500};
    near(copy.evaluate(data,gradient),100);
    near(joule.evaluate(data),100);
    for (std::size_t j=0; j<expected.size(); ++j) near(gradient[j],expected[j]);
    data[0] = 300;
    near(copy.evaluate(data),200);
    near(copy.evaluate(data,data),200);
    near(data[0],-20);
    near(data[1],0);
    near(data[5],0);
    One d{4};
    near(Expression("sqrt(0)+3",{"unused"}).evaluate(One{5},d),3);
    near(d[0],0);
    check(Expression("x-x",{"x"}).uses(0),"Dependencies must be structural");
}

void powers() {
    One d;
    near(Expression("x^3",{"x"}).evaluate(One{-2},d),-8);
    near(d[0],12);
    near(Expression("pow(x,-2)",{"x"}).evaluate(One{-2},d),.25);
    near(d[0],.25);
    near(Expression("x^0+x^1+x^2",{"x"}).evaluate(One{0},d),1);
    near(d[0],1);
    near(Expression("x^2",{"x"}).evaluate(One{1e-200},d),0);
    near(d[0]/1e-200,2);
    near(Expression("0^x",{"x"}).evaluate(One{3},d),0);
    near(d[0],0);
    near(Expression("x^x",{"x"}).evaluate(One{2},d),4);
    near(d[0],4*(1+std::log(2.)));
    std::array<double,2> g;
    const Expression p("x^y",{"x","y"});
    near(p.evaluate(std::array{4.,1.5},g),8);
    near(g[0],3);
    near(g[1],8*std::log(4.));
    near(p.evaluate(std::array{-2.,3.}),-8);
    rejects<std::domain_error>([&]{p.evaluate(std::array{-2.,3.},g);});
}

void activeRange() {
    const Expression root("sqrt(x)+u",{"x","u"});
    std::array<double,2> d{10,10};
    const std::array point{0.,3.};
    near(root.evaluate(point,d,1,2),3);
    check(d == std::array{0.,1.},"Passive coordinate or active field derivative incorrect");
    rejects<std::domain_error>([&]{root.evaluate(point,d,0,1);});
    check(d == std::array{0.,1.},"Failed range evaluation changed its output");
    near(root.evaluate(point,d,2,2),3);
    check(d == std::array{0.,0.},"Empty range left a stale gradient");
    near(root.evaluate(point,{},0,1),3);
    rejects<std::domain_error>([&]{root.evaluate(std::array{-1.,3.},d,1,2);});
    rejects<std::invalid_argument>([&]{root.evaluate(point,d,2,1);});
    rejects<std::invalid_argument>([&]{root.evaluate(point,{},0,3);});
    rejects<std::invalid_argument>([&]{root.evaluate(point,std::span(d).first(1),1,2);});

    const Expression power("u^p",{"p","u"});
    near(power.evaluate(std::array{3.,-2.},d,1,2),-8);
    check(d == std::array{0.,12.},"Passive integer exponent");
    rejects<std::domain_error>([&]{power.evaluate(std::array{3.,-2.},d,0,1);});
    near(power.evaluate(std::array{.5,0.},d,0,1),0);
    check(d == std::array{0.,0.},"Passive zero base");

    // Symbols appear in a different order from the table and include gaps.
    const Expression flux("k*v + u*v + x",{"x","u","unused","v","k"});
    const std::array data{1.,2.,3.,4.,5.};
    std::array<double,5> gradient;
    near(flux.evaluate(data,gradient,1,4),29);
    check(gradient == std::array{0.,4.,0.,7.,0.},"Wrong columns in sparse active range");
    near(flux.evaluate(data,gradient,2,3),29);
    check(gradient == std::array<double,5>{},"Unused range left stale derivatives");
    near(flux.evaluate(data,gradient),29);
    check(gradient == std::array{1.,4.,0.,7.,4.},"Full gradient after partial evaluations");
}

void functions() {
    const std::string_view formulas[] = {
        "sin(x)-cos(y)+tan(x*y)", "asin(x)+acos(y)+atan(x/y)",
        "sinh(x)+cosh(y)-tanh(x*y)", "asinh(x)+acosh(1+y)-atanh(x-y)",
        "exp(x)+expm1(y)+log(x)+ln(y)", "log1p(x)+log10(y)+log2(x*y)",
        "sqrt(y)+cbrt(-x)", "erf(x)-erfc(y)", "hypot(x,y)+atan2(y,x)",
        "(x^y+2)^(sin(y)*x)/(x*y+1)"
    };
    for (auto formula : formulas) {
        const Expression expression(formula,{"x","y"});
        const auto values = std::array{.33,.65};
        std::array<double,2> d;
        near(expression.evaluate(values,d),expression.evaluate(values));
        for (std::size_t i=0; i<2; ++i) {
            constexpr double h = 1e-6;
            auto lo = values, hi = values;
            lo[i] -= h;
            hi[i] += h;
            near(d[i],(expression.evaluate(hi)-expression.evaluate(lo))/(2*h),1e-8);
        }
    }
    One d;
    near(Expression("tanh(x)",{"x"}).evaluate(One{30},d),1);
    near(d[0]/std::exp(-60.),4);
    near(Expression("log1p(expm1(x))",{"x"}).evaluate(One{1e-12},d)/1e-12,1);
    near(d[0],1);
}

void invalid() {
    for (auto text : {"","()","T +","2T","1 2","1e+","1e999","1.2.3","x","0x12","x=2",
                      "exp(T","(T))","T(T)","cos","sqrt()","log(T,T)","hypot(T)","pi()",
                      "T;print(3)","eval(T)","T[0]","T.x","T?1:0","T**3"})
        rejects<std::invalid_argument>([&]{Expression e(text,{"T"});});
    for (auto name : {"","T","pi","sin","1x","a-b","y.z","V x"})
        rejects<std::invalid_argument>([&]{Expression e("T",{"T",name});});

    const Expression root("sqrt(x)",{"x"});
    One d{123};
    near(root.evaluate(One{0}),0);
    rejects<std::domain_error>([&]{root.evaluate(One{0},d);});
    rejects<std::domain_error>([&]{root.evaluate(One{std::numeric_limits<double>::infinity()});});
    rejects<std::invalid_argument>([&]{root.evaluate({});});
    std::array<double,2> wrong{};
    rejects<std::invalid_argument>([&]{root.evaluate(One{1},wrong);});
    rejects<std::out_of_range>([&]{root.uses(1);});
    for (auto text : {"1/0","0^-2","(-1)^0.5","exp(1000)","log(0)","log1p(-1)","atanh(1)",
                      "atan2(0,0)","acos(2)","acosh(0)","sqrt(-1)","1e200*1e200"})
        rejects<std::domain_error>([&]{Expression(text,{}).evaluate({});});
    for (auto text : {"cbrt(x)","x^0.5","acos(1+x)","atan2(x,-1)","hypot(x,x)","1e308*x*2"})
        rejects<std::domain_error>([&]{Expression(text,{"x"}).evaluate(One{0},d);});
    near(d[0],123);
}

void limits() {
    std::vector<std::string> names;
    std::string text;
    for (int j=0; j<128; ++j) {
        names.push_back("v_"+std::to_string(j));
        if (j) text += '+';
        text += names.back();
    }
    std::vector<double> x(128,2), d(128,-1);
    near(Expression(text,names).evaluate(x,d),256);
    for (double partial : d) check(partial == 1,"Gradient truncated");
    names.push_back("too_many");
    rejects<std::invalid_argument>([&]{Expression e(text,names);});
    rejects<std::invalid_argument>([]{Expression e("1",{std::string(65,'a')});});
    rejects<std::invalid_argument>([]{Expression e(std::string(4097,'1'),{});});
    rejects<std::invalid_argument>([]{Expression e(std::string(65,'-')+"1",{});});
    std::string sum = "1";
    for (int i=0; i<512; ++i) sum += "+1";
    rejects<std::invalid_argument>([&]{Expression e(sum,{});});
    std::string powers = "1";
    for (int i=0; i<64; ++i) powers += "^1";
    rejects<std::invalid_argument>([&]{Expression e(powers,{});});
}
} // namespace

int main() {
    try {
        basics();
        powers();
        activeRange();
        functions();
        invalid();
        limits();
        std::cout << checks << " expression checks passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
