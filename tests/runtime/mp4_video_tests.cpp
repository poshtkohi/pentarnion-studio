#include "plotting/mp4_video.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>

namespace {
using Microsoft::WRL::ComPtr;
using namespace penta::plotting;
constexpr int width=320,height=180;
constexpr std::size_t frames=4;
constexpr double fps=12.5;

void expect(bool condition,const char* message) {
    if (!condition) throw std::runtime_error(message);
}

template<class Function> Function function(HMODULE module,const char* name) {
    const auto address=GetProcAddress(module,name);
    expect(address!=nullptr,"Source Reader entry point unavailable.");
    Function loaded;
    static_assert(sizeof(loaded)==sizeof(address));
    std::memcpy(&loaded,&address,sizeof(loaded));
    return loaded;
}

class SourceReader {
public:
    SourceReader() {
        expect(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)),"Source Reader COM initialization failed.");
        try {
            platform_=LoadLibraryExW(L"mfplat.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
            readWrite_=LoadLibraryExW(L"mfreadwrite.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
            expect(platform_ && readWrite_,"Source Reader system libraries unavailable.");
            shutdown_=function<decltype(&MFShutdown)>(platform_,"MFShutdown");
            const auto startup=function<decltype(&MFStartup)>(platform_,"MFStartup");
            expect(SUCCEEDED(startup(MF_VERSION,MFSTARTUP_FULL)),"Source Reader initialization failed.");
            started_=true;
        } catch (...) { release(); throw; }
    }
    ~SourceReader() { release(); }

    void verify(const std::filesystem::path& path) {
        const auto open=function<decltype(&MFCreateSourceReaderFromURL)>(readWrite_,"MFCreateSourceReaderFromURL");
        const auto newType=function<decltype(&MFCreateMediaType)>(platform_,"MFCreateMediaType");
        ComPtr<IMFSourceReader> reader;
        expect(SUCCEEDED(open(path.c_str(),nullptr,reader.GetAddressOf())),"Windows could not open the exported MP4.");
        constexpr DWORD video=MF_SOURCE_READER_FIRST_VIDEO_STREAM;
        ComPtr<IMFMediaType> native;
        expect(SUCCEEDED(reader->GetNativeMediaType(video,0,native.GetAddressOf())),"The MP4 has no native video stream.");
        GUID subtype{};
        expect(SUCCEEDED(native->GetGUID(MF_MT_SUBTYPE,&subtype)) && subtype==MFVideoFormat_H264,
            "The exported stream is not H.264.");
        UINT64 dimensions=0,frameRate=0;
        expect(SUCCEEDED(native->GetUINT64(MF_MT_FRAME_SIZE,&dimensions)) &&
            (dimensions>>32)==width && (dimensions&0xffffffff)==height,"The MP4 video dimensions are wrong.");
        expect(SUCCEEDED(native->GetUINT64(MF_MT_FRAME_RATE,&frameRate)) &&
            (frameRate>>32)*2==(frameRate&0xffffffff)*25,"The MP4 video frame rate is wrong.");

        ComPtr<IMFMediaType> output;
        expect(SUCCEEDED(newType(output.GetAddressOf())) &&
            SUCCEEDED(output->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video)) &&
            SUCCEEDED(output->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_NV12)) &&
            SUCCEEDED(reader->SetCurrentMediaType(video,nullptr,output.Get())),
            "Windows could not set up H.264 decoding.");
        output.Reset();
        expect(SUCCEEDED(reader->GetCurrentMediaType(video,output.GetAddressOf())),"Cannot query video decode layout.");
        UINT32 stride=width;
        output->GetUINT32(MF_MT_DEFAULT_STRIDE,&stride);
        expect(stride>=width && stride<=width*2,"Unexpected NV12 decoder stride.");

