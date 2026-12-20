#include "penta/builder_catalog.hpp"
#include <algorithm>
#include <iostream>
#include <set>
#include <stdexcept>

using namespace penta::mp::builder;

namespace {
void check(bool ok, const std::string& reason) {
    if (!ok) throw std::runtime_error(reason);
}

Model sequence(std::initializer_list<std::string_view> ids) {
    Model m;
    for (auto id : ids) m.steps.push_back(preset(id,m));
    check(parse(source(m))==m,"generated model did not round-trip");
    return m;
}

std::string option(const Step& s, const std::string& key) {
    for (const auto& [k,v] : s.options) if (k==key) return v;
    return {};
}

void catalogue() {
    std::set<std::string> ids;
    for (const auto& p : presets()) {
        check(ids.insert(p.id).second,"duplicate preset "+p.id);
        const Step step=preset(p.id,{});
        check(group(step)==p.group,"incorrect group for "+p.id);
        check(!title(step).empty() && !guidance(step).empty(),"missing description for "+p.id);
        const auto args=arguments(step,{});
        check(args.size()==step.args.size(),"incorrect argument count for "+p.id);
        for (size_t i=0; i<args.size(); ++i)
            check(!args[i].label.empty() && args[i].initial==step.args[i],"invalid argument descriptor for "+p.id);
        std::set<std::string> keys;
        for (const auto& item : settings(step,{})) {
            check(keys.insert(item.key).second,"duplicate setting "+p.id+"/"+item.key);
            check(!item.label.empty() && !item.initial.empty(),"missing setting default for "+p.id);
        }
        for (const auto& [key,value] : step.options)
            check(!value.empty() && keys.contains(key),"unrecognised preset option "+p.id+"/"+key);
        const Model model{{step},{}};
        check(parse(source(model))==model,"invalid expression in "+p.id);
    }
    bool rejected=false;
    try { (void)preset("not_a_preset",{}); } catch (const std::invalid_argument&) { rejected=true; }
    check(rejected,"unknown preset was silently accepted");
}

void planarModel() {
    auto model=sequence({"cadrectangle","caddisk","caddifference","cadmesh","mpmodel","mpcomponent",
                         "region","boundary","material","heat_transfer","fixed","transient","mpsolve","mpplot"});
    const auto& steps=model.steps;
    check(steps[2].args[0]==steps[0].name && steps[2].args[1]==steps[1].name,"reversed subtraction");
    check(steps[3].args[0]==steps[2].name && steps[5].args[2]==steps[3].name,"lost geometry to mesh connection");
    check(steps[8].args[2]==steps[6].args[1],"material not linked to region");
    check(steps[10].args[2]==steps[7].args[1] && option(steps[10],"unit")=="\"K\"","heat boundary condition");
    check(option(steps[11],"type")=="\"transient\"" && option(steps[11],"step")=="0.05","time settings");
    check(steps[12].args[0]==steps[11].name && steps[13].args[0]==steps[12].name,"result references");
    check(preset("boundary",model).args[1]!=steps[7].args[1],"duplicate selection name");
    check(preset("cadrectangle",model).name!=steps[0].name,"duplicate output variable");
    check(option(preset("mpweak",model),"dz").empty(),"z derivative present on XY mesh");
    auto selection=preset("boundary",model);
    selection.options={{"tags","[1,2]"}};
    model.steps.push_back(selection);
    check(parse(source(model))==model,"explicit tag selection lost");
}

void spaceModel() {
    auto model=sequence({"cadbox","cadmesh","mpmodel","mpcomponent","region","boundary","elastic",
                         "solid_mechanics","fixed","stationary","mpsolve","mpprobe"});
    check(option(model.steps[7],"mode")=="\"3d\"","3D solid default mode");
    check(model.steps[8].options.empty(),"clamp has inappropriate scalar value");
    check(model.steps.back().args[1]=="[0.5,0.5,0.5]","3D probe point");
    check(option(preset("velocity",model),"value")=="[1,0,0]","3D inlet vector");
    auto weak=sequence({"caddisk","cadextrude","cadmesh","mpmodel","mpcomponent","boundary",
                        "mpunknown","mpweak","mpessential","mpweaksolve"});
    check(option(weak.steps[7],"dz")=="\"u_z\"","missing 3D weak derivative");
    check(weak.steps[8].args[2]==weak.steps[5].args[1],"essential condition targets wrong boundary");
}

void explicitFields() {
    const auto model=parse(R"p(
record m=mpmodel("Thermal field");
m=mpfield(m,"T","heat");
)p");
    const auto properties=settings(model.steps.back(),{});
    const auto unit=std::find_if(properties.begin(),properties.end(),[](const auto& p){ return p.key=="capacity_unit"; });
    check(unit!=properties.end() && unit->initial=="\"J/(m^3*K)\"","incorrect default thermal storage unit");
    const auto flow=sequence({"mpmodel","laminar_flow","transient"});
    check(!option(flow.steps.back(),"times").empty() && option(flow.steps.back(),"end_time").empty(),
          "flow requires an output time vector");
}

void namedInputs() {
    const auto model=parse(R"p(
record part=cadrectangle(0,0,1,1);
record mesh1=cadmesh(part,0.12);
record base=mpmodel("Layer");
base=mpcomponent(base,"layer",mesh1);
base=mpselect(base,"faces","boundary");
base=mpphysics(base,"electric_currents","potential",options(conductivity=2));
base=mpphysics(base,"heat_transfer","temperature",options(conductivity=1));
)p");
    const auto couple=preset("joule_heating",model);
    check(couple.name=="base" && couple.args[0]=="base","model name not preserved");
    check(couple.args[2]=="\"potential\"" && couple.args[3]=="\"temperature\"","incorrect coupling direction");
    const auto study=preset("stationary",model);
    check(study.args[1]=="\"potential,temperature\"","study fields lost their declaration order");
    const auto args=arguments(preset("fixed",model),model);
    check(args.at(2).choices==std::vector<std::string>{"\"faces\""},"selection list missing named boundary");
    const auto sweep=sequence({"mpmodel","mpparameter","heat_transfer","stationary","mpsweep"});
    check(option(sweep.steps[2],"conductivity")==sweep.steps[1].args[1],"parameter not bound");
    check(sweep.steps[4].args[3]==sweep.steps[3].name,"sweep study reference");
}
} // namespace

int main() {
    try {
        catalogue();
        planarModel();
        spaceModel();
        namedInputs();
        explicitFields();
        std::cout<<"Model presets checked: "<<presets().size()<<'\n';
        return 0;
    } catch (const std::exception& ex) {
        std::cerr<<ex.what()<<'\n';
        return 1;
    }
}
