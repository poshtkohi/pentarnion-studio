#include "algebra/elementary.hpp"
#include "algebra/elementary_capabilities.hpp"
#include "algebra/universal.hpp"
#include <array>
#include <cmath>
#include <complex>
#include <iostream>
#include <stdexcept>

using namespace penta::algebra;
namespace {
int checks=0;
void require(bool ok,const char* message) { ++checks;if(!ok)throw std::runtime_error(message); }
void near(const Pentarnion& actual,const Coefficients& expected,double tolerance=2e-12) {
    for(std::size_t n=0;n<5;++n) {
        require(std::abs(actual.coefficients()[n]-expected[n])<=tolerance*(1+std::abs(expected[n])),"Elementary coefficient mismatch");
    }
}
using Operation=Pentarnion(*)(const Pentarnion&);
const std::array<Operation,5> functions{sine,cosine,exponential,hyperbolicSine,hyperbolicCosine};
std::complex<double> reference(std::complex<double> z,std::size_t n) {
    switch(n) {
    case 0:return std::sin(z);case 1:return std::cos(z);case 2:return std::exp(z);
    case 3:return std::sinh(z);default:return std::cosh(z);
    }
}
void sliceTrigonometry() {
    using Complex = std::complex<double>;
    struct Check {
        const char* name;
        Complex (*reference)(const Complex&);
    };
    constexpr std::array referenceCases{
        Check{"sin", [](const Complex& z) { return std::sin(z); }},
        Check{"cos", [](const Complex& z) { return std::cos(z); }},
        Check{"sinh", [](const Complex& z) { return std::sinh(z); }},
        Check{"cosh", [](const Complex& z) { return std::cosh(z); }},
        Check{"tan", [](const Complex& z) { return std::tan(z); }},
        Check{"tanh", [](const Complex& z) { return std::tanh(z); }},
        Check{"asin", [](const Complex& z) { return std::asin(z); }},
        Check{"acos", [](const Complex& z) { return std::acos(z); }},
        Check{"atan", [](const Complex& z) { return std::atan(z); }},
        Check{"asinh", [](const Complex& z) { return std::asinh(z); }},
        Check{"acosh", [](const Complex& z) { return std::acosh(z); }},
        Check{"atanh", [](const Complex& z) { return std::atanh(z); }},
        Check{"sec", [](const Complex& z) { return 1.0 / std::cos(z); }},
        Check{"csc", [](const Complex& z) { return 1.0 / std::sin(z); }},
        Check{"cot", [](const Complex& z) { return 1.0 / std::tan(z); }},
        Check{"sech", [](const Complex& z) { return 1.0 / std::cosh(z); }},
        Check{"csch", [](const Complex& z) { return 1.0 / std::sinh(z); }},
        Check{"coth", [](const Complex& z) { return 1.0 / std::tanh(z); }},
        Check{"acot", [](const Complex& z) { return std::atan(1.0 / z); }},
        Check{"asec", [](const Complex& z) { return std::acos(1.0 / z); }},
        Check{"acsc", [](const Complex& z) { return std::asin(1.0 / z); }},
        Check{"asech", [](const Complex& z) {
            // The reciprocal reverses the side of the real-axis branch cut.
            // Evaluate this boundary analytically: some standard libraries
            // discard the signed zero in complex acosh on the cut.
            if (z.imag() == 0.0) {
                const double x=1.0/z.real(), side=-z.imag();
                if (x>=1.0) return Complex{std::acosh(x),std::copysign(0.0,side)};
                if (x>=-1.0) return Complex{0.0,std::copysign(std::acos(x),side)};
                return Complex{std::acosh(-x),std::copysign(std::acos(-1.0),side)};
            }
            return std::acosh(1.0 / z);
        }},
        Check{"acsch", [](const Complex& z) { return std::asinh(1.0 / z); }},
        Check{"acoth", [](const Complex& z) { return std::atanh(1.0 / z); }}
    };
    static_assert(referenceCases.size() == 24);
    for (const auto& check : referenceCases) {
        for (const auto z : {Complex{0.4, 0.9}, Complex{-0.8, -0.6}, Complex{2.0, 0.0}}) {
            const auto expected = check.reference(z);
            const auto actual = scalar_math::evaluateComplex(check.name, z);
            require(std::abs(actual - expected) <= 2e-12 * (1 + std::abs(expected)), check.name);
        }
    }
    // Both signed sides of the reciprocal-acosh cut are mathematical limits.
    // Check the sign as well as magnitude independently of std::acosh(complex).
    for (const double x : {2.0,-2.0,-0.5}) {
        const double inverse=1.0/x;
        const double referenceAngle=inverse>=-1.0?std::acos(inverse):std::acos(-1.0);
        const double referenceReal=inverse>=-1.0?0.0:std::acosh(-inverse);
        const auto upper=scalar_math::evaluateComplex("asech",Complex{x,0.0});
        const auto lower=scalar_math::evaluateComplex("asech",Complex{x,-0.0});
        require(std::abs(upper.real()-referenceReal)<=2e-12 &&
                std::abs(upper.imag()+referenceAngle)<=2e-12 && std::signbit(upper.imag()),
                "Inverse hyperbolic secant lost the upper-side signed reciprocal branch");
        require(std::abs(lower.real()-referenceReal)<=2e-12 &&
                std::abs(lower.imag()-referenceAngle)<=2e-12 && !std::signbit(lower.imag()),
                "Inverse hyperbolic secant lost the lower-side signed reciprocal branch");
    }

    namespace u = penta::algebra::universal;
    const std::vector<double> fullDirection{0.4, -0.3, 0.6, 0.4, -0.5, 0.2, -0.7, 0.1};
    for (const auto preset : {"quaternion", "octonion"}) {
        const auto algebra = u::builtin(preset);
        auto coordinates = fullDirection;
        coordinates.resize(algebra->dimension());
        const u::Element value(algebra, coordinates);
        double radius = 0;
        for (std::size_t i = 1; i < coordinates.size(); ++i)
            radius = std::hypot(radius, coordinates[i]);
        for (const auto& check : referenceCases) {
            const auto expected = check.reference({coordinates[0], radius});
            require(elementary::supportsUniversal(preset, check.name), "Missing slice function capability");
            const auto actual = u::trigonometric(value, check.name);
            require(actual.definition() == algebra, "Slice function lost its algebra definition");
            require(std::abs(actual.coefficients().front() - expected.real()) <=
                    2e-12 * (1 + std::abs(expected.real())), check.name);
            for (std::size_t i = 1; i < coordinates.size(); ++i) {
                const double expectedCoordinate = expected.imag() * coordinates[i] / radius;
                require(std::abs(actual.coefficients()[i] - expectedCoordinate) <=
                        2e-12 * (1 + std::abs(expectedCoordinate)), check.name);
            }
        }

        // Values on opposite sides of an inverse cut use their supplied pure
        // direction, including a direction outside the quaternion subalgebra.
        const auto direction = algebra->dimension() - 1;
        for (const double signedDistance : {-1e-7, 1e-7}) {
            std::vector<double> acrossCut(algebra->dimension());
            acrossCut.front() = 2.0;
            acrossCut[direction] = signedDistance;
            const auto actual=u::trigonometric(u::Element(algebra, acrossCut), "acos");
            const auto expected=std::acos(Complex{acrossCut.front(), signedDistance});
            require(std::abs(actual.coefficients()[0] - expected.real()) <= 2e-12,
                    "Wrong real part near the inverse cosine cut");
            require(std::abs(actual.coefficients()[direction] - expected.imag()) <= 2e-12,
                    "Inverse cosine selected the wrong pure direction");
            for (std::size_t i = 1; i < direction; ++i)
                require(actual.coefficients()[i] == 0, "Inverse cosine introduced an unrelated pure direction");
        }

        const auto acotZero = u::trigonometric(u::Element::scalar(algebra, 0), "acot");
        require(acotZero.coefficients().front() == std::acos(0.0), "Inverse cotangent at zero changed branches");
        for (std::size_t i = 1; i < algebra->dimension(); ++i)
            require(acotZero.coefficients()[i] == 0, "A real result acquired a pure direction");
    }

    for (double gamma : {0.0, 0.37, 1.0}) {
        const Context context(gamma);
        const Coefficients coefficients{0.4,-0.3,0.6,0.4,-0.5};
        const Pentarnion q(context, coefficients);
        const double r = std::hypot(std::hypot(coefficients[1],coefficients[2]),
                                    std::hypot(coefficients[3],coefficients[4]));
        for (const auto& check : referenceCases) {
            const auto expected = check.reference({coefficients[0], r});
            Coefficients result{expected.real()};
            for (std::size_t i = 1; i < result.size(); ++i)
                result[i] = expected.imag() * coefficients[i] / r;
            const auto actual = trigonometric(q, check.name);
            near(actual, result);
            require(actual.context().gamma() == gamma, "Slice function lost gamma");
        }
        near(trigonometric(trigonometric(q, "acot"), "cot"), coefficients);
        near(trigonometric(Pentarnion::scalar(context, 0), "acot"), {std::acos(0.0),0,0,0,0});
        near(trigonometric(Pentarnion(context,{0,10000,0,0,0}), "tan"), {0,1,0,0,0});
        near(trigonometric(Pentarnion(context,{10000,0.2,0,0,0}), "tanh"), {1,0,0,0,0});
        bool realBranchRejected = false;
        try {(void)trigonometric(Pentarnion::scalar(context, 0.5), "acosh");}
        catch (const AlgebraError& error) {
            realBranchRejected = error.code == "R3011" && std::string_view(error.what()).find("direction") != std::string_view::npos;
        }
        require(realBranchRejected, "Real-axis inverse was assigned an arbitrary pure direction");
        bool poleRejected = false;
        try {(void)trigonometric(Pentarnion::scalar(context, 0), "csc");}
        catch (const AlgebraError& error) {
            poleRejected = error.code == "R3011" &&
                std::string_view(error.what()).find("direction") == std::string_view::npos;
        }
        require(poleRejected, "Cosecant at zero did not reject its pole");
    }
}

void sliceTrigonometryDomains() {
    namespace u = penta::algebra::universal;
    const auto expectUniversalError = [](const u::Element& input, const char* function,
                                        std::string_view code, bool needsDirection = false) {
        bool rejected = false;
        try { (void)u::trigonometric(input, function); }
        catch (const u::Error& error) {
            const auto message = std::string_view(error.what());
            rejected = error.code == code && (message.find("direction") != std::string_view::npos) == needsDirection;
        }
        require(rejected, function);
    };
    for (const auto preset : {"quaternion", "octonion"}) {
        const auto algebra = u::builtin(preset);
        const auto zero = u::Element::scalar(algebra, 0);
        for (const auto name : {"csc", "cot", "csch", "coth", "asec", "acsc", "asech", "acsch"})
            expectUniversalError(zero, name, "A4030");
        expectUniversalError(u::Element::scalar(algebra, 1), "atanh", "A4030");
        expectUniversalError(u::Element::basis(algebra, algebra->dimension() - 1), "atan", "A4030");
        expectUniversalError(u::Element::scalar(algebra, 2), "acos", "A4030", true);
        expectUniversalError(u::Element::scalar(algebra, 0.5), "acosh", "A4030", true);
        expectUniversalError(u::Element::scalar(algebra, 1000), "cosh", "A4002");
    }
    for (const auto preset : {"split_complex", "sedenion"}) {
        require(!elementary::supportsUniversal(preset, "tan"), "Unapproved algebra reports tangent support");
        expectUniversalError(u::Element::scalar(u::builtin(preset), 1), "tan", "A4030");
    }

    bool complexPoleRejected = false;
    try { (void)scalar_math::evaluateComplex("csch", std::complex<double>{}); }
    catch (const std::domain_error&) { complexPoleRejected = true; }
    require(complexPoleRejected, "Complex hyperbolic cosecant accepted zero");
    const auto branch = scalar_math::evaluateComplex("acos", std::complex<double>{2, 0});
    require(branch.imag() < 0, "Complex inverse cosine lost its real-axis branch");
}

void tests() {
    sliceTrigonometryDomains();
    sliceTrigonometry();
    // Independent recurrence with the actual algebra product, not the slice
    // closed form: compare all five entire functions to their defining series.
    for(double gamma:{0.,0.37,1.}) {
        const Context context(gamma);
        for(const Coefficients c:{Coefficients{0,0,0,0,0},Coefficients{-0.7,0,0,0,0},
                                  Coefficients{0,0.2,-0.3,0.4,0.5},Coefficients{0.7,-0.2,0.3,0.4,-0.5}}) {
            const Pentarnion q(context,c);
            std::array<Coefficients,5> sums{};
            Pentarnion power=Pentarnion::scalar(context,1);
            double factorial=1;
            for(int n=0;n<65;++n) {
                if(n) {power=multiply(power,q);factorial*=n;}
                for(std::size_t component=0;component<5;++component) {
                    const double term=power.coefficients()[component]/factorial;
                    sums[2][component]+=term;
                    if(n%2) {sums[0][component]+=(n%4==1?term:-term);sums[3][component]+=term;}
                    else {sums[1][component]+=(n%4==0?term:-term);sums[4][component]+=term;}
                }
            }
            for(std::size_t n=0;n<5;++n) {
                const auto result=functions[n](q);
                near(result,sums[n]);
                require(result.context().gamma()==gamma,"Function lost algebra context");
            }
        }
        for(double a:{-2.,0.,0.4,3.}) for(double b:{-2.,-1e-9,0.,1.7}) {
            const Pentarnion q(context,{a,b,0,0,0});
            for(std::size_t n=0;n<5;++n) {
                const auto expected=reference({a,b},n);
                near(functions[n](q),{expected.real(),expected.imag(),0,0,0});
            }
        }
        // A tiny component must survive instead of being discarded by a
        // small-pure-part threshold or a prematurely underflowed ratio.
        const Pentarnion tiny(context,{0,1e-310,0,0,0});
        require(exponential(tiny).coefficients()[1]==1e-310,"Tiny exponential component lost");
        require(sine(tiny).coefficients()[1]==1e-310,"Tiny sine component lost");
        const double subnormal=std::numeric_limits<double>::denorm_min();
        const Pentarnion mixed(context,{0,10,subnormal,0,0});
        const double expectedTiny=static_cast<double>(std::sinh(10.0L)/10*static_cast<long double>(subnormal));
        require(sine(mixed).coefficients()[2]==expectedTiny&&expectedTiny!=0,
                "Mixed-scale sine prematurely underflowed a representable coefficient");
        const Pentarnion mixedExp(context,{10,10,subnormal,0,0});
        const double expectedExp=static_cast<double>(std::exp(10.0L)*std::sin(10.0L)/10*static_cast<long double>(subnormal));
        require(exponential(mixedExp).coefficients()[2]==expectedExp&&expectedExp!=0,
                "Mixed-scale exponential prematurely rounded a subnormal ratio");
        const auto extreme=exponential(Pentarnion(context,{709,1e308,1e-100,0,0}));
        require(std::isfinite(extreme.coefficients()[0]),"Scaled exponential overflowed prematurely");
        require(extreme.coefficients()[2]!=0,"Representable small direction disappeared");
        bool rejected=false;
        try {(void)exponential(Pentarnion::scalar(context,1000));}
        catch(const AlgebraError&) {rejected=true;}
        require(rejected,"Nonrepresentable exponential accepted");
        const auto q=Pentarnion(context,{0.3,0.1,-0.3,0.2,0.4});
        const auto s=sine(q),c=cosine(q);
        near(add(multiply(s,s),multiply(c,c)),{1,0,0,0,0});
        const auto sh=hyperbolicSine(q),ch=hyperbolicCosine(q);
        near(subtract(multiply(ch,ch),multiply(sh,sh)),{1,0,0,0,0});
    }
}
}
int main() {
    try {tests();std::cout<<"Elementary calculus passed: "<<checks<<" independent series/complex/context/limit checks.\n";return 0;}
    catch(const std::exception& e) {std::cerr<<"Elementary test failed at "<<checks<<": "<<e.what()<<'\n';return 1;}
}
