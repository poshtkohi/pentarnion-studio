#include "symbolic_core.hpp"
#include <nlohmann/json.hpp>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace penta::symbolic::core;
using Json=nlohmann::json;

void check(bool pass,const char* description) {
    if(!pass)throw std::runtime_error(description);
}

double highPrecisionDifference(ScalarContext& context,const Json& stored,const char* reference) {
    const auto error=context.sub(context.parse(stored.get<std::string>()),context.parse(reference));
    return std::abs(context.numeric(context.evaluatePoint({error},100).at(0)).real());
}

template<class Func>
void expectInvalid(Func run,int code) {
    try { run(); } catch(const Error& e) {
        check(e.status==code,"unexpected refusal status");
        return;
    }
    throw std::runtime_error("expected invalid solver input");
}

void growthTest() {
    ScalarContext c;
    const auto report=c.integrateMpOde({c.parse("y")},{"y"},"t",{c.parse("1")},
        {c.parse("0"),c.parse("0.2"),c.parse("0.7"),c.parse("1")},
        c.parse("1e-30"),c.parse("1e-30"),{},80,4096,true);
    check(report["outcome"]=="reached_last_sample","exponential integration did not complete");
    check(report["method"]=="midpoint_extrapolation_16_14","unexpected MPFR integration method");
    check(report["rows"]==4&&report["columns"]==1,"wrong scalar history dimensions");
    check(highPrecisionDifference(c,report["entries"].back(),"exp(1)")<2e-28,"exponential value missed tolerance scale");
    check(highPrecisionDifference(c,report["tangent_entries"].back(),"exp(1)")<2e-28,"scalar tangent was inaccurate");
    check(highPrecisionDifference(c,report["growth_entries"][0],"1")<1e-28,"scalar MPFR QR growth was inaccurate");
    check(report["rejected_steps"].get<unsigned>()>0,"tight tolerance did not exercise step rejection");
}

void tinyClockTest() {
    ScalarContext c;
    const auto source=std::vector<Expr>{c.parse("1"),c.parse("1+1e-40")};
    const auto result=c.integrateMpOde({c.parse("1")},{"y"},"t",{c.parse("0")},source,
        c.parse("1e-65"),c.parse("0"),{},80,4096,false);
    check(result["execution"]=="completed","tiny time increment collapsed");
    check(highPrecisionDifference(c,result["times"].back(),"1+1e-40")<1e-78,"time was lowered through binary64");
    check(highPrecisionDifference(c,result["entries"].back(),"1e-40")<1e-76,"tiny integrated increment was lost");
    expectInvalid([&]{c.integrateMpOde({c.parse("1")},{"y"},"t",{c.parse("0")},source,
        c.parse("1e-65"),c.parse("0"),{},20,4096,false);},1);
}

void backAndTangentTests() {
    ScalarContext c;
    const auto reverse=c.integrateMpOde({c.parse("a*y")},{"y"},"t",{c.parse("exp(-2)")},
        {c.parse("1"),c.parse("1/2"),c.parse("0")},c.parse("1e-24"),c.parse("1e-24"),
        {{"a",c.parse("-2")}},70,4096,true);
    check(reverse["execution"]=="completed","backward dynamics did not complete");
    check(highPrecisionDifference(c,reverse["entries"].back(),"1")<5e-23,"backward state missed exact control");
    check(highPrecisionDifference(c,reverse["growth_entries"][0],"2")<5e-23,"backward growth used the wrong clock convention");
    const auto coupled=c.integrateMpOde({c.parse("x+2*y"),c.parse("-3*y")},{"x","y"},"t",
        {c.parse("1"),c.parse("1")},{c.parse("0"),c.parse("0.2"),c.parse("0.6"),c.parse("1")},
        c.parse("1e-27"),c.parse("1e-27"),{},70,4096,true);
    check(coupled["execution"]=="completed","coupled tangent dynamics did not complete");
    const auto t=coupled["tangent_entries"].size()-4;
    check(highPrecisionDifference(c,coupled["tangent_entries"][t],"exp(1)")<5e-26,"wrong upper-left tangent");
    check(highPrecisionDifference(c,coupled["tangent_entries"][t+1],"(exp(1)-exp(-3))/2")<5e-26,
        "wrong off-diagonal tangent or factor accumulation");
    check(highPrecisionDifference(c,coupled["tangent_entries"][t+2],"0")<1e-60,"wrong lower-left tangent");
    check(highPrecisionDifference(c,coupled["tangent_entries"][t+3],"exp(-3)")<5e-26,"wrong lower-right tangent");
    check(highPrecisionDifference(c,coupled["growth_entries"][0],"1")<5e-26,"wrong growing exponent");
    check(highPrecisionDifference(c,coupled["growth_entries"][1],"-3")<5e-26,"wrong shrinking exponent");
}

