#include "penta/physics.hpp"
#include "penta/expression.hpp"
#include "model_detail.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace penta::mp {
namespace {
void require(bool ok,const std::string& reason) {
    if (!ok) throw std::invalid_argument(reason);
}

std::optional<double> literal(std::string_view text) {
    if (text.empty()) return {};
    if (text.front()=='+') text.remove_prefix(1);
    double value{};
    const auto end=text.data()+text.size();
    const auto [ptr,error]=std::from_chars(text.data(),end,value);
    if (ptr!=end || error==std::errc::invalid_argument) return {};
    require(error==std::errc{} && std::isfinite(value),"Expected a finite physics coefficient.");
    return value;
}

std::string decimal(double value) {
    char buffer[64];
    auto [end,error]=std::to_chars(buffer,buffer+sizeof(buffer),value);
    if (error!=std::errc{}) throw std::invalid_argument("Unrepresentable heat capacity.");
    return {buffer,end};
}

// Compose terms without changing user grouping. Assembly later binds the
// free symbols and differentiates the resulting scalar programs.
void subtract(std::string& sum,const std::string& term) {
    if (!sum.empty()) sum="("+sum+")";
    sum+="-("+term+")";
}

class Declaration {
    const Component& component;
    const std::string& kind;
    const std::string& name;
    std::map<std::string,std::string> options;
    const int dimension;
    Field field;
    Equation equation;
    static constexpr const char* suffix[]={"_x","_y","_z"};

