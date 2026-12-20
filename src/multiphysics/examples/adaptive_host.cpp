// A native host supplies the geometry and the laws. No Studio runtime is involved.
#include "penta/advanced.hpp"
#include "penta/checkpoint.hpp"
#include "penta/physics.hpp"
#include <cmath>
#include <iostream>

int main() {
    using namespace penta::mp;
    Component sheet;
    sheet.name="sheet";
    sheet.thickness={{1},"m"};
    sheet.mesh={2,{{0,0},{1,0},{1,1},{0,1}},{{{0,1,2},1},{{0,2,3},1}},
                {{{0,1},1},{{1,2},1},{{2,3},1},{{3,0},1}},{}};
    sheet.selections={{"all",Entity::Region,{1},{}}};
    sheet.materials={{"solid","all",{}}};
    sheet.parameters={{"power",4,"W/m^3"}};
    addPhysics(sheet,{"heat_transfer","T",{{"initial","300"},{"conductivity","1"},
                                           {"capacity","1"},{"source","power"}}});
    const SystemStudy study{"sheet",{"T"},{},{}};
    StudyPlan plan;
    auto& time=plan.adaptive.emplace();
    time.end=0.5;
    time.rtol=1e-8;
    time.outputTimes={0.25};
    plan.events={{"reduce","power","",2,0.5},{"stop","power","T",0,0,0,302.5,1}};
    const auto first=solveStudy({"Pulse",{sheet}},study,plan);

    // The host owns this model and its schema. Save the post-switch state.
    Checkpoint saved;
    saved.compatibility="insulated-sheet-v1";
    saved.time=first.solution.frames.back().time;
    saved.state=first.solution.frames.back().values;
    saved.parameters={first.parameters.at(0).value};
    const auto next=decodeCheckpoint(encodeCheckpoint(saved),"insulated-sheet-v1");
    sheet.parameters.at(0).value=next.parameters.at(0);
    time.start=next.time;
    time.end=1;
    time.outputTimes={0.75};
    plan.initial=next.state;
    plan.restarting=true;
    const auto second=solveStudy({"Pulse",{sheet}},study,plan);
    const auto& events=second.diagnostics.eventTimes;
    if (events.size()!=1 || std::abs(events[0]-0.75)>1e-6) return 1;
    for (const auto value:second.solution.final.fields.at(0).values)
        if (!(std::abs(value-302.5)<1e-6)) return 1;
    std::cout<<"Heater stopped at "<<events[0]<<" s, final temperature 302.5 K\n";
}