void radauTests() {
    ScalarContext c;
    const auto stiff=c.integrateMpOde({c.parse("-1000000*(x-2)"),c.parse("1")},{"x","y"},"t",
        {c.parse("3"),c.parse("2^100")},{c.parse("0"),c.parse("1e-6"),c.parse("1e-4"),c.parse("1")},
        c.parse("1e-13"),c.parse("0"),{},90,256,false,"radau");
    check(stiff["execution"]=="completed"&&stiff["method"]=="radau_iia_5"&&stiff["rows"]==4,
          "Radau did not resolve a fast transient and reach the long sample within its step budget");
    check(highPrecisionDifference(c,stiff["entries"][2],"2+exp(-1)")<4e-12,
          "Radau missed the fast exact transient");
    check(highPrecisionDifference(c,stiff["entries"][6],"2")<1e-12,
          "Radau failed to damp the fast stable mode");
    check(highPrecisionDifference(c,stiff["entries"][7],"2^100+1")<1e-54,
          "Radau lost the slow increment in a large multiprecision state");
    check(stiff["newton_iterations"].get<unsigned>()>0&&stiff["rejected_steps"].get<unsigned>()>0,
          "Radau did not exercise its Newton and adaptive rejection paths");

    const auto nonlinear=c.integrateMpOde({c.parse("-1000*z^2")},{"z"},"t",{c.parse("1")},
        {c.parse("0"),c.parse("1/1000"),c.parse("1/100")},c.parse("1e-13"),c.parse("1e-13"),
        {},75,512,true,"radau");
    check(nonlinear["execution"]=="completed"&&nonlinear["tangent_entries"].size()==3,
          "Radau failed to return the nonlinear tangent history");
    check(highPrecisionDifference(c,nonlinear["entries"].back(),"1/11")<2e-12&&
          highPrecisionDifference(c,nonlinear["tangent_entries"].back(),"1/121")<2e-12,
          "Implicit state or differentiated collocation stages failed the nonlinear exact check");

    const auto backward=c.integrateMpOde({c.parse("1")},{"v"},"t",{c.parse("1e-40")},
        {c.parse("1+1e-40"),c.parse("1")},c.parse("1e-65"),c.parse("0"),{},80,20,false,"radau");
    check(backward["execution"]=="completed"&&
          highPrecisionDifference(c,backward["entries"].back(),"0")<1e-76,
          "Radau rounded the reversed translated sub-binary64 time interval");
    const auto limited=c.integrateMpOde({c.parse("1")},{"v"},"t",{c.parse("0")},
        {c.parse("0"),c.parse("1"),c.parse("2")},c.parse("1e-12"),c.parse("0"),{},40,1,false,"radau");
    check(limited["outcome"]=="work_limit"&&limited["rows"]==2&&
          limited["evidence"]=="unchecked","Radau lost or overstated the last completed sample");
    expectInvalid([&]{
        c.integrateMpOde({c.parse("1")},{"v"},"t",{c.parse("0")},
            {c.parse("0"),c.parse("1")},c.parse("1e-12"),c.parse("0"),{},40,10,false,"invalid");
    },1);
}

