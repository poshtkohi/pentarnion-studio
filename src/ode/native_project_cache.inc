// Held under a cross-process project lock while replacing membership or linking.
// Published module filenames are immutable so old PreparedModels keep their code.
constexpr std::string_view projectManifestName = "project-odes.txt";
constexpr std::string_view projectManifestFormat = "PENTA_NATIVE_PROJECT_ODES_3";
constexpr std::string_view legacyProjectManifestFormat = "PENTA_NATIVE_PROJECT_ODES_2";
using ProjectSlots = std::map<std::string, std::string>;
using ProjectKeys = std::set<std::string>;
using RequestedModels = std::vector<std::pair<std::string_view, const Generated*>>;

struct ProjectState {
    std::string filename;
    std::string libraryHash;
    ProjectSlots slots;
    std::map<std::string, std::string> sourceRevisions;
};

struct ProjectUpdate {
    std::map<std::string, bool> hits;
    std::unique_ptr<Model> loaded;
};

bool isHash(std::string_view value) {
    return value.size() == 64 && value.find_first_not_of("0123456789abcdef") == std::string::npos;
}

bool isProjectModule(std::string_view name, std::string_view extension) {
    return name.starts_with("module-") && name.ends_with(extension) &&
        name.size() == 7 + 32 + extension.size() &&
        name.substr(7, 32).find_first_not_of("0123456789abcdef") == std::string::npos;
}

std::optional<ProjectState> readProjectState(const std::filesystem::path& directory, std::string_view extension) {
    const auto manifest = directory / projectManifestName;
    std::error_code error;
    if (std::filesystem::file_size(manifest, error) > 16 * 1024 * 1024 || error) return {};
    std::ifstream stream(manifest, std::ios::binary);
    ProjectState state;
    std::string line;
    if (!std::getline(stream, line) || (line != projectManifestFormat && line != legacyProjectManifestFormat) ||
        !std::getline(stream, state.filename) || !std::getline(stream, state.libraryHash)) return {};
    if (state.filename == "-" && state.libraryHash == "-") {
        if (std::getline(stream, line)) return {};
        state.filename.clear();
        state.libraryHash.clear();
        return state;
    }
    if (!isProjectModule(state.filename, extension) || !isHash(state.libraryHash)) return {};
    while (std::getline(stream, line)) {
        const std::string_view field(line);
        if (field.starts_with('@')) {
            if (field.size() != 130 || field[65] != ' ' || !isHash(field.substr(1, 64)) ||
                !isHash(field.substr(66)) ||
                !state.sourceRevisions.emplace(line.substr(1, 64), line.substr(66)).second) return {};
            continue;
        }
        if (line.size() != 193 || line[128] != ' ' || !isHash(field.substr(0, 64)) ||
            !isHash(field.substr(64, 64)) || !isHash(field.substr(129)) ||
            !state.slots.emplace(line.substr(0, 128), line.substr(129)).second) return {};
    }
    return stream.eof() && !stream.bad() && !state.slots.empty() ?
        std::optional<ProjectState>(std::move(state)) : std::nullopt;
}

void publishProjectState(const std::filesystem::path& directory, const ProjectState& state) {
    std::string contents(projectManifestFormat);
    contents += "\n";
    if (state.slots.empty()) contents += "-\n-\n";
    else {
        contents += state.filename + "\n" + state.libraryHash + "\n";
        for (const auto& [owner, revision] : state.sourceRevisions) contents += "@" + owner + " " + revision + "\n";
        for (const auto& [slot, key] : state.slots) contents += slot + " " + key + "\n";
    }
    writeAtomic(directory / projectManifestName, contents);
}

