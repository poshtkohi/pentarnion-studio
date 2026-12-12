#include "../native_document_cache_test.hpp"
#include "runtime/interpreter.hpp"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <thread>
using namespace penta;
int main(){
    int checks=0,failed=0;
    auto expect=[&](bool condition,const char* label){++checks;if(!condition){++failed;std::cerr<<"FAILED: "<<label<<'\n';}};
    const auto stamp=std::chrono::steady_clock::now().time_since_epoch().count();
    const auto root=std::filesystem::temp_directory_path()/("penta-build-plan-"+std::to_string(stamp));
    runtime::ExecutionOptions options;options.dataDirectory=root;options.odeCacheDirectory=root/"odes";options.nativeCompileJobs=2;
    const std::string source=R"P(
native function real equation(real x,real a){return x*x-a;}
native function real offset(real x){return x-3.0;}
record first=root(equation,[0.0,2.0],options(parameters=options(a=2.0)));
record second=root(offset,[0.0,4.0]);
assert(first.converged && second.converged);
record changed=root(equation,[0.0,3.0],options(parameters=options(a=3.0)));
assert(changed.cache_hit);
assert(abs(changed.x-sqrt(3.0))<1e-9);
display(first.cache_hit,second.cache_hit);
display(compile_info());
)P";
    auto diagnose=[](const runtime::ExecutionResult& r){for(const auto& d:r.analysis.diagnostics)std::cerr<<d.code<<": "<<d.message<<'\n';for(const auto& d:r.runtimeDiagnostics)std::cerr<<d.code<<": "<<d.message<<'\n';};
    const auto cold=runtime::execute(source,{},options);if(!cold.ok())diagnose(cold);
    std::cerr<<"cold compilation: units="<<cold.nativeCompilation.translationUnits<<", attempts="<<cold.nativeCompilation.compilerAttempts<<", hits="<<cold.nativeCompilation.cacheHits<<", failed="<<cold.nativeCompilation.failedPreparations<<'\n';
    expect(cold.ok(),"cold native batch solves");expect(cold.nativeCompilation.translationUnits==2,"two required translation units");
    expect(cold.nativeCompilation.compilerAttempts==2,"two actual cold GCC invocations");
    expect(cold.nativeCompilation.effectiveJobs==2,"requested two compilation jobs");
    expect(cold.nativeCompilation.peakCompilerJobs==2,"GCC compilation intervals overlap");
    expect(cold.nativeCompilation.failedPreparations==0,"no silent preparation failure");
    expect(cold.nativeCompilation.compilationWallSeconds>0,"compiler wall interval recorded");
    expect(cold.output.size()>=2&&cold.output[0]=="0 0","first solver uses retain cold-cache flags");
    const auto warm=runtime::execute(source,{},options);if(!warm.ok())diagnose(warm);
    std::cerr<<"warm compilation: units="<<warm.nativeCompilation.translationUnits<<", attempts="<<warm.nativeCompilation.compilerAttempts<<", hits="<<warm.nativeCompilation.cacheHits<<'\n';
    expect(warm.ok(),"warm native batch solves");expect(warm.nativeCompilation.compilerAttempts==0,"warm run starts no compiler");
    expect(warm.nativeCompilation.cacheHits==2,"both prepared units reuse their caches");
    expect(warm.output.size()>=2&&warm.output[0]=="1 1","warm solver flags");
    auto parameterSource=source;parameterSource.replace(parameterSource.find("a=2.0"),5,"a=2.5");
    const auto parameters=runtime::execute(parameterSource,{},options);
    expect(parameters.ok(),"changed runtime parameters solve");expect(parameters.nativeCompilation.compilerAttempts==0,"parameter-only edit does not compile");
    const auto whitespace=runtime::execute("% comments and source offsets do not change structure\n\n"+source,{},options);
    expect(whitespace.ok(),"comment-only edit solves");expect(whitespace.nativeCompilation.compilerAttempts==0,"comment-only edit does not compile");
    auto bodySource=source;bodySource.replace(bodySource.find("x-3.0"),5,"x-3.1");
    const auto changed=runtime::execute(bodySource,{},options);if(!changed.ok())diagnose(changed);
    expect(changed.ok(),"changed native body solves");expect(changed.nativeCompilation.compilerAttempts==1,"only changed body recompiles");expect(changed.nativeCompilation.cacheHits==1,"unchanged body remains cached");
    const auto help=runtime::execute("help plot;help odesolve;help if;help(\"minimize\");lookfor sensitivity;help topics;");
    if(!help.ok())diagnose(help);
    expect(help.ok(),"MATLAB-style help and search parse and run");
    expect(help.output.size()==6,"one complete help response per command");
    expect(help.output.size()>4&&help.output[4].find("odeevents")!=std::string::npos,"search discovers sensitivity topic");
    const auto warnings=runtime::execute("warning(\"warning\");display(\"Warning: ordinary\");");
    expect(warnings.ok()&&warnings.warningOutputLines==std::vector<std::size_t>{0},"warning severity is explicit metadata");
    const auto cleared=runtime::execute("warning(\"old\");clc;display(1);");
    expect(cleared.ok()&&cleared.warningOutputLines.empty(),"clc clears warning-format metadata");
    auto invalid=options;invalid.nativeCompileJobs=65;expect(!runtime::execute(source,{},invalid).ok(),"invalid compiler job limit rejected");
    runtime::InterpreterSession session;auto sessionOptions=options;sessionOptions.dataDirectory=root/"session";sessionOptions.odeCacheDirectory=sessionOptions.dataDirectory/"odes";
    const auto definitions=session.submit("native function real prior(real x){return x+1.0;}native function real later(real x){return x-4.0;}",{},sessionOptions);
    expect(definitions.ok(),"native definitions persist in console workspace");
    const auto sessionSolve=session.submit("record a=root(prior,[-2.0,0.0]);record b=root(later,[0.0,5.0]);assert(a.converged&&b.converged);",{},sessionOptions);
    if(!sessionSolve.ok())diagnose(sessionSolve);
    expect(sessionSolve.ok(),"previous-command native callbacks solve");
    expect(sessionSolve.nativeCompilation.translationUnits==2&&sessionSolve.nativeCompilation.compilerAttempts==2,"workspace full definitions prepare two real callback bodies");
    language::AnalysisOptions modules;modules.moduleResolver=[](const std::string& name,const std::filesystem::path&)->std::optional<language::ModuleSource>{
        if(name=="a.p")return language::ModuleSource{"memory-a.p","native function real equation(real x){return x-1.0;}"};
        if(name=="b.p")return language::ModuleSource{"memory-b.p","native function real equation(real x){return x-2.0;}"};
        return {};
    };
    auto importOptions=options;importOptions.dataDirectory=root/"imports";importOptions.odeCacheDirectory=importOptions.dataDirectory/"odes";
    const auto imported=runtime::execute("import \"a.p\" as left;import \"b.p\" as right;callback left_alias=left.equation;record a=root(left_alias,[0.0,3.0]);record b=root(right.equation,[0.0,3.0]);assert(abs(a.x-1.0)<1e-12&&abs(b.x-2.0)<1e-12);",modules,importOptions);
    if(!imported.ok())diagnose(imported);
    expect(imported.ok(),"qualified imports and alias callback preserve distinct bodies");
    expect(imported.nativeCompilation.translationUnits==2&&imported.nativeCompilation.compilerAttempts==2,"same-named module functions are resolved in their own namespaces");
    auto experimentOptions=options;experimentOptions.dataDirectory=root/"experiments";experimentOptions.odeCacheDirectory=experimentOptions.dataDirectory/"odes";
    const std::string experimentSource="ode first_node(t,real x;real rate){x'=-rate*x;}ode second_node(t,real x){x'=-2*x;}record a=odeensemble(first_node,[1],options(parameters=options(rate=1.0),t1=.1,sample_step=.1));record b=odeensemble(second_node,[1],options(t1=.1,sample_step=.1));assert(a.runs==1&&b.runs==1);";
    const auto experiments=runtime::execute(experimentSource,{},experimentOptions);if(!experiments.ok())diagnose(experiments);
    expect(experiments.ok(),"native experiment consumers prepare actual model kernels");
    expect(experiments.nativeCompilation.translationUnits==2&&experiments.nativeCompilation.compilerAttempts==2,"independent experiment equations join one native compilation batch");
    expect(experiments.nativeCompilation.peakCompilerJobs==2&&experiments.nativeCompilation.failedPreparations==0,"experiment GCC jobs overlap without speculative callback binaries");
    auto runtimeEdit=experimentSource;runtimeEdit.replace(runtimeEdit.find("rate=1.0"),8,"rate=3.0");
    const auto reusedExperiments=runtime::execute(runtimeEdit,{},experimentOptions);if(!reusedExperiments.ok())diagnose(reusedExperiments);
    expect(reusedExperiments.ok()&&reusedExperiments.nativeCompilation.compilerAttempts==0,"experiment runtime parameter edits reuse both native model binaries");

    auto projectRoot=root/"bundled project";
