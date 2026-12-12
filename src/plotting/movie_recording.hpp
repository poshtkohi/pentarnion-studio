#pragma once

#include "native_export.hpp"
#include "field_video.hpp"
#include <functional>
#include <mutex>

namespace penta::plotting {

struct MovieFrame {
    std::vector<NativePanel> panels;
    PngOptions layout;
};

// A fixed snapshot for export. A generated source holds the immutable model inputs
// and creates only the frame requested by the encoder.
class MovieFrameSource final {
public:
    using Frame = std::shared_ptr<const MovieFrame>;
    using Provider = std::function<Frame(std::size_t oneBasedIndex)>;
    MovieFrameSource(std::size_t count, Provider provider, bool generated=false);
    [[nodiscard]] std::size_t size() const noexcept { return count_; }
    [[nodiscard]] bool generated() const noexcept { return generated_; }
    [[nodiscard]] Frame at(std::size_t zeroBasedIndex) const;
private:
    std::size_t count_;
    Provider provider_;
    bool generated_;
};

class MovieClip final {
public:
    struct Status {
        std::size_t frames=0, position=0, retainedBytes=0;
        double fps=24, durationSeconds=0;
        bool playing=false, closed=false, generated=false;
    };
    using Frame = MovieFrameSource::Frame;
    using FrameProvider = MovieFrameSource::Provider;

    MovieClip(int figure, std::uint64_t generation, std::weak_ptr<const void> owner,
              double fps, std::size_t maxFrames, std::size_t maxBytes);
    // The provider must own immutable inputs, permit concurrent calls, and
    // avoid GUI/interpreter dependencies. One-based indices are bounded here.
    MovieClip(int figure, std::uint64_t generation, std::weak_ptr<const void> owner,
              double fps, std::size_t frameCount, std::size_t sourceRetainedBytes,
              std::size_t maxBytes, FrameProvider provider, double durationSeconds);
    const int figure;
    const std::uint64_t generation;
    [[nodiscard]] bool ownedBy(const std::shared_ptr<const void>& owner) const noexcept;
    [[nodiscard]] bool sameSource(const MovieClip& other) const noexcept;
    [[nodiscard]] Status status() const;
    std::size_t capture(const NativeFigureScene&);
    [[nodiscard]] std::vector<Frame> frames() const; // Snapshot of eagerly captured frames.
    [[nodiscard]] MovieFrameSource frameSource() const;
    [[nodiscard]] Frame frame(std::size_t index) const;
    void play();
    void pause();
    void seek(std::size_t index);
    void advance();
    void advanceTo(std::size_t oneBasedTarget);
    void close();
private:
    const std::weak_ptr<const void> owner_;
    const std::size_t maxFrames_, maxBytes_;
    mutable std::mutex mutex_;
    std::vector<Frame> frames_;
    FrameProvider provider_;
    mutable Frame cachedFrame_;
    mutable std::size_t cachedIndex_=0, cachedBytes_=0;
    Status status_;
    bool finished_=false;
};

struct MovieExportReport {
    std::size_t frames=0;
    std::uint64_t bytes=0;
    double fps=0;
    std::filesystem::path path, manifest;
    std::string codec;
};

std::vector<unsigned char> renderMovieFrame(const MovieFrame& frame,const PngOptions& options,
                                            const std::filesystem::path& moduleDirectory={});
[[nodiscard]] bool movieMp4Available() noexcept;
MovieExportReport exportMovie(const std::vector<MovieClip::Frame>& frames,
                             const std::filesystem::path& path, const std::string& format,
                             const VideoExportOptions& options,
                             const std::filesystem::path& moduleDirectory={});
MovieExportReport exportMovie(const MovieFrameSource& frames,
                             const std::filesystem::path& path, const std::string& format,
                             const VideoExportOptions& options,
                             const std::filesystem::path& moduleDirectory={});

}