void removeRetiredLibrary(const std::filesystem::path& binary) noexcept {
    try {
        // Once published, a module's filename is never reused. A retired
        // file cannot later become active, even if sources revert to it.
        const auto directory = binary.parent_path();
        // Avoid opening a manifest concurrently with replacement on Windows.
        // Use a nonblocking lock because a failed update can release a model
        // while its own thread still holds the project lock.
        const auto lock = directory / "project.lock";
#ifdef _WIN32
        const Handle cleanup(CreateFileW(lock.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
        if (cleanup.h == INVALID_HANDLE_VALUE) return;
#else
        struct CleanupLock {
            int file;
            ~CleanupLock() { if (file >= 0) close(file); }
        } cleanup{open(lock.c_str(), O_RDWR)};
        if (cleanup.file < 0 || flock(cleanup.file, LOCK_EX | LOCK_NB) != 0) return;
#endif
        const auto state = readProjectState(directory, binary.extension().string());
        if (!state || state->filename == binary.filename()) return;
        std::error_code error;
        std::filesystem::remove(binary, error);
    } catch (...) {}
}

void sweepProjectModules(const std::filesystem::path& directory, const ProjectState& active,
    const std::string& extension) noexcept {
    try {
        // The caller holds the project lock, including across LoadLibrary.
        // Windows leaves binaries with outstanding loader references alone.
        std::error_code error;
        std::filesystem::directory_iterator entry(directory, error), end;
        for (; !error && entry != end; entry.increment(error)) {
            const auto name = entry->path().filename().string();
            if (name == active.filename || !isProjectModule(name, extension)) continue;
            std::error_code typeError;
            if (!entry->is_regular_file(typeError)) continue;
            std::error_code ignored;
            std::filesystem::remove(entry->path(), ignored);
        }
    } catch (...) {}
}

std::filesystem::path projectCacheDirectory(const NativeOptions& options, bool create = true) {
    const auto hash = sha256(canonicalProjectPath(options.projectLibrary->identity));
    const auto directory = nativeCacheRoot(options, create) / "project-bundles" / hash.substr(0, 32);
    std::error_code error;
    if (create) std::filesystem::create_directories(directory / "objects", error);
    if (error) throw OdeError("O1002", "Cannot create the native ODE project cache: " + error.message());
    return directory;
}

// The former project-scoped linker compiled these same ODE objects. A document
// can import a verified object from that cache on its first link after upgrading.
std::filesystem::path legacyProjectObjects(const NativeOptions& options) {
    const auto& source = options.projectLibrary->identity;
    auto extension = source.extension().generic_u8string();
    for (auto& c : extension) if (c >= u8'A' && c <= u8'Z') c += u8'a' - u8'A';
    if (extension != u8".p" && extension != u8".pw") return {};
    for (auto folder = source.parent_path(); !folder.empty(); folder = folder.parent_path()) {
        const auto manifest = folder/"project.pprj";
        std::error_code error;
        if (std::filesystem::is_regular_file(std::filesystem::symlink_status(manifest,error))) {
            const auto hash = sha256(canonicalProjectPath(manifest));
            const auto objects = folder/".penta-cache"/"odes"/"project-bundles"/hash.substr(0,32)/"objects";
            if (std::filesystem::is_directory(objects,error)) return objects;
            return {};
        }
        if (folder.parent_path() == folder) break;
    }
    return {};
}

std::string sourceGroup(std::string_view identity) {
    return sha256("source:" + std::string(identity));
}

std::string projectSlotKey(std::string_view slot, const std::string& modelKey, std::string_view owner = {}) {
    static const auto unowned = sha256("unowned");
    if (!owner.empty()) {
        const auto group = sourceGroup(owner);
        return group + (slot.empty() ? sha256("anonymous:" + modelKey) : sha256("definition:" + std::string(slot)));
    }
    if (slot.empty()) return unowned + sha256("anonymous:" + modelKey);
    std::string group = unowned;
    const auto delimiter = slot.find(':');
    if (delimiter != std::string_view::npos) {
        // projectOdeSlot uses a length prefix because source paths can contain
        // both ':' and '#'. A plain explicit slot has no source ownership.
        std::size_t length = 0;
        const auto size = std::from_chars(slot.data(), slot.data() + delimiter, length);
        const auto origin = slot.substr(delimiter + 1);
        if (size.ec == std::errc{} && size.ptr == slot.data() + delimiter &&
            length < origin.size() && origin[length] == ':')
            group = sourceGroup(origin.substr(0, length));
    }
    return group + sha256("definition:" + std::string(slot));
}

ProjectKeys projectKeys(const ProjectSlots& slots) {
    ProjectKeys keys;
    for (const auto& entry : slots) keys.insert(entry.second);
    return keys;
}


constexpr std::array<std::string_view, 4> projectExports{
    "penta_model_abi", "penta_model_coordinates", "penta_model_parameters", "penta_model_evaluate"};

std::string projectObjectSource(const Generated& generated, const std::string& key) {
    // Universal callbacks give different traits the same numeric tag within
    // their own translation unit. Keep their support and global helpers
    // isolated, including weak template instantiations on Windows and ELF.
    constexpr std::string_view helpersStart = "\nusing namespace penta_generated;\n";
    const auto helpers = generated.source.find(helpersStart);
    if (helpers == std::string::npos)
        throw OdeError("O1002", "Cannot isolate the generated native ODE source.");
    std::string text;
#ifdef PENTA_DISTRIBUTION_BUILD
    // Include the compiled SDK's declarations before isolating the member's
    // local types. Import signatures must retain the SDK's stable namespace.
    // The generated support's repeated includes are guarded by pragma once.
    text += "#include <pentarnion/native_dual.hpp>\n"
            "#include <pentarnion/native_dense.hpp>\n"
            "#include <pentarnion/native_controls.hpp>\n";
    text += "namespace penta_generated_" + key + " { using namespace ::penta_generated; }\n";
#endif
    text += "#define penta_generated penta_generated_" + key + "\n";
    text.append(generated.source, 0, helpers);
    text += "\n";
    if (generated.projectExports.empty()) {
        // Retain the ODE object format so its prebuilt objects remain reusable.
        for (const auto name : {"model", "callback_body", "CallbackHost", "host_charge", "ode_charge"})
            text += "#define " + std::string(name) + " " + projectSymbol(name, key) + "\n";
    }
    for (const auto name : projectExports)
        text += "#define " + std::string(name) + " " + projectSymbol(name, key) + "\n";
    for (const auto name : generated.projectExports)
        text += "#define " + std::string(name) + " " + projectSymbol(name, key) + "\n";
    if (!generated.projectExports.empty()) text += "namespace penta_member_" + key + " {\n";
    text.append(generated.source, helpers, std::string::npos);
    if (!generated.projectExports.empty()) text += "\n}\n";
    return text;
}

bool hasFileHash(const std::filesystem::path& path, const std::string& hash) {
    try { return fileHash(path) == hash; }
    catch (const OdeError&) { return false; }
}

bool copyLegacyProjectObject(const std::filesystem::path& directory,
    const std::filesystem::path& legacy, const std::string& key, const std::string& prefix,
    const std::string& text, const NativeOptions& options) {
    if (legacy.empty()) return false;
    const auto sourceHash = sha256(text);
    const auto metadata = readSmall(legacy/(key+".txt"));
    const auto expected = prefix + sourceHash + "\n";
    if (!metadata.starts_with(expected) || metadata.size() != expected.size()+65 ||
        metadata.back() != '\n') return false;
    const auto objectHash = metadata.substr(expected.size(),64);
    if (!isHash(objectHash)) return false;
    const auto temporary = directory/("reuse"+uniqueSuffix()+".o");
    std::error_code error;
    if (!std::filesystem::copy_file(legacy/(key+".o"),temporary,error)) return false;
    try {
        if (hasFileHash(temporary,objectHash)) {
            checkCancelled(options);
            writeAtomic(directory/(key+".cpp"),text);
            replace(temporary,directory/(key+".o"));
            writeAtomic(directory/(key+".txt"),metadata);
            return true;
        }
    } catch (...) {
        std::filesystem::remove(temporary,error);
        throw;
    }
    std::filesystem::remove(temporary,error);
    return false;
}

bool ensureProjectObject(const std::filesystem::path& directory, const NativeCompiler& compiler,
    const std::string& key, const Generated* generated, const NativeOptions& options,
    const std::filesystem::path& legacy) {
    const auto source = directory / (key + ".cpp");
    const auto object = directory / (key + ".o");
    const auto manifest = directory / (key + ".txt");
    const auto prefix = "PENTA_NATIVE_PROJECT_ODE_OBJECT_1\n" + key + "\n";
    const auto cached = readSmall(manifest);
    const bool validMetadata = cached.size() == prefix.size() + 130 && cached.starts_with(prefix) &&
        cached[prefix.size() + 64] == '\n' && cached.back() == '\n';
    const auto sourceHash = validMetadata ? cached.substr(prefix.size(), 64) : std::string();
    const auto objectHash = validMetadata ? cached.substr(prefix.size() + 65, 64) : std::string();
    const auto text = generated ? projectObjectSource(*generated, key) : std::string();
    const bool sourceMatches = isHash(sourceHash) && (!generated || sha256(text) == sourceHash) &&
        hasFileHash(source, sourceHash);
    if (sourceMatches && isHash(objectHash) && hasFileHash(object, objectHash)) return true;
    checkCancelled(options);
    if (generated && copyLegacyProjectObject(directory,legacy,key,prefix,text,options)) return true;
    if (generated) writeAtomic(source, text);
    else if (!sourceMatches)
        throw OdeError("O1002",
            "Cannot repair a cached ODE member without its checked source. Run that project source to rebuild it.");
    const auto temporary = directory / ("build" + uniqueSuffix() + ".o");
    std::vector<std::filesystem::path> args{"-std=c++20", "-O2", "-fvisibility=hidden", "-c"};
    compiler.addSdkInclude(args);
#ifndef _WIN32
    args.emplace_back("-fPIC");
#endif
    args.insert(args.end(), {source.filename(), "-o", temporary.filename()});
    try {
        const auto check = [&] { checkCancelled(options); };
        {
            const CompilerSlot slot(options, check);
            CompilationTimer timer(options.compilationFinished);
            (void)compileProcess(compiler.executable, args, directory, options, check);
        }
        check();
        const auto builtHash = fileHash(temporary);
        replace(temporary, object);
        writeAtomic(manifest, prefix + (generated ? sha256(text) : sourceHash) + "\n" + builtHash + "\n");
    } catch (...) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        throw;
    }
    return false;
}

void prepareProjectObjects(const std::filesystem::path& directory, const NativeCompiler& compiler,
    const ProjectKeys& allKeys, const std::map<std::string, const Generated*>& requested,
    const NativeOptions& options, ProjectUpdate& result) {
    struct Work {
        std::string key;
        const Generated* generated;
        bool hit = false;
    };
    std::vector<Work> work;
    work.reserve(allKeys.size());
    for (const auto& key : allKeys) {
        const auto source = requested.find(key);
        work.push_back({key, source == requested.end() ? nullptr : source->second});
    }
    const auto legacy = legacyProjectObjects(options);
    const auto run = [&](Work& item) {
        checkCancelled(options);
        item.hit = ensureProjectObject(directory, compiler, item.key, item.generated, options, legacy);
    };
    const auto jobs = std::min(work.size(), std::clamp<std::size_t>(options.projectCompileJobs, 1, compilerLimit()));
    if (jobs <= 1) {
        for (auto& item : work) run(item);
    } else {
        std::atomic_size_t next{0};
        std::atomic_bool stop{false};
        std::mutex failureMutex;
        std::exception_ptr failure;
        auto worker = [&] {
            try {
                while (!stop.load(std::memory_order_relaxed)) {
                    const auto index = next.fetch_add(1, std::memory_order_relaxed);
                    if (index >= work.size()) return;
                    run(work[index]);
                }
            } catch (...) {
                std::lock_guard lock(failureMutex);
                if (!failure) failure = std::current_exception();
                stop.store(true, std::memory_order_relaxed);
            }
        };
        {
            std::vector<std::jthread> workers;
            workers.reserve(jobs - 1);
            for (std::size_t i = 1; i < jobs; ++i) workers.emplace_back(worker);
            worker();
        }
        if (failure) std::rethrow_exception(failure);
    }
    for (const auto& item : work)
        if (requested.contains(item.key)) result.hits.emplace(item.key, item.hit);
}

void bindProjectModel(Model& model, const std::string& key, const Generated* generated) {
    const auto abi = symbol<unsigned(*)()>(model.library, projectSymbol(projectExports[0], key).c_str())();
    const auto coordinates = symbol<unsigned(*)()>(model.library, projectSymbol(projectExports[1], key).c_str())();
    const auto parameters = symbol<unsigned(*)()>(model.library, projectSymbol(projectExports[2], key).c_str())();
    if (abi != 1 || (generated && (coordinates != generated->coordinates || parameters != generated->parameters)))
        throw OdeError("O1002", "Native project ODE ABI/dimension mismatch.");
    model.coordinates = coordinates;
    model.parameters = parameters;
    model.evaluate = symbol<EvaluateFunction>(model.library, projectSymbol(projectExports[3], key).c_str());
    if (generated) {
        for (const auto name : generated->projectExports)
            (void)symbol<void(*)()>(model.library, projectSymbol(name, key).c_str());
    }
    model.key = key;
}

std::unique_ptr<Model> openProjectModule(const std::filesystem::path& binary) {
    auto module = std::make_unique<Model>();
    openNativeLibrary(*module, binary);
    return module;
}

std::unique_ptr<Model> linkProjectModule(const std::filesystem::path& directory,
    const NativeCompiler& compiler, const ProjectKeys& allKeys,
    const std::map<std::string, const Generated*>& requested, const NativeOptions& options,
    ProjectState& next, const std::string* loadKey) {
    // A response file keeps Windows command lines within their fixed length.
    // Contents use only verified ASCII cache-key names relative to the cwd.
    std::string objects;
    for (const auto& key : allKeys) objects += "objects/" + key + ".o\n";
    const auto token = sha256(uniqueSuffix() + "." +
        std::to_string(Clock::now().time_since_epoch().count())).substr(0, 32);
    const auto response = directory / ("link-" + token + ".rsp");
    next.filename = "module-" + token + compiler.extension;
    const auto binary = directory / next.filename;
    std::error_code ignored;
    try {
        writeAtomic(response, objects);
        std::vector<std::filesystem::path> args{
            "-shared", "-o", binary.filename(), "@" + response.filename().string()};
        compiler.addSdkLibraries(args);
        const auto check = [&] { checkCancelled(options); };
        {
            const CompilerSlot slot(options, check);
            CompilationTimer timer(options.projectLinkFinished);
            (void)compileProcess(compiler.executable, args, directory, options, check);
        }
        std::filesystem::remove(response, ignored);
        check();
        next.libraryHash = fileHash(binary);
        auto module = openProjectModule(binary);
        for (const auto& key : allKeys) {
            const auto source = requested.find(key);
            bindProjectModel(*module, key, source == requested.end() ? nullptr : source->second);
        }
        if (loadKey) bindProjectModel(*module, *loadKey, requested.at(*loadKey));
        check();
        if (loadKey) module->projectBinary = binary;
        publishProjectState(directory, next);
        return module;
    } catch (...) {
        std::filesystem::remove(response, ignored);
        std::filesystem::remove(binary, ignored);
        throw;
    }
}

std::unique_ptr<ProjectUpdate> updateProjectLibrary(const std::filesystem::path& directory,
    const NativeCompiler& compiler, const RequestedModels& requested, const NativeOptions& options,
    bool replaceMembership, const std::string* loadKey = nullptr,
    const std::filesystem::path& completeSource = {}) {
    checkCancelled(options);
    const Lock lock(directory / "project.lock", options);
    checkCancelled(options);
    const ProjectState current = readProjectState(directory, compiler.extension).value_or(ProjectState{});
    ProjectState next = current;
    const auto removeOwner = [&](const std::string& owner) {
        std::erase_if(next.slots, [&](const auto& member) { return member.first.starts_with(owner); });
    };
    if (replaceMembership) {
        next.slots.clear();
        next.sourceRevisions.clear();
    } else if (!options.projectSourceRevision.empty() && !options.projectMemberOwner.empty()) {
        const auto owner = sourceGroup(options.projectMemberOwner);
        if (options.projectWorksheetOwners) {
            ProjectKeys live;
            for (const auto& source : *options.projectWorksheetOwners) live.insert(sourceGroup(source));
            for (const auto& [previous, revision] : next.sourceRevisions) {
                if (!live.contains(previous)) removeOwner(previous);
            }
            std::erase_if(next.sourceRevisions, [&](const auto& entry) { return !live.contains(entry.first); });
        }
        if (const auto found = next.sourceRevisions.find(owner);
            found == next.sourceRevisions.end() || found->second != options.projectSourceRevision) {
            removeOwner(owner);
            next.sourceRevisions.insert_or_assign(owner, options.projectSourceRevision);
        }
    } else if (!completeSource.empty()) {
        removeOwner(sourceGroup(canonicalProjectPath(completeSource)));
    }
    std::map<std::string, const Generated*> sources;
    ProjectSlots supplied;
    for (const auto& [slot, generated] : requested) {
        const auto key = compiler.modelKey(*generated);
        sources.try_emplace(key, generated);
        // Anonymous callers can reuse an already registered named member.
        if (slot.empty() && options.projectMemberOwner.empty() && std::any_of(next.slots.begin(), next.slots.end(),
                [&](const auto& entry) { return entry.second == key; })) continue;
        const auto hashedSlot = projectSlotKey(slot, key, options.projectMemberOwner);
        const auto [position, added] = supplied.try_emplace(hashedSlot, key);
        if (!added && position->second != key)
            throw OdeError("O1001", "Conflicting definitions of the same project ODE member.");
        next.slots.insert_or_assign(hashedSlot, key);
        if (!slot.empty()) next.slots.erase(projectSlotKey({}, key, options.projectMemberOwner));
    }
    auto result = std::make_unique<ProjectUpdate>();
    if (next.slots.empty()) {
        next.filename.clear();
        next.libraryHash.clear();
        publishProjectState(directory, next);
        sweepProjectModules(directory, next, compiler.extension);
        return result;
    }
    const auto desired = projectKeys(next.slots);
    const auto currentBinary = directory / current.filename;
    if (desired == projectKeys(current.slots) && hasFileHash(currentBinary, current.libraryHash)) {
        if (loadKey) {
            result->loaded = openProjectModule(currentBinary);
            bindProjectModel(*result->loaded, *loadKey, sources.at(*loadKey));
            result->loaded->projectBinary = currentBinary;
        }
        checkCancelled(options);
        if (current.slots != next.slots || current.sourceRevisions != next.sourceRevisions) publishProjectState(directory, next);
        for (const auto& entry : sources) result->hits.emplace(entry.first, true);
        sweepProjectModules(directory, next, compiler.extension);
        return result;
    }
    prepareProjectObjects(directory / "objects", compiler, desired, sources, options, *result);
    result->loaded = linkProjectModule(directory, compiler, desired, sources, options, next, loadKey);
    sweepProjectModules(directory, next, compiler.extension);
    return result;
}