void seventhOrderRadauTests() {
    ScalarContext c;
    const auto report=c.integrateMpOde({c.parse("-1000*(x-2)")},{"x"},"t",{c.parse("3")},
        {c.parse("0"),c.parse("1/1000"),c.parse("1/50")},c.parse("1e-17"),c.parse("0"),
        {},100,800,true,"radau7");
    check(report["execution"]=="completed"&&report["method"]=="radau_iia_7"&&report["rows"]==3,
        "Seventh-order Radau failed to complete the stiff transient.");
    check(highPrecisionDifference(c,report["entries"][1],"2+exp(-1)")<1e-15&&
          highPrecisionDifference(c,report["tangent_entries"][1],"exp(-1)")<1e-15&&
          highPrecisionDifference(c,report["entries"].back(),"2+exp(-20)")<1e-15,
        "Seventh-order Radau did not match the analytic stiff state and tangent.");
    // Four-stage Radau quadrature exactly integrates time monomials through degree six.
    const auto polynomial=c.integrateMpOde({c.parse("7*t^6")},{"x"},"t",{c.parse("0")},
        {c.parse("0"),c.parse("1")},c.parse("1e-65"),c.parse("0"),{},100,2,false,"radau7");
    check(polynomial["execution"]=="completed"&&polynomial["accepted_steps"]==1&&
          highPrecisionDifference(c,polynomial["entries"].back(),"1")<1e-85,
        "The four-stage Radau tableau lost its degree-six quadrature identity.");
#ifdef PENTA_HAVE_MPC
    ScalarContext complex(true);
    const auto stiff=complex.integrateMpComplexOde({complex.parse("(-1000+250*I)*z")},{"z"},"t",
        {complex.parse("1+I")},{complex.parse("0"),complex.parse("1/1000")},
        complex.parse("1e-17"),complex.parse("0"),{},90,500,true,"radau7");
    const auto error=complex.sub(complex.parse(stiff["entries"].back().get<std::string>()),
                                 complex.parse("(1+I)*exp(-1+I/4)"));
    check(stiff["execution"]=="completed"&&stiff["method"]=="radau_iia_7"&&
          stiff["tangent_dimension"]==2&&
          std::abs(complex.numeric(complex.evaluatePoint({error},100).front()))<1e-15,
        "Seventh-order complex Radau lost an analytic complex transient.");
    const std::vector<std::string> states{"z1","z2","z3","z4","z5","z6","z7","z8"};
    const std::vector<Expr> equations(states.size(),complex.parse("1+I"));
    const std::vector<Expr> initial(states.size(),complex.parse("0"));
    const auto wide=complex.integrateMpComplexOde(equations,states,"t",initial,
        {complex.parse("0"),complex.parse("1/8")},complex.parse("1e-20"),complex.parse("0"),
        {},70,10,false,"radau7");
    check(wide["execution"]=="completed"&&wide["columns"]==8&&wide["tangent_dimension"]==16&&
          highPrecisionDifference(complex,wide["entries"].back(),"(1+I)/8")<1e-55,
        "The complex stiff route did not preserve eight packed states.");
#endif
}

