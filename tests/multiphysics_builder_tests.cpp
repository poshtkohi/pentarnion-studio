#include "penta/builder.hpp"

#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

using namespace penta::mp::builder;

namespace {
void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

template<class Action> void reject(Action action, std::string_view diagnostic = {}) {
    try {
        action();
    } catch (const std::invalid_argument& error) {
        if (std::string_view(error.what()).find(diagnostic) == std::string_view::npos)
            throw std::runtime_error(error.what());
        return;
    }
    throw std::runtime_error("malformed or unsupported model was accepted");
}

Model roundtrip(std::string_view input) {
    Model m = parse(input);
    const auto emitted = source(m);
    check(emitted.starts_with("% Pentarnion Model Builder 1\n"), "missing header");
    check(parse(emitted) == m, "step data changed during round trip");
    check(source(parse(emitted)) == emitted, "source generation is unstable");
    return m;
}

void valid() {
    check(roundtrip("").steps.empty(), "empty model");
    check(roundtrip("mpslice(sol,options(plane=\"xy\",position=0.5)); xlim([0,1]); ylim([0,2]);").steps.size()==3,
          "slice and axis limits");
    check(roundtrip("plotstyle(options());").steps[0].args.size()==1, "lost explicit empty options");
    const auto model = roundtrip(R"studio(% A 2D section
real r=1/5;
record shape=caddifference(cadrectangle(0,0,2,1),caddisk(1,0.5,r));
record mesh=cadmesh(shape,0.2,options(
    refine_box=[0,0,0,1,1,0,0.1],
    order=2));
record m=mpmodel("Text with ; and %, \"quotes\" and \\");
m=mpcomponent(m,"part",mesh);
m=mpselect(m,"rim","boundary");
record s=mpstudy(m,"T",options(type="transient",step=2.5e-2));
record sol=mpsolve(s);
matrix values=sol.samples(:,end);
matrix sample=mpprobe(sol,[1,2;3,4]);
matrix error=max(abs(sample(:,2)-values(1:2)));
assert(error(1)<1e-9 && sol.converged==1);
figure(1);clf();subplot(1,2,1);mpplot(sol,options(frame=1));
title("A;B");subplot(1,2,2);plot(sol.times,values);
plotstyle(options(context_visible=false)); % end
)studio");
    check(model.steps.front().comment == "% A 2D section", "leading comment");
    check(model.trailingComment == "% end", "trailing comment");
    check(model.steps[0].args.at(0) == "1/5" && model.steps[0].call.empty(), "plain value");
    check(model.steps[1].call == "caddifference" && model.steps[1].args.at(1) == "caddisk(1,0.5,r)",
          "nested call");
    const auto& grid = model.steps[2];
    check(grid.args.size() == 2 && grid.options.size() == 2 && grid.options[0].first == "refine_box"
          && grid.options[0].second == "[0,0,0,1,1,0,0.1]", "mesh settings");
    check(model.steps[4].type.empty() && model.steps[4].name == "m", "assignment");
    check(model.steps[12].name.empty() && model.steps[12].type.empty(), "action");
    check(statement(model.steps[2]) ==
          "record mesh = cadmesh(shape, 0.2, options(refine_box=[0,0,0,1,1,0,0.1], order=2));",
          "statement formatting");
    auto edited = model;
    edited.steps[0].args[0] = "1/8";
    edited.steps[2].options[1].second = "1";
    check(parse(source(edited)) == edited, "edited values lost");
    const auto grouped = roundtrip("\xef\xbb\xbf% Pentarnion Model Builder 1\r\n"
        "% One\r\n% Two\r\nalgebra H=builtin_algebra(\"quaternion\");\r\n"
        "real x=sqrt(2)/(2+3); matrix a=[1,2;\n3,4];\n"
        "law=@(x,y) (x*y)*x; y=law(1,2); % comment\r\n"
        "display(\"result\",y);");
    check(grouped.steps[0].comment == "% One\n% Two", "CRLF");
    check(grouped.steps[1].args[0] == "sqrt(2)/(2+3)" && grouped.steps[3].args[0] == "@(x,y) (x*y)*x",
          "grouping and anonymous functions");
}

void invalid() {
    reject([] { parse("% valid\r\nreal r=1;\r\nfor(i=1:10){display(i);}"); }, "line 3");
    for (std::string_view text : {
            "run(\"unsafe.p\");", "record m=mpmodel(\"x\")", "foo=1+;",
            "m=mpmodel(1,);", "while(true);", "function real f(real x) {return x;}",
            "x=mpmodel(options(,));", "x=mpmodel(options(a=1,a=2));",
            "x=mpmodel(options(a=2),3);", "x=mpmodel(options(a=assert(1)));",
            "x=mpmodel(options(a=run(\"unsafe.p\")));", "x=figure(1);",
            "x=mpslice(sol);", "x=.*;", "x=./;", "x=.^;", "x=[a,b);", "x=[1,2;;3];", "x=1.2.3;", "x=1e-;", "x=\"unterminated;",
            "cadwrite(s,\"x\");", "x=foo(1);", "m=mpsave(s,\"x\");",
            "m=mpselect(m,\"a\",file.remove(\"x\"));", "f=@(x)display(x);",
            "x=1; % trailing\n clear x;", "x=eval(\"1\");", "x=mpbogus(42);",
            "% Pentarnion Model Builder 2\nx=1;", "%{ comment\nx=1;\n%}"})
        reject([&] { parse(text); }, "line ");
    reject([] { parse("a=" + std::string(70, '(') + "1" + std::string(70, ')') + ";"); }, "nested");
    reject([] { parse(std::string(1024*1024+1, ' ')); }, "1 MiB");
    auto m = parse("record m=mpmodel(\"sample\");");
    m.steps[0].args[0] = "\"one\"); display(\"two\"";
    reject([&] { source(m); });
    m.steps[0].args[0] = "\"one\", \"two\"";
    reject([&] { source(m); });
    m.steps[0].args[0] = "\"one\"";
    m.trailingComment = "% notes\ndisplay(0);";
    reject([&] { source(m); });
    m.trailingComment.clear();
    m.steps[0].options.emplace_back("a","1,b=2");
    reject([&] { source(m); });
}
} // namespace

int main(int argc, char** argv) {
    try {
        valid();
        invalid();
        for (int i=1; i<argc; ++i) {
            std::ifstream input(argv[i], std::ios::binary);
            if (!input) throw std::runtime_error(std::string("cannot open ") + argv[i]);
            const std::string text{std::istreambuf_iterator<char>(input), {}};
            auto model = roundtrip(text);
            check(!model.steps.empty(), "empty example");
            std::cout << argv[i] << " passed (" << model.steps.size() << " steps)\n";
        }
        std::cout << "Model Builder round trips and rejection tests passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
