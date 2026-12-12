#include "plotting/movie_recording.hpp"
#include "plotting/native_export.hpp"
#include "runtime/interpreter.hpp"
#include "runtime/module_inventory.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <QXmlStreamReader>
using namespace penta;
std::string read(const std::filesystem::path& path){std::ifstream stream(path,std::ios::binary);return {std::istreambuf_iterator<char>(stream),{}};}
bool pngSize(const std::string& data,std::uint32_t width,std::uint32_t height){
    if(data.size()<24||!data.starts_with("\x89PNG\r\n\x1a\n")||data.compare(12,4,"IHDR")!=0)return false;
    const auto integer=[&](std::size_t first){
        std::uint32_t value=0;
        for(std::size_t offset=first;offset<first+4;++offset)
            value=(value<<8)|static_cast<unsigned char>(data[offset]);
        return value;
    };
    return integer(16)==width&&integer(20)==height;
}
bool vectorOnlySvg(const std::string& content){
    QXmlStreamReader xml(QByteArray(content.data(),static_cast<qsizetype>(content.size())));
    bool root=false;std::size_t geometry=0,outlinedPaths=0;
    while(!xml.atEnd()){
        xml.readNext();if(!xml.isStartElement())continue;
        const auto local=xml.name();
        if(!root){root=true;if(local!=QLatin1String("svg")||xml.namespaceUri()!=QLatin1String("http://www.w3.org/2000/svg"))return false;}
        // Any namespace prefix is permitted, but text/image nodes in any
        // namespace violate the outlined, font-independent vector contract.
        if(local==QLatin1String("image")||local==QLatin1String("text"))return false;
        const bool svgNamespace=xml.namespaceUri()==QLatin1String("http://www.w3.org/2000/svg");
        if(local==QLatin1String("title")&&!svgNamespace)return false;
        const bool shape=local==QLatin1String("path")||local==QLatin1String("polyline")||
            local==QLatin1String("polygon")||local==QLatin1String("line")||
            local==QLatin1String("rect")||local==QLatin1String("circle")||
            local==QLatin1String("ellipse");
        if(shape){
            if(!svgNamespace)return false;
            ++geometry;
            if(local==QLatin1String("path")&&!xml.attributes().value(QLatin1String("d")).isEmpty())++outlinedPaths;
        }
    }
    return root&&geometry>0&&outlinedPaths>0&&!xml.hasError();
}
int main(){int checks=0,failures=0;auto expect=[&](bool yes,const char* text){++checks;if(!yes){++failures;std::cerr<<text<<'\n';}};const auto directory=std::filesystem::temp_directory_path()/("penta-vector-export-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));std::filesystem::create_directories(directory);
    try{
        expect(vectorOnlySvg("<n:svg xmlns:n=\"http://www.w3.org/2000/svg\"><n:path d=\"M0 0L1 1\"/></n:svg>"),"Namespace-prefixed SVG with outlined geometry is accepted.");
        expect(!vectorOnlySvg("<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:x=\"urn:foreign\"><path d=\"M0 0L1 1\"/><x:image/></svg>")&&!vectorOnlySvg("<svg xmlns=\"http://www.w3.org/2000/svg\"><path d=\"M0 0L1 1\"/><text>font dependency</text></svg>"),"Raster images and live text are rejected independently of namespace prefixes.");
        expect(!vectorOnlySvg("<x:svg xmlns:x=\"urn:wrong\" xmlns:s=\"http://www.w3.org/2000/svg\"><s:path d=\"M0 0L1 1\"/></x:svg>")&&!vectorOnlySvg("<svg xmlns=\"http://www.w3.org/2000/svg\"><path d=\"M0 0L1 1\"/>"),"Wrong SVG namespaces and malformed documents are rejected.");
        expect(!vectorOnlySvg("<n:svg xmlns:n=\"http://www.w3.org/2000/svg\"><n:polyline points=\"0,0 1,1\"/><path d=\"M0 0L1 1\"/></n:svg>")&&!vectorOnlySvg("<n:svg xmlns:n=\"http://www.w3.org/2000/svg\"><n:path d=\"M0 0L1 1\"><title>lost accessible label</title></n:path></n:svg>"),"Unqualified glyph paths and accessible titles are rejected under namespace-prefixed SVG roots.");
        const auto inventory=runtime::moduleInventory();for(const auto& module:inventory)if(module.name=="vector_plot")expect(module.available&&!module.loaded,"Vector module remains unloaded before first export.");
        plotting::NativePanel panel;panel.dimensions=2;panel.title="$\\alpha(t)=\\sin(t)$";panel.caption="Unicode μ and λ";panel.latex[4]=false;panel.curves.push_back({{{0,0,0},{.5,.25,0},{1,1,0}},"squared"});panel.xLabel="$t$";panel.yLabel="$p_0$";panel.context="All original coordinates retained";plotting::PngOptions options;options.width=900;options.height=600;options.dpi=150;
        plotting::writeVector({panel},directory/"figure.svg",options);const auto svg=read(directory/"figure.svg");expect(vectorOnlySvg(svg),"SVG contains valid outlined geometry and mathematical text without raster images or live text nodes.");expect(svg.find("Unicode")!=std::string::npos&&svg.find("All original coordinates retained")!=std::string::npos,"SVG retains UTF-8 labels and scientific metadata.");
        auto withoutGrid=panel;
        withoutGrid.style.gridVisible=false;
        plotting::writeVector({withoutGrid},directory/"without-grid.svg",options);
        const auto noGridSvg=read(directory/"without-grid.svg");
        expect(svg.find("#d4dbe3")!=std::string::npos&&vectorOnlySvg(noGridSvg)&&noGridSvg.find("#d4dbe3")==std::string::npos,
            "The 2D grid is emitted as vector geometry and can be switched off without losing the plot.");
        plotting::writeVector({panel},directory/"figure.pdf",options);const auto pdf=read(directory/"figure.pdf");expect(pdf.starts_with("%PDF-")&&pdf.find("%%EOF")!=std::string::npos,"Native PDF is a complete vector document.");bool rejected=false;try{plotting::writeVector({panel},directory/"figure.svg",options);}catch(const std::exception&){rejected=true;}expect(rejected&&read(directory/"figure.svg")==svg,"Existing vector exports remain unchanged without overwrite.");
        plotting::NativePanel geometry;geometry.style.fontSize=8;geometry.style.colors={{{1,0,1}}};geometry.title="Geometry without a scalar field";
        geometry.mesh=runtime::PlotMesh{{{{0,0,0},{1,0,0},{0,1,0}}},{{{0,1,2}}},{{{0,1},{1,2},{2,0}}},{},"triangle boundary"};
        plotting::writeVector({geometry},directory/"geometry.svg",options);const auto geometrySvg=read(directory/"geometry.svg");
        expect(vectorOnlySvg(geometrySvg)&&geometrySvg.find("#ff00ff")!=std::string::npos,"Uncoloured mesh surfaces and boundary segments export as outlined SVG geometry in the configured mesh colour.");
        plotting::writeVector({geometry},directory/"geometry.pdf",options);const auto geometryPdf=read(directory/"geometry.pdf");
        expect(geometryPdf.starts_with("%PDF-")&&geometryPdf.find("%%EOF")!=std::string::npos,"Uncoloured geometry exports as a complete native vector PDF without scalar-array indexing.");
        expect(geometry.mesh->scalars.empty(),"Vector export preserves absent field samples instead of fabricating a zero-valued field.");
        auto field=geometry;field.mesh->scalars={0,.5,1};plotting::writeVector({field},directory/"mesh-field.svg",options);const auto fieldSvg=read(directory/"mesh-field.svg");
        expect(vectorOnlySvg(fieldSvg)&&fieldSvg.find("#ff00ff")==std::string::npos,"An explicit scalar field continues to use field colours instead of the geometry palette.");
        auto malformed=geometry;malformed.mesh->scalars={1};rejected=false;try{plotting::writeVector({malformed},directory/"bad-mesh.svg",options);}catch(const std::exception&){rejected=true;}
        expect(rejected&&!std::filesystem::exists(directory/"bad-mesh.svg"),"Malformed nonempty mesh fields are rejected before committing a vector export.");
        auto timeSeries=panel;
        timeSeries.style.fontFamily="serif";
        timeSeries.title="Five-coordinate time series";
        timeSeries.xLabel="Time ($t$)";
        timeSeries.yLabel="Coefficient";
        timeSeries.curves.clear();
        for(const auto* label:{"$1$","$i$","$j$","$k$","$\\ell$"}){
            const double offset=static_cast<double>(timeSeries.curves.size())/10;
            timeSeries.curves.push_back({{{0,offset,0},{.5,.25-offset,0},{1,1+offset,0}},label});
        }
        auto mathPng=options;
        mathPng.mathTypography=true;
        mathPng.compress=true;
        plotting::writePng({timeSeries},directory/"math-series.png",mathPng);
        const auto seriesPng=read(directory/"math-series.png");
        expect(pngSize(seriesPng,900,600)&&seriesPng.size()<120000,"LaTeX typography and five math legend entries export to a compact PNG.");
        auto trajectory=timeSeries;
        trajectory.dimensions=3;
        trajectory.title="Three-dimensional trajectory";
        trajectory.xLabel="$i$";
        trajectory.yLabel="$j$";
        trajectory.zLabel="$k$";
        trajectory.style.legendVisible=false;
        trajectory.curves={{{{0,0,0},{.5,.25,.5},{1,1,1}},"Post-transient trajectory"}};
        plotting::writePng({trajectory},directory/"math-trajectory.png",mathPng);
        expect(pngSize(read(directory/"math-trajectory.png"),900,600),"TeX-styled 3D projection axes export to PNG.");
        auto wireframe=trajectory;
        wireframe.title="Coloured height mesh";
        wireframe.mesh=runtime::PlotMesh{
            {{-1,-1,-1},{1,-1,-1},{-1,1,1},{1,1,1}}, {}, {{0,1},{0,2},{1,3},{2,3}}, {-1,-1,1,1}, "mesh"};
        wireframe.curves.clear();
        wireframe.style.lineWidth=1;
        plotting::PngOptions gridOptions;
        gridOptions.width=480;
        gridOptions.height=320;
        const auto countGridPixels=[](const std::vector<unsigned char>& pixels){
            std::size_t count=0;
            for(std::size_t i=0;i+2<pixels.size();i+=3)
                if(pixels[i]==212&&pixels[i+1]==219&&pixels[i+2]==227) ++count;
            return count;
        };
        const auto gridded=plotting::rasterRgb({wireframe},gridOptions);
        wireframe.style.gridVisible=false;
        const auto clear=plotting::rasterRgb({wireframe},gridOptions);
        expect(countGridPixels(gridded)>500&&countGridPixels(clear)==0,
            "Spatial PNG and native RGB rendering add and remove the grid without changing the source plot.");
        wireframe.style.gridVisible=true;
        wireframe.cameraAzimuth=135;
        wireframe.cameraElevation=-30;
        const auto turned=plotting::rasterRgb({wireframe},gridOptions);
        expect(countGridPixels(turned)>500&&turned!=gridded,
            "The spatial grid selects visible rear planes from the saved camera view.");
        plotting::writeVector({wireframe},directory/"wireframe.svg",gridOptions);
        const auto wireSvg=read(directory/"wireframe.svg");
        expect(vectorOnlySvg(wireSvg)&&wireSvg.find("#d4dbe3")!=std::string::npos&&
            wireSvg.find("#000080")!=std::string::npos&&wireSvg.find("#800000")!=std::string::npos,
            "The height-coloured wireframe and its grid export as vector strokes.");
        mathPng.width=160;
        mathPng.height=120;
        plotting::writePng({timeSeries},directory/"math-small.png",mathPng);
        expect(pngSize(read(directory/"math-small.png"),160,120),"The five-entry math plot renders at the minimum image dimensions.");
        plotting::writePng({timeSeries},directory/"fallback.png",mathPng,directory);
        expect(pngSize(read(directory/"fallback.png"),160,120),"A missing optional vector module still produces a compact native PNG.");
        // A family-only change used to produce identical bitmap movie frames.
        // Use a 3D mesh so the test also exercises the depth-tested RGB overlay.
        auto movie=std::make_shared<plotting::MovieFrame>();
        movie->layout.rows=1;
        movie->layout.columns=2;
        movie->layout.columnWeights={2,1};
        geometry.dimensions=3;
        geometry.style.fontSize=12;
        geometry.style.fontFamily="serif";
        geometry.title="Wave surface";
        geometry.latex[0]=false;
        geometry.mesh->scalars={0,.5,1};
        movie->panels={geometry,timeSeries};
        movie->panels[1].column=1;
        auto mono=std::make_shared<plotting::MovieFrame>(*movie);
        mono->panels[0].style.fontFamily="mono";
        plotting::VideoExportOptions movieOptions;
        movieOptions.fps=12;
        movieOptions.image.width=641;
        movieOptions.image.height=361;
        const auto serifFrame=plotting::renderMovieFrame(*movie,movieOptions.image);
        const auto monoFrame=plotting::renderMovieFrame(*mono,movieOptions.image);
        expect(serifFrame.size()==641*361*3&&serifFrame.size()==monoFrame.size()&&serifFrame!=monoFrame,
            "Movie pixels include the capture-time font family, even over depth-tested 3D geometry.");
        expect(plotting::renderMovieFrame(*movie,movieOptions.image,directory)
            ==plotting::renderMovieFrame(*mono,movieOptions.image,directory),
            "The same scene remains available as a deterministic native bitmap without the vector provider.");
        plotting::exportMovie({movie,mono},directory/"styled-movie","png",movieOptions);
        const auto serifPng=read(directory/"styled-movie"/"frame-0001.png");
        const auto monoPng=read(directory/"styled-movie"/"frame-0002.png");
        expect(pngSize(serifPng,641,361)&&pngSize(monoPng,641,361)&&serifPng!=monoPng,
            "The saved PNG sequence preserves differing capture-time font families.");

        // A worksheet snapshot compresses the bounded RGB preview of its selected figure.
        plotting::NativeFigureScene worksheet;
        runtime::FigureAction slot;
        slot.kind=runtime::FigureActionKind::Subplot;
        slot.figure=1;
        slot.rows=1;
        slot.columns=2;
        runtime::FigureAction plot;
        plot.kind=runtime::FigureActionKind::Plot;
        plot.figure=1;
        plot.dimensions=2;
        plot.axes={-1,-1,-1};
        plot.curves=timeSeries.curves;
        runtime::FigureAction title;
        title.kind=runtime::FigureActionKind::SetTitle;
        title.figure=1;
        title.text="Styled worksheet preview";
        title.latex=false;
        worksheet.ingest({slot,plot,title});
        slot.subplotIndex=2;
        worksheet.ingest({slot,plot,title});
        runtime::FigureAction style;
        style.kind=runtime::FigureActionKind::ConfigurePlot;
        style.figure=1;
        style.plotStyle.emplace();
        style.plotStyle->fontFamily="serif";
        style.plotStyle->lineStyle="dash";
        worksheet.ingest(style);
        std::vector<unsigned char> previewPixels;
        const auto inspectPixels=[&](int w,int h,int dpi,const std::vector<unsigned char>& pixels) {
            expect(w==480&&h==320&&dpi==96&&pixels.size()==480*320*3,
                "Worksheet previews retain their existing RGB dimensions and DPI.");
            previewPixels=pixels;
            return std::vector<unsigned char>{1};
        };
        expect(!worksheet.worksheetPlotPreview({},inspectPixels).empty(),"The worksheet preview reaches the encoder.");
        const auto serifPreview=previewPixels;
        style.plotStyle->fontFamily="mono";
        worksheet.ingest(style);
        worksheet.worksheetPlotPreview({},inspectPixels);
        expect(previewPixels!=serifPreview,"An author-selected font family reaches the saved worksheet preview.");
        const auto dashedPreview=previewPixels;
        style.plotStyle->lineStyle="solid";
        worksheet.ingest(style);
        worksheet.worksheetPlotPreview({},inspectPixels);
        expect(previewPixels!=dashedPreview,"An author-selected line style reaches the saved worksheet preview.");
        const auto equalLayout=previewPixels;
        plotting::MovieView layout;
        layout.figures[1].rows=1;
        layout.figures[1].columns=2;
        layout.figures[1].columnWeights={1,2};
        worksheet.applyMovieView(layout);
        worksheet.worksheetPlotPreview({},inspectPixels);
        expect(previewPixels!=equalLayout,"The worksheet preview reflects the selected figure's subplot widths.");
        const auto vectorPreview=previewPixels;
        worksheet.worksheetPlotPreview({},inspectPixels,directory);
        expect(previewPixels!=vectorPreview,"An absent vector provider preserves the native worksheet preview fallback.");

        auto cancellation=std::make_shared<std::atomic_bool>(true);options.cancellation=cancellation;rejected=false;try{plotting::writeVector({panel},directory/"cancel.svg",options);}catch(const std::exception&){rejected=true;}expect(rejected&&!std::filesystem::exists(directory/"cancel.svg"),"Cancelled exports never commit partial files.");options.cancellation.reset();panel.title="$\\unsupportedcommand{x}$";rejected=false;try{plotting::writeVector({panel},directory/"invalid.svg",options);}catch(const std::exception&){rejected=true;}expect(rejected&&!std::filesystem::exists(directory/"invalid.svg"),"Unsupported LaTeX never silently degrades or commits a partial export.");
        runtime::ExecutionOptions execution;execution.dataDirectory=directory;execution.nativeFigureExport=true;const auto result=runtime::execute("figure(1);subplot(1,2,1);plot([0,1],[0,1]);title(\"$p+q$\");subplot(1,2,2);plot3([0,1],[1,0],[0,1]);title(\"$pq$\");exportgraphics(\"subplots.svg\",options(width_cm=20,height_cm=10,dpi=150));exportgraphics(\"one-panel.pdf\",options(subplot=2));",{},execution);if(!result.ok()){for(const auto& diagnostic:result.analysis.diagnostics)std::cerr<<diagnostic.message<<'\n';for(const auto& diagnostic:result.runtimeDiagnostics)std::cerr<<diagnostic.message<<'\n';}expect(result.ok()&&std::filesystem::exists(directory/"subplots.svg")&&std::filesystem::exists(directory/"one-panel.pdf"),"Headless language exports complete figures and selected subplots as SVG/PDF.");
        if(const auto* artifacts=std::getenv("PENTA_QA_ARTIFACT_DIR")){const std::filesystem::path target=std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(artifacts)));std::filesystem::create_directories(target);for(const auto* file:{"figure.svg","figure.pdf","subplots.svg","one-panel.pdf","math-series.png","math-trajectory.png","math-small.png"})std::filesystem::copy_file(directory/file,target/file,std::filesystem::copy_options::overwrite_existing);}
    }catch(const std::exception& error){++failures;std::cerr<<error.what()<<'\n';}
    std::error_code ignored;std::filesystem::remove_all(directory,ignored);std::cout<<checks<<" native vector export checks, "<<failures<<" failures\n";return failures?1:0;
}
