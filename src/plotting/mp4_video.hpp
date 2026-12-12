#pragma once
#include "field_video.hpp"

namespace penta::plotting {

bool mp4VideoAvailable() noexcept;

// Encodes top-down packed RGB24 frames to an H.264 video without an audio track.
VideoExportReport exportMp4Video(std::size_t frames,double fps,const std::filesystem::path&,
    const VideoExportOptions&,const std::function<std::vector<unsigned char>(std::size_t)>& render);

}
