#include "science/cad_backend.hpp"

#include <iterator>
#include <limits>

#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

using penta::cad::Mesh;
using penta::cad::read_mesh;
namespace fs = std::filesystem;

namespace {

int checks = 0;

void check(bool condition, const char* message) {
    ++checks;
    if (!condition) throw std::runtime_error(message);
}

void close(double value, double target) {
    check(std::abs(value - target) < 1e-12, "Unexpected mesh measure or quality.");
}

struct Sample {
    fs::path dir, path;
    Sample() {
        const auto suffix = std::chrono::steady_clock::now().time_since_epoch().count();
        dir = fs::temp_directory_path() / ("penta-cad-mesh-" + std::to_string(suffix));
        if (!fs::create_directory(dir)) throw std::runtime_error("No temporary test directory.");
        path = dir / u8"mesh π.msh";
    }
    ~Sample() {
        std::error_code error;
        fs::remove(path, error);
        fs::remove(dir, error);
    }

    Mesh parse(const std::string& input, int dim) {
        std::ofstream out(path);
        out << input;
        out.close();
        if (!out) throw std::runtime_error("Test mesh write failed.");
        return read_mesh(path, dim);
    }

    void rejects(const std::string& input, int dim, const std::string& expected) {
        try { parse(input, dim); }
        catch (const std::runtime_error& error) {
            if (std::string(error.what()).find(expected) == std::string::npos)
                throw std::runtime_error("Expected '" + expected + "', got '" + error.what() + "'.");
            ++checks;
            return;
        }
        throw std::runtime_error("Malformed mesh accepted, expected " + expected);
    }
};

std::string msh(const std::string& nodes, const std::string& elements) {
    return "$MeshFormat\n2.2 0 8\n$EndMeshFormat\n$Nodes\n" + nodes +
        "\n$EndNodes\n$Elements\n" + elements + "\n$EndElements\n";
}

std::string replace(std::string text, const std::string& before, const std::string& after) {
    const auto i = text.find(before);
    if (i == text.npos) throw std::runtime_error("Invalid test fixture modification.");
    return text.replace(i, before.size(), after);
}

const std::string square = msh(
    "5\n8 0 0 0\n7 9 9 9\n3 1 0 0\n20 1 1 0\n45 0 1 0",
    "8\n1 15 2 0 1 7\n2 1 2 0 11 3 8\n3 1 2 0 12 3 20\n4 1 2 0 13 45 20\n"
    "5 1 2 0 14 8 45\n6 1 2 0 15 20 8\n7 2 2 0 41 8 20 3\n8 2 2 0 42 8 20 45");

const std::string pairOfTets = msh(
    "5\n1 0 0 0\n2 1 0 0\n3 0 1 0\n4 0 0 1\n5 0 0 -1",
    "9\n1 2 2 0 11 2 3 4\n2 2 2 0 12 1 3 4\n3 2 2 0 13 1 2 4\n"
    "4 2 2 0 14 2 3 5\n5 2 2 0 15 1 3 5\n6 2 2 0 16 1 2 5\n"
    "7 2 2 0 17 1 2 3\n8 4 2 0 71 1 3 2 4\n9 4 2 0 72 1 2 3 5");

void planar(Sample& s) {
    const Mesh m = s.parse(square, 2);
    check(m.vertices.rows == 4 && m.vertices.cols == 2
          && m.vertices.values == std::vector<double>{0,0, 1,0, 1,1, 0,1}, "Planar node compaction.");
    check(m.cells.rows == 2 && m.cells.cols == 3
          && m.cells.values == std::vector<double>{1,2,3, 1,3,4}, "Counterclockwise cells.");
    check(m.boundary.rows == 4 && m.boundary.cols == 3
          && m.boundary.values == std::vector<double>{1,2,11, 4,1,14, 2,3,12, 3,4,13},
          "Exterior edges are oriented and tagged.");
    check(m.interfaces.rows == 1 && m.interfaces.values == std::vector<double>{3,1,15},
          "Interface edge should be separate from the exterior.");
    check(m.regions.values == std::vector<double>{41,42}, "Keep geometric tags.");
    close(m.measure, 1);
    check(m.quality.rows == 2 && m.quality.cols == 1, "Quality per triangle.");
    for (double q : m.quality.values) close(q, std::sqrt(3.) / 2);
    const auto noInterface = replace(replace(square, "$Elements\n8", "$Elements\n7"), "6 1 2 0 15 20 8\n", "");
    s.rejects(noInterface, 2, "Missing geometric tag");
    check(s.parse(replace(noInterface, "0 42", "0 41"), 2).interfaces.rows == 0,
          "Ordinary interior edges are omitted.");
    s.rejects(replace(replace(square, "$Elements\n8", "$Elements\n7"), "2 1 2 0 11 3 8\n", ""), 2,
              "Missing exterior");
    s.rejects(replace(square, "0 12 3 20", "0 12 3 8"), 2, "Duplicate or detached");
    s.rejects(replace(square, "45 0 1 0", "45 0 1 1"), 2, "XY plane");
    s.rejects(replace(square, "45 0 1 0", "45 1 0.5 0"), 2, "overlapping");
    s.rejects(replace(square, "45 0 1 0", "45 1 0 0"), 2, "Coincident");
    s.rejects(replace(square, "45 0 1 0", "45 2 2 0"), 2, "Degenerate");
}

void volume(Sample& s) {
    const auto m = s.parse(pairOfTets, 3);
    check(m.vertices.rows == 5 && m.vertices.cols == 3, "3D points.");
    check(m.cells.rows == 2 && m.cells.cols == 4
          && m.cells.values == std::vector<double>{1,2,3,4, 1,3,2,5}, "Positive tetrahedra.");
    check(m.regions.values == std::vector<double>{71,72}, "Volume tags.");
    check(m.boundary.rows == 6 && m.boundary.cols == 4, "Exterior triangles only.");
    check(m.interfaces.rows == 1 && m.interfaces.values == std::vector<double>{2,1,3,17},
          "Interior face points away from its first owner.");
    close(m.measure, 1./3);
    check(m.quality.rows == 2, "Cellwise quality.");
    for (double q : m.quality.values) close(q, 12 * std::pow(0.5, 2./3) / 9);
    const auto regular = msh(
        "4\n1 0 0 0\n2 1 0 0\n3 0.5 0.8660254037844386 0\n4 0.5 0.2886751345948129 0.816496580927726",
        "5\n1 2 2 0 1 2 3 4\n2 2 2 0 2 1 3 4\n3 2 2 0 3 1 2 4\n"
        "4 2 2 0 4 1 2 3\n5 4 2 0 1 1 2 3 4");
    const auto r = s.parse(regular, 3);
    close(r.measure, std::sqrt(2.) / 12);
    close(r.quality.values.at(0), 1);
    s.rejects(replace(pairOfTets, "5 0 0 -1", "5 0 0 2"), 3, "overlapping");
    s.rejects(replace(pairOfTets, "5 0 0 -1", "5 1 1 0"), 3, "Degenerate");
    s.rejects(replace(pairOfTets, "5 0 0 -1", "5 1 1 1e-17"), 3, "Degenerate");
    s.rejects(replace(pairOfTets, "9 4 2 0 72 1 2 3 5", "9 4 2 0 72 2 3 1 4"), 3, "disconnected");
    s.rejects(replace(replace(pairOfTets, "$Elements\n9", "$Elements\n10"),
                      "$EndElements", "10 4 2 0 72 1 3 2 5\n$EndElements"), 3, "More than two");
    s.rejects(pairOfTets, 4, "first-order");
}

void surface(Sample& s) {
    const auto patch = msh("4\n1 0 0 0\n2 1 0 0\n3 0 1 0\n4 0 0 1",
                           "2\n1 2 2 0 10 1 2 3\n2 2 2 0 11 1 2 4");
    const auto m = s.parse(patch, 4);
    check(m.vertices.cols == 3 && m.cells.cols == 3, "Retain surface z.");
    check(m.cells.values == std::vector<double>{1,2,3, 1,4,2}, "Surface neighbours orient consistently.");
    check(m.boundary.rows == 0 && m.interfaces.rows == 0, "Open patches are allowed.");
    close(m.measure, 1);
    const auto equilateral = s.parse(msh("3\n1 1 0 0\n2 1 1 0\n3 1 0.5 0.8660254037844386",
                                         "1\n1 2 2 0 1 1 2 3"), 4);
    close(equilateral.measure, std::sqrt(3.) / 4);
    close(equilateral.quality.values.at(0), 1);
    s.rejects(replace(patch, "11 1 2 4", "11 2 1 3"), 4, "Duplicate surface");
    s.rejects(patch, 3, "no tetrahedra");
}

template<typename F>
void rejects(F&& operation) {
    try { operation(); }
    catch (const std::runtime_error&) { ++checks; return; }
    throw std::runtime_error("Invalid mesh or path was accepted.");
}

std::string readText(const fs::path& file) {
    std::ifstream in(file);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void inspection(Sample& s) {
    using namespace penta::cad;
    auto m = s.parse(pairOfTets, 3);
    validate(m);
    check(groups(m,"region").values == std::vector<double>{71,1,0,0,0,1,1,1, 72,1,0,0,-1,1,1,0},
          "Sorted volume bounds.");
    check(groups(m,"interface").values == std::vector<double>{17,1,0,0,0,1,1,0},
          "Interface bounds.");
    m.regions.values = {19,19};
    check(groups(m,"region").values == std::vector<double>{19,2,0,0,-1,1,1,1},
          "Remapped volume groups.");
    const auto domain = s.parse(square, 2);
    check(groups(domain,"boundary").values == std::vector<double>{
        11,1,0,0,0,1,0,0, 12,1,1,0,0,1,1,0, 13,1,0,1,0,1,1,0, 14,1,0,0,0,0,1,0},
        "Planar bounds with z=0.");
    const auto sheet = s.parse(square,4);
    validate(sheet);
    const auto g = groups(sheet,"boundary");
    check(g.cols == 8 && g.rows == 0 && g.values.empty(), "Empty group summaries.");
    rejects([&]{ groups(domain,"wrong"); });
    auto invalid = [&](auto change) {
        auto test = domain;
        change(test);
        rejects([&]{ validate(test); });
    };
    invalid([](Mesh& a){ a.cells.values[0] = -4; });
    invalid([](Mesh& a){ a.cells.values[1] = 1.5; });
    invalid([](Mesh& a){ a.cells.values[1] = 1; });
    invalid([](Mesh& a){ std::swap(a.cells.values[1],a.cells.values[2]); });
    invalid([](Mesh& a){ a.boundary.values[2] = -1; });
    invalid([](Mesh& a){ a.interfaces.values[2] = 0; });
    invalid([](Mesh& a){ a.vertices.values[0] = std::numeric_limits<double>::quiet_NaN(); });
    invalid([](Mesh& a){ a.vertices.values[0] = 1; });
    invalid([](Mesh& a){ a.regions.values[0] = 1e90; });
    invalid([](Mesh& a){ a.regions.values.clear(); });
    invalid([](Mesh& a){ a.boundary.cols = 4; });
    invalid([](Mesh& a){ a.quality.values[0] = 1.01; });
    invalid([](Mesh& a){ a.quality.values[0] = 0; });
    invalid([](Mesh& a){ a.vertices.rows = 200001; });
    invalid([](Mesh& a){ a.cells.rows = 300001; });
    invalid([](Mesh& a){ a.vertices.values.insert(a.vertices.values.end(),{5,5}); ++a.vertices.rows; });
}

void writing(Sample& s) {
    using namespace penta::cad;
    const auto target = s.dir / u8"grid λ.vtk";
    const auto m = s.parse(pairOfTets,3);
    rejects([&]{ export_mesh(m,s.path,{}); });
    int steps = 0;
    rejects([&]{ export_mesh(m,target,[&] { if (++steps == 3) throw std::runtime_error("cancelled"); }); });
    check(!fs::exists(target), "Cancellation should not publish a partial mesh.");
    steps = 0;
    rejects([&]{ export_mesh(m,target,[&] { if (++steps == 3) std::ofstream(target) << "another writer"; }); });
    check(readText(target) == "another writer", "Concurrent output must not be replaced.");
    fs::remove(target);
    export_mesh(m,target,{});
    const auto vtk = readText(target);
    check(vtk.find("DATASET UNSTRUCTURED_GRID\nPOINTS 5 double\n") != vtk.npos, "Legacy VTK points.");
    check(vtk.find("CELLS 9 38\n4 0 1 2 3\n4 0 2 1 4\n") != vtk.npos, "Zero-based VTK cells.");
    check(vtk.find("CELL_TYPES 9\n10\n10\n5\n5\n5\n5\n5\n5\n5\nCELL_DATA 9\n") != vtk.npos, "VTK cell types.");
    check(vtk.find("SCALARS region int 1\nLOOKUP_TABLE default\n71\n72\n0\n") != vtk.npos, "VTK domains.");
    check(vtk.find("SCALARS quality double 1\nLOOKUP_TABLE default\n0.") != vtk.npos, "VTK quality.");
    check(vtk.find("SCALARS boundary int 1\nLOOKUP_TABLE default\n0\n0\n") != vtk.npos, "VTK exterior tags.");
    check(vtk.ends_with("SCALARS interface int 1\nLOOKUP_TABLE default\n0\n0\n0\n0\n0\n0\n0\n0\n17\n"),
          "VTK interior interface tags.");
    rejects([&]{ export_mesh(m,target,{}); });
    check(vtk == readText(target), "No replacement on repeated export.");
    fs::remove(target);
    export_mesh(s.parse(square,2),target,{});
    const auto planarGrid = readText(target);
    check(planarGrid.find("CELLS 7 23\n") != vtk.npos
          && planarGrid.find("CELL_TYPES 7\n5\n5\n3\n3\n3\n3\n3\n") != vtk.npos,
          "Planar VTK contains triangles and tagged edges.");
    fs::remove(target);
    check(std::distance(fs::directory_iterator(s.dir),fs::directory_iterator()) == 1,
          "No temporary files after successful, failed or cancelled exports.");
}

void malformed(Sample& s) {
    s.rejects(square, 0, "dimension");
    s.rejects(replace(square, "2.2 0", "2.2 1"), 2, "ASCII");
    s.rejects(replace(square, "2.2 0", "4.1 0"), 2, "ASCII");
    s.rejects(replace(square, "$Nodes\n5", "$Nodes\n200001"), 2, "200000");
    s.rejects(replace(square, "$Elements\n8", "$Elements\n300001"), 2, "300000");
    s.rejects(replace(square, "8 0 0 0", "8 0 nan 0"), 2, "Malformed");
    s.rejects(replace(square, "8 0 0 0", "8 0 1e500 0"), 2, "Malformed");
    s.rejects(replace(square, "8 0 0 0", "8 0 0"), 2, "Malformed");
    s.rejects(replace(square, "8 0 0 0", "8 0 0 0 1"), 2, "trailing");
    s.rejects(replace(square, "8 0 0 0", "3 0 0 0"), 2, "node ID");
    s.rejects(replace(square, "8 2 2 0 42", "7 2 2 0 42"), 2, "element ID");
    s.rejects(replace(square, "8 2 2 0 42", "8 3 2 0 42"), 2, "first-order");
    s.rejects(replace(square, "8 2 2 0 42", "8 2 1 0 42"), 2, "geometric tag");
    s.rejects(replace(square, "8 2 2 0 42", "8 2 2 0 0"), 2, "positive");
    s.rejects(replace(square, "42 8 20 45", "42 8 20 20"), 2, "repeated node");
    s.rejects(replace(square, "42 8 20 45", "42 8 20 99"), 2, "unknown node");
    s.rejects(replace(square, "$EndElements\n", ""), 2, "Truncated");
    s.rejects(square + "$Unknown\n", 2, "Unexpected data");
    bool cancelled = false;
    int calls = 0;
    try { read_mesh(s.path, 2, [&] { if (++calls == 2) throw std::runtime_error("cancelled"); }); }
    catch (const std::runtime_error& e) { cancelled = std::string(e.what()) == "cancelled"; }
    check(cancelled, "Cancellation must propagate.");
}

void previewWorker() {
    using namespace penta::cad;
    bool cancelled=false;
    try { preview("bad",[]{throw std::runtime_error("cancel");}); }
    catch (const std::runtime_error& e) { cancelled=std::string(e.what())=="cancel"; }
    check(cancelled,"CAD preview cancellation must propagate.");
#ifdef PENTA_TEST_CAD
    const auto sphere = model("cadsphere",{0,0,0,2},{},{},[]{});
    const auto surface = preview(sphere.brep);
    check(!surface.triangles.empty() && surface.edges.empty(),"Curved CAD worker preview.");
    check(surface.parts.size()==surface.triangles.size(),"CAD preview part array.");
    const auto plate = model("cadrectangle",{0,0,2,1},{},{},[]{});
    const auto rectangle = preview(plate.brep);
    check(rectangle.edges.size()==4 && rectangle.triangles.size()==2,"CAD preview edge transport.");
    bool rejected=false;
    try { preview("invalid BREP"); }
    catch (const std::runtime_error&) { rejected=true; }
    check(rejected,"CAD preview must propagate worker errors.");
#else
    bool disabled=false;
    try { preview("invalid BREP"); }
    catch (const std::runtime_error& e) { disabled=std::string(e.what()).find("PENTA_BUILD_CAD")!=std::string::npos; }
    check(disabled,"A disabled CAD worker must explain the build requirement.");
#endif
}

} // namespace

int main() {
    try {
        Sample sample;
        planar(sample);
        volume(sample);
        surface(sample);
        inspection(sample);
        writing(sample);
        malformed(sample);
        previewWorker();
        std::cout << checks << " mesh import, validation and export checks passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Mesh import check " << checks << " failed. " << error.what() << '\n';
        return 1;
    }
}
