#include "penta/builder_catalog.hpp"
#include <algorithm>
#include <stdexcept>

namespace penta::mp::builder {
namespace {
using Strings = std::vector<std::string>;
using Options = std::vector<std::pair<std::string,std::string>>;
using View = std::string_view;

std::string quote(View value) { return "\"" + std::string(value) + "\""; }
std::string unquote(const std::string& value) {
    return value.size() >= 2 && value.front() == '"' && value.back() == '"'
        ? value.substr(1,value.size()-2) : value;
}
std::string arg(const Step& s, size_t i) { return i < s.args.size() ? s.args[i] : ""; }
std::string option(const Step& s, View key) {
    for (const auto& [name,value] : s.options) if (name == key) return value;
    return {};
}
bool oneOf(View value, std::initializer_list<View> list) {
    return std::find(list.begin(),list.end(),value) != list.end();
}

struct Shape { std::string call, title; Strings labels, defaults; };
const std::vector<Shape>& shapes() {
    static const std::vector<Shape> list{
        {"cadrectangle","Rectangle",{"Origin x","Origin y","Width","Height"},{"0","0","1","1"}},
        {"caddisk","Disk",{"Centre x","Centre y","Radius"},{"0.5","0.5","0.2"}},
        {"cadellipse","Ellipse",{"Centre x","Centre y","Radius x","Radius y"},{"0.5","0.5","0.3","0.2"}},
        {"cadpolygon","Polygon",{"Vertices [x, y]"},{"[0,0;1,0;0,1]"}},
        {"cadbox","Box",{"Origin x","Origin y","Origin z","Width","Depth","Height"},{"0","0","0","1","1","1"}},
        {"cadsphere","Sphere",{"Centre x","Centre y","Centre z","Radius"},{"0.5","0.5","0.5","0.3"}},
        {"cadcylinder","Cylinder",{"Base x","Base y","Base z","Radius","Height"},{"0.5","0.5","0","0.2","1"}},
        {"cadcone","Cone",{"Base x","Base y","Base z","Base radius","Top radius","Height"},{"0","0","0","0.5","0","1"}},
        {"cadtorus","Torus",{"Centre x","Centre y","Centre z","Major radius","Minor radius"},{"0","0","0","1","0.25"}},
        {"cadunion","Union",{"First shape","Second shape"},{}},
        {"cadintersect","Intersection",{"First shape","Second shape"},{}},
        {"caddifference","Difference",{"Base shape","Tool shape"},{}},
        {"cadfragment","Partition",{"First shape","Second shape"},{}},
        {"cadtranslate","Translate",{"Shape","Shift x","Shift y","Shift z"},{"","1","0","0"}},
        {"cadscale","Scale",{"Shape","Scale factor"},{"","2"}},
        {"cadrotate","Rotate",{"Shape","Origin x","Origin y","Origin z","Axis x","Axis y","Axis z","Angle (rad)"},{"","0","0","0","0","0","1","acos(-1)/2"}},
        {"cadextrude","Extrude",{"Shape","Length x","Length y","Length z"},{"","0","0","1"}},
        {"cadfillet","Fillet",{"Shape","Radius"},{"","0.05"}},
        {"cadchamfer","Chamfer",{"Shape","Distance"},{"","0.05"}},
        {"cadread","Import geometry",{"STEP, IGES or BREP path"},{"\"part.step\""}}
    };
    return list;
}
const Shape* shape(View call) {
    for (auto& item : shapes()) if (item.call == call) return &item;
    return nullptr;
}
bool geometry(View call) {
    return call.starts_with("cad") && !oneOf(call,{"cadmesh","cadplot","cadgroups","cadmeshwrite","cadwrite"});
}

struct Interface {
    std::string kind, title, field, equation;
    Options defaults;
};
const std::vector<Interface>& interfaces() {
    static const std::vector<Interface> list{
        {"heat_transfer","Heat transfer","T",
         "C ∂T/∂t + C v·∇T − ∇·(k ∇T) = Q\nTemperature in K. Conductivity in W/(m·K), storage in J/(m³·K) and heat source in W/m³.",
         {{"conductivity","1"},{"source","10"},{"capacity","1"},{"initial","300"}}},
        {"electric_currents","Electric currents","V",
         "∇·J = S,   J = −σ ∇V\nPotential in V, conductivity in S/m and current source in A/m³.",
         {{"conductivity","1"},{"source","0"}}},
        {"electrostatics","Electrostatics","phi",
         "−∇·(ε ∇φ) = ρ\nPotential in V, permittivity in F/m and charge density in C/m³.",
         {{"permittivity","8.8541878128e-12"},{"charge_density","0"}}},
        {"transport_diluted_species","Diluted species","c",
         "∂c/∂t + ∇·(−D ∇c + v c − μ c ∇V) = R\nConcentration in mol/m³, diffusivity in m²/s, velocity in m/s. Specify mobility and potential together.",
         {{"diffusivity","0.1"},{"initial","1"}}},
        {"chemical_reaction","Chemical reaction","c",
         "∂c/∂t − ∇·(D ∇c) = R\nEnter a source law in mol/(m³·s). A negative rate consumes the species.",
         {{"source","\"-c\""},{"initial","1"}}},
        {"membrane_transport","Membrane transport","s",
         "∂s/∂t − ∇ₛ·(D ∇ₛs) = R\nChoose an interface or exterior boundary. Surface amount in mol/m² and rate in mol/(m²·s).",
         {{"diffusivity","0.01"},{"initial","1"}}},
        {"general_form_pde","General form PDE","u",
         "C ∂u/∂t + ∇·(−D ∇u + F) = S\nUse coherent SI units. Quote laws such as \"1+x\". A derivative of u in the x direction is u_x.",
         {{"unit","\"1\""},{"source_unit","\"1/s\""},{"diffusion","1"},{"source","\"1+x\""}}},
        {"coefficient_form_pde","Coefficient form PDE","u",
         "C ∂u/∂t + ∇·(−c ∇u − α u + γ) + β·∇u + a u = f\nUse coherent SI units for every term. The field and source units set the dimensions of the coefficients.",
         {{"unit","\"1\""},{"source_unit","\"1/s\""},{"c","1"},{"a","1"},{"f","1"}}},
        {"creeping_flow","Creeping flow","flow",
         "−∇·(2μ ε(v)) + ∇p = f,   ∇·v = 0\nStationary Stokes balance. Use a fluid material with density in kg/m³ and dynamic viscosity in Pa·s.",
         {}},
        {"laminar_flow","Laminar flow","flow",
         "ρ(∂v/∂t + v·∇v) − ∇·(2μ ε(v)) + ∇p = f,   ∇·v = 0\nVelocity in m/s and pressure in Pa. Assign a fluid material. The default wall condition is no slip.",
         {}},
        {"solid_mechanics","Solid mechanics","u",
         "−∇·σ = b\nStatic equilibrium. Displacement in m, stress in Pa and body force in N/m³. Assign elastic moduli and restrain rigid motions.",
         {}}
    };
    return list;
}
std::string idOf(const Step& s) {
    if (s.call.empty()) return s.type == "real" ? "scalar" : s.type == "string" ? "formula" : "variable";
    if (s.call == "mpphysics" || s.call == "mpcouple" || s.call == "mpcoupling") return unquote(arg(s,1));
    if (s.call == "mpselect") return unquote(arg(s,2));
    if (s.call == "mpboundary") return unquote(arg(s,3));
    if (s.call == "mpstudy") return option(s,"type") == "\"transient\"" ? "transient" : "stationary";
    if (s.call == "mpmaterial") {
        if (!option(s,"dynamic_viscosity").empty()) return "fluid";
        if (!option(s,"young_modulus").empty() || !option(s,"shear_modulus").empty()) return "elastic";
        return "material";
    }
    return s.call;
}
const Preset* lookup(View id) {
    for (const auto& item : presets()) if (item.id == id) return &item;
    return nullptr;
}

void append(Strings& values, const std::string& value) {
    if (!value.empty() && std::find(values.begin(),values.end(),value) == values.end()) values.push_back(value);
}
std::string last(const Strings& list, std::string fallback) {
    return list.empty() ? fallback : list.back();
}
std::string unique(const Strings& used, const std::string& base) {
    auto name = base;
    for (int n=2; std::find(used.begin(),used.end(),name) != used.end(); ++n) name = base + std::to_string(n);
    return name;
}
struct Context {
    Strings names, labels, shapes, meshes, models, materials, regions, boundaries, facets;
    Strings fields, unknowns, params, studies, results;
    std::vector<std::pair<std::string,std::string>> kinds;
    bool space = false;

