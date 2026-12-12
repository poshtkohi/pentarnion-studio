#include "extension_manifest.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <initializer_list>
#include <nlohmann/json.hpp>
#include <set>
#include <stdexcept>

namespace penta::native_extensions {
namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;
constexpr std::size_t maximumManifestBytes = 64 * 1024;

[[noreturn]] void invalid(const std::string& message) {
    throw std::runtime_error(message);
}

void keys(const Json& object, std::initializer_list<std::string_view> allowed) {
    if (!object.is_object()) invalid("Expected a JSON object in the extension manifest.");
    for (auto item = object.begin(); item != object.end(); ++item)
        if (std::find(allowed.begin(), allowed.end(), item.key()) == allowed.end())
            invalid("Unknown extension manifest field '" + item.key() + "'.");
}

std::string stringValue(const Json& value, std::string_view label, std::size_t maximum = 128) {
    if (!value.is_string()) invalid(std::string(label) + " must be text.");
    auto text = value.get<std::string>();
    if (text.empty() || text.size() > maximum || text.find('\0') != std::string::npos)
        invalid(std::string(label) + " has an invalid length or contains NUL.");
    return text;
}

bool letter(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
bool digit(char c) { return c >= '0' && c <= '9'; }
bool identifier(std::string_view value) {
    return !value.empty() && (letter(value.front()) || value.front() == '_') &&
        std::all_of(value.begin(), value.end(), [](char c) { return letter(c) || digit(c) || c == '_'; });
}

bool packageToken(std::string_view value) {
    return !value.empty() && std::all_of(value.begin(), value.end(), [](char c) {
        return letter(c) || digit(c) || c == '_' || c == '-' || c == '.';
    });
}

std::uint32_t unsignedInRange(const Json& value, std::uint32_t lower, std::uint32_t upper,
                              std::string_view label) {
    if (!value.is_number_integer() || value < lower || value > upper)
        invalid(std::string(label) + " is outside its supported integer range.");
    return value.get<std::uint32_t>();
}

double gammaValue(const Json& value) {
    if (!value.is_number()) invalid("An extension gamma bound must be numeric.");
    const double gamma = value.get<double>();
    if (!std::isfinite(gamma) || gamma < 0.0 || gamma > 1.0)
        invalid("An extension gamma bound must be between 0 and 1.");
    return gamma;
}

fs::path checkedPath(const fs::path& root, const fs::path& candidate, std::string_view label) {
    std::error_code error;
    const auto actual = fs::canonical(candidate, error);
    if (error || !fs::is_regular_file(actual, error) || error)
        invalid(std::string(label) + " is unavailable or is not a regular file.");
    auto component = actual.begin();
    for (const auto& expected : root) {
        if (component == actual.end() || *component != expected)
            invalid(std::string(label) + " must stay inside its source directory.");
        ++component;
    }
    return actual;
}

std::shared_ptr<const std::string> readText(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) invalid("Cannot open the extension manifest.");
    std::string source(maximumManifestBytes + 1, '\0');
    input.read(source.data(), static_cast<std::streamsize>(source.size()));
    const auto count = static_cast<std::size_t>(input.gcount());
    if (input.bad() || count > maximumManifestBytes || count == 0)
        invalid("An extension manifest must contain between 1 and 65536 bytes.");
    source.resize(count);
    return std::make_shared<const std::string>(std::move(source));
}

Json parseManifest(const std::string& source) {
    std::vector<std::set<std::string>> objects;
    return Json::parse(source, [&](int depth, Json::parse_event_t event, Json& value) {
        if (depth > 16) invalid("Extension manifest nesting exceeds 16 levels.");
        if (event == Json::parse_event_t::object_start) objects.emplace_back();
        if (event == Json::parse_event_t::key && !objects.back().insert(value.get<std::string>()).second)
            invalid("Duplicate extension manifest field '" + value.get<std::string>() + "'.");
        if (event == Json::parse_event_t::object_end) objects.pop_back();
        return true;
    });
}

Port parsePort(const Json& value) {
    keys(value, {"name", "type", "shape"});
    Port result;
    result.name = stringValue(value.at("name"), "Port name", 64);
    if (!identifier(result.name)) invalid("Extension port names must be ASCII identifiers.");
    const auto kind = stringValue(value.at("type"), "Port type");
    if (kind == "real") result.type = {Kind::Real, 1, 1};
    else if (kind == "pentarnion") result.type = {Kind::Pentarnion, 1, 1};
    else if (kind == "matrix" || kind == "realmatrix") result.type = {Kind::RealMatrix, 0, 0};
    else if (kind == "pentarnionmatrix") result.type = {Kind::PentarnionMatrix, 0, 0};
    else invalid("Unsupported extension port type '" + kind + "'.");
    if (value.contains("shape")) {
        const auto& shape = value.at("shape");
        if (result.type.rows || !shape.is_array() || shape.size() != 2)
            invalid("Only array ports take a [rows, columns] shape.");
        result.type.rows = unsignedInRange(shape[0], 1, 1048576, "Port rows");
        result.type.columns = unsignedInRange(shape[1], 1, 1048576, "Port columns");
        const std::uint64_t width = result.type.kind == Kind::PentarnionMatrix ? 5 : 1;
        if (result.type.rows * result.type.columns * width > 1048576)
            invalid("Extension port shape exceeds the coordinate limit.");
    }
    return result;
}

std::vector<Port> parsePorts(const Json& value, bool output) {
    if (!value.is_array() || (output && value.empty()) || value.size() > 16)
        invalid(output ? "An extension export needs 1 to 16 output ports." : "An extension export takes up to 16 parameters.");
    std::set<std::string> names;
    std::vector<Port> ports;
    for (const auto& item : value) {
        auto port = parsePort(item);
        if (!names.insert(port.name).second) invalid("Duplicate extension port name '" + port.name + "'.");
        ports.push_back(std::move(port));
    }
    return ports;
}

void checkSolverRole(const Export& entry) {
    if (entry.role != "ode_rhs" && entry.role != "ode_jacobian") return;
    if (entry.parameters.empty() || entry.returns.size() != 1)
        invalid("An ODE role needs an explicit state input and one output.");
    const auto& first = entry.parameters.front();
    const bool hasTime = entry.parameters.size() > 1 && first.type.kind == Kind::Real &&
        (first.name == "time" || first.name == "t");
    const auto& state = entry.parameters[hasTime ? 1 : 0].type;
    const auto& result = entry.returns.front().type;
    if (!state.rows || !state.columns) invalid("An ODE role needs a fixed-state shape.");
    if (entry.role == "ode_rhs") {
        if (result.kind != state.kind || result.rows != state.rows || result.columns != state.columns)
            invalid("An ode_rhs output must match its state type and shape.");
        return;
    }
    const auto width = state.kind == Kind::Pentarnion || state.kind == Kind::PentarnionMatrix ? 5ULL : 1ULL;
    const auto coordinates = state.rows * state.columns * width;
    if (result.kind != Kind::RealMatrix || result.rows != coordinates || result.columns != coordinates)
        invalid("An ode_jacobian output must be a fixed real square matrix in complete state coordinates.");
}

Export parseExport(const Json& value) {
    keys(value, {"name", "parameters", "returns", "summary", "role"});
    Export result;
    result.name = stringValue(value.at("name"), "Extension export name", 64);
    if (!identifier(result.name) || result.name == "info")
        invalid("Extension export names must be ASCII identifiers other than 'info'.");
    if (value.contains("summary")) result.summary = stringValue(value.at("summary"), "Extension export summary", 1024);
    if (value.contains("role")) {
        result.role = stringValue(value.at("role"), "Extension export role", 64);
        if (!identifier(result.role)) invalid("An extension role must be an ASCII identifier.");
    }
    result.parameters = parsePorts(value.at("parameters"), false);
    result.returns = parsePorts(value.at("returns"), true);
    checkSolverRole(result);
    return result;
}
} // namespace

