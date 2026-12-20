#include "runtime/interpreter.hpp"
#include "language/cad_names.hpp"
#include "language/lexer.hpp"
#include "science/cad_backend.hpp"

#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace fs=std::filesystem;
namespace {
int checks=0;
void expect(bool ok,const std::string& message) {
    ++checks;
    if (!ok) throw std::runtime_error(message);
}
void run(const std::string& code,const penta::runtime::ExecutionOptions& opts,
         const std::string& error={},std::size_t plots=0) {
    const auto result=penta::runtime::execute(code,{},opts);
    std::string diagnostics;
    for(const auto& d:result.analysis.diagnostics) diagnostics+=d.code+" "+d.message+"\n";
    for(const auto& d:result.runtimeDiagnostics) diagnostics+=d.code+" "+d.message+"\n";
    expect(error.empty()?result.ok():(!result.ok() && diagnostics.find(error)!=std::string::npos),
           code+"\n"+diagnostics);
    if(plots) {
        std::size_t count=0;
        for(const auto& action:result.figureActions)
            if(action.mesh && !action.mesh->triangles.empty() && action.mesh->elementEdges) ++count;
        expect(count==plots,"Missing mesh figure actions.");
    }
}
void checkQuadraticVTK(const fs::path& path,int cell,int side) {
    std::ifstream in(path);
    std::string word;
    while (in>>word && word!="CELL_TYPES") {}
    std::size_t count=0,volume=0,boundary=0;
    expect(bool(in>>count) && count>0,"Missing VTK cell types.");
    for (std::size_t i=0;i<count;++i) {
        int t=0;
        if (!(in>>t)) break;
        if (t==cell) ++volume;
        if (t==side) ++boundary;
    }
    expect(volume && boundary && volume+boundary==count,"Expected quadratic VTK cells and sides.");
}
} // namespace

