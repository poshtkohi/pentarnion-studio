#include "symbolic/ordered_rewrite.hpp"

#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
using namespace penta::symbolic::rewrite;

void expect(bool result,std::string_view message) {
    if(!result)throw std::runtime_error(std::string(message));
}

Json leaf(std::string label) {
    return {{"kind","coefficients"},{"entries",Json::array({label})},{"label",std::move(label)}};
}

Json product(Json left,Json right) {
    return {{"kind","binary"},{"operation","*"},{"left",std::move(left)},{"right",std::move(right)}};
}
}

int main() {
    try {
        const auto a=leaf("a"),b=leaf("b"),c=leaf("c");
        const auto left=product(product(a,b),c),right=product(a,product(b,c));
        auto reassociate=compile("($x*$y)*$z","$x*($y*$z)");
        const auto changed=apply(left,{reassociate},8);
        expect(changed.status=="rewritten"&&changed.tree==right,"explicit left-to-right regrouping");
        expect(changed.history.size()==1&&changed.history.at(0).at("before")==left&&
               changed.history.at(0).at("after")==right&&changed.history.at(0).at("path")=="root",
               "reproducible transformation history");
        expect(apply(right,{reassociate},8).status=="unchanged","brackets are part of pattern matching");
        expect(apply(product(b,a),{compile("a*b","b*a")},8).status=="unchanged","order is part of matching");
        expect(apply(product(a,a),{compile("$x*$x","$x")},8).tree==a,"repeated capture matches");
        expect(apply(product(a,b),{compile("$x*$x","$x")},8).status=="unchanged","repeated capture uses structure");
        expect(apply(product(c,left),{reassociate},8).history.at(0).at("path")=="root.R",
               "deterministic path for nested operations");
        reassociate.guard=Guard::unknown;
        const auto blocked=apply(left,{reassociate,compile("($x*$y)*$z","$z")},8);
        expect(blocked.status=="guard_unresolved"&&blocked.blockedRule==1&&blocked.blockedPath=="root"&&
               blocked.tree==left&&blocked.history.empty(),"unknown guard preserves first-match priority");
        reassociate.guard=Guard::excluded;
        const auto fallback=apply(left,{reassociate,compile("($x*$y)*$z","$z")},8);
        expect(fallback.tree==c&&fallback.history.at(0).at("rule")==2,"false guard permits later rules");
        const auto cycle=apply(product(a,b),{compile("$a*$b","$b*$a")},3);
        expect(cycle.status=="step_limit"&&cycle.history.size()==3&&cycle.tree==product(b,a),
               "cycle stops at configured rewrite limit");
        bool rejected=false;
        try { (void)compile("$x","$y"); } catch(const Error&) { rejected=true; }
        expect(rejected,"unbound replacement capture is rejected");
        rejected=false;
        try { (void)compile("x*y+","x"); } catch(const Error&) { rejected=true; }
        expect(rejected,"malformed ordered pattern is rejected");
        int ticks=0;
        auto stopped=[&] { if(++ticks==2)throw std::runtime_error("cancelled"); };
        rejected=false;
        try { (void)apply(left,{reassociate},8,stopped); }
        catch(const std::runtime_error& error) { rejected=std::string_view(error.what())=="cancelled"; }
        expect(rejected,"cancellation propagates");
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
    return 0;
}