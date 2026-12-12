#include "symbolic_flint.hpp"

#include <algorithm>
#include <array>
#include <boost/multiprecision/cpp_int.hpp>
#include <nlohmann/json.hpp>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using Json=nlohmann::json;
using Integer=boost::multiprecision::cpp_int;
using Rational=boost::multiprecision::cpp_rational;
using penta::symbolic::core::Error;
using penta::symbolic::core::ScalarContext;
using penta::symbolic::core::executeFlint;

void check(bool condition,const char* message) {
    if(!condition) throw std::runtime_error(message);
}

Rational dyadic(const Json& bound) {
    Rational value(bound.at("mantissa").get<std::string>());
    const auto exponent=std::stoi(bound.at("exponent2").get<std::string>());
    if(exponent<0) value/=Integer(1)<<static_cast<unsigned>(-exponent);
    else value*=Integer(1)<<static_cast<unsigned>(exponent);
    return value;
}

bool encloses(const Json& result,std::size_t axis,const Rational& expected) {
    const auto& bounds=result.at("bounds").at(axis);
    return dyadic(bounds.at(0))<=expected&&expected<=dyadic(bounds.at(1));
}

Json evaluate(std::string operation,Json box,Json rhs=nullptr,unsigned bits=160) {
    ScalarContext context;
    Json request={{"function",std::move(operation)},{"entries",std::move(box)},
                  {"rows",2},{"columns",2},{"bits",bits}};
    if(!rhs.is_null()) request["rhs"]=std::move(rhs);
    return executeFlint(context,request,"complex_enclosure").value();
}

void checkEvidence(const Json& result, const char* description) {
    check(result.at("outcome")=="enclosed"&&result.at("verification")=="interval_certified"&&
          result.at("representation")=="rigorous_enclosure"&&result.at("rows")==2&&result.at("columns")==2&&
          result.at("value").at("kind")=="complex_ball"&&result.at("entries").size()==4,description);
}

void arithmetic() {
    const auto quotient=evaluate("div",{"1","1","0","0"},{"1","1","1","1"});
    checkEvidence(quotient,"exact complex division did not return a rectangular enclosure");
    check(encloses(quotient,0,Rational(1)/2)&&encloses(quotient,1,-Rational(1)/2),
          "the interval quotient missed the known complex value");
    const auto product=evaluate("mul",{"-2","1","-1","3"},{"2","4","0","2"});
    checkEvidence(product,"nontrivial interval product did not return a rectangular enclosure");
    for(const int x:{-2,1}) for(const int y:{-1,3}) for(const int a:{2,4}) for(const int b:{0,2})
        check(encloses(product,0,x*a-y*b)&&encloses(product,1,x*b+y*a),
              "interval multiplication missed a corner value");
    const auto conjugate=evaluate("conj",product.at("entries"));
    checkEvidence(conjugate,"saved exact dyadic endpoints could not be reused as input");
    for(const auto& bound:product.at("bounds").at(1))
        check(encloses(conjugate,1,-dyadic(bound)),"conjugation failed to cover the input rectangle");
    const auto exponential=evaluate("exp",{"0","0","0","0"});
    checkEvidence(exponential,"zero exponential did not return an enclosure");
    check(encloses(exponential,0,1)&&encloses(exponential,1,0),"exp(0) must enclose 1+0i");
}