#ifdef _WIN32
    // Exercise paths as deep as the current desktop checkout. The final object
    // path fits MAX_PATH, unlike a temporary name with a PID appended to it.
    const auto cacheSuffix=std::filesystem::path(".penta-cache")/"odes"/"project-bundles"/
        std::string(32,'0')/"objects"/(std::string(64,'0')+".cpp");
    constexpr std::size_t objectPathLength=253;
    const auto pathLength=(projectRoot/cacheSuffix).native().size();
    if(pathLength<objectPathLength)
        projectRoot=projectRoot.parent_path()/(projectRoot.filename().wstring()+
            std::wstring(objectPathLength-pathLength,L'x'));
#endif
    std::filesystem::create_directories(projectRoot);
    std::ofstream(projectRoot/"project.pprj")<<R"({"schema_version":1,"name":"Bundle test","language_version":"0.2","algebra":{"id":"A_gamma_v1","gamma":1},"sources":["main.p","sibling.p"]})";
    const auto projectCache=projectRoot/".penta-cache";
    auto projectOptions=options;
    projectOptions.dataDirectory=projectRoot;
    projectOptions.odeCacheDirectory=projectCache/"odes";
    auto runDocument=[&](std::string_view text,const std::filesystem::path& path) {
        std::ofstream output(path,std::ios::binary);
        output<<text;
        output.close();
        expect(static_cast<bool>(output),"save physical script for native document execution");
        language::AnalysisOptions analysis;
        analysis.sourceDirectory=path.parent_path();
        const auto identity=path.generic_u8string();
        analysis.sourceIdentity.assign(identity.begin(),identity.end());
        auto execution=projectOptions;
        if (path.parent_path()==projectRoot)
            execution.odeProjectLibrary=runtime::documentNativeLibraryForSource(path);
        auto result=runtime::execute(text,analysis,execution);
        if(!result.ok())diagnose(result);
        return result;
    };
    const std::string projectSource=R"P(
