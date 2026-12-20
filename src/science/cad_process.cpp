#include "cad_process.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <fstream>
#include <stdexcept>
#include <thread>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <fcntl.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace penta::cad::detail {
namespace fs=std::filesystem;
namespace {
using namespace std::chrono_literals;
using Clock=std::chrono::steady_clock;
void require(bool ok,const std::string& message) {
    if (!ok) throw std::runtime_error(message);
}

#ifdef _WIN32
struct Handle {
    HANDLE h;
    explicit Handle(HANDLE v):h(v){}
    Handle(const Handle&)=delete;
    ~Handle(){ if(h) CloseHandle(h); }
};
fs::path program(bool mesher) {
    std::array<wchar_t,32768> file{};
    const auto len=GetModuleFileNameW(nullptr,file.data(),file.size());
    require(len && len<file.size(),"Cannot locate the Studio application.");
    const auto bin=fs::path(file.data()).parent_path();
    return mesher?bin/"tools"/"gmsh"/"gmsh.exe":bin/"penta-cad.exe";
}
#else
fs::path program(bool mesher) {
    if (mesher) {
#ifdef PENTA_GMSH_PATH
        return PENTA_GMSH_PATH;
#else
        return "/usr/bin/gmsh";
#endif
    }
    return fs::canonical("/proc/self/exe").parent_path()/"penta-cad";
}
#endif
} // namespace

Job::Job() {
    const auto temp=fs::absolute(fs::temp_directory_path());
#ifdef _WIN32
    static std::atomic_uint64_t counter{0};
    for(int i=0;i<32;++i) {
        auto path=temp/("penta-cad-"+std::to_string(GetCurrentProcessId())+"-"+
            std::to_string(GetTickCount64())+"-"+std::to_string(counter++));
        if (fs::create_directory(path)) { dir=std::move(path); return; }
    }
#else
    auto path=(temp/"penta-cad-XXXXXXXX").string();
    if (mkdtemp(path.data())) { dir=path; return; }
#endif
    throw std::runtime_error("Cannot create a private CAD working directory.");
}

Job::~Job() {
    std::error_code ec;
    for (const char* name:{"request.json","shape.json","preview.bin","model.brep","error.txt","model.geo","mesh.msh",
                           "gmsh.log","input.brep","input.step","input.iges","output.step","output.iges",
                           ".gmsh-options",".gmshrc",".gmsh-errors","model.geo_unrolled","model.geo_unrolled.xao"})
        fs::remove(dir/name,ec);
    fs::remove(dir,ec);
}

// Paths supplied by scripts are never command-line arguments. The tools see
// only fixed filenames inside a fresh directory. No shell, user startup file
// or GUI is needed. Both workers are synchronous with Studio's stop button.
void Job::run(bool mesher,const Check& check) const {
    check();
#ifdef PENTA_CAD_DISABLED
    throw std::runtime_error("Geometry and Meshing needs a build with PENTA_BUILD_CAD=ON. See docs/cad-build.md.");
#endif
    const auto exe=program(mesher);
    require(exe.is_absolute() && fs::is_regular_file(exe),mesher?
        "Gmsh is missing. Configure the standalone Gmsh executable for Geometry and Meshing.":
        "The OpenCASCADE worker is missing. Build Studio with PENTA_BUILD_CAD enabled.");
    const auto deadline=Clock::now()+120s;
    const auto poll=[&] {
        check();
        require(Clock::now()<deadline,"Geometry operation timed out. Simplify the model or increase the mesh size.");
    };
    bool success=false;
#ifdef _WIN32
    Handle job(CreateJobObjectW(nullptr,nullptr));
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE|JOB_OBJECT_LIMIT_PROCESS_MEMORY;
    limits.ProcessMemoryLimit=1536ULL*1024*1024;
    require(job.h && SetInformationJobObject(job.h,JobObjectExtendedLimitInformation,&limits,sizeof(limits)),
            "Cannot bound the CAD worker.");
    std::wstring command=L"\""+exe.wstring()+L"\"";
    if (mesher) command+=L" model.geo -parse_and_exit -nopopup -nt 1 -v 2 -log gmsh.log";
    std::array<wchar_t,32768> windows{};
    const auto size=GetWindowsDirectoryW(windows.data(),windows.size());
    require(size && size<windows.size(),"Cannot identify the Windows directory.");
    std::wstring env;
    for (const auto& entry : {L"APPDATA="+dir.wstring(),L"HOME="+dir.wstring(),
          std::wstring(L"OMP_NUM_THREADS=1"),L"PATH="+exe.parent_path().wstring()+L";"+windows.data()+L"\\System32",
          std::wstring(L"SystemRoot=")+windows.data(),L"TEMP="+dir.wstring(),L"TMP="+dir.wstring(),
          L"USERPROFILE="+dir.wstring()}) { env+=entry; env.push_back(0); }
    env.push_back(0);
    STARTUPINFOW info{}; info.cb=sizeof(info);
    PROCESS_INFORMATION process{};
    require(CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,
            CREATE_NO_WINDOW|CREATE_SUSPENDED|CREATE_UNICODE_ENVIRONMENT,env.data(),dir.c_str(),&info,&process),
            "Cannot launch the CAD worker.");
    Handle worker(process.hProcess),thread(process.hThread);
    if (!AssignProcessToJobObject(job.h,worker.h) || ResumeThread(thread.h)==DWORD(-1)) {
        TerminateProcess(worker.h,1);
        WaitForSingleObject(worker.h,1000);
        throw std::runtime_error("Cannot start the bounded CAD worker.");
    }
    try {
        for (;;) {
            auto status=WaitForSingleObject(worker.h,20);
            if (status==WAIT_OBJECT_0) break;
            require(status==WAIT_TIMEOUT,"Cannot monitor the CAD worker.");
            poll();
        }
    } catch (...) {
        TerminateJobObject(job.h,1);
        WaitForSingleObject(worker.h,1000);
        throw;
    }
    DWORD status=1;
    success=GetExitCodeProcess(worker.h,&status) && !status;
