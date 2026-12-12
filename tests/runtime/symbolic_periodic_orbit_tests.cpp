#include "modules/symbolic_flint.hpp"

#include <nlohmann/json.hpp>
#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <string_view>

namespace {

using namespace penta::symbolic::core;
using Json=nlohmann::json;

void require(bool condition,const char* explanation) {
    if(!condition)throw std::runtime_error(explanation);
}

Json annulus(ScalarContext& context,const Json& components,Json extra={}) {
    Json input={{"variables",{"x","y"}},{"entries",components},
                {"inner_radius","9/10"},{"outer_radius","11/10"}};
    if(!extra.is_null())input.update(extra);
    return executeFlint(context,input,"certify_periodic_orbit").value();
}

void certificates() {
    const Json stable={"x*(1-x^2-y^2)-(2+x/3)*y","y*(1-x^2-y^2)+(2+x/3)*x"};
    ScalarContext context;
    const auto proof=annulus(context,stable);
    require(proof.at("outcome")=="periodic_orbit_certified"&&proof.at("direction")=="ccw"&&
        proof.at("orbit_exists")==1&&proof.at("unique_in_annulus")==1&&
        proof.at("stability")=="hyperbolic_attractor","Failed to prove the attracting nonlinear cycle.");
    require(proof.at("has_binary64_period")==1&&proof.at("period_bounds").size()==2,
        "The period report needs outward binary64 and exact dyadic bounds.");
    const auto expected=6*std::numbers::pi_v<long double>/std::sqrt(35.L);
    const auto lower=proof.at("period_lower").get<long double>();
    const auto upper=proof.at("period_upper").get<long double>();
    require(lower>0&&lower<=expected&&upper>=expected&&upper<10,
        "The certificate failed to enclose the independently integrated period.");
    for(const auto* label:{"domain","rotation","inner_boundary","outer_boundary","negative_divergence_in_checked_time"})
        require(proof.at("proof").at(label).at("status")=="certified","Incomplete leaf cover was reported as a proof.");

    const Json unstable={"-x*(1-x^2-y^2)+(2+x/3)*y","-y*(1-x^2-y^2)-(2+x/3)*x"};
    ScalarContext reverse;
    const auto repeller=annulus(reverse,unstable,{{"time_direction","backward"},{"direction","cw"}});
    require(repeller.at("orbit_exists")==1&&repeller.at("unique_in_annulus")==1&&
        repeller.at("stability")=="hyperbolic_repeller"&&repeller.at("direction")=="cw",
        "Backward-time validation did not certify the clockwise repeller.");

    ScalarContext shift;
    const auto shifted=annulus(shift,{"(x-1)*(1-(x-1)^2-(y+1)^2)-(y+1)",
                      "(y+1)*(1-(x-1)^2-(y+1)^2)+(x-1)"},
                      {{"center",{"1","-1"}},{"prove_uniqueness",0}});
    require(shifted.at("orbit_exists")==1&&shifted.at("unique_in_annulus")==0&&
        shifted.at("period_lower").get<double>()<=2*std::numbers::pi&&
        shifted.at("period_upper").get<double>()>=2*std::numbers::pi,
        "A shifted annulus or the existence-only workflow failed.");
}

void inconclusiveAndLimits() {
    const Json stable={"x*(1-x^2-y^2)-y","y*(1-x^2-y^2)+x"};
    ScalarContext tangent;
    const auto noRadial=annulus(tangent,{"-y","x"});
    require(noRadial.at("orbit_exists")==0&&noRadial.at("outcome")=="boundary_unresolved"&&
        !noRadial.contains("period_bounds"),"Zero radial speed is insufficient for this certificate.");
    ScalarContext conflict;
    const auto incompatible=annulus(conflict,stable,{{"direction","cw"}});
    require(incompatible.at("orbit_exists")==0&&incompatible.at("outcome")=="rotation_unresolved",
        "The wrong requested direction must remain uncertified.");

    ScalarContext pole;
    const auto singular=annulus(pole,{"(x/x)*(x*(1-x^2-y^2)-y)","y*(1-x^2-y^2)+x"},
                               {{"max_cells",512}});
    require(singular.at("outcome")=="domain_unresolved"&&singular.at("orbit_exists")==0,
        "A cancelled source pole crossing the annulus must preclude certification.");

    ScalarContext budget;
    const auto limited=annulus(budget,stable,{{"max_cells",1}});
    require(limited.at("outcome")=="domain_unresolved"&&limited.at("visited_cells")==1&&
        limited.at("proof").at("domain").at("status")=="cell_budget",
        "The annulus cover exceeded its visit allowance.");

    bool invalid=false;
    ScalarContext invalidRadius;
    try {(void)annulus(invalidRadius,stable,{{"inner_radius","0"}});}
    catch(const Error& error){invalid=error.status==1;}
    require(invalid,"An annulus with zero inner radius was accepted.");

    bool cancelled=false;
    ScalarContext stopped(false,[&](std::size_t){throw Error(6,"cancelled");});
    try {(void)annulus(stopped,stable);}
    catch(const Error& error){cancelled=error.status==6;}
    require(cancelled,"Interval evaluation ignored the cooperative work callback.");
}

} // namespace

int main() {
    try {
        certificates();
        inconclusiveAndLimits();
        std::cout<<"Certified periodic-orbit tests passed.\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
