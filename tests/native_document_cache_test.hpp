#pragma once

#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace penta::test {

struct DocumentLibrary {
    std::filesystem::path binary;
    std::filesystem::file_time_type timestamp;
    std::set<std::string> members;

    bool operator==(const DocumentLibrary&) const = default;
};

struct NativeDocumentCache {
    std::map<std::filesystem::path, DocumentLibrary> libraries;
    std::map<std::filesystem::path, std::filesystem::file_time_type> objects;
    std::vector<std::filesystem::path> standaloneLibraries;
};

inline NativeDocumentCache nativeDocumentCache(const std::filesystem::path& cache) {
    NativeDocumentCache result;
    if (!std::filesystem::is_directory(cache)) return result;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(cache)) {
        if (!entry.is_regular_file()) continue;
        const auto& path=entry.path();
        const auto extension=path.extension();
        if (extension==".o") {
            result.objects.emplace(path,entry.last_write_time());
        } else if (path.filename()=="project-odes.txt") {
            std::ifstream manifest(path,std::ios::binary);
            std::string format,filename,hash;
            if (!std::getline(manifest,format) || !std::getline(manifest,filename) ||
                !std::getline(manifest,hash) || filename=="-") continue;
            DocumentLibrary library;
            library.binary=path.parent_path()/filename;
            library.timestamp=std::filesystem::last_write_time(library.binary);
            for (std::string member;std::getline(manifest,member);)
                if (member.size()==193 && member[128]==' ')
                    library.members.emplace(member.substr(129));
            result.libraries.emplace(path.parent_path(),std::move(library));
        } else if ((extension==".dll" || extension==".so") &&
                   path.parent_path().parent_path().filename()!="project-bundles") {
            result.standaloneLibraries.push_back(path);
        }
    }
    return result;
}

inline std::size_t unchangedNativeObjects(const NativeDocumentCache& before,
                                          const NativeDocumentCache& after) {
    std::size_t count=0;
    for (const auto& [path,time] : before.objects) {
        const auto object=after.objects.find(path);
        if (object!=after.objects.end() && object->second==time) ++count;
    }
    return count;
}

} // namespace penta::test
