#include "ide/worksheet_format.hpp"
#include "runtime/interpreter.hpp"

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using namespace penta;

void require(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

void success(const runtime::ExecutionResult& result) {
    for(const auto& diagnostic:result.analysis.diagnostics)
        if(diagnostic.severity==language::Severity::Error)
            std::cerr<<diagnostic.code<<" at "<<diagnostic.span.offset<<" "<<diagnostic.message<<'\n';
    for(const auto& diagnostic:result.runtimeDiagnostics)
        std::cerr<<diagnostic.code<<" at "<<diagnostic.span.offset<<" "<<diagnostic.message<<'\n';
    require(result.ok(),"Execution failed.");
}

void explicitAlgebraRequired(const runtime::ExecutionResult& result, std::string_view guidance) {
    require(result.status==runtime::ExecutionStatus::StaticError&&
        !result.analysis.diagnostics.empty()&&result.analysis.diagnostics.front().code=="E2561"&&
        result.analysis.diagnostics.front().message.find(guidance)!=std::string::npos,
        "A missing symbolic declaration or algebra choice was accepted or reported without guidance.");
}

void incompatibleAlgebras(const runtime::ExecutionResult& result) {
    require(result.status==runtime::ExecutionStatus::RuntimeError&&!result.runtimeDiagnostics.empty()&&
        result.runtimeDiagnostics.front().message.find("algebra")!=std::string::npos,
        "An incompatible symbolic algebra was accepted or failed without an algebra diagnostic.");
}
void fractionalEquationRecording() {
    constexpr std::string_view source=R"P(
use_algebra("A_gamma",gamma=1);
ode bracketed_clock(t,pentarnion p;pentarnion C) {
    p'=(C*p)*p-C*(p*p);
}
pentarnion start_value=1+j/2;
record caputo_problem=fdemodel(bracketed_clock,start_value,options(alpha="1/2",t0=2));
mathdisplay(caputo_problem);
)P";
    const auto result=runtime::execute(source);
    success(result);
    require(result.outputEvents.size()==1 &&
            result.outputEvents.front().kind==runtime::OutputEvent::Kind::Mathematics,
            "The typed fractional model did not produce a mathematical event.");
    const auto& event=result.outputEvents.front();
    require(event.latex.find("D_{2}^{\\frac{1}{2}}")!=std::string::npos && !event.views.empty(),
            "The expanded Caputo equations or their original view were missing.");
    const auto& original=event.views.front();
    require(original.title=="Original equation" &&
            original.text.find("(C*p)*p-C*(p*p)")!=std::string::npos &&
            original.latex.find("\\left(C\\,\\cdot\\,p\\right)\\,\\cdot\\,p")!=std::string::npos &&
            original.latex.find("C\\,\\cdot\\,\\left(p\\,\\cdot\\,p\\right)")!=std::string::npos,
            "The typed algebra source or LaTeX reassociated an ordered product.");
    worksheet::Worksheet document;
    document.id="fractional-recording";
    worksheet::RecordedEvent formula;
    formula.mathematical=true;
    formula.source=event.source;
    formula.text=event.text;
    formula.latex=event.latex;
    formula.views.push_back({original.title,original.text,original.source,original.latex});
    worksheet::RecordedOutput status;
    status.contextHash=std::string(64,'a');
    status.events.push_back(formula);
    worksheet::Provenance execution;
    execution.sourceHash=std::string(64,'b');
    execution.status="completed";
    execution.algebra=document.algebra;
    execution.execution=1;
    document.cells.push_back({"model",std::string(source),worksheet::CellKind::Code,execution,{},status});
    const auto restored=worksheet::decode(worksheet::encode(document));
    require(restored.cells.front().recorded &&
            restored.cells.front().recorded->events.front().latex==event.latex &&
            restored.cells.front().recorded->events.front().views.front().latex==original.latex &&
            restored.cells.front().recorded->events.front().source==event.source,
            "Worksheet persistence lost the Caputo equation or ordered original view.");
    const auto exported=runtime::execute(worksheet::exportSource(restored));
    success(exported);
    require(exported.outputEvents.size()==1&&
            exported.outputEvents.front().latex.find("D_{2}^{\\frac{1}{2}}")!=std::string::npos&&
            !exported.outputEvents.front().views.empty()&&
            exported.outputEvents.front().views.front().latex==original.latex,
            "The exported worksheet did not reconstruct the Caputo operator and bracketed algebra equation.");
}

