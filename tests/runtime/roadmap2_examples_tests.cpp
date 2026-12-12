#include "ide/worksheet_format.hpp"
#include "runtime/interpreter.hpp"
#include <nlohmann/json.hpp>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>

int main(){
    namespace fs=std::filesystem;
    const fs::path sourceRoot=PENTA_SOURCE_DIR;
    const auto temporary=fs::temp_directory_path()/("penta-roadmap2-examples-"+
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    int failures=0,checks=0;
    const auto read=[](const fs::path& path){std::ifstream f(path,std::ios::binary);
        if(!f)throw std::runtime_error("Cannot read example: "+path.string());
        return std::string(std::istreambuf_iterator<char>(f),{});};
    try{
        const std::vector<std::string> topics{
            "dynamics-and-bifurcations/native-discovery","pdes-and-finite-elements/parallel-pdes","pdes-and-finite-elements/stiff-pdes","pdes-and-finite-elements/pde-patterns",
            "dynamics-and-bifurcations/periodic-orbits","geometry-and-physical-models/differential-geometry","statistics-and-signal-processing/global-sensitivity",
            "inference-and-experiment-design/native-inference-and-refits","algebra-and-identities/exact-pentarnion-symbolics",
            "differential-algebraic-equations/implicit-daes-and-hybrid-events","geometry-and-physical-models/native-mechanics",
            "linear-algebra-and-tensors/multidimensional-fields","visualization/field-animation","visualization/publication-plots",
            "graphs-and-networks/graph-theory","graphs-and-networks/interactive-graphs","research-tools-and-studio/portable-code-export",
            "research-tools-and-studio/research-explorer","geometry-and-physical-models/real-geometry","geometry-and-physical-models/differential-forms",
            "pdes-and-finite-elements/surface-diffusion","pdes-and-finite-elements/parallel-pde-experiments","graphs-and-networks/native-networks",
            "geometry-and-physical-models/constrained-mechanics","validated-dynamics/tiered-ode-verification","published-studies/paper2-spin-geometry",
            "statistics-and-signal-processing/solver-summary-sensitivity","geometry-and-physical-models/physical-quantities","differential-algebraic-equations/hybrid-event-sensitivities",
            "pdes-and-finite-elements/high-order-finite-elements","dynamics-and-bifurcations/bifurcation-point-refinement","research-tools-and-studio/experiment-bundles",
            "symbolic-calculus-and-series/native-third-derivatives"};
        fs::create_directories(temporary);
        for(const auto& topic:topics){
            const auto folder=sourceRoot/"examples"/topic;
            const auto project=nlohmann::json::parse(read(folder/"project.pprj"));
            penta::language::AnalysisOptions analysis;
            analysis.sourceDirectory=folder;
            penta::runtime::ExecutionOptions execution;
            execution.dataDirectory=temporary/topic;
            execution.odeCacheDirectory=temporary/"native-cache";
            execution.nativeFigureExport=true;
            fs::create_directories(execution.dataDirectory);
            for(const auto& entry:project.at("sources")){
                const auto name=entry.get<std::string>();
                // Throughput measurements are executed separately with controlled
                // worker settings; keep the example smoke suite deterministic.
                if(name=="benchmark.p")continue;
                auto source=read(folder/name);
                auto sourceAnalysis=analysis;
                if(fs::path(name).extension()==".pw"){
                    const auto sheet=penta::worksheet::decode(source);
                    sourceAnalysis.algebraId=sheet.algebra;
                    sourceAnalysis.gamma=sheet.gamma;
                    sourceAnalysis.languageVersion=sheet.language;
                    source=penta::worksheet::exportSource(sheet);
                }
                const auto result=penta::runtime::execute(source,sourceAnalysis,execution);
                ++checks;
                if(!result.ok()){
                    ++failures;std::cerr<<"FAIL "<<topic<<'/'<<name<<'\n';
                    for(const auto& d:result.analysis.diagnostics)std::cerr<<d.code<<": "<<d.message<<'\n';
                    for(const auto& d:result.runtimeDiagnostics)std::cerr<<d.code<<": "<<d.message<<'\n';
                }else std::cout<<topic<<'/'<<name<<": "<<result.operations<<" operations, "
                    <<result.figureActions.size()<<" figure actions\n";
            }
        }
    }catch(const std::exception& error){++failures;std::cerr<<error.what()<<'\n';}
    // Preserve failed outputs for diagnosis; successful tests leave no caches.
    if(!failures){std::error_code ec;fs::remove_all(temporary,ec);}
    else std::cerr<<"Failure artifacts: "<<temporary.string()<<'\n';
    std::cout<<checks<<" roadmap2 examples, "<<failures<<" failures\n";
    return failures?1:0;
}