Manifest readManifest(const fs::path& sourceDirectory, std::string_view requested,
                      const ManifestSnapshot& snapshot) {
    if (requested.empty() || requested.size() > 1024 || !requested.ends_with(".pnx.json") ||
        requested.find_first_of("\\:") != std::string_view::npos || requested.find('\0') != std::string_view::npos)
        invalid("Extension imports require a source-relative .pnx.json path using '/'.");
    const auto relative = fs::path(std::u8string(requested.begin(), requested.end()));
    if (relative.has_root_path() || std::any_of(relative.begin(), relative.end(), [](const fs::path& part) { return part == ".."; }))
        invalid("Extension imports must stay inside the importing source directory.");

    Manifest result;
    const auto root = fs::canonical(sourceDirectory.empty() ? fs::current_path() : sourceDirectory);
    result.manifestFile = checkedPath(root, root / relative, "Extension manifest");
    if (snapshot) {
        auto contents = snapshot(result.manifestFile);
        if (!contents) invalid("The manifest is outside the permitted source snapshots.");
        if (contents->empty() || contents->size() > maximumManifestBytes)
            invalid("An extension manifest must contain between 1 and 65536 bytes.");
        result.source = std::make_shared<const std::string>(std::move(*contents));
    } else {
        result.source = readText(result.manifestFile);
    }
    const auto manifest = parseManifest(*result.source);
    keys(manifest, {"format", "version", "id", "release", "library", "algebra", "gamma",
                         "sha256", "timeout_ms", "functions"});
    if (manifest.at("format") != "PentarnionNativeExtension") invalid("Unknown extension manifest format.");
    unsignedInRange(manifest.at("version"), 1, 1, "Extension manifest version");
    result.id = stringValue(manifest.at("id"), "Extension package ID");
    result.release = stringValue(manifest.at("release"), "Extension release", 64);
    if (!packageToken(result.id) || !letter(result.id.front()) || !packageToken(result.release) || !digit(result.release.front()))
        invalid("An extension needs a valid ASCII package ID and release.");
    result.algebra = stringValue(manifest.at("algebra"), "Extension algebra");
    if (result.algebra != "A_gamma_v1") invalid("Extension ABI v1 supports A_gamma_v1.");
#if defined(_WIN32)
    constexpr auto platform = "windows";
#else
    constexpr auto platform = "linux";
#endif
    const auto& library = manifest.at("library");
    keys(library, {"windows", "linux"});
    for (auto item = library.begin(); item != library.end(); ++item) {
        const auto filename = stringValue(item.value(), "Extension library filename");
        if (!packageToken(filename) || filename.starts_with('.') ||
            !filename.ends_with(item.key() == "windows" ? ".dll" : ".so"))
            invalid("An extension library must be a plain platform-specific filename beside its manifest.");
        if (item.key() == platform) result.library = result.manifestFile.parent_path() / filename;
    }
    if (result.library.empty()) invalid("The extension does not name a library for this platform.");
    if (manifest.contains("gamma")) {
        const auto& gamma = manifest.at("gamma");
        keys(gamma, {"minimum", "maximum"});
        result.minimumGamma = gammaValue(gamma.at("minimum"));
        result.maximumGamma = gammaValue(gamma.at("maximum"));
        if (result.minimumGamma > result.maximumGamma) invalid("Extension gamma bounds must be ordered.");
    }
    if (manifest.contains("sha256")) {
        const auto& hashes = manifest.at("sha256");
        keys(hashes, {"windows", "linux"});
        for (auto item = hashes.begin(); item != hashes.end(); ++item) {
            const auto hash = stringValue(item.value(), "Extension library SHA-256", 64);
            if (!library.contains(item.key()) || hash.size() != 64 ||
                !std::all_of(hash.begin(), hash.end(), [](char c) { return digit(c) || (c >= 'a' && c <= 'f'); }))
                invalid("A pinned extension hash must be 64 lowercase hexadecimal digits for a listed library.");
            if (item.key() == platform) result.sha256 = hash;
        }
    }
    if (manifest.contains("timeout_ms"))
        result.timeoutMs = unsignedInRange(manifest.at("timeout_ms"), 50, 30000, "Extension timeout");

    const auto& functions = manifest.at("functions");
    if (!functions.is_array() || functions.empty() || functions.size() > 64)
        invalid("An extension must declare between 1 and 64 exports.");
    std::set<std::string> names;
    for (const auto& function : functions) {
        auto entry = parseExport(function);
        if (!names.insert(entry.name).second) invalid("Duplicate extension export '" + entry.name + "'.");
        result.exports.push_back(std::move(entry));
    }
    return result;
}

fs::path resolveLibrary(const Manifest& manifest) {
    return checkedPath(manifest.manifestFile.parent_path(), manifest.library, "Extension library");
}

} // namespace penta::native_extensions