void branches() {
    const auto negativeRoot=evaluate("sqrt",{"-2","-2","0","0"});
    checkEvidence(negativeRoot,"sqrt of an exact negative real must use the principal upper-side value");
    const auto& interval=negativeRoot.at("bounds").at(1);
    const auto lower=dyadic(interval.at(0));
    const auto upper=dyadic(interval.at(1));
    check(encloses(negativeRoot,0,0)&&lower>0&&lower*lower<2&&upper*upper>2&&
          upper-lower<=Rational(1)/(Integer(1)<<150),
          "negative square root did not tightly enclose positive imaginary sqrt(2)");

    const auto negativeLog=evaluate("log",{"-1","-1","0","0"});
    checkEvidence(negativeLog,"log of an exact negative real must use the principal upper-side value");
    check(encloses(negativeLog,0,0)&&dyadic(negativeLog.at("bounds").at(1).at(0))>3&&
          dyadic(negativeLog.at("bounds").at(1).at(1))<4,"log(-1) must have an imaginary part near +pi");
    const auto upperSide=evaluate("sqrt",{"-2","-1","1/100","1/10"});
    checkEvidence(upperSide,"negative-real boxes wholly above the axis must be admissible");

    const auto crossing=evaluate("sqrt",{"-2","-1","-1/100","1/100"});
    check(crossing.at("execution")=="partial"&&crossing.at("verification")=="unchecked"&&
          crossing.at("outcome")=="inconclusive"&&!crossing.contains("entries"),
          "a branch-crossing rectangle must not receive a bound for a single smooth branch");
    const auto pole=evaluate("div",{"1","1","0","0"},{"-1","1","-1","1"});
    check(pole.at("execution")=="partial"&&!pole.contains("bounds"),
          "division with a pole must not report a finite enclosure");
    const auto singularLog=evaluate("log",{"0","1","0","0"});
    check(singularLog.at("execution")=="partial"&&!singularLog.contains("bounds"),
          "a logarithm interval containing zero must not report a finite enclosure");
}

void inverseAndSpecialFunctions() {
    const auto zero=Json{"0","0","0","0"};
    for(const auto* name:{"asin","atan","asinh","atanh","tan","tanh","erf","loggamma"}) {
        const auto result=evaluate(name,std::string_view(name)=="loggamma"?Json{"1","1","0","0"}:zero);
        checkEvidence(result,"a regular centred function input should have a certified enclosure");
        check(encloses(result,0,0)&&encloses(result,1,0),"zero special or inverse value was not enclosed");
    }
    for(const auto* name:{"acos","acosh"}) {
        const auto result=evaluate(name,std::string_view(name)=="acos"?zero:Json{"2","2","0","0"});
        checkEvidence(result,"a real interior inverse was not enclosed");
        check(encloses(result,1,0)&&dyadic(result.at("bounds").at(0).at(0))>1,
              "the exact real inverse lies above one");
    }
    const auto arc=evaluate("asin",{"1/2","1/2","0","0"});
    const auto sine=evaluate("sin",arc.at("entries"));
    check(encloses(sine,0,Rational(1)/2)&&encloses(sine,1,0),
          "the inverse enclosure composition missed its exact input");

    const auto gamma=evaluate("gamma",{"5","5","0","0"});
    check(encloses(gamma,0,24)&&encloses(gamma,1,0),"Gamma(5) did not enclose 4 factorial");
    const auto negativeGamma=evaluate("gamma",{"-1/2","-1/2","0","0"});
    checkEvidence(negativeGamma,"a negative noninteger was incorrectly treated as a gamma pole");
    check(dyadic(negativeGamma.at("bounds").at(0).at(1))<0,"Gamma(-1/2) must be negative");
    check(encloses(evaluate("erfc",zero),0,1),"erfc(0) did not enclose one");

    const auto checkInconclusive=[](const Json& result) {
        check(result.at("outcome")=="inconclusive"&&!result.contains("entries"),
              "a cut, pole or unsupported domain returned a finite certificate");
    };
    for(const auto* name:{"asin","acos","atanh","acosh","loggamma"})
        checkInconclusive(evaluate(name,{"-3","-2","-1/10","1/10"}));
    for(const auto* name:{"atan","asinh"})
        checkInconclusive(evaluate(name,{"-1/10","1/10","2","3"}));
    checkInconclusive(evaluate("atan",{"0","0","1","1"}));
    checkInconclusive(evaluate("gamma",{"-3/2","-1/2","-1/10","1/10"}));
    checkInconclusive(evaluate("tan",{"1","2","0","0"}));
    checkInconclusive(evaluate("erf",{"70","71","0","0"}));

    const auto aboveCut=evaluate("asin",{"2","2","1/3","1/3"});
    const auto belowCut=evaluate("asin",{"2","2","-1/3","-1/3"});
    checkEvidence(aboveCut,"one side of the arcsine cut should be admissible");
    checkEvidence(belowCut,"the other side of the arcsine cut should be admissible");
    check(dyadic(aboveCut.at("bounds").at(1).at(0))>0&&
          dyadic(belowCut.at("bounds").at(1).at(1))<0,"one-sided arcsine values were assigned the wrong branch");
}

