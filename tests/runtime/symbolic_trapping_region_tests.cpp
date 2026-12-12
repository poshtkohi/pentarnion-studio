#include "modules/symbolic_flint.hpp"

#include <nlohmann/json.hpp>
#include <iostream>
#include <stdexcept>

namespace {

using namespace penta::symbolic::core;
using Json=nlohmann::json;

void require(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

Json square(ScalarContext& context,Json field,unsigned cells=512,unsigned depth=16) {
    return executeFlint(context,{{"entries",std::move(field)},{"variables",{"x","y"}},
        {"lower",{"-1","0"}},{"upper",{"1","1"}},{"max_cells",cells},{"max_depth",depth}},
        "certify_trapping_region").value();
}

void coverage() {
    const Json inward={"-x*(y^2-y+1/3)","1/2-y+x/8"};
    ScalarContext adaptive;
    const auto proof=square(adaptive,inward);
    require(proof.at("outcome")=="strictly_inward"&&proof.at("visited_cells").get<unsigned>()>5&&
        proof.at("certified_faces")==4,"Subdivision did not prove the rectangular cover.");
    for(const auto& face:proof.at("faces")) {
        const auto& margin=face.at("signed_lower_bound");
        require(margin.at("mantissa").get<std::string>()[0]!='-'&&margin.at("mantissa")!="0",
            "The certified inward margin was not strictly positive.");
    }

    ScalarContext bounded;
    const auto unfinished=square(bounded,inward,5,0);
    require(unfinished.at("outcome")=="face_unresolved"&&unfinished.at("certified_faces")==2,
        "A noncertified face was promoted to a proof.");

    ScalarContext escaping;
    const auto outward=square(escaping,{"x","1/2-y"});
    const auto& witness=outward.at("faces")[0].at("witness");
    require(outward.at("outcome")=="outward_witness"&&outward.at("outward_faces")==2&&
        witness.at("point")==Json::array({"-1","1/2"})&&
        witness.at("signed_speed")[1].at("mantissa").get<std::string>()[0]=='-',
        "The outward counterexample was not verified at the face midpoint.");

    ScalarContext tangent;
    const auto zero=square(tangent,{"0","1/2-y"});
    require(zero.at("outcome")=="face_unresolved"&&zero.at("faces")[0].at("status")=="tangent",
        "Tangency was confused with a strict proof or outward counterexample.");

    ScalarContext cancelledPole;
    const auto pole=square(cancelledPole,{"-x*(y-1/2)/(y-1/2)","1/2-y"},32,8);
    require(pole.at("outcome")=="domain_unresolved",
        "Cancellation erased a source singularity inside the rectangle.");

    ScalarContext genuinePole;
    const auto singular=square(genuinePole,{"-x/(1-2*y)","1/2-y"},32,8);
    require(singular.at("outcome")=="domain_unresolved",
        "The whole-box domain check missed an interior pole.");

    bool cancelled=false;
    ScalarContext stopped(false,[&](std::size_t){throw Error(6,"cancelled");});
    try {(void)square(stopped,inward);}catch(const Error& failure){cancelled=failure.status==6;}
    require(cancelled,"The interval search ignored the shared execution hook.");
}

} // namespace

int main() {
    try {
        coverage();
        std::cout<<"Certified trapping-region tests passed.\n";
        return 0;
    } catch(const std::exception& failure) {
        std::cerr<<failure.what()<<'\n';
        return 1;
    }
}
