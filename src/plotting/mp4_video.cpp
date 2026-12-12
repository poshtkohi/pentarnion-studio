#include "mp4_video.hpp"

#ifdef _WIN32
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <iomanip>
#include <numeric>
#include <sstream>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#endif

namespace penta::plotting {
namespace {
constexpr auto unavailable="MP4 requires Windows Media Foundation with an H.264 encoder. Choose AVI or a PNG sequence.";

#ifdef _WIN32
void require(HRESULT result,const char* operation) {
    if (SUCCEEDED(result)) return;
    std::ostringstream text;
    text<<operation<<" (Windows Media Foundation error 0x"
        <<std::hex<<std::uppercase<<std::uint32_t(result)<<").";
    throw ExportError(text.str());
}

class Library {
public:
    explicit Library(const wchar_t* filename): handle_(LoadLibraryExW(filename,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)) {}
    ~Library() { if (handle_) FreeLibrary(handle_); }
    Library(const Library&)=delete;
    Library& operator=(const Library&)=delete;

    template<class Function>
    Function lookup(const char* name) const {
        const auto address=handle_ ? GetProcAddress(handle_,name) : nullptr;
        Function result{};
        static_assert(sizeof(result)==sizeof(address));
        std::memcpy(&result,&address,sizeof(result));
        return result;
    }
private:
    HMODULE handle_;
};

struct MediaFoundation {
    Library platform{L"mfplat.dll"};
    Library readWrite{L"mfreadwrite.dll"};
    decltype(&MFStartup) startup=platform.lookup<decltype(&MFStartup)>("MFStartup");
    decltype(&MFShutdown) shutdown=platform.lookup<decltype(&MFShutdown)>("MFShutdown");
    decltype(&MFCreateAttributes) attributes=platform.lookup<decltype(&MFCreateAttributes)>("MFCreateAttributes");
    decltype(&MFCreateFile) file=platform.lookup<decltype(&MFCreateFile)>("MFCreateFile");
    decltype(&MFCreateMediaType) mediaType=platform.lookup<decltype(&MFCreateMediaType)>("MFCreateMediaType");
    decltype(&MFCreateMemoryBuffer) memoryBuffer=platform.lookup<decltype(&MFCreateMemoryBuffer)>("MFCreateMemoryBuffer");
    decltype(&MFCreateSample) sample=platform.lookup<decltype(&MFCreateSample)>("MFCreateSample");
    decltype(&MFTEnumEx) transforms=platform.lookup<decltype(&MFTEnumEx)>("MFTEnumEx");
    decltype(&MFCreateSinkWriterFromURL) writer=
        readWrite.lookup<decltype(&MFCreateSinkWriterFromURL)>("MFCreateSinkWriterFromURL");

    bool ready() const {
        return startup&&shutdown&&attributes&&file&&mediaType&&memoryBuffer&&sample&&transforms&&writer;
    }
};

const MediaFoundation& mediaFoundation() {
    static const MediaFoundation api;
    return api;
}

class MediaSession {
public:
    explicit MediaSession(const MediaFoundation& api): api_(api) {
        if (!api.ready()) throw ExportError(unavailable);
        const auto com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        if (com!=RPC_E_CHANGED_MODE) require(com,"Cannot initialize COM for MP4 export");
        ownsCom_=SUCCEEDED(com);
        const auto started=api_.startup(MF_VERSION,MFSTARTUP_FULL);
        if (FAILED(started)) {
            if (ownsCom_) CoUninitialize();
            require(started,"Cannot initialize the Windows MP4 encoder");
        }
    }
    ~MediaSession() {
        api_.shutdown();
        if (ownsCom_) CoUninitialize();
    }
    MediaSession(const MediaSession&)=delete;
    MediaSession& operator=(const MediaSession&)=delete;
private:
    const MediaFoundation& api_;
    bool ownsCom_=false;
};

template<class T> class Interface {
public:
    Interface()=default;
    ~Interface() { if (value_) value_->Release(); }
    Interface(const Interface&)=delete;
    Interface& operator=(const Interface&)=delete;
    T** out() { return &value_; }
    T* get() const { return value_; }
    T* operator->() const { return value_; }
private:
    T* value_=nullptr;
};

UINT64 packed(UINT32 first,UINT32 second) { return (UINT64(first)<<32)|second; }

class TemporaryVideo {
public:
    TemporaryVideo(const std::filesystem::path& destination,const MediaFoundation& api): target_(destination) {
        static std::atomic_uint64_t serial{};
        const auto stamp=std::chrono::steady_clock::now().time_since_epoch().count();
        temporary_=target_.parent_path() /
            (L".penta-mp4-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(stamp)+
                L"-"+std::to_wstring(serial.fetch_add(1,std::memory_order_relaxed))+L".mp4");
        require(api.file(MF_ACCESSMODE_READWRITE,MF_OPENMODE_FAIL_IF_EXIST,MF_FILEFLAGS_NONE,
                temporary_.c_str(),stream_.out()),"Cannot create temporary MP4 file");
    }
    ~TemporaryVideo() {
        if (!committed_) {
            stream_->Close();
            std::error_code ignored;
            std::filesystem::remove(temporary_,ignored);
        }
    }