void graphicalSequencesAndSymbols() {
    using worksheet::MathNode;
    const auto value = [](std::string text) { return MathNode{"value", std::move(text), {}}; };
    const MathNode fraction{"fraction", {}, {value("1"), value("4")}};
    const MathNode radical{"root", {}, {value("9")}};
    const MathNode equation{"sequence", {}, {value("2·"), fraction, value(" + "), radical, value("−pi÷pi")}};
    const std::string projected = "mathdisplay(symexact(2*((1)/(4)) + (sqrt((9)))-pi/pi));";
    require(worksheet::mathSource(equation) == projected, "Inline templates did not preserve their surrounding mathematical text.");
    require(worksheet::decodeMathInput(worksheet::encodeMathInput(equation)) == equation,
        "Several templates and mathematical glyphs did not round-trip in one equation.");
    const auto evaluated = runtime::execute(projected);
    success(evaluated);
    require(evaluated.outputEvents.size() == 1 &&
        evaluated.outputEvents.front().latex.find("\\frac{5}{2}") != std::string::npos,
        "A mixed sequence did not retain exact arithmetic.");

    const MathNode greek{"real", {}, {value("θ")}};
    const auto relation = worksheet::mathSource(value("θ = pi−1"));
    require(worksheet::mathSource(greek) == "real θ;" &&
        relation == "mathdisplay(symeq(symexact(θ),symexact(pi-1)));",
        "Graphical Greek declarations and equality use inconsistent identifiers.");
    const auto comparison = worksheet::mathSource(value("2≤3"));
    require(comparison == "display(2<=3);", "A numeric comparison did not use an ordinary checked predicate.");
    success(runtime::execute(worksheet::mathSource(greek) + "\n" + relation + "\n" + comparison));
    require(worksheet::mathSource(value("√(4) + 2×3 ÷ 6")) ==
        "mathdisplay(symexact(sqrt(4) + 2*3 / 6));", "Pasted arithmetic symbols did not project to source.");
    require(worksheet::mathSource(value("1ℓ")) == "mathdisplay(symexact(1ℓ));",
        "Juxtaposition silently inferred a different operator or algebra identifier.");

    const MathNode pair{"product", {}, {value("p"), value("q")}};
    const MathNode ordered{"sequence", {}, {value(""), pair, value("·r")}};
    require(worksheet::mathSource(ordered) == "mathdisplay(symexact(((p)*(q))*r));",
        "Normalization changed the bracketing of an ordered algebra product.");
    require(worksheet::mathSource(MathNode{"sequence", {}, {value("x"), radical, value("")}}).empty(),
        "A variable preceding an inline template became an unintended function call.");
    require(worksheet::mathSource(MathNode{"sequence", {}, {value("x+"), MathNode{"root", {}, {value("")}}, value("")}}).empty(),
        "An empty template unexpectedly acquired executable source.");

    const auto encodedCell = value("π−1");
    worksheet::Worksheet old;
    old.id = "legacy-symbols";
    old.cells.push_back({"expression", worksheet::mathSource(encodedCell,true), worksheet::CellKind::Code, {}, encodedCell});
    old.cells.back().legacyMathNames = true;
    auto legacyBytes = worksheet::encode(old);
    const auto position = legacyBytes.find("mathdisplay(symexact(pi-1));");
    require(position != std::string::npos, "The graphical source was not present in the worksheet fixture.");
    const auto currentSize = std::string_view("mathdisplay(symexact(pi-1));").size();
    legacyBytes.replace(position, currentSize, "mathdisplay(symexact(π−1));");
    const auto reopened = worksheet::decode(legacyBytes);
    require(reopened.cells.front().math == encodedCell && reopened.cells.front().source == old.cells.front().source,
        "A worksheet saved with the former mathematical glyph projection did not reopen.");
    legacyBytes.replace(position, std::string_view("mathdisplay(symexact(π−1));").size(), "display(123);");
    bool rejected = false;
    try { (void)worksheet::decode(legacyBytes); }
    catch (const std::runtime_error&) { rejected = true; }
    require(rejected, "A worksheet accepted an unrelated source for a graphical equation.");
}
}