        std::size_t decoded=0;
        bool ended=false;
        for (std::size_t call=0; call<32 && !ended; ++call) {
            DWORD flags=0;
            LONGLONG timestamp=0;
            ComPtr<IMFSample> sample;
            expect(SUCCEEDED(reader->ReadSample(video,0,nullptr,&flags,&timestamp,sample.GetAddressOf())) &&
                !(flags&MF_SOURCE_READERF_ERROR),"H.264 decoding failed.");
            ended=flags&MF_SOURCE_READERF_ENDOFSTREAM;
            if (!sample) continue;
            expect(std::llabs(timestamp-static_cast<LONGLONG>(decoded)*800000)<10000,"Decoded video timestamps drifted.");
            ComPtr<IMFMediaBuffer> buffer;
            expect(SUCCEEDED(sample->ConvertToContiguousBuffer(buffer.GetAddressOf())),"Cannot examine a decoded frame.");
            BYTE* memory=nullptr;
            DWORD length=0;
            expect(SUCCEEDED(buffer->Lock(&memory,nullptr,&length)),"Cannot lock a decoded frame.");
            const auto top=stride*20u+width/2,bottom=stride*140u+width/2;
            const bool content=length>bottom &&
                std::abs(int(memory[top])-(32+static_cast<int>(decoded)*28))<=7 &&
                std::abs(int(memory[bottom])-235)<=7;
            buffer->Unlock();
            expect(content,"Decoded pixels have incorrect orientation or luminance.");
            ++decoded;
        }
        expect(ended && decoded==frames,"No complete four-frame H.264 stream was decoded.");
    }
private:
    void release() {
        if (started_) shutdown_();
        if (readWrite_) FreeLibrary(readWrite_);
        if (platform_) FreeLibrary(platform_);
        CoUninitialize();
    }
    HMODULE platform_=nullptr,readWrite_=nullptr;
    decltype(&MFShutdown) shutdown_=nullptr;
    bool started_=false;
};
}

int main() {
    if (!mp4VideoAvailable()) {
        std::cout<<"Windows Media Foundation H.264 encoder is unavailable.\n";
        return 77;
    }
    struct ScratchDirectory {
        std::filesystem::path path;
        ~ScratchDirectory() {
            std::error_code ignored;
            for (auto files=std::filesystem::directory_iterator(path,ignored);
                 !ignored&&files!=std::filesystem::directory_iterator();files.increment(ignored)) {
                std::error_code removal;
                std::filesystem::remove(files->path(),removal);
            }
            std::filesystem::remove(path,ignored);
        }
    } scratch{std::filesystem::temp_directory_path()/
        ("penta-mp4-test-"+std::to_string(GetCurrentProcessId())+"-"+
            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))};
    try {
        expect(std::filesystem::create_directory(scratch.path),"Cannot create MP4 test directory.");
        const auto destination=scratch.path/L"wave α.mp4";
        VideoExportOptions settings;
        settings.image.width=width;
        settings.image.height=height;
        settings.image.cancellation=std::make_shared<std::atomic_bool>(false);
        std::vector<std::size_t> progress;
        settings.progress=[&](std::size_t written,std::size_t total) {
            expect(total==frames,"MP4 reported incorrect progress total.");
            progress.push_back(written);
        };
        const auto render=[](std::size_t frame) {
            std::vector<unsigned char> rgb(width*height*3,255);
            std::fill(rgb.begin(),rgb.begin()+width*(height/2)*3,static_cast<unsigned char>(19+frame*33));
            return rgb;
        };
        const auto report=exportMp4Video(frames,fps,destination,settings,render);
        expect(report.frames==frames && report.fps==fps && std::abs(report.duration-frames/fps)<1e-7 &&
            report.bytes==std::filesystem::file_size(destination),"MP4 report does not match output.");
        expect(progress==std::vector<std::size_t>{1,2,3,4},"MP4 progress is not ordered.");
        SourceReader().verify(destination);
        const auto contents=[&] {
            std::ifstream file(destination,std::ios::binary);
            return std::string(std::istreambuf_iterator<char>(file),{});
        };
        const auto original=contents();
        expect(original.size()>12 && original.substr(4,4)=="ftyp","The output does not have an MP4 file type box.");
        const auto expectRollback=[&](auto options) {
            bool failed=false;
            try { exportMp4Video(frames,fps,destination,options,render); }
            catch (const ExportError&) { failed=true; }
            expect(failed && contents()==original,"An unsuccessful export changed the existing target.");
            expect(std::distance(std::filesystem::directory_iterator(scratch.path),
                std::filesystem::directory_iterator())==1,"An unsuccessful export left a temporary file.");
        };
        expectRollback(settings);
        settings.image.overwrite=true;
        settings.progress=[&](std::size_t written,std::size_t) {
            if (written==1) settings.image.cancellation->store(true);
        };
        expectRollback(settings);
        settings.image.cancellation->store(false);
        settings.progress={};
        settings.image.width=width+1;
        expectRollback(settings);
        settings.image.width=width;
        settings.maximumBytes=1024;
        expectRollback(settings);
        std::cout<<"Verified H.264 MP4 decoding, frame rate, pixels, progress, cancellation and atomic rollback.\n";
    } catch (const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
