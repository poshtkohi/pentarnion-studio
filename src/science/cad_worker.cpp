// OCCT lives in a separate, bounded process. A model crosses this boundary
// only as a BREP, never as a native handle, plugin or executable script.
#include "cad_shapes.hpp"
#include <nlohmann/json.hpp>
#include <cstdint>
#include <fstream>
#include <stdexcept>

using namespace penta::cad;
using nlohmann::json;

namespace {
void makePreview() {
    std::ifstream input("input.brep",std::ios::binary|std::ios::ate);
    const auto bytes=input.tellg();
    if(!input || bytes<=0 || bytes>16*1024*1024) throw std::runtime_error("Missing or oversized preview BREP.");
    std::string brep(static_cast<std::size_t>(bytes),'\0');
    input.seekg(0);
    if(!input.read(brep.data(),bytes)) throw std::runtime_error("Cannot read preview BREP.");
    const auto p=tessellate(brep);

    // Same-host private transport. Never exposed as an interchange format.
    std::ofstream output("preview.bin",std::ios::binary);
    const std::array<std::uint64_t,4> header{Preview::format,p.points.size(),p.triangles.size(),p.edges.size()};
    auto write=[&](const auto& data) {
        if (data.empty()) return;
        output.write(reinterpret_cast<const char*>(data.data()),
                     static_cast<std::streamsize>(data.size()*sizeof(*data.data())));
    };
    write(header);
    write(p.points);
    write(p.triangles);
    write(p.edges);
    write(p.parts);
    output.close();
    if(!output) throw std::runtime_error("Cannot stage the CAD preview.");
}
}

int main() {
    try {
        const auto request=json::parse(std::ifstream("request.json"));
        const auto op=request.at("op").get<std::string>();
        if (op=="preview") {
            makePreview();
            return 0;
        }
        Shape s;
        if (op=="read") {
            s=read_file("input.brep");
        } else {
            Table points{request.at("rows"),request.at("cols"),request.at("points").get<std::vector<double>>()};
            s=construct(op,request.at("args").get<std::vector<double>>(),
                        request.at("inputs").get<std::vector<std::string>>(),points);
        }
        std::ofstream output("model.brep",std::ios::binary);
        output<<s.brep;
        output.close();
        if (!output) throw std::runtime_error("Cannot stage the BREP.");
        std::ofstream info("shape.json");
        info<<json{{"dimension",s.dim},{"area",s.area},{"volume",s.volume},{"length",s.length},
                   {"bounds",s.bounds},{"vertices",s.vertices},{"edges",s.edges},{"faces",s.faces},
                   {"solids",s.solids}};
        info.close();
        if (!info) throw std::runtime_error("Cannot stage the shape summary.");
        return 0;
    } catch (const std::exception& e) {
        std::ofstream("error.txt")<<e.what();
        return 1;
    }
}