int main() {
    try {
        graphicalSequencesAndSymbols();
        fractionalEquationRecording();
        constexpr std::string_view declarations=R"P(
use_algebra("A_gamma", gamma=0.5);
pentarnion p
algebra H=builtin_algebra("quaternion");
element<H> q;
real x;
complex z
)P";
        constexpr std::string_view work=R"P(
parts = symcomponents(p);
translated = symcomponents(p+i);
assert(symzero(translated(2)-parts(2)-1)=="proved");
q_parts = symcomponents(q);
left_product = symcomponents(H.i*q);
right_product = symcomponents(q*H.i);
assert(symzero(left_product(4)-q_parts(3))=="proved");
assert(symzero(right_product(4)+q_parts(3))=="proved");
pentarnion p_numeric = symnumeric(p,options(p_0=2,p_1=3,p_2=0,p_3=0,p_4=0));
element<H> q_numeric = symnumeric(q,options(q_0=1,q_1=2,q_2=3,q_3=4));
assert(norm2(p_numeric-(2+3*i))<1e-24);
assert(algebra_norm(q_numeric-(1+2*H.i+3*H.j+4*H.k))<1e-12);
real x_numeric = symnumeric(x*x,options(x=3));
complex z_numeric = symnumeric(z*z,options(z=complex(0,1)));
assert(x_numeric==9);
assert(abs(realpart(z_numeric)+1)<1e-14);
real range samples = 1:1:3;
real x_initialized = 2;
complex z_initialized = complex(0,2);
assert(x_initialized==2&&imagpart(z_initialized)==2);
)P";
        const auto script=runtime::execute(std::string(declarations)+std::string(work));
        success(script);
        require(script.outputEvents.empty(),"Quiet typed declarations emitted an unexpected result.");

        runtime::InterpreterSession worksheet;
        success(worksheet.runCell(declarations));
        success(worksheet.runCell(work));
        const auto shown=worksheet.runCell("p\nq\n");
        success(shown);
        require(shown.outputEvents.size()==2,"The worksheet did not display both declared symbolic elements.");
        for(const auto& event:shown.outputEvents)
            require(event.kind==runtime::OutputEvent::Kind::Mathematics&&!event.latex.empty(),
                "A declared symbolic element was rendered as ordinary text.");

        // A later graphical declaration reuses the explicit algebra in both
        // worksheet execution and the single exported .p script.
        const penta::worksheet::MathNode choose{"pentarnion",{},{{"value","a",{}},{"value","0.5",{}}}};
        const penta::worksheet::MathNode reuse{"pentarnion-active",{},{{"value","b",{}}}};
        const penta::worksheet::MathNode show{"value","b",{}};
        penta::worksheet::Worksheet graphical;
        graphical.id="graphical-algebra";
        for(const auto& input:{choose,reuse,show})
            graphical.cells.push_back({std::to_string(graphical.cells.size()),penta::worksheet::mathSource(input),
                penta::worksheet::CellKind::Code,{},input});
        const auto restored=penta::worksheet::decode(penta::worksheet::encode(graphical));
        require(restored.cells[1].math==reuse&&restored.cells[1].source=="pentarnion b;",
            "A repeated graphical Pentarnion declaration failed to round-trip.");
        runtime::InterpreterSession graphicalSession;
        runtime::ExecutionResult graphicalResult;
        for(const auto& group:restored.cells) {
            graphicalResult=graphicalSession.runCell(group.source);
            success(graphicalResult);
        }
        const auto exported=runtime::execute(penta::worksheet::exportSource(restored));
        success(exported);
        require(exported.output.size()==1&&exported.output==graphicalResult.output,
            "A worksheet with repeated graphical declarations changed during export.");

        incompatibleAlgebras(worksheet.runCell("mixed = p*q;"));
        incompatibleAlgebras(worksheet.runCell("q=p;"));
        incompatibleAlgebras(worksheet.runCell("p=q;"));
        success(worksheet.runCell("different=symelement(\"other\",options(gamma=symexact(0)));"));
        incompatibleAlgebras(worksheet.runCell("p=different;"));
        success(worksheet.runCell("p_new=symcomponents(p+i);"));

        language::AnalysisOptions defaultOnly;
        defaultOnly.gamma=0.25;
        explicitAlgebraRequired(runtime::execute("pentarnion p;",defaultOnly),"use_algebra");
        explicitAlgebraRequired(runtime::execute("p=symelement(\"p\");"),"use_algebra");
        explicitAlgebraRequired(runtime::execute("p=symfromcomponents([0;0;0;0;0]);"),"use_algebra");
        explicitAlgebraRequired(runtime::execute("syms x real; p=x*i;"),"use_algebra");

        runtime::InterpreterSession strictWorksheet;
        explicitAlgebraRequired(strictWorksheet.runCell("pentarnion p;",defaultOnly),"use_algebra");
        success(strictWorksheet.runCell("use_algebra(\"A_gamma\", gamma=0.500);"));
        success(strictWorksheet.runCell("real s; real x;"));
        explicitAlgebraRequired(strictWorksheet.runCell("p=s+x*i;"),"pentarnion");
        explicitAlgebraRequired(strictWorksheet.runCell("p=simplify(s+x*i);"),"pentarnion");
        success(strictWorksheet.runCell(R"P(
pentarnion p=s+x*i;
pentarnion scaling;
pentarnion p_equivalent=symfromcomponents([s;x;0;0;0],options(gamma=symexact(1/2)));
Q=2*p;
R=Q+p_equivalent+0*scaling;
coefficients=symcomponents(R);
assert(symzero(coefficients(2)-3*x)=="proved");
)P"));
        incompatibleAlgebras(strictWorksheet.runCell(
            "pentarnion p_wrong=symfromcomponents([s;x;0;0;0],options(gamma=symexact(1/3)));"));
        success(runtime::execute(R"P(
algebra H=builtin_algebra("quaternion");
syms s x real;
element<H> q=s*H.one+x*H.i;
product=q*H.j;
coefficients=symcomponents(product);
assert(symzero(coefficients(4)-x)=="proved");
)P"));
        success(runtime::execute("P=symelement(\"P\",options(gamma=symexact(1)));"));
        const auto wrongNamedAlgebra=runtime::execute(
            "algebra H=builtin_algebra(\"quaternion\"); algebra O=builtin_algebra(\"octonion\"); element<O> o; element<H> q=o;");
        require(wrongNamedAlgebra.status==runtime::ExecutionStatus::StaticError&&
            !wrongNamedAlgebra.analysis.diagnostics.empty()&&wrongNamedAlgebra.analysis.diagnostics.front().code=="E2530",
            "A typed symbolic initializer accepted an incompatible algebra table.");

        const auto unknown=runtime::execute("element<Missing> q;");
        require(unknown.status==runtime::ExecutionStatus::StaticError&&!unknown.analysis.diagnostics.empty()&&
            unknown.analysis.diagnostics.front().code=="E2530",
            "An undeclared algebra type was accepted.");
        language::AnalysisOptions oldLanguage;
        oldLanguage.languageVersion="0.1";
        const auto old=runtime::execute("real x",oldLanguage);
        require(old.status==runtime::ExecutionStatus::StaticError,"The old language version accepted a new declaration.");

        runtime::ExecutionOptions absent;
        absent.numericModuleDirectory=std::filesystem::temp_directory_path()/"pentarnion-no-symbolic-test-module";
        success(runtime::execute("pentarnion p=2+i;",{},absent));
        const auto disabled=runtime::execute("use_algebra(\"A_gamma\", gamma=1); pentarnion p;",{},absent);
        require(disabled.status==runtime::ExecutionStatus::RuntimeError&&!disabled.runtimeDiagnostics.empty()&&
            disabled.runtimeDiagnostics.front().message.find("optional symbolic workflow module")!=std::string::npos,
            "A build without the workflow module did not report the missing optional feature.");
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