Json spectrum(std::initializer_list<std::string> re,std::initializer_list<std::string> im={},
              std::size_t bits=64,std::size_t maxBits=512) {
    ScalarContext context;
    return executeFlint(context,{{"rows",2},{"columns",2},{"bits",bits},{"max_bits",maxBits},
        {"entries",re},{"imaginary",im}},"complex_spectrum").value();
}

bool spectrumContains(const Json& report,const Rational& real,const Rational& imaginary) {
    const auto& entries=report.at("entries");
    for(std::size_t i=0;i<entries.size();i+=5) {
        ScalarContext context;
        const auto bound=[&](std::size_t k) {
            const auto value=context.parse(entries.at(i+k).get<std::string>());
            const auto graph=penta::symbolic::core::expressionGraph(context,value);
            check(graph.at("kind")=="rational","eigenvalue bound is not an exact rational");
            return Rational(graph.at("numerator").get<std::string>()+'/'+graph.at("denominator").get<std::string>());
        };
        if(bound(0)<=real&&real<=bound(1)&&bound(2)<=imaginary&&imaginary<=bound(3))return true;
    }
    return false;
}

void spectralBounds() {
    const auto rotation=spectrum({"0","-1","1","0"});
    check(rotation.at("outcome")=="enclosed_distinct"&&rotation.at("cluster_count")==2&&
          rotation.at("verification")=="interval_certified","real rotation did not certify its conjugate roots");
    check(spectrumContains(rotation,0,1)&&spectrumContains(rotation,0,-1),
          "rotation spectrum omitted an exact eigenvalue");
    const auto triangular=spectrum({"1","4","0","2"},{"3","-1","0","-2"});
    check(triangular.at("outcome")=="enclosed_distinct"&&spectrumContains(triangular,1,3)&&
          spectrumContains(triangular,2,-2),"split complex input lost an eigenvalue");

    const auto split=spectrum({"1","0","0","1267650600228229401496703205377/1267650600228229401496703205376"});
    check(split.at("outcome")=="enclosed_distinct"&&split.at("precision_escalated")==true&&
          spectrumContains(split,1,0)&&spectrumContains(split,Rational(1)+Rational(1)/(Integer(1)<<100),0),
          "precision escalation could not separate close rational eigenvalues");
    const auto repeated=spectrum({"2","0","0","2"},{},64,64);
    check(repeated.at("outcome")=="enclosed_clusters"&&repeated.at("cluster_count")==1&&
          repeated.at("entries").at(4)=="2"&&spectrumContains(repeated,2,0),
          "repeated eigenvalues did not retain their certified count");
    const auto defective=spectrum({"2","1","0","2"},{},64,64);
    if(defective.at("outcome")=="inconclusive")
        check(!defective.contains("entries"),"an inconclusive spectrum must not return certified entries");
    else
        check(defective.at("outcome")=="enclosed_clusters"&&defective.at("entries").at(4)=="2"&&
              spectrumContains(defective,2,0),"defectiveness led to a false claim of simple roots");
}

struct Interval {
    Rational lower,upper;
    bool includes(const Rational& value) const {return lower<=value&&value<=upper;}
};

Interval operator+(const Interval& a,const Interval& b) {
    return {a.lower+b.lower,a.upper+b.upper};
}

Interval operator-(const Interval& a,const Interval& b) {
    return {a.lower-b.upper,a.upper-b.lower};
}

