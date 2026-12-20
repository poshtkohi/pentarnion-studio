// Standalone model of a closed, unit-volume compartment. The film on
// its upper face exchanges material reversibly with the interior.
#include <penta/evolution.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>

int main() {
    using namespace penta::mp;
    Component c;
    c.name="sample";
    c.mesh={2,{{0,0},{1,0},{1,1},{0,1}},{{{0,1,2}},{{0,2,3}}},
            {{{0,1},1},{{1,2},1},{{2,3},2},{{3,0},1}},{}};
    c.selections={{"inside",Entity::Region,{1}},{"top",Entity::Boundary,{2}}};
    c.materials={{"fluid","inside",{}}};
    Field u{"u","equation","mol/m^3"};
    u.sourceUnit="mol/(m^3*s)";
    u.capacity={{1},"1"};
    u.initial={1};
    Field s{"s","equation","mol/m^2"};
    s.location=Entity::Boundary;
    s.selection="top";
    s.sourceUnit="mol/(m^2*s)";
    s.capacity={{1},"1"};
    s.initial={0};
    c.fields={u,s};
    c.equations={{"u","",0,"0.2",""},{"s","",0,"0.05",""}};
    c.exchanges={{"u","s","0.4*u-0.1*s","mol/(m^2*s)"}};
    TimeOptions time;
    time.method=TimeMethod::BDF2;
    time.step=0.025;
    time.saveEvery=4;
    // No connection to Studio, a CAD engine or a particular host is needed.
    const auto problem=compileTransient({"exchange",{c}},{"sample",{"u","s"}},time);
    const auto solution=solveTransient(problem);
    double error=0;
    for (const auto& frame:solution.frames) {
        error=std::max(error,std::abs(frame.stored[0]+frame.stored[1]-1));
        if (std::abs(frame.exchange[0]+frame.exchange[1])>1e-12) return 1;
    }
    std::cout<<solution.steps<<" steps, "<<solution.frames.size()<<" frames, "
             <<solution.frames.back().stored[1]<<" mol on film, maximum conservation error "
             <<error<<" mol\n";
    return solution.steps==40 && solution.frames.size()==11 && error<1e-10 &&
           solution.frames.back().stored[1]>0 ? 0 : 1;
}
