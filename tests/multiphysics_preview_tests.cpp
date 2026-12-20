#include <penta/preview.hpp>
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace penta::mp;
using namespace penta::mp::preview;

static void expect(bool valid,const char* why) {
    if (!valid) throw std::runtime_error(why);
}
static std::string_view sig(std::string_view op) {
    if (op=="cadbox") return "rrrrrr";
    if (op=="cadsphere") return "rrrr";
    if (op=="cadpolygon") return "p";
    if (op=="cadread") return "t";
    if (op=="cadfragment" || op=="caddifference") return "ss";
    return {};
}

int main() {
    try {
        const auto m=builder::parse(R"(
real a=acos(-1);
real r=sqrt(9)/2;
record block=cadbox(0,0,0,2*r,3,1);
record cut=cadsphere(1,1,0,-cos(a)*r);
record frame=caddifference(block,cut);
record grid=cadmesh(frame,0.1);
record m=mpmodel("window");
m=mpcomponent(m,"assembly",grid);
m=mpselect(m,"lower","region",options(box=[0,0,0,3,3,0.5]));
m=mpselect(m,"upper","region",options(box=[0,0,0.5,3,3,1]));
m=mpmaterial(m,"glass","upper");
m=mpmaterial(m,"metal","lower");
record field=mpsolve(bad);
assert(1==0);
)");
        const auto result=plan(m,sig);
        const auto& ops=result.operations;
        expect(ops.size()==3 && !ops[0].visible && !ops[1].visible && ops[2].visible,"Boolean inputs");
        expect(ops[2].inputs==std::vector<std::size_t>({0,1}),"operand order");
        expect(std::abs(ops[1].numbers.back()-1.5)<1e-12,"parameters");
        expect(ops[2].step==4 && ops[2].materials.size()==2,"property binding");
        auto history=plan(m,sig,3);
        expect(history.operations.size()==2 && history.operations[0].visible && history.operations[1].visible,"construction history");
        scene::Body body;
        body.points={{0,0,0},{3,0,0},{3,3,0},{0,0,1},{3,0,1},{3,3,1}};
        body.triangles={{0,1,2},{3,4,5}};
        body.edges={{0,1},{3,5}};
        const int parts[]={1,2};
        Display display;
        append(display,ops[2],body,parts);
        expect(display.bodies.size()==2 && display.bodies[0].material=="metal" &&
               display.bodies[1].material=="glass" && display.steps[1]==4,"split materials");
        expect(display.bodies[1].edges.at(0)[1]==2 && display.bodies[0].triangles[0][1]==1,"indices");
        auto all=ops[2];
        all.materials.push_back({"ambiguous","everything",{}});
        Display mixed;
        append(mixed,all,body,parts);
        expect(mixed.bodies[1].material.empty() && mixed.notes.size()==2,"overlapping regions");
        auto saved=plan(builder::parse("string f=\"part.step\";record a=cadread(f);"),sig);
        expect(saved.operations[0].file=="part.step","filename");
        auto nested=plan(builder::parse("record p=caddifference(cadsphere(0,0,0,2),cadsphere(0,0,0,1));"),sig);
        expect(nested.operations.size()==3 && nested.operations[2].inputs[1]==1,"inline geometry");
        auto mesh=plan(builder::parse("record g=cadmesh(cadbox(0,0,0,3,2,1),1/0);"),sig);
        expect(mesh.operations.size()==1 && mesh.operations[0].name=="g" &&
               mesh.operations[0].numbers[3]==3,"inline geometry before meshing");
        auto polygon=plan(builder::parse("matrix v=[0,0;hypot(3,4),0;1,1];record a=cadpolygon(v);"),sig);
        expect(polygon.operations[0].columns==2 && polygon.operations[0].points[2]==5,"points");
        for(const auto* bad:{"record a=cadsphere(0,0,0,q);","record a=cadsphere(0,0,0,mpsolve(study));",
            "record a=cadpolygon([1,2;3]);","record a=cadsphere(0,0,0,1/0);",
            "record a=caddifference(missing,shape);"}) {
            bool rejected=false;
            try {(void)plan(builder::parse(bad),sig);} catch (const std::invalid_argument&) {rejected=true;}
            expect(rejected,"unsupported input");
        }
        bool aborted=false;
        try {(void)plan(m,sig,scene::noIndex,[]{throw std::runtime_error("stop");});}
        catch (const std::runtime_error&) {aborted=true;}
        expect(aborted,"cancellation");
        std::cout<<"CAD planning, source order, partitions, materials and cancellation passed.\n";
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
