#include <penta/builder_study.hpp>
#include <iostream>
#include <limits>
#include <map>
#include <stdexcept>

namespace {
using namespace penta::mp;
using namespace penta::mp::builder;
void check(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}
template<class F> void rejects(F run){
    try{run();}catch(const std::invalid_argument&){return;}
    throw std::runtime_error("Malformed study was accepted.");
}

// A host passes plain values, not Studio interpreter objects. A missing
// path has the same empty representation in all three lookup methods.
struct Data {
    std::map<std::string,Table> matrices;
    std::map<std::string,std::string> labels;
    std::map<std::string,std::vector<std::string>> names;
    Reader read(){
        return {[this](std::string_view s){return matrices[std::string(s)];},
                [this](std::string_view s){return labels[std::string(s)];},
                [this](std::string_view s){return names[std::string(s)];}};
    }
};
Model sample(){
    return parse(R"(record plate=cadrectangle(0,0,1,1);
record grid=cadmesh(plate,0.25);
record m=mpmodel("Plate");
m=mpcomponent(m,"plate",grid);
record answer=mpsolve(m);
)");
}
void meshBuilder(){
    auto m=sample();
    auto req=prepare(m,true);
    check(req.program.steps.size()==2 && req.grid=="grid" && req.solution.empty(),"Mesh-only prefix");
    rejects([]{prepare({},true);});
    rejects([&]{prepare(req.program,false);});
    Data host;
    host.matrices["grid.vertices"]={4,2,{0,0,1,0,1,1,0,1}};
    host.matrices["grid.cells"]={2,3,{1,2,3,1,3,4}};
    host.matrices["grid.boundary"]={4,3,{1,2,4,2,3,8,3,4,12,4,1,16}};
    host.matrices["grid.regions"]={2,1,{11,12}};
    auto preview=inspect(req,host.read());
    scene::Geometry geo(preview.mesh);
    auto tris=geo.surface(nullptr);
    auto pick=[&](const std::string& what){
        return geo.pick(tris,{.95,.2,1},{0,0,-1},what).value();
    };
    auto boundary=pick("boundary");
    check(boundary.tag==8 && boundary.index==1,"One-based tagged boundary");
    auto region=pick("region");
    check(region.tag==11 && region.index==0,"Region tag");
    m.steps.pop_back();
    auto selected=selection(m,boundary);
    check(selected.call=="mpselect" && selected.args.at(2)=="\"boundary\"" &&
          selected.options.at(0).first=="tags" && selected.options.at(0).second=="[8]","Named boundary");
    check(selection(m,region).options.at(0).second=="[11]","Named domain");
    auto corner=pick("vertex");
    auto point=selection(m,corner);
    check(point.options.at(0).first=="box" && point.options[0].second=="[1,0,0,1,0,0]","Vertex box");
    auto edge=selection(m,pick("edge"));
    check(edge.options.at(0).second=="[1,0,0,1,1,0]","Edge box");
    rejects([&]{selection(m,pick("probe"));});
    auto& mesh=m.steps[1];
    refine(mesh,corner,.25);
    refine(mesh,corner,.125);
    check(mesh.options.size()==1 && mesh.options[0].first=="refine_box" &&
        mesh.options[0].second=="[0.875,-0.125,-0.125,1.125,0.125,0.125,0.125]","Refinement box replacement");
    rejects([&]{refine(mesh,corner,-1);});
    rejects([&]{refine(m.steps[0],corner,.5);});
    corner.low[0]=std::numeric_limits<double>::infinity();
    rejects([&]{refine(mesh,corner,.25);});
    m.steps.push_back(selected);
    check(source(parse(source(m)))==source(m),"Named selection source round trip");
    host.matrices["grid.cells"].data[0]=0;
    rejects([&]{inspect(req,host.read());});
    host.matrices["grid.cells"].data[0]=1.5;
    rejects([&]{inspect(req,host.read());});
    host.matrices["grid.cells"].data[0]=1;
    host.matrices["grid.boundary"].data[2]=0;
    rejects([&]{inspect(req,host.read());});
}

void heat(){
    auto req=prepare(sample(),false);
    check(req.solution=="answer" && req.grid=="grid","Solved request");
    Data host;
    host.matrices["answer.points"]={6,2,{0,0,1,0,0,1,.5,0,.5,.5,0,.5}};
    host.matrices["answer.cells"]={1,3,{1,2,3}};
    host.matrices["answer.times"]={1,3,{0,.5,1}};
    host.matrices["answer.samples"]={3,3,{1,2,3,4,5,6,7,8,9}};
    host.matrices["answer.values"]={3,1,{3,6,9}};
    host.labels={{"answer.field","Temperature"},{"answer.unit","K"}};
    auto study=inspect(req,host.read());
    scene::Geometry geo(study.mesh);
    check(study.fields.size()==1 && study.mesh.points.size()==3 && !study.notes.empty(),"Quadratic corner values");
    const auto& f=study.fields[0];
    geo.validate(f);
    check(f.times.size()==3 && f.times[1]==.5 && f.name=="Temperature" && f.unit=="K","Transient metadata");
    check(f.values[1]==std::vector<double>({2,5,8}),"Time slice");
    check(geo.summary(f.values[1]).integral==2.5,"Integrated field");
    host.matrices["answer.samples"].columns=2;
    rejects([&]{inspect(req,host.read());});
    host.matrices["answer.samples"]={};
    host.matrices["answer.times"]={};
    host.matrices["answer.values"]={3,2,{2,3,4,5,6,7}};
    auto pair=inspect(req,host.read());
    check(pair.fields.size()==2 && pair.fields[1].values[0][2]==7,"Stationary component extraction");
}

void vectorStudy(){
    Data host;
    auto req=prepare(sample(),false);
    Table points{4,3,{0,0,0,1,0,0,0,1,0,0,0,1}};
    Table values{4,3,{3,4,0,0,4,3,0,0,0,3,0,4}};
    host.matrices["answer.points"]=points;
    host.matrices["answer.cells"]={1,4,{1,2,3,4}};
    host.matrices["answer.times"]={2,1,{0,1}};
    host.names["answer.solutions"]={"flow"};
    host.names["answer.flow_frames"]={"frame1","frame2"};
    host.names["answer.solutions.flow"]={"velocity","pressure"};
    host.matrices["answer.solutions.flow.points"]=points;
    host.matrices["answer.solutions.flow.values"]=values;
    for(int i=1;i<=2;++i){
        std::string root="answer.flow_frames.frame"+std::to_string(i)+".flow.";
        host.matrices[root+"values"]=values;
        host.matrices[root+"pressure"]={4,1,{double(i),0,1,1}};
    }
    auto flow=inspect(req,host.read());
    check(flow.fields.size()==2 && flow.mesh.dimension==3,"Flow study");
    scene::Geometry geo(flow.mesh);
    for(const auto& f:flow.fields)geo.validate(f);
    auto& v=flow.fields[0];
    check(v.vectors[0][1]==scene::Point{0,4,3} && v.values[1][0]==5,"Velocity and magnitude");
    check(flow.fields[1].unit=="Pa" && flow.fields[1].values[1][0]==2,"Time-dependent pressure");
    host.names["answer.flow_frames"]={};
    host.names["answer.solutions.flow"]={"displacement"};
    auto solid=inspect(req,host.read());
    check(solid.fields.size()==1 && solid.fields[0].displacement,"Displacement metadata");
    geo.validate(solid.fields[0]);
    auto surfaces=geo.surface(&solid.fields[0],{-1,0,0,.5});
    check(surfaces.size()==4,"Deformed boundary");
}
}
int main(){
    try{
        meshBuilder();
        heat();
        vectorStudy();
        std::cout<<"Builder study tests passed.\n";
        return 0;
    }catch(const std::exception& e){
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
