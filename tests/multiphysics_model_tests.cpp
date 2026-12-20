#include "penta/mp.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Rows = std::vector<std::size_t>;
int checks = 0;

void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
    ++checks;
}

void rejects(const auto& run, std::string_view expected = {}) {
    try { run(); }
    catch (const std::exception& e) {
        if (std::string_view(e.what()).find(expected) == std::string_view::npos)
            throw std::runtime_error("Unexpected rejection: " + std::string(e.what()));
        ++checks;
        return;
    }
    throw std::runtime_error("Expected rejection: " + std::string(expected));
}

const Study heat{"plate","temperature",{}};

Model sample() {
    Component c;
    c.name = heat.component;
    c.lengthUnit = "mm";
    c.thickness = {{3},"mm"};
    c.mesh = {2, {{0,0},{10,0},{10,10},{0,10}}, {{{0,1,2},7},{{0,3,2},8}},
              {{{1,0},1},{{1,2},2},{{2,3},3},{{3,0},4}}, {{{2,0},10}}};
    c.selections = {
        {"first",Entity::Region,{7},{}}, {"second",Entity::Region,{8},{}},
        {"joint",Entity::Interface,{10},{}}, {"bottom",Entity::Boundary,{1},{}},
        {"left",Entity::Boundary,{},{{0,0,0,0,10,0}}}, {"right",Entity::Boundary,{2},{}},
        {"top",Entity::Boundary,{3},{}}, {"all",Entity::Region,{},{}}
    };
    c.materials = {
        {"plate A","first",{{"conductivity",{{2,1,1,3},"W/(m*K)"}},{"source",{{1,4},"W/m^3"}}}},
        {"plate B","second",{{"conductivity",{{5},"W/(m*K)"}}}}
    };
    c.fields = {
        {"temperature","heat","K",FieldType::Complex,2,{},Entity::Region,"all",{300,0}},
        {"trace","heat","K",FieldType::Real,1,{},Entity::Boundary,"left",{}}
    };
    c.conditions = {
        {"temperature","bottom","fixed",{{300,5},"K"},{},{}},
        {"temperature","left","flux",{{10},"W/m^2"},{},{}},
        {"temperature","right","robin",{{295},"K"},{{6},"W/(m^2*K)"},{}},
        {"temperature","top","insulated",{},{},{}},
        {"temperature","joint","contact",{},{{7},"W/(m^2*K)"},{}}
    };
    return {"thermal",{c}};
}

void selections() {
    auto mesh = sample().components.front().mesh;
    check(select(mesh,{"a",Entity::Vertex,{4,1},{}}) == Rows{0,3},"Vertex IDs");
    check(select(mesh,{"a",Entity::Edge,{2},{{0,0,0,10,10,0}}}) == Rows{1},"Edge IDs");
    check(select(mesh,{"a",Entity::Edge,{},{{0,0,0,0,10,0}}}) == Rows{2},"Edge box");
    check(select(mesh,{"a",Entity::Boundary,{},{{0,0,0,10,5,0}}}) == Rows{0},"Closed box");
    rejects([&]{select(mesh,{"a",Entity::Region,{7,9},{}});},"Unmatched");
    rejects([&]{select(mesh,{"a",Entity::Region,{7,7},{}});},"duplicate");
    rejects([&]{select(mesh,{"a",Entity::Vertex,{},{{1,0,0,0,1,1}}});},"box");
    rejects([&]{select(mesh,{"a",Entity::Edge,{},{{0,0,0,1,1,0}}});},"Empty");
    Mesh volume{3,{{0,0,0},{1,0,0},{0,1,0},{0,0,1},{0,0,-1}},
                {{{0,1,2,3},1},{{0,1,2,4},2}},{{{0,1,3},1}},{{{0,2,1},2}}};
    check(select(volume,{"s",Entity::Interface,{2},{}}) == Rows{0},"Tetrahedron interface");
    check(select(volume,{"s",Entity::Region,{},{{0,0,0,1,1,1}}}) == Rows{0},"Volume box");
    Component solid;
    solid.name = "solid";
    solid.mesh = volume;
    solid.lengthUnit = "cm";
    solid.selections = {{"body",Entity::Region,{},{}},{"joint",Entity::Interface,{2},{}}};
    solid.fields = {{"v","electric","V",FieldType::Real,1,{},Entity::Region,{},{}}};
    solid.materials = {{"metal","body",{{"conductivity",{{1,0,0,0,2,0,0,0,3},"S/cm"}}}}};
    solid.conditions = {{"v","joint","contact",{},{{5},"S/cm^2"},{}}};
    const auto p = compile({"volume",{solid}},{"solid","v",{}});
    check(p.mesh.vertices[4][2] == -.01 && p.conductivity[1][8] == 300
          && std::abs(p.contacts[0].conductance-50000)<1e-9,"Solid SI conversion");
    volume.vertices[4][2] = 2;
    rejects([&]{select(volume,{});},"Overlapping");
}

void units() {
    check(parseUnit("W/(m*K)").dimensions==parseUnit("kg*m*s^-3*K^-1").dimensions,"SI identity");
    check(convert(1,"mV","V")==0.001,"mV to V");
    check(std::abs(convert(50,"um","nm")-50000)<1e-8,"prefix conversion");
    check(std::abs(convert(1,"S","1/Ohm")-1)<1e-14,"conductance dimension");
    check(std::abs(convert(1e-200,"Tm^16","pm^16")/1e184-1)<1e-12,"bounded conversion");
    for (auto bad : {"","m K","W//m","W/(m*K","kg^17","()","Celsius","mm3","m^","kkg","m^2)"})
        rejects([&]{parseUnit(bad);});
    rejects([]{convert(10,"W","W/m^2");},"Incompatible");
    rejects([]{convert(1e300,"Tm^16","pm^16");},"range");
    rejects([]{convert(1e-300,"pm^16","Tm^16");},"range");
}

