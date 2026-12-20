#include <penta/gizmo.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <numbers>
#include <stdexcept>

using namespace penta::mp;
using namespace penta::mp::gizmo;

namespace {
void expect(bool ok,const char* what) {if(!ok) throw std::runtime_error(what);}
bool near(double a,double b) {return std::abs(a-b)<1e-10;}
bool same(Point a,Point b) {return near(a[0],b[0]) && near(a[1],b[1]) && near(a[2],b[2]);}
bool shown(const std::vector<Path>& paths,Handle h) {
    return std::any_of(paths.begin(),paths.end(),[&](auto& path){return path.handle==h;});
}
constexpr double pi=std::numbers::pi;

void testPaths() {
    Frame f;
    f.screen={240,150};
    const auto x=paths(f,Mode::Move);
    expect(x.size()==4 && shown(x,Handle::XY) && !shown(x,Handle::Z),"edge-on handles");
    expect(pick(f,Mode::Move,{243,152})==Handle::Center,"center");
    expect(pick(f,Mode::Move,{290,151})==Handle::X,"axis");
    expect(pick(f,Mode::Move,{345,150})==Handle::None &&
           pick(f,Mode::Move,{345,150},8,15)==Handle::X,"optional axis label");
    expect(pick(f,Mode::Move,{266,125})==Handle::XY,"pad");
    expect(pick(f,Mode::Move,{200,130})==Handle::None,"background click");
    expect(pick(f,Mode::Scale,{240,60})==Handle::Y,"scale");
    expect(pick(f,Mode::Scale,f.screen)==Handle::None,"scale at pivot");
    const auto rings=paths(f,Mode::Rotate);
    expect(rings.size()==1 && rings[0].points.front()==rings[0].points.back(),"closed ring");
    expect(pick(f,Mode::Rotate,{150,150})==Handle::Z,"pick ring");

    // Orthographic view of a cube from the positive octant.
    const double a=1/std::sqrt(2.),b=1/std::sqrt(6.),c=1/std::sqrt(3.);
    f.right={a,-a,0}; f.up={b,b,-2*b}; f.eye={c,c,c};
    for(auto mode:{Mode::Move,Mode::Rotate,Mode::Scale}) {
        auto handles=paths(f,mode);
        expect(handles.size()==(mode==Mode::Move?7:3),"missing 3D handles");
        for(const auto& path:handles) {
            if(path.points.size()==4) {
                Pixel center{};
                for(auto p:path.points) {center[0]+=p[0]/4;center[1]+=p[1]/4;}
                expect(pick(f,mode,center)==path.handle,"pad center");
            } else if(path.points.size()==2)
                expect(pick(f,mode,path.points.back())==path.handle,"axis tip");
            else if(mode==Mode::Rotate) {
                auto p=path.points.at(12),q=path.points.at(36);
                expect(pick(f,mode,p)==path.handle,"3D ring");
                auto t=drag(f,mode,path.handle,p,q).transform;
                expect(near(t.angle,pi/2),"inverse projection for rings");
            }
        }
    }
    const Point step{0,1.2,-2.3};
    auto yz=drag(f,Mode::Move,Handle::YZ,f.screen,project(f,step));
    expect(same(yz.transform.delta,step),"oblique plane");
    auto z=drag(f,Mode::Move,Handle::Z,f.screen,project(f,{0,0,-2}));
    expect(same(z.transform.delta,{0,0,-2}),"foreshortened axis");
    const auto free=drag(f,Mode::Move,Handle::Center,f.screen,project(f,step));
    expect(near(free.transform.delta[0]+free.transform.delta[1]+free.transform.delta[2],0),
           "center moved in camera plane");
    f.planar=true;
    expect(!shown(paths(f,Mode::Move),Handle::Z) && paths(f,Mode::Rotate).size()==1,"planar");
    expect(same(drag(f,Mode::Move,Handle::Center,f.screen,project(f,{5,2,0})).transform.delta,{5,2,0}),
           "center constrained to XY");
}

void testTransform() {
    Frame f;
    f.pivot={0.2,-3.1,7}; f.screen={90,30}; f.scale=100;
    auto rot=drag(f,Mode::Rotate,Handle::Z,{180,30},{90,-60}).transform;
    expect(near(rot.angle,pi/2) && same(gizmo::apply(rot,{2.2,-3.1,7}),{0.2,-1.1,7}),"pivot rotation");
    auto scale=drag(f,Mode::Scale,Handle::X,{160,30},{125,36}).transform;
    expect(near(scale.factor,.5) && same(gizmo::apply(scale,{2.2,.9,9}),{1.2,-1.1,8}),"uniform scale");
    auto move=drag(f,Mode::Move,Handle::X,{110,30},{160,4}).transform;
    expect(same(gizmo::apply(move,f.pivot),{.7,-3.1,7}),"move from press position");
    const Settings snap{Snap::Grid,.5,pi/6,.25};
    auto shift=drag(f,Mode::Move,Handle::X,{110,30},{166,4},snap).transform;
    expect(same(gizmo::apply(shift,f.pivot),{1,-3.1,7}),"world grid excludes locked axes");
    auto angle=drag(f,Mode::Rotate,Handle::Z,{180,30},{145,110},snap).transform;
    expect(near(angle.angle,-pi/3),"negative angle snap");
    auto stretch=drag(f,Mode::Scale,Handle::Y,{90,-50},{90,-86},snap).transform;
    expect(near(stretch.factor,1.5),"scale snap");
    expect(drag(f,Mode::Scale,Handle::Y,{90,-50},{90,90},snap).transform.factor>0,"bounded scale");
    expect(near(drag(f,Mode::Scale,Handle::X,f.screen,{120,30}).transform.factor,1),"zero radius");
    expect(near(drag(f,Mode::Rotate,Handle::X,f.screen,{20,30}).transform.angle,0),"edge-on ring");
    expect(same(drag(f,Mode::Move,Handle::YZ,f.screen,{20,30}).transform.delta,{}),"edge-on pad");
    expect(same(drag(f,Mode::Move,Handle::X,f.screen,f.screen,snap).transform.delta,{}),"click on grid");
    f.scale=std::numeric_limits<double>::quiet_NaN();
    expect(paths(f,Mode::Move).empty() && same(drag(f,Mode::Move,Handle::X,f.screen,{50,10}).transform.delta,{}),
           "invalid frame");
}

void testSnap() {
    Frame f; f.scale=100; f.screen={0,200};
    scene::Body a;
    a.points={{1,1,2},{2,1,4},{1,2,6}};
    a.edges={{0,1},{1,2},{2,0}};
    a.triangles={{0,1,2}};
    std::vector<scene::Body> bodies(4,a);
    for(int i=1;i<4;++i) for(auto& p:bodies[i].points) p[2]+=i;
    const std::size_t excluded[]={2,3};
    auto snap=[&](Pixel p,Snap s,Handle h=Handle::Center) {
        return drag(f,Mode::Move,h,f.screen,p,Settings{s},bodies,excluded);
    };
    auto v=snap({104,96},Snap::Vertex);
    expect(v.target && same(*v.target,{1,1,3}) && same(v.transform.delta,*v.target),"nearest other vertex");
    auto e=snap({150,108},Snap::Edge);
    expect(e.target && same(*e.target,{1.5,1,4}),"edge interpolation");
    auto r=snap({120,70},Snap::Surface,Handle::Y);
    expect(r.target && same(*r.target,{1.2,1.3,4.6}),"foremost surface interpolation");
    expect(same(r.transform.delta,{0,1.3,0}),"feature snap respects axis");
    expect(!snap({130,70},Snap::Vertex).target && !snap({130,70},Snap::Edge).target,"pixel tolerance");
    expect(!snap({186,15},Snap::Surface).target,"outside triangle");
    f.planar=true;
    expect(same(snap({104,96},Snap::Vertex).transform.delta,{1,1,0}),"snap respects planar lock");
    bodies[0].edges={{0,25}}; bodies[0].triangles={{1,2,9}};
    expect(snap({150,108},Snap::Edge).target && snap({120,70},Snap::Surface).target,"ignore invalid indices");
}
}

int main() {
    try {
        testPaths();
        testTransform();
        testSnap();
        std::cout<<"Native transform and snapping checks passed.\n";
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