void clockDependentMassTests() {
    ScalarContext c;
    const Matrix mass{{c.parse("1+t"),c.parse("t")},{c.parse("1"),c.parse("2+t")}};
    const auto flow=c.integrateMpOde({
            c.parse("(1+t)*(-500*(x-2))+t"),c.parse("-500*(x-2)+2+t")},
        {"x","y"},"t",{c.parse("3"),c.parse("8")},
        {c.parse("0"),c.parse("1/250")},c.parse("1e-15"),c.parse("1e-15"),
        {},85,300,true,"radau7",mass);
    check(flow["execution"]=="completed"&&flow["mass_matrix_kind"]=="time_dependent_nonsingular"&&
          flow.contains("mass_reciprocal_condition_estimate_inf"),
          "The native Radau stages failed to factor a dense clock-dependent mass matrix");
    check(highPrecisionDifference(c,flow["entries"][2],"2+exp(-2)")<2e-13&&
          highPrecisionDifference(c,flow["entries"][3],"8+1/250")<1e-70&&
          highPrecisionDifference(c,flow["tangent_entries"][4],"exp(-2)")<2e-13&&
          highPrecisionDifference(c,flow["tangent_entries"][7],"1")<1e-70,
          "A clock-dependent mass changed the state or variational solution");
    ScalarContext invalid;
    const auto rate=invalid.parse("1"),zero=invalid.parse("0"),one=invalid.parse("1");
    expectInvalid([&] {
        invalid.integrateMpOde({rate},{"x"},"t",{zero},{zero,one},invalid.parse("1e-8"),
            zero,{},50,64,false,"radau",{{invalid.parse("t")}});
    },2);
    expectInvalid([&] {
        invalid.integrateMpOde({rate},{"x"},"t",{one},{zero,one},invalid.parse("1e-8"),
            zero,{},50,64,false,"radau",{{invalid.parse("x")}});
    },1);

    std::vector<std::string> labels;
    for(std::size_t i=0;i<16;++i)labels.push_back("u"+std::to_string(i+1));
    std::vector<Expr> rates(16,rate),initial(16,zero);
    const auto wide=invalid.integrateMpOde(rates,labels,"t",initial,{zero,one},
        invalid.parse("1e-30"),zero,{},55,2,false,"radau7");
    check(wide["execution"]=="completed"&&wide["columns"]==16&&
          highPrecisionDifference(invalid,wide["entries"].back(),"1")<1e-48,
          "The real MPFR solver did not preserve sixteen state coordinates");
}

#ifdef PENTA_HAVE_MPC
void complexInverseAndClockMassTests() {
    ScalarContext c(true);
    const auto zero=c.parse("0"),end=c.parse("1/100"),tol=c.parse("1e-20");
    const auto initial=c.parse("1/4+I/3");
    const auto close=[&](const Json& stored,const Expr& exact,double tolerance) {
        ScalarContext reference(true);
        const auto error=reference.sub(reference.parse(stored.get<std::string>()),reference.parse(c.source(exact)));
        return std::abs(reference.numeric(reference.evaluatePoint({error},105).front()))<tolerance;
    };
    for(const std::string op:{"asin","acos","atan","asinh","acosh","atanh"}) {
        const auto function=c.parse(op+"(z)");
        const auto fixed=c.parse(op+"(1/4+I/3)");
        const auto report=c.integrateMpComplexOde({zero,function},{"z","u"},"t",{initial,zero},
            {zero,end},tol,tol,{},85,24,true,"radau7");
        const auto derivative=c.substitute(c.diff(function,"z"),Substitutions{{"z",initial}});
        check(report["execution"]=="completed"&&close(report["entries"][3],c.mul(fixed,end),1e-68),
              "A lowered complex inverse function disagreed with the independent MPC point value");
        const auto tangent=c.add(c.parse(report["tangent_entries"][24].get<std::string>()),
            c.mul(c.parse("I"),c.parse(report["tangent_entries"][28].get<std::string>())));
        check(close(c.source(tangent),c.mul(derivative,end),1e-68),
              "A complex inverse ODE tangent disagreed with the analytic derivative");
    }
    const auto mass=c.parse("1+t+I*t");
    const auto flow=c.integrateMpComplexOde({c.mul(mass,c.parse("conj(z)"))},{"z"},"t",
        {c.parse("1+I")},{zero,end},tol,tol,{},85,64,true,"radau7",{{mass}});
    check(flow["execution"]=="completed"&&flow["mass_matrix_kind"]=="time_dependent_nonsingular"&&
          close(flow["entries"].back(),c.parse("exp(1/100)+I*exp(-1/100)"),1e-18),
          "A complex clock mass failed to preserve the exact interleaved solution");
    for(const auto& [function,point]:std::vector<std::pair<std::string,std::string>>{
            {"asin","2"},{"acos","-2"},{"atan","2*I"},{"asinh","-2*I"},{"acosh","0"},{"atanh","2"}}) {
        ScalarContext cut(true);
        expectInvalid([&] {
            cut.integrateMpComplexOde({cut.parse(function+"(z)")},{"z"},"t",{cut.parse(point)},
                {cut.parse("0"),cut.parse("1/100")},cut.parse("1e-10"),cut.parse("0"),
                {},55,16,false,"radau7");
        },2);
    }
}
#endif

