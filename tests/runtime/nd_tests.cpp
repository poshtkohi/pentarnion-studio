#include "arrays/nd_module.hpp"
#include "algebra/pentarnion.hpp"
#ifndef PENTA_ND_NATIVE_ONLY
#include "runtime/interpreter.hpp"
#endif
#include <atomic>
#include <cmath>
#include <complex>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <future>
#include <iomanip>
#include <iostream>
#include <numeric>
namespace {
int checks=0,failures=0;
void expect(bool okay,const std::string& text){++checks;if(!okay){++failures;std::cerr<<"FAIL: "<<text<<'\n';}}
template<class F>void rejects(F action,int status,const char* text){bool rejected=false;try{action();}catch(const penta::arrays::Error& e){rejected=e.status==status;}expect(rejected,text);}
penta_nd_array_v1 descriptor(const std::vector<double>& data,std::initializer_list<uint64_t> shape,uint32_t kind=1,double gamma=1){penta_nd_array_v1 a{};a.rank=static_cast<uint32_t>(shape.size());a.kind=kind;std::copy(shape.begin(),shape.end(),a.shape);a.data=data.data();a.data_capacity=data.size();a.gamma=gamma;return a;}
penta_nd_request_v1 request(penta_nd_array_v1 a,uint32_t operation){penta_nd_request_v1 r{};r.a=a;r.operation=operation;r.max_work=1000000000;r.scratch_bytes=128*1024*1024;return r;}
std::vector<std::complex<double>> dft(const std::vector<std::complex<double>>& values){std::vector<std::complex<double>> out(values.size());const auto pi=std::acos(-1.0);for(std::size_t k=0;k<values.size();++k){std::complex<long double> sum=0;for(std::size_t j=0;j<values.size();++j){const long double phase=-2*static_cast<long double>(pi)*j*k/values.size();sum+=std::complex<long double>(values[j].real(),values[j].imag())*std::complex<long double>(std::cos(phase),std::sin(phase));}out[k]={double(sum.real()),double(sum.imag())};}return out;}
void native(const std::filesystem::path& artifacts){
    using penta::arrays::Module;Module module;
    for(const std::size_t n:{1,2,3,5,7,11,17,31,64,127,997}){std::vector<double> coordinates(2*n);std::vector<std::complex<double>> signal(n);for(std::size_t j=0;j<n;++j){signal[j]={std::cos(.2*j),std::sin(.3*j)};coordinates[2*j]=signal[j].real();coordinates[2*j+1]=signal[j].imag();}auto a=descriptor(coordinates,{n},2);auto r=request(a,PENTA_ND_FFT);r.axis=1;const auto spectrum=module.execute(r,2*n);const auto reference=dft(signal);double error=0;for(std::size_t j=0;j<n;++j)error=std::max(error,std::abs(std::complex<double>(spectrum.values[2*j],spectrum.values[2*j+1])-reference[j]));expect(error<2e-9,"Arbitrary-length FFT vs independent O(n^2) DFT, n="+std::to_string(n));r.a=descriptor(spectrum.values,{n},2);r.operation=PENTA_ND_IFFT;const auto restored=module.execute(r,2*n);double reconstruction=0;for(std::size_t j=0;j<coordinates.size();++j)reconstruction=std::max(reconstruction,std::abs(restored.values[j]-coordinates[j]));expect(reconstruction<1e-11,"Complex FFT reconstruction, n="+std::to_string(n));}
    std::vector<double> cube(24);std::iota(cube.begin(),cube.end(),1);auto r=request(descriptor(cube,{2,3,4}),PENTA_ND_PERMUTE);r.order[0]=3;r.order[1]=1;r.order[2]=2;auto permuted=module.execute(r,24);for(std::size_t k=0;k<4;++k)for(std::size_t i=0;i<2;++i)for(std::size_t j=0;j<3;++j)expect(permuted.values[k+4*i+8*j]==cube[i+2*j+6*k],"Column-major permutation coordinate oracle.");
    r.operation=PENTA_ND_SLICE;r.starts[0]=1;r.starts[1]=2;r.starts[2]=1;r.stops[0]=2;r.stops[1]=3;r.stops[2]=4;r.steps[0]=1;r.steps[1]=1;r.steps[2]=2;auto slice=module.execute(r,8);expect(slice.values==std::vector<double>({3,4,5,6,15,16,17,18}),"One-based multidimensional inclusive stride slicing.");
    r.operation=PENTA_ND_GET;r.index_count=3;r.indices[0]=2;r.indices[1]=3;r.indices[2]=4;expect(module.execute(r,1).values[0]==24,"Multi-axis scalar entry.");r.index_count=1;r.indices[0]=2;expect(module.execute(r,1).values[0]==2,"Linear entry is column-major.");
    const std::vector<double> replacement{-7};r.operation=PENTA_ND_SET;r.b=descriptor(replacement,{1});const auto updated=module.execute(r,24);expect(updated.values[1]==-7&&cube[1]==2,"Immutable checked entry update.");
    std::vector<double> a{1,2,3,4,5,6},b{10,20,30,40};r=request(descriptor(a,{2,1,3}),PENTA_ND_ADD);r.b=descriptor(b,{1,4,1});const auto broadcast=module.execute(r,24);for(std::size_t k=0;k<3;++k)for(std::size_t j=0;j<4;++j)for(std::size_t i=0;i<2;++i)expect(broadcast.values[i+2*j+8*k]==a[i+2*k]+b[j],"MATLAB matching-axis singleton expansion.");
    const std::vector<double> ca{1,2,3,-1},cb{-.5,2,1,1};r=request(descriptor(ca,{2},2),PENTA_ND_MULTIPLY);r.b=descriptor(cb,{2},2);const auto product=module.execute(r,4);for(std::size_t n=0;n<2;++n){const auto reference=std::complex<double>(ca[2*n],ca[2*n+1])*std::complex<double>(cb[2*n],cb[2*n+1]);expect(product.values[2*n]==reference.real()&&product.values[2*n+1]==reference.imag(),"Explicit complex elementwise product.");}
    {const std::vector<double> left{1,3,2,4, 2,0,0,3},right{2,0,0,5};r=request(descriptor(left,{2,2,2}),PENTA_ND_MATMUL);r.b=descriptor(right,{2,2,1});const auto batches=module.execute(r,8);expect(batches.report.rank==3&&batches.report.shape[2]==2&&batches.values==std::vector<double>({2,6,10,20,4,0,0,15}),"Rank3 matrix pages broadcast a singleton right-hand batch.");}
    {const std::vector<std::complex<double>> matrix{{2,1},{.5,2},{1,-1},{3,-.5}},target{{1,.5},{-.2,.1},{.3,-.4},{2,.2}};std::vector<double> matrices(16),right(8);for(unsigned page=0;page<2;++page)for(unsigned k=0;k<4;++k){matrices[(page*4+k)*2]=(page+1)*matrix[k].real();matrices[(page*4+k)*2+1]=(page+1)*matrix[k].imag();}for(unsigned column=0;column<2;++column)for(unsigned row=0;row<2;++row){std::complex<double> value=0;for(unsigned inner=0;inner<2;++inner)value+=matrix[row+2*inner]*target[inner+2*column];right[(row+2*column)*2]=value.real();right[(row+2*column)*2+1]=value.imag();}r=request(descriptor(matrices,{2,2,2},2),PENTA_ND_SOLVE);r.b=descriptor(right,{2,2,1},2);const auto solved=module.execute(r,16);bool okay=true;for(unsigned page=0;page<2;++page)for(unsigned k=0;k<4;++k)okay=okay&&std::abs(std::complex<double>(solved.values[(page*4+k)*2],solved.values[(page*4+k)*2+1])-target[k]/double(page+1))<1e-12;expect(okay,"Batched complex solves agree with an independently generated known solution.");r.operation=PENTA_ND_INVERSE;const auto inverted=module.execute(r,16);okay=true;for(unsigned page=0;page<2;++page)for(unsigned row=0;row<2;++row)for(unsigned column=0;column<2;++column){std::complex<double> sum=0;for(unsigned inner=0;inner<2;++inner){const auto k=page*4+inner+2*column;sum+=double(page+1)*matrix[row+2*inner]*std::complex<double>(inverted.values[2*k],inverted.values[2*k+1]);}okay=okay&&std::abs(sum-std::complex<double>(row==column?1:0,0))<1e-12;}expect(okay,"Complex inverses satisfy independent ordered matrix residuals.");r.operation=PENTA_ND_LU;const auto factors=module.execute(r,64);okay=true;for(unsigned page=0;page<2;++page){auto entry=[&](unsigned f,unsigned row,unsigned column){const auto k=page*16+f*4+row+2*column;return std::complex<double>(factors.values[2*k],factors.values[2*k+1]);};for(unsigned row=0;row<2;++row)for(unsigned column=0;column<2;++column){std::complex<double> left=0,rightValue=0;for(unsigned a=0;a<2;++a){rightValue+=entry(0,row,a)*entry(1,a,column);for(unsigned b=0;b<2;++b)left+=entry(2,row,a)*double(page+1)*matrix[a+2*b]*entry(3,b,column);}okay=okay&&std::abs(left-rightValue)<1e-12;}}expect(okay,"Fully pivoted complex factors satisfy P*A*Q=L*U independently for each page.");}
    {const std::vector<double> singular{1,2,2,4},illConditioned{1,0,0,1e-14};r=request(descriptor(singular,{2,2}),PENTA_ND_INVERSE);rejects([&]{module.execute(r,4);},PENTA_NUMERIC_DOMAIN,"Singular N-D inverse rejects a false solution.");r.a=descriptor(illConditioned,{2,2});rejects([&]{module.execute(r,4);},PENTA_NUMERIC_DOMAIN,"N-D reliability checks reject poorly conditioned inversion.");const std::vector<double> tiny{1e-250,0,0,2e-250},rhs{1e-250,4e-250};r=request(descriptor(tiny,{2,2}),PENTA_ND_SOLVE);r.b=descriptor(rhs,{2,1});const auto scaled=module.execute(r,2);expect(std::abs(scaled.values[0]-1)<1e-12&&std::abs(scaled.values[1]-2)<1e-12,"N-D solves are invariant under a tiny common scale.");}
    {std::vector<double> left(2*2*2*3*2),right(2*2*4*2);for(std::size_t n=0;n<left.size()/2;++n){left[2*n]=n+1;left[2*n+1]=0.2*(n%3);}for(std::size_t n=0;n<right.size()/2;++n){right[2*n]=0.1*(n+1);right[2*n+1]=-0.3*(n%2);}r=request(descriptor(left,{2,2,3,1},2),PENTA_ND_MATMUL);r.b=descriptor(right,{2,2,1,4},2);const auto batches=module.execute(r,2*2*3*4*2);bool okay=true;for(unsigned batchB=0;batchB<4;++batchB)for(unsigned batchA=0;batchA<3;++batchA)for(unsigned column=0;column<2;++column)for(unsigned row=0;row<2;++row){std::complex<double> reference=0;for(unsigned inner=0;inner<2;++inner){const auto a=row+2*inner+4*batchA,b=inner+2*column+4*batchB;reference+=std::complex<double>(left[2*a],left[2*a+1])*std::complex<double>(right[2*b],right[2*b+1]);}const auto out=row+2*column+4*batchA+12*batchB;okay=okay&&std::abs(std::complex<double>(batches.values[2*out],batches.values[2*out+1])-reference)<1e-11;}expect(okay,"Rank4 complex pages agree with independent scalar complex products across two broadcast axes.");}
    const std::vector<double> pa{0,1,0,0,0,0,0,1,0,0},pb{0,0,0,1,0,0,0,0,0,1};r=request(descriptor(pa,{1,2},5),PENTA_ND_MATMUL);r.b=descriptor(pb,{2,1},5);auto ordered=module.execute(r,5);const penta::algebra::Context context(1);const auto expected=penta::algebra::add(penta::algebra::multiply(penta::algebra::Pentarnion::basis(context,1),penta::algebra::Pentarnion::basis(context,3)),penta::algebra::multiply(penta::algebra::Pentarnion::basis(context,2),penta::algebra::Pentarnion::basis(context,4)));for(std::size_t c=0;c<5;++c)expect(std::abs(ordered.values[c]-expected.coefficients()[c])<1e-15,"Ordered Pentarnion matrix entry products.");
    r.operation=PENTA_ND_FFT;r.axis=2;rejects([&]{module.execute(r,20);},PENTA_NUMERIC_ARGUMENT,"Penta FFT requires explicit coordinate extraction.");r.operation=PENTA_ND_COEFFICIENT;r.axis=1;auto selected=module.execute(r,2);expect(selected.values==std::vector<double>({1,0}),"Explicit component selection retains scalar kind.");
    std::vector<double> many(20000);std::iota(many.begin(),many.end(),0);r=request(descriptor(many,{20000}),PENTA_ND_MAP);penta::runtime::ParallelSettings settings;settings.threads=4;settings.serialThreshold=0;const auto mapped=module.execute(r,many.size(),settings,{}, {},[](const double* input,uint32_t,double* output,uint32_t){output[0]=input[0]*input[0];});expect(mapped.values[100]==10000&&mapped.parallel.threadsUsed<=4&&mapped.parallel.peakActiveThreads<=4,"Native map uses shared bounded CPU budget.");
    bool preserved=false;try{module.execute(r,many.size(),settings,{}, {},[](const double*,uint32_t,double*,uint32_t){throw std::range_error("original callback");});}catch(const std::range_error& e){preserved=std::string(e.what())=="original callback";}expect(preserved,"Original callback failure survives parallel C ABI.");
    const auto task=[&]{auto local=request(descriptor(many,{20000}),PENTA_ND_ABS);return module.execute(local,many.size(),settings).values;};auto first=std::async(std::launch::async,task);auto second=std::async(std::launch::async,task);expect(first.get()==second.get(),"Independent concurrent callers share the numerical pool safely.");
    r=request(descriptor(cube,{2,3,4}),PENTA_ND_COPY);r.max_work=1;rejects([&]{module.execute(r,24);},PENTA_ND_WORK_LIMIT,"N-D work budget enforced.");r.max_work=100000;auto cancelled=std::make_shared<std::atomic_bool>(true);rejects([&]{module.execute(r,24,{},cancelled);},PENTA_NUMERIC_CANCELLED,"N-D cancellation preflight.");rejects([&]{module.execute(r,1);},PENTA_NUMERIC_ARGUMENT,"N-D output capacity preflight.");
    std::vector<double> field(60);
    for(std::size_t n=0;n<30;++n) {
        field[2*n]=std::cos(.2*n);
        field[2*n+1]=std::sin(.3*n);
    }
    r=request(descriptor(field,{3,5,2},2),PENTA_ND_FFT);
    r.axis=2;
    const auto spectrum=module.execute(r,60);
    for(std::size_t page=0;page<2;++page) {
        for(std::size_t first=0;first<3;++first) {
            std::vector<std::complex<double>> line;
            for(std::size_t j=0;j<5;++j) {
                const auto offset=2*(first+3*j+15*page);
                line.emplace_back(field[offset],field[offset+1]);
            }
            const auto expected=dft(line);
            for(std::size_t j=0;j<5;++j) {
                const auto offset=2*(first+3*j+15*page);
                const std::complex<double> actual{spectrum.values[offset],spectrum.values[offset+1]};
                expect(std::abs(actual-expected[j])<1e-12,"Axis-2 complex FFT matches independent direct DFT.");
            }
        }
    }
    if(!artifacts.empty()){std::filesystem::create_directories(artifacts);std::ofstream out(artifacts/"axis-fft.csv");out<<std::setprecision(17);for(std::size_t n=0;n<30;++n)out<<spectrum.values[2*n]<<','<<spectrum.values[2*n+1]<<'\n';std::ofstream expansion(artifacts/"broadcast.csv");expansion<<std::setprecision(17);for(const auto value:broadcast.values)expansion<<value<<'\n';std::ofstream permutation(artifacts/"permutation.csv");for(const auto value:permuted.values)permutation<<value<<'\n';}
}
#ifndef PENTA_ND_NATIVE_ONLY
void language(){
    penta::runtime::ExecutionOptions settings;settings.dataDirectory=std::filesystem::temp_directory_path()/("penta-nd-language-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));std::filesystem::create_directories(settings.dataDirectory);
    const auto run=[&](const std::string& text,bool good=true){const auto result=penta::runtime::execute(text,{},settings);expect(result.ok()==good,text);if(good&&!result.ok()){for(const auto& d:result.analysis.diagnostics)std::cerr<<d.code<<": "<<d.message<<'\n';for(const auto& d:result.runtimeDiagnostics)std::cerr<<d.code<<": "<<d.message<<'\n';}return result;};
    run("record A=ndarray([1,2,3;4,5,6],[2,3]);matrix raw=ndvalues(A);assert(raw==[1;4;2;5;3;6]);matrix point_values=ndvalues(ndget(A,[2,1]));assert(point_values(1)==4);record changed=ndset(A,[2,1],9);matrix updated=ndvalues(changed);assert(updated(2)==9);assert(raw(2)==4);matrix permuted=ndvalues(ndpermute(A,[2,1]));assert(permuted==[1;2;3;4;5;6]);record info=ndinfo(ndreshape(A,[3,2]));assert(info.shape==[3,2]);assert(info.order==\"column_major\");");
    run("record Z=complexarray([1,2,3,4,5],[0,1,0,-1,0],[5],options(axes=options(axis1=\"time\")));record F=ndfft(Z,\"time\");record R=ndifft(F,1);assert(norm(ndvalues(R)-ndvalues(Z),\"fro\")<1e-12);record C=ndconj(Z);matrix raw=ndvalues(C);assert(raw(2,2)==-1);record absolute=ndabs(Z);matrix magnitudes=ndvalues(absolute);assert(abs(magnitudes(2)-sqrt(5))<1e-14);");
    run("record A=ndarray([1,2],[2,1]);record B=ndarray([10,20,30],[1,3]);record C=ndadd(A,B);matrix values=ndvalues(C);assert(values==[11;12;21;22;31;32]);");
    run("record P=pentarray([1+i,1+j],[2]);matrix selected=ndvalues(ndcoeff(P,1));assert(selected==[1;0]);record F=ndfft(ndcoeff(P,1),1);assert(ndinfo(F).kind==\"complex\");");
    run("record A=ndarray([0,1;2,3],[2,2],options(coords=options(axis1=[0,1],axis2=[0,1])));record Q=ndinterp(A,1,[0.25,0.75]);assert(ndvalues(Q)==[0.5;1.5;1.5;2.5]);");
    const auto plot=run("record F=ndarray([1,2,3;4,5,6],[3,2],options(axes=options(axis1=\"space\",axis2=\"time\"),coords=options(axis1=[0,0.5,1],axis2=[0,2])));ndplot(F);");if(plot.ok()){const auto& mesh=*plot.figureActions.front().mesh;expect(mesh.points.size()==6&&mesh.points[1][0]==.5&&mesh.points[1][2]==4,"Native field plot preserves axis coordinates and column-major source order.");}
    const std::string native="native function real squared(real x,real gain){return gain*x*x;}record A=ndarray([1,2,3],[3]);record B=ndmap(A,@squared,options(parameters=options(gain=2),threads=4));assert(ndvalues(B)==[2;8;18]);";const auto first=run(native);const auto cached=run(native);if(first.ok()&&cached.ok())expect(cached.nativeCompilation.compilerAttempts==0,"Cached scalar body reused across N-D map runs.");
    run("native function [real re_out,real im_out] conjugated(real re_in,real im_in){return re_in,-im_in;}record Z=complexarray([1,2],[3,4],[2]);record C=ndmap(Z,@conjugated);assert(ndvalues(C)==[1,-3;2,-4]);");
    run("native function pentarnion square_element(pentarnion p){return p*p;}record P=pentarray([1+i,1+j],[2]);record S=ndmap(P,@square_element);assert(norm(ndvalues(S)-ndvalues(ndmul(P,P)),\"fro\")<1e-14);");
    run("record A=complexarray([2,1;0.5,3],[1,-1;2,-0.5],[2,2]);record X=complexarray([1,0.3;-0.2,2],[0.5,-0.4;0.1,0.2],[2,2]);record B=ndmatmul(A,X);record solved=ndsolve(A,B);assert(norm(ndvalues(solved)-ndvalues(X),\"fro\")<1e-11);record inverse=ndinv(A);record identity=ndmatmul(A,inverse);assert(norm(ndvalues(identity)-[1,0;0,0;0,0;1,0],\"fro\")<1e-11);record factors=ndlu(A);record left=ndmatmul(ndmatmul(factors.P,A),factors.Q);record right=ndmatmul(factors.L,factors.U);assert(norm(ndvalues(left)-ndvalues(right),\"fro\")<1e-11);");
    run("record A=ndarray([1,2;2,4],[2,2]);record inverse=ndinv(A);",false);
    run("record P=pentarray([i,j;k,ell],[2,2]);record inverse=ndinv(P);",false);
    run("record A=ndarray([1,2],[3]);",false);run("record P=pentarray([i,j],[2]);record F=ndfft(P,1);",false);run("record A=ndarray([1,2],[2],options(coords=options(axis1=[1,1])));",false);run("record A=ndarray([1,2],[2]);record X=ndget(A,0);",false);run("record A=ndarray([1,2],[2]);record B=ndarray([1,2,3],[3]);record C=ndadd(A,B);",false);
    run("record A=ndarray([1,2],[2],options(axes=options(axis1=\"x\"),coords=options(axis1=[0,1])));record B=ndarray([3,4],[2],options(axes=options(axis1=\"x\"),coords=options(axis1=[0,2])));record C=ndadd(A,B);",false);
    run("record A=ndarray([1,2;3,4],[2,2],options(axes=options(axis1=\"row\",axis2=\"time\")));record B=ndarray([1,2;3,4],[2,2],options(axes=options(axis1=\"parameter\",axis2=\"column\")));record C=ndmatmul(A,B);",false);
    run("record A=ndarray([1,2;3,4],[2,2]);record F=ndfft(A,1);ndplot(F);",false);
    run("record A=ndarray([1,2],[2]);record F=ndfft(A,1);record X=ndinterp(F,1,[1,2]);",false);
    penta::language::AnalysisOptions legacy;legacy.languageVersion="0.1";expect(!penta::language::analyse("record A=ndarray([1],[1]);",legacy).ok(),"N-D extension is excluded from profile0.1.");
}
#endif
}
int main(int argc,char** argv){try{native(argc>1?std::filesystem::path(argv[1]):std::filesystem::path{});
#ifndef PENTA_ND_NATIVE_ONLY
language();
#endif
}catch(const std::exception& e){++failures;std::cerr<<e.what()<<'\n';}std::cout<<checks<<" N-D native/field checks, "<<failures<<" failures\n";return failures?1:0;}
