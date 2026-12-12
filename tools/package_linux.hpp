#pragma once

#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace penta::linux_package {
namespace fs=std::filesystem;
using Json=nlohmann::ordered_json;
using Arguments=std::vector<std::string>;

struct Environment {
    std::optional<std::string> libraryPath;
    bool clean=false;
};
struct Reply { int status=0; std::string output; };
using Run=std::function<Reply(const Arguments&,const Environment&)>;
struct Config {
    fs::path source,build,output,sourceManifest;
    std::vector<fs::path> sdkPrefixes{};
    fs::path qtPluginDirectory{};
};
struct Host { Run run; Json description; };

inline void require(bool good,const std::string& message) {
    if(!good)throw std::runtime_error(message);
}

inline std::string read(const fs::path& path) {
    std::ifstream stream(path,std::ios::binary);
    require(stream.is_open(),"Cannot read "+path.string());
    std::ostringstream output;
    output<<stream.rdbuf();
    require(!stream.bad(),"Cannot read full file "+path.string());
    return output.str();
}

inline std::vector<std::string> lines(const std::string& text) {
    std::istringstream input(text);
    std::vector<std::string> result;
    for(std::string line;std::getline(input,line);) {
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        result.push_back(std::move(line));
    }
    return result;
}

inline bool inside(const fs::path& path,const fs::path& directory) {
    const auto [pathEnd,directoryEnd]=std::mismatch(path.begin(),path.end(),directory.begin(),directory.end());
    (void)pathEnd;
    return directoryEnd==directory.end();
}

inline bool elf(const fs::path& path) {
    if(!fs::is_regular_file(path))return false;
    std::ifstream stream(path,std::ios::binary);
    std::array<char,4> magic{};
    return static_cast<bool>(stream.read(magic.data(),4))&&magic==std::array<char,4>{'\x7f','E','L','F'};
}

inline std::string checked(const Run& run,const Arguments& arguments,const Environment& environment={}) {
    const auto result=run(arguments,environment);
    require(result.status==0,"Command failed: "+arguments.front()+"\n"+result.output);
    return result.output;
}

inline std::string sha(const Run& run,const fs::path& path) {
    const auto result=checked(run,{"cmake","-E","sha256sum",path.string()});
    static const std::regex prefix("^([a-fA-F0-9]{64})[ \t]");
    std::smatch match;
    require(std::regex_search(result,match,prefix),"Cannot hash "+path.string());
    return match[1].str();
}

inline auto matches(const std::string& text,const std::regex& pattern) {
    std::vector<std::string> output;
    for(auto i=std::sregex_iterator(text.begin(),text.end(),pattern);i!=std::sregex_iterator();++i)
        output.push_back((*i)[1].str());
    return output;
}

inline std::vector<std::pair<std::string,fs::path>> dependencies(const Run& run,const fs::path& path,
                                                               const Environment& environment) {
    static const std::regex neededPattern(R"(\(NEEDED\).*?\[([^\]]*)\])");
    const auto needed=matches(checked(run,{"readelf","-d",path.string()}),neededPattern);
    for(const auto& name:needed)
        require(name.find('/')==std::string::npos,"Path-bearing DT_NEEDED cannot be relocated safely: "+path.string());
    const auto linked=run({"ldd",path.string()},environment);
    require(linked.output.find("not found")==std::string::npos,"Unresolved dependency for "+path.string()+":\n"+linked.output);
    require(linked.status==0||linked.output.find("statically linked")!=std::string::npos,
        "Cannot inspect ELF dependencies of "+path.string()+":\n"+linked.output);

    static const std::regex mapped(R"(^\s*(\S+)\s+=>\s+(/.+?)\s+\(0x[0-9a-fA-F]+\)\s*$)");
    static const std::regex bare(R"(^\s*(/.+?)\s+\(0x[0-9a-fA-F]+\)\s*$)");
    std::vector<std::pair<std::string,fs::path>> output;
    std::set<std::string> seen;
    for(const auto& line:lines(linked.output)) {
        std::smatch match;
        if(std::regex_match(line,match,mapped)) {
            const auto name=match[1].str();
            output.emplace_back(name,fs::canonical(match[2].str()));
            seen.insert(name);
        }else if(std::regex_match(line,match,bare)) {
            const fs::path link(match[1].str());
            seen.insert(link.filename().string());
            auto resolved=fs::canonical(link);
            const auto name=resolved.filename().string();
            output.emplace_back(name,std::move(resolved));
            seen.insert(name);
        }
    }
    for(const auto& name:needed)
        require(seen.contains(name),"Missing ldd resolution for DT_NEEDED "+name+" in "+path.string());
    return output;
}

