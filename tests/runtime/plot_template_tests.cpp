#include "plotting/plot_template.hpp"
#include "plotting/native_export.hpp"
#include "runtime/interpreter.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace penta;
int main(){int failures=0,checks=0;auto expect=[&](bool okay,const char* text){++checks;if(!okay){++failures;std::cerr<<text<<'\n';}};const auto directory=std::filesystem::temp_directory_path()/("penta-template-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));std::filesystem::create_directories(directory);
    try{plotting::PlotTemplate source;source.style.colors={{{.1,.2,.3}}};source.style.fontFamily="serif";source.style.fontSize=17;source.style.legendLabels={"full λ","ordered p*q"};source.style.lineStyle="dash";source.style.limits[0]=runtime::AxisLimits{-3,4};source.style.colorLimits=runtime::AxisLimits{-1,1};source.labels={"$\\alpha_1$","time λ","response","z","Unicode μ caption"};source.latex={true,false,false,false,false};const auto path=directory/"style.json";plotting::writePlotTemplate(source,path);const auto read=plotting::readPlotTemplate(path);expect(read.style==source.style&&read.labels==source.labels&&read.latex==source.latex,"Template roundtrip retains complete styles, Unicode and per-label LaTeX flags.");bool rejected=false;try{plotting::writePlotTemplate({},path);}catch(const std::exception&){rejected=true;}expect(rejected&&plotting::readPlotTemplate(path).labels==source.labels,"An existing template is preserved without explicit overwrite.");
        runtime::FigureAction plot;plot.kind=runtime::FigureActionKind::Plot;plot.dimensions=2;plot.axes={-1,-1,-1};plot.curves.push_back({{{0,1,0},{1,2,0}},"original"});runtime::FigureAction apply;apply.kind=runtime::FigureActionKind::ApplyPlotTemplate;apply.plotTemplate=std::make_shared<const plotting::PlotTemplate>(source);plotting::NativeFigureScene scene;scene.ingest({plot,apply});const auto panel=scene.panels().front();expect(panel.curves[0].points==plot.curves[0].points&&panel.style==source.style&&panel.title==source.labels[0]&&panel.latex==source.latex,"Applying a headless template preserves original samples.");
        runtime::ExecutionOptions options;options.dataDirectory=directory;options.nativeFigureExport=true;const auto result=runtime::execute("figure(1);plot([0,1],[1,2]);plotstyle(options(font_family=\"serif\",line_width=3));title(\"$p+q$\");saveplottemplate(\"language-style.json\");plotstyle(options(line_width=1));loadplottemplate(\"language-style.json\");",{},options);if(!result.ok()){for(const auto& d:result.analysis.diagnostics)std::cerr<<d.message<<'\n';for(const auto& d:result.runtimeDiagnostics)std::cerr<<d.message<<'\n';}expect(result.ok(),"Language can save/apply a data-only style in headless execution.");if(result.ok()){plotting::NativeFigureScene languageScene;languageScene.ingest(result.figureActions);expect(languageScene.currentTemplate().style.lineWidth==3&&languageScene.currentTemplate().labels[0]=="$p+q$","Restored language styles and labels take effect.");}
        std::ofstream(directory/"deep.json")<<std::string(40,'[')<<std::string(40,']');rejected=false;try{(void)plotting::readPlotTemplate(directory/"deep.json");}catch(const std::exception&){rejected=true;}expect(rejected,"Deep malformed input is rejected within parser depth allowance.");std::ofstream(directory/"unknown.json")<<"{\"format\":\"PentarnionPlotTemplate\",\"version\":99}";rejected=false;try{(void)plotting::readPlotTemplate(directory/"unknown.json");}catch(const std::exception&){rejected=true;}expect(rejected,"Unsupported template versions never execute or apply.");
        expect(runtime::plotDisplayText("ell, ell component; bell, ell_index, \\ell")==
            "ℓ, ℓ component; bell, ell_index, \\ell",
            "Plot display formatting preserves identifiers and explicit TeX.");
        expect(runtime::plotDisplayAlgebraId("A_gamma_v1")=="Aᵧ",
            "The built-in family has a mathematical display name.");
        const auto legend=runtime::execute(
            "figure(2);plot([0,1],[1,2]);plotstyle(options(legend_font_size=16));"
            "legend(\"$i$\",\"$\\\\ell$\",options(location=\"outside\",font_size=18));"
            "saveplottemplate(\"legend-style.json\");",{},options);
        expect(legend.ok(),"The language accepts mathematical legend text and an explicit size.");
        if(legend.ok()) {
            const auto style=plotting::readPlotTemplate(directory/"legend-style.json").style;
            expect(style.legendFontSize==18&&style.legendLocation=="outside",
                "The legend font size is checked and saved independently of the plot font.");
            expect(style.contextVisible,"Plot templates without a context setting show it by default.");
        }
        const auto presentation = runtime::execute(R"P(
            real rho = .075;
            plot([0,1],[1,2]);
            plotstyle(options(title_near_axes=true,legend_columns=2));
            legend("Initial","Exact","Computed",options(columns=1,location="eastoutside",box=1));
            title("Kerr ($\\rho={}$)","Value",rho);
            caption("Frame {}","Interpreter","none","Value",9007199254740993);
            saveplottemplate("presentation-style.json");
        )P",{},options);
        expect(presentation.ok(),"Figure text accepts a checked scalar value and legends accept explicit column counts.");
        if (presentation.ok()) {
            const auto saved = plotting::readPlotTemplate(directory/"presentation-style.json");
            expect(saved.labels[0] == "Kerr ($\\rho=0.075$)" && saved.labels[4] == "Frame 9007199254740993" && !saved.latex[4],
                "Numeric substitution formats signed real/integer values and preserves the interpreter setting.");
            expect(saved.style.legendColumns == 1 && saved.style.titleNearAxes && saved.style.legendLocation == "eastoutside",
                "Legend columns and close title placement round-trip in the plot template.");
        }
        expect(!runtime::execute(R"(title("No placeholder","Value",1);)",{},options).ok(),
            "Figure text rejects a missing numeric placeholder.");
        expect(!runtime::execute(R"(title("Repeat {} {}","Value",1);)",{},options).ok(),
            "Figure text rejects ambiguous numeric substitution.");
        expect(!runtime::execute(R"(legend("Samples",options(columns=13));)",{},options).ok(),
            "Legend columns outside the supported range are rejected.");
        const auto position = runtime::execute(R"P(
            plot([0,1],[1,2]);
            legend("Samples",options(location="eastoutside",position=[.41,.16]));
            saveplottemplate("position.json");
            plotstyle(options(legend_location="northwest"));
            saveplottemplate("location.json");
            plotstyle(options(legend_position=[.6;.3]));
            saveplottemplate("style-position.json");
            legend("Samples",options(position=[]));
            saveplottemplate("position-cleared.json");
            loadplottemplate("position.json");
        )P",{},options);
        expect(position.ok(),"Legend position accepts real row and column vectors and an empty reset.");
        if(position.ok()) {
            const auto first=plotting::readPlotTemplate(directory/"position.json").style;
            expect(first.legendPosition==std::array{.41,.16}&&first.legendLocation=="eastoutside",
                "A legend position is saved alongside its fallback location.");
            const auto location=plotting::readPlotTemplate(directory/"location.json").style;
            expect(!location.legendPosition&&location.legendLocation=="northwest",
                "Selecting a legend location clears a prior axes position.");
            const auto stylePosition=plotting::readPlotTemplate(directory/"style-position.json").style;
            expect(stylePosition.legendPosition==std::array{.6,.3},
                "A plot style sets the same normalized position as the legend command.");
            const auto cleared=plotting::readPlotTemplate(directory/"position-cleared.json").style;
            expect(!cleared.legendPosition&&cleared.legendLocation=="northwest",
                "An empty position restores the fallback legend location.");
            plotting::NativeFigureScene scene;
            scene.ingest(position.figureActions);
            expect(scene.currentTemplate().style.legendPosition==first.legendPosition,
                "Applying the saved template restores its legend position.");
        }
        expect(!runtime::execute(R"(legend("Samples",options(position=[-.1,.4]));)",{},options).ok(),
            "Legend positions below zero are rejected.");
        expect(!runtime::execute(R"(plotstyle(options(legend_position=[.1,1.1]));)",{},options).ok(),
            "Legend positions above one are rejected.");
        expect(!runtime::execute(R"(legend("Samples",options(position=[.1,.2,.3]));)",{},options).ok(),
            "Legend positions require exactly two coordinates.");
        const auto context=runtime::execute(
            "figure(3);subplot(1,2,1);plot([0,1],[1,2]);caption(\"Custom caption\");"
            "plotstyle(options(context_visible=0));saveplottemplate(\"context-style.json\");"
            "subplot(1,2,2);plot([0,1],[1,2]);",{},options);
        expect(context.ok(),"The language accepts a per-subplot context visibility setting.");
        if(context.ok()) {
            const auto saved=plotting::readPlotTemplate(directory/"context-style.json");
            expect(!saved.style.contextVisible&&saved.labels[4]=="Custom caption",
                "A template keeps the hidden context setting and the explicit caption.");
            plotting::NativeFigureScene contextScene;
            contextScene.ingest(context.figureActions);
            const auto selected=contextScene.panels(3,1);
            const auto other=contextScene.panels(3,2);
            expect(selected.size()==1&&!selected.front().style.contextVisible&&
                other.size()==1&&other.front().style.contextVisible,
                "Changing context visibility affects only the selected subplot.");
            if(!selected.empty()) {
                const auto& hidden=selected.front();
                plotting::PngOptions imageOptions;
                imageOptions.width=600;
                imageOptions.height=420;
                const auto rendered=plotting::rasterRgb({hidden},imageOptions);
                auto withoutContext=hidden;
                withoutContext.context.clear();
                expect(!hidden.context.empty()&&rendered==plotting::rasterRgb({withoutContext},imageOptions),
                    "The headless rendering omits the hidden footer and retains its source context.");
                auto shown=hidden;
                shown.style.contextVisible=true;
                expect(rendered!=plotting::rasterRgb({shown},imageOptions),
                    "Restoring context visibility draws the footer again.");
            }
        }
        expect(runtime::execute("plotstyle(options(context_visible=false));"
            "plotstyle(options(context_visible=true));",{},options).ok(),
            "The style accepts Boolean literals for context visibility.");
        expect(!runtime::execute("plotstyle(options(context_visible=2));",{},options).ok(),
            "The style rejects non-Boolean numeric context visibility.");
        const auto scalarStyle=runtime::execute(R"P(
            figure(4); subplot(1,2,1);
            plotstyle(options(color_limits=[0,6],color_map=[1,1,1;0,.2,.6]));
            saveplottemplate("scalar-style.json");
            plotstyle(options(color_limits=[],color_map=[]));
            saveplottemplate("scalar-style-defaults.json");
            loadplottemplate("scalar-style.json");
            subplot(1,2,2);
        )P",{},options);
        expect(scalarStyle.ok(),"Scalar color-map options are accepted and round-trip in a plot template.");
        if(scalarStyle.ok()) {
            const auto custom=plotting::readPlotTemplate(directory/"scalar-style.json").style;
            const auto cleared=plotting::readPlotTemplate(directory/"scalar-style-defaults.json").style;
            expect(custom.colorLimits==runtime::AxisLimits{0,6}&&custom.colorMap.size()==2,
                "The template keeps the color limits and the two RGB control rows.");
            if(custom.colorMap.size()==2) {
                expect(runtime::plotScalarColor(custom,0)==custom.colorMap.front()&&
                    runtime::plotScalarColor(custom,.5)==std::array{.5,.6,.8}&&
                    runtime::plotScalarColor(custom,1)==custom.colorMap.back(),
                    "A scalar color map interpolates from its first to its last RGB row.");
            }
            expect(!cleared.colorLimits&&cleared.colorMap.empty(),"Empty options restore automatic limits and default colors.");
        }
        expect(!runtime::execute(R"(plotstyle(options(color_limits=[0,0]));)",{},options).ok(),
            "Degenerate scalar limits are rejected.");
        expect(!runtime::execute(R"(plotstyle(options(color_map=[.2,0,0]));)",{},options).ok(),
            "Scalar maps require at least two RGB rows.");
        expect(!runtime::execute(R"(plotstyle(options(color_map=[0,0,0;1.1,1,1]));)",{},options).ok(),
            "RGB channels outside the unit interval are rejected.");
        runtime::PlotStyle invalidLegend;
        invalidLegend.legendFontSize=73;
        rejected=false;
        try { runtime::validatePlotStyle(invalidLegend); }
        catch(const std::invalid_argument&) { rejected=true; }
        expect(rejected,"Legend sizes outside the publication size range are rejected.");
    }catch(const std::exception& error){++failures;std::cerr<<error.what()<<'\n';}std::error_code ignored;std::filesystem::remove_all(directory,ignored);std::cout<<checks<<" template checks, "<<failures<<" failures\n";return failures?1:0;}