ode first(t,real x;real rate){x'=rate*x;}
ode second(t,real x;real rate){x'=-rate*x;}
function real threshold(real t,real x,real rate){return x-1.1;}
native function real offset(real x){return x-3.0;}
solution a=odesolve(first,x=1.0,rate=1.0,t0=0,t1=0.2,sample_step=0.1,method="bdf",rtol=1e-10,atol=1e-12,events=@threshold,event_direction=1,event_terminal=0);
solution b=odesolve(second,x=1.0,rate=1.0,t0=0,t1=0.2,sample_step=0.1,method="bdf",rtol=1e-10,atol=1e-12);
assert(abs(a.x(end)-exp(0.2))<1e-8);
assert(abs(b.x(end)-exp(-0.2))<1e-8);
record crossing=odeevents(a);
assert(length(crossing.t)==1&&abs(crossing.t(1)-log(1.1))<1e-7);
record offset_root=root(offset,[0.0,4.0]);
assert(offset_root.converged&&abs(offset_root.x-3.0)<1e-9);
record stats_a=odestats(a);
record stats_b=odestats(b);
display(stats_a.cache_key);
display(stats_b.cache_key);
display(stats_a.cache_hit,stats_b.cache_hit);
)P";
    const auto script=projectRoot/"main.p";
    const auto projectCold=runDocument(projectSource,script);
    expect(projectCold.ok()&&projectCold.output.size()==3&&projectCold.output[2]=="0 0",
        "same-shaped RHS bodies, implicit event and explicit solver callback use separate entry points");
    const auto coldCache=test::nativeDocumentCache(projectCache);
    expect(coldCache.libraries.size()==1&&coldCache.objects.size()==4&&
        coldCache.libraries.begin()->second.members.size()==4&&coldCache.standaloneLibraries.empty(),
        "two ODEs and two callbacks link as four objects in one script library");
    const auto projectWarm=runDocument(projectSource,script);
    const auto warmCache=test::nativeDocumentCache(projectCache);
    expect(projectWarm.ok()&&projectWarm.output.size()==3&&projectWarm.output[2]=="1 1"&&
        projectWarm.nativeCompilation.compilerAttempts==0&&warmCache.libraries==coldCache.libraries&&
        warmCache.objects==coldCache.objects,
        "warm script execution reuses existing objects and library without compiling or linking");

    const std::string siblingSource=R"P(
ode first(t,real x;real rate){x'=3*rate*x;}
solution s=odesolve(first,x=1.0,rate=1.0,t0=0,t1=0.2,sample_step=0.1,method="bdf",rtol=1e-10,atol=1e-12);
assert(abs(s.x(end)-exp(0.6))<1e-8);
)P";
    const auto sibling=projectRoot/"sibling.p";
    const auto siblingCold=runDocument(siblingSource,sibling);
    const auto beforeEdit=test::nativeDocumentCache(projectCache);
    expect(siblingCold.ok()&&siblingCold.nativeCompilation.compilerAttempts==1&&
        beforeEdit.libraries.size()==2&&beforeEdit.standaloneLibraries.empty(),
        "independent scripts with the same ODE name own two libraries");
    const auto mainBundle=coldCache.libraries.empty()?std::filesystem::path():coldCache.libraries.begin()->first;
    const auto siblingBundle=std::find_if(beforeEdit.libraries.begin(),beforeEdit.libraries.end(),
        [&](const auto& library){return library.first!=mainBundle;});
    const auto siblingUntouched=[&](const test::NativeDocumentCache& snapshot) {
        if(siblingBundle==beforeEdit.libraries.end())return false;
        const auto next=snapshot.libraries.find(siblingBundle->first);
        return next!=snapshot.libraries.end()&&next->second==siblingBundle->second;
    };
    auto projectEdit=projectSource;
    projectEdit.replace(projectEdit.find("x'=rate*x;"),10,"x'=2*rate*x;");
    projectEdit.replace(projectEdit.find("exp(0.2)"),8,"exp(0.4)");
    projectEdit.replace(projectEdit.find("log(1.1)"),8,"log(1.1)/2");
    const auto projectChanged=runDocument(projectEdit,script);
    const auto afterEdit=test::nativeDocumentCache(projectCache);
    expect(projectChanged.ok()&&projectChanged.output.size()==3&&projectCold.output.size()==3&&
        projectChanged.output[0]!=projectCold.output[0]&&projectChanged.output[1]==projectCold.output[1]&&
        projectChanged.output[2]=="0 1"&&projectChanged.nativeCompilation.compilerAttempts==1,
        "editing one RHS recompiles only that object and keeps the existing callbacks");
    const auto newMain=afterEdit.libraries.find(mainBundle);
    expect(afterEdit.libraries.size()==2&&newMain!=afterEdit.libraries.end()&&
        !coldCache.libraries.empty()&&
        newMain->second.binary!=coldCache.libraries.begin()->second.binary&&siblingUntouched(afterEdit)&&
        test::unchangedNativeObjects(beforeEdit,afterEdit)>=4,
        "editing one RHS relinks only its script and preserves other object files and the sibling DLL");

    auto eventEdit=projectEdit;
    eventEdit.replace(eventEdit.find("x-1.1"),5,"x-1.2");
    eventEdit.replace(eventEdit.find("log(1.1)"),8,"log(1.2)");
    const auto callbackChanged=runDocument(eventEdit,script);
    const auto afterCallback=test::nativeDocumentCache(projectCache);
    const auto callbackMain=afterCallback.libraries.find(mainBundle);
    const auto reused=test::unchangedNativeObjects(afterEdit,afterCallback);
    expect(callbackChanged.ok()&&callbackChanged.output.size()==3&&callbackChanged.output[2]=="1 1"&&
        afterCallback.libraries.size()==2&&callbackMain!=afterCallback.libraries.end()&&
        newMain!=afterEdit.libraries.end()&&callbackMain->second.members.size()==4&&
        callbackMain->second.binary!=newMain->second.binary&&
        siblingUntouched(afterCallback)&&afterCallback.standaloneLibraries.empty()&&
        reused>=4&&afterCallback.objects.size()==reused+1,
        "editing an event relinks the same script without recompiling either RHS or the other callback");

    const auto siblingWarm=runDocument(siblingSource,sibling);
    expect(siblingWarm.ok()&&siblingWarm.nativeCompilation.compilerAttempts==0&&
        test::nativeDocumentCache(projectCache).libraries==afterCallback.libraries,
        "running the sibling again leaves both active native libraries alone");
    const auto firstFileCleared=runDocument("display(1);",script);
    const auto remaining=test::nativeDocumentCache(projectCache);
    expect(firstFileCleared.ok()&&firstFileCleared.nativeCompilation.compilerAttempts==0&&
        remaining.libraries.size()==1&&siblingUntouched(remaining),
        "removing all native declarations retires only that script's active library");
    const auto secondFileCleared=runDocument("% All ODEs removed.\n",sibling);
    expect(secondFileCleared.ok()&&secondFileCleared.nativeCompilation.compilerAttempts==0&&
        test::nativeDocumentCache(projectCache).libraries.empty(),
        "running a script without native code produces no empty library");

    const auto standalone=root/"standalone";
    std::filesystem::create_directories(standalone);
    const auto noProject=standalone/"model.p";
    projectOptions.dataDirectory=standalone;
    projectOptions.odeCacheDirectory=standalone/".penta-cache"/"odes";
    const auto standaloneResult=runDocument(siblingSource,noProject);
    const auto standaloneCache=test::nativeDocumentCache(standalone/".penta-cache");
    expect(standaloneResult.ok()&&standaloneCache.libraries.size()==1&&
        standaloneCache.standaloneLibraries.empty(),"a saved .p outside a project also owns one library");

    const auto derivativeDocument=standalone/"derivatives.p";
    const std::string derivativeSource=R"P(
native function real cubic(real x){return x*x*x;}
assert(cubic(2)==8);
record d=thirdderivative(@cubic,2,1,2,3);
assert(abs(d.third(1)-36)<1e-10&&d.values(1)==8);
)P";
    const auto derivativeResult=runDocument(derivativeSource,derivativeDocument);
    const auto derivativeCache=test::nativeDocumentCache(standalone/".penta-cache");
    expect(derivativeResult.ok()&&derivativeCache.libraries.size()==2&&
        derivativeCache.objects.size()==standaloneCache.objects.size()+2&&
        derivativeCache.standaloneLibraries.empty(),
        "direct native and third-derivative callback ABIs coexist in one source library");
    const auto reusedDerivatives=runDocument(derivativeSource,derivativeDocument);
    const auto finalCache=test::nativeDocumentCache(standalone/".penta-cache");
    expect(reusedDerivatives.ok()&&reusedDerivatives.nativeCompilation.compilerAttempts==0&&
        finalCache.libraries==derivativeCache.libraries&&finalCache.objects==derivativeCache.objects,
        "both callback ABI object files and their shared library are reused");
    std::cout<<checks<<" native compilation/help checks, "<<failed<<" failures\n";
    return failed?1:0;
}
