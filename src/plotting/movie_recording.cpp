#include "movie_recording.hpp"
#include "mp4_video.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>

namespace penta::plotting {
namespace {

std::size_t retainedBytes(const MovieFrame& frame) {
    std::size_t bytes=sizeof(MovieFrame)+frame.panels.capacity()*sizeof(NativePanel);
    bytes+=(frame.layout.rowWeights.capacity()+frame.layout.columnWeights.capacity())*sizeof(int);
    for(const auto& panel:frame.panels) {
        bytes+=panel.particleMarkers.capacity()*sizeof(ParticleMarker)
              +panel.curveWidths.capacity()*sizeof(double)
              +panel.style.colors.capacity()*sizeof(std::array<double,3>);
        for(const auto& label:panel.style.legendLabels)bytes+=sizeof(std::string)+label.capacity();
        for(const auto* text:{&panel.title,&panel.xLabel,&panel.yLabel,&panel.zLabel,&panel.caption,&panel.context,&panel.algebraId})
            bytes+=text->capacity();
        for(const auto& label:panel.basisLabels)bytes+=sizeof(std::string)+label.capacity();
        for(const auto& curve:panel.curves)bytes+=sizeof(curve)+curve.points.capacity()*sizeof(curve.points[0])+curve.label.capacity();
        for(const auto& vector:panel.vectors)bytes+=sizeof(vector)+vector.originalCoefficients.capacity()*sizeof(double)+vector.label.capacity();
        if(panel.mesh) {
            const auto& mesh=*panel.mesh;
            bytes+=mesh.points.capacity()*sizeof(mesh.points[0])+mesh.triangles.capacity()*sizeof(mesh.triangles[0])
                +mesh.segments.capacity()*sizeof(mesh.segments[0])+mesh.scalars.capacity()*sizeof(double)+mesh.label.capacity();
        }
        if(panel.graph) {
            // Graphs carry several bounded arrays of labels, timing and positions.
            // Charge conservatively with the public graph-payload measure.
            runtime::FigureAction action;
            action.graph=panel.graph;
            bytes+=worksheetFigurePayload(action)*sizeof(double);
        }
    }
    return bytes;
}

PngOptions frameOptions(const PngOptions& common,const MovieFrame& frame) {
    auto options=common;
    options.rows=frame.layout.rows; options.columns=frame.layout.columns;
    options.rowWeights=frame.layout.rowWeights;options.columnWeights=frame.layout.columnWeights;
    options.movieFigureStyle=true;
    return options;
}

void validateExport(const MovieFrameSource& frames,const VideoExportOptions& options) {
    const auto w=options.image.width,h=options.image.height;
    if(frames.size()==0)throw ExportError("Capture at least one frame before exporting a movie.");
    const auto frameLimit=frames.generated() ? maximumStreamedMovieFrames : 240;
    if(frames.size()>options.maximumFrames||options.maximumFrames>frameLimit
        ||!std::isfinite(options.fps)||options.fps<1||options.fps>60
        ||!std::isfinite(options.maximumSeconds)||options.maximumSeconds<=0||options.maximumSeconds>3600
        ||options.maximumBytes<1024||options.maximumBytes>=1024ull*1024*1024
        ||w<160||h<120||w>16000||h>16000
        ||static_cast<std::size_t>(w)*h>options.image.maximumPixels)
        throw ExportError("Movie export FPS, frame count, dimensions or budget is outside the supported range.");
}

std::string pngName(std::size_t index) {
    std::ostringstream name;
    name<<"frame-"<<std::setw(4)<<std::setfill('0')<<(index+1)<<".png";
    return name.str();
}

// Only a directory bearing our manifest and the exact numbered frame names may
// be replaced. A caller's arbitrary directory or extra files remain untouched.
void verifyExistingSequence(const std::filesystem::path& path) {
    if(std::filesystem::symlink_status(path).type()!=std::filesystem::file_type::directory)
        throw ExportError("PNG movie export expects an owned sequence directory.");
    std::size_t frameCount=0;
    for(const auto& entry:std::filesystem::directory_iterator(path)){
        if(entry.symlink_status().type()!=std::filesystem::file_type::regular)
            throw ExportError("PNG sequence contains unrelated or linked entries.");
        if(entry.path().filename()!="manifest.csv"&&++frameCount>maximumStreamedMovieFrames)
            throw ExportError("PNG sequence exceeds the supported frame count.");
    }
    if(frameCount==0)throw ExportError("PNG sequence has an unexpected frame count.");
    const auto manifestPath=path/"manifest.csv";
    if(!std::filesystem::is_regular_file(manifestPath)||std::filesystem::file_size(manifestPath)>256*frameCount+1024)
        throw ExportError("PNG sequence manifest is missing or exceeds its size bound.");
    std::ifstream manifest(manifestPath,std::ios::binary);
    std::string line;
    if(!std::getline(manifest,line)||line!="Pentarnion Studio movie PNG sequence v1"
        ||!std::getline(manifest,line)||line!="index,display_time,filename,width,height,fps,status")
        throw ExportError("The destination is not a completed Studio movie sequence.");
    for(std::size_t index=0;index<frameCount;++index) {
        const auto file=pngName(index);
        if(!std::filesystem::is_regular_file(path/file)||!std::getline(manifest,line)
            ||line.find(","+file+",")==std::string::npos||!line.ends_with(",complete"))
            throw ExportError("PNG sequence contains missing, partial or unrelated files.");
    }
    if(std::getline(manifest,line))throw ExportError("PNG sequence manifest does not match its files.");
}

class SequenceStage {
public:
    explicit SequenceStage(const std::filesystem::path& path):path_(path) {
        static std::atomic_uint64_t serial{0};
        stage_=path;
        stage_+=std::filesystem::path(".penta-sequence-"+std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count())+"-"+std::to_string(serial++));
        if(!std::filesystem::create_directory(stage_))throw ExportError("Cannot reserve temporary PNG sequence.");
    }
    ~SequenceStage() {
        std::error_code ignored;
        if(!committed_)std::filesystem::remove_all(stage_,ignored);
    }
    const std::filesystem::path& directory()const noexcept{return stage_;}
    void publish(bool overwrite) {
        if(std::filesystem::exists(std::filesystem::symlink_status(path_))) {
            if(!overwrite)throw ExportError("PNG movie destination exists; set overwrite=true explicitly.");
            verifyExistingSequence(path_);
            auto old=stage_;
            old+=std::filesystem::path(".previous");
            std::filesystem::rename(path_,old);
            try{std::filesystem::rename(stage_,path_);}
            catch(...) {
                std::error_code error;
                std::filesystem::rename(old,path_,error);
                if(error)throw ExportError("Cannot restore the prior PNG sequence; it is retained at "+old.string());
                throw;
            }
            committed_=true;
            std::error_code ignored;
            std::filesystem::remove_all(old,ignored);
        } else {
            std::filesystem::rename(stage_,path_);
            committed_=true;
        }
    }
private:
    const std::filesystem::path path_;
    std::filesystem::path stage_;
    bool committed_=false;
};
}

