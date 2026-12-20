#pragma once
#include "penta/scene.hpp"
#include <cmath>
#include <map>
#include <stdexcept>
#include <string_view>

namespace penta::mp::cell {
// A host supplies a straight triangle or tetrahedral mesh. The interpretation
// of coordinates (e.g. micrometres or a normalised channel) is study specific.
struct Input {
    std::string mode;
    scene::Mesh mesh;
    std::map<std::string,double> parameters;
    scene::Check check; // throw from here to cancel
    double get(const std::string& name,double fallback) const {
        const auto it=parameters.find(name);
        const double v=it==parameters.end()?fallback:it->second;
        if (!std::isfinite(v)) throw std::invalid_argument("Expected a finite value for "+name);
        return v;
    }
    void poll() const {if(check)check();}
    void keys(std::initializer_list<std::string_view> allowed) const {
        for (const auto& [key,value]:parameters) {
            bool found=false;
            for (auto name:allowed) if(key==name){found=true;break;}
            if (!found || !std::isfinite(value)) throw std::invalid_argument("Invalid "+mode+" option "+key);
        }
    }
};
struct Output {
    // Nodal scalar fields share a common time axis in seconds.
    std::vector<scene::Field> fields;
    std::map<std::string,double> metrics;
    std::map<std::string,std::vector<double>> traces;
};
Output ions(const Input&);
Output membrane(const Input&);
Output domain(const Input&);
Output motion(const Input&);
enum class Family { ions, membrane, volume };
Family family(std::string_view mode);
// Host entry point with mesh and result validation.
Output simulate(const Input&);
} // namespace penta::mp::cell
