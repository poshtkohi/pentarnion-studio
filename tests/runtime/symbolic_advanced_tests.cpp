#include "runtime/interpreter.hpp"

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

void success(const penta::runtime::ExecutionResult& result) {
    if(result.ok())return;
    for(const auto& message:result.analysis.diagnostics)
        std::cerr<<message.code<<": "<<message.message<<'\n';
    for(const auto& message:result.runtimeDiagnostics)
        std::cerr<<message.code<<": "<<message.message<<'\n';
    throw std::runtime_error("The advanced Studio-language fixture failed.");
}

void native() {
    penta::runtime::InterpreterSession session;
    const auto declared=session.runCell(R"(
        syms x y real;
        record f=sympoly("normalize",(x^2-1)/(x-1),x);
        assert(f.has_value==1);
        assert(symnumeric(f.value,options(x=2))==3);
        record isolated=sympoly("isolate_real",x^2-2,x);
        assert(isolated.verification=="algebraic_certificate_verified");
        mathdisplay(f);
    )");
    success(declared);
    check(declared.outputEvents.size()==1&&declared.outputEvents[0].latex.size()>1,
          "Advanced worksheet report did not use the mathematical output channel.");
    auto used=session.runCell(R"(
        assert(symzero(symfrechet(x^2+y,[x;y],[1;0])-2*x)=="proved");
        symbolic exact_sn=jacobisn(x,1/2);
        assert(symzero(symdiff(exact_sn,x)-jacobicn(x,1/2)*jacobidn(x,1/2))=="proved");
        assert(abs(symnumeric(exact_sn,options(x=1))-0.8030018248956439)<1e-12);
        record d=symstructure("derivations",builtin_algebra("quaternion"));
        assert(d.verification=="algebraic_certificate_verified");
    )");
    success(used);

    success(session.runCell(R"PENTA(
        symbolic_matrix Hess=symfrechet(x^2+3*x*y+y^2,[x;y],options(order=2));
        assert(symzero(Hess(1,1)-2)=="proved" && symzero(Hess(1,2)-3)=="proved");
        assert(symzero(Hess(1,3)-3)=="proved" && symzero(Hess(1,4)-2)=="proved");
        symbolic contracted=symfrechet(x^2*y,[x;y],[x;0],[1;0],[0;1]);
        assert(symzero(contracted-2*x)=="proved");
        symbolic_matrix restricted=symfrechet(symexact("x/x"),x,options(order=3));
        assert(evalf(restricted(1),options(x=1))==0);
    )PENTA"));
    check(!session.runCell("evalf(restricted(1),options(x=0));").ok(),
          "A dense higher derivative must retain an original source exclusion.");
    success(session.runCell("symbolic_matrix high=symfrechet(x^6,x,options(order=6));"
                            "assert(symzero(high(1)-720)==\"proved\");"));
    check(!session.runCell("symfrechet(x,x,options(order=257));").ok(),
          "The derivative rejects orders above 256.");
    check(!session.runCell("symfrechet(x,x,1,1,symdecimal(0.1));").ok(),
          "An approximate direction is refused for an exact third contraction.");

    const auto excluded=session.runCell("symnumeric(f.value,options(x=1));");
    check(!excluded.ok(),"Rational cancellation must preserve the original exclusion.");

    success(session.runCell(R"PENTA(
        syms z complex;
        symbolic unrelated_check=symexact("1/2");
        assert(symnumeric(unrelated_check)==1/2);
        symbolic complex_abs_square=symexact("abs(1+I)^2");
        assert(abs(symnumeric(complex_abs_square)-2)<1e-12);
        symbolic real_abs_square=symexact(abs(x)^2);
        assert(symnumeric(real_abs_square,options(x=-2))==4);
        symbolic typed_zero=symexact(0*(1/x));
        symbolic quoted_zero=symexact("0*(1/x)");
        symbolic typed_log=symexact(0*log(x));
        symbolic quoted_log=symexact("0*log(x)");
        symbolic approximate_zero=symexact("0*approx(1)");
        assert(symzero(approximate_zero)=="unknown");
        assert(symnumeric(typed_zero,options(x=2))==0);
        assert(symnumeric(quoted_zero,options(x=2))==0);
    )PENTA"));
    for(const auto* source:{"symnumeric(typed_zero,options(x=0));","symnumeric(quoted_zero,options(x=0));",
                          "symnumeric(typed_log,options(x=-1));","symnumeric(quoted_log,options(x=-1));"})
        check(!session.runCell(source).ok(),"A simplified zero lost the evaluated operand's domain.");
}

void monitoredDomain() {
    constexpr auto model=R"(
        syms q t real;
        symbolic_model flow=symode(q/q,q,t);
    )";
    using penta::runtime::execute;
    penta::runtime::ExecutionOptions options;
    const auto stamp=std::chrono::steady_clock::now().time_since_epoch().count();
    const auto folder=std::filesystem::temp_directory_path()/("penta-symbolic-domain-"+std::to_string(stamp));
    const struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove_all(path,error); }
    } cleanup{folder};
    options.odeCacheDirectory=folder;
    success(execute(std::string(model)+R"(
        record trajectory=symsolve(flow,[1],options(t0=0,t1=2,sample_step=.6));
        assert(trajectory.guard_monitoring=="root_events_and_samples");
    )",{},options));
    const auto crossing=execute(std::string(model)+R"(
        record trajectory=symsolve(flow,[-1],options(t0=0,t1=2,sample_step=.6));
    )",{},options);
    check(!crossing.ok()&&!crossing.runtimeDiagnostics.empty()&&
          crossing.runtimeDiagnostics.front().message.find("boundary reached at t=1.")!=std::string::npos,
          "The symbolic nonzero crossing must be detected between requested samples.");
    success(execute(R"(
        syms q t real;
        symbolic_model half_line=symode(symassume(q*0+1,q,"nonnegative"),q,t);
        record entering=symsolve(half_line,[0],options(t0=0,t1=0.5,sample_step=0.2));
        assert(entering.guard_monitoring=="root_events_and_samples");
        assert(abs(entering.values(end,1)-0.5)<1e-7);
    )",{},options));
}

void unavailableOperations() {
    success(penta::runtime::execute(R"(
        syms x real;
        record ping=symadvanced("ping");
        assert(ping.execution=="unavailable_provider");
        assert(ping.provider=="none");
        record unavailableIntegral=symadvanced("integrate",exp(-x^2),x);
        assert(unavailableIntegral.execution=="unavailable_provider");
        assert(unavailableIntegral.has_value==0);
        assert(unavailableIntegral.input_graph!="null");
        assert(symzero(symdiff(x^2,x)-2*x)=="proved");
    )"));
}
}

int main() {
    try {
        native();
        monitoredDomain();
        unavailableOperations();
        std::cout<<"Advanced symbolic integration passed.\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}

