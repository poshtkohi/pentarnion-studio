#include "penta/transform_edit.hpp"
#include <cmath>
#include <iostream>
#include <limits>
#include <numbers>
#include <stdexcept>

using namespace penta::mp;
using namespace penta::mp::gizmo;

namespace {
void expect(bool ok,const char* what) {
    if (!ok) throw std::runtime_error(what);
}

void rejected(builder::Model& model,std::size_t index,const Transform& t) {
    auto before=model;
    try { commit(model,index,t); }
    catch (const std::invalid_argument&) {
        expect(before==model,"failed edit changed the model");
        return;
    }
    throw std::runtime_error("invalid transform accepted");
}

void move() {
    auto model=builder::parse(R"(
real r=0.3;
% Keep the cylinder design.
record cylinder=cadcylinder(5e-1,-0.5,0,r,2*r);
record sheet=cadpolygon([0,0;1,0;0,1]);
record grid=cadmesh(cylinder,0.05);
% Keep this note.
)");
    auto old=model;
    Transform t;
    t.delta={-0.25,0.5,1};
    expect(commit(model,1,t)==1,"unexpected move focus");
    expect(builder::statement(model.steps[1])=="record cylinder = cadcylinder(0.25, 0, 1, r, 2*r);",
           "numeric base fields");
    expect(model.steps[1].comment==old.steps[1].comment && model.steps[2]==old.steps[2] &&
           model.steps[3]==old.steps[3] && model.trailingComment==old.trailingComment,"lost source data");
    expect(commit(model,2,t)==3,"polygon focus");
    expect(commit(model,3,t)==3 && model.steps.size()==5,"consecutive translations");
    expect(builder::statement(model.steps[3])=="record sheet = cadtranslate(sheet_source, -0.5, 1, 2);",
           "accumulated shift");
    expect(builder::parse(builder::source(model))==model,"move round trip");

    auto formula=builder::parse(R"(
real pitch=3;
record beam=cadbox(-1,(pitch/2),0,1,1,1);
record grid=cadmesh(beam,0.5);
real beam_source=0;)");
    expect(commit(formula,1,t)==2,"parametric move");
    expect(formula.steps[1].args[0]=="-1" && formula.steps[1].args[1]=="(pitch/2)" &&
           formula.steps[2].args[0]=="beam_source2" && formula.steps[3].args[0]=="beam","expression or name collision");
    t.delta={1,0,0};
    expect(commit(formula,1,t)==1 && formula.steps[1].args[1]=="(pitch/2)","unaffected formula");
    auto mixed=builder::parse("real r=2; record ball=cadsphere(0,r,0,1);");
    expect(commit(mixed,1,t)==2 && mixed.steps[1].args[0]=="0" &&
           bodyGroups(mixed).at(0).placement.position[0]==1,"drag on a literal axis with a parameter");
    expect(commit(mixed,2,t)==2 && bodyGroups(mixed).at(0).placement.position[0]==2,
           "repeated moves of a mixed-coordinate primitive");
    auto planar=builder::parse("record disc=caddisk(0,0,2);");
    expect(commit(planar,0,t)==0 && planar.steps[0].args[0]=="1","move in plane");
    t.delta={0,0,1};
    expect(commit(planar,0,t)==1 && planar.steps[1].call=="cadtranslate","raise face");
}

void rotationAndScale() {
    auto m=builder::parse(R"(
record a=cadbox(0,0,0,4,2,1);
a=cadfillet(a,0.1);
record g=cadmesh(a,0.2);)");
    Transform t;
    t.mode=Mode::Rotate;
    t.pivot={2,1,0.5};
    t.axis={0,1,0};
    t.angle=std::numbers::pi/2;
    expect(commit(m,1,t)==2,"rotation focus");
    expect(m.steps[1].type=="record" && m.steps[1].args[0]=="a" && m.steps[2].type.empty() &&
           m.steps[2].name=="a" && m.steps[2].call=="cadrotate","reassignment");
    const auto& args=m.steps[2].args;
    expect(args[0]==m.steps[1].name && args[1]=="2" && args[2]=="1" && args[3]=="0.5" &&
           args[4]=="0" && args[5]=="1" && args[6]=="0" && std::stod(args[7])==t.angle,"axis and radians");
    t.mode=Mode::Scale;
    t.factor=1.25;
    expect(commit(m,2,t)==5,"pivot scale focus");
    expect(m.steps[3].call=="cadtranslate" && m.steps[4].call=="cadscale" &&
           m.steps[5].call=="cadtranslate" && m.steps[5].name=="a" && m.steps[6].args[0]=="a",
           "pivot scale sequence");
    for (int j=0;j<3;++j)
        expect(std::stod(m.steps[3].args[j+1])==-t.pivot[j] && std::stod(m.steps[5].args[j+1])==t.pivot[j],
               "pivot moved");
    expect(std::stod(m.steps[4].args[1])==t.factor && builder::parse(builder::source(m))==m,"scale round trip");
    t.pivot={};
    expect(commit(m,5,t)==6 && m.steps[6].call=="cadscale","origin scale");

    auto nested=builder::parse(R"(
real r=1;
record grid=cadmesh(caddifference(caddisk(0,0,r),caddisk(0,0,r/2)),0.1,options(order=2));)");
    expect(commit(nested,1,t)==2,"inline geometry focus");
    expect(nested.steps[1].call=="caddifference" && nested.steps[1].args[1]=="caddisk(0,0,r/2)" &&
           nested.steps[2].call=="cadscale" && nested.steps[3].args[0]==nested.steps[2].name &&
           nested.steps[3].options.at(0).second=="2","lifted inline operation");
}


void close(Point actual,Point expected,const char* what) {
    for (int j=0;j<3;++j)
        expect(std::isfinite(actual[j]) && std::abs(actual[j]-expected[j])<2e-11,what);
}

Point rotate(const Placement& p,Point v) {
    Transform t;
    t.mode=Mode::Rotate;
    t.axis=p.axis;
    t.angle=p.angle;
    return gizmo::apply(t,v);
}

// Execute the emitted numeric CAD operations on a sample point, using
// their actual pivots rather than the compact editor's summary.
Point mapped(const builder::Model& m,const BodyGroup& body,Point v) {
    for (std::size_t i=body.first+1;i<=body.last;++i) {
        const auto& s=m.steps[i];
        Transform t;
        expect(s.args[0]==m.steps[i-1].name,"broken transform link");
        if (s.call=="cadtranslate") {
            for (int j=0;j<3;++j) t.delta[j]=std::stod(s.args[j+1]);
        } else if (s.call=="cadrotate") {
            t.mode=Mode::Rotate;
            for (int j=0;j<3;++j) {
                t.pivot[j]=std::stod(s.args[j+1]);
                t.axis[j]=std::stod(s.args[j+4]);
            }
            t.angle=std::stod(s.args[7]);
        } else {
            expect(s.call=="cadscale","unexpected CAD operation in body");
            t.mode=Mode::Scale;
            t.factor=std::stod(s.args[1]);
        }
        v=gizmo::apply(t,v);
    }
    return v;
}

void compactTorus() {
    auto m=builder::parse(R"(
real radius=3;
% Keep the design.
record ring=cadtorus(2,1,-1,radius,0.2);
record grid=cadmesh(ring,0.25);
record block=cadbox(1,2,3,2,3,4);
)");
    const auto original=m;
    auto groups=bodyGroups(m);
    expect(groups.size()==2 && groups[0].first==1 && groups[0].last==1 &&
           groups[1].first==3 && groups[1].last==3,"singleton body order");
    expect(!usesOrigin(m.steps[1]) && !usesOrigin(m.steps[3]),"primitive reference");
    close(groups[0].placement.position,{2,1,-1},"torus centre");
    close(groups[1].placement.position,{1,2,3},"box corner");

    // Reproduce legacy gestures. R_x(pi/2) R_z(pi/2) sends X to Z,
    // Y to -X and Z to -Y. Reversing the product would send X to Y.
    Transform t;
    t.mode=Mode::Rotate;
    t.axis={0,0,2};
    t.angle=std::numbers::pi/2;
    t.pivot={1.5,0.25,-0.5};
    auto index=commit(m,1,t);
    t.axis={1,0,0};
    t.pivot={0,2,1};
    index=commit(m,index,t);
    t.mode=Mode::Scale;
    t.factor=2;
    index=commit(m,index,t);
    t.pivot={4,-3,2};
    t.factor=1.5;
    index=commit(m,index,t);
    t.mode=Mode::Move;
    t.delta={1.25,-2,0.5};
    index=commit(m,index,t);
    m=builder::parse(builder::source(m));
    groups=bodyGroups(m);
    expect(groups.size()==2 && groups[0].first==1 && groups[0].last==index &&
           m.steps[index].name=="ring" && m.steps[index+1]==original.steps[2],"generated group");
    auto p=groups[0].placement;
    expect(!p.planar && p.factor==3,"accumulated scale");
    close(p.position,mapped(m,groups[0],{2,1,-1}),"accumulated pivots");
    close(rotate(p,{1,0,0}),{0,0,1},"world rotation order X");
    close(rotate(p,{0,1,0}),{-1,0,0},"world rotation order Y");
    close(rotate(p,{0,0,1}),{0,-1,0},"world rotation order Z");

    auto before=m;
    expect(setPlacement(m,groups[0],p)==index && m==before,"unchanged placement edited the source");
    p.position={3,-4,5};
    p.axis={2,-3,1};
    p.angle=-1.25;
    p.factor=1.6;
    auto at=setPlacement(m,groups[0],p);
    groups=bodyGroups(m);
    expect(groups.size()==2 && groups[0].last==at && m.steps[at].name=="ring" &&
           m.steps[1].args==original.steps[1].args && m.steps[1].comment==original.steps[1].comment &&
           m.steps[at+1]==original.steps[2] && m.steps[at+2]==original.steps[3],"lost design or dependency");
    close(groups[0].placement.position,p.position,"placement position");
    close(mapped(m,groups[0],{2,1,-1}),p.position,"pivot did not stay put");
    for (int k=0;k<3;++k) {
        Point unit{},v={2,1,-1};
        ++unit[k];
        ++v[k];
        auto expected=rotate(p,unit);
        for (int j=0;j<3;++j) expected[j]=p.position[j]+p.factor*expected[j];
        close(mapped(m,groups[0],v),expected,"absolute rotation and scale");
    }
    expect(builder::parse(builder::source(m))==m,"placement round trip");
    auto prior=m;
    expect(setPlacement(m,groups[0],p)==at && m==prior,"equivalent axis-angle added an edit");
    p.angle=0;
    p.factor=1;
    setPlacement(m,groups[0],p);
    auto identity=bodyGroups(m)[0].placement;
    expect(identity.axis==Point{0,0,1} && identity.angle==0,"stable identity axis");
    close(identity.position,p.position,"undo rotation and scale about reference");
}

void boundaries() {
    for (const char* src:{
        "record token=cadsphere(0,0,0,1);record ball=cadscale(token,2);",
        "record ball_source_extra=cadsphere(0,0,0,1);record ball=cadscale(ball_source_extra,2);",
        "record ball_source=cadsphere(0,0,0,1);record ball=cadscale(ball_source,1+1);",
        "record ball_source=cadsphere(0,0,0,1);% A manual step\nrecord ball=cadscale(ball_source,2);",
        "record ball_source=cadsphere(0,0,0,1);real r=2;record ball=cadscale(ball_source,2);",
        "record ball_source=cadsphere(0,0,0,1);record ball=cadscale(ball_source,2);display(ball_source.volume);",
        "record ball_source=cadsphere(0,0,0,1);record ball=cadscale(ball_source,2);"
            "record study=mpstudy(m,\"T\",options(initial=2*ball_source.volume));",
        "record ball_source=cadsphere(0,0,0,1);record ball=cadscale(ball_source,2);"
            "record another=cadunion(ball_source,ball);",
        "record ball_source=cadsphere(0,0,0,1);record ball=cadscale(ball_source,2);"
            "ball_source=cadsphere(0,0,0,2);"}) {
        const auto groups=bodyGroups(builder::parse(src));
        expect(groups.size()>=2 && groups[0].last==groups[0].first &&
               groups[1].last==groups[1].first,"a manual step or shared input was hidden");
    }
    auto m=builder::parse(R"(
record ball_source=cadsphere(0,0,0,1);
record ball=cadscale(ball_source,2);
real ball_source_count=3;
display("ball_source",ball_source_count);
% ball_source
)");
    expect(bodyGroups(m).size()==1,"identifier substrings and comments are not references");
    auto old=bodyGroups(m)[0];
    m.steps[1].args[1]="1+1";
    const auto before=m;
    try {setPlacement(m,old,old.placement);throw std::runtime_error("stale group accepted");}
    catch (const std::invalid_argument&) {expect(m==before,"stale edit changed source");}

    m=builder::parse(R"(
real r=3;
record disc=caddisk(r,0,1);
record fitted=cadtranslate(disc,2,0,0);
record plate=cadrectangle(0,0,10,10);
record frame=caddifference(plate,fitted);
)");
    auto groups=bodyGroups(m);
    expect(groups.size()==4 && groups[3].placement.planar && usesOrigin(m.steps[1]),
           "planar Boolean or symbolic anchor");
    for (int i:{1,0}) {
        Placement p=groups[i].placement;
        p.position[1]=2;
        auto first=groups[i].first;
        const auto args=m.steps[first].args;
        const auto last=setPlacement(m,groups[i],p);
        groups=bodyGroups(m);
        expect(groups.size()==4 && groups[i].last==last && last==first+1 && m.steps[first].args==args,
               "explicit shift or mixed expression was overwritten");
        close(groups[i].placement.position,p.position,"relative origin shift");
    }
    auto p=groups[3].placement;
    p.angle=-0.75;
    p.factor=1.3;
    setPlacement(m,groups[3],p);
    auto frame=bodyGroups(m)[3];
    expect(frame.placement.planar && frame.placement.axis==Point{0,0,1} &&
           std::abs(frame.placement.angle+0.75)<1e-12,"planar signed angle");
    const auto current=m;
    auto reject=[&](Placement target) {
        try { setPlacement(m,frame,target); throw std::runtime_error("invalid placement accepted"); }
        catch (const std::invalid_argument&) {expect(current==m,"failed placement changed model");}
    };
    p.position[2]=1;
    reject(p);
    p.position[2]=0;
    p.axis={1,0,0};
    reject(p);
    p.axis={};
    reject(p);
    p.axis={0,0,1};
    p.factor=0;
    reject(p);
    p.factor=1e-10;
    reject(p);
    p.factor=std::numeric_limits<double>::infinity();
    reject(p);
}

void invalid() {
    auto m=builder::parse("real a=0; record b=cadbox(0,0,0,1,1,1);record g=cadmesh(b,0.1);");
    auto original=m;
    Transform t;
    t.delta={1e-15,0,0};
    commit(m,1,t);
    t.mode=Mode::Rotate;
    t.angle=2*std::numbers::pi;
    commit(m,1,t);
    t.mode=Mode::Scale;
    commit(m,1,t);
    expect(m==original,"identity gesture");
    t.factor=2;
    rejected(m,0,t);
    rejected(m,2,t);
    rejected(m,30,t);
    for (double f:{0.,-1.,1e-8,1e13,std::numeric_limits<double>::infinity()}) {
        t.factor=f;
        rejected(m,1,t);
    }
    t.mode=Mode::Rotate;
    t.angle=0.3;
    t.axis={};
    rejected(m,1,t);
    t.mode=Mode::Move;
    t.delta={0,std::numeric_limits<double>::quiet_NaN(),1};
    rejected(m,1,t);
    t.delta={1,0,0};
    auto overflowing=builder::parse("record b=cadbox(1e12,0,0,1,1,1);");
    rejected(overflowing,0,t);
    auto full=builder::parse("record a=cadread(\"panel.step\");");
    full.steps.resize(4096,builder::parse("display(1);").steps.front());
    rejected(full,0,t);
}
} // namespace

int main() {
    try {
        move();
        rotationAndScale();
        invalid();
        compactTorus();
        boundaries();
        std::cout<<"Model Builder transform edit checks passed.\n";
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