int main() {
    const auto dir=fs::temp_directory_path()/("cad-api-"+std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        expect(fs::create_directory(dir),"Cannot stage CAD tests.");
        penta::runtime::ExecutionOptions opts;
        opts.dataDirectory=dir;
        opts.maxOperations=10000000;
        for(const auto& cmd:penta::language::cadCommands) {
            const auto tokens=penta::language::lex(cmd.name);
            expect(tokens.tokens.front().kind==penta::language::TokenKind::Builtin,std::string(cmd.name));
        }
        run(R"p(
record tools=module_info();
assert(tools.opencascade.available && !tools.opencascade.loaded);
assert(tools.gmsh.available && !tools.gmsh.loaded);
record nested=cadfragment(cadsphere(0,0,0,4),cadsphere(0,0,0,2));
record layers=cadfragment(nested,cadsphere(0,0,0,1));
assert(layers.solids==3 && abs(layers.volume-4*acos(-1)*64/3)<1e-6);
assert(abs(layers.area-4*acos(-1)*(16+4+1))<1e-6);
record shape=cadbox(0,0,0,1,2,3);
record unit=cadscale(cadmirror(shape,0,0,0,1,0,0),0.5);
assert(abs(unit.volume-0.75)<1e-9);
record rounded=cadfillet(shape,0.1);
record bevel=cadchamfer(shape,0.1);
assert(rounded.volume<6 && bevel.volume<rounded.volume);
record ball=cadsphere(0,0,0,1);
record horn=cadcone(0,0,0,1,0,2);
record ring=cadtorus(0,0,0,2,0.5);
assert(abs(ball.volume-2*horn.volume)<1e-8 && ring.volume>9);
cadplot(ball,0.3);
)p",opts,{},1);
        run(R"p(
record tile=cadrectangle(0,0,2,1);
record coarse=cadmesh(tile,0.25);
record fine=cadmesh(tile,0.25,options(refine_box=[0,0,-1,1,1,1,0.06],mode="planar"));
assert(fine.cell_count>coarse.cell_count*2);
assert(abs(fine.measure-2)<1e-10);
matrix tags=cadgroups(fine,"boundary");
assert(size(tags,1)==4 && size(tags,2)==8);
record grouped=cadmesh(tile,0.25,options(boundary_map=[tags(1,1),90]));
matrix remapped=cadgroups(grouped,"boundary");
assert(remapped(4,1)==90);
cadplot(grouped);
record lifted=cadtranslate(tile,0,0,3);
record skin=cadmesh(lifted,0.2);
assert(size(skin.vertices,2)==3 && skin.dimension==2);
assert(abs(skin.measure-2)<1e-10);
)p",opts,{},1);
        run(R"p(
record disk=caddisk(0,0,1);
record straight=cadmesh(disk,0.35);
record curved=cadmesh(disk,0.35,options(geometry_order=2));
assert(straight.geometry_order==1 && curved.geometry_order==2);
assert(size(curved.midpoints,2)==4);
assert(2*size(curved.midpoints,1)==3*curved.cell_count+curved.boundary_count);
assert(abs(curved.measure-disk.area)<0.001);
assert(abs(curved.measure-disk.area)<0.05*abs(straight.measure-disk.area));
cadplot(curved);
cadmeshwrite(curved,"disk.vtk");
)p",opts,{},1);
        checkQuadraticVTK(dir/"disk.vtk",22,21);
        fs::remove(dir/"disk.vtk");
        run(R"p(
record unitBall=cadsphere(0,0,0,1);
record volumeGrid=cadmesh(unitBall,0.35,options(geometry_order=2));
record skinGrid=cadmesh(unitBall,0.35,options(geometry_order=2,mode="surface"));
assert(volumeGrid.dimension==3 && volumeGrid.geometry_order==2);
assert(size(volumeGrid.midpoints,2)==5 && size(volumeGrid.midpoints,1)>0);
assert(abs(volumeGrid.measure-unitBall.volume)<0.01);
assert(skinGrid.dimension==2 && skinGrid.geometry_order==2);
assert(abs(skinGrid.measure-unitBall.area)<0.02);
assert(size(cadgroups(volumeGrid,"boundary"),1)>0);
cadplot(volumeGrid);
cadmeshwrite(volumeGrid,"sphere.vtk");
)p",opts,{},1);
        checkQuadraticVTK(dir/"sphere.vtk",24,22);
        fs::remove(dir/"sphere.vtk");
        run("record m=cadmesh(caddisk(0,0,1),0.3,options(geometry_order=3));",opts,"R2210");
        run(R"p(
record frame=cadfragment(cadrectangle(0,0,2,1),caddisk(1,0.5,0.25));
record cells2=cadmesh(frame,0.1);
assert(abs(cells2.measure-2)<1e-10 && cells2.interface_count>0);
assert(size(cadgroups(cells2,"region"),1)==2);
assert(size(cadgroups(cells2,"interface"),1)==1);
)p",opts);
        run(R"p(
record b=cadbox(0,0,0,2,3,4);
cadwrite(b,"test file.brep");
cadwrite(b,"test file.stp");
cadwrite(b,"test file.igs");
record m1=cadread("test file.brep");
record m2=cadread("test file.stp");
record m3=cadread("test file.igs");
record sewn=cadsew(m3,1e-6);
assert(abs(m1.volume-24)<1e-9 && abs(m2.volume-24)<1e-6 && abs(sewn.volume-24)<1e-6);
record grid=cadmesh(m1,0.5);
cadmeshwrite(grid,"test file.vtk");
)p",opts);
        const auto bytes=fs::file_size(dir/"test file.stp");
        run("cadwrite(cadsphere(0,0,0,1),\"test file.stp\");",opts,"R2220");
        expect(fs::file_size(dir/"test file.stp")==bytes,"CAD export clobbered existing file.");
        run("cadmeshwrite(cadmesh(caddisk(0,0,1),0.2),\"test file.vtk\");",opts,"R2220");
        run("record m=cadmesh(caddisk(0,0,1),-1);",opts,"R2220");
        run("record m=cadmesh(cadbox(0,0,0,1,1,1),1e-5);",opts,"R2220");
        run("record m=cadmesh(caddisk(0,0,1),0.2,options(mode=\"volume\"));",opts,"R2220");
        run("record m=cadmesh(caddisk(0,0,1),0.2,options(region_map=[80,80]));",opts,"R2220");
        run("record a=cadintersect(caddisk(0,0,1),caddisk(10,0,1));",opts,"R2220");
        run("record a=cadread(\"user.geo\");",opts,"R2220");
        run("record a=cadbox(0,1);",opts,"E2220");
        run("record a=cadextrude(1,0,0,1);",opts,"E2220");
        run("record a=cadmesh(cadmesh(caddisk(0,0,1),0.1),0.1);",opts,"E2220");
        run("record a=cadmesh(caddisk(0,0,1),0.1,options(bad=1));",opts,"Unknown geometry option");
        int calls=0;
        try {
            penta::cad::model("cadsphere",{0,0,0,1},{},{},[&]{if(++calls==2)throw std::runtime_error("stopped");});
            throw std::runtime_error("Cancellation ignored.");
        } catch(const std::exception& e) {expect(std::string(e.what())=="stopped","Worker cancellation failed.");}
        for (const char* ext:{"brep","stp","igs","vtk"}) fs::remove(dir/(std::string("test file.")+ext));
        expect(fs::remove(dir),"Unexpected CAD test output.");
        std::cout<<checks<<" CAD checks passed\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<"CAD test directory "<<dir<<"\n"<<error.what()<<"\n";
        return 1;
    }
}
