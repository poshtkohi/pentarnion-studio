#pragma once
#include "field_animation.hpp"

namespace penta::plotting {
// Streamed video can exceed the retained figure-capture limit.
inline constexpr std::size_t maximumStreamedMovieFrames = 1000000;
struct VideoExportOptions {
    PngOptions image;
    double fps=0,maximumSeconds=60; // fps=0 uses the validated field display rate.
    std::size_t maximumFrames=240;
    std::uint64_t maximumBytes=256*1024*1024;
    std::function<void(std::size_t,std::size_t)> progress;
};
struct FieldVideoPresentation {
    std::string fontFamily="sans";
    double fontSize=12;
    std::optional<std::string> title,xLabel,yLabel,zLabel;
};
struct VideoExportReport {
    std::size_t frames=0;
    std::uint64_t bytes=0;
    double fps=0,duration=0,sourceDuration=0;
    std::filesystem::path path;
    std::string codec="BI_RGB24";
};
// Native single-stream AVI / BI_RGB24, no compression or external codec.
// One rendered RGB frame and one padded BGR scanline are streamed at a time.
VideoExportReport exportFrameVideo(std::size_t frames,double fps,double sourceDuration,
    const std::filesystem::path&,const VideoExportOptions&,std::string provenance,
    const std::function<std::vector<unsigned char>(std::size_t)>& render);
VideoExportReport exportFieldVideo(const FieldAnimationData&,const std::filesystem::path& absolutePath,
                                  const VideoExportOptions& options={},
                                  const std::optional<FieldVideoPresentation>& presentation={},
                                  const std::filesystem::path& moduleDirectory={});
}