inline std::vector<fs::path> installedElfs(const fs::path& binary) {
    std::vector<fs::path> result;
    for(const auto& entry:fs::recursive_directory_iterator(binary))
        if(!entry.is_symlink()&&elf(entry.path()))result.push_back(entry.path());
    std::sort(result.begin(),result.end());
    return result;
}

inline bool safeAlias(const std::string& name) {
    static const std::regex pattern("[A-Za-z0-9_+.\\-]+");
    return name!="."&&name!=".."&&std::regex_match(name,pattern);
}

inline void copyLicenses(const fs::path& source,const fs::path& destination) {
    if(!fs::is_directory(source))return;
    const auto normalized=fs::canonical(source);
    for(const auto& entry:fs::recursive_directory_iterator(source))
        if(entry.is_symlink())
            require(fs::is_regular_file(entry.path())&&inside(fs::canonical(entry.path()),normalized),
                    "Local SDK license symlink escapes the notice tree: "+entry.path().string());
    require(!fs::exists(destination),"An installed notice directory conflicts with "+destination.string());
    fs::create_directories(destination.parent_path());
    fs::copy(source,destination,fs::copy_options::recursive);
}

inline void installQtPlugins(const fs::path& source,const fs::path& binary) {
    const auto target=binary/"plugins";
    const auto config=binary/"qt.conf";
    require(!fs::exists(target)&&!fs::is_symlink(target)&&
            !fs::exists(config)&&!fs::is_symlink(config),
            "Installed Qt plugin directory or qt.conf already exists.");
    require(elf(source/"platforms/libqxcb.so"),"Qt SDK has no XCB platform plugin.");
    for(const auto* group:{"platforms","xcbglintegrations","platforminputcontexts",
                           "imageformats","iconengines","printsupport","tls"}) {
        const auto dir=source/group;
        if(!fs::is_directory(dir))continue;
        require(inside(fs::canonical(dir),source),"Qt plugin directory escapes the selected SDK: "+dir.string());
        for(const auto& file:fs::directory_iterator(dir)) {
            const auto name=file.path().filename();
            if(name.extension()!=".so")continue;
            if(std::string_view(group)=="platforms"&&name!="libqxcb.so"&&
               name!="libqoffscreen.so"&&name!="libqminimal.so")continue;
            const auto plugin=fs::canonical(file.path());
            require(inside(plugin,source)&&elf(plugin),"Invalid Qt plugin: "+file.path().string());
            const auto destination=target/group/name;
            fs::create_directories(destination.parent_path());
            fs::copy_file(plugin,destination);
        }
    }
    std::ofstream output(config,std::ios::binary);
    output<<"[Paths]\nPrefix = .\nPlugins = plugins\n";
    output.close();
    require(static_cast<bool>(output),"Cannot write an installed Qt plugin configuration.");
}

inline std::string packageRunpath(const fs::path& file,const fs::path& binary) {
    if(file.parent_path()==binary)return "$ORIGIN";
    return "$ORIGIN:$ORIGIN/"+binary.lexically_relative(file.parent_path()).generic_string();
}

