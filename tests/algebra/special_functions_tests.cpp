#include "algebra/special_algebras.hpp"
#include "algebra/special_functions.hpp"

#include <array>
#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <string>

namespace a = penta::algebra;
namespace u = penta::algebra::universal;
namespace sf = penta::algebra::special_math;

namespace {
int checks = 0;
void require(bool condition, const char* label) {
    ++checks;
    if (!condition) throw std::runtime_error(label);
}
void near(double actual, double expected, const char* label, double tolerance = 2e-10) {
    if (!std::isfinite(actual) || std::abs(actual-expected) > tolerance*(1+std::abs(expected))) {
        std::cerr.precision(17);
        std::cerr << label << ": actual = " << actual << ", expected = " << expected << '\n';
        throw std::runtime_error(label);
    }
    ++checks;
}
template<class Value>
void coordinateNear(const Value& a, const Value& b, const char* label) {
    require(a.coefficients().size() == b.coefficients().size(), label);
    for (std::size_t k=0;k<a.coefficients().size();++k)
        near(a.coefficients()[k], b.coefficients()[k], label);
}
template<class Function>
void rejects(Function&& function, const char* label) {
    try { function(); }
    catch (const std::exception&) { ++checks; return; }
    throw std::runtime_error(label);
}
void scalarTests() {
    const double pi=std::numbers::pi;
    const std::array<double,1> zero{0},one{1},two{2},three{3},half{.5};
    const std::array<double,2> oneTwo{1,2},twoTwo{2,2};
    near(sf::evaluateReal("gamma",5),24,"Gamma recurrence on integers");
    near(sf::evaluateReal("gamma",0.5),std::sqrt(pi),"Gamma half integer");
    near(sf::evaluateReal("rgamma",0),0,"Reciprocal Gamma at a removable zero");
    near(sf::derivative("rgamma",-2).real(),2,"Reciprocal Gamma derivative at removable zero");
    near(sf::evaluateReal("loggamma",5),std::log(24.0),"Log Gamma positive real");
    near(sf::evaluateReal("digamma",1),-0.5772156649015328606,"Digamma(1)");
    near(sf::evaluateReal("zeta",2),pi*pi/6,"Zeta(2)");
    near(sf::evaluateReal("beta",3,two),1.0/12,"Complete beta");
    near(sf::evaluateReal("gammainc",2,one),1-std::exp(-2.0),"Normalized lower incomplete Gamma");
    near(sf::evaluateReal("gammaincc",2,one),std::exp(-2.0),"Normalized upper incomplete Gamma");
    near(sf::evaluateReal("gammainc",0,half),0,"Lower incomplete Gamma at zero");
    near(sf::derivative("gammainc",2,one).real(),std::exp(-2.0),"Analytic incomplete Gamma derivative");
    near(sf::evaluateReal("betainc",.5,twoTwo),.5,"Normalized symmetric incomplete Beta");
    near(sf::derivative("betainc",.5,twoTwo).real(),1.5,"Analytic incomplete Beta derivative");
    near(sf::evaluateReal("besselj",0,zero),1,"Bessel J-zero at origin");
    near(sf::derivative("besselj",0,one).real(),.5,"Bessel J-one derivative at origin");
    near(sf::evaluateReal("airyai",0),1/(std::pow(3.0,2.0/3)*std::tgamma(2.0/3)),"Airy Ai at origin");
    near(sf::evaluateReal("airybi",0),1/(std::pow(3.0,1.0/6)*std::tgamma(2.0/3)),"Airy Bi at origin");
    near(sf::derivative("airyai",0).real(),-1/(std::pow(3.0,1.0/3)*std::tgamma(1.0/3)),
         "Analytic Airy derivative at origin");
    require(sf::evaluateReal("sinpi",1)==0&&sf::evaluateReal("cospi",.5)==0,"Exact scaled trigonometric zeros");
    near(sf::evaluateReal("sincpi",0),1,"Normalized sinc removable value");
    near(sf::evaluateReal("erfcx",30),.018795888861416751,"Scaled complementary error function");
    near(sf::evaluateReal("ellipk",0),pi/2,"Elliptic K at zero");
    near(sf::evaluateReal("ellipe",0),pi/2,"Elliptic E at zero");
    near(sf::derivative("ellipk",0).real(),pi/8,"Analytic elliptic K derivative at zero");
    near(sf::derivative("ellipe",0).real(),-pi/8,"Analytic elliptic E derivative at zero");
    near(sf::evaluateReal("ellipf",.8,zero),.8,"Zero-parameter incomplete elliptic F");
    near(sf::evaluateReal("ellipeinc",.8,zero),.8,"Zero-parameter incomplete elliptic E");
    near(sf::evaluateReal("jacobisn",.8,zero),std::sin(.8),"Jacobi sn limiting parameter m=0");
    near(sf::evaluateReal("jacobicn",.8,one),1/std::cosh(.8),"Jacobi cn limiting parameter m=1");
    near(sf::evaluateReal("legendre",.2,two),-.44,"Legendre degree two");
    near(sf::evaluateReal("chebyshevt",.2,two),-.92,"Chebyshev first kind degree two");
    near(sf::evaluateReal("chebyshevu",.2,two),-.84,"Chebyshev second kind degree two");
    near(sf::evaluateReal("hermite",.2,two),-1.84,"Physicists' Hermite degree two");
    near(sf::evaluateReal("laguerre",.2,two),.62,"Laguerre degree two");
    near(sf::derivative("hermite",.2,two).real(),1.6,"Polynomial analytic derivative");
    near(sf::evaluateReal("chebyshevt",.5,three),-1,"Chebyshev degree three");
    rejects([]{(void)sf::evaluateReal("gamma",0);},"Gamma pole must be rejected");
    rejects([]{(void)sf::evaluateReal("zeta",1);},"Zeta pole must be rejected");
    rejects([]{(void)sf::evaluateReal("loggamma",-.5);},"Log Gamma branch cut must be rejected");
    rejects([]{(void)sf::evaluateReal("legendre",0,std::array<double,1>{-1});},"Negative polynomial degree must be rejected");
    rejects([&]{(void)sf::evaluateReal("bessely",-1,zero);},"Bessel Y branch cut must be rejected");
    rejects([&]{(void)sf::evaluateReal("besselj",-1,half);},"Noninteger Bessel J branch cut must be rejected");
    rejects([&]{(void)sf::derivative("gammainc",0,half);},"Singular incomplete Gamma endpoint derivative");
#ifdef PENTA_TEST_HAVE_FLINT
    require(sf::hasComplexProvider(),"FLINT enables the complex special-function provider");
    near(sf::evaluateReal("hurwitzzeta",2,one),sf::evaluateReal("zeta",2),"Hurwitz zeta reduces to Riemann zeta");
    near(sf::evaluateReal("fresnels",1),.438259147390354766,"Fresnel S reference");
    near(sf::evaluateReal("fresnelc",1),.779893400376822829,"Fresnel C reference");
    near(sf::evaluateReal("hypergeometric0f1",1,one),sf::evaluateReal("besseli",2,zero),"Hypergeometric 0F1 Bessel identity");
    near(sf::evaluateReal("hypergeometric1f1",.3,twoTwo),std::exp(.3),"Hypergeometric 1F1 exponential identity");
    const std::array<double,3> gauss{1,1,2};
    near(sf::evaluateReal("hypergeometric2f1",.4,gauss),-std::log1p(-.4)/.4,"Gauss hypergeometric logarithm identity");
    near(sf::evaluateReal("tricomi",.5,oneTwo),2,"Tricomi U rational identity");
    near(sf::evaluateReal("dilog",1),pi*pi/6,"Dilogarithm at one");
    near(sf::evaluateReal("beta",-3,two),1.0/6,"Beta at removable Gamma-ratio poles");
    near(sf::derivative("beta",-3,two).real(),5.0/36,"Analytic derivative of rational Beta across cancelled poles");
    const std::complex<double> z(1,.3);
    const auto sn=sf::evaluate("jacobisn",z,half),cn=sf::evaluate("jacobicn",z,half),
               dn=sf::evaluate("jacobidn",z,half);
    near(std::abs(sn*sn+cn*cn-1.0),0,"Complex Jacobi sn/cn identity");
    near(std::abs(.5*sn*sn+dn*dn-1.0),0,"Complex Jacobi sn/dn identity");
    near(std::abs(sf::derivative("jacobisn",z,half)-cn*dn),0,"Complex Jacobi analytic derivative");
    near(std::abs(sf::derivative("besselj",z,zero)+sf::evaluate("besselj",z,one)),0,"Complex Bessel analytic derivative");
    near(std::abs(sf::evaluate("erf",std::complex<double>(0,1))-
                  std::complex<double>(0,sf::evaluateReal("erfi",1))),0,"Complex error function identity");
    rejects([&]{(void)sf::evaluate("hypergeometric2f1",1,gauss);},"Gauss principal branch cut must be rejected");
    rejects([]{(void)sf::evaluate("dilog",2);},"Dilogarithm branch cut must be rejected");
#endif
}
void pentarnionTests() {
    const a::Context context(1.0);
    const a::Pentarnion argument(context,{2.1,0.2,-0.1,0.3,0.4});
    const std::array<double,1> two{2};
    const auto expected = a::subtract(a::scale(a::multiply(argument,argument),1.5),
                                      a::Pentarnion::scalar(context,.5));
    coordinateNear(a::specialFunction("legendre",argument,two),expected,"Pentarnion polynomial identity");
#ifdef PENTA_TEST_HAVE_FLINT
    const auto next = a::add(argument,a::Pentarnion::scalar(context,1));
    coordinateNear(a::specialFunction("gamma",next),
                   a::multiply(argument,a::specialFunction("gamma",argument)),
                   "Pentarnion Gamma recurrence");
    const auto unit = a::Pentarnion::basis(context,4);
    const auto erf = a::specialFunction("erf",unit);
    near(erf.coefficients()[4],sf::evaluateReal("erfi",1),"Pentarnion pure erf");
#endif
}
void builtinTests() {
    const std::array<double,1> two{2};
    const auto expectedPolynomial = [&](const u::Element& x) {
        return u::subtract(u::scale(u::multiply(x,x),1.5),u::Element::scalar(x.definition(),.5));
    };
    for (const auto name : {"complex","quaternion","octonion","sedenion","dual",
                            "dual_quaternion","split_complex","split_quaternion","matrix2","jordan_sym2"}) {
        const auto definition=u::builtin(name);
        std::vector<double> entries(definition->dimension());
        for (std::size_t k=0;k<entries.size();++k) entries[k]=.17*static_cast<double>(k+1);
        const u::Element x(definition,entries);
        coordinateNear(u::specialFunction("legendre",x,two),expectedPolynomial(x),"Builtin special polynomial identity");
    }
    const auto clifford=u::builtin("clifford",{2,0});
    const u::Element x(clifford,{3,.2,0,0});
    const auto image=u::specialFunction("gamma",x);
    near(image.coefficients()[0],(std::tgamma(3.2)+std::tgamma(2.8))/2,"Clifford scalar component");
    near(image.coefficients()[1],(std::tgamma(3.2)-std::tgamma(2.8))/2,"Clifford generator component");
    const auto dual=u::builtin("dual");
    const u::Element y(dual,{3,.25});
    const auto result=u::specialFunction("gamma",y);
    near(result.coefficients()[0],2,"Dual Gamma value");
    near(result.coefficients()[1],.5*(1.5-0.5772156649015328606),"Dual Gamma derivative");
    const auto matrix=u::builtin("matrix2");
    const u::Element m(matrix,{2,.3,0,4});
    const auto g=u::specialFunction("gamma",m);
    near(g.coefficients()[0],1,"Matrix Gamma first eigenvalue");
    near(g.coefficients()[1],.75,"Matrix Gamma divided difference");
    near(g.coefficients()[3],6,"Matrix Gamma second eigenvalue");
    rejects([]{
        const auto lie=u::builtin("lie_so3");
        (void)u::specialFunction("gamma",u::Element::basis(lie,0));
    },"A nonunital algebra must be rejected");
}
void importedTests() {
    const auto truncated=u::fromJson(R"({"format":"StudioAlgebraDefinition","version":1,"name":"CubicTruncated","dimension":3,"basis":["one","x","x2"],"coefficient_domain":"rational","unit":["1","0","0"],"omitted_products":"zero","products":[{"left":0,"right":0,"terms":[[0,"1"]]},{"left":0,"right":1,"terms":[[1,"1"]]},{"left":0,"right":2,"terms":[[2,"1"]]},{"left":1,"right":0,"terms":[[1,"1"]]},{"left":2,"right":0,"terms":[[2,"1"]]},{"left":1,"right":1,"terms":[[2,"1"]]}]})");
    const u::Element nilpotent(truncated,{0,1,0});
    const auto polynomial=u::specialFunction("legendre",nilpotent,std::array<double,1>{2});
    coordinateNear(polynomial,u::Element(truncated,{-.5,0,1.5}),"Defective cyclic algebra polynomial");
    const u::Element shifted(truncated,{2,1,0});
    rejects([&]{(void)u::specialFunction("gamma",shifted);},
            "Higher-order defective cyclic algebra requires additional analytic jets");
    const auto diagonal=u::fromJson(R"({"format":"StudioAlgebraDefinition","version":1,"name":"DiagonalThree","dimension":3,"basis":["e1","e2","e3"],"coefficient_domain":"rational","unit":["1","1","1"],"omitted_products":"zero","products":[{"left":0,"right":0,"terms":[[0,"1"]]},{"left":1,"right":1,"terms":[[1,"1"]]},{"left":2,"right":2,"terms":[[2,"1"]]}]})");
    const u::Element d(diagonal,{2,3,4});
    const auto image=u::specialFunction("gamma",d);
    coordinateNear(image,u::Element(diagonal,{1,2,6}),"Three-dimensional diagonal functional calculus");
    const auto quadratic=u::fromJson(R"({"format":"StudioAlgebraDefinition","version":1,"name":"QuadraticNonassociative","dimension":3,"basis":["one","i","j"],"coefficient_domain":"rational","unit":["1","0","0"],"omitted_products":"zero","products":[{"left":0,"right":0,"terms":[[0,"1"]]},{"left":0,"right":1,"terms":[[1,"1"]]},{"left":0,"right":2,"terms":[[2,"1"]]},{"left":1,"right":0,"terms":[[1,"1"]]},{"left":2,"right":0,"terms":[[2,"1"]]},{"left":1,"right":1,"terms":[[0,"-1"]]},{"left":2,"right":2,"terms":[[0,"-1"]]},{"left":1,"right":2,"terms":[[1,"1"]]},{"left":2,"right":1,"terms":[[1,"-1"]]}]})");
    require(!quadratic->properties().associative.value,"Imported quadratic is nonassociative");
    require(quadratic->properties().powerAssociative.value &&
            quadratic->properties().powerAssociative.evidence==u::Evidence::ProvedExact,
            "Exact quadratic proof establishes power associativity");
    const u::Element q(quadratic,{1.7,.2,.3});
    const std::array<double,1> two{2};
    coordinateNear(u::specialFunction("legendre",q,two),
                   u::subtract(u::scale(u::multiply(q,q),1.5),u::Element::scalar(quadratic,.5)),
                   "Imported nonassociative quadratic polynomial");
#ifdef PENTA_TEST_HAVE_FLINT
    coordinateNear(u::specialFunction("gamma",u::add(q,u::Element::scalar(quadratic,1))),
                   u::multiply(q,u::specialFunction("gamma",q)),
                   "Imported nonassociative quadratic Gamma recurrence");
#endif
}
}

int main() {
    try {
        scalarTests();
        pentarnionTests();
        builtinTests();
        importedTests();
        std::cout << "Passed " << checks << " special-function checks.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