    explicit Context(const Model& context) {
        // Track geometry dimension through operations and explicit mesh links.
        std::vector<std::pair<std::string,bool>> dims;
        auto dim = [&](const std::string& name) {
            for (auto p=dims.rbegin(); p!=dims.rend(); ++p) if (p->first == name) return p->second;
            return space;
        };
        for (const auto& s : context.steps) {
            const auto& call = s.call;
            append(names,s.name);
            if (geometry(call)) {
                append(shapes,s.name);
                if (oneOf(call,{"cadbox","cadsphere","cadcylinder","cadcone","cadtorus","cadextrude","cadrevolve","cadloft","cadsweep"})) space=true;
                else if (oneOf(call,{"cadrectangle","caddisk","cadellipse","cadpolygon"})) space=false;
                else space=dim(arg(s,0));
                dims.emplace_back(s.name,space);
            }
            if (call == "cadmesh") {
                append(meshes,s.name);
                space=dim(arg(s,0)) || arg(s,0).starts_with("cadbox(") || arg(s,0).starts_with("cadsphere(") || arg(s,0).starts_with("cadcylinder(");
                if (option(s,"mode") == "\"volume\"") space=true;
                if (option(s,"mode") == "\"planar\"") space=false;
                dims.emplace_back(s.name,space);
            }
            if (call == "mpmodel" || call == "mpcomponent") {
                append(models,s.name);
                if (call == "mpcomponent") space=dim(arg(s,2));
                materials.clear(); regions.clear(); boundaries.clear(); facets.clear();
                fields.clear(); unknowns.clear(); kinds.clear();
            }
            if (call == "mpselect") {
                if (arg(s,2) == "\"region\"") append(regions,arg(s,1));
                if (arg(s,2) == "\"boundary\"") append(boundaries,arg(s,1));
                if (arg(s,2) == "\"interface\"") append(facets,arg(s,1));
            }
            if (call == "mpmaterial") append(materials,arg(s,1));
            if (call == "mpparameter") append(params,arg(s,1));
            if (call == "mpunknown") append(unknowns,arg(s,1));
            if (call == "mpphysics" || call == "mpfield") {
                auto field=arg(s,call == "mpphysics" ? 2 : 1);
                append(fields,field);
                kinds.emplace_back(field,unquote(arg(s,call == "mpphysics" ? 1 : 2)));
            }
            if (call == "mpstudy") append(studies,s.name);
            if (oneOf(call,{"mpsolve","mpweaksolve","mpions","mpmembrane","mpcell","mpresult","mpload","mpresume","mpsweep","mpdynamics","mpfsi"})) append(results,s.name);
            if (oneOf(call,{"mpselect","mpcomponent","mpmaterial","mpparameter","mpunknown","mpfield","mpphysics"}))
                append(labels,unquote(arg(s,call == "mpphysics" ? 2 : 1)));
        }
    }

    std::string field(std::initializer_list<View> types, const std::string& fallback) const {
        for (auto it=kinds.rbegin(); it!=kinds.rend(); ++it) if (oneOf(it->second,types)) return it->first;
        return quote(fallback);
    }
    std::string kind(const std::string& name) const {
        for (const auto& pair : kinds) if (pair.first == name) return pair.second;
        return {};
    }
    std::string label(const std::string& base) const { return quote(unique(labels,base)); }
    std::string studyFields() const {
        std::string list;
        for (const auto& f : fields) {
            if (!list.empty()) list += ',';
            list += unquote(f);
        }
        return quote(list.empty() ? "T" : list);
    }