inline Json package(const Config& config,const Host& host) {
    constexpr std::size_t maxElfs=512;
    constexpr std::uintmax_t maxVendorBytes=4ULL*1024*1024*1024;
    const auto& run=host.run;
    const auto root=fs::canonical(config.source),build=fs::canonical(config.build);
    const auto cache=build/"CMakeCache.txt";
    const auto cacheLines=lines(read(cache));
    const auto cached=[&](const std::string& name){return std::find(cacheLines.begin(),cacheLines.end(),name)!=cacheLines.end();};
    require(cached("CMAKE_HOME_DIRECTORY:INTERNAL="+root.generic_string()),"Build cache belongs to a different source checkout.");

    const auto destination=fs::weakly_canonical(fs::absolute(config.output));
    require(!fs::exists(config.output)&&!fs::is_symlink(config.output)&&!fs::exists(destination)&&
            !fs::is_symlink(destination),"Output directory already exists; choose a fresh location.");
    require(!inside(root,destination)&&!inside(build,destination),"Output must not contain the source or build directory.");
    const auto sdk=fs::weakly_canonical(root/"third-party");
    require(!inside(destination,sdk),"Package output must not be placed inside a source SDK/third-party tree.");

    std::vector<fs::path> prefixes;
    const auto addPrefix=[&](const fs::path& source,bool explicitPrefix=false){
        if(!fs::is_directory(source)) {
            require(!explicitPrefix,"SDK prefix is not a directory: "+source.string());
            return;
        }
        const auto path=fs::canonical(source);
        if(explicitPrefix) {
            require(!path.relative_path().empty()&&path!="/usr"&&path!="/usr/lib"&&path!="/usr/lib64",
                    "Choose a dedicated SDK prefix outside system library directories.");
            require(fs::is_directory(path/"lib")||fs::is_directory(path/"lib64"),
                    "SDK prefix has no lib or lib64 directory: "+path.string());
        } else {
            require(inside(path,sdk),"Only project-local SDK prefixes are bundled automatically.");
        }
        require(!inside(destination,path)&&!inside(path,destination),
                "Package output and SDK prefix must be separate: "+path.string());
        if(std::find(prefixes.begin(),prefixes.end(),path)==prefixes.end())prefixes.push_back(path);
    };
    const auto openblasPrefix=sdk/"linux/openblas-openmp";
    const bool managedOpenBlas=cached("PENTA_OPENBLAS_OPENMP_LP64:INTERNAL=1");
    fs::path openblasLibrary;
    if(managedOpenBlas) {
        const auto library=openblasPrefix/"lib/libopenblas.so.0";
        require(fs::is_regular_file(library),"The configured OpenMP OpenBLAS SDK is missing: "+library.string());
        addPrefix(openblasPrefix);
        openblasLibrary=fs::canonical(library);
        require(inside(openblasLibrary,fs::canonical(openblasPrefix)),
                "The configured OpenMP OpenBLAS library escapes its SDK prefix.");
    }
    addPrefix(sdk/"linux");
    addPrefix(sdk/"petsc-linux-install");
    const std::string key="PENTA_PETSC_LINUX_SDK:PATH=";
    for(const auto& line:cacheLines)
        if(line.starts_with(key))addPrefix(line.substr(key.size()));
    for(const auto& prefix:config.sdkPrefixes)addPrefix(prefix,true);
    const auto containingPrefix=[&](const fs::path& path) {
        return std::find_if(prefixes.begin(),prefixes.end(),[&](const auto& prefix){return inside(path,prefix);});
    };
    const auto isSdkFile=[&](const fs::path& path){return inside(path,sdk)||containingPrefix(path)!=prefixes.end();};
    fs::path qtPluginDirectory;
    if(!config.qtPluginDirectory.empty()) {
        require(cached("PENTA_BUILD_IDE:BOOL=ON"),"Qt plugins require a desktop build.");
        require(fs::is_directory(config.qtPluginDirectory),"Qt plugin directory does not exist.");
        qtPluginDirectory=fs::canonical(config.qtPluginDirectory);
        require(containingPrefix(qtPluginDirectory)!=prefixes.end(),"Qt plugin directory must be under a selected SDK prefix.");
    }

    require(fs::create_directories(destination),"Output directory was created by another process.");
    checked(run,{"cmake","--install",build.string(),"--prefix",destination.string()});
    const auto binary=destination/"bin",modules=binary/"modules";
    require(fs::is_directory(binary)&&!fs::is_symlink(binary),"CMake install produced no owned bin directory.");
    for(const auto& entry:fs::recursive_directory_iterator(binary))
        if(entry.is_symlink()) {
            require(inside(fs::canonical(entry.path()),binary),"Installed runtime symlink escapes the verified bin tree: "+entry.path().string());
            require(!fs::read_symlink(entry.path()).is_absolute(),
                "Absolute installed runtime symlink cannot survive relocation: "+entry.path().string());
        }
    std::vector<std::string> expected{"penta-check","penta-run","penta-export","penta-extension-host"};
    if(cached("PENTA_BUILD_IDE:BOOL=ON"))expected.push_back("pentarnion-studio");
    if(cached("PENTA_BUILD_INTERACTIVE_CONTROLS_ANIMATION:BOOL=ON"))
        expected.push_back("modules/libpenta_interactive_controls_animation.so");
    for(const auto& name:expected)
        require(elf(binary/name),"Expected installed executable is missing/non-ELF: "+name);
    if(!qtPluginDirectory.empty())installQtPlugins(qtPluginDirectory,binary);

    std::string libraryPath=binary.string()+":"+modules.string();
    for(const auto& prefix:prefixes)
        for(const auto& sub:{"lib","lib64"})
            if(fs::is_directory(prefix/sub))libraryPath+=":"+(prefix/sub).string();
    const auto initial=installedElfs(binary);
    require(!initial.empty(),"Installed package contains no verifiable ELF runtime.");
    std::deque<fs::path> queue(initial.begin(),initial.end());
    std::set<fs::path> visited;
    auto copied=Json::object(),system=Json::object();
    bool bundledOpenBlas=false;
    std::uintmax_t totalBytes=0;
    while(!queue.empty()) {
        const auto path=fs::canonical(queue.front());
        queue.pop_front();
        if(!visited.insert(path).second)continue;
        require(visited.size()<=maxElfs,"Dependency closure exceeds the 512 ELF allowance.");
        for(const auto& [soname,source]:dependencies(run,path,{libraryPath,false})) {
            if(inside(source,destination))continue;
            if(managedOpenBlas&&soname.starts_with("libopenblas")) {
                require(soname=="libopenblas.so.0"&&source==openblasLibrary,
                        "Unexpected OpenBLAS dependency in the runtime closure: "+source.string());
                bundledOpenBlas=true;
            }
            if(!isSdkFile(source)){
                system[soname]=source.string();
                continue;
            }
            require(safeAlias(soname)&&elf(source),"Invalid/non-ELF project-local DSO dependency.");
            const auto basename=source.filename().string();
            const auto target=binary/basename;
            const auto original=sha(run,source);
            if(fs::exists(target)||fs::is_symlink(target)) {
                require(!fs::is_symlink(target)&&sha(run,target)==original,"Colliding DSO basename: "+basename);
            }else{
                const auto size=fs::file_size(source);
                require(size<=maxVendorBytes-totalBytes,"Vendor dependency closure exceeds 4 GiB.");
                totalBytes+=size;
                fs::copy_file(source,target);
                const auto prefix=containingPrefix(source);
                const auto origin=inside(source,root)?source.lexically_relative(root):
                    prefix->filename()/source.lexically_relative(*prefix);
                copied[basename]={{"source",origin.generic_string()},
                                  {"sha256_original",original},{"bytes",size}};
                queue.push_back(target);
            }
            std::set<std::string> aliases{soname};
            for(const auto& sibling:fs::directory_iterator(source.parent_path())) {
                auto name=sibling.path().filename().string();
                if(sibling.is_symlink()&&name.find(".so")!=std::string::npos&&fs::exists(sibling.path())&&
                   fs::canonical(sibling.path())==source)
                    aliases.insert(std::move(name));
            }
            for(const auto& alias:aliases) {
                require(safeAlias(alias),"Invalid SONAME alias: "+alias);
                const auto link=binary/alias;
                if(link==target)continue;
                if(fs::exists(link)||fs::is_symlink(link))
                    require(fs::canonical(link)==target,"Conflicting SONAME alias: "+alias);
                else fs::create_symlink(target.filename(),link);
            }
        }
    }

    const auto final=installedElfs(binary);
    for(const auto& path:final)
        checked(run,{"patchelf","--set-rpath",packageRunpath(path,binary),path.string()});
    static const std::regex rpathPattern(R"(\((?:RPATH|RUNPATH)\).*?\[([^\]]*)\])");
    for(const auto& path:final) {
        const auto dynamic=checked(run,{"readelf","-d",path.string()},{std::nullopt,true});
        for(const auto& paths:matches(dynamic,rpathPattern))
            require(paths==packageRunpath(path,binary),"Unexpected package runtime path in "+path.string());
        for(const auto& [soname,resolved]:dependencies(run,path,{std::nullopt,true}))
            require(!isSdkFile(resolved),"Package still resolves SDK dependency: "+soname);
    }

    require(!managedOpenBlas||bundledOpenBlas,"The runtime package did not bundle the configured OpenMP OpenBLAS library.");
    const auto notices=destination/"share/licenses/local-sdks";
    require(inside(fs::weakly_canonical(notices),destination),"Installed license directory escapes the package.");
    for(const auto& prefix:prefixes)copyLicenses(prefix/"share/licenses",notices/prefix.filename());
    copyLicenses(sdk/"licenses",notices/"studio-third-party");
    auto installedHashes=Json::object();
    for(const auto& path:final)installedHashes[path.lexically_relative(destination).generic_string()]=sha(run,path);
    Json manifest={{"format","PentarnionLinuxRuntimePackage-v1"},
        {"scope","Selected SDK shared libraries bundled; system runtime ABI remains required."},
        {"packaging_host",host.description},
        {"declared_prerequisites","Compatible system runtime and display ABI; system SONAMEs are listed below."},
        {"bundled_qt_plugins",!qtPluginDirectory.empty()},
        {"build_cache_sha256",sha(run,cache)},{"source_manifest_sha256",config.sourceManifest.empty()?
            Json(nullptr):Json(sha(run,fs::canonical(config.sourceManifest)))},{"vendor_bytes",totalBytes},
        {"vendor_libraries",std::move(copied)},{"system_dependencies",std::move(system)},
        {"installed_elf_sha256",std::move(installedHashes)}};
    std::ofstream output(destination/"runtime-manifest.json",std::ios::binary);
    output<<manifest.dump(2)<<'\n';
    output.close();
    require(static_cast<bool>(output),"Cannot write the verified package runtime manifest.");
    return manifest;
}
}
