#pragma once
#include "cad_mesh.hpp"

namespace penta::cad {
using Check = std::function<void()>;
struct Settings {
    std::string mode="auto";
    double size=0;
    bool optimize=true;
    std::vector<double> refinement;
    Table boundaryMap,regionMap;
    int geometryOrder=1;
};

Shape model(const std::string& op,const std::vector<double>& args,
            const std::vector<std::string>& inputs,const Table& points,const Check& check);
// OpenCASCADE boundary display only. No analysis mesh or solver is built.
Preview preview(const std::string& brep,const Check& check={});
Shape import_shape(const std::filesystem::path& path,const Check& check);
void export_shape(const std::string& brep,const std::filesystem::path& path,const Check& check);
Mesh generate(const std::string& brep,const Settings& options,const Check& check);
void validate(const Mesh& mesh);
double curvedMeasure(const Mesh& mesh,const Check& check={});
void publish_file(const std::filesystem::path& path,const std::function<void(std::ostream&)>& write,const Check& check);
void export_mesh(const Mesh& mesh,const std::filesystem::path& path,const Check& check);
Table groups(const Mesh& mesh,const std::string& kind);
} // namespace penta::cad
