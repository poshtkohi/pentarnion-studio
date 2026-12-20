#include "penta/physics.hpp"
#include "penta/expression.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace penta::mp;
int checks=0;
void check(bool ok,const char* why) {
    if (!ok) throw std::runtime_error(why);
    ++checks;
}
void near(double obtained,double expected) {
    check(std::abs(obtained-expected)<=2.e-13*std::max(1.e-16,std::abs(expected)),
          "Unexpected coefficient or derivative.");
}
template<std::size_t N>
double value(const std::string& law,const std::vector<std::string>& names,
             const std::array<double,N>& values,std::span<double> gradient={}) {
    return Expression(law,names).evaluate(values,gradient);
}
void rejects(Component& c,const Physics& p) {
    const auto before=c.fields.size(),terms=c.equations.size();
    try { addPhysics(c,p); }
    catch (const std::invalid_argument& ex) {
        check(*ex.what()!='\0',"Missing physics diagnostic.");
        check(c.fields.size()==before && c.equations.size()==terms,"Failed declaration mutated component.");
        return;
    }
    throw std::runtime_error("Invalid "+p.kind+" declaration accepted.");
}

void electricalAndThermal() {
    Component c;
    c.mesh.dimension=2;
    addPhysics(c,{"electric_currents","ec",{{"selection","wire"}}});
    check(c.fields[0].physics=="electric" && c.fields[0].unit=="V" &&
          c.fields[0].interfaceKind=="electric_currents" && c.fields[0].selection=="wire",
          "Electric current declaration.");
    addPhysics(c,{"heat_transfer","ht"});
    check(c.fields[1].physics=="heat" && c.fields[1].unit=="K" && c.equations.empty(),
          "Material conductivities must remain available.");
    addPhysics(c,{"electric_currents","V",{{"conductivity","1+ht*0.01"},{"source","-2"}}});
    near(value(c.equations[0].diffusion,{"ht"},std::array{300.}),4);
    near(value(c.equations[0].source,{},std::array<double,0>{}),-2);

    addPhysics(c,{"heat_transfer","T",{{"conductivity","2"},{"source","5+3"},{"initial","310"},
                                        {"capacity","0.002"},{"capacity_unit","kJ/(m^3*K)"},
                                        {"velocity_x","1+2"},{"velocity_y","-0.5"}}});
    const auto& heat=c.fields[3];
    near(heat.capacity.values.at(0),2);
    near(scaleToSI(heat.capacity.unit,"J/(m^3*K)"),1);
    near(heat.initial.at(0),310);
    const auto& q=c.equations.at(1);
    std::array<double,2> gradient{};
    near(value(q.source,{"T_x","T_y"},std::array{3.,4.},gradient),8-2*(3*3-0.5*4));
    near(gradient[0],-6); near(gradient[1],1);

    addPhysics(c,{"electrostatics","phi",{{"permittivity","8.85e-12"},{"charge_density","rho"},
                                            {"initial","x-y"}}});
    const auto& es=c.fields.back();
    check(es.unit=="V" && es.initialExpression=="x-y" && es.physics=="equation",
          "Electrostatic potential must use the charge equation.");
    near(scaleToSI(es.sourceUnit,"C/m^3"),1);
    near(scaleToSI("("+es.sourceUnit+")*m^2/V","F/m"),1);
    near(es.capacity.values.at(0),0);
    near(value(c.equations.back().diffusion,{},std::array<double,0>{}),8.85e-12);
    check(c.equations.back().source=="rho","Missing charge density.");
}

void speciesAndMembranes() {
    Component c;
    addPhysics(c,{"electrostatics","phi",{{"permittivity","eps"}}});
    addPhysics(c,{"transport_diluted_species","ion",{{"diffusivity","D"},{"source","-k*ion"},
        {"velocity_x","2+1"},{"velocity_z","-1"},{"potential","phi"},{"mobility","mu+0.25"}}});
    const auto& field=c.fields[1];
    check(field.unit=="mol/m^3" && field.sourceUnit=="mol/(m^3*s)","Species SI units.");
    near(field.capacity.values.at(0),1);
    near(scaleToSI(field.capacity.unit,"1"),1);
    const auto& terms=c.equations[1];
    const std::vector<std::string> names{"ion","mu","phi_x","phi_y","phi_z"};
    const std::array state{2.,0.25,4.,-1.,3.};
    std::array<double,5> jac{};
    near(value(terms.flux[0],names,state,jac),2);
    near(jac[0],1); near(jac[1],-8); near(jac[2],-1);
    near(value(terms.flux[1],names,state),1);
    near(value(terms.flux[2],names,state),-5);
    near(value(terms.source,{"k","ion"},std::array{3.,2.}),-6);
    addPhysics(c,{"chemical_reaction","A",{{"initial","0.5"}}});
    near(c.fields.back().capacity.values.at(0),1);
    check(c.equations.back().diffusion=="0","A local reaction must not inherit material conductivity.");

    c.selections={{"inner",Entity::Interface,{},{}},{"wall",Entity::Boundary,{},{}}};
    addPhysics(c,{"membrane_transport","ads",{{"selection","wall"},{"location","boundary"},
                                                {"diffusivity","0.02"},{"source","ion-ads"}}});
    check(c.fields.back().location==Entity::Boundary && c.fields.back().unit=="mol/m^2" &&
          c.fields.back().sourceUnit=="mol/(m^2*s)" && c.equations.back().field=="ads",
          "Membrane declarations must use area units.");
    const auto n=c.equations.size();
    addPhysics(c,{"membrane_transport","gate",{{"selection","inner"},{"unit","1"},{"source_unit","1/s"}}});
    check(c.fields.back().location==Entity::Interface && c.fields.back().selection=="inner" &&
          c.equations.size()==n,"Bare membrane must allow a separate kinetics declaration.");
    near(c.fields.back().capacity.values.at(0),1);
    near(scaleToSI(c.fields.back().capacity.unit,"1"),1);
}

