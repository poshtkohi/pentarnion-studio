#include "runtime/interpreter.hpp"
#include "runtime/research_capture.hpp"
#include "research/research_archive.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
namespace {int checks=0;void run(penta::runtime::InterpreterSession& session,const std::string& source,const penta::runtime::ExecutionOptions& options,bool file=false,bool success=true,const penta::language::AnalysisOptions& analysis={}){++checks;const auto result=file?session.runFile(source,analysis,options):session.submit(source,analysis,options);if(result.ok()==success)return;for(const auto& d:result.analysis.diagnostics)std::cerr<<d.code<<": "<<d.message<<" near "<<source.substr(d.span.offset,100)<<'\n';for(const auto& d:result.runtimeDiagnostics)std::cerr<<d.code<<": "<<d.message<<" near "<<source.substr(d.span.offset,100)<<'\n';throw std::runtime_error("Research archive language fixture failed.");}}
int main(int argc,char**argv){using namespace penta::runtime;ExecutionOptions options;options.dataDirectory=std::filesystem::temp_directory_path()/("penta-archive-language-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));std::filesystem::create_directories(options.dataDirectory);options.odeCacheDirectory=options.dataDirectory/"kernels";options.maxOperations=100000000;if(argc>1)options.numericModuleDirectory=std::filesystem::absolute(argv[1]);try{
    InterpreterSession session;run(session,"rng(123);matrix discarded=rand(1,5);",options);std::mt19937_64 engine(123);for(unsigned i=0;i<5;++i)(void)engine();std::ostringstream expected;expected<<std::setprecision(17);for(unsigned i=0;i<3;++i){if(i)expected<<",";expected<<static_cast<double>(engine()>>11)*0x1.0p-53;}
    const auto script=std::string(R"(
matrix random_sample=rand(1,3);
assert(norm(random_sample-[)")+expected.str()+R"(])<1e-15);
native function real bowl(real x){return (x-2)^2;}
record fitted=minimize(bowl,0.0);
record data=options(format="fit",status="completed",cost=fitted.objective,samples=random_sample);
figure(61,"Name","Captured scientific plot");plot([0,1,2],[0,1,4]);xlabel("t");ylabel("square");
savearchive("random-fit.archive.json",data,options(name="Native random fit",workspace=options(samples=random_sample),overwrite=1));
record info=archiveinfo("random-fit.archive.json");assert(info.history_complete);assert(info.calls>=1);assert(info.invocations==1);
record loaded=loadarchive("random-fit.archive.json",data);assert(loaded.samples==random_sample);
record replayed=replayexperiment("random-fit.archive.json",options(output_directory="isolated-replay"));assert(replayed.ok);assert(replayed.invocations==1);
record catalogue=experimentcatalog(".",options(family="fit",scalar_path="cost",maximum=0.001));assert(catalogue.count==1);record entry=catalogueentry(catalogue,1);assert(entry.name=="Native random fit");
)";run(session,script,options,true);
    InterpreterSession console;run(console,"native function real square(real x){return x*x;}real a=3;",options);run(console,"real b=square(a);record calculation=options(format=\"native-calculation\",status=\"completed\",value=b);",options);run(console,"savearchive(\"console.archive.json\",calculation,options(name=\"Console study\",overwrite=1));",options);run(console,"record replayed=replayexperiment(\"console.archive.json\",options(output_directory=\"console-replay\"));assert(replayed.invocations==3);assert(b==9);",options);
    run(console,"record replayed=replayexperiment(\"console.archive.json\");",options,false,false);
    InterpreterSession budget;run(budget,"integer total=0;for(n=1:100){total=total+1;}record data=options(value=total);",options);run(budget,"for(n=1:100){total=total+1;}",options);run(budget,"savearchive(\"budget.archive.json\",data,options(overwrite=1));",options);
    run(budget,"record bounded=replayexperiment(\"budget.archive.json\",options(output_directory=\"budget-replay\",max_operations=2000));",options,false,false);
    run(budget,"record bounded=replayexperiment(\"budget.archive.json\",options(output_directory=\"budget-replay\",max_operations=3000));assert(bounded.operations<=3000);assert(bounded.invocations==3);",options);
    penta::language::AnalysisOptions imported;imported.sourceDirectory=options.dataDirectory;imported.moduleResolver=[&](const std::string&,const std::filesystem::path&)->std::optional<penta::language::ModuleSource>{return penta::language::ModuleSource{(options.dataDirectory/"captured-model.p").string(),"function real cube(real x){return x*x*x;}"};};InterpreterSession imports;run(imports,"import \"captured-model.p\" as model;real answer=model.cube(3);assert(answer==27);record data=options(value=answer);savearchive(\"imports.archive.json\",data,options(overwrite=1));",options,true,true,imported);run(imports,"record replayed=replayexperiment(\"imports.archive.json\",options(output_directory=\"imports-replay\"));assert(replayed.ok);",options);
    InterpreterSession algebras;run(algebras,"algebra H=builtin_algebra(\"quaternion\");element<H> q=element(H,1,2,3,4);record data=options(q=q);savearchive(\"quaternion.archive.json\",data,options(overwrite=1));record loaded=loadarchive(\"quaternion.archive.json\",data);assert(algebra_coefficients(loaded.q)==algebra_coefficients(q));",options,true);
    InterpreterSession gammaRecords;run(gammaRecords,"use_algebra(\"A_gamma\",gamma=1);record data=options(array=pentarray([i],[1]));savearchive(\"nd-gamma.archive.json\",data,options(overwrite=1));record info=archiveinfo(\"nd-gamma.archive.json\");assert(info.gamma_bound);",options,true);
    run(gammaRecords,"use_algebra(\"A_gamma\",gamma=0.5);record data=options(array=pentarray([i],[1]));record loaded=loadarchive(\"nd-gamma.archive.json\",data,options(allow_real_context=1));",options,true,false);
    {
        // Worksheet cells share both definitions and exact imported saved source.
        auto cellAnalysis=imported;
        const auto path=(options.dataDirectory/"trajectory.pw").generic_u8string();
        const std::string identity(path.begin(),path.end());
        cellAnalysis.sourceIdentity=identity+"#cell=setup";
        InterpreterSession cells;
        auto checkCell=[&](std::string_view source,const ExecutionOptions& invocation,const char* tag) {
            const auto result=cells.runCell(source,cellAnalysis,invocation);
            ++checks;
            if(!result.ok()){
                for(const auto& d:result.analysis.diagnostics)std::cerr<<d.code<<": "<<d.message<<'\n';
                for(const auto& d:result.runtimeDiagnostics)std::cerr<<d.code<<": "<<d.message<<'\n';
                throw std::runtime_error(tag);
            }
        };
        checkCell("import \"captured-model.p\" as model;real a=2;rng(123);matrix initial=rand(1,4);",options,"Worksheet setup");
        cellAnalysis.sourceIdentity=identity+"#cell=failed";
        if(cells.runCell("a=99;assert(0);",cellAnalysis,options).ok())
            throw std::runtime_error("Expected failed worksheet cell.");
        cellAnalysis.sourceIdentity=identity+"#cell=cancelled";
        auto cancelled=options;
        cancelled.cancellation=std::make_shared<std::atomic_bool>(true);
        if(cells.runCell("a=999;",cellAnalysis,cancelled).status!=ExecutionStatus::Cancelled)
            throw std::runtime_error("Expected cancelled worksheet cell.");
        cellAnalysis.sourceIdentity=identity+"#cell=capture";
        checkCell("real b=a+1;assert(b==3);assert(model.cube(b)==27);matrix next=rand(1,3);"
            "assert(norm(initial-next(1)*ones(1,4))>0);"
            "savearchive(\"worksheet.archive.json\",options(value=b,samples=next));",options,"Worksheet archive");
        const auto saved=penta::research::archive::read(options.dataDirectory/"worksheet.archive.json");
        const auto& history=saved.at("extension").at("history");
        if(history.size()!=2||history.at(0).at("identity")!=identity+"#cell=setup"||
           history.at(1).at("identity")!=identity+"#cell=capture"||history.at(0).at("mode")!="worksheet"||
           history.at(0).at("imports").size()!=1||history.at(0).at("initial_rng").empty())
            throw std::runtime_error("Worksheet archive did not retain two current ordered cells with import and RNG.");
        InterpreterSession fresh;
        const auto replay=fresh.submit("record replayed=replayexperiment(\"worksheet.archive.json\",options(output_directory=\"sheet-replay\"));"
            "assert(replayed.ok);assert(replayed.invocations==2);assert(replayed.source_history_complete);display(replayed.variables);",{},options);
        ++checks;
        if(!replay.ok()||replay.output.empty()||replay.output.back().find("b : real = 3")==std::string::npos)
            throw std::runtime_error("Fresh worksheet replay did not reconstruct b=3.");

        cellAnalysis.sourceIdentity=identity+"#cell=rerun";
        checkCell("a=a+1;",options,"First deliberate rerun");
        checkCell("a=a+1;",options,"Second deliberate rerun");
        cellAnalysis.sourceIdentity=identity+"#cell=second_archive";
        checkCell("assert(a==4);savearchive(\"worksheet-rerun.archive.json\",options(value=a));",options,"Second worksheet archive");
        const auto second=penta::research::archive::read(options.dataDirectory/"worksheet-rerun.archive.json");
        const auto& executions=second.at("extension").at("history");
        const auto reruns=std::count_if(executions.begin(),executions.end(),[&](const auto& item) {
            return item.at("identity")==identity+"#cell=rerun";
        });
        if(executions.size()!=5||reruns!=2)throw std::runtime_error("Worksheet history collapsed distinct reruns.");
    }
    {
        detail::ResearchCapture capture;
        capture.invocations.resize(detail::ResearchCapture::maximumInvocations);
        detail::beginResearchInvocation(capture,{},detail::ResearchInvocationMode::Worksheet);
        detail::appendResearchInvocation(capture,"real v=1;",{});
        ++checks;
        if(capture.historyComplete||capture.invocations.size()!=detail::ResearchCapture::maximumInvocations)
            throw std::runtime_error("Bounded replay capture overstates completeness.");
    }
    std::cout<<"PASS "<<checks<<" research archive language checks\n";
}catch(const std::exception& e){std::cerr<<"FAIL after "<<checks<<": "<<e.what()<<'\n';return 1;}std::error_code ignored;std::filesystem::remove_all(options.dataDirectory,ignored);}