    IMFByteStream* stream() const { return stream_.get(); }
    std::uint64_t bytes() const {
        std::error_code error;
        const auto bytes=std::filesystem::file_size(temporary_,error);
        if (error) throw ExportError("Cannot measure the temporary MP4 file.");
        return bytes;
    }
    void close() { stream_->Close(); }
    void commit(bool overwrite) {
        const DWORD flags=MOVEFILE_WRITE_THROUGH|(overwrite ? MOVEFILE_REPLACE_EXISTING : 0);
        if (!MoveFileExW(temporary_.c_str(),target_.c_str(),flags))
            throw ExportError("Cannot atomically publish the MP4 file.");
        committed_=true;
    }
private:
    std::filesystem::path target_,temporary_;
    Interface<IMFByteStream> stream_;
    bool committed_=false;
};

void configureVideoType(IMFMediaType& type,const GUID& subtype,int width,int height,
                        UINT32 fpsNumerator,UINT32 fpsDenominator) {
    require(type.SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video),"Cannot configure MP4 video stream");
    require(type.SetGUID(MF_MT_SUBTYPE,subtype),"Cannot configure MP4 video format");
    require(type.SetUINT32(MF_MT_INTERLACE_MODE,MFVideoInterlace_Progressive),"Cannot set MP4 interlace mode");
    require(type.SetUINT64(MF_MT_FRAME_SIZE,packed(width,height)),"Cannot set MP4 frame size");
    require(type.SetUINT64(MF_MT_FRAME_RATE,packed(fpsNumerator,fpsDenominator)),"Cannot set MP4 frame rate");
    require(type.SetUINT64(MF_MT_PIXEL_ASPECT_RATIO,packed(1,1)),"Cannot set MP4 pixel aspect ratio");
    require(type.SetUINT32(MF_MT_VIDEO_PRIMARIES,MFVideoPrimaries_BT709),"Cannot set MP4 color primaries");
    require(type.SetUINT32(MF_MT_TRANSFER_FUNCTION,MFVideoTransFunc_709),"Cannot set MP4 transfer function");
    require(type.SetUINT32(MF_MT_YUV_MATRIX,MFVideoTransferMatrix_BT709),"Cannot set MP4 color matrix");
    require(type.SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE,MFNominalRange_16_235),"Cannot set MP4 color range");
}

DWORD configureWriter(const MediaFoundation& api,IMFSinkWriter& sink,int width,int height,
                      double fps,UINT32 fpsNumerator,UINT32 fpsDenominator) {
    Interface<IMFMediaType> output,input;
    require(api.mediaType(output.out()),"Cannot allocate H.264 stream type");
    configureVideoType(*output.get(),MFVideoFormat_H264,width,height,fpsNumerator,fpsDenominator);
    const auto bitrate=static_cast<UINT32>(std::clamp(width*height*fps*0.24,500000.0,25000000.0));
    require(output->SetUINT32(MF_MT_AVG_BITRATE,bitrate),"Cannot set H.264 bitrate");
    DWORD index=0;
    require(sink.AddStream(output.get(),&index),"Cannot add an H.264 stream at this size and frame rate");

    require(api.mediaType(input.out()),"Cannot allocate MP4 input type");
    configureVideoType(*input.get(),MFVideoFormat_NV12,width,height,fpsNumerator,fpsDenominator);
    require(input->SetUINT32(MF_MT_DEFAULT_STRIDE,width),"Cannot set MP4 input stride");
    require(sink.SetInputMediaType(index,input.get(),nullptr),"The H.264 encoder rejected the MP4 size or frame rate");
    require(sink.BeginWriting(),"Cannot start the H.264 encoder");
    return index;
}

