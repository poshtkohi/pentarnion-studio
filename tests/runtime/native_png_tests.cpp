#include "plotting/native_export.hpp"
#include <zlib.h>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>

namespace {
int checks=0,failures=0;
void expect(bool value,const char* message){++checks;if(!value){++failures;std::cerr<<"FAIL: "<<message<<'\n';}}
std::vector<unsigned char> bytes(const std::filesystem::path& path){std::ifstream file(path,std::ios::binary);return std::vector<unsigned char>(std::istreambuf_iterator<char>(file),{});}
std::uint32_t integer(const std::vector<unsigned char>& data,std::size_t at){return (std::uint32_t(data.at(at))<<24)|(std::uint32_t(data.at(at+1))<<16)|(std::uint32_t(data.at(at+2))<<8)|data.at(at+3);}
struct Decoded {int width=0,height=0,density=0;std::vector<unsigned char> pixels;std::string metadata;};
std::size_t colorCount(const Decoded& image,std::array<unsigned char,3> color){
    std::size_t count=0;
    for(int y=0;y<image.height;++y)for(int x=0;x<image.width;++x){
        const auto at=static_cast<std::size_t>(y)*(image.width*3+1)+1+static_cast<std::size_t>(x)*3;
        if(image.pixels[at]==color[0]&&image.pixels[at+1]==color[1]&&image.pixels[at+2]==color[2])++count;
    }
    return count;
}
Decoded decode(const std::vector<unsigned char>& png){
    expect(png.size()>8&&png[0]==137&&png[1]==80&&png[2]==78&&png[3]==71,"valid native PNG signature");Decoded result;std::vector<unsigned char> compressed;
    for(std::size_t at=8;at+12<=png.size();){const auto size=integer(png,at);const std::string type(reinterpret_cast<const char*>(png.data()+at+4),4);if(size>png.size()-at-12)throw std::runtime_error("Malformed PNG chunk size.");const auto value=crc32(0L,png.data()+at+4,size+4);expect(value==integer(png,at+8+size),"independent zlib CRC validates PNG chunk");
        if(type=="IHDR"){result.width=static_cast<int>(integer(png,at+8));result.height=static_cast<int>(integer(png,at+12));expect(png[at+16]==8&&png[at+17]==2,"native PNG stores full 8-bit RGB pixels");}
        if(type=="pHYs")result.density=static_cast<int>(integer(png,at+8));
        if(type=="IDAT")compressed.insert(compressed.end(),png.begin()+static_cast<std::ptrdiff_t>(at+8),png.begin()+static_cast<std::ptrdiff_t>(at+8+size));
        if(type=="iTXt")result.metadata.assign(reinterpret_cast<const char*>(png.data()+at+8+16),size-16);
        at+=size+12;
    }
    uLongf count=static_cast<uLongf>(result.height)*(static_cast<uLongf>(result.width)*3+1);result.pixels.resize(count);
    expect(uncompress(result.pixels.data(),&count,compressed.data(),static_cast<uLong>(compressed.size()))==Z_OK&&count==result.pixels.size(),"independent zlib decoder accepts native lossless PNG stream");
    return result;
}
}
int main(){using namespace penta;using namespace penta::plotting;const auto folder=std::filesystem::temp_directory_path()/("penta-png-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));std::filesystem::create_directories(folder);
    try{
        NativePanel p;p.title="Native publication test";p.xLabel="time";p.yLabel="value";p.context="A_gamma_v1 | gamma=1";p.style.fontSize=8;p.style.colors={{{1,0,0}}};p.curves.push_back({{{0,0,0},{1,1,0},{2,0,0}},"fitted model"});
        const auto unchanged=p.curves[0].points;PngOptions options;options.width=480;options.height=320;const auto path=folder/"curve.png";writePng({p},path,options);const auto original=bytes(path);const auto image=decode(original);
        expect(image.width==480&&image.height==320&&image.density==5906,"requested dimensions and physical DPI preserved");
        expect(image.metadata.find(p.title)!=std::string::npos&&image.metadata.find(p.context)!=std::string::npos,"original title and algebra provenance retained in PNG metadata");
        auto compact=options;
        compact.compress=true;
        const auto compactPath=folder/"curve-compressed.png";
        writePng({p},compactPath,compact);
        const auto compactBytes=bytes(compactPath);
        const auto compactImage=decode(compactBytes);
        expect(compactBytes.size()<original.size()/4,"opt-in lossless compression reduces a sparse scientific plot's file size");
        expect(compactImage.width==image.width&&compactImage.height==image.height&&compactImage.density==image.density&&
            compactImage.pixels==image.pixels&&compactImage.metadata==image.metadata,
            "lossless compression preserves every pixel, plot label, dimension and physical DPI");
        std::size_t red=0;for(int y=0;y<image.height;++y)for(int x=0;x<image.width;++x){const auto at=static_cast<std::size_t>(y)*(image.width*3+1)+1+static_cast<std::size_t>(x)*3;if(image.pixels[at]>240&&image.pixels[at+1]<10&&image.pixels[at+2]<10)++red;}
        expect(red>200,"configured red curve is present in independently decoded pixels");expect(p.curves[0].points==unchanged,"native export leaves original scientific samples unchanged");
        NativePanel decimal=p;decimal.title.clear();decimal.context.clear();decimal.style.fontSize=16;decimal.style.legendVisible=false;decimal.curves[0].points={{{0,-.6,0},{1,.6,0}}};writePng({decimal},folder/"decimal-labels.png",options);const auto decimalImage=decode(bytes(folder/"decimal-labels.png"));std::size_t trailingDigitInk=0;
        for(int y=160;y<265;++y)for(int x=40;x<51;++x){const auto at=static_cast<std::size_t>(y)*(decimalImage.width*3+1)+1+static_cast<std::size_t>(x)*3;if(decimalImage.pixels[at]<80&&decimalImage.pixels[at+1]<80&&decimalImage.pixels[at+2]<80)++trailingDigitInk;}
        expect(trailingDigitInk>25,"adaptive axis margin displays the complete trailing decimal digit instead of truncating numerical tick labels");
        auto reject=[&](auto action,const char* message){bool caught=false;try{action();}catch(const std::exception&){caught=true;}expect(caught,message);};
        reject([&]{writePng({p},path,options);},"existing image is protected without explicit overwrite");expect(bytes(path)==original,"rejected overwrite leaves existing image byte-identical");
        options.overwrite=true;options.width=500;writePng({p},path,options);expect(decode(bytes(path)).width==500,"explicit overwrite atomically replaces destination");
        auto stopped=options;stopped.cancellation=std::make_shared<std::atomic_bool>(true);reject([&]{writePng({p},folder/"cancelled.png",stopped);},"headless rendering supports cancellation");expect(!std::filesystem::exists(folder/"cancelled.png"),"cancelled export leaves no partial destination");
        auto bounded=options;bounded.maximumPixels=2;reject([&]{writePng({p},folder/"oversize.png",bounded);},"pixel budget rejected before allocating a frame");
        auto quota=options;quota.maximumRasterOperations=10;reject([&]{writePng({p},folder/"quota.png",quota);},"native raster work quota bounds expensive drawing");
        reject([&]{writePng({p},"relative.png",options);},"native destination must be an absolute caller-controlled path");
        NativePanel huge=p;huge.curves[0].points={{{-1e300,-1e300,0},{1e300,1e300,0}}};writePng({huge},folder/"huge.png",options);expect(std::filesystem::is_regular_file(folder/"huge.png"),"finite extreme coordinates normalize without GPU/float overflow");
        NativePanel mesh;mesh.title="Real level set mesh";mesh.style.fontSize=8;mesh.dimensions=3;mesh.mesh=runtime::PlotMesh{{{{0,0,0},{1,0,0},{0,1,0},{0,0,1}}},{{{0,1,2},{0,1,3},{0,2,3}}},{},{0,1,2,3},"tetrahedron"};writePng({mesh},folder/"mesh.png",options);expect(std::filesystem::is_regular_file(folder/"mesh.png"),"3D mesh scalar projection renders without Qt/OpenGL");
        NativePanel geometry=mesh;geometry.mesh->scalars.clear();geometry.style.colors={{{1,0,1}}};geometry.style.colorLimits=runtime::AxisLimits{-100,100};
        writePng({geometry},folder/"geometry-without-values.png",options);const auto geometryImage=decode(bytes(folder/"geometry-without-values.png"));
        expect(colorCount(geometryImage,{255,0,255})>100,"uncoloured surface geometry uses the configured mesh colour without requiring field samples");
        expect(geometry.mesh->scalars.empty(),"export does not invent or attach scalar values to pure geometry");
        NativePanel circle;circle.style.fontSize=8;circle.style.colors={{{1,0,1}}};circle.mesh=runtime::PlotMesh{{{{0,-1,0},{1,0,0},{0,1,0},{-1,0,0}}},{},{{{0,1},{1,2},{2,3},{3,0}}},{},"circle boundary"};
        writePng({circle},folder/"geometry-boundary-without-values.png",options);
        expect(colorCount(decode(bytes(folder/"geometry-boundary-without-values.png")),{255,0,255})>100,"segment-only geometry renders in its mesh colour without indexing an absent scalar field");
        NativePanel constant=geometry;constant.style.colorLimits.reset();constant.mesh->scalars.assign(constant.mesh->points.size(),7);
        writePng({constant},folder/"constant-field.png",options);
        expect(colorCount(decode(bytes(folder/"constant-field.png")),{0,0,128})>100,"a supplied constant field retains its scalar lookup colour rather than the geometry palette");
        auto malformed=geometry;malformed.mesh->scalars={1};reject([&]{rasterRgb({malformed},options);},"a nonempty scalar array still requires one value per mesh vertex");
        malformed=geometry;malformed.mesh->scalars.assign(malformed.mesh->points.size(),1);malformed.mesh->scalars[0]=std::numeric_limits<double>::infinity();reject([&]{rasterRgb({malformed},options);},"nonfinite supplied mesh field values are rejected");
        malformed=geometry;malformed.mesh->triangles[0][0]=99;reject([&]{rasterRgb({malformed},options);},"uncoloured surfaces retain triangle index validation");
        malformed=circle;malformed.mesh->segments[0][0]=99;reject([&]{rasterRgb({malformed},options);},"uncoloured boundaries retain segment index validation");
        malformed=geometry;malformed.mesh->points.clear();reject([&]{rasterRgb({malformed},options);},"connectivity cannot silently refer to an empty geometry mesh");
        NativeFigureScene scene;runtime::FigureAction select;select.kind=runtime::FigureActionKind::Select;select.figure=2;scene.ingest(select);runtime::FigureAction plot;plot.kind=runtime::FigureActionKind::Plot;plot.dimensions=2;plot.axes={-1,-1,-1};plot.algebraId="A_gamma_v1";plot.curves=p.curves;scene.ingest(plot);
        runtime::FigureAction hold;hold.kind=runtime::FigureActionKind::ConfigurePlot;hold.plotStyle=runtime::PlotStylePatch{};hold.plotStyle->hold=true;scene.ingest(hold);scene.ingest(plot);expect(scene.panels()[0].curves.size()==2,"headless hold preserves both original curve datasets");hold.plotStyle->hold=false;scene.ingest(hold);scene.ingest(plot);expect(scene.panels()[0].curves.size()==1,"headless hold off replaces plotted datasets");
        runtime::FigureAction subplot;subplot.kind=runtime::FigureActionKind::Subplot;subplot.rows=1;subplot.columns=2;subplot.subplotIndex=2;scene.ingest(subplot);scene.ingest(plot);options.width=800;scene.exportCurrentPng(folder/"subplots.png",options);expect(decode(bytes(folder/"subplots.png")).width==800,"headless scene exports allocated subplots in their original grid");scene.exportCurrentPng(folder/"single-subplot.png",options,0,2);expect(scene.panels(2,2).size()==1,"headless caller can select one subplot without exporting the others");
        {
            PngOptions layout;
            layout.width=794;
            layout.height=482;
            layout.dpi=72;
            layout.compress=true;
            NativePanel panel;
            panel.curves.push_back({{{0,0,0},{1,1,0},{2,2,0},{3,3,0}},"Curve"});
            panel.style.contextVisible=false;
            panel.context="Original plot metadata";
            const std::vector<NativePanel> panels(4,panel);
            writePng(panels,folder/"grid-default.png",layout);
            layout.compactLayout=true;
            writePng(panels,folder/"grid-compact.png",layout);
            const auto ordinary=decode(bytes(folder/"grid-default.png"));
            const auto packed=decode(bytes(folder/"grid-compact.png"));
            expect(packed.width<ordinary.width&&packed.height<ordinary.height&&packed.density==ordinary.density,
                   "compact headless export reduces row and column gutters at the requested DPI");
            const auto ink=[](const Decoded& png) {
                std::vector<std::array<unsigned char,3>> pixels;
                for(int y=0;y<png.height;++y)for(int x=0;x<png.width;++x){
                    const auto offset=static_cast<std::size_t>(y)*(png.width*3+1)+1+static_cast<std::size_t>(x)*3;
                    const std::array color{png.pixels[offset],png.pixels[offset+1],png.pixels[offset+2]};
                    if(color[0]!=255||color[1]!=255||color[2]!=255)pixels.push_back(color);
                }
                return pixels;
            };
            expect(ink(packed)==ink(ordinary)&&packed.metadata==ordinary.metadata,
                   "compact headless export preserves rendered pixels and metadata");
            layout.compactLayout=false;
            writePng({panel},folder/"one-panel-default.png",layout);
            layout.compactLayout=true;
            writePng({panel},folder/"one-panel-compact.png",layout);
            const auto single=decode(bytes(folder/"one-panel-default.png"));
            const auto trimmed=decode(bytes(folder/"one-panel-compact.png"));
            expect(trimmed.width<single.width&&trimmed.height<single.height&&trimmed.density==single.density,
                   "compact headless export trims single 2D panel margins and preserves DPI");
            expect(ink(trimmed)==ink(single)&&trimmed.metadata==single.metadata,
                   "trimming single 2D panel margins preserves all plotted pixels and metadata");
            layout.compactLayout=false;
            scene.exportCurrentPng(folder/"selected-default.png",layout,0,2);
            layout.compactLayout=true;
            scene.exportCurrentPng(folder/"selected-compact.png",layout,0,2);
            expect(bytes(folder/"selected-default.png")==bytes(folder/"selected-compact.png"),
                   "a selected subplot keeps its original PNG dimensions and pixels");
        }
        {
            runtime::ExecutionOptions worksheet;
            worksheet.dataDirectory=folder;
            worksheet.nativeFigureExport=true;
            bool current=true;
            int approvals=0;
            worksheet.acceptWorksheetExports=[&](const language::AnalysisResult&){++approvals;return current;};
            runtime::InterpreterSession sheet;
            const std::string small="options(width_cm=12,height_cm=8,dpi=110)";
            auto setup=sheet.runCell("real a=2;figure(1);plot([0,1],[0,1]);title(\"First retained state\");hold(\"on\");",{},worksheet);
            expect(setup.ok()&&setup.worksheetFigureFrame&&approvals==0,"plot-only worksheet cell commits a live frame without an export approval");
            auto changed=sheet.runCell("exportgraphics(\"cell-before.png\","+small+");"
                "plot([0,1],[1,0]);title(\"Second retained state\");"
                "exportgraphics(\"cell-after.png\","+small+");saveplottemplate(\"cell-template.json\");",{},worksheet);
            expect(changed.ok()&&approvals==1&&std::filesystem::is_regular_file(folder/"cell-template.json"),
                "one accepted worksheet evaluation writes ordered image/template outputs");
            expect(changed.worksheetFigureFrame&&changed.worksheetFigureFrame->previous==setup.worksheetFigureFrame,
                "new worksheet plotting retains the independent earlier snapshot");
            expect(std::none_of(changed.figureActions.begin(),changed.figureActions.end(),worksheetExportAction),
                "committed file actions never reach a reusable display snapshot");
            const auto before=decode(bytes(folder/"cell-before.png"));
            const auto after=decode(bytes(folder/"cell-after.png"));
            expect(before.metadata.find("First retained state")!=std::string::npos&&
                   after.metadata.find("Second retained state")!=std::string::npos&&before.pixels!=after.pixels,
                "the two exports capture different ordered scene states around the added curve");
            expect(!sheet.runCell("saveplottemplate(\"cell-template.json\");",{},worksheet).ok(),
                "worksheet template obeys the existing overwrite policy");
            current=false;
            const auto stale=sheet.runCell("a=99;exportgraphics(\"stale-cell.png\","+small+");",{},worksheet);
            expect(stale.status==runtime::ExecutionStatus::Cancelled&&!std::filesystem::exists(folder/"stale-cell.png")&&
                   sheet.runCell("assert(a==2);",{},worksheet).ok(),
                "stale approval rejects side effects and rolls state back");
            current=true;
            const auto partial=sheet.runCell("a=9;title(\"Uncommitted figure\");"
                "exportgraphics(\"partial-cell.png\","+small+");"
                "exportgraphics(\"bad-cell.txt\","+small+");",{},worksheet);
            expect(partial.status==runtime::ExecutionStatus::RuntimeError&&
                   !partial.runtimeDiagnostics.empty()&&partial.runtimeDiagnostics.back().code=="R1020"&&
                   partial.runtimeDiagnostics.back().span.offset>30&&
                   std::filesystem::exists(folder/"partial-cell.png")&&!std::filesystem::exists(folder/"bad-cell.txt"),
                "a later failed export reports the source statement and retains earlier external effects only");
            const auto later=sheet.runCell("assert(a==2);exportgraphics(\"cell-rollback.png\","+small+");",{},worksheet);
            expect(later.ok()&&decode(bytes(folder/"cell-rollback.png")).metadata.find("Second retained state")!=std::string::npos,
                "failed exports leave the previously committed numerical and plotting state available");
            sheet.reset();
            const auto reset=sheet.runCell("exportgraphics(\"clean-run.png\","+small+");",{},worksheet);
            expect(!reset.ok()&&!std::filesystem::exists(folder/"clean-run.png"),"a clean worksheet session does not inherit old figures");
        }
    }catch(const std::exception& error){++failures;std::cerr<<"EXCEPTION: "<<error.what()<<'\n';}
    std::error_code ignored;std::filesystem::remove_all(folder,ignored);std::cout<<checks<<" native PNG checks, "<<failures<<" failures\n";return failures?1:0;
}

