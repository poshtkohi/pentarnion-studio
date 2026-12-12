#include "runtime/interpreter.hpp"
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace penta;

void require(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
void success(const runtime::ExecutionResult& result) {
    for(const auto& d:result.analysis.diagnostics)if(d.severity==language::Severity::Error)
        std::cerr<<d.code<<" at "<<d.span.offset<<" "<<d.message<<'\n';
    for(const auto& d:result.runtimeDiagnostics)std::cerr<<d.code<<" at "<<d.span.offset<<" "<<d.message<<'\n';
    require(result.ok(),"Execution failed.");
}
std::size_t formulas(const runtime::ExecutionResult& result) {
    std::size_t count=0;
    for(const auto& event:result.outputEvents)if(event.kind==runtime::OutputEvent::Kind::Mathematics) {
        require(!event.text.empty()&&!event.latex.empty()&&!event.source.empty(),"Incomplete formula event.");
        ++count;
    }
    return count;
}
}

int main() {
    try {
        using namespace penta;
        const auto script=R"P(
syms x y real;
f = 0.1*x+(2*x+y) % inline comment
f
g = diff(f,x);
mathdisplay(g);
assert(symzero(g-symexact(2.1))=="proved");
)P";
        const std::string contractionSetup=
            "tensor<bigint,2,3> A=tensor(bigint(1),[2,3]);"
            "tensor<bigint,3,2> B=tensor(bigint(2),[3,2]);";
        const auto repeatedLiteral=language::analyse(contractionSetup+
            "tensor result=tensor_contract(A,B,[1,1],[2,1]);");
        require(!repeatedLiteral.ok(),"Tensor contraction accepted an axis repeated in a literal vector.");
        const auto mismatchedExtent=language::analyse(contractionSetup+
            "tensor result=tensor_contract(A,B,1,1);");
        require(!mismatchedExtent.ok(),"Tensor contraction accepted incompatible contracted extents.");
        const auto repeatedDynamic=runtime::execute(contractionSetup+
            "matrix selected=[1,1];tensor result=tensor_contract(A,B,selected,[2,1]);");
        require(repeatedDynamic.analysis.ok()&&!repeatedDynamic.ok()&&
            !repeatedDynamic.runtimeDiagnostics.empty()&&repeatedDynamic.runtimeDiagnostics.front().code=="R2550",
            "Tensor contraction did not validate dynamically selected axes.");

        const auto reductionRuntime=runtime::execute(contractionSetup+
            "matrix selected=[1,3];tensor result=tensor_reduce(A,\"mean\",selected);");
        require(reductionRuntime.analysis.ok()&&!reductionRuntime.ok()&&
            !reductionRuntime.runtimeDiagnostics.empty()&&reductionRuntime.runtimeDiagnostics.front().code=="R2550",
            "Tensor reduction did not validate dynamically selected axes.");
        require(!language::analyse(contractionSetup+"tensor result=tensor_reduce(A,\"mode\",1);").ok(),
            "Tensor reduction accepted an unsupported operation.");
        const auto invalidSample=runtime::execute("tensor<bigint,1> sample_tensor=tensor(bigint(8),[1]);"
            "tensor result=tensor_reduce(sample_tensor,\"sample_variance\",1);");
        require(invalidSample.analysis.ok()&&!invalidSample.ok()&&!invalidSample.runtimeDiagnostics.empty()&&
            invalidSample.runtimeDiagnostics.front().code=="R2550",
            "Sample variance needs a runtime diagnostic for a single observation.");
        const auto file=runtime::execute(script);
        success(file);
        require(formulas(file)==3,"Incorrect symbolic statement echoes.");
        runtime::InterpreterSession worksheet;
        const auto cell=worksheet.runCell(script);
        success(cell);
        require(file.output==cell.output,"Script and cell emitted different formulae.");
        const auto console=worksheet.submit("diff(f,x)");
        success(console);
        require(formulas(console)==1&&console.output.size()==1,"Command output was omitted or duplicated.");
        const auto held=worksheet.runCell("m=[x;y];\nfactor(x+y)");
        success(held);
        require(formulas(held)==1,"EOF output was omitted.");
        const auto bad=worksheet.runCell("real incomplete = 4");
        require(bad.status==runtime::ExecutionStatus::StaticError,"Numeric file accepted a missing semicolon.");
        success(worksheet.runCell("assert(symzero(m(2)-y)==\"proved\");"));
        success(worksheet.runCell(R"P(
function symbolic shifted(symbolic u) {
    return u+1;
}
r = shifted(x);
assert(symzero(r-(x+1))=="proved");
a = simplify(x/x);
)P"));
        const auto outside=worksheet.submit("symnumeric(a,options(x=0));");
        require(outside.status==runtime::ExecutionStatus::RuntimeError,"A cancelled denominator lost its domain condition.");
        const auto numeric=worksheet.submit("assert(abs(symnumeric(diff(f,x))-2.1)<1e-14);");
        success(numeric);

        const auto unicode=runtime::execute(R"P(
syms α alpha Δ real;
symbolic mixed=sin(α)+alpha*α+Δ;
symbolic derivative=diff(mixed,α);
assert(symzero(derivative-cos(α)-alpha)=="proved");
assert(symzero(diff(mixed,"α")-derivative)=="proved");
assert(symzero(diff(mixed,alpha)-α)=="proved");
assert(symzero(symexact("sin(α)+alpha*α+Δ")-mixed)=="proved");
assert(symnumeric(derivative,options(α=0,alpha=2))==3);
mathdisplay(derivative);
mathdisplay(diff(sin(α),α));
)P");
        success(unicode);
        require(formulas(unicode)==2 &&
                unicode.outputEvents.back().text=="cos(α)" &&
                unicode.outputEvents.back().latex.find("\\alpha")!=std::string::npos,
                "The Unicode sine derivative did not render with the user's Greek symbol.");
        const auto& unicodeResult=unicode.outputEvents.front();
        require(unicodeResult.text.find("α")!=std::string::npos&&
                unicodeResult.latex.find("\\alpha")!=std::string::npos&&
                unicodeResult.source.find("α")!=std::string::npos&&
                unicodeResult.source.find("alpha")!=std::string::npos,
                "Unicode symbols or their separate ASCII names were lost in output.");
        runtime::InterpreterSession unicodeSession;
        success(unicodeSession.runCell(unicodeResult.source));
        success(unicodeSession.runCell("assert(symnumeric(diff(sin(α),α),options(α=0))==1);"));

        const auto complexValue=runtime::execute(R"P(
syms z complex;
g = z*z;
complex answer = symnumeric(g,options(z=complex(0,1)));
assert(abs(realpart(answer)+1)<1e-14);
)P");
        success(complexValue);
        const auto elementary = runtime::execute(R"P(
use_algebra("A_gamma", gamma=1);
syms x real;
f = cbrt(x)+coth(x)+log1p(x);
assert(abs(symnumeric(f,options(x=1))-(1+coth(1)+log1p(1)))<1e-14);
assert(abs(symnumeric(symexact(atan2(1,x)),options(x=1))-atan(1))<1e-14);
assert(abs(symnumeric(symexact(sin(pi/6)))-0.5)<1e-14);
complex answer = symnumeric(symexact(conj(complex(2,3))));
assert(realpart(answer)==2 && imagpart(answer)==-3);
pentarnion numeric_p = i/2;
pentarnion lifted_p = symnumeric(symexact(tan(numeric_p)));
assert(norm2(lifted_p-tan(numeric_p))<1e-28);
algebra H=builtin_algebra("quaternion");
element<H> numeric_h = H.i/2;
element<H> lifted_h = symnumeric(symexact(cosh(numeric_h)));
assert(algebra_norm(lifted_h-cosh(numeric_h))<1e-14);
mathdisplay(symexact(sec(0)));
)P");
        success(elementary);
        require(formulas(elementary)==1 && elementary.outputEvents.back().latex=="1",
            "Exact worksheet elementary output did not render as a formula.");

        const auto scalarStamp=std::chrono::steady_clock::now().time_since_epoch().count();
        runtime::ExecutionOptions persistedScalars;
        persistedScalars.dataDirectory=std::filesystem::temp_directory_path()/
            ("penta-precision-scalars-"+std::to_string(scalarStamp));
        std::filesystem::create_directory(persistedScalars.dataDirectory);
        const auto exactScalars=runtime::execute(R"P(
function rational add_third(rational input_value) {
    return input_value+rational(1,3);
}
bigint large=bigint("2^100+1");
rational saved_fraction=add_third(large-bigint("2^100"));
save("precision.pws","large","saved_fraction");
large=0;
saved_fraction=0;
load("precision.pws","large","saved_fraction");
assert(large==bigint("2^100+1") && saved_fraction==rational(4,3));
assert(large>9007199254740993);
mathdisplay(saved_fraction);
)P",{},persistedScalars);
        std::filesystem::remove(persistedScalars.dataDirectory/"precision.pws");
        success(exactScalars);
        require(formulas(exactScalars)==1,"A rational result needs a typeset formula.");
        const auto copiedScalar=runtime::execute(exactScalars.outputEvents.back().source);
        success(copiedScalar);
        require(copiedScalar.outputEvents.back().latex==exactScalars.outputEvents.back().latex,
            "Copy Source did not reproduce the exact rational.");
        const auto inexactConversion=runtime::execute("rational forbidden=0.1;");
        require(inexactConversion.status==runtime::ExecutionStatus::StaticError,
            "Implicit narrowing accepted a binary64 real as a rational.");
        const auto fractionalInteger=runtime::execute("bigint forbidden=bigint(\"1/2\");");
        require(fractionalInteger.status==runtime::ExecutionStatus::RuntimeError,
            "bigint accepted a nonintegral numerator.");

        const auto precision=runtime::execute(R"P(
symbolic value=vpa("1.234567890123456789012345678901234567890123456789",100);
mathdisplay(value);
)P");
        if(precision.ok()) {
            require(formulas(precision)==1,"MPFR result did not use the formula event.");
            const auto tensorOde=runtime::execute(R"P(
syms x t real;
symbolic_model still=symode(0*x,[x],t);
tensor<rational,2> clock=tensor((rational(0,1),rational(1,3)),[2],"rational");
record held=mpodesolve(still,mpreal("1e60+1",95),clock);
assert(held.execution=="completed" && held.digits==95 && held.has_tensor_values==1);
assert(held.has_tensor_tangent==0 && held.has_tensor_growth_rates==0);
assert(held.values_tensor(2,1)-mpreal("1e60",95)==1);
record opted=mpodesolve(still,1,[0;1],options(tensor_outputs=1));
assert(opted.has_tensor_values==1 && opted.t_tensor(2)==1);
record omitted=mpodesolve(still,1,clock,options(tensor_outputs=0));
assert(omitted.has_tensor_values==0 && evalf(omitted.values(2,1))==1);
)P");
            success(tensorOde);
            const auto unboundSensitivity=runtime::execute(R"P(
syms x t rate real;
symbolic_model model=symode(rate*x,x,t);
record unresolved=mpodesolve(model,1,[0;1],options(sensitivity=rate));
)P");
            require(unboundSensitivity.status==runtime::ExecutionStatus::RuntimeError&&
                    !unboundSensitivity.runtimeDiagnostics.empty()&&
                    unboundSensitivity.runtimeDiagnostics.front().message.find("distinct bound parameters")!=std::string::npos,
                "MPFR sensitivity accepted a parameter without a binding.");
            const auto duplicateSensitivity=runtime::execute(R"P(
syms x t rate real;
symbolic_model model=symode(rate*x,x,t);
record unresolved=mpodesolve(model,1,[0;1],options(parameters=options(rate=0),sensitivity=[rate;rate]));
)P");
            require(duplicateSensitivity.status==runtime::ExecutionStatus::RuntimeError,
                "MPFR sensitivity accepted a repeated parameter column.");
            const auto badOdeTensor=runtime::execute(R"P(
syms x t real;
symbolic_model still=symode(0*x,[x],t);
tensor<bigint,2,2> bad_times=tensor(bigint(1),[2,2]);
record unsupported=mpodesolve(still,1,bad_times);
)P");
            require(badOdeTensor.status==runtime::ExecutionStatus::StaticError,
                "MPFR ODE accepted a matrix-shaped precision tensor as a clock vector.");
            const auto storedPoint=runtime::execute(R"P(
mpreal low=mpreal("1/3",5,"down");
mpreal high=mpreal("1/3",5,"up");
assert(low < rational(1,3) && high > rational(1,3));
assert(low != high && low==mpreal(low,80));
save("precision.pws","low");
low=high;
load("precision.pws","low");
assert(low<high);
mathdisplay(low);
)P",{},persistedScalars);
            std::filesystem::remove(persistedScalars.dataDirectory/"precision.pws");
            success(storedPoint);
            require(formulas(storedPoint)==1,"Saved MPFR result needs a typeset formula.");
            const auto copiedPoint=runtime::execute(storedPoint.outputEvents.back().source);
            success(copiedPoint);
            require(copiedPoint.outputEvents.back().latex==storedPoint.outputEvents.back().latex,
                "Copy Source changed the point or its precision.");
            const auto& event=precision.outputEvents.back();
            require(event.text.find("1.234567890123456789012345678901234567890123456789")!=std::string::npos,
                    "MPFR output lost decimal input digits.");
            const auto copied=runtime::execute(event.source);
            success(copied);
            require(copied.outputEvents.back().text==event.text,"Copy Source narrowed the MPFR coefficient.");

            const auto ordinary=runtime::execute(R"P(
% Operators retain the precision of an explicitly created point.
integer exact_integer=9007199254740993;
symbolic anchor=vpa("9007199254740992",70);
symbolic sum_value=anchor+exact_integer;
symbolic low_bit=sum_value-2*anchor;
record held=ratapprox(low_bit,1);
assert(held.input_kind=="stored_mpfr" && evalf(low_bit)==1);

% A stored real contributes its actual binary64 bits.
real stored_real=0.1;
symbolic binary_gap=(anchor+stored_real)-(anchor+symexact("0.1"));
assert(evalf(binary_gap)>0);

% Working precision affects ordinary operations. Explicit vpa sets its own.
symbolic coarse=vpa("2^60",5);
symbolic advanced=coarse+1;
symbolic rounded_away=advanced-coarse;
assert(evalf(rounded_away)==0);
symbolic exact_route=vpa((coarse+1)-coarse,70);
assert(evalf(exact_route)==1);

% The more precise operand selects the policy. A conflicting tie is symmetric.
symbolic lower=vpa("1/3",5,"down");
symbolic upper=vpa("1/3",5,"up");
symbolic forward=lower+upper;
symbolic reversed=upper+lower;
symbolic expected_tie=vpa(lower+upper,5,"nearest_even");
assert(symtext(forward)==symtext(reversed) && symtext(forward)==symtext(expected_tie));
symbolic fine=vpa("1/11",70,"up");
symbolic mixed=fine+lower;
symbolic expected_high=vpa(fine+lower,70,"up");
assert(symtext(mixed)==symtext(expected_high));

% Mix a point matrix with a stored ordinary matrix and preserve indexed points.
symbolic_matrix pmat=vpa(symexactmatrix("[2^60,3;4,5]"),70);
matrix swap_cols=[0,1;1,0];
symbolic_matrix swapped=pmat*swap_cols;
symbolic recovered=swapped(1,2)+1;
symbolic increment=recovered-pmat(1,1);
record indexed=ratapprox(increment,1);
assert(indexed.input_kind=="stored_mpfr" && evalf(increment)==1);
assert(evalf(swapped(2,1))==5);
record exponential=mpexpm(symexactmatrix("[0,1;0,0]"),70);
symbolic frozen_coefficient=exponential.value(1,2);
symbolic solver_delta=(frozen_coefficient+symexact("1e-30"))-frozen_coefficient;
record solver_point=ratapprox(solver_delta,1);
assert(solver_point.input_kind=="stored_mpfr" && abs(evalf(solver_delta)/1e-30-1)<1e-14);

% The unresolved expression stays symbolic and can still be bound later.
syms x real;
symbolic unfixed=anchor+x-anchor;
assert(evalf(unfixed,options(x=7))==7);

)P");
            success(ordinary);
            success(worksheet.runCell("symbolic stored_point=vpa(\"2^60\",5);"));
            success(worksheet.runCell("symbolic rounded_value=stored_point+1;"));
            success(worksheet.submit("assert(evalf(rounded_value-stored_point)==0);"));
            const auto guarded=runtime::execute(R"P(
syms guard_coordinate real;
symbolic guarded=(vpa(1,65)*guard_coordinate)/guard_coordinate;
assert(evalf(guarded,options(guard_coordinate=1))==1);
evalf(guarded,options(guard_coordinate=0));
)P");
            require(guarded.status==runtime::ExecutionStatus::RuntimeError&&
                !guarded.runtimeDiagnostics.empty()&&guarded.runtimeDiagnostics.front().message.find("condition")!=std::string::npos,
                "Precision promotion dropped the domain of an open expression.");

            const auto complexPromotion=runtime::execute(R"P(
% A stored complex value promotes both binary64 coordinates.
symbolic tiny=vpa("1e-75*I",150);
complex stored_complex=complex(0.1,-0.2);
symbolic together=tiny+stored_complex;
symbolic imaginary_delta=together-vpa(stored_complex,150);
complex observed=evalf(imaginary_delta);
assert(realpart(observed)==0 && abs(imagpart(observed)/1e-75-1)<1e-14);

% Grouped algebra products remain ordered, with multiprecision coefficients.
algebra H=builtin_algebra("quaternion");
u=symfromcomponents(symexactmatrix("[0;1;0;0]"),H);
v=symfromcomponents(symexactmatrix("[0;0;1;0]"),H);
p=vpa(u,100);
w=p*v;
reverse_order=v*p;
symbolic_matrix coeffs=symcomponents(w);
symbolic_matrix flipped=symcomponents(reverse_order);
record point_coeff=ratapprox(coeffs(4),1);
assert(point_coeff.input_kind=="stored_mpfr");
assert(evalf(coeffs(4))==1 && evalf(flipped(4))==-1);

)P");
            if(complexPromotion.ok()||complexPromotion.runtimeDiagnostics.empty()||
               complexPromotion.runtimeDiagnostics.front().message.find("optional GNU MPC backend")==std::string::npos)
                success(complexPromotion);
            runtime::ExecutionOptions saved;
            const auto nonce=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
            saved.dataDirectory=std::filesystem::temp_directory_path()/("penta-precision-roundtrip-"+nonce);
            std::filesystem::create_directory(saved.dataDirectory);
            const auto restoredPoint = runtime::execute(R"P(
symbolic coarse=vpa("2^60",5,"up");
symbolic_matrix original=vpa(symexactmatrix("[2^60,1;2,3]"),70);
save("promoted.pws","coarse","original");
coarse=vpa(0,70);
original=vpa(symexactmatrix("[0,0;0,0]"),5);
load("promoted.pws","coarse","original");
symbolic incremented=coarse+1;
symbolic increment=incremented-coarse;
record measured=ratapprox(increment,1);
symbolic explicit_shift=vpa(coarse+1,5,"up");
symbolic expected_increment=vpa(explicit_shift-coarse,70);
assert(measured.input_kind=="stored_mpfr" && evalf(increment)>0);
assert(evalf(increment)==evalf(expected_increment));
symbolic point_increment=original(1,1)+1-original(1,1);
assert(evalf(point_increment)==1);
)P",{},saved);
            std::filesystem::remove(saved.dataDirectory/"promoted.pws");
            success(restoredPoint);
            const auto restored=runtime::execute(R"P(
symbolic large_integer=symexact("2^10000")+1;
symbolic point=vpa("1.234567890123456789012345678901234567890123456789",100);
string original_point=symtext(point);
save("precision.pws","large_integer","point");
large_integer=symexact(0);
point=vpa(0,2);
load("precision.pws","large_integer","point");
assert(symzero(large_integer-symexact("2^10000")-1)=="proved");
assert(symtext(point)==original_point);
)P",{},saved);
            std::filesystem::remove(saved.dataDirectory/"precision.pws");
            std::filesystem::remove(saved.dataDirectory);
            success(restored);
        } else {
            require(!precision.runtimeDiagnostics.empty()&&
                precision.runtimeDiagnostics.front().message.find("optional MPFR backend")!=std::string::npos,
                "The enabled precision path failed unexpectedly.");
        }

        {
            runtime::ExecutionOptions saved;
            const auto stamp=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
            saved.dataDirectory=std::filesystem::temp_directory_path()/("penta-exact-matrices-"+stamp);
            std::filesystem::create_directory(saved.dataDirectory);
            const auto restored=runtime::execute(R"P(
use_algebra("A_gamma",gamma=1);
symbolic_matrix A=symexactmatrix("[9007199254740993,1/3;0.1,2^512+1]");
p=symfromcomponents(symexactmatrix("[0;1;0;0;0]"));
symbolic_matrix lhs=symoperator(p,"left");
symbolic_matrix rhs=symoperator(p,"right");
save("exact.pws","A","p","lhs","rhs");
A=symexactmatrix("[0,0;0,0]");
load("exact.pws","A","p","lhs","rhs");
assert(symzero(A(1,1)-symexact("9007199254740992")-1)=="proved");
assert(symzero(A(2,2)-symexact("2^512")-1)=="proved");
assert(symzero(A(1,2)-symexact("1/3"))=="proved");
assert(symzero(lhs(4,3)*sqrt(2)-1)=="proved");
assert(symzero(rhs(4,3)*sqrt(2)+1)=="proved");
assert(symzero(lhs(5,3)-rhs(5,3)-sqrt(2))=="proved");
symbolic_matrix B=symexactmatrix("[1+I,2;I,0]","complex");
symbolic_matrix G=B'*B;
symbolic_matrix ordinary=B.';
assert(symzero(G(1,1)-3)=="proved");
assert(symzero(G(1,2)-symexact("2-2*I"))=="proved");
assert(symzero(G(2,1)-symexact("2+2*I"))=="proved");
assert(symzero(ordinary(1,2)-symexact("I"))=="proved");
mathdisplay(lhs);
)P",{},saved);
            std::filesystem::remove(saved.dataDirectory/"exact.pws");
            std::filesystem::remove(saved.dataDirectory);
            success(restored);
        }
        for(const auto* program:{
            "use_algebra(\"A_gamma\",gamma=1); p=symfromcomponents(symexactmatrix(\"[1;0;0;0;0]\")); symoperator(p,\"both\");",
            "use_algebra(\"A_gamma\",gamma=1); real stored=0.1; p=symfromcomponents(symexact([stored;0;0;0;0])); symoperator(p,\"left\");",
            "use_algebra(\"A_gamma\",gamma=1); syms x real; p=symfromcomponents([assume(x,x,\"positive\");0;0;0;0]); symbolic_matrix L=symoperator(p,\"left\"); symnumeric(L,options(x=-1));"
        })
            require(runtime::execute(program).status==runtime::ExecutionStatus::RuntimeError,
                    "Exact operators must check their side, coefficient domain and assumptions.");

        const auto mpComplex=runtime::execute(R"P(
symbolic stored_complex=vpa("1+1e-70*I",100);
syms z complex;
symbolic computed=vpa(z*z,100,options(z=stored_complex));
complex narrowed=evalf(computed);
assert(realpart(narrowed)==1 && abs(imagpart(narrowed)/2e-70-1)<1e-15);
complex literal=evalf(vpa("sqrt(-1)+0*I",100));
assert(realpart(literal)==0 && imagpart(literal)==1);
mathdisplay(computed);
)P");
        if(mpComplex.ok()) {
            require(formulas(mpComplex)==1,"Complex MP output did not emit a mathematical result.");
            const auto original=mpComplex.outputEvents.back();
            const auto copied=runtime::execute(original.source);
            success(copied);
            require(copied.outputEvents.back().text==original.text,"Copy Source lost complex multiprecision coordinates.");
            runtime::ExecutionOptions persisted;
            const auto stamp=std::chrono::steady_clock::now().time_since_epoch().count();
            persisted.dataDirectory=std::filesystem::temp_directory_path()/("penta-mpc-"+std::to_string(stamp));
            std::filesystem::create_directory(persisted.dataDirectory);
            const auto restored=runtime::execute(R"P(
symbolic packed=vpa("1.123456789012345678901234567890+1e-70*I",100);
string expected=symtext(packed);
symbolic_matrix coordinates=vpa(symexactmatrix("[1+1e-70*I,I;0,2-I]","complex"),100);
string matrix_source_before=symtext(coordinates);
save("complex.pws","packed","coordinates");
packed=vpa("I",10);
coordinates=symexactmatrix("[0]","complex");
load("complex.pws","packed","coordinates");
assert(symtext(packed)==expected);
assert(symtext(coordinates)==matrix_source_before);
complex selected=evalf(coordinates(2,2));
assert(realpart(selected)==2 && imagpart(selected)==-1);
)P",{},persisted);
            std::filesystem::remove(persisted.dataDirectory/"complex.pws");
            std::filesystem::remove(persisted.dataDirectory);
            success(restored);
        } else {
            require(!mpComplex.runtimeDiagnostics.empty()&&
                (mpComplex.runtimeDiagnostics.front().message.find("optional GNU MPC backend")!=std::string::npos||
                 mpComplex.runtimeDiagnostics.front().message.find("optional MPFR backend")!=std::string::npos),
                "The complex precision path failed unexpectedly.");
        }

        const auto clockTransform=runtime::execute(R"P(
syms s z t tau real;
symbolic_model scalar_flow=symode(s,[s],t);
symbolic_chart regular_chart=symcoords(scalar_flow,"custom",options(coordinates=[z],forward=[z],inverse=[s]));
symbolic_model physical_clock=symtransform(scalar_flow,regular_chart,options(clock_rate=z,time=tau));
mathdisplay(physical_clock);
)P");
        success(clockTransform);
        require(formulas(clockTransform)==1,"A transformed physical clock should render in one result.");
        const auto originalClock=clockTransform.outputEvents.back();
        const auto checkedClock=runtime::execute(originalClock.source);
        success(checkedClock);
        require(checkedClock.outputEvents.back().text==originalClock.text,
            "Copied time transformation lost the physical clock, orientation or state equations.");

        const auto domainWorkflow=R"P(
syms xa real;
symbolic branch=assume(sqrt(xa^2),xa+1/2,"nonpositive");
symbolic replacement=assume(xa+2,xa,"positive");
symbolic substituted=symsubs(xa^2,xa,replacement);
symbolic composed=symcompose(xa^2,[xa],[replacement]);
assert(symzero(branch+xa)=="proved");
assert(symnumeric(substituted,options(xa=1))==9);
assert(symnumeric(composed,options(xa=1))==9);
mathdisplay(substituted);
)P";
        const auto domainScript=runtime::execute(domainWorkflow);
        success(domainScript);
        require(formulas(domainScript)==1&&!domainScript.outputEvents.back().views.empty(),
                "The specialized domain must be visible in math output.");
        runtime::InterpreterSession assumptionSheet;
        const auto domainCell=assumptionSheet.runCell(domainWorkflow);
        success(domainCell);
        require(domainCell.output==domainScript.output,"Worksheet and program specialized differently.");
        for (const auto* source:{"symnumeric(substituted,options(xa=-1));",
                                 "symnumeric(composed,options(xa=-1));"})
            require(assumptionSheet.submit(source).status==runtime::ExecutionStatus::RuntimeError,
                    "A replacement guard was substituted a second time.");
        const auto contradiction=assumptionSheet.runCell(
            "symbolic incompatible=assume(assume(xa,xa-1,\"nonnegative\"),3*xa-3,\"negative\");");
        require(contradiction.status==runtime::ExecutionStatus::RuntimeError&&
                !contradiction.runtimeDiagnostics.empty()&&
                contradiction.runtimeDiagnostics.front().message.find("Contradictory symbolic conditions")!=std::string::npos,
                "A contradictory rational interval needs an explicit domain diagnostic.");
        runtime::InterpreterSession copiedDomain;
        success(copiedDomain.runCell(domainScript.outputEvents.back().source));
        success(copiedDomain.submit("assert(symnumeric(copied_result,options(xa=1))==9);"));
        require(copiedDomain.submit("symnumeric(copied_result,options(xa=-1));").status==
                    runtime::ExecutionStatus::RuntimeError,
                "Copy Source lost the replacement-domain condition.");

        const auto conditionProgram=R"P(
syms xa real;
record negative_x=sympredicate("lt",xa);
record middle_x=sympredicate("and",sympredicate("ge",xa),sympredicate("le",xa,1));
record response=sympiecewise(negative_x,1/xa,middle_x,xa^2,1);
assert(symtruth(middle_x)=="unknown");
assert(symtruth(middle_x,options(xa="1/2"))=="true");
assert(symtruth(sympredicate("not",middle_x),options(xa=2))=="true");
record boundary=symselect(response,options(xa=0));
assert(boundary.status=="selected" && boundary.branch==2);
assert(symzero(boundary.value)=="proved");
record inside=symselect(response,options(xa="1/2"));
assert(symzero(inside.value-symexact("1/4"))=="proved");
record unknown_case=symselect(response);
assert(unknown_case.status=="unresolved" && unknown_case.has_value==0);
record fallback=symselect(response,options(xa=2));
assert(fallback.status=="otherwise" && fallback.branch==0);
record equality=sympredicate("eq",xa,1/10);
assert(symtruth(equality,options(xa="1/10"))=="true");
assert(symtruth(equality,options(xa=0.1))=="false");
record guard=sympredicate("eq",xa/xa,1);
assert(symtruth(guard,options(xa=0))=="unknown");
mathdisplay(inside.value);
)P";
        const auto checkedConditions=runtime::execute(conditionProgram);
        success(checkedConditions);
        require(formulas(checkedConditions)==1,"Conditional selection must expose a typed symbolic value.");
        runtime::InterpreterSession conditionalSheet;
        const auto checkedConditionalCell=conditionalSheet.runCell(conditionProgram);
        success(checkedConditionalCell);
        require(checkedConditionalCell.output==checkedConditions.output,"Conditional worksheet and program results differ.");

        const auto conditionStamp=std::chrono::steady_clock::now().time_since_epoch().count();
        runtime::ExecutionOptions persistedConditions;
        persistedConditions.dataDirectory=std::filesystem::temp_directory_path()/
            ("penta-conditions-"+std::to_string(conditionStamp));
        std::filesystem::create_directory(persistedConditions.dataDirectory);
        const auto roundTrip=runtime::execute(std::string(conditionProgram)+R"P(
save("conditions.pws","response","middle_x");
response=sympiecewise(negative_x,42,7);
middle_x=sympredicate("lt",xa);
load("conditions.pws","response","middle_x");
assert(symtruth(middle_x,options(xa="1/2"))=="true");
record restored_case=symselect(response,options(xa="1/2"));
assert(symzero(restored_case.value-symexact("1/4"))=="proved");
)P",{},persistedConditions);
        std::filesystem::remove(persistedConditions.dataDirectory/"conditions.pws");
        std::filesystem::remove(persistedConditions.dataDirectory);
        success(roundTrip);


        const auto tensorRoundTrip=runtime::execute(R"P(
bigint sample=bigint("2^100")+1;
tensor<bigint,2,2> cells=tensor(sample,[2,2]);
cells(2,1)=3;
tensor<bigint,2,2> original=cells;
save("precision-tensor.pws","cells");
cells(:,1)=0;
assert(original!=cells);
load("precision-tensor.pws","cells");
assert(original==cells);
assert(cells(2,1)==3 && cells(1,1)==sample);
record wrapped=options(data=rational(2,6));
assert(rational(1,3)==wrapped.data);
gaussian_rational center=gaussian_rational("2^100+I/3");
tensor<gaussian_rational,2> complex_cells=tensor(center,[2]);
complex_cells(2)=gaussian_rational("1/7-I");
tensor<gaussian_rational,2> original_complex=complex_cells;
save("gaussian-tensor.pws","complex_cells","center");
complex_cells(:)=0;
center=0;
load("gaussian-tensor.pws","complex_cells","center");
assert(complex_cells==original_complex);
assert(realpart(center)==bigint("2^100") && imagpart(center)==rational("1/3"));
)P",{},persistedScalars);
        std::filesystem::remove(persistedScalars.dataDirectory/"gaussian-tensor.pws");
        std::filesystem::remove(persistedScalars.dataDirectory/"precision-tensor.pws");
        success(tensorRoundTrip);
        std::filesystem::remove(persistedScalars.dataDirectory);
        const auto copyable=runtime::execute(R"P(
use_algebra("A_gamma", gamma=1);
syms x t real;
r = simplify(x/x);
r
mathdisplay(symeq(x,r));
M = symode(2*x,[x],t);
M
Q = symelement("Q");
Q
C = symcoords(M,"cartesian");
C
mathdisplay(symtransform(M,C));
)P");
        success(copyable);
        require(formulas(copyable)==6,"Expected six copyable formula results.");
        for(const auto& event:copyable.outputEvents)if(event.kind==runtime::OutputEvent::Kind::Mathematics) {
            auto restored=runtime::execute(event.source);
            if(!restored.ok())std::cerr<<"Generated source:\n"<<event.source<<'\n';
            success(restored);
            require(formulas(restored)==1,"Copied source did not reproduce a symbolic result.");
        }

        success(runtime::execute(R"P(
syms gamma_formal x y real;
p=symfromcomponents([x;y;0;0;0],options(gamma=gamma_formal));
square=symcomponents(p*p);
assert(symzero(square(1)-(x^2-y^2))=="proved");
assert(symzero(square(2)-2*x*y)=="proved");
pentarnion sample=symnumeric(p,options(gamma_formal=1,x=2,y=3));
assert(norm2(sample-(2+3*i))<1e-24);
)P"));

        const auto coordinateRendering=runtime::execute(R"P(
syms tau s theta1 phi r1 real;
model=symode([sqrt(2)*s;sin(theta1);phi;r1],[s;theta1;phi;r1],tau);
mathdisplay(model);
ratio=simplify(phi/theta1^2);
mathdisplay(ratio);
display(symcode(model));
)P");
        success(coordinateRendering);
        require(formulas(coordinateRendering)==2,"Expected an equation system and a ratio.");
        const auto& system=coordinateRendering.outputEvents.at(0);
        require(system.latex.starts_with("\\begin{aligned}")&&system.latex.ends_with("\\end{aligned}")&&
                system.latex.find("\\frac{\\mathrm{d}s}{\\mathrm{d}\\tau} &=")!=std::string::npos&&
                system.latex.find("\\frac{\\mathrm{d}\\theta_{1}}{\\mathrm{d}\\tau} &=")!=std::string::npos&&
                system.latex.find("\\frac{\\mathrm{d}\\phi}{\\mathrm{d}\\tau} &=")!=std::string::npos&&
                system.latex.find("\\frac{\\mathrm{d}r_{1}}{\\mathrm{d}\\tau} &=")!=std::string::npos&&
                system.latex.find("\\sqrt{2}")!=std::string::npos&&system.latex.find('*')==std::string::npos,
                "Coordinate LaTeX should use derivative fractions and typeset products.");
        require(system.text.find("ds/d(tau)")!=std::string::npos&&
                system.text.find("d(theta1)/d(tau)")!=std::string::npos&&
                system.text.find("theta1'")==std::string::npos,
                "Plain worksheet output should use derivatives with the actual time variable.");
        require(coordinateRendering.outputEvents.at(2).text.find("state_1' =")!=std::string::npos,
                "Generated Studio ODE source should retain executable prime notation.");
        const auto& domain=coordinateRendering.outputEvents.at(1).views.at(0);
        require(domain.title=="Domain conditions"&&domain.latex.find("\\theta_{1}")!=std::string::npos&&
                domain.latex.find("\\neq")!=std::string::npos&&domain.text.find("theta1")!=std::string::npos&&
                domain.text.find("≠ 0")!=std::string::npos,
                "Domain conditions should have typeset and readable text representations.");

        const auto elementRendering=runtime::execute(R"P(
use_algebra("A_gamma", gamma=1);
syms x y real;
p=symfromcomponents([2;x+y;-1;0;sqrt(2)]);
mathdisplay(p);
mathdisplay(symcomponents(p));
)P");
        success(elementRendering);
        require(formulas(elementRendering)==2,"Expected an algebra element and its coefficient vector.");
        const auto& element=elementRendering.outputEvents.at(0);
        require(element.latex.starts_with("2 + ")&&
                element.latex.find("\\left(")!=std::string::npos&&
                element.latex.find(" - j")!=std::string::npos&&
                element.latex.find("\\sqrt{2}")!=std::string::npos&&
                element.latex.find("\\ell")!=std::string::npos&&
                element.latex.find("\\begin{bmatrix}")==std::string::npos,
                "Algebra elements should display as a signed sum in their basis.");
        require(elementRendering.outputEvents.at(1).latex.starts_with("\\begin{bmatrix}"),
                "Explicitly requested coefficients should still display as a matrix.");

        const auto caputoStamp=std::chrono::steady_clock::now().time_since_epoch().count();
        runtime::ExecutionOptions caputoOptions;
        caputoOptions.dataDirectory=std::filesystem::temp_directory_path()/
            ("penta-caputo-model-"+std::to_string(caputoStamp));
        std::filesystem::create_directory(caputoOptions.dataDirectory);
        constexpr auto modelSource=R"P(
syms s t real;
record problem=fdemodel(-s,s,t,1,options(alpha="1/2",t0=2));
mathdisplay(problem);
symbolic difference=caputodiff(3*t^2+7,t,"1/2",2)-3*caputodiff(t^2,t,"1/2",2);
assert(symzero(difference)=="proved");
assert(symzero(caputodiff(s,t,"1/2",2))=="proved");
mathdisplay(caputodiff(t^2,t,"1/2",2));
)P";
        runtime::InterpreterSession caputoSession;
        const auto caputo=caputoSession.runCell(modelSource,{},caputoOptions);
        success(caputo);
        require(formulas(caputo)==2 &&
                caputo.outputEvents.at(0).latex.find("D_{2}^{\\frac{1}{2}}")!=std::string::npos &&
                caputo.outputEvents.at(0).text.find("s(2) = 1")!=std::string::npos &&
                caputo.outputEvents.at(1).latex.find("D_{2}^{\\frac{1}{2}}")!=std::string::npos,
                "Caputo model or formal derivative lost its order, lower terminal or initial data.");
        const auto nearUnitCaputo=runtime::execute(R"P(
syms s t real;
record model=fdemodel(-s,s,t,1,options(alpha=(0.9999999999999999999),t0=(-2.125)));
assert(model.alpha!="1");
mathdisplay(model);
mathdisplay(caputodiff(t^2,t,(0.9999999999999999999),(-2.125)));
)P");
        success(nearUnitCaputo);
        require(formulas(nearUnitCaputo)==2 &&
                nearUnitCaputo.outputEvents.front().latex.find("9999999999999999999")!=std::string::npos &&
                nearUnitCaputo.outputEvents.back().latex.find("9999999999999999999")!=std::string::npos,
                "A near-unit direct decimal lost its fractional order before symbolic validation.");
        const auto caputoCopied=runtime::execute(caputo.outputEvents.front().source);
        success(caputoCopied);
        require(!caputoCopied.outputEvents.empty() &&
                caputoCopied.outputEvents.back().latex==caputo.outputEvents.front().latex,
                "Copy Source changed the Caputo model.");
        success(caputoSession.runCell("save(\"caputo.pws\",\"problem\"); clear problem;",{},caputoOptions));
        success(caputoSession.runCell("load(\"caputo.pws\",\"problem\");",{},caputoOptions));
        const auto reopenedCaputo=caputoSession.runCell("mathdisplay(problem.equations);",{},caputoOptions);
        success(reopenedCaputo);
        require(reopenedCaputo.outputEvents.back().latex==caputo.outputEvents.front().latex,
                "The archived Caputo model did not restore its equations.");
        std::filesystem::remove(caputoOptions.dataDirectory/"caputo.pws");
        std::filesystem::remove(caputoOptions.dataDirectory);
        const auto forbiddenOde=runtime::execute(std::string(modelSource)+"symbolic_model ode_model=symode(problem.equations,s,t);");
        require(forbiddenOde.status==runtime::ExecutionStatus::RuntimeError &&
                !forbiddenOde.runtimeDiagnostics.empty() &&
                forbiddenOde.runtimeDiagnostics.back().message.find("Caputo")!=std::string::npos,
                "An ordinary ODE accepted Caputo equations implicitly.");

        const auto plots=runtime::execute("real r=2; display(r); figure(1); plot([1,2],[3,4]);");
        success(plots);
        require(plots.output.size()==1&&formulas(plots)==0&&!plots.figureActions.empty(),"Numeric/plot workflow regressed.");

        runtime::ExecutionOptions absent;
        absent.numericModuleDirectory=std::filesystem::temp_directory_path()/"pentarnion-no-symbolic-test-module";
        const auto ordinary=runtime::execute("display(123);",{},absent);
        success(ordinary);
        const auto unavailable=runtime::execute("syms x real;",{},absent);
        require(unavailable.status==runtime::ExecutionStatus::RuntimeError&&!unavailable.runtimeDiagnostics.empty()&&
            unavailable.runtimeDiagnostics.front().message.find("optional symbolic workflow module")!=std::string::npos,
            "Disabled module did not provide a useful diagnostic.");
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