// Convert the top-down RGB image to even 2x2 NV12 blocks, averaging chroma
// before rounding. The fixed-point coefficients approximate limited-range BT.709.
void writeNv12(const std::vector<unsigned char>& rgb,unsigned char* bytes,int width,int height,
               const std::function<void()>& check) {
    auto* chroma=bytes+static_cast<std::size_t>(width)*height;
    for (int row=0; row<height; row+=2) {
        check();
        for (int column=0; column<width; column+=2) {
            int blueDifference=0,redDifference=0;
            for (int dy=0; dy<2; ++dy) for (int dx=0; dx<2; ++dx) {
                const auto pixel=static_cast<std::size_t>(row+dy)*width+column+dx;
                const int r=rgb[pixel*3],g=rgb[pixel*3+1],b=rgb[pixel*3+2];
                bytes[pixel]=static_cast<unsigned char>(std::clamp(16+(47*r+157*g+16*b+128)/256,16,235));
                blueDifference+=-26*r-86*g+112*b;
                redDifference+=112*r-102*g-10*b;
            }
            const auto uv=static_cast<std::size_t>(row/2)*width+column;
            chroma[uv]=static_cast<unsigned char>(std::clamp((128*1024+512+blueDifference)/1024,16,240));
            chroma[uv+1]=static_cast<unsigned char>(std::clamp((128*1024+512+redDifference)/1024,16,240));
        }
    }
}

void appendFrame(const MediaFoundation& api,IMFSinkWriter& sink,DWORD index,
                 const std::vector<unsigned char>& rgb,int width,int height,
                 LONGLONG start,LONGLONG end,const std::function<void()>& check) {
    const auto size=static_cast<DWORD>(static_cast<std::size_t>(width)*height*3/2);
    Interface<IMFMediaBuffer> buffer;
    require(api.memoryBuffer(size,buffer.out()),"Cannot allocate an MP4 sample buffer");
    BYTE* bytes=nullptr;
    require(buffer->Lock(&bytes,nullptr,nullptr),"Cannot lock the MP4 sample buffer");
    try { writeNv12(rgb,bytes,width,height,check); }
    catch (...) { buffer->Unlock(); throw; }
    require(buffer->Unlock(),"Cannot unlock the MP4 sample buffer");
    require(buffer->SetCurrentLength(size),"Cannot set the MP4 sample size");
    Interface<IMFSample> sample;
    require(api.sample(sample.out()),"Cannot allocate an MP4 sample");
    require(sample->AddBuffer(buffer.get()),"Cannot attach the MP4 sample buffer");
    require(sample->SetSampleTime(start),"Cannot set the MP4 sample time");
    require(sample->SetSampleDuration(end-start),"Cannot set the MP4 sample duration");
    require(sink.WriteSample(index,sample.get()),"Cannot encode an H.264 frame");
}
#endif
}

bool mp4VideoAvailable() noexcept {
#ifdef _WIN32
    static const bool available=[]() {
        try {
            const auto& api=mediaFoundation();
            const MediaSession session(api);
            const MFT_REGISTER_TYPE_INFO format{MFMediaType_Video,MFVideoFormat_H264};
            IMFActivate** encoders=nullptr;
            UINT32 count=0;
            const auto found=api.transforms(MFT_CATEGORY_VIDEO_ENCODER,MFT_ENUM_FLAG_SYNCMFT,
                nullptr,&format,&encoders,&count);
            if (encoders) {
                for (UINT32 index=0; index<count; ++index) encoders[index]->Release();
                CoTaskMemFree(encoders);
            }
            return SUCCEEDED(found)&&count>0;
        } catch (...) { return false; }
    }();
    return available;
#else
    return false;
#endif
}