Interval operator*(const Interval& a,const Interval& b) {
    const std::array<Rational,4> products{a.lower*b.lower,a.lower*b.upper,a.upper*b.lower,a.upper*b.upper};
    const auto endpoints=std::minmax_element(products.begin(),products.end());
    return {*endpoints.first,*endpoints.second};
}

struct ComplexRectangle {
    Interval real,imaginary;
    bool includes(const Rational& realPart,const Rational& imaginaryPart) const {
        return real.includes(realPart)&&imaginary.includes(imaginaryPart);
    }
};

ComplexRectangle operator+(const ComplexRectangle& a,const ComplexRectangle& b) {
    return {a.real+b.real,a.imaginary+b.imaginary};
}

ComplexRectangle operator*(const ComplexRectangle& a,const ComplexRectangle& b) {
    return {a.real*b.real-a.imaginary*b.imaginary,a.real*b.imaginary+a.imaginary*b.real};
}

ComplexRectangle point(int real,int imaginary) {
    return {{real,real},{imaginary,imaginary}};
}

ComplexRectangle rectangleAt(ScalarContext& context,const Json& entries,std::size_t offset) {
    const auto read=[&](std::size_t index) {
        const auto value=context.parse(entries.at(offset+index).get<std::string>());
        const auto graph=penta::symbolic::core::expressionGraph(context,value);
        check(graph.at("kind")=="rational","eigenvector endpoint must be exact rational");
        return Rational(graph.at("numerator").get<std::string>()+'/'+graph.at("denominator").get<std::string>());
    };
    ComplexRectangle out{{read(0),read(1)},{read(2),read(3)}};
    for(const auto& interval:{out.real,out.imaginary})
        check(interval.lower<=interval.upper&&interval.upper-interval.lower<Rational(1)/(Integer(1)<<36),
              "a well-conditioned eigenvector rectangle has inverted or unexpectedly loose bounds");
    return out;
}

void certifiedEigenvectors() {
    ScalarContext context;
    Json options={{"rows",2},{"columns",2},{"bits",128},{"max_bits",512},{"vectors",true},
                  {"entries",{"1","4","0","2"}},{"imaginary",{"3","-1","0","-2"}}};
    const auto computed=executeFlint(context,options,"complex_spectrum").value();
    check(computed.at("eigenvector_status")=="certified"&&computed.at("outcome")=="enclosed_distinct",
          "the nonnormal complex test matrix did not certify left and right eigenvectors");
    const auto vectorMatrix=[&](const char* key) {
        const auto& report=computed.at(key);
        check(report.at("rows")==4&&report.at("columns")==4&&report.at("entries").size()==16,
              "each matrix entry must occupy four directed endpoint columns");
        const auto& entries=report.at("entries");
        return std::array{rectangleAt(context,entries,0),rectangleAt(context,entries,4),
                          rectangleAt(context,entries,8),rectangleAt(context,entries,12)};
    };
    const auto left=vectorMatrix("left_eigenvectors");
    const auto right=vectorMatrix("right_eigenvectors");
    const auto matrix=std::array{point(1,3),point(4,-1),point(0,0),point(2,-2)};
    const auto eigenvalues=std::array{rectangleAt(context,computed.at("entries"),0),
                                      rectangleAt(context,computed.at("entries"),5)};

    // Independent interval arithmetic using the transported exact rationals.
    for(std::size_t row=0;row<2;++row) for(std::size_t column=0;column<2;++column) {
        const auto ar=matrix[row*2]*right[column]+matrix[row*2+1]*right[2+column];
        const auto rd=right[row*2+column]*eigenvalues[column];
        check((ar.real-rd.real).includes(0)&&(ar.imaginary-rd.imaginary).includes(0),
              "an exported right eigenvector does not bound A*R=R*D");

        const auto la=left[row*2]*matrix[column]+left[row*2+1]*matrix[2+column];
        const auto dl=eigenvalues[row]*left[row*2+column];
        check((la.real-dl.real).includes(0)&&(la.imaginary-dl.imaginary).includes(0),
              "an exported left eigenvector does not bound L*A=D*L");
        const auto lr=left[row*2]*right[column]+left[row*2+1]*right[2+column];
        check(lr.includes(row==column?1:0,0),"the paired eigenvectors failed the L*R=I enclosure check");
    }

    options["entries"]=Json{"2","0","0","2"};
    options.erase("imaginary");
    const auto clustered=executeFlint(context,options,"complex_spectrum").value();
    check(clustered.at("outcome")=="enclosed_clusters"&&clustered.at("eigenvector_status")=="unavailable"&&
          !clustered.contains("left_eigenvectors")&&!clustered.contains("right_eigenvectors"),
          "a cluster incorrectly returned an individually certified eigenbasis");
    options.erase("vectors");
    options["entries"]=Json{"1","4","0","2"};
    const auto disabled=executeFlint(context,options,"complex_spectrum").value();
    check(disabled.at("eigenvector_status")=="not_requested"&&
          !disabled.contains("left_eigenvectors")&&!disabled.contains("right_eigenvectors"),
          "existing spectrum calls must leave eigenvectors disabled by default");

    const auto scalar=executeFlint(context,{{"rows",1},{"columns",1},{"entries",{"1/3"}},
                                  {"imaginary",{"2/5"}},{"vectors",true}},"complex_spectrum").value();
    check(scalar.at("eigenvector_status")=="certified"&&
          rectangleAt(context,scalar.at("left_eigenvectors").at("entries"),0).includes(1,0)&&
          rectangleAt(context,scalar.at("right_eigenvectors").at("entries"),0).includes(1,0),
          "a one-dimensional complex spectrum lost its unit eigenvector");
}