void constantMassTests() {
    ScalarContext c;
    const Matrix mass{{c.parse("0"),c.parse("2")},{c.parse("1"),c.parse("3")}};
    const auto nonlinear=c.integrateMpOde({c.parse("2"),c.parse("3-1000*x^2")},{"x","y"},"t",
        {c.parse("1"),c.parse("2^100")},{c.parse("0"),c.parse("1/1000"),c.parse("1/100")},
        c.parse("1e-13"),c.parse("1e-13"),{},85,512,true,"radau",mass);
    check(nonlinear["execution"]=="completed"&&nonlinear["rows"]==3&&
          nonlinear["mass_matrix_kind"]=="constant_nonsingular"&&nonlinear["mass_real_coordinate_rank"]==2,
          "Radau did not integrate the nonsymmetric constant mass equation");
    check(highPrecisionDifference(c,nonlinear["entries"][4],"1/11")<2e-12&&
          highPrecisionDifference(c,nonlinear["entries"][5],"2^100+1/100")<1e-55,
          "The constant mass solve changed the stiff state or lost the small slow increment");
    check(highPrecisionDifference(c,nonlinear["tangent_entries"][8],"1/121")<2e-12&&
          highPrecisionDifference(c,nonlinear["tangent_entries"][9],"0")<1e-60&&
          highPrecisionDifference(c,nonlinear["tangent_entries"][10],"0")<1e-60&&
          highPrecisionDifference(c,nonlinear["tangent_entries"][11],"1")<1e-60,
          "The mass reduction did not act consistently on the analytic Jacobian");

    const auto nearRankThreshold=[&](unsigned digits) {
        const Matrix close{{c.parse("1"),c.parse("1")},{c.parse("1"),c.parse("1+1e-45")}};
        return c.integrateMpOde({c.parse("2"),c.parse("2+1e-45")},{"x","y"},"t",
            {c.parse("0"),c.parse("0")},{c.parse("0"),c.parse("1")},c.parse("1e-20"),
            c.parse("0"),{},digits,32,false,"midpoint",close);
    };
    const auto fine=nearRankThreshold(85);
    check(fine["execution"]=="completed"&&fine.contains("mass_reciprocal_condition_estimate_inf")&&
          highPrecisionDifference(c,fine["entries"][2],"1")<1e-35&&
          highPrecisionDifference(c,fine["entries"][3],"1")<1e-35,
          "The midpoint mass operator lost a distinction smaller than binary64 resolution");
    expectInvalid([&]{nearRankThreshold(30);},2);
    expectInvalid([&]{
        c.integrateMpOde({c.parse("1")},{"x"},"t",{c.parse("3")},{c.parse("0"),c.parse("1")},
            c.parse("1e-12"),c.parse("0"),{},70,32,false,"radau",{{c.parse("x")}});
    },1);
    expectInvalid([&]{
        c.integrateMpOde({c.parse("1")},{"x"},"t",{c.parse("3")},{c.parse("0"),c.parse("1")},
            c.parse("1e-12"),c.parse("0"),{},70,32,false,"radau",{{c.parse("1"),c.parse("1")}});
    },1);
}