void mathematicalForms() {
    Component c;
    addPhysics(c,{"general_form_pde","u",{{"source_unit","1/s"},{"initial","1+x"},
        {"flux_x","2*u_y"},{"flux_z","-3*u_x"},{"source","u^2"},{"capacity","1"}}});
    const auto& general=c.equations.at(0);
    check(general.field=="u" && general.flux[0]=="2*u_y" && general.flux[1].empty() &&
          general.flux[2]=="-3*u_x" && general.source=="u^2","General form flux.");
    addPhysics(c,{"coefficient_form_pde","w",{{"unit","K"},{"source_unit","W/m^3"},
        {"capacity","4"},{"c","2+w"},{"a","3-1"},{"f","3+2"},{"beta_x","1+2"},
        {"beta_y","-2"},{"beta_z","3"},{"alpha_x","2-1"},{"alpha_y","3"},
        {"gamma_x","2+4"},{"gamma_z","-1"}}});
    const auto& eq=c.equations.at(1);
    const std::vector<std::string> names{"w","w_x","w_y","w_z"};
    const std::array state{2.,3.,-4.,0.5};
    std::array<double,4> jac{};
    near(value(eq.diffusion,names,state),4);
    near(value(eq.source,names,state,jac),5-2*2-3*3-(-2)*(-4)-3*0.5);
    near(jac[0],-2); near(jac[1],-3); near(jac[2],2); near(jac[3],-3);
    near(value(eq.flux[0],names,state),4);
    near(value(eq.flux[1],names,state),-6);
    near(value(eq.flux[2],names,state),-1);
}

void invalid() {
    Component c;
    c.mesh.dimension=2;
    c.selections={{"solid",Entity::Region,{},{}},{"rim",Entity::Boundary,{},{}}};
    c.parameters={{"rate",0.1,"1/s"}};
    addPhysics(c,{"heat_transfer","T"});
    rejects(c,{"unknown","u"});
    rejects(c,{"heat_transfer","T"});
    rejects(c,{"electric_currents","rate"});
    rejects(c,{"electric_currents","x"});
    rejects(c,{"heat_transfer","a+b"});
    rejects(c,{"heat_transfer","A",{{"velocity_x","1"}}});
    rejects(c,{"heat_transfer","A",{{"conductivity","0"}}});
    rejects(c,{"electric_currents","V",{{"capacity","1"},{"capacity_unit","K"}}});
    rejects(c,{"electrostatics","V"});
    rejects(c,{"electrostatics","V",{{"permittivity","-1"}}});
    rejects(c,{"electrostatics","V",{{"permittivity","1"},{"capacity","1"}}});
    rejects(c,{"transport_diluted_species","u"});
    rejects(c,{"transport_diluted_species","u",{{"diffusivity","1"},{"potential","T"},{"mobility","1"}}});
    rejects(c,{"transport_diluted_species","u",{{"diffusivity","1"},{"potential","missing"},{"mobility","1"}}});
    rejects(c,{"transport_diluted_species","u",{{"diffusivity","1"},{"mobility","1"}}});
    rejects(c,{"chemical_reaction","u",{{"capacity","t+1"}}});
    rejects(c,{"chemical_reaction","u",{{"capacity_unit","1"}}});
    rejects(c,{"chemical_reaction","u",{{"capacity","nan"}}});
    rejects(c,{"chemical_reaction","u",{{"velocity_z","3"}}});
    rejects(c,{"chemical_reaction","u",{{"selection","rim"}}});
    rejects(c,{"membrane_transport","u"});
    rejects(c,{"membrane_transport","u",{{"selection","solid"}}});
    rejects(c,{"membrane_transport","u",{{"selection","rim"},{"location","region"}}});
    rejects(c,{"general_form_pde","u",{{"unit","1"}}});
    rejects(c,{"general_form_pde","u",{{"source_unit","1/s"},{"flux_z","u"}}});
    rejects(c,{"general_form_pde","u",{{"source_unit","1/s"},{"unit","mV"}}});
    rejects(c,{"coefficient_form_pde","u",{{"source_unit","1/s"},{"beta_z","u"}}});
    rejects(c,{"coefficient_form_pde","u",{{"source_unit","1/s"},{"c","-1"}}});
    rejects(c,{"coefficient_form_pde","u",{{"source_unit","1/s"},{"C","1"}}});
    rejects(c,{"coefficient_form_pde","u",{{"source_unit","1/s"},{"f"," "}}});
    rejects(c,{"coefficient_form_pde","u",{{"source_unit","1/s"},{"a",std::string(4096,'1')}}});
}
} // namespace

int main() {
    try {
        electricalAndThermal();
        speciesAndMembranes();
        mathematicalForms();
        invalid();
        std::cout << checks << " physics interface checks passed.\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
