#include <penta/scene.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace penta::mp::scene;
void expect(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}
bool close(double a,double b){return std::abs(a-b)<1e-11;}
template<class F> void rejected(F run){
    try{run();}catch(const std::invalid_argument&){return;}
    throw std::runtime_error("Invalid scene input accepted.");
}
void bodies(){
    Body a{"base","copper",2,{{0,0,0},{1,0,0},{1,1,0},{0,1,0}},{{0,1,2},{0,2,3}},{{0,1},{1,2},{2,3},{3,0}}};
    auto b=a;
    b.name="cap";
    b.material="glass";
    for(auto& p:b.points)p[2]=2;
    auto c=a;
    c.name="tab";
    for(auto& p:c.points)p[0]+=2;
    auto d=c;
    d.name="copper";
    d.material="";
    for(auto& p:d.points)p[0]+=2;
    BodyScene scene({a,b,c,d});
    expect(scene.dimension()==3 && scene.dimension(0)==2,"Flat and stacked body dimensions");
    expect(scene.bounds().first==Point{} && scene.bounds().second==Point{5,1,2},"Assembly bounds");
    expect(scene.bounds(1).first==Point{0,0,2},"Individual bounds");
    expect(scene.colour(0)==scene.colour(2) && scene.colour(0)!=scene.colour(1)
        && scene.colour(0)!=scene.colour(3),"Material and object colours");
    expect(scene.normals(0).at(0)==Point{0,0,1},"Surface normals");
    Point eye{.2,.6,3},ray{0,0,-1};
    expect(scene.pick(eye,ray)==1 && scene.pick(eye,ray,0)==0,"Nearest and isolated picks");
    expect(scene.pick({.3,.7,-1},{0,0,3})==0,"Pick from behind");
    expect(!scene.pick({1.5,0,3},ray) && !scene.pick(eye,{0,0,1}),"Miss and behind observer");
    BodyScene empty({});
    expect(!empty.pick(eye,ray) && empty.bodies().empty(),"Blank geometry");
    rejected([&]{scene.pick(eye,{});});
    rejected([&]{scene.pick(eye,ray,4);});
    rejected([&]{BodyScene invalid({a,a});});
    auto broken=a;
    broken.triangles[1][2]=0;
    rejected([&]{BodyScene invalid({broken});});
    broken=a;
    broken.edges[0][0]=4;
    rejected([&]{BodyScene invalid({broken});});
    broken=a;
    broken.points[0][0]=std::nan("");
    rejected([&]{BodyScene invalid({broken});});
    bool cancelled=false;
    try{BodyScene interrupted({a},[]{throw std::runtime_error("cancelled");});}
    catch(const std::runtime_error&){cancelled=true;}
    expect(cancelled,"CAD validation cancellation");
}

void planar(){
    Mesh mesh{2,{{0,0,0},{1,0,0},{1,1,0},{0,1,0}},{{0,1,2},{0,2,3}},
              {{1,2},{2,3},{3,0},{0,1}},{2,7},{11,12,13,14}};
    Geometry g(mesh);
    Field f{"T","K",{0,1},{{1,2,4,3},{2,3,5,4}},
            {std::vector<Point>(4,{.1,0,0}),std::vector<Point>(4,{.3,0,0})}};
    g.validate(f);
    auto stats=g.summary(f.values.front());
    expect(close(stats.minimum,1) && close(stats.maximum,4) && close(stats.mean,2.5)
        && close(stats.integral,2.5) && close(stats.measure,1),"Triangle P1 statistics");
    auto tri=g.surface(&f);
    expect(tri.size()==2 && close(g.quality()[0],std::sqrt(3.)/2),"Triangle quality");
    Point ray{0,0,-1};
    auto probe=g.pick(tri,{.2,.75,3},ray,"probe");
    expect(probe && probe->index==1 && close(probe->value,2.7),"Probe interpolation");
    auto domain=g.pick(tri,{.2,.75,3},ray,"region");
    expect(domain && domain->tag==7 && domain->high==Point{1,1,0},"Domain tag and bounds");
    auto edge=g.pick(tri,{.2,.01,3},ray,"edge");
    expect(edge && edge->index==1 && edge->low==Point{} && edge->high==Point{1,0,0},"Edge");
    auto vert=g.pick(tri,{.92,.98,1},ray,"vertex");
    expect(vert && vert->index==2 && vert->point==Point{1,1,0},"Vertex");
    auto boundary=g.pick(tri,{.95,.2,3},ray,"boundary");
    expect(boundary && boundary->index==0 && boundary->tag==11 && close(boundary->point[0],1) && close(boundary->value,2.4),"Boundary tag");
    expect(!g.pick(tri,{2,2,3},ray,"probe"),"Ray missed");
    auto stream=g.trace(f,{.1,.3,0},0,false);
    expect(stream.size()>10 && stream.back()[0]<=1 && close(stream.back()[1],.3),"Streamline");
    auto path=g.trace(f,{.1,.3,0},1,true,10);
    expect(close(path.back()[0],.3) && close(path.back()[1],.3),"Temporal interpolation");
    expect(g.trace(f,{2,.3,0},1,true).empty(),"External particle");
    rejected([&]{g.surface(&f,{0,.5});});
    rejected([&]{g.surface(&f,{-1,0,0,2});});
    f.displacement=true;
    auto deformed=g.surface(&f,{-1,0,1,2});
    expect(close(deformed[0].nodes[0].point[0],.6) && g.mesh().points[0]==Point{},"Displacement view");
    f.times[1]=0;
    rejected([&]{g.validate(f);});
    f.times[1]=1;
    f.values[1].pop_back();
    rejected([&]{g.validate(f);});
    mesh.cells[1][0]=25;
    rejected([&]{Geometry invalid(mesh);});
    mesh.cells[1][0]=2;
    rejected([&]{Geometry invalid(mesh);});
}