MovieFrameSource::MovieFrameSource(std::size_t count,Provider provider,bool generated)
    :count_(count),provider_(std::move(provider)),generated_(generated) {
    const auto limit=generated ? maximumStreamedMovieFrames : 240;
    if(count>limit||!provider_)throw ExportError("Invalid movie frame source.");
}
MovieFrameSource::Frame MovieFrameSource::at(std::size_t index) const {
    if(index>=count_)throw ExportError("Movie frame index is outside the export range.");
    auto result=provider_(index+1);
    if(!result)throw ExportError("Movie source did not return its requested frame.");
    return result;
}

MovieClip::MovieClip(int source,std::uint64_t identity,std::weak_ptr<const void> owner,double fps,
                     std::size_t maxFrames,std::size_t maxBytes)
    :figure(source),generation(identity),owner_(std::move(owner)),maxFrames_(maxFrames),maxBytes_(maxBytes) {
    if(!std::isfinite(fps)||fps<1||fps>60||maxFrames<1||maxFrames>240||maxBytes<1024)
        throw ExportError("A recording needs 1..60 FPS and a positive frame and byte allowance.");
    status_.fps=fps;
}
MovieClip::MovieClip(int source,std::uint64_t identity,std::weak_ptr<const void> owner,double fps,
                     std::size_t count,std::size_t sourceBytes,std::size_t maxBytes,FrameProvider provider,double durationSeconds)
    :figure(source),generation(identity),owner_(std::move(owner)),maxFrames_(count),maxBytes_(maxBytes) {
    if(!std::isfinite(fps)||fps<1||fps>60||count<2||count>maximumStreamedMovieFrames||
       !std::isfinite(durationSeconds)||durationSeconds<=0||
       maxBytes<1024||sourceBytes>=maxBytes||!provider)
        throw ExportError("Invalid generated movie duration, frame count, frame rate or memory allowance.");
    const auto frameBudget=maxBytes-sourceBytes;
    provider_=[makeFrame=std::move(provider),frameBudget](std::size_t index) {
        auto frame=makeFrame(index);
        if(!frame)throw ExportError("The movie provider returned no frame.");
        if(retainedBytes(*frame)>frameBudget)throw ExportError("Generated movie frame exceeds its byte allowance.");
        return frame;
    };
    status_.generated=true;
    status_.durationSeconds=durationSeconds;
    status_.frames=count;
    status_.position=1;
    status_.retainedBytes=sourceBytes;
    status_.fps=fps;
}
bool MovieClip::ownedBy(const std::shared_ptr<const void>& owner) const noexcept {
    return owner&&owner_.lock()==owner;
}
bool MovieClip::sameSource(const MovieClip& other) const noexcept {
    return figure==other.figure && generation==other.generation && !owner_.expired() &&
        !owner_.owner_before(other.owner_) && !other.owner_.owner_before(owner_);
}
MovieClip::Status MovieClip::status() const {
    const std::lock_guard lock(mutex_);
    auto status=status_;
    status.retainedBytes+=cachedBytes_;
    if(owner_.expired()){status.playing=false;status.closed=true;}
    return status;
}
std::size_t MovieClip::capture(const NativeFigureScene& scene) {
    const std::lock_guard lock(mutex_);
    if(status_.closed||owner_.expired())throw ExportError("The recording has closed.");
    if(provider_)throw ExportError("This trajectory movie gets its frames from the saved solution.");
    if(status_.frames>=maxFrames_)throw ExportError("Movie frame budget reached. Previously captured frames are retained.");
    if(scene.generation(figure)!=generation)throw ExportError("The source figure closed and its number was reused.");
    MovieFrame frame;
    frame.panels=scene.panels(figure);
    scene.projectLayout(figure,frame.layout);
    const auto bytes=retainedBytes(frame);
    if(bytes>maxBytes_-status_.retainedBytes)throw ExportError("Movie retention byte budget reached. Previously captured frames are retained.");
    frames_.push_back(std::make_shared<MovieFrame>(std::move(frame)));
    status_.retainedBytes+=bytes;
    status_.frames=frames_.size();
    status_.durationSeconds=static_cast<double>(status_.frames)/status_.fps;
    if(!status_.position)status_.position=1;
    return status_.frames;
}
std::vector<MovieClip::Frame> MovieClip::frames() const {
    const std::lock_guard lock(mutex_);
    if(status_.closed||owner_.expired())throw ExportError("The recording has closed.");
    if(provider_)throw ExportError("Use frameSource() to stream a generated movie.");
    return frames_;
}
MovieFrameSource MovieClip::frameSource() const {
    const std::lock_guard lock(mutex_);
    if(status_.closed||owner_.expired())throw ExportError("The recording has closed.");
    if(provider_)return MovieFrameSource(status_.frames,provider_,true);
    return MovieFrameSource(frames_.size(),[frames=frames_](std::size_t index){return frames.at(index-1);});
}
MovieClip::Frame MovieClip::frame(std::size_t index) const {
    FrameProvider provider;
    {
        const std::lock_guard lock(mutex_);
        if(status_.closed||owner_.expired()||index<1||index>status_.frames)return {};
        if(!provider_)return frames_[index-1];
        if(cachedIndex_==index)return cachedFrame_;
        provider=provider_;
    }
    // Build outside the lock so the UI can seek, pause or close during generation.
    auto frame=provider(index);
    const auto bytes=retainedBytes(*frame);
    const std::lock_guard lock(mutex_);
    if(status_.closed||owner_.expired())return {};
    cachedFrame_=frame;
    cachedIndex_=index;
    cachedBytes_=bytes;
    return frame;
}
void MovieClip::play(){
    const std::lock_guard lock(mutex_);
    if(status_.closed||owner_.expired()||!status_.frames)throw ExportError("Capture a frame in an open recording before playing it.");
    if(finished_)status_.position=1;
    finished_=false;
    status_.playing=true;
}
void MovieClip::pause(){
    const std::lock_guard lock(mutex_);
    if(status_.closed||owner_.expired())throw ExportError("The recording has closed.");
    status_.playing=false;
}
void MovieClip::seek(std::size_t index){
    const std::lock_guard lock(mutex_);
    if(status_.closed||owner_.expired()||index<1||index>status_.frames)
        throw ExportError("Movie seek is outside the captured one-based frame range.");
    status_.position=index;
    status_.playing=false;
    finished_=false;
}
void MovieClip::advance(){
    const std::lock_guard lock(mutex_);
    if(!status_.playing||status_.closed||owner_.expired())return;
    if(status_.position<status_.frames)++status_.position;
    else {status_.playing=false;finished_=true;}
}
void MovieClip::advanceTo(std::size_t target) {
    const std::lock_guard lock(mutex_);
    if(!status_.playing||status_.closed||owner_.expired()||target<=status_.position)return;
    if(target<=status_.frames){status_.position=target;return;}
    status_.position=status_.frames;
    status_.playing=false;
    finished_=true;
}
void MovieClip::close(){
    const std::lock_guard lock(mutex_);
    status_.closed=true;
    status_.playing=false;
    status_.frames=status_.position=status_.retainedBytes=0;
    status_.durationSeconds=0;
    frames_.clear();
    provider_={};
    cachedFrame_.reset();
    cachedIndex_=cachedBytes_=0;
}