#ifdef PENTA_HAVE_MPC
void complexOdeTests() {
    ScalarContext c(true);
    const auto initial=c.parse("1+2*I");
    const auto result=c.integrateMpComplexOde({c.parse("conj(z)")},{"z"},"t",{initial},
        {c.parse("0"),c.parse("1/5")},c.parse("1e-30"),c.parse("1e-30"),{},85,4096,true);
    check(result["execution"]=="completed"&&result["columns"]==1&&result["tangent_dimension"]==2,
          "Complex ODE result lost its packed state or real tangent coordinates");
    const auto error=c.sub(c.parse(result["entries"].back().get<std::string>()),c.parse("exp(1/5)+2*I*exp(-1/5)"));
    check(std::abs(c.numeric(c.evaluatePoint({error},100).at(0)))<1e-28,
          "Complex conjugation dynamics lost the exact real/imaginary sign");
    const auto index=result["tangent_entries"].size()-4;
    check(highPrecisionDifference(c,result["tangent_entries"][index],"exp(1/5)")<1e-28&&
          highPrecisionDifference(c,result["tangent_entries"][index+1],"0")<1e-75&&
          highPrecisionDifference(c,result["tangent_entries"][index+2],"0")<1e-75&&
          highPrecisionDifference(c,result["tangent_entries"][index+3],"exp(-1/5)")<1e-28,
          "The complex ODE returned the wrong interleaved real tangent");

    const auto rotation=c.integrateMpComplexOde({c.parse("a*z")},{"z"},"t",{c.parse("1")},
        {c.parse("0"),c.parse("1/5")},c.parse("1e-13"),c.parse("1e-13"),
        {{"a",c.parse("I")}},70,256,false,"radau");
    const auto rotationError=c.sub(c.parse(rotation["entries"].back().get<std::string>()),
        c.parse("cos(1/5)+I*sin(1/5)"));
    check(rotation["execution"]=="completed"&&rotation["method"]=="radau_iia_5"&&
          std::abs(c.numeric(c.evaluatePoint({rotationError},100).at(0)))<2e-12,
          "Complex parameter binding or implicit rotation failed");

    const auto mass=c.integrateMpComplexOde({c.parse("(1+I)*conj(z)")},{"z"},"t",{initial},
        {c.parse("0"),c.parse("1/5")},c.parse("1e-13"),c.parse("1e-13"),{},75,256,true,"radau",
        {{c.parse("1+I")}});
    const auto massError=c.sub(c.parse(mass["entries"].back().get<std::string>()),
                              c.parse("exp(1/5)+2*I*exp(-1/5)"));
    check(mass["execution"]=="completed"&&mass["mass_real_coordinate_rank"]==2&&
          mass["mass_matrix_kind"]=="constant_nonsingular"&&
          std::abs(c.numeric(c.evaluatePoint({massError},100).at(0)))<2e-12&&
          highPrecisionDifference(c,mass["tangent_entries"][4],"exp(1/5)")<2e-12&&
          highPrecisionDifference(c,mass["tangent_entries"][7],"exp(-1/5)")<2e-12,
          "Interleaved complex mass integration changed the coordinate map or tangent");

    const auto tiny=c.integrateMpComplexOde({c.parse("I")},{"z"},"t",{c.parse("1+1e-70*I")},
        {c.parse("1"),c.parse("1+1e-45")},c.parse("1e-73"),c.parse("0"),{},100,100,false);
    const auto tinyError=c.sub(c.parse(tiny["entries"].back().get<std::string>()),
        c.parse("1+(1e-70+1e-45)*I"));
    check(tiny["execution"]=="completed"&&std::abs(c.numeric(c.evaluatePoint({tinyError},110).at(0)))<1e-96,
          "Complex ODE failed to retain a sub-binary64 clock and imaginary increment");
    expectInvalid([&]{
        c.integrateMpComplexOde({c.parse("acot(z)")},{"z"},"t",{initial},
            {c.parse("0"),c.parse("1/5")},c.parse("1e-20"),c.parse("1e-20"),{},70,500,false);
    },1);

    ScalarContext poles(true);
    const auto rational=poles.integrateMpComplexOde({poles.parse("1/w")},{"w"},"s",{poles.parse("1")},
        {poles.parse("0"),poles.parse("1/10")},poles.parse("1e-23"),poles.parse("1e-23"),{},70,500,false);
    ScalarContext reference(true);
    check(rational["execution"]=="completed"&&!rational["provenance_conditions"].empty()&&
          highPrecisionDifference(reference,rational["entries"].back(),"sqrt(6/5)")<1e-21,
          "Complex reciprocal lowering failed its exact reference or pole provenance");
    expectInvalid([&]{
        poles.integrateMpComplexOde({poles.parse("1/w")},{"w"},"s",{poles.parse("0")},
            {poles.parse("0"),poles.parse("1/10")},poles.parse("1e-20"),poles.parse("1e-20"),{},70,500,false);
    },2);
}