#else
    auto programName=exe.string(),workdir=dir.string(),home="HOME="+workdir,temporary="TMPDIR="+workdir;
    char omp[]="OMP_NUM_THREADS=1", lang[]="LANG=C", path[]="PATH=/usr/bin:/bin";
    char* env[]={home.data(),temporary.data(),omp,lang,path,nullptr};
    std::vector<std::string> args{programName};
    if (mesher) args.insert(args.end(),{"model.geo","-parse_and_exit","-nopopup","-nt","1","-v","2","-log","gmsh.log"});
    std::vector<char*> argv;
    for (auto& arg:args) argv.push_back(arg.data());
    argv.push_back(nullptr);
    const auto maxfd=sysconf(_SC_OPEN_MAX);
    const auto child=fork();
    require(child>=0,"Cannot start the CAD worker.");
    if (!child) {
        const rlimit memory{1536ULL*1024*1024,1536ULL*1024*1024};
        const rlimit output{96ULL*1024*1024,96ULL*1024*1024};
        const int fd=open("/dev/null",O_RDWR);
        if(fd<0 || setsid()<0 || chdir(workdir.c_str())<0 || setrlimit(RLIMIT_AS,&memory) ||
           setrlimit(RLIMIT_FSIZE,&output) || dup2(fd,0)<0 || dup2(fd,1)<0 || dup2(fd,2)<0) _exit(127);
#ifdef SYS_close_range
        if(syscall(SYS_close_range,3U,~0U,0U)!=0)
#endif
            for(int n=3;n<maxfd;++n) close(n);
        execve(programName.c_str(),argv.data(),env);
        _exit(127);
    }
    try {
        for (;;) {
            int status=0;
            const auto done=waitpid(child,&status,WNOHANG);
            if(done==child) {success=WIFEXITED(status) && WEXITSTATUS(status)==0; break;}
            if(done<0 && errno!=EINTR) throw std::runtime_error("Cannot monitor the CAD worker.");
            poll();
            std::this_thread::sleep_for(20ms);
        }
    } catch (...) {
        kill(child,SIGKILL);
        while (waitpid(child,nullptr,0)<0 && errno==EINTR) {}
        throw;
    }
#endif
    check();
    std::ifstream log(dir/(mesher?"gmsh.log":"error.txt"));
    std::string line;
    while (std::getline(log,line)) {
        if (line.empty() || (mesher && !line.starts_with("Error"))) continue;
        throw std::runtime_error(line.substr(0,512));
    }
    require(success,mesher?"Gmsh failed. Check the geometry, element size and mesh limits.":
                           "OpenCASCADE failed. Check the model and the CAD runtime libraries.");
}
} // namespace penta::cad::detail
