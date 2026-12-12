#include "runtime/interpreter.hpp"
#include "plotting/native_export.hpp"
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>

int main(){using namespace penta::runtime;int checks=0,failures=0;auto expect=[&](bool value,const char* message){++checks;if(!value){++failures;std::cerr<<"FAIL: "<<message<<'\n';}};
    const auto directory=std::filesystem::temp_directory_path()/("penta-publication-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));std::filesystem::create_directories(directory);ExecutionOptions options;options.dataDirectory=directory;options.nativeFigureExport=true;
    auto run=[&](const std::string& source,bool good=true){const auto result=execute(source,{},options);if(result.ok()!=good){for(const auto& d:result.analysis.diagnostics)std::cerr<<d.code<<": "<<d.message<<'\n';for(const auto& d:result.runtimeDiagnostics)std::cerr<<d.code<<": "<<d.message<<'\n';}expect(result.ok()==good,"publication language program has expected success/failure");return result;};
    run("matrix x=linspace(0,6.28,100);record style=options(colors=[1,0,0;0,0,1],line_width=2.0,line_style=\"dash\",font_size=8.0,legend_location=\"northwest\");figure(1);plotstyle(style);plot(x,sin(x));hold(\"on\");plot(x,cos(x));hold(\"off\");legend(\"sine\",\"cosine\",options(location=\"northwest\",box=1));axis([0,6.3,-1.2,1.2]);xlabel(\"time\");ylabel(\"value\");title(\"Native headless publication curves\");exportgraphics(\"curves.png\",options(width_cm=8.0,height_cm=6.0,dpi=100));");
    const auto curves=directory/"curves.png";
    expect(std::filesystem::is_regular_file(curves),"headless exportgraphics creates an image without a GUI");
    if(std::filesystem::is_regular_file(curves)){
        std::ifstream image(curves,std::ios::binary);
        std::array<unsigned char,24> header{};
        image.read(reinterpret_cast<char*>(header.data()),static_cast<std::streamsize>(header.size()));
        const auto dimension=[&](std::size_t offset) {
            std::uint32_t value=0;
            for(std::size_t k=0;k<4;++k)value=(value<<8)|header[offset+k];
            return value;
        };
        constexpr auto width=315u,height=236u;
        expect(image.good()&&dimension(16)==width&&dimension(20)==height,
               "the PNG retains the dimensions requested in exportgraphics");
        expect(std::filesystem::file_size(curves)<width*height*3/2,
               "headless exportgraphics losslessly compresses a regular full-size PNG");
    }
    {
        penta::plotting::NativeFigureScene scene;
        FigureAction curve;
        curve.kind=FigureActionKind::Plot;
        curve.dimensions=2;
        curve.axes={-1,-1,-1};
        curve.algebraId="A_gamma_v1";
        curve.gamma=.5;
        curve.curves.push_back({{{0,0,0},{1,1,0}},"response"});
        scene.ingest(curve);
        auto plot=scene.panels().front();
        expect(plot.context.find(" | \xCE\xB3=0.5")!=std::string::npos&&plot.algebraId=="A_gamma_v1"&&plot.gamma==.5,
            "ordinary plots display gamma as Greek without altering their algebra identity or parameter");

        penta::plotting::PngOptions raster;
        raster.width=320;
        raster.height=220;
        for (const std::string symbol : {"\xCE\xB3","\xCE\xB7","\xCE\xBB"}) {
            plot.context="?";
            const auto unknown=penta::plotting::rasterRgb({plot},raster);
            plot.context="??";
            const auto twoUnknown=penta::plotting::rasterRgb({plot},raster);
            plot.context=symbol;
            const auto greek=penta::plotting::rasterRgb({plot},raster);
            expect(greek!=unknown&&greek!=twoUnknown,"bitmap plot annotations render the actual Greek glyph");
        }
        plot.title="\\gamma=1";
        plot.latex[0]=true;
        const auto mathName=penta::plotting::rasterRgb({plot},raster);
        plot.title="\xCE\xB3=1";
        const auto mathSymbol=penta::plotting::rasterRgb({plot},raster);
        expect(mathName==mathSymbol,"a TeX gamma and a literal Greek gamma produce the same bitmap title");
        plot.title="\\gammafoo";
        const auto otherControl=penta::plotting::rasterRgb({plot},raster);
        plot.latex[0]=false;
        expect(otherControl==penta::plotting::rasterRgb({plot},raster),
            "bitmap conversion only recognizes complete Greek control words");
        plot.xLabel="T(S)";
        const auto uppercase=penta::plotting::rasterRgb({plot},raster);
        plot.xLabel="T(s)";
        const auto lag=penta::plotting::rasterRgb({plot},raster);
        plot.xLabel="t(s)";
        const auto time=penta::plotting::rasterRgb({plot},raster);
        expect(time!=lag&&lag!=uppercase,"bitmap plot axes retain case in t(s) and T(s)");
    }
    run("figure(1);matrix x=[0,1];plot(x,x);exportgraphics(\"curves.png\");",false);
    run("figure(1);matrix x=[0,1];plot(x,x);exportgraphics(\"curves.png\",options(overwrite=1,width_cm=8.0,height_cm=6.0,dpi=100));");
    run("figure(1);matrix x=[0,1];subplot(1,2,1);plot(x,x);subplot(1,2,2);plot(x,-x);linkaxes([1,2],\"x\");exportgraphics(\"subplot.png\",options(subplot=2,width_cm=8.0,height_cm=6.0,dpi=100));");
    expect(std::filesystem::is_regular_file(directory/"subplot.png"),"headless export can select one subplot");
    run("figure(1);matrix x=[0,1];subplot(1,2,1);plot(x,x);subplot(1,2,2);plot(x,-x);"
        "exportgraphics(\"compact.png\",options(layout=\"compact\"));");
    expect(std::filesystem::is_regular_file(directory/"compact.png"),"headless exportgraphics accepts compact PNG layout");
    run("figure(1);matrix x=[0,1];plot(x,x);exportgraphics(\"compact.svg\",options(layout=\"compact\"));",false);
    expect(!std::filesystem::exists(directory/"compact.svg"),"compact vector export leaves no file");
    run("figure(1);matrix x=[0,1];plot(x,x);exportgraphics(\"invalid-layout.png\",options(layout=\"narrow\"));",false);
    run("plotstyle(options(colors=[1.1,0,0]));",false);
    run("plotstyle(options(line_width=0));",false);
    run("xlim([1,0]);",false);
    run("hold(\"invalid\");",false);
    run("legend(1.0);",false);
    run("figure(1);matrix x=[0,1];plot(x,x);exportgraphics(\"bad.bmp\");",false);
    run("figure(1);matrix x=[0,1];plot(x,x);exportgraphics(\"large.png\",options(width_cm=100.0,height_cm=100.0,dpi=1200));",false);
    expect(!std::filesystem::exists(directory/"large.png"),"oversized export leaves no partial image");
    options.nativeFigureExport=false;const auto gui=run("figure(1);matrix x=[0,1];plot(x,x);exportgraphics(\"native-vector.pdf\",options(width_cm=16.0,height_cm=10.0,dpi=150));");
    expect(gui.figureActions.back().kind==FigureActionKind::ExportPlot&&gui.figureActions.back().exportOptions.has_value(),"GUI export is a typed deferred action with physical dimensions");
    expect(!std::filesystem::exists(directory/"native-vector.pdf"),"numerical worker does not instantiate Qt or pretend to render a PDF");
    std::error_code ignored;std::filesystem::remove_all(directory,ignored);std::cout<<checks<<" publication language checks, "<<failures<<" failures\n";return failures?1:0;
}