void complexPrincipalBranchTests() {
    ScalarContext c(true);
    const auto logarithmic=c.integrateMpComplexOde({c.parse("z*log(z)")},{"z"},"t",{c.parse("I")},
        {c.parse("0"),c.parse("1/10")},c.parse("1e-13"),c.parse("1e-13"),{},80,256,true,"radau");
    check(logarithmic["execution"]=="completed"&&logarithmic["tangent_entries"].size()==8&&
          !logarithmic["real_coordinate_provenance_conditions"].empty(),
          "The implicit logarithmic field did not retain its branch guards or analytic tangent");
    ScalarContext reference(true);
    const auto valueError=reference.sub(reference.parse(logarithmic["entries"].back().get<std::string>()),
        reference.parse("exp(I*pi*exp(1/10)/2)"));
    check(std::abs(reference.numeric(reference.evaluatePoint({valueError},100).at(0)))<3e-12,
          "The principal logarithmic field did not reproduce the analytic trajectory");
    check(highPrecisionDifference(reference,logarithmic["tangent_entries"][4],
        "realpart(exp(1/10)*exp(I*pi*exp(1/10)/2)/I)")<3e-12&&
          highPrecisionDifference(reference,logarithmic["tangent_entries"][5],
        "-imagpart(exp(1/10)*exp(I*pi*exp(1/10)/2)/I)")<3e-12&&
          highPrecisionDifference(reference,logarithmic["tangent_entries"][6],
        "imagpart(exp(1/10)*exp(I*pi*exp(1/10)/2)/I)")<3e-12,
          "The analytic Jacobian of the principal log gave an incorrect real tangent");

    ScalarContext roots(true);
    const auto radical=roots.integrateMpComplexOde({roots.parse("sqrt(w)")},{"w"},"s",{roots.parse("3+4*I")},
        {roots.parse("0"),roots.parse("1/5")},roots.parse("1e-26"),roots.parse("1e-26"),{},85,256,true);
    check(radical["execution"]=="completed","The principal square-root field did not integrate");
    const auto rootError=roots.sub(roots.parse(radical["entries"].back().get<std::string>()),
        roots.parse("(2+I+1/10)^2"));
    check(std::abs(roots.numeric(roots.evaluatePoint({rootError},100).at(0)))<2e-24&&
          highPrecisionDifference(roots,radical["tangent_entries"][4],"realpart((2+I+1/10)/(2+I))")<2e-24&&
          highPrecisionDifference(roots,radical["tangent_entries"][6],"imagpart((2+I+1/10)/(2+I))")<2e-24,
          "The square-root branch changed the analytic value or tangent");

    for(const auto& [field,start]:{std::pair{"log(z)","-1"},std::pair{"sqrt(z)","0"}}) {
        ScalarContext cut(true);
        expectInvalid([&]{
            cut.integrateMpComplexOde({cut.parse(field)},{"z"},"t",{cut.parse(start)},
                {cut.parse("0"),cut.parse("1/10")},cut.parse("1e-20"),cut.parse("1e-20"),
                {},80,64,false);
        },2);
    }
    ScalarContext nearCut(true);
    const auto near=nearCut.integrateMpComplexOde({nearCut.parse("log(z)")},{"z"},"t",
        {nearCut.parse("-1+1e-20*I")},{nearCut.parse("0"),nearCut.parse("1e-25")},
        nearCut.parse("1e-40"),nearCut.parse("0"),{},90,64,true);
    check(near["execution"]=="completed","A resolved point just above the branch cut was rejected.");
}
#endif

