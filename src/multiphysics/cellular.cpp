#include "penta/cell_host.hpp"
#include "penta/cell_motion.hpp"
#include "penta/resolved_ions.hpp"
#include <algorithm>
#include <set>

namespace penta::mp::cell {
Family family(std::string_view mode) {
    if(mode=="nernst" || mode=="diffusion" || mode=="double_layer" ||
       mode=="pnp" || mode=="electroosmosis" || mode=="electrode") return Family::ions;
    if(mode=="passive" || mode=="voltage_clamp" || mode=="hodgkin_huxley" ||
       mode=="markov") return Family::membrane;
    if(mode=="resolved" || mode=="calcium" || mode=="nucleus" || mode=="branched" ||
       mode=="coupled" || mode=="swelling") return Family::volume;
    throw std::invalid_argument("Unknown ionic, membrane or cellular study mode.");
}

Output simulate(const Input& in,const PatchKinetics& kinetics) {
    in.poll();
    const auto kind=family(in.mode);
    if(kinetics && in.mode!="branched" && in.mode!="coupled" && in.mode!="swelling")
        throw std::invalid_argument("Custom face kinetics require a membrane in a volume study.");
    const auto& m=in.mesh;
    if(m.dimension!=(kind==Family::volume?3:2))
        throw std::invalid_argument(kind==Family::volume?"Use a tetrahedral cell volume.":"Use a triangular display or membrane patch mesh.");
    if(m.points.size()>250000 || m.cells.size()>1000000 || m.faces.size()>3000000)
        throw std::length_error("Reduce the cellular study mesh size.");
    scene::Geometry geometry(m,in.check);
    std::vector<bool> used(m.points.size());
    for(const auto& c:m.cells) for(int j=0;j<=m.dimension;++j) used[c[j]]=true;
    if(std::find(used.begin(),used.end(),false)!=used.end())
        throw std::invalid_argument("Remove unused mesh vertices before simulation.");
    Output out;
    switch(kind) {
    case Family::ions: out=ions(in); break;
    case Family::membrane: out=membrane(in); break;
    case Family::volume:
        out=in.mode=="resolved"?resolved(in):
            in.mode=="swelling"?motionWithKinetics(in,kinetics):domainWithKinetics(in,kinetics);
        break;
    }
    if(out.fields.empty()) throw std::runtime_error("Study returned no fields.");
    std::set<std::string> names;
    for(const auto& f:out.fields) {
        in.poll();
        if(f.name.empty() || !names.insert(f.name).second || f.unit.empty() ||
           f.times!=out.fields.front().times) throw std::runtime_error("Inconsistent cellular field metadata.");
        geometry.validate(f);
    }
    for(const auto& [name,value]:out.metrics)
        if(name.empty() || !std::isfinite(value)) throw std::runtime_error("Invalid study diagnostic "+name);
    for(const auto& [name,data]:out.traces)
        if(name.empty() || data.empty() || !std::all_of(data.begin(),data.end(),[](double x){return std::isfinite(x);}))
            throw std::runtime_error("Invalid study trace "+name);
    return out;
}
Output simulate(const Input& in) {return simulate(in,{});}
} // namespace penta::mp::cell
