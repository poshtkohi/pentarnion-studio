#include "runtime/interpreter.hpp"
#include <algorithm>
#include <cmath>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>
namespace {
int checks=0,failures=0;
void expect(bool okay,const std::string& message){++checks;if(!okay){++failures;std::cerr<<"FAIL: "<<message<<'\n';}}
void diagnostics(const penta::runtime::ExecutionResult& r){for(const auto& d:r.analysis.diagnostics)std::cerr<<d.code<<": "<<d.message<<'\n';for(const auto& d:r.runtimeDiagnostics)std::cerr<<d.code<<": "<<d.message<<'\n';}
void values(const std::string& source,const std::vector<double>& expected,double tolerance=1e-10){const auto result=penta::runtime::execute(source);if(!result.ok())diagnostics(result);expect(result.ok(),"valid numerical source executes");expect(result.output.size()==expected.size(),"scalar output count");for(std::size_t n=0;n<std::min(result.output.size(),expected.size());++n){try{const auto actual=std::stod(result.output[n]);expect(std::abs(actual-expected[n])<=tolerance*(1+std::abs(expected[n])),"output "+std::to_string(n)+" is "+std::to_string(expected[n])+", got "+result.output[n]);}catch(...){expect(false,"numeric output expected");}}}
void rejects(const std::string& source){expect(!penta::runtime::execute(source).ok(),"invalid numeric operation rejected: "+source);}
}
int main(){
    values("matrix A=[1,2,3;4,5,6];matrix R=reshape(A,3,2);display(R(1,1));display(R(1,2));display(R(2,1));display(R(2,2));display(R(3,1));display(R(3,2));matrix B=reshape(R,2,[]);assert(B==A);matrix C=reshape(R,[2,3]);assert(C==A);",{1,5,4,3,2,6});
    values("matrix D=diag([1,2],1);display(size(D,1));display(D(1,2));display(D(2,3));matrix v=diag(D,1);display(v(1));display(v(2));matrix P=diag([i,j]);display(coeff(P(1,1),1));display(coeff(P(2,2),2));",{3,1,2,1,2,1,1});
    values("[matrix X,matrix Y]=meshgrid([1,2],[10,20,30]);display(size(X,1));display(size(X,2));display(X(3,2));display(Y(3,2));[matrix U,matrix V]=ndgrid([1,2],[10,20,30]);display(size(U,1));display(size(U,2));display(U(2,3));display(V(2,3));matrix Z=ndgrid([1,2]);display(size(Z,1));",{3,2,2,30,2,3,2,30,2});
    values("matrix A=[10,20;30,40];matrix B=A;matrix s=A(A>20);display(s(1));display(s(2));matrix f=find(A>20);display(f(1));display(f(2));A(A>20)=0;display(A(2,1));display(A(2,2));display(B(2,2));matrix q=find(logical([0,1;1,0]));display(q(1));display(q(2));",{30,40,2,4,0,0,40,2,3});
    values("matrix A=[1,2;3,4];matrix mask=A>2;matrix reshaped=reshape(mask,1,4);matrix selected=A(reshaped);display(selected(1));display(selected(2));matrix diagonal=diag(logical([0,1]));matrix D=[1,2;3,4];matrix entry=D(diagonal);display(entry(1));matrix previous=mask;mask(1,1)=3;display(mask(1,1));display(previous(1,1));matrix column=A(:,logical([0,1]));display(column(1));display(column(2));",{3,4,4,1,0,2,4});
    values("display(dot([1,2,3],[4;5;6]));display(norm([3,4]));display(norm([3,4],1));display(norm([3,4],\"inf\"));display(norm([1,2;3,4],\"fro\"));",{32,5,7,4,std::sqrt(30.)});
    values("matrix x=0:0.25:1;matrix y=2*x+1;display(trapz(x,y));matrix c=cumtrapz(x,y);display(c(1));display(c(end));matrix a=trapz([0,0.5,1],[1,1;2,2;3,3],1);display(a(1));display(a(2));matrix p=1+2*x*i;pentarnion z=trapz(x,p);display(scalar(z));display(coeff(z,1));display(trapz([]));",{2,0,2,2,2,1,1,0});
    values("matrix x=[0,1,2];matrix y=1+2*x;display(interp1(x,y,0.5));matrix q=interp1(x,y,[0.25,1.75]);display(q(1));display(q(2));display(interp1(x,y,3,\"linear\",\"extrap\"));matrix p=1+x*i;pentarnion a=interp1(x,p,0.5);display(scalar(a));display(coeff(a,1));",{2,1.5,4.5,7,1,.5});
    // The established linear module supports descending coordinates for real and Pentarnion data.
    values("display(interp1([2,1,0],[5,3,1],0.25));pentarnion p=interp1([1,0],[j,i],0.25);display(coeff(p,1));display(coeff(p,2));",{1.5,.75,.25});
    // Interpolation methods and output types through the checked language.
    values(R"PENTA(
matrix q=interp1([0,1,2,3],[0,1,8,27],[0.5,1.5;2.5,3],"spline");
display(size(q,1)); display(size(q,2)); display(q(1,1)); display(q(1,2)); display(q(2,1)); display(q(2,2));
display(interp1([0,1,2],[0,1,4],0.75,"nearest"));
display(interp1([0,1],[0,2],2,"linear","clamp"));
display(interp1([0,1],[0,2],0.75,options(threads=1)));
display(interp1([0,1,2,3,4],[0,1,0,-1,0],5,"periodic"));
)PENTA",{2,2,.125,3.375,15.625,27,1,2,1.5,1});
    values(R"PENTA(
matrix q=interp2([0,1],[0,2],[0,1;4,5],[0,0.5;1,0],1);
display(size(q,1)); display(size(q,2)); display(q(1,2)); display(q(2,1));
display(interp3([0,1],[0,2],[0,3],[0,1;4,5;9,10;13,14],0.25,1,1.5));
tensor V=tensor([0,1,4,5,9,10,13,14],[2,2,2]);
matrix n=interpnd(([0,1],[0,2],[0,3]),V,[0.25,1,1.5;1,2,3]);
display(size(n,1)); display(size(n,2)); display(n(1)); display(n(2));
matrix s=scatteredinterp([0,0;1,0;0,1;1,1],[0,1,2,3],[0,1;0.5,0.5],"idw",options(power=3));
display(size(s,1)); display(size(s,2)); display(s(1)); display(s(2));
)PENTA",{2,2,2.5,3,6.75,2,1,6.75,14,2,1,2,1.5});
    values(R"PENTA(
algebra L=builtin_algebra("lie_so3");
element<L> a=interp1([0,1],[L.x,L.y],0.25);
display(coeff(a,0)); display(coeff(a,1)); display(coeff(a,2));
matrix<L,2,2> q=interp1([0,1],[L.x,L.y],[0,0.25;0.5,1],"linear");
display(coeff(q(1,2),1)); display(coeff(q(2,1),0)); display(coeff(q(2,2),1));
algebra H=builtin_algebra("quaternion");
element<H> h=interp2([0,1],[0,1],[H.i,H.j;H.k,H.one],0.5,0.5);
display(coeff(h,0)); display(coeff(h,1)); display(coeff(h,2)); display(coeff(h,3));
pentarnion p=interp1([0,1,2,3],[0*i,i,8*i,27*i],1.5,"spline");
display(coeff(p,1));
tensor<complex,2> c=tensor([1,2;3,4],[2],"complex");
complex z=interp1([0,1],c,0.5);
display(realpart(z)); display(imagpart(z));
)PENTA",{.75,.25,0,.25,.5,1,.25,.25,.25,.25,3.375,2,3});
    rejects("matrix q=interp2([0,1],[0,1],[1,2;3,4],[0,0.5],[0;0.5]);");
    rejects("real q=interp2([0,1],[0,1,2],[1,2;3,4],0.5,0.5);");
    rejects("matrix q=interpnd(([0,1],[0,1]),[1,2,3,4],[0.5,0.5,0.5]);");
    rejects("matrix q=interpnd(([0,1],[0,1,2]),tensor([1,2,3,4,5,6],[3,2]),[0.5,0.5]);");
    rejects("matrix q=scatteredinterp([0,0;1,1],[1,2],[0.5,0.5],options(unknown=2));");
    rejects("real q=interp1([0,1],[0,1],0.5,2);");
    rejects("real q=interp1([0,1,2,3],[0,1,2,3],4,\"spline\");");
    rejects("real q=interp1([0,1,2],[0,1,2],2.5,\"periodic\");");
    values("matrix d=diff([1,4,9,16]);display(d(1));display(d(3));matrix e=diff([1,4,9,16],2);display(e(1));display(e(2));[matrix X,matrix Y]=meshgrid([-1,0,2],[0,0.5,2,3]);matrix F=X.^2+3*Y.^2;[matrix gx,matrix gy]=gradient(F,[-1,0,2],[0,0.5,2,3]);display(gx(1,1));display(gx(4,3));display(gy(1,1));display(gy(4,3));matrix L=laplacian(F,[-1,0,2],[0,0.5,2,3]);display(L(1,1));display(L(3,2));matrix div=divergence(2*X,3*Y,[-1,0,2],[0,0.5,2,3]);display(div(2,2));",{3,7,2,2,-2,4,0,18,8,8,5});
    values("[matrix X,matrix Y]=meshgrid(0:0.5:1);matrix D=divergence(2*X,3*Y,0.5);display(D(2,2));",{5});
    values("function real cubic(real x){return x*x*x;}display(integral(cubic,0,1));display(integral(cubic,1,0));function real wave(real x){return sin(x);}display(integral(wave,0,3.141592653589793));function pentarnion poly(real x){return 1+x*i+x*x*j;}pentarnion q=integral(poly,0,1);display(scalar(q));display(coeff(q,1));display(coeff(q,2));",{.25,-.25,2,1,.5,1./3},1e-8);
    rejects("matrix A=reshape([1,2],3,2);");rejects("matrix A=reshape([1,2],[1,1,2]);");rejects("matrix A=diag(1:100000);");
    rejects("matrix A=[1,2];matrix q=A(logical([1,0,1]));");rejects("real x=dot([i,j],[1,2]);");rejects("real x=norm([1,2;3,4]);");
    rejects("real q=interp1([0,0],[1,2],0.5);");rejects("real q=interp1([0,1],[1,2],2);");rejects("matrix g=gradient([1,2,3],0);");rejects("matrix g=gradient([1,2,3],[0,1,1]);");
    rejects("function real singular(real x){return 1/x;}real a=integral(singular,-1,1);");
    for(const auto* source:{"matrix L=laplacian([1,4]);","matrix L=laplacian([1;4]);","matrix L=laplacian([i,j]);","matrix L=laplacian([1,4;9,16;25,36]);"}){
        const auto insufficient=penta::runtime::execute(source);
        expect(!insufficient.ok(),"second derivative rejects an undersampled dimension");
        expect(std::any_of(insufficient.runtimeDiagnostics.begin(),insufficient.runtimeDiagnostics.end(),[](const auto& diagnostic){return diagnostic.message.find("Insufficient data")!=std::string::npos;}),"second derivative reports insufficient data");
    }
    values("[matrix g,matrix unused]=gradient([1,5],[0,2]);display(g(1));display(g(2));matrix L=laplacian([1,0,4],[-1,0,2]);display(L(1));display(L(3));",{2,2,2,2});
    penta::runtime::ExecutionOptions small;small.maxOperations=1000;expect(!penta::runtime::execute("matrix a=ones(20,20);matrix d=diff(a,10,1);",{},small).ok(),"calculus work charges operation budget");
    penta::runtime::ExecutionOptions ode;ode.odeCacheDirectory=std::filesystem::temp_directory_path()/("penta-hermite-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const auto dense=penta::runtime::execute("ode decay(t,real y;real rate){y'=-rate*y;}solution a=odesolve(decay,y=1,rate=1,t0=0,t1=1,sample_step=0.25,dense_output=0,rtol=1e-12,atol=1e-14);solution b=odesolve(decay,y=1,rate=1,t0=0,t1=1,sample_step=0.125,dense_output=0,rtol=1e-12,atol=1e-14);display(deval(a,0.125));display(deval(b,0.0625));display(deval(a,0));display(deval(a,1));",{},ode);
    if(!dense.ok())diagnostics(dense);
    expect(dense.ok(),"cubic Hermite solution evaluation");
    if(dense.output.size()==4){const auto e1=std::abs(std::stod(dense.output[0])-std::exp(-.125)),e2=std::abs(std::stod(dense.output[1])-std::exp(-.0625));expect(e1>e2*8&&e1<e2*30,"Hermite midpoint error shows fourth-order refinement");expect(std::abs(std::stod(dense.output[2])-1)<1e-12,"dense left endpoint exact");expect(std::abs(std::stod(dense.output[3])-std::exp(-1))<1e-9,"dense right endpoint matches solve");}else expect(false,"dense output count");
    const auto sourceRoot=std::filesystem::path(__FILE__).parent_path().parent_path().parent_path();
    penta::language::AnalysisOptions algebraAnalysis;
    algebraAnalysis.sourceDirectory=sourceRoot/"examples"/"special-functions"/"algebra-valued";
    const auto custom=penta::runtime::execute(R"PENTA(
algebra D=import_algebra("dual-numbers.json");
element<D> d=interp1([0,1],[D.one,D.eps],0.25);
assert(d==0.75*D.one+0.25*D.eps);
matrix<D,2,1> q=scatteredinterp([0,0;1,0;0,1],[D.one,D.eps,D.one+D.eps],[0,0;0,1]);
assert(q(1)==D.one); assert(q(2)==D.one+D.eps);
)PENTA",algebraAnalysis,ode);
    if(!custom.ok())diagnostics(custom);
    expect(custom.ok(),"interpolation preserves the identity of an imported user-defined algebra");
    for(const auto& category:std::vector<std::pair<std::string,std::size_t>>{{"core-programming/array-shapes",12},{"symbolic-calculus-and-series/numerical-calculus",504}}){
        const auto exampleFile=sourceRoot/"examples"/category.first/"main.p";
        std::ifstream stream(exampleFile);const std::string source((std::istreambuf_iterator<char>(stream)),{});
        expect(!source.empty(),category.first+" runnable example exists");
        penta::language::AnalysisOptions analysis;analysis.sourceDirectory=exampleFile.parent_path();
        const auto example=penta::runtime::execute(source,analysis,ode);
        if(!example.ok())diagnostics(example);
        expect(example.ok(),category.first+" original example executes including figure commands");
        std::size_t plotCount=0,pointCount=0;
        for(const auto& action:example.figureActions)if(action.kind==penta::runtime::FigureActionKind::Plot){++plotCount;for(const auto& curve:action.curves)pointCount+=curve.points.size();}
        expect(plotCount==(exampleFile.parent_path().filename()=="array-shapes"?2:4),category.first+" emits expected subplot plots");
        expect(pointCount==category.second,category.first+" retains every plotted sample");
    }
    std::error_code ignored;std::filesystem::remove_all(ode.odeCacheDirectory,ignored);
    std::cout<<checks<<" numerical foundation checks, "<<failures<<" failures\n";return failures?1:0;
}