    std::string take(const std::string& key,const std::string& fallback={}) {
        const auto found=options.find(key);
        if (found==options.end()) return fallback;
        auto value=std::move(found->second);
        options.erase(found);
        const auto begin=value.find_first_not_of(" \r\n\t");
        require(begin!=std::string::npos && value.size()<=4096,
                "Expected a nonempty "+key+" of at most 4096 bytes.");
        return value.substr(begin,value.find_last_not_of(" \r\n\t")-begin+1);
    }
    std::string required(const std::string& key) {
        auto value=take(key);
        require(!value.empty(),kind+" requires "+key+".");
        return value;
    }
    // Storage is numeric in this formulation. Convert exactly once so a
    // heat advection term uses the same SI coefficient as the mass matrix.
    void storage(std::optional<double> fallback={}) {
        const auto value=take("capacity");
        if (value.empty()) {
            require(!options.contains("capacity_unit"),"Specify capacity with capacity_unit.");
            if (!fallback) return;
        }
        const auto number=value.empty()?fallback:literal(value);
        require(number && *number>=0,"Capacity must be a nonnegative number.");
        const auto units=detail::units(field);
        const auto expected="("+units.source+")*s/("+units.field+")";
        const auto unit=take("capacity_unit",expected);
        field.capacity={{convert(*number,unit,expected)},expected};
    }
    std::string diffusivity(const std::string& key,bool positive=false,bool mandatory=false) {
        auto value=mandatory?required(key):take(key);
        if (auto n=literal(value)) require(positive?*n>0:*n>=0,"Invalid "+key+" for "+kind+".");
        return value;
    }
    void conduction() {
        const bool heat=kind=="heat_transfer";
        field.physics=heat?"heat":"electric";
        field.unit=heat?"K":"V";
        storage();
        equation.diffusion=diffusivity("conductivity",true);
        equation.source=take("source");
        if (!heat) return;
        for (int j=0;j<dimension;++j) {
            const auto v=take("velocity"+std::string(suffix[j]));
            if (v.empty()) continue;
            require(!field.capacity.values.empty() && field.capacity.values[0]>0,
                    "Heat advection requires a positive explicit capacity.");
            subtract(equation.source,decimal(field.capacity.values[0])+"*("+v+")*"+name+suffix[j]);
        }
    }
    void electrostatics() {
        field.unit="V";
        field.sourceUnit="C/m^3";
        storage(0);
        require(field.capacity.values[0]==0,"Electrostatics has zero capacity.");
        equation.diffusion=diffusivity("permittivity",true,true);
        equation.source=take("charge_density","0");
    }
    void species() {
        field.unit="mol/m^3";
        field.sourceUnit="mol/(m^3*s)";
        storage(1);
        equation.diffusion=diffusivity("diffusivity",false,kind=="transport_diluted_species");
        if (equation.diffusion.empty()) equation.diffusion="0";
        equation.source=take("source");
        const auto potential=take("potential"),mobility=take("mobility");
        require(potential.empty()==mobility.empty(),"Specify both mobility and potential for migration.");
        if (!potential.empty()) {
            const auto& fields=component.fields;
            const auto it=std::find_if(fields.begin(),fields.end(),[&](const Field& f){return f.name==potential;});
            require(it!=fields.end() && it->type==FieldType::Real && it->width==1 &&
                it->location==Entity::Region && scaleToSI(it->unit,"V")==1,
                "Potential must name a previously declared scalar volume voltage.");
        }
        for (int j=0;j<dimension;++j) {
            const auto v=take("velocity"+std::string(suffix[j]));
            if (!v.empty()) equation.flux[j]="("+v+")*"+name;
            if (!potential.empty())
                subtract(equation.flux[j],"("+mobility+")*"+name+"*"+potential+suffix[j]);
        }
    }
    void membrane() {
        const auto location=take("location","interface");
        require(location=="interface" || location=="boundary","Membrane location must be interface or boundary.");
        field.location=location=="interface"?Entity::Interface:Entity::Boundary;
        require(!field.selection.empty(),"A membrane requires a selection.");
        field.unit=take("unit","mol/m^2");
        field.sourceUnit=take("source_unit",field.unit=="mol/m^2"?"mol/(m^2*s)":"("+field.unit+")/s");
        storage(1);
        equation.diffusion=diffusivity("diffusivity");
        equation.source=take("source");
    }
    void pde() {
        field.unit=take("unit","1");
        field.sourceUnit=required("source_unit");
        storage();
        if (kind=="general_form_pde") {
            equation.diffusion=diffusivity("diffusion");
            equation.source=take("source");
            for (int j=0;j<dimension;++j) equation.flux[j]=take("flux"+std::string(suffix[j]));
            return;
        }
        // C u_t + div(-c grad u - alpha u + gamma) + beta.grad u + a u = f.
        equation.diffusion=diffusivity("c");
        if (equation.diffusion.empty()) equation.diffusion="0";
        equation.source=take("f","0");
        const auto a=take("a");
        if (!a.empty()) subtract(equation.source,"("+a+")*"+name);
        for (int j=0;j<dimension;++j) {
            const std::string axis=suffix[j];
            const auto alpha=take("alpha"+axis),beta=take("beta"+axis);
            equation.flux[j]=take("gamma"+axis);
            if (!alpha.empty()) subtract(equation.flux[j],"("+alpha+")*"+name);
            if (!beta.empty()) subtract(equation.source,"("+beta+")*"+name+axis);
        }
    }
public:
    Declaration(const Component& c,const Physics& p)
      : component(c),kind(p.kind),name(p.name),options(p.options),dimension(c.mesh.dimension) {
        require(dimension==2 || dimension==3,"Select a planar or spatial component.");
        require(name.size()<=62,"Physics name leaves no room for gradient suffixes.");
        Expression("0",{"x","y","z","t",name});
        for (const auto& f:c.fields) require(f.name!=name,"Duplicate physics field '"+name+"'.");
        for (const auto& param:c.parameters) require(param.name!=name,"Field conflicts with parameter '"+name+"'.");
        field.name=equation.field=name;
        field.interfaceKind=kind;
        field.physics="equation";
        field.selection=take("selection");
        const auto initial=take("initial");
        if (auto value=literal(initial)) field.initial={*value};
        else field.initialExpression=initial;
        if (kind=="heat_transfer" || kind=="electric_currents") conduction();
        else if (kind=="electrostatics") electrostatics();
        else if (kind=="transport_diluted_species" || kind=="chemical_reaction") species();
        else if (kind=="membrane_transport") membrane();
        else if (kind=="general_form_pde" || kind=="coefficient_form_pde") pde();
        else throw std::invalid_argument("Unknown physics interface '"+kind+"'.");
        if (!options.empty())
            throw std::invalid_argument("Unsupported "+kind+" option '"+options.begin()->first+"'.");
        for (const auto& selection:c.selections) if (selection.name==field.selection)
            require(selection.entity==field.location,"Wrong selection location for '"+name+"'.");
        detail::units(field);
        for (const auto* term:{&equation.source,&equation.flux[0],&equation.flux[1],&equation.flux[2]})
            require(term->size()<=4096,"Generated equation exceeds 4096 bytes for '"+name+"'.");
    }
    void append(Component& c) {
        // Preserve the material fallback for a bare heat or electric
        // interface and allow separate mpkinetics laws on a bare surface.
        const bool terms=!equation.diffusion.empty() || !equation.source.empty() ||
                         equation.flux!=std::array<std::string,3>{};
        c.fields.reserve(c.fields.size()+1);
        if (terms) c.equations.push_back(std::move(equation));
        c.fields.push_back(std::move(field));
    }
};
} // namespace

void addPhysics(Component& component,const Physics& declaration) {
    Declaration(component,declaration).append(component);
}
} // namespace penta::mp
