#pragma once
#include "runtime/interpreter.hpp"
#include <map>
#include <stdexcept>

namespace penta::plotting {
class ExportError final:public std::runtime_error {public:using std::runtime_error::runtime_error;};
struct ParticleMarker {
    std::array<double,3> position{};
    std::array<double,3> color{};
    double radius=7; // Display pixels, independent of the coordinate scale.
};
struct NativePanel {
    int dimensions=2;
    std::array<int,3> axes{{-1,-1,-1}};
    std::vector<runtime::PlotVector> vectors;
    std::vector<runtime::PlotCurve> curves;
    std::optional<runtime::PlotMesh> mesh;
    std::optional<runtime::PlotGraph> graph;
    runtime::PlotStyle style;
    std::string title,xLabel,yLabel,zLabel,caption,context;
    double cameraAzimuth=-45,cameraElevation=35.264389682754654,cameraRoll=0,cameraZoom=1;
    std::array<double,3> cameraFocus{};
    int row=0,column=0,rowSpan=1,columnSpan=1;
    // Empty basisLabels retains the legacy five-coordinate naming convention.
    // Dynamic vectors keep all coefficients in PlotVector::allCoefficients().
    std::vector<std::string> basisLabels;
    std::string algebraId;
    double gamma=1;
    std::array<bool,5> latex{{true,true,true,true,true}};
    std::vector<double> curveWidths; // Empty uses the panel line width for all curves.
    std::vector<ParticleMarker> particleMarkers;
};
struct PngOptions {
    int width=1600,height=1000,dpi=150,rows=0,columns=0;
    std::vector<int> rowWeights,columnWeights;
    bool overwrite=false;
    std::size_t maximumPixels=16000000,maximumPoints=2000000;
    std::uint64_t maximumRasterOperations=250000000;
    std::shared_ptr<std::atomic_bool> cancellation;
    bool compress=false;
    bool mathTypography=false;
    bool movieFigureStyle=false;
    bool compactLayout=false;
};
// Deterministic native CPU projection/rasterization. No Qt/OpenGL, subprocess or
// Python. PNG metadata retains UTF-8 labels; the built-in bitmap font displays
// printable ASCII and selected Greek symbols. Bounded JSON PNG metadata keeps
// original coefficients, basis, algebra identity and chosen axes. PNGs can opt into mathematical
// typography using the optional native vector plot module.
void writeVector(const std::vector<NativePanel>&,const std::filesystem::path&,const PngOptions& options={},const std::filesystem::path& moduleDirectory={});
void writePng(const std::vector<NativePanel>& panels,const std::filesystem::path& absolutePath,
              const PngOptions& options={},const std::filesystem::path& moduleDirectory={});
// Top-down RGB24 pixels from the same native projection, for streaming video.
std::vector<unsigned char> rasterRgb(const std::vector<NativePanel>& panels,const PngOptions& options={},
                                     const std::filesystem::path& moduleDirectory={});
struct MovieTilePlacement {int row=0,column=0,rowSpan=1,columnSpan=1;};
struct MoviePanelView {
    std::optional<MovieTilePlacement> placement;
    std::optional<std::array<double,4>> angleAndZoom;
    std::array<double,3> cameraFocus{};
    std::array<std::optional<runtime::AxisLimits>,2> axisLimits;
    std::optional<std::pair<std::size_t,std::size_t>> fieldFrameAndCoefficient;
};
struct MovieFigureView {
    int rows=1,columns=1;
    std::map<int,MoviePanelView> panels;
    std::vector<int> rowWeights,columnWeights,linkedCameras;
};
struct MovieView {
    std::map<int,MovieFigureView> figures;
    int selected=0;
    bool authoritative=false;
};
class NativeFigureScene {
public:
    void ingest(const runtime::FigureAction&);
    void ingest(const std::vector<runtime::FigureAction>& actions){for(const auto& action:actions)ingest(action);}
    std::vector<NativePanel> panels(int figure=0,int subplot=0)const;
    PlotTemplate currentTemplate(int figure=0,int subplot=0)const;
    std::uint64_t generation(int figure)const;
    std::pair<int,int> layout(int figure)const;
    void projectLayout(int figure,PngOptions&)const;
    void applyMovieView(const MovieView&);
    std::vector<unsigned char> worksheetPlotPreview(std::shared_ptr<std::atomic_bool> cancellation,
        const std::function<std::vector<unsigned char>(int,int,int,const std::vector<unsigned char>&)>&,
        const std::filesystem::path& moduleDirectory={}) const;
    void exportCurrentVector(const std::filesystem::path&,PngOptions options={},int figure=0,int subplot=0,const std::filesystem::path& moduleDirectory={})const;
    void exportCurrentPng(const std::filesystem::path&,PngOptions options={},int figure=0,int subplot=0)const;
    void exportCurrentJpeg(const std::filesystem::path&,PngOptions,int figure,int subplot,
        const std::function<std::vector<unsigned char>(int,int,int,const std::vector<unsigned char>&)>&) const;
private:
    struct Figure {int rows=1,columns=1,active=1;std::uint64_t generation=0;std::vector<int> linkedCameras,rowWeights,columnWeights;std::map<int,MovieTilePlacement> placements;std::map<int,NativePanel> panels;std::map<int,std::shared_ptr<const FieldAnimationData>> animations;std::map<int,std::size_t> animationFrames;};
    std::map<int,Figure> figures_;int selected_=0;std::uint64_t generation_=0;
};
bool worksheetExportAction(const runtime::FigureAction&) noexcept;
void applyWorksheetFigureAction(NativeFigureScene&,const runtime::FigureAction&,const runtime::ExecutionOptions&);
std::size_t worksheetFigurePayload(const runtime::FigureAction&) noexcept;
}