std::vector<unsigned char> renderMovieFrame(const MovieFrame& frame,const PngOptions& options,
                                            const std::filesystem::path& moduleDirectory){
    return rasterRgb(frame.panels,frameOptions(options,frame),moduleDirectory);
}

bool movieMp4Available() noexcept { return mp4VideoAvailable(); }

MovieExportReport exportMovie(const std::vector<MovieClip::Frame>& frames,
                             const std::filesystem::path& path,const std::string& format,
                             const VideoExportOptions& options,const std::filesystem::path& moduleDirectory) {
    MovieFrameSource source(frames.size(),[&frames](std::size_t index){return frames.at(index-1);});
    return exportMovie(source,path,format,options,moduleDirectory);
}

MovieExportReport exportMovie(const MovieFrameSource& frames,
                             const std::filesystem::path& path,const std::string& format,
                             const VideoExportOptions& options,const std::filesystem::path& moduleDirectory) {
    if(format!="avi"&&format!="png"&&format!="mp4")throw ExportError("Movie format must be avi, png or mp4.");
    validateExport(frames,options);
    const double fps=options.fps;
    if(format=="mp4"){
        const auto report=exportMp4Video(frames.size(),fps,path,options,[&](std::size_t index){
            return renderMovieFrame(*frames.at(index),options.image,moduleDirectory);
        });
        return {report.frames,report.bytes,report.fps,report.path,{},"H.264"};
    }
    if(format=="avi"){
        const auto report=exportFrameVideo(frames.size(),fps,0,path,options,
            frames.generated() ? "Generated trajectory frames; uniformly spaced display times." :
                "Captured figure frames; uniformly spaced display times.",
            [&](std::size_t index){
                const auto frame=frames.at(index);
                return renderMovieFrame(*frame,options.image,moduleDirectory);
            });
        return {report.frames,report.bytes,report.fps,report.path,{},"BI_RGB24"};
    }
    if(!path.is_absolute()||path.filename().empty()||!std::filesystem::is_directory(path.parent_path()))
        throw ExportError("The PNG sequence needs a named subdirectory in an existing parent directory.");
    if(std::filesystem::exists(std::filesystem::symlink_status(path))){
        if(!options.image.overwrite)throw ExportError("PNG movie destination exists; set overwrite=true explicitly.");
        verifyExistingSequence(path);
    }
    if(!frames.generated()) {
        const auto framePixels=static_cast<std::uint64_t>(options.image.width)*options.image.height;
        const auto imageAllowance=framePixels*4+2*1024*1024;
        if(frames.size()*imageAllowance+65536>options.maximumBytes)
            throw ExportError("PNG sequence exceeds the conservative max_bytes estimate.");
    }
    const auto started=std::chrono::steady_clock::now();
    const auto check=[&] {
        if(options.image.cancellation&&options.image.cancellation->load())throw ExportError("PNG movie export cancelled.");
        if(std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count()>options.maximumSeconds)
            throw ExportError("PNG movie wall-time budget reached.");
    };
    check();
    SequenceStage staged(path);
    const auto manifestName=staged.directory()/"manifest.csv";
    std::ofstream manifest(manifestName,std::ios::binary|std::ios::trunc);
    manifest.imbue(std::locale::classic());
    manifest<<"Pentarnion Studio movie PNG sequence v1\nindex,display_time,filename,width,height,fps,status\n";
    manifest<<std::setprecision(17);
    std::uint64_t bytes=0;
    for(std::size_t index=0;index<frames.size();++index){
        check();
        const auto name=pngName(index);
        const auto pngPath=staged.directory()/name;
        const auto frame=frames.at(index);
        auto settings=frameOptions(options.image,*frame);
        settings.overwrite=false;
        if(frames.generated())settings.compress=true;
        writePng(frame->panels,pngPath,settings,moduleDirectory);
        bytes+=std::filesystem::file_size(pngPath);
        if(bytes>options.maximumBytes)throw ExportError("PNG sequence exceeded its disk allowance.");
        manifest<<index+1<<','<<static_cast<double>(index)/fps<<','<<name<<','
            <<options.image.width<<','<<options.image.height<<','<<fps<<",complete\n";
        if(options.progress)options.progress(index+1,frames.size());
    }
    manifest.close();
    if(!manifest)throw ExportError("Cannot write the PNG sequence manifest.");
    bytes+=std::filesystem::file_size(manifestName);
    if(bytes>options.maximumBytes)throw ExportError("PNG sequence and manifest exceeded their disk allowance.");
    check();
    staged.publish(options.image.overwrite);
    return {frames.size(),bytes,fps,path,path/"manifest.csv","PNG"};
}
}
