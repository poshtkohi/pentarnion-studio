#include "modules/symbolic_flint.hpp"

#include <nlohmann/json.hpp>

#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <string>

using namespace penta::symbolic::core;
using Json=nlohmann::json;

namespace {

void require(bool condition,const char* explanation) {
    if(!condition)throw std::runtime_error(explanation);
}

Json findOrbit(ScalarContext& context,const Json& field,Json extra={}) {
    Json request{{"variables",{"x","y"}},{"entries",field},
                 {"inner_radius","11/10"},{"outer_radius","6/5"}};
    if(!extra.is_null())request.update(extra);
    return executeFlint(context,request,"discover_periodic_orbit").value();
}

void noncircularDiscovery() {
    const Json field={"x*(1-x^2-y^2+(x^2-y^2)/2)-y","y*(1-x^2-y^2+(x^2-y^2)/2)+x"};
    ScalarContext context;
    const auto certificate=findOrbit(context,field);
    if(certificate.at("orbit_exists")!=1)std::cerr<<certificate.dump(2)<<'\n';
    require(certificate.at("orbit_exists")==1&&certificate.at("outcome")=="periodic_orbit_discovered"&&
        certificate.at("verification")=="interval_certified","The noncircular periodic orbit was not discovered.");
    const auto radius=2/std::sqrt(3.);
    require(certificate.at("has_binary64_radius")==1&&certificate.at("radius_lower").get<double>()<=radius&&
        certificate.at("radius_upper").get<double>()>=radius&&
        certificate.at("radius_upper").get<double>()-certificate.at("radius_lower").get<double>()<=.051,
        "The refined section interval must enclose the analytical section radius.");
    require(certificate.at("unique_on_section")==1&&certificate.at("stability")=="hyperbolic_attractor"&&
        certificate.at("direction")=="ccw","The fixed point derivative did not certify local stability and uniqueness.");
    const auto period=2*std::numbers::pi;
    require(certificate.at("has_binary64_period")==1&&certificate.at("period_lower").get<double>()<=period&&
        certificate.at("period_upper").get<double>()>=period&&
        certificate.at("period_upper").get<double>()-certificate.at("period_lower").get<double>()<.24,
        "The period quadrature must bound one full rotation.");
    require(certificate.at("proof").at("lower_return").at("displacement_sign")==1&&
        certificate.at("proof").at("upper_return").at("displacement_sign")==-1&&
        certificate.at("proof").at("whole_section_flow")=="completed",
        "The report must preserve signs and the validated section-domain proof.");
}

void orientationAndBoundaries() {
    const Json repeller={"(x-1)*((x-1)^2+(y+2)^2-1)/64+y+2",
                          "(y+2)*((x-1)^2+(y+2)^2-1)/64-(x-1)"};
    ScalarContext reverse;
    const auto clockwise=findOrbit(reverse,repeller,{{"inner_radius","9/10"},{"outer_radius","11/10"},
        {"center",{"1","-2"}},{"direction","cw"},{"refine_rounds",0}});
    if(clockwise.at("orbit_exists")!=1)std::cerr<<clockwise.dump(2)<<'\n';
    require(clockwise.at("orbit_exists")==1&&clockwise.at("stability")=="hyperbolic_repeller"&&
        clockwise.at("direction")=="cw"&&clockwise.at("section_bounds").size()==2,
        "A shifted clockwise repeller must be supported.");

    ScalarContext center;
    const auto neutral=findOrbit(center,{"-y","x"});
    require(neutral.at("orbit_exists")==0&&neutral.at("outcome")=="return_signs_unproved",
        "Pure rotation supplies no strict displacement signs for this proof.");
    ScalarContext pole;
    const auto excluded=findOrbit(pole,{"(y/y)*(x*(1-x^2-y^2)-y)","y*(1-x^2-y^2)+x"});
    require(excluded.at("orbit_exists")==0&&excluded.at("outcome")=="return_flow_unproved",
        "An original pole on the section must preclude shooting certification.");

    ScalarContext budget;
    const auto limited=findOrbit(budget,{"x*(1-x^2-y^2)-y","y*(1-x^2-y^2)+x"},{{"max_steps",1}});
    require(limited.at("orbit_exists")==0&&limited.at("steps_attempted")==1,
        "The return solver must honor the shared budget even when only one shot started.");
    ScalarContext stopped(false,[](std::size_t){throw Error(6,"cancelled");});
    bool cancelled=false;
    try {(void)findOrbit(stopped,{"-y","x"});} catch(const Error& error){cancelled=error.status==6;}
    require(cancelled,"The return solver must support cooperative cancellation.");
}

} // namespace

int main() {
    try {
        noncircularDiscovery();
        orientationAndBoundaries();
        std::cout<<"Certified shooting and periodic-orbit discovery tests passed.\n";
        return 0;
    } catch(const std::exception& failure) {
        std::cerr<<failure.what()<<'\n';
        return 1;
    }
}