VideoExportReport exportMp4Video(std::size_t frames,double fps,const std::filesystem::path& path,
    const VideoExportOptions& options,const std::function<std::vector<unsigned char>(std::size_t)>& render) {
#ifdef _WIN32
    if (!mp4VideoAvailable()) throw ExportError(unavailable);
    const int width=options.image.width,height=options.image.height;
    if (width%2 || height%2) throw ExportError("H.264 MP4 requires even width and height.");
    if (!std::isfinite(fps) || fps<1 || fps>60 || frames<1 ||
        options.maximumFrames>maximumStreamedMovieFrames || frames>options.maximumFrames ||
        options.maximumBytes<1024 || options.maximumBytes>=1024ull*1024*1024 ||
        !std::isfinite(options.maximumSeconds) || options.maximumSeconds<=0 || options.maximumSeconds>3600 ||
        width<160 || height<120 || width>16000 || height>16000 || options.image.maximumPixels>64000000 ||
        static_cast<std::size_t>(width)*height>options.image.maximumPixels)
        throw ExportError("MP4 frame count, FPS, dimensions, wall time or disk budget is invalid.");
    auto extension=path.extension().wstring();
    for (auto& ch:extension) if (ch>=L'A' && ch<=L'Z') ch+=L'a'-L'A';
    if (extension!=L".mp4" || !path.is_absolute() || !std::filesystem::is_directory(path.parent_path()))
        throw ExportError("MP4 requires an absolute .mp4 destination in an existing directory.");
    if (!options.image.overwrite && std::filesystem::exists(path))
        throw ExportError("MP4 destination exists. Set overwrite=true to replace it.");

    const auto started=std::chrono::steady_clock::now();
    const auto check=[&]() {
        if (options.image.cancellation && options.image.cancellation->load(std::memory_order_relaxed))
            throw ExportError("MP4 export cancelled.");
        if (std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count()>options.maximumSeconds)
            throw ExportError("MP4 wall-time budget reached.");
    };
    check();
    const auto& api=mediaFoundation();
    const MediaSession session(api);
    TemporaryVideo output(path,api);
    UINT32 fpsNumerator=static_cast<UINT32>(std::llround(fps*1'000'000));
    UINT32 fpsDenominator=1'000'000;
    const auto factor=std::gcd(fpsNumerator,fpsDenominator);
    fpsNumerator/=factor;
    fpsDenominator/=factor;
    const auto time=[&](std::size_t frame) {
        return (static_cast<LONGLONG>(frame)*10'000'000*fpsDenominator+fpsNumerator/2)/fpsNumerator;
    };
    {
        Interface<IMFAttributes> attributes;
        require(api.attributes(attributes.out(),1),"Cannot allocate MP4 container options");
        require(attributes->SetGUID(MF_TRANSCODE_CONTAINERTYPE,MFTranscodeContainerType_MPEG4),
            "Cannot select the MP4 container");
        Interface<IMFSinkWriter> sink;
        require(api.writer(nullptr,output.stream(),attributes.get(),sink.out()),"Cannot open the Windows MP4 writer");
        const DWORD index=configureWriter(api,*sink.get(),width,height,fps,fpsNumerator,fpsDenominator);
        const auto rgbBytes=static_cast<std::size_t>(width)*height*3;
        for (std::size_t i=0; i<frames; ++i) {
            check();
            const auto rgb=render(i);
            check();
            if (rgb.size()!=rgbBytes)
                throw ExportError("The frame renderer returned an unexpected RGB buffer size.");
            appendFrame(api,*sink.get(),index,rgb,width,height,time(i),time(i+1),check);
            if (output.bytes()>options.maximumBytes) throw ExportError("MP4 disk budget reached.");
            if (options.progress) options.progress(i+1,frames);
        }
        check();
        require(sink->Finalize(),"Cannot finalize the MP4 container");
    }
    output.close();
    const auto bytes=output.bytes();
    if (!bytes || bytes>options.maximumBytes) throw ExportError("Finalized MP4 exceeds its disk budget or is empty.");
    check();
    output.commit(options.image.overwrite);
    return {frames,bytes,fps,static_cast<double>(time(frames))/10'000'000,0,path,"H.264"};
#else
    (void)frames;
    (void)fps;
    (void)path;
    (void)options;
    (void)render;
    throw ExportError(unavailable);
#endif
}

}