void invalidInputs() {
    for(const auto& box:{Json{"1","0","0","0"},Json{"1","1","0","0","0"},
                         Json{"x/x","1","0","0"},Json{"approx(1/2)","1","0","0"}}) {
        bool rejected=false;
        try { (void)evaluate("exp",box); }
        catch(const Error& error) { rejected=error.status==1||error.status==2; }
        check(rejected,"invalid endpoints must fail before certification");
    }
    bool rejected=false;
    try { (void)evaluate("add",{"1","1","0","0"}); }
    catch(const Error& error) { rejected=error.status==1; }
    check(rejected,"a binary enclosure without its RHS must diagnose invalid arguments");

    ScalarContext cancelled(false,[](std::size_t){throw Error(6,"cancelled");});
    rejected=false;
    try {
        (void)executeFlint(cancelled,{{"function","exp"},{"rows",2},{"columns",2},
                                     {"entries",{"0","0","0","0"}}},"complex_enclosure");
    } catch(const Error& error) { rejected=error.status==6; }
    check(rejected,"complex enclosures did not propagate host cancellation");
}
}

#include "release_c_acb_tests.inc"
#include "release_c_auto_stokes_tests.inc"
#include "release_c_strict_upper_stokes_tests.inc"
#include "release_c_polynomial_stokes_tests.inc"
#include "release_c_singular_connection_tests.inc"
#include "release_c_irregular_stokes_tests.inc"
#include "release_c_coupled_stokes_tests.inc"
#include "release_c_primitive_riccati_tests.inc"
#include "release_c_riccati_connection_tests.inc"
int main() {
    try {
        release_c_acb_tests::specialFunctions();
        release_c_acb_tests::mixedSpecialFunctions();
        release_c_acb_tests::transport();
        release_c_irregular_stokes_tests::run();
        release_c_coupled_stokes_tests::run();
        release_c_primitive_riccati_tests::run();
        release_c_riccati_connection_tests::run();
        release_c_auto_stokes_tests::run();
        release_c_strict_upper_stokes_tests::run();
        release_c_polynomial_stokes_tests::run();
        release_c_singular_connection_tests::run();
        arithmetic();
        branches();
        inverseAndSpecialFunctions();
        spectralBounds();
        certifiedEigenvectors();
        invalidInputs();
        std::cout<<"Verified rectangular complex enclosures, endpoint reuse and domain exclusions.\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