#ifdef PENTA_HAVE_MPC
void complexMeromorphicRadauTests() {
    ScalarContext c(true);
    const std::string reference="(1/4+I/5)+(1/6+I/7)*t";
    const auto correction=[&](const char* name) {
        const auto fn=std::string(name);
        return "+"+fn+"(z)-"+fn+"("+reference+")";
    };
    const auto equation="(1/6+I/7)-1000*(z-("+reference+"))"+
        correction("tan")+correction("tanh")+correction("sec")+correction("log10");
    const auto report=c.integrateMpComplexOde({c.parse(equation)},{"z"},"t",{c.parse("1/4+I/5")},
        {c.parse("0"),c.parse("1/50")},c.parse("1e-48"),c.parse("0"),{},85,64,false,"radau7");
    ScalarContext comparison(true);
    const auto error=comparison.sub(comparison.parse(report["entries"].back().get<std::string>()),
        comparison.parse("1/4+I/5+(1/6+I/7)/50"));
    check(report["execution"]=="completed"&&report["method"]=="radau_iia_7"&&
          std::abs(comparison.numeric(comparison.evaluatePoint({error},100).front()))<1e-46&&
          !report["real_coordinate_provenance_conditions"].empty(),
          "Stiff complex Radau lost a guarded quotient, branch, or manufactured affine solution.");
    for(const auto& [field,start]:{std::pair{"cot(z)","0"},std::pair{"csch(z)","0"},
                                   std::pair{"log10(z)","-1"}}) {
        ScalarContext pole(true);
        expectInvalid([&]{
            pole.integrateMpComplexOde({pole.parse(field)},{"z"},"t",{pole.parse(start)},
                {pole.parse("0"),pole.parse("1/50")},pole.parse("1e-35"),pole.parse("0"),
                {},85,16,false,"radau7");
        },2);
    }
}
#endif

void reportLimits() {
    ScalarContext c;
    const auto tinyTolerance=c.integrateMpOde({c.parse("y")},{"y"},"t",{c.parse("1")},
        {c.parse("0"),c.parse("1")},c.parse("1e-80"),c.parse("1e-80"),{},15,4096,false);
    check(tinyTolerance["outcome"]=="precision_limit"&&tinyTolerance["rows"]==1&&
          tinyTolerance["evidence"]=="unchecked","roundoff-limited run claimed convergence");
    const auto limited=c.integrateMpOde({c.parse("y")},{"y"},"t",{c.parse("1")},
        {c.parse("0"),c.parse("0.001"),c.parse("1")},c.parse("1e-35"),c.parse("1e-35"),{},80,1,false);
    check(limited["execution"]=="resource_limit"&&limited["rows"]==2,"step limit lost a complete preceding sample");
    expectInvalid([&]{c.integrateMpOde({c.parse("y+a")},{"y"},"t",{c.parse("1")},
        {c.parse("0"),c.parse("1")},c.parse("1e-20"),c.parse("1e-20"),{},80,10,false);},1);
}
}

#include "symbolic_mp_boundary_arc_tests.inc"
#include "symbolic_mp_boundary_tests.inc"

int main() {
    try {
        mpBoundaryArcTests();
        mpBoundaryTests();
        growthTest();
        tinyClockTest();
        backAndTangentTests();
        radauTests();
        seventhOrderRadauTests();
        constantMassTests();
        clockDependentMassTests();
#ifdef PENTA_HAVE_MPC
        complexInverseAndClockMassTests();
#endif
#ifdef PENTA_HAVE_MPC
        complexOdeTests();
        complexPrincipalBranchTests();
        complexMeromorphicRadauTests();
#endif
        reportLimits();
        std::cout<<"MPFR ODE controls passed.\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