void compilation() {
    auto m = sample();
    const auto p = compile(m,heat,1);
    check(p.initial==0 && compile(m,heat,0).initial==300,"Initial coordinate selection");
    check(p.mesh.vertices[1][0] == .01 && p.thickness == .003,"SI length");
    check(m.components[0].mesh.vertices[1][0] == 10,"Input mutated");
    check(p.conductivity[0] == Tensor{2,1,0,1,3,0,0,0,0} && p.conductivity[1][4] == 5,"SPD tensors");
    check(p.source == std::vector<double>{4,0},"Source coordinates");
    check(p.contacts.size() == 1 && p.contacts[0].conductance == 7,"Contact assignment");
    check(p.boundaries.size() == 4 && p.boundaries[0].value == 5 && p.boundaries[1].value == 10
          && p.boundaries[1].facets == Rows{3} && p.boundaries[2].coefficient == 6
          && p.boundaries[3].type == BoundaryType::Insulated,"Thermal boundary compilation");

    auto& c = m.components[0];
    c.conditions = {{"temperature","left","periodic",{},{},"right"},
                    {"temperature","joint","continuity",{},{},{}}};
    const auto periodic = compile(m,heat);
    check(periodic.contacts.empty() && periodic.boundaries[0].paired == Rows{1},"Periodic and continuity");
    c.fields.push_back({"voltage","electric","V",FieldType::Real,1,{},Entity::Region,{},{}});
    for (auto& material : c.materials) {
        material.properties.push_back({"electrical_conductivity",{{8},"S/m"}});
        material.properties.push_back({"current_source",{{9},"A/m^3"}});
    }
    c.materials[0].properties.push_back({"heat_source",{{2,3},"W/m^3"}});
    const auto voltage = compile(m,{"plate","voltage",{}});
    check(voltage.conductivity[1][0] == 8 && voltage.source[0] == 9 && voltage.boundaries.empty()
          && compile(m,heat,1).source[0] == 3,"Physics-specific material overrides");
    Component wire = c;
    wire.name = "wire";
    wire.fields = {{"potential","electric","V",FieldType::Algebra,5,"A_gamma",Entity::Region,{},{}}};
    wire.materials = {{"metal","all",{{"conductivity",{{4},"S/m"}},{"source",{{2},"A/m^3"}}}}};
    wire.conditions = {{"potential","left","fixed",{{1,2,3,4,5},"V"},{},{}},
                       {"potential","right","flux",{{6},"A/m^2"},{},{}}};
    m.components.push_back(wire);
    const auto electric = compile(m,{"wire","potential",{}},4);
    check(electric.boundaries[0].value == 5 && electric.source[1] == 2,"Study and algebra coordinate");
}

void errors() {
    const auto invalid = [](auto change, std::string_view error = {}) {
        auto m = sample();
        change(m.components.front());
        rejects([&]{compile(m,heat);},error);
    };
    invalid([](auto& c){ c.mesh.cells[0].nodes[2] = 8; },"index");
    invalid([](auto& c){ c.mesh.vertices[0][1] = std::numeric_limits<double>::infinity(); },"Nonfinite");
    invalid([](auto& c){ c.mesh.boundary[0].nodes = {0,2}; },"incidence");
    invalid([](auto& c){ c.mesh.boundary.clear(); c.mesh.interfaces[0].nodes = {0,1}; },"incidence");
    invalid([](auto& c){ c.mesh.boundary.push_back(c.mesh.boundary[0]); },"repeated");
    invalid([](auto& c){ c.selections.push_back(c.selections[0]); },"duplicate");
    invalid([](auto& c){ c.materials.pop_back(); },"coverage");
    invalid([](auto& c){ c.materials[1].selection = "all"; },"Overlapping");
    invalid([](auto& c){ c.materials[0].properties[0].data.values = {1,2,2,1}; },"positive definite");
    invalid([](auto& c){ c.materials[0].properties[0].data.unit = "S/m"; });
    invalid([](auto& c){ c.materials[0].properties[1].data.unit = "W/m^2"; });
    invalid([](auto& c){ c.fields[0].selection = "first"; },"full region");
    invalid([](auto& c){ c.fields[0].width = 1; },"Complex");
    invalid([](auto& c){ c.conditions[1].selection = "joint"; },"entity");
    invalid([](auto& c){ c.conditions[1].selection = "bottom"; },"Overlapping");
    invalid([](auto& c){ c.conditions[1].value.unit = "K"; });
    invalid([](auto& c){ c.conditions[2].coefficient.values = {-1}; },"Robin");
    invalid([](auto& c){ c.conditions[3].value = {{2},"K"}; },"Unexpected");
    invalid([](auto& c){ c.conditions[4].coefficient.values = {1,-1}; },"contact");
    invalid([](auto& c){ c.conditions[0].field = "missing"; },"Unknown");
    const auto model = sample();
    rejects([&]{compile(model,heat,2);},"coordinate");
    rejects([&]{compile(model,{"plate","trace",{}});},"region");
    rejects([&]{compile(model,heat,0,[]{throw std::runtime_error("Cancelled");});},"Cancelled");
    auto limited = heat;
    limited.limits.maxCells = 1;
    rejects([&]{compile(model,limited);},"limit");
}
} // namespace

int main() {
    try {
        units();
        selections();
        compilation();
        errors();
        std::cout << checks << " model checks passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
