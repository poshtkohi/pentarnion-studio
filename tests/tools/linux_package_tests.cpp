#include "package_linux.hpp"

#include <chrono>
#include <iostream>

namespace {
using namespace penta::linux_package;

void check(bool condition,const std::string& detail) {
    if(!condition)throw std::runtime_error("Regression failure: "+detail);
}

void writeText(const fs::path& path,const std::string& content) {
    fs::create_directories(path.parent_path());
    std::ofstream stream(path,std::ios::binary);
    stream<<content;
    stream.close();
    check(static_cast<bool>(stream),"Cannot write fixture "+path.string());
}

void writeElf(const fs::path& path,const std::string& payload="fixture") {
    writeText(path,"\x7f" "ELF"+payload);
}

template<class Operation> void expectError(const std::string& expected,Operation action) {
    try{
        action();
    }catch(const std::exception& error){
        check(std::string(error.what()).find(expected)!=std::string::npos,
              "Expected "+expected+", got "+error.what());
        return;
    }
    check(false,"Expected error "+expected);
}

std::string lddPath(const fs::path& path) {
#if defined(_WIN32)
    return "/"+path.relative_path().generic_string();
#else
    return path.generic_string();
#endif
}

std::string needed(const std::string& name) {
    return " 0x123 (NEEDED) Shared Library: ["+name+"]\n";
}

void dependencyChecks(const fs::path& root) {
    for(const auto* name:{"../sdk/libexample.so","/sdk/libexample.so"}) {
        const Run run=[&](const Arguments& command,const Environment&){
            check(command.front()=="readelf","No ldd call is allowed for path-bearing DT_NEEDED");
            return Reply{0,needed(name)};
        };
        expectError("Path-bearing DT_NEEDED",[&]{dependencies(run,"candidate.so",{});});
    }

    const auto dir=root/"SDK with spaces";
    const auto library=dir/"libexample.so.1";
    const auto loader=dir/"ld-linux.so.2";
    writeElf(library);
    writeElf(loader);
    const Run run=[&](const Arguments& command,const Environment&){
        if(command.front()=="readelf")
            return Reply{0,needed(library.filename().string())+needed(loader.filename().string())};
        const auto report="libexample.so.1 => "+lddPath(library)+" (0x001234)\n"+
                          lddPath(loader)+" (0x005678)\nlinux-vdso.so.1 (0x009999)\n";
        return Reply{0,report};
    };
    const auto resolved=dependencies(run,"candidate.so",{});
    const std::vector<std::pair<std::string,fs::path>> expected{
        {library.filename().string(),fs::canonical(library)},{loader.filename().string(),fs::canonical(loader)}};
    check(resolved==expected,"Mapped and bare dependencies with space paths are retained.");

    const Run unresolved=[](const Arguments& command,const Environment&){
        if(command.front()=="ldd")return Reply{0,"libmissing.so => not found\n"};
        return Reply{};
    };
    expectError("Unresolved dependency",[&]{dependencies(unresolved,"candidate.so",{});});

    const Run missing=[](const Arguments& command,const Environment&){
        if(command.front()=="readelf")return Reply{0,needed("libmissing.so")};
        return Reply{};
    };
    expectError("Missing ldd resolution",[&]{dependencies(missing,"candidate.so",{});});
}

struct Fixture {
    explicit Fixture(const fs::path& parent)
        : source(parent/"source"),build(source/"build/linux-release"),sdk(source/"third-party/linux"),
          vendor(sdk/"lib/libexample.so.1"),system(parent/"host libs/libtestc.so.6"),
          sourceManifest(parent/"source-manifest.json"),output(parent/"package") {
        fs::create_directories(source);
        writeText(build/"CMakeCache.txt","CMAKE_HOME_DIRECTORY:INTERNAL="+fs::canonical(source).generic_string()
                  +"\nPENTA_BUILD_IDE:BOOL=ON\n");
        writeText(sourceManifest,"{\"fixture\": true}");
        writeElf(vendor);
        writeElf(system);
        writeText(sdk/"share/licenses/example/COPYING","example license");
        writeText(source/"third-party/licenses/NOTICE","studio notice");
    }

    Config config() const { return {source,build,output,sourceManifest}; }
    void install(const fs::path& destination) const {
        const auto binary=destination/"bin";
        for(const auto* program:{"penta-check","penta-run","penta-export","pentarnion-studio","penta-extension-host"})
            writeElf(binary/program);
        writeElf(binary/"modules/example.so");
    }