    bool flowStudy(const std::string& selected) const {
        const auto list=","+unquote(selected)+",";
        for (const auto& [name,physics] : kinds)
            if (oneOf(physics,{"creeping_flow","laminar_flow"}) && list.find(","+unquote(name)+",")!=std::string::npos)
                return true;
        return false;
    }
};
} // namespace

const std::vector<Preset>& presets() {
    static const auto list = [] {
        std::vector<Preset> p{
            {"scalar","Parameters","Real parameter"},
            {"variable","Variables","Matrix expression"},
            {"formula","Functions","Formula string"},
            {"mpmodel","Component","New model"},
            {"mpcomponent","Component","Mesh component"}
        };
        for (const auto& item : shapes()) p.push_back({item.call,"Geometry",item.title});
        p.insert(p.end(),{
            {"cadmesh","Mesh","Generate mesh"},
            {"cadgroups","Mesh","Inspect mesh tags"},
            {"region","Selections","Region"},
            {"boundary","Selections","Boundary"},
            {"interface","Selections","Interior interface"},
            {"vertex","Selections","Vertices"},
            {"edge","Selections","Edges"},
            {"material","Materials","Material assignment"},
            {"fluid","Materials","Fluid material"},
            {"elastic","Materials","Elastic material"},
            {"mpproperty","Materials","Material property"},
            {"mpparameter","Parameters","Model parameter"}
        });
        for (const auto& item : interfaces()) p.push_back({item.kind,"Physics",item.title});
        p.insert(p.end(),{
            {"mpfield","Physics","Field"},
            {"mpequation","Physics","Balance equation"},
            {"mpunknown","Physics","Weak form unknown"},
            {"mpweak","Physics","Weak form residual"},
            {"fixed","Boundary Conditions","Fixed value"},
            {"flux","Boundary Conditions","Inward flux"},
            {"insulated","Boundary Conditions","Insulation"},
            {"robin","Boundary Conditions","Convective exchange"},
            {"periodic","Boundary Conditions","Periodic pair"},
            {"no_slip","Boundary Conditions","No slip"},
            {"velocity","Boundary Conditions","Prescribed velocity"},
            {"traction","Boundary Conditions","Traction"},
            {"pressure","Boundary Conditions","Pressure"},
            {"displacement","Boundary Conditions","Prescribed displacement"},
            {"mpinterface","Boundary Conditions","Interior condition"},
            {"mpessential","Boundary Conditions","Weak form essential value"},
            {"joule_heating","Multiphysics Couplings","Joule heating"},
            {"thermal_expansion","Multiphysics Couplings","Thermal expansion"},
            {"fluid_transport","Multiphysics Couplings","Fluid transport"},
            {"mpreaction","Multiphysics Couplings","Reaction rate"},
            {"stationary","Studies","Stationary study"},
            {"transient","Studies","Time dependent study"},
            {"mpsolve","Studies","Solve study"},
            {"mpsweep","Studies","Parameter sweep"},
            {"mpweaksolve","Studies","Solve weak form"},
            {"mpions","Studies","Ionic transport"},
            {"mpmembrane","Studies","Membrane electrophysiology"},
            {"mpcell","Studies","Cellular transport"},
            {"cadplot","Results","Mesh plot"},
            {"mpplot","Results","Field plot"},
            {"mpresult","Results","Extract field"},
            {"mpprobe","Results","Point probe"},
            {"mpintegrate","Results","Integral"},
            {"mpaverage","Results","Mean value"},
            {"mpbalance","Results","Balance defect"},
            {"mpflux","Results","Outward flux"},
            {"display","Results","Display value"}
        });
        return p;
    }();
    return list;
}

Step preset(View id, const Model& context) {
    const auto* entry=lookup(id);
    if (!entry) throw std::invalid_argument("Unknown model preset " + std::string(id));
    const Context c(context);
    const auto model=last(c.models,"m");
    const auto grid=last(c.meshes,"grid");
    const auto field=last(c.fields,"\"T\"");
    const auto boundary=last(c.boundaries,"\"rim\"");
    const auto study=last(c.studies,"study");
    const auto result=last(c.results,"sol");
    const auto weak=last(c.unknowns,"\"u\"");
    const auto thermal=c.field({"heat_transfer","heat"},"T");
    const auto solid=c.field({"solid_mechanics"},"u");
    const auto flow=c.field({"creeping_flow","laminar_flow"},"flow");
    const auto potential=c.field({"electric_currents","electric"},"V");
    const auto declaration=[&](const std::string& name, Strings args, Options options={}, std::string type="record") {
        return Step{type,unique(c.names,name),std::string(id),std::move(args),std::move(options),{}};
    };
    const auto update=[&](View call, Strings args, Options options={}) {
        args.insert(args.begin(),model);
        return Step{"",model,std::string(call),std::move(args),std::move(options),{}};
    };
    if (id == "scalar") return {"real",unique(c.names,"lengthScale"),"",{"1"},{},{}};
    if (id == "variable") return {"matrix",unique(c.names,"coordinates"),"",{"[0,0;1,1]"},{},{}};
    if (id == "formula") return {"string",unique(c.names,"law"),"",{"\"1+x\""},{},{}};
    if (const auto* item=shape(id)) {
        Strings args=item->defaults;
        if (args.empty()) args={c.shapes.size()>1 ? c.shapes[c.shapes.size()-2] : last(c.shapes,"shapeA"),
                                c.shapes.size()>1 ? c.shapes.back() : "shapeB"};
        else if (args.front().empty()) args.front()=last(c.shapes,"shape");
        return declaration(std::string(id.substr(3)),std::move(args));
    }
    if (id == "cadmesh") return declaration("grid",{last(c.shapes,"rectangle"),"0.15"});
    if (id == "cadgroups") return declaration("groups",{grid,"\"boundary\""},{},"matrix");
    if (id == "mpmodel") return declaration("m",{"\"Model\""});
    if (id == "mpcomponent") return update(id,{c.label("domain"),grid},{{"length_unit","\"m\""}});
    if (entry->group == "Selections") {
        const auto label=id=="region" ? "body" : id=="boundary" ? "rim" : std::string(id)+"Set";
        return update("mpselect",{c.label(label),quote(id)});
    }
    if (id == "mpparameter") return update(id,{c.label("kappa"),"1","\"W/(m*K)\""});
    if (id == "mpproperty") return update(id,{last(c.materials,"\"medium\""),"\"thermal_conductivity\"","1","\"W/(m*K)\""});
    if (entry->group == "Materials") {
        Options material;
        if (id == "fluid") material={{"density","1000"},{"dynamic_viscosity","0.001"}};
        if (id == "elastic") material={{"young_modulus","2e9"},{"poisson_ratio","0.3"}};
        return update("mpmaterial",{c.label("medium"),last(c.regions,"\"body\"")},material);
    }
    for (const auto& item : interfaces()) {
        if (item.kind != id) continue;
        auto opts=item.defaults;
        const auto name=c.label(item.field);
        if (id == "solid_mechanics") opts.emplace_back("mode",c.space ? "\"3d\"" : "\"plane_strain\"");
        if (id == "chemical_reaction") opts.front().second=quote("-"+unquote(name));
        if (id == "membrane_transport") {
            opts.emplace_back("location",c.facets.empty() ? "\"boundary\"" : "\"interface\"");
            opts.emplace_back("selection",last(c.facets,boundary));
        }
        if (id == "heat_transfer" && !c.params.empty() && c.params.back()=="\"kappa\"")
            opts.front().second=c.params.back();
        return update("mpphysics",{quote(id),name},opts);
    }
    if (id == "mpfield") return update(id,{c.label("u"),"\"equation\""},{{"unit","\"1\""},{"source_unit","\"1/s\""}});
    if (id == "mpequation") return update(id,{last(c.fields,"\"u\"")},{{"diffusion","1"},{"source","\"1+x\""}});
    if (id == "mpunknown") return update(id,{c.label("u")},{{"initial","0"},{"unit","\"1\""}});
    if (id == "mpweak") {
        Options opts{{"value","\"-1\""},{"dx",quote(unquote(weak)+"_x")},{"dy",quote(unquote(weak)+"_y")}};
        if (c.space) opts.emplace_back("dz",quote(unquote(weak)+"_z"));
        return update(id,{weak},opts);
    }
    if (id == "mpessential") return update(id,{weak,boundary,"0"});
    if (id == "mpinterface") return update(id,{field,last(c.facets,"\"interfaceSet\""),"\"continuity\""});
    if (entry->group == "Boundary Conditions") {
        auto target=field;
        Options opts;
        if (oneOf(id,{"velocity","no_slip"})) target=flow;
        if (id == "displacement") target=solid;
        const auto kind=c.kind(target);
        const bool fluid=oneOf(kind,{"creeping_flow","laminar_flow"});
        const bool heat=oneOf(kind,{"heat","heat_transfer"}) || (kind.empty() && target=="\"T\"");
        const bool voltage=oneOf(kind,{"electric","electric_currents","electrostatics"});
        const bool species=oneOf(kind,{"chemical_reaction","transport_diluted_species"});
        const auto unit=heat ? "K" : voltage ? "V" : species ? "mol/m^3" : "1";
        if (id == "fixed" && kind!="solid_mechanics") opts={{"value",heat ? "300" : "0"},{"unit",quote(unit)}};
        if (id == "flux") opts={{"value","1"},{"unit",quote(heat?"W/m^2":species?"mol/(m^2*s)":kind=="electrostatics"?"C/m^2":voltage?"A/m^2":"m/s")}};
        if (id == "robin") opts={{"value",heat?"300":"0"},{"unit",quote(unit)},{"coefficient","1"},{"coefficient_unit",quote(heat?"W/(m^2*K)":kind=="electrostatics"?"F/m^2":voltage?"S/m^2":"m/s")}};
        if (id == "periodic") opts={{"paired",c.boundaries.size()>1 ? c.boundaries[c.boundaries.size()-2] : "\"opposite\""}};
        if (id == "velocity") opts={{"value",c.space?"[1,0,0]":"[1,0]"}};
        if (id == "displacement") opts={{"value",c.space?"[0.01,0,0]":"[0.01,0]"},{"unit","\"m\""}};
        if (id == "traction") opts={{"value",c.space?"[0,-1,0]":"[0,-1]"}};
        if (id == "pressure") opts={{"value","1"}};
        if (oneOf(id,{"traction","pressure"}) && !fluid) opts.emplace_back("unit","\"Pa\"");
        return update("mpboundary",{target,boundary,quote(id)},opts);
    }
    if (id == "joule_heating") return update("mpcouple",{quote(id),potential,thermal});
    if (id == "thermal_expansion") return update("mpcoupling",{quote(id),thermal,solid},{{"alpha","1e-5"},{"reference_temperature","300"}});
    if (id == "fluid_transport") return update("mpcoupling",{quote(id),flow,c.field({"heat_transfer","transport_diluted_species"},"T")});
    if (id == "mpreaction") {
        Strings species;
        for (const auto& [name,kind] : c.kinds)
            if (oneOf(kind,{"transport_diluted_species","chemical_reaction"})) species.push_back(unquote(name));
        const auto first=species.empty()?std::string("c"):species[0];
        return update(id,{quote(first+","+(species.size()>1?species[1]:"c2")),"[-1,1]",quote("0.1*"+first),"\"mol/(m^3*s)\""});
    }
    if (id == "stationary" || id == "transient") {
        Options opts;
        if (id == "transient") {
            opts={{"type","\"transient\""},{"step","0.05"}};
            if (c.flowStudy(c.studyFields())) opts.emplace_back("times","linspace(0,1,11)");
            else opts.emplace_back("end_time","1");
        }
        return {"record",unique(c.names,"study"),"mpstudy",{model,c.studyFields()},opts,{}};
    }
    if (id == "mpions") return declaration("sol",{grid,quote("nernst")});
    if (id == "mpmembrane") return declaration("sol",{grid,quote("passive")});
    if (id == "mpcell") return declaration("sol",{grid,quote("calcium")});
    if (id == "mpsolve") return declaration("sol",{study});
    if (id == "mpsweep") return declaration("sweep",{model,last(c.params,"\"kappa\""),"[1,2,3]",study});
    if (id == "mpweaksolve") return declaration("sol",{model},{{"method","\"newton\""}});
    if (id == "mpresult") return declaration("fieldResult",{result,field});
    if (id == "mpprobe") return declaration("samples",{result,c.space ? "[0.5,0.5,0.5]" : "[0.5,0.5]"},{},"matrix");
    if (id == "mpflux") return declaration("outwardFlux",{result,boundary},{},"real");
    if (oneOf(id,{"mpaverage","mpintegrate","mpbalance"})) return declaration("measurement",{result},{},"real");
    if (id == "cadplot") return {"","",std::string(id),{grid},{},{}};
    if (id == "mpplot") return {"","",std::string(id),{result},{},{}};
    if (id == "display") return {"","","display",{context.steps.empty() || context.steps.back().name.empty() ? result : context.steps.back().name},{},{}};
    throw std::invalid_argument("Missing defaults for " + std::string(id));
}

std::string group(const Step& s) {
    if (const auto* item=lookup(idOf(s))) return item->group;
    if (geometry(s.call)) return "Geometry";
    if (oneOf(s.call,{"mpboundary","mpinterface"})) return "Boundary Conditions";
    if (oneOf(s.call,{"mpcouple","mpcoupling","mptransfer","mpexchange","mplink"})) return "Multiphysics Couplings";
    if (oneOf(s.call,{"mpmotion","mpmovingtransport","mpale","mpdynamics","mpfsi","mpresume","mpconvergence","mpevent"})) return "Studies";
    if (oneOf(s.call,{"mpphysics","mpenergy","mpkinetics","mplaw","mpweakproduct"})) return "Physics";
    if (s.call.starts_with("mp") || s.name.empty()) return "Results";
    return s.type == "real" ? "Parameters" : "Variables";
}

std::string title(const Step& s) {
    const auto* item=lookup(idOf(s));
    const auto label=item ? item->title : s.call;
    if (s.call == "mpphysics") return label + " · " + unquote(arg(s,2));
    if (oneOf(s.call,{"mpboundary","mpinterface","mpessential"}))
        return label + " · " + unquote(arg(s,1)) + " on " + unquote(arg(s,2));
    if (oneOf(s.call,{"mpmodel","mpcomponent","mpfield","mpselect","mpmaterial","mpparameter","mpunknown","mpweak","mpequation"}))
        return label + " · " + unquote(arg(s,s.call == "mpmodel" ? 0 : 1));
    if (oneOf(s.call,{"mpcouple","mpcoupling"})) return label + " · " + unquote(arg(s,2)) + " → " + unquote(arg(s,3));
    if (s.call.empty()) return s.name;
    return s.name.empty() ? label : label + " · " + s.name;
}

std::string guidance(const Step& s) {
    const auto& call=s.call;
    const auto id=idOf(s);
    if (call == "mpphysics") for (auto& item : interfaces()) if (item.kind == id) return item.equation;
    if (call == "cadmesh") return "Choose the target edge length in geometry units. Smaller values refine the mesh. Use planar triangles or volume tetrahedra for the component.";
    if (call == "cadgroups") return "Inspect the tags after each geometry change. Each selection uses tags from the current mesh.";
    if (call == "caddifference") return "Subtract the tool from the base. Choose coplanar faces or two solids.";
    if (geometry(call)) return "Use one length unit throughout the geometry. Set its physical scale on the component. Rotation angles are in radians.";
    if (call == "mpcomponent") return "Bind a mesh to the model. For a 2D component, give both thickness and its unit. The default thickness is 1 m.";
    if (call == "mpselect") return "Select by positive tags or by [xmin,ymin,zmin,xmax,ymax,zmax] in mesh units. All vertices must be inside the box. Omit both filters to select all.";
    if (call == "mpmaterial") return "Assign one material to each region. Use SI units for fluid and solid properties. Specify a matching unit for conductivity and source.";
    if (call == "mpparameter") return "Use a quoted identifier in a coefficient law to bind this parameter. Its unit must be compatible with the law.";
    if (call == "mpboundary") {
        if (id=="fixed") return "Prescribe the field value and its unit. For a solid clamp omit both to fix every displacement component at zero.";
        if (id=="flux") return "Positive flux enters the component. Use W/m² for heat or A/m² for electric currents.";
        if (id=="robin") return "Inward flux = coefficient × (ambient − field). For heat, enter the ambient temperature in K and coefficient in W/(m²·K).";
        if (id=="velocity") return "Specify a velocity vector in m/s or use separate x, y and z laws for a spatial profile.";
        if (id=="traction" || id=="pressure") return "Give traction as a vector or pressure as a scalar in Pa. Positive pressure points inward.";
        return "Assign one condition per field and exterior face. Interior faces use an interface condition.";
    }
    if (call == "mpweak") return "∫ [v · value + ∇v · (dx, dy, dz)] dΩ = 0\nEnter coefficients of the test function v and its derivatives. Use u_x for ∂u/∂x. Omit dz in 2D.";
    if (call == "mpunknown") return "Set the trial field, support and initial value. Add its weak residual and any essential conditions, then solve the weak form.";
    if (call == "mpfield" && arg(s,2)=="\"heat\"") return "C ∂T/∂t − ∇·(k ∇T) = Q\nTemperature in K and storage in J/(m³·K). Set conductivity in W/(m·K) and source in W/m³ on the material.";
    if (call == "mpfield" && arg(s,2)=="\"electric\"") return "−∇·(σ ∇V) = S\nPotential in V. Set conductivity in S/m and source in A/m³ on the material.";
    if (call == "mpfield" || call == "mpequation") return "C ∂u/∂t + ∇·(−D ∇u + F) = S\nUse SI quantities. Supply a unit and source_unit for an equation field. Quote expressions such as \"1+x\".";
    if (call == "mpstudy") return id=="transient"
        ? "List fields in one quoted string. Use seconds for time and step size. At least one field needs storage. Initial values belong to the fields."
        : "List coupled fields in one quoted string such as \"V,T\". Define all material laws and boundary data before taking this model snapshot.";
    if (call == "mpions") return "Choose a 1D ionic profile. Supply a planar display mesh and SI settings. Use both permeability settings together for selective diffusion.";
    if (call == "mpmembrane") return "Independent patches on a planar mesh. Use ms, mV and µA/cm². Positive applied current enters the cell.";
    if (call == "mpcell") return "Use tetrahedra and seconds. Resolved PNP uses nm by default, other modes use µm. Nucleus and coupled modes require two nested volumes with a shared interface.";
    if (call == "mpsolve") return "Solve the selected study. Adding refinement settings requests a spatial convergence study for supported domain fields. Leave them empty for a single solve.";
    if (call == "mpsweep") return "Use a declared model parameter in the physics law and supply a vector of values in its declared unit.";
    if (id == "joule_heating") return "Q = −J · ∇V in W/m³. Include the electric potential and temperature in the same study.";
    if (id == "thermal_expansion") return "Free strain = α (T − T₀). The driver temperature is in K and α in 1/K.";
    if (id == "fluid_transport") return "Use the velocity solution to advect a temperature or concentration field. Include both in the study.";
    if (call == "mpprobe") return "Enter one position per matrix row, in metres. Points must lie inside the selected field support.";
    if (call == "mpplot") return "Choose a field and a one-based coordinate or time frame. The default frame is the final state.";
    if (call == "mpmodel") return "Create a named model. Attach a meshed component before defining selections or fields.";
    if (call.empty()) return "Use a Studio expression. Keep text in double quotes and preserve the order of operations.";
    return "Edit the Studio arguments below. Use double quotes for text and formulas. Run the script to check physical constraints.";
}

std::vector<Property> arguments(const Step& s, const Model& model) {
    const Context c(model);
    const auto& call=s.call;
    Strings labels;
    if (auto item=shape(call)) labels=item->labels;
    else if (call == "cadmesh") labels={"Shape","Target size"};
    else if (call == "cadgroups") labels={"Mesh","Entity"};
    else if (call == "cadplot") labels={"Mesh or shape","Target size"};
    else if (call == "mpmodel") labels={"Model title"};
    else if (call == "mpcomponent") labels={"Model","Component","Mesh"};
    else if (call == "mpselect") labels={"Model","Selection name","Entity"};
    else if (call == "mpparameter") labels={"Model","Parameter name","Value","Unit"};
    else if (call == "mpmaterial") labels={"Model","Material name","Region"};
    else if (call == "mpproperty") labels={"Model","Material","Property","Value or law","Unit"};
    else if (call == "mpfield") labels={"Model","Field name","Physics"};
    else if (call == "mpphysics") labels={"Model","Interface","Field name"};
    else if (call == "mpboundary") labels={"Model","Field","Boundary","Condition"};
    else if (call == "mpinterface") labels={"Model","Field","Interior","Condition"};
    else if (call == "mpunknown") labels={"Model","Unknown name"};
    else if (call == "mpweak") labels={"Model","Unknown"};
    else if (call == "mpessential") labels={"Model","Unknown","Boundary","Value"};
    else if (call == "mpequation") labels={"Model","Field"};
    else if (call == "mpreaction") labels={"Model","Fields","Stoichiometry","Rate law","Rate unit"};
    else if (call == "mpcouple" || call == "mpcoupling") labels={"Model","Coupling","Source field","Target field"};
    else if (call == "mpstudy") labels={"Model","Fields"};
    else if (oneOf(call,{"mpions","mpmembrane","mpcell"})) labels={"Mesh","Mode"};
    else if (call == "mpsolve") labels={"Study"};
    else if (call == "mpweaksolve") labels={"Model"};
    else if (call == "mpsweep") labels={"Model","Parameter","Values","Study"};
    else if (call == "mpresult") labels={"Solution","Field"};
    else if (call == "mpflux") labels={"Solution","Boundary"};
    else if (call == "mpprobe") labels={"Solution","Points (m)"};
    else if (oneOf(call,{"mpaverage","mpintegrate","mpbalance","mpplot"})) labels={"Solution"};
    else if (call.empty()) labels={"Expression"};
    std::vector<Property> result;
    for (size_t i=0; i<s.args.size(); ++i) {
        const auto key=std::to_string(i);
        const auto label=i<labels.size() ? labels[i] : "Argument "+std::to_string(i+1);
        Strings choices;
        if (oneOf(label,{"Shape","First shape","Second shape","Base shape","Tool shape"})) choices=c.shapes;
        else if (label=="Mesh") choices=c.meshes;
        else if (label=="Mode" && call=="mpions") choices={quote("nernst"),quote("diffusion"),quote("double_layer"),quote("pnp"),quote("electroosmosis"),quote("electrode")};
        else if (label=="Mode" && call=="mpmembrane") choices={quote("passive"),quote("voltage_clamp"),quote("hodgkin_huxley"),quote("markov")};
        else if (label=="Mode" && call=="mpcell") choices={quote("calcium"),quote("nucleus"),quote("branched"),quote("coupled"),quote("swelling"),quote("resolved")};
        else if (label=="Mesh or shape") { choices=c.meshes; choices.insert(choices.end(),c.shapes.begin(),c.shapes.end()); }
        else if (label=="Model") choices=c.models;
        else if (label=="Field" || label=="Source field" || label=="Target field") choices=c.fields;
        else if (label=="Fields") { choices=c.fields; if (c.fields.size()>1) append(choices,c.studyFields()); }
        else if (label=="Study") choices=c.studies;
        else if (label=="Solution") choices=c.results;
        else if (label=="Material") choices=c.materials;
        else if (label=="Parameter") choices=c.params;
        else if (label=="Unknown") choices=c.unknowns;
        else if (label=="Boundary") choices=c.boundaries;
        else if (label=="Interior") choices=c.facets;
        else if (label=="Region") choices=c.regions;
        else if (label=="Unit") choices={"\"1\"","\"m\"","\"s\"","\"K\"","\"V\"","\"W/(m*K)\"","\"S/m\"","\"W/m^3\"","\"A/m^3\""};
        else if (label=="Property") choices={"\"thermal_conductivity\"","\"electrical_conductivity\"","\"heat_source\"","\"current_source\""};
        else if (label=="Physics") choices={"\"heat\"","\"electric\"","\"equation\""};
        else if (label=="Entity") {
            choices={"\"region\"","\"boundary\"","\"interface\""};
            if (call=="mpselect") { choices.emplace_back("\"vertex\""); choices.emplace_back("\"edge\""); }
        }
        else if (label=="Condition" && call=="mpinterface") choices={"\"continuity\"","\"contact\""};
        else if (label=="Condition" || label=="Interface" || label=="Coupling") {
            const auto category=group(s);
            for (const auto& v : presets()) {
                if (v.group!=category || v.id.starts_with("mp")) continue;
                if (label=="Coupling" && (call=="mpcouple")!=(v.id=="joule_heating")) continue;
                append(choices,quote(v.id));
            }
        }
        result.push_back({key,label,s.args[i],std::move(choices)});
    }
    return result;
}

std::vector<Property> settings(const Step& s, const Model& model) {
    const Context c(model);
    const auto& call=s.call;
    const auto id=idOf(s);
    std::vector<Property> props;
    auto add=[&](std::string key, std::string label, std::string value, Strings choices={}) {
        props.push_back({std::move(key),std::move(label),std::move(value),std::move(choices)});
    };
    const Strings lengths{"\"m\"","\"mm\"","\"cm\"","\"um\""};
    const Strings units{"\"1\"","\"K\"","\"V\"","\"mol/m^3\"","\"mol/m^2\"","\"Pa\"","\"m\"","\"W/m^2\"","\"A/m^2\""};
    const Strings yesNo{"true","false"};
    const auto selections=[&] {
        auto options=c.regions;
        options.insert(options.end(),c.boundaries.begin(),c.boundaries.end());
        options.insert(options.end(),c.facets.begin(),c.facets.end());
        add("selection","Support",last(options,"\"body\""),options);
    };
    auto axes=[&](const std::string& key, const std::string& label) {
        for (auto axis : {"x","y","z"}) {
            if (axis==View("z") && !c.space) continue;
            add(key+axis,label+" "+axis,"0");
        }
    };
    if (call=="cadmesh") {
        add("mode","Mesh kind","\"auto\"",{"\"auto\"","\"planar\"","\"volume\"","\"surface\""});
        add("geometry_order","Geometry order","1",{"1","2"});
        add("optimize","Optimise","1",{"1","0"});
        add("refine_box","Refinement box","[0,0,-0.1,0.5,0.5,0.1,0.05]");
        add("region_map","Region tag map","[1,1]");
        add("boundary_map","Boundary tag map","[1,1]");
    } else if (call=="mpcomponent") {
        add("length_unit","Mesh length unit","\"m\"",lengths);
        if (!c.space) {
            add("thickness","Thickness","1");
            add("thickness_unit","Thickness unit","\"m\"",lengths);
        }
    } else if (call=="mpselect") {
        add("tags","Tag numbers","[1]");
        add("box","Selection box",c.space ? "[0,0,0,1,1,1]" : "[0,0,0,1,1,0]");
    } else if (call=="mpmaterial") {
        add("conductivity","Conductivity","1");
        add("conductivity_unit","Conductivity unit","\"W/(m*K)\"",{"\"W/(m*K)\"","\"S/m\""});
        add("source","Source","0");
        add("source_unit","Source unit","\"W/m^3\"",{"\"W/m^3\"","\"A/m^3\""});
        add("density","Density (kg/m³)","1000");
        add("dynamic_viscosity","Viscosity (Pa·s)","0.001");
        add("rheology","Rheology","\"newtonian\"",{"\"newtonian\"","\"power_law\"","\"carreau\"","\"bingham\""});
        add("index","Power index","1");
        add("time_constant","Time scale (s)","1");
        add("infinite_viscosity","Limit (Pa·s)","0.0005");
        add("yield_stress","Yield stress (Pa)","1");
        add("young_modulus","Young's E (Pa)","2e9");
        add("poisson_ratio","Poisson ratio","0.3");
        add("bulk_modulus","Bulk modulus (Pa)","2e9");
        add("shear_modulus","Shear modulus (Pa)","1e9");
    } else if (oneOf(call,{"mpunknown","mpweak","mpfield","mpphysics","mpequation"})) {
        const bool mechanics=id=="solid_mechanics";
        const bool flow=oneOf(id,{"creeping_flow","laminar_flow"});
        const bool heat=id=="heat_transfer";
        const bool electric=id=="electric_currents";
        const bool species=oneOf(id,{"transport_diluted_species","chemical_reaction","membrane_transport"});
        const bool pde=oneOf(id,{"general_form_pde","coefficient_form_pde"});
        if (mechanics || flow) {
            add("body_force","Load (N/m³)",c.space ? "[0,0,0]" : "[0,0]");
            if (flow) {
                add("initial_velocity","Initial v (m/s)",c.space ? "[0,0,0]" : "[0,0]");
                axes("force_","Load (N/m³)");
            } else {
                add("mode","Kinematics",c.space ? "\"3d\"" : "\"plane_strain\"",{"\"plane_strain\"","\"plane_stress\"","\"3d\""});
                add("formulation","Formulation","\"displacement\"",{"\"displacement\"","\"mixed\""});
                add("gravity","Gravity (m/s²)",c.space ? "[0,0,-9.81]" : "[0,-9.81]");
            }
        } else {
            if (call != "mpequation") selections();
            if (call=="mpweak" || call=="mpunknown" || call=="mpfield" || id=="membrane_transport") {
                Strings options{"\"region\"","\"interface\"","\"boundary\""};
                if (call=="mpweak" || call=="mpunknown") options.emplace_back("\"global\"");
                if (id=="membrane_transport") options.erase(options.begin());
                add("location","Location",options.front(),options);
            }
            if (call=="mpweak") {
                add("value","Test coefficient","\"-1\"");
                const auto field=unquote(arg(s,1));
                add("dx","Test derivative x",quote(field+"_x"));
                add("dy","Test derivative y",quote(field+"_y"));
                if (c.space) add("dz","Test derivative z",quote(field+"_z"));
            }
            if (pde || call=="mpunknown" || call=="mpfield" || id=="membrane_transport") {
                const auto unit=id=="membrane_transport" ? "mol/m^2"
                    : call=="mpfield" && arg(s,2)=="\"heat\"" ? "K"
                    : call=="mpfield" && arg(s,2)=="\"electric\"" ? "V" : "1";
                add("unit","Field unit",quote(unit),units);
                if (pde || id=="membrane_transport" || (call=="mpfield" && arg(s,2)=="\"equation\""))
                    add("source_unit","Source unit",id=="membrane_transport" ? "\"mol/(m^2*s)\"" : "\"1/s\"");
            }
            if (oneOf(call,{"mpunknown","mpphysics","mpfield"})) {
                const bool thermal=heat || (call=="mpfield" && arg(s,2)=="\"heat\"");
                const bool electrical=electric || (call=="mpfield" && arg(s,2)=="\"electric\"");
                add("initial",thermal ? "Initial T (K)" : electrical ? "Initial V (V)" : "Initial value",thermal ? "300" : "0");
                if (call!="mpunknown" && id!="electrostatics") {
                    add("capacity",thermal ? "Storage (J/m³/K)" : "Capacity","1");
                    add("capacity_unit","Capacity unit",thermal ? "\"J/(m^3*K)\"" : electrical ? "\"F/m^3\"" : "\"1\"");
                }
            }
            if (heat || electric) add("conductivity",heat ? "k (W/m/K)" : "σ (S/m)","1",c.params);
            if (id=="electrostatics") {
                add("permittivity","ε (F/m)","8.8541878128e-12");
                add("charge_density","Charge (C/m³)","0");
            }
            if (species) add("diffusivity","D (m²/s)","0.1");
            if (heat || id=="transport_diluted_species") axes("velocity_","Velocity (m/s)");
            if (id=="transport_diluted_species") {
                add("mobility","μ (m²/V/s)","1e-9");
                add("potential","Potential",c.field({"electric_currents","electrostatics"},"phi"),c.fields);
            }
            if (id=="general_form_pde" || call=="mpequation") {
                add("diffusion","Diffusion","1"); axes("flux_","Extra flux");
            }
            if (id=="coefficient_form_pde") {
                add("c","Diffusion c","1"); add("a","Reaction a","1"); add("f","Forcing f","1");
                axes("alpha_","α"); axes("beta_","β"); axes("gamma_","γ");
            }
            if (call=="mpequation" || heat || electric || species || id=="general_form_pde")
                add("source",heat ? "Heat (W/m³)" : electric ? "Source (A/m³)" : "Source","0");
            if (call=="mpequation") {
                add("material","Material",last(c.materials,"\"medium\""),c.materials);
                add("coordinate","Coordinate","1");
            }
        }
    } else if (call=="mpboundary" || call=="mpinterface") {
        const auto kind=c.kind(arg(s,1));
        const bool flow=oneOf(kind,{"creeping_flow","laminar_flow"});
        if (id=="periodic") add("paired","Opposite side",last(c.boundaries,"\"opposite\""),c.boundaries);
        if (id=="velocity" || (flow && id=="traction")) axes("","Component");
        if (!oneOf(id,{"periodic","no_slip","insulated"}) && call!="mpinterface") {
            add("value",id=="robin" ? "Ambient" : "Value","0");
            if (!flow) add("unit","Unit","\"K\"",units);
        }
        if (id=="robin" || call=="mpinterface") {
            add("coefficient","Coefficient","1");
            add("coefficient_unit","Coefficient unit","\"W/(m^2*K)\"");
        }
    } else if (id=="thermal_expansion") {
        add("alpha","Expansion (1/K)","1e-5");
        add("reference_temperature","Reference T (K)","300");
    } else if (call=="mpions") {
        const auto mode=unquote(arg(s,1));
        const bool pnp=oneOf(mode,{"pnp","double_layer","electroosmosis"});
        add("length","Profile length (m)",pnp?(mode=="electroosmosis"?"2e-7":"8e-8"):"1e-5");
        add("intervals","Profile intervals","160");
        add("temperature","Temperature (K)","298.15");
        if (mode=="nernst" || mode=="diffusion") {
            add("left","Left (mol/m³)","100");
            add("right","Right (mol/m³)","10");
        }
        if (mode=="nernst") {
            add("valence","Signed charge number","1");
            add("diffusivity","Diffusivity (m²/s)","1e-9");
            add("voltage","Imposed voltage (V)","0");
        } else {
            add("d_plus","D+ or oxidized (m²/s)","2e-9");
            add("d_minus","D− or reduced (m²/s)","1e-9");
        }
        if (mode=="diffusion") {
            add("permeability_plus","Cation permeability (m/s)","2e-4");
            add("permeability_minus","Anion permeability (m/s)","2e-5");
        }
        if (mode=="electrode") {
            add("oxidized","Oxidized (mol/m³)","1");
            add("reduced","Reduced (mol/m³)","1");
            add("overpotential","Overpotential (V)","0.05");
            add("exchange","Exchange current (A/m²)","1");
            add("alpha","Transfer coefficient","0.5");
        }
        if (pnp) {
            add("permittivity","Permittivity (F/m)","6.95e-10");
            add("bulk","Bulk cations (mol/m³)","1");
            if (mode=="pnp") {
                add("voltage","Voltage step (V)","0.05");
                add("z_plus","Cation charge","1");
                add("z_minus","Anion charge","-1");
                add("duration","Duration (s)","2e-6");
                add("steps","Time steps","40");
            } else add("zeta","Wall potential (V)","-0.025");
            if (mode=="double_layer") add("bias","Reservoir bias (V)","0");
            if (mode=="electroosmosis") {
                add("field","Axial field (V/m)","1000");
                add("viscosity","Viscosity (Pa s)","0.001");
                add("pressure_gradient","Pressure gradient (Pa/m)","0");
            }
        }
    } else if (call=="mpmembrane") {
        const auto mode=unquote(arg(s,1));
        const bool hh=mode=="voltage_clamp" || mode=="hodgkin_huxley";
        add("duration","Duration (ms)","10");
        add("dt","Maximum step (ms)","0.01");
        add("onset","Start (ms)",hh?"1":"0");
        add("offset","End (ms)",mode=="voltage_clamp"?"6":hh?"2":"10");
        add("cm","Capacitance (µF/cm²)","1");
        add("cm_gradient","Capacitance change","0");
        add("v0","Resting voltage (mV)","-65");
        if (mode=="voltage_clamp") add("command","Command (mV)","-20");
        else add("current","Applied current (µA/cm²)",hh?"20":mode=="markov"?"0":"1");
        add("g_leak","Leak (mS/cm²)",hh?"0.3":"0.1");
        add("e_leak","Leak reversal (mV)",hh?"-54.387":"-65");
        if (mode!="passive") {
            add("density","Channel density factor","1");
            add("density_gradient","Density change","0");
        }
        if (hh) {
            add("g_na","Sodium (mS/cm²)","120");
            add("e_na","Sodium reversal (mV)","50");
            add("g_k","Potassium (mS/cm²)","36");
            add("e_k","Potassium reversal (mV)","-77");
        } else if (mode=="markov") {
            add("g_max","Open conductance (mS/cm²)","1");
            add("e_rev","Reversal (mV)","0");
            add("open0","Initial open fraction","0");
            add("alpha","Opening rate (/ms)","0.4");
            add("beta","Closing rate (/ms)","0.1");
            add("alpha_slope","Opening slope (/mV)","0");
            add("beta_slope","Closing slope (/mV)","0");
            add("inactivate","Inactivation (/ms)","0");
            add("recover","Recovery (/ms)","0");
        }
    } else if (call=="mpcell") {
        const auto mode=unquote(arg(s,1));
        if(mode=="resolved") {
            add("length_scale","Metres per unit","1e-9");
            add("voltage","Right electrode (V)","0.025");
            add("bulk","Initial salt (mol/m³)","1");
            add("fixed_charge","Fixed charge (C/m³)","0");
            add("temperature","Temperature (K)","298.15");
            add("permittivity","Permittivity (F/m)","6.95e-10");
            add("diffusion","Cation D (m²/s)","1e-9");
            add("counter_diffusion","Anion D (m²/s)","1e-9");
            add("duration","Duration (s)","1e-7");
            add("steps","Time steps","40");
            add("frames","Frames with initial state","11");
            return props;
        }
        const bool active=oneOf(mode,{"coupled","branched","swelling"});
        add("length_scale","Metres per unit","1e-6");
        add("duration","Duration (s)",mode=="swelling"?"0.15":"0.05");
        add("steps","Time steps","60");
        add("frames","Frames with initial state","11");
        add("diffusion","Diffusivity (m²/s)","2e-10");
        add("initial","Cytoplasm (mol/m³)",active?"10":"1");
        add("gradient","Initial variation",active?"0.2":mode=="calcium"?"0.8":"0");
        if (mode=="nucleus") {
            add("nuclear_initial","Nucleus (mol/m³)","0.1");
            add("permeability","Envelope (m/s)","1e-5");
        }
        if (active) {
            add("capacitance","Capacitance (F/m²)","0.01");
            add("conductance","Conductance (S/m²)","1");
            add("voltage_initial","Initial voltage (V)","-0.065");
            add("heterogeneity","Channel variation","0.6");
            add("applied","Current (A/m²)","0");
            add("temperature","Temperature (K)","300");
            add("counter_diffusion","Counterion D (m²/s)","1.5e-10");
            add("bath_initial","Bath (mol/m³)","20");
            if (mode!="coupled") add("bath_ratio","Bath / cell volume","5");
        }
        if (mode=="swelling") {
            add("hydraulic","Water permeability (m/Pa/s)","2e-11");
            add("osmolyte_in","Inside (mol/m³)","300");
            add("osmolyte_out","Outside (mol/m³)","260");
            add("modulus","Modulus (Pa)","3e4");
            add("stiffness_gain","Stiffness gain","1");
            add("viscosity","Viscosity (Pa s)","0.001");
            add("stretch_gain","Strain sensitivity","20");
        }
    } else if (call=="mpstudy" || call=="mpweaksolve") {
        add("tolerance","Relative tolerance","1e-9");
        add("absolute_tolerance","Absolute tolerance","1e-12");
        add("max_iterations","Iteration limit","40");
        if (call=="mpweaksolve") {
            add("times","Output times (s)","[0,0.5,1]");
            add("method","Method","\"newton\"",{"\"newton\"","\"segregated\"","\"newton_krylov\"","\"petsc\""});
            add("degree","Quadrature degree","4");
            add("check_tangent","Check tangent","true",yesNo);
            add("adaptive","Adapt steps","true",yesNo);
        } else {
            add("type","Study type","\"transient\"",{"\"transient\"","\"nonlinear\"","\"domains\""});
            add("step","Time step (s)","0.05");
            if (c.flowStudy(arg(s,1))) {
                add("times","Output times (s)","linspace(0,1,11)");
                add("scheme","Time method","\"bdf2\"",{"\"backward_euler\"","\"bdf2\""});
                add("method","Nonlinear solve","\"newton\"",{"\"newton\"","\"picard\""});
                add("solver","Linear solve","\"auto\"",{"\"auto\"","\"direct\"","\"gmres\""});
            } else {
                add("order","Element order","1",{"1","2"});
                add("start_time","Start (s)","0"); add("end_time","End (s)","1");
                add("save_every","Save every n steps","1");
                add("method","Time method","\"backward_euler\"",{"\"backward_euler\"","\"bdf2\"","\"bdf\""});
                add("coupling","Coupling","\"fully_coupled\"",{"\"fully_coupled\"","\"one_way\"","\"segregated\""});
                add("jacobian","Jacobian","\"automatic\"");
            }
        }
    } else if (call=="mpsolve" || call=="mpconvergence") {
        add("refinement","Refinement","\"adaptive\"",{"\"adaptive\"","\"uniform\""});
        add("levels","Levels","3");
        add("spatial_rtol","Spatial tolerance","0.001");
        add("field","Monitor field",last(c.fields,"\"T\""),c.fields);
        add("quantity","Monitor","\"maximum\"",{"\"maximum\"","\"minimum\"","\"mean\"","\"integral\"","\"source\"","\"joule_power\"","\"flux\""});
        add("boundary","Flux boundary",last(c.boundaries,"\"rim\""),c.boundaries);
        add("indicator","Indicator","\"combined\"",{"\"combined\"","\"residual\"","\"jump\"","\"recovery\""});
    } else if (call=="mpsweep") {
        add("continuation","Continuation","true",yesNo);
    } else if (oneOf(call,{"mpplot","mpintegrate","mpaverage","mptrace","mpjump"})) {
        add("frame","Frame number","1");
        if (call=="mpplot") {
            add("field","Field",last(c.fields,"\"T\""),c.fields);
            add("coordinate","Coordinate","1");
            if (c.flowStudy(c.studyFields())) {
                add("quantity","Quantity","\"speed\"",{"\"pressure\"","\"speed\"","\"velocity_x\"","\"velocity_y\""});
                add("vectors","Vectors","\"velocity\"");
                add("max_arrows","Arrow limit","36");
            } else if (std::any_of(c.kinds.begin(),c.kinds.end(),[](const auto& k){return k.second=="solid_mechanics";})) {
                add("quantity","Quantity","\"von_mises\"",{"\"von_mises\"","\"displacement_x\"","\"displacement_y\""});
                add("deformation_scale","Deformation scale","1");
                add("show_original","Original mesh","true",yesNo);
            }
        }
    }
    if (call=="mpmaterial" || id=="solid_mechanics")
        add("material_model","Constitutive law","\"linear_elastic\"",{"\"linear_elastic\"","\"neo_hookean\"","\"mooney_rivlin\"","\"yeoh\"","\"ogden\""});
    return props;
}

} // namespace penta::mp::builder
