#include "package_linux.hpp"

#include <iostream>

#if defined(__linux__)
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <unistd.h>

#if defined(__GLIBC__)
#include <gnu/libc-version.h>
#endif
#endif

#ifndef PENTA_PACKAGE_SOURCE_ROOT
#define PENTA_PACKAGE_SOURCE_ROOT "."
#endif

namespace {
using namespace penta::linux_package;

#if defined(__linux__)
Reply runProcess(const Arguments& arguments,const Environment& environment) {
    std::vector<char*> argv;
    argv.reserve(arguments.size()+1);
    for(const auto& argument:arguments)argv.push_back(const_cast<char*>(argument.c_str()));
    argv.push_back(nullptr);

    int channel[2];
    if(pipe(channel)==-1)throw std::runtime_error(std::string("Cannot make process output pipe: ")+std::strerror(errno));
    const auto child=fork();
    if(child==-1) {
        const auto error=errno;
        close(channel[0]);
        close(channel[1]);
        throw std::runtime_error(std::string("Cannot start packaging utility: ")+std::strerror(error));
    }
    if(child==0) {
        const auto fail=[](const char* detail) {
            const auto ignored=write(STDERR_FILENO,detail,std::strlen(detail));
            (void)ignored;
            _exit(127);
        };
        close(channel[0]);
        if(dup2(channel[1],STDOUT_FILENO)==-1||dup2(channel[1],STDERR_FILENO)==-1)
            fail("Cannot capture packaging utility output\n");
        if(channel[1]>STDERR_FILENO)close(channel[1]);
        if(environment.clean||environment.libraryPath)
            if(unsetenv("LD_PRELOAD")==-1||unsetenv("LD_LIBRARY_PATH")==-1)
                fail("Cannot clear dynamic loader environment\n");
        if(environment.libraryPath&&setenv("LD_LIBRARY_PATH",environment.libraryPath->c_str(),1)==-1)
            fail("Cannot set staged library path\n");
        if(setenv("LC_ALL","C",1)==-1)fail("Cannot set locale for packaging utility output\n");
        execvp(argv.front(),argv.data());
        fail("Cannot execute packaging utility\n");
    }

    close(channel[1]);
    Reply reply;
    std::array<char,8192> buffer{};
    constexpr std::size_t maximumOutput=8*1024*1024;
    bool outputLimit=false;
    bool readFailed=false;
    for(;;) {
        const auto received=::read(channel[0],buffer.data(),buffer.size());
        if(received<0&&errno==EINTR)continue;
        if(received<=0) {
            readFailed=received<0;
            break;
        }
        const auto count=static_cast<std::size_t>(received);
        if(count>maximumOutput-reply.output.size())outputLimit=true;
        if(!outputLimit)reply.output.append(buffer.data(),count);
    }
    close(channel[0]);
    int status=0;
    pid_t waited;
    do{waited=waitpid(child,&status,0);}while(waited<0&&errno==EINTR);
    require(waited==child,"Cannot wait for packaging utility: "+arguments.front());
    require(!readFailed,"Cannot read output from packaging utility: "+arguments.front());
    require(!outputLimit,"Output from packaging utility exceeds 8 MiB: "+arguments.front());
    reply.status=WIFEXITED(status)?WEXITSTATUS(status):128+WTERMSIG(status);
    return reply;
}

bool commandAvailable(const std::string& program) {
    const auto* path=std::getenv("PATH");
    if(!path)return false;
    const std::string paths(path);
    std::size_t begin=0;
    do {
        const auto end=paths.find(':',begin);
        const auto prefix=paths.substr(begin,end==std::string::npos?end:end-begin);
        const auto candidate=fs::path(prefix)/program;
        if(fs::is_regular_file(candidate)&&access(candidate.c_str(),X_OK)==0)return true;
        begin=end==std::string::npos?end:end+1;
    }while(begin!=std::string::npos);
    return false;
}

Json packagingHost() {
    struct utsname description{};
    require(uname(&description)==0,"Cannot determine the packaging host.");
    Json os=Json::object();
    auto osRelease=fs::path("/etc/os-release");
    if(!fs::exists(osRelease))osRelease="/usr/lib/os-release";
    if(fs::exists(osRelease)) {
        for(const auto& line:lines(read(osRelease))) {
            const auto equal=line.find('=');
            if(line.empty()||line.front()=='#'||equal==std::string::npos)continue;
            auto value=line.substr(equal+1);
            if(value.size()>=2&&((value.front()=='"'&&value.back()=='"')||
                                 (value.front()=='\''&&value.back()=='\'')))
                value=value.substr(1,value.size()-2);
            os[line.substr(0,equal)]=std::move(value);
        }
    }
#if defined(__GLIBC__)
    const auto libc=Json::array({"glibc",gnu_get_libc_version()});
#else
    const auto libc=Json::array({"",""});
#endif
    return {{"machine",description.machine},{"libc",libc},{"os_release",std::move(os)}};
}
#endif

void showHelp(std::ostream& output) {
    output<<"Install and relocate Studio's local Linux SDK closure.\n\n"
          <<"Usage: penta-package-linux --output <new-directory> [--build-dir <path>]"
            " [--source-manifest <path>] [--sdk-prefix <path>]..."
            " [--qt-plugin-dir <path>]\n";
}

int mainImpl(int argc,char** argv) {
    Config config;
    config.source=PENTA_PACKAGE_SOURCE_ROOT;
    config.build=config.source/"build/linux-release";
    for(int i=1;i<argc;++i) {
        const std::string option(argv[i]);
        if(option=="--help"||option=="-h") {
            showHelp(std::cout);
            return 0;
        }
        require(option=="--build-dir"||option=="--output"||option=="--source-manifest"||
                option=="--sdk-prefix"||option=="--qt-plugin-dir",
                "Unknown option: "+option);
        require(i+1<argc&&std::string_view(argv[i+1]).size()>0,"Missing value for "+option);
        const fs::path value=argv[++i];
        if(option=="--build-dir")config.build=value;
        else if(option=="--output")config.output=value;
        else if(option=="--source-manifest")config.sourceManifest=value;
        else if(option=="--sdk-prefix")config.sdkPrefixes.push_back(value);
        else config.qtPluginDirectory=value;
    }
    require(!config.output.empty(),"Specify an output directory using --output.");
#if defined(__linux__)
    for(const auto* command:{"cmake","ldd","readelf","patchelf"})
        require(commandAvailable(command),std::string("Required packaging utility is missing: ")+command);
    const auto manifest=package(config,{runProcess,packagingHost()});
    std::cout<<"Installed "<<manifest.at("installed_elf_sha256").size()<<" ELF files, bundled "
             <<manifest.at("vendor_libraries").size()<<" project-local DSOs ("<<manifest.at("vendor_bytes")
             <<" bytes).\nClean-environment ldd closure verified. Manifest: "
             <<fs::weakly_canonical(config.output)/"runtime-manifest.json"<<'\n';
    return 0;
#else
    throw std::runtime_error("Run this packager on Linux after a successful native build.");
#endif
}
}

int main(int argc,char** argv) {
    try {
        return mainImpl(argc,argv);
    }catch(const std::exception& error) {
        std::cerr<<"Linux packaging failed: "<<error.what()<<'\n';
        return 1;
    }
}