    fs::path source,build,sdk,vendor,system,sourceManifest,output;
};

void manifestAndRelocation(const fs::path& root) {
    Fixture fixture(root);
    fixture.output=fixture.source/"unused-parent"/".."/"package";
    const auto destination=fixture.source/"package";
    const auto externalSdk=root/"external-sdk";
    const auto externalLibrary=externalSdk/"lib64/libQtExample.so.6";
    const auto plugins=externalSdk/"lib/qt6/plugins";
    writeElf(externalLibrary);
    writeElf(plugins/"platforms/libqxcb.so");
    writeElf(plugins/"platforms/libqvnc.so");
    auto config=fixture.config();
    config.sdkPrefixes.push_back(externalSdk);
    config.qtPluginDirectory=plugins;
    std::map<fs::path,std::string> rpaths;
    int cleanChecks=0;
    int discoveryChecks=0;
    const Run run=[&](const Arguments& command,const Environment& environment) -> Reply {
        if(command.front()=="cmake"&&command[1]=="--install") {
            check(fs::path(command[4])==destination,"Install receives normalized output path");
            fixture.install(destination);
        }else if(command.front()=="cmake"&&command[1]=="-E") {
            check(command[2]=="sha256sum"&&fs::is_regular_file(command[3]),"Hash a regular file");
            return {0,std::string(64,'a')+"  "+command[3]+"\n"};
        }else if(command.front()=="patchelf") {
            const fs::path target(command[3]);
            check(inside(target,destination/"bin"),"Only package copies are patched");
            rpaths.emplace(target,command[2]);
        }else if(command.front()=="readelf") {
            const fs::path path(command[2]);
            std::string dynamic=needed("libtestc.so.6");
            if(path.filename()=="penta-run")dynamic+=needed(fixture.vendor.filename().string());
            if(path.filename()=="libqxcb.so")dynamic+=needed(externalLibrary.filename().string());
            if(rpaths.contains(path))dynamic+="0x456 (RUNPATH) Library runpath: ["+rpaths.at(path)+"]\n";
            return {0,std::move(dynamic)};
        }else if(command.front()=="ldd") {
            if(environment.clean) {
                check(!environment.libraryPath,"No override while verifying relocated ELF");
                ++cleanChecks;
            }else{
                check(environment.libraryPath&&environment.libraryPath->find(fs::canonical(fixture.sdk/"lib").make_preferred().string())!=
                      std::string::npos,"Discovery includes local SDK");
                check(environment.libraryPath->find(fs::canonical(externalSdk/"lib64").make_preferred().string())!=
                      std::string::npos,"Discovery includes the explicitly selected SDK");
                ++discoveryChecks;
            }
            std::string text="libtestc.so.6 => "+lddPath(fixture.system)+" (0x1234)\n";
            if(fs::path(command[1]).filename()=="penta-run") {
                const auto resolved=environment.clean?destination/"bin"/fixture.vendor.filename():fixture.vendor;
                text+="libexample.so.1 => "+lddPath(resolved)+" (0x5678)\n";
            }
            if(fs::path(command[1]).filename()=="libqxcb.so") {
                const auto resolved=environment.clean?destination/"bin"/externalLibrary.filename():externalLibrary;
                text+="libQtExample.so.6 => "+lddPath(resolved)+" (0x6789)\n";
            }
            return {0,std::move(text)};
        }else{
            throw std::runtime_error("Unexpected fixture command: "+command.front());
        }
        return {};
    };

    const auto original=read(fixture.vendor);
    const auto manifest=package(config,{run,{{"machine","fixture"}}});
    check(cleanChecks==9&&discoveryChecks==9&&rpaths.size()==9,"All ELFs discovered, patched and verified");
    check(rpaths.at(destination/"bin/modules/example.so")=="$ORIGIN:$ORIGIN/..","Module-origin RPATH");
    check(rpaths.at(destination/"bin/penta-run")=="$ORIGIN","Main executable-origin RPATH");
    check(rpaths.at(destination/"bin/plugins/platforms/libqxcb.so")=="$ORIGIN:$ORIGIN/../..","Qt plugin-origin RPATH");
    check(read(destination/"bin/qt.conf")=="[Paths]\nPrefix = .\nPlugins = plugins\n","Qt plugin lookup is relative");
    check(!fs::exists(destination/"bin/plugins/platforms/libqvnc.so"),"Unneeded platform plugins are left out");
    check(read(fixture.vendor)==original,"Source SDK remains byte-identical");
    check(read(destination/"share/licenses/local-sdks/linux/example/COPYING")=="example license","SDK license");
    check(read(destination/"share/licenses/local-sdks/studio-third-party/NOTICE")=="studio notice","Studio notices");
    check(Json::parse(read(destination/"runtime-manifest.json"))==manifest,"Roundtrip packager manifest");
    check(manifest["format"]=="PentarnionLinuxRuntimePackage-v1"&&manifest["vendor_bytes"]==original.size()+fs::file_size(externalLibrary)&&
          manifest["bundled_qt_plugins"]==true&&
          manifest["vendor_libraries"]["libexample.so.1"]["source"]=="third-party/linux/lib/libexample.so.1"&&
          manifest["vendor_libraries"]["libQtExample.so.6"]["source"]=="external-sdk/lib64/libQtExample.so.6"&&
          manifest["system_dependencies"]["libtestc.so.6"]==fs::canonical(fixture.system).string()&&
          manifest["installed_elf_sha256"].size()==9&&manifest["source_manifest_sha256"]==std::string(64,'a'),
          "Manifest format, hashes, relative paths, and external prerequisites");
    expectError("already exists",[&]{package(fixture.config(),{run,{}});});
}

void managedOpenBlasPrecedence(const fs::path& root) {
    Fixture fixture(root);
    const auto cache=fixture.build/"CMakeCache.txt";
    writeText(cache,read(cache)+"PENTA_OPENBLAS_OPENMP_LP64:INTERNAL=1\n");
    const std::string soname="libopenblas.so.0";
    const auto selectedDirectory=fixture.sdk/"openblas-openmp/lib";
    const auto alternateSdk=root/"qt-sdk";
    const auto alternateLibrary=alternateSdk/"lib"/soname;
#if defined(_WIN32)
    const auto selectedLibrary=selectedDirectory/soname;
#else
    const auto selectedLibrary=selectedDirectory/"libopenblas.so.0.3";
#endif
    writeElf(selectedLibrary,"OpenMP provider");
    writeElf(alternateLibrary,"pthread provider with the same SONAME");
#if !defined(_WIN32)
    fs::create_symlink(selectedLibrary.filename(),selectedDirectory/soname);
#endif
    auto config=fixture.config();
    config.sdkPrefixes.push_back(alternateSdk);
    const auto binary=fixture.output/"bin";
    const auto packagedLibrary=binary/selectedLibrary.filename();
    const std::string selectedHash(64,'b'),alternateHash(64,'c');
    const auto selectedSearch=fs::canonical(selectedDirectory).make_preferred().string();
    const auto alternateSearch=fs::canonical(alternateLibrary.parent_path()).make_preferred().string();
    const Run run=[&](const Arguments& command,const Environment& environment) -> Reply {
        if(command.front()=="cmake"&&command[1]=="--install") {
            fixture.install(fixture.output);
        }else if(command.front()=="cmake"&&command[1]=="-E") {
            const auto path=fs::path(command[3]);
            const auto hash=path==selectedLibrary||path==packagedLibrary?selectedHash:
                path==alternateLibrary?alternateHash:std::string(64,'a');
            return {0,hash+"  "+path.string()+"\n"};
        }else if(command.front()=="readelf") {
            if(fs::path(command[2]).filename()=="penta-run")return {0,needed(soname)};
        }else if(command.front()=="ldd") {
            if(fs::path(command[1]).filename()!="penta-run")return {};
            if(environment.clean)
                return {0,soname+" => "+lddPath(binary/soname)+" (0x1234)\n"};
            check(environment.libraryPath.has_value(),"Discover both SDKs in the loader path");
            const auto first=environment.libraryPath->find(selectedSearch);
            const auto second=environment.libraryPath->find(alternateSearch);
            check(first!=std::string::npos&&second!=std::string::npos,"Both providers are discoverable");
            const auto provider=first<second?selectedDirectory/soname:alternateLibrary;
            return {0,soname+" => "+lddPath(provider)+" (0x1234)\n"};
        }else{
            check(command.front()=="patchelf","Unexpected packager command");
        }
        return {};
    };
    const auto manifest=package(config,{run,{{"machine","fixture"}}});
    const auto& vendors=manifest.at("vendor_libraries");
    check(vendors.size()==1&&vendors.at(selectedLibrary.filename().string()).at("sha256_original")==selectedHash,
          "Package records only the configured OpenMP provider");
    check(read(packagedLibrary)==read(selectedLibrary)&&read(packagedLibrary)!=read(alternateLibrary),
          "The packaged OpenBLAS bytes belong to the OpenMP provider");
    check(fs::canonical(binary/soname)==fs::canonical(packagedLibrary),"The SONAME resolves to the packaged OpenMP provider");
#if !defined(_WIN32)
    check(fs::read_symlink(binary/soname)==selectedLibrary.filename(),"The packaged SONAME alias is relative");
#endif
}

void protectedPaths(const fs::path& root) {
    Fixture fixture(root);
    const Run forbidden=[](const Arguments&,const Environment&) -> Reply {
        throw std::runtime_error("Unexpected process before checking output protections.");
    };

    fixture.output=fixture.sdk/"package";
    expectError("source SDK/third-party",[&]{package(fixture.config(),{forbidden,{}});});
    check(!fs::exists(fixture.output),"Do not create package in SDK");
    fixture.output=fixture.source;
    expectError("already exists",[&]{package(fixture.config(),{forbidden,{}});});
    auto config=fixture.config();
    const auto externalSdk=root/"external-sdk";
    fs::create_directories(externalSdk/"lib");
    config.sdkPrefixes.push_back(externalSdk);
    config.output=externalSdk/"package";
    expectError("SDK prefix must be separate",[&]{package(config,{forbidden,{}});});
    config.output=root/"package";
    config.qtPluginDirectory=root/"unrelated-plugins";
    fs::create_directories(config.qtPluginDirectory);
    expectError("under a selected SDK prefix",[&]{package(config,{forbidden,{}});});

    fixture.output=root/"empty-install";
    const Run empty=[&](const Arguments& command,const Environment&){
        check(command.front()=="cmake"&&command[1]=="--install","An empty install never runs ELF tools");
        fs::create_directories(fixture.output/"bin");
        return Reply{};
    };
    expectError("Expected installed executable",[&]{package(fixture.config(),{empty,{}});});
    check(!fs::exists(fixture.output/"runtime-manifest.json"),"Empty install emits no manifest");
}

void symlinkChecks(const fs::path& root) {
#if !defined(_WIN32)
    Fixture fixture(root);
    const auto external=fixture.build/"external-run";
    writeElf(external);
    const auto original=read(external);
    const Run externalLink=[&](const Arguments&,const Environment&){
        fs::create_directory(fixture.output/"bin");
        fs::create_symlink(external,fixture.output/"bin/penta-run");
        return Reply{};
    };
    expectError("symlink escapes",[&]{package(fixture.config(),{externalLink,{}});});
    check(read(external)==original,"Reject an external installed alias before patching.");

    fixture.output=root/"absolute-alias";
    const Run absoluteAlias=[&](const Arguments&,const Environment&){
        fixture.install(fixture.output);
        fs::create_symlink(fixture.output/"bin/penta-run",fixture.output/"bin/penta-run-alias");
        return Reply{};
    };
    expectError("Absolute installed runtime symlink",[&]{package(fixture.config(),{absoluteAlias,{}});});

    fixture.output=root/"dangling-output";
    const auto absent=root/"absent-output";
    fs::create_directory_symlink(absent,fixture.output);
    const Run forbidden=[](const Arguments&,const Environment&) -> Reply{
        throw std::runtime_error("Install ran for an existing output alias");
    };
    expectError("already exists",[&]{package(fixture.config(),{forbidden,{}});});
    check(!fs::exists(absent),"Do not follow dangling output alias");

    fixture.output=root/"relative-alias";
    const Run relativeAlias=[&](const Arguments& command,const Environment&){
        if(command.front()=="cmake"&&command[1]=="--install") {
            fixture.install(fixture.output);
            fs::create_symlink("penta-run",fixture.output/"bin/penta-run-alias");
        }else if(command.front()=="cmake"&&command[1]=="-E"){
            return Reply{0,std::string(64,'b')+"  "+command[3]};
        }
        return Reply{};
    };
    const auto manifest=package(fixture.config(),{relativeAlias,{}});
    check(manifest["installed_elf_sha256"].size()==6,"Internal alias does not duplicate ELF");
    check(fs::read_symlink(fixture.output/"bin/penta-run-alias")=="penta-run","Keep internal aliases relative");
#else
    (void)root;
#endif
}
}

int main() {
    try{
        const auto parent=fs::canonical(fs::temp_directory_path());
        const auto stamp=std::chrono::high_resolution_clock::now().time_since_epoch().count();
        const auto root=parent/("penta-linux-packager-test-"+std::to_string(stamp));
        check(fs::create_directory(root),"Create dedicated fixture directory");
        const auto cleanup=[&] {
            const auto resolved=fs::canonical(root);
            if(resolved.parent_path()==parent&&resolved.filename().string().starts_with("penta-linux-packager-test-"))
                fs::remove_all(resolved);
        };
        try{
            dependencyChecks(root/"dependency");
            manifestAndRelocation(root/"manifest");
            managedOpenBlasPrecedence(root/"openblas");
            protectedPaths(root/"protected");
            symlinkChecks(root/"symlink");
        }catch(...){
            cleanup();
            throw;
        }
        cleanup();
        std::cout<<"Linux packaging contracts passed.\n";
        return 0;
    }catch(const std::exception& error){
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