void volume(){
    Mesh mesh{3,{{0,0,0},{1,0,0},{0,1,0},{0,0,1},{0,0,-1}},{{0,1,2,3},{0,1,2,4}},
              {{1,2,3}},{77,88},{42}};
    Geometry g(mesh);
    Field f{"a","",{0},{{0,1,1,0,0}},{std::vector<Point>(5,{0,0,.1})}};
    g.validate(f);
    expect(g.mesh().faces.size()==6 && g.mesh().tags.back()==0,"Complete partial boundary without inventing tags");
    auto exterior=g.surface(&f);
    auto hit=g.pick(exterior,{.2,.3,4},{0,0,-1},"boundary");
    expect(hit && hit->tag==42 && hit->index==0 && close(hit->point[2],.5),"Frontmost tetrahedron facet");
    auto stats=g.summary(f.values[0]);
    expect(close(stats.mean,.5) && close(stats.measure,1./3) && close(stats.integral,1./6),"Tetrahedral statistics");
    auto coplanar=g.surface(&f,{2,0});
    expect(coplanar.size()==1,"Unique shared planar facet");
    auto cut=g.surface(&f,{2,.25});
    expect(cut.size()==1,"Planar cut");
    auto sample=g.pick(cut,{.2,.3,4},{0,0,-1},"probe");
    expect(sample && close(sample->value,.5) && close(sample->point[2],.25),"Point on section");
    expect(!g.pick(cut,{.2,.3,4},{0,0,-1},"boundary"),"Section is not a boundary");
    auto iso=g.surface(&f,{3,.5});
    expect(iso.size()==4,"Quadrilateral section split");
    double area=0;
    for(auto& tri:iso){
        for(auto& v:tri.nodes)expect(close(v.value,.5) && close(v.point[0]+v.point[1],.5),"Isosurface");
        auto a=tri.nodes[0].point,b=tri.nodes[1].point,c=tri.nodes[2].point;
        area+=std::abs((b[0]-a[0])*(c[2]-a[2])-(b[2]-a[2])*(c[0]-a[0]))/2;
    }
    expect(close(area,.5),"Projected area of triangulated isosurface");
    auto curve=g.trace(f,{.1,.1,-.4},0,false);
    expect(curve.back()[2]>.7,"Stream crosses internal face");
    bool stopped=false;
    try{g.surface(&f,{},[]{throw std::runtime_error("cancel");});}
    catch(const std::runtime_error&){stopped=true;}
    expect(stopped,"Cancellation");
}

void hierarchy(){
    Mesh mesh;
    for(std::size_t i=0;i<40;++i){
        double x=double(i);
        mesh.points.insert(mesh.points.end(),{{x,0,0},{x+1,0,0},{x,1,0}});
        mesh.cells.push_back({3*i,3*i+1,3*i+2});
    }
    Geometry g(mesh);
    Field flow{"v","",{0,1},{},{std::vector<Point>(120,{0,.2,0}),std::vector<Point>(120,{0,.2,0})}};
    for(std::size_t i=0;i<40;++i){
        auto p=g.trace(flow,{double(i)+.1,.15,0},1,true);
        expect(!p.empty() && close(p.back()[1],.35),"Spatial search");
    }
}
}

int main(){
    try{
        bodies();
        planar();
        volume();
        hierarchy();
        std::cout<<"Multiphysics scene tests passed.\n";
        return 0;
    }catch(const std::exception& e){
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
