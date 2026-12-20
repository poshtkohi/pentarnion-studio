#include "penta/thermomechanics.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Id=std::size_t;
void require(bool ok,const char* description) {
    if (!ok) throw std::runtime_error(description);
}
void near(double actual,double expected,double tolerance=1.e-8) {
    if (!(std::abs(actual-expected)<=tolerance*std::max(1.,std::abs(expected)))) {
        std::cerr<<"Expected "<<expected<<", got "<<actual<<'\n';
        throw std::runtime_error("solid reference comparison failed");
    }
}
template<class F> void rejects(F&& f,std::string text) {
    try {f();}
    catch (const std::exception& e) {
        if (std::string(e.what()).find(text)!=std::string::npos) return;
        throw;
    }
    throw std::runtime_error("Expected a diagnostic containing "+text);
}
Component square(Id n=1) {
    Component c;
    c.mesh.dimension=2;
    for (Id j=0;j<=n;++j) for (Id i=0;i<=n;++i)
        c.mesh.vertices.push_back({double(i)/n,double(j)/n});
    for (Id j=0;j<n;++j) for (Id i=0;i<n;++i) {
        const Id a=j*(n+1)+i,b=a+1,d=a+n+1,e=d+1;
        c.mesh.cells.push_back({{a,b,e},1});
        c.mesh.cells.push_back({{a,e,d},2});
        if (!i) c.mesh.boundary.push_back({{a,d},1});
        if (i+1==n) c.mesh.boundary.push_back({{e,b},2}); // intentionally reversed
        if (!j) c.mesh.boundary.push_back({{a,b},3});
        if (j+1==n) c.mesh.boundary.push_back({{d,e},4});
    }
    c.selections={{"left",Entity::Boundary,{1},{}},{"right",Entity::Boundary,{2},{}},
                  {"bottom",Entity::Boundary,{3},{}},{"top",Entity::Boundary,{4},{}},
                  {"all",Entity::Boundary,{},{}},{"origin",Entity::Vertex,{1},{}},
                  {"A",Entity::Region,{1},{}},{"B",Entity::Region,{2},{}}};
    return c;
}
SolidStudy extension() {
    SolidStudy s;
    s.mode="plane_stress";
    ElasticMaterial m;
    m.young=1000;
    m.poisson=.25;
    s.regions.push_back({"",m});
    s.boundaries={{"left","roller"},{"bottom","roller"},{"right","traction",{10,0}}};
    return s;
}
void plane() {
    auto s=extension();
    auto c=square();
    c.thickness={{200},"mm"};
    for (int k:{1,2}) for (auto solver:{"direct","gmres","minres"}) {
        s.order=k;
        s.solver=solver;
        auto r=solveSolid(c,s);
        require(r.iterations==1 && r.linearIterations>0 && r.history.size()==2,"linear solve history");
        near(r.reaction[0],-2);
        near(r.applied[0],2);
        near(r.moment[2],1);
        near(r.energy,.01);
        for (Id i=0;i<r.displacement.size();++i) {
            near(r.displacement[i][0],.01*r.space.points[i][0]);
            near(r.displacement[i][1],-.0025*r.space.points[i][1]);
        }
        for (auto t:r.stress) {near(t[0],10);near(t[4],0);near(t[8],0);}
        for (auto t:r.strain) near(t[8],-.0025);
    }
    s.boundaries[2]={"right","pressure",{10}};
    s.mode="plane_strain";
    c.lengthUnit="mm";
    auto r=solveSolid(c,s);
    near(r.reaction[0],.002);
    for (auto t:r.stress) {near(t[0],-10);near(t[4],0);near(t[8],-2.5);}
    // Rotate the same plate in its plane and use a true oblique roller.
    c.lengthUnit="m";
    const double k=std::sqrt(.5);
    for (auto& p:c.mesh.vertices) p={k*(p[0]-p[1]),k*(p[1]+p[0])};
    r=solveSolid(c,s);
    near(r.reaction[0],2*k);
    near(r.reaction[1],2*k);
}
void mixed() {
    auto s=extension();
    s.mode="plane_strain";
    s.mixed=true;
    auto c=square(2);
    for (double nu:{.49999,.5}) for (auto solver:{"direct","minres","gmres"}) {
        s.solver=solver;
        s.regions[0].material.poisson=nu;
        auto r=solveSolid(c,s);
        require(!r.pressureGauges && r.pressure.size()==9,"pressure size or spurious pin");
        for (double p:r.pressure) near(p,-10*(1+nu)/3);
        for (Id i=0;i<r.displacement.size();++i) {
            near(r.displacement[i][0],.01*(1-nu*nu)*r.space.points[i][0]);
            near(r.displacement[i][1],-.01*nu*(1+nu)*r.space.points[i][1]);
        }
    }
    // In a fully confined volume only a pressure difference is determined.
    // Body loading admits u=0, p=2*x-1 with zero volume mean.
    s.boundaries={{"left","roller"},{"right","roller"},{"bottom","roller"},{"top","roller"}};
    s.solver="direct";
    s.bodyForce={2};
    auto r=solveSolid(c,s);
    require(r.pressureGauges==1,"missing pressure gauge");
    for (Id i=0;i<r.pressure.size();++i) near(r.pressure[i],2*r.space.points[i][0]-1);
    near(r.reaction[0],-2);
    s.regions[0].freeStrain=.01;
    rejects([&]{solveSolid(c,s);},"volume");
}
void expansion() {
    const auto c=square(2);
    auto s=extension();
    s.boundaries={{"origin","fixed"},{"bottom","roller"}};
    const double a=.005,b=.002;
    s.regions[0].freeStrain=a;
    s.freeStrain=[&](Id,const Bary&,const Point& x) {return b*x[0];};
    auto r=solveSolid(c,s);
    // A linear temperature gradient has a compatible quadratic stress-free
    // displacement in plane stress, including the local thickness extension.
    for (Id i=0;i<r.displacement.size();++i) {
        const auto [x,y,z]=r.space.points[i];
        near(r.displacement[i][0],a*x+.5*b*(x*x-y*y));
        near(r.displacement[i][1],a*y+b*x*y);
    }
    for (const auto& t:r.stress) for (double x:t) near(x,0);
    near(r.energy,0);
}
void heterogeneous() {
    auto s=extension();
    s.regions[0].selection="A";
    s.regions[0].density=2;
    s.regions.push_back({"B",s.regions[0].material,4});
    s.regions[1].material.young=2000;
    s.gravity={0,-10};
    s.boundaries={{"left","fixed"},{"right","traction",{0,5}}};
    auto r=solveSolid(square(),s);
    near(r.applied[1],-25);
    near(r.reaction[1],25);
    near(r.moment[2],25./3);
    require(r.energy>0,"zero strain energy");
    s.regions[1].selection="A";
    rejects([&]{solveSolid(square(),s);},"Overlapping");
    s.regions.pop_back();
    rejects([&]{solveSolid(square(),s);},"no solid material");
}
void volume() {
    Component c;
    c.mesh={3,{{0,0,0},{1,0,0},{0,1,0},{0,0,1}},{{{0,2,1,3},1}},
        {{{0,2,3},1},{{1,0,3},2},{{0,1,2},3},{{1,3,2},4}},{}};
    c.selections={{"yz",Entity::Boundary,{1},{}},{"xz",Entity::Boundary,{2},{}},
                  {"xy",Entity::Boundary,{3},{}},{"outer",Entity::Boundary,{4},{}}};
    auto s=extension();
    s.mode="3d";
    s.boundaries={{"yz","roller"},{"xz","roller"},{"xy","roller"},{"outer","pressure",{3}}};
    for (int k:{1,2}) {
        s.order=k;
        s.mixed=k==2;
        auto r=solveSolid(c,s);
        near(r.stress[0][0],-3);
        near(r.stress[0][4],-3);
        near(r.stress[0][8],-3);
        near(r.energy,.5*9/((1000/.5)*2));
        near(r.cellMeasure[0],1./6);
        for (auto p:r.pressure) near(p,3);
        for (int j=0;j<3;++j) near(r.reaction[j],1.5);
    }
}
void nonlinear() {
    auto c=square(2);
    auto s=extension();
    s.mode="plane_strain";
    s.regions[0].material.model="neo_hookean";
    s.boundaries={{"left","roller"},{"right","prescribed",{.2},0},{"bottom","roller"},{"top","roller"}};
    s.loadSteps=4;
    auto p=SolidLaw(s.regions[0].material).evaluate({.2});
    for (bool mixed:{true,false}) {
        s.mixed=mixed;
        auto r=solveSolid(c,s);
        require(r.iterations>=4 && r.history.size()==r.iterations+4,"nonlinear step history");
        near(r.energy,p.energy);
        near(r.loadHistory.front(),.25);
        near(r.loadHistory.back(),1);
        for (Id i=0;i<r.stress.size();++i) {
            near(r.stress[i][0],p.stress[0]);
            near(r.stress[i][4],p.stress[4]);
            near(r.volumeRatio[i],1.2);
        }
    }
    // Recover the same extension by applying a reference traction.
    s.boundaries[1]={"right","traction",{p.piola[0]}};
    auto r=solveSolid(c,s);
    near(r.reaction[0],-p.piola[0]);
    for (Id i=0;i<r.displacement.size();++i) near(r.displacement[i][0],.2*r.space.points[i][0]);
    s.loadSteps=1;
    s.boundaries[1]={"right","prescribed",{-1.5},0};
    rejects([&]{solveSolid(c,s);},"deformed");
}
void cantilever() {
    auto c=square(8);
    for (auto& p:c.mesh.vertices) p[0]*=4;
    auto s=extension();
    s.mode="plane_strain";
    s.regions[0].material.young=1e6;
    s.regions[0].material.poisson=.4999;
    s.boundaries={{"left","fixed"},{"right","traction",{0,-100}}};
    s.order=1;
    auto prim=solveSolid(c,s);
    s.order=2;
    s.mixed=true;
    auto mixed=solveSolid(c,s);
    near(prim.reaction[1],100,1e-6);
    near(mixed.reaction[1],100);
    near(mixed.moment[2],400);
    require(prim.residual<=s.tolerance && mixed.residual<=s.tolerance,"cantilever residual");
    require(prim.energy>0 && mixed.energy>prim.energy,"volumetric locking comparison");
    for (auto solver:{"minres","gmres"}) {
        s.solver=solver;
        auto iterative=solveSolid(c,s);
        near(iterative.energy,mixed.energy);
        near(iterative.moment[2],mixed.moment[2]);
        require(iterative.linearIterations<s.limits.maxIterations,"mixed Krylov convergence");
    }
    s.limits.maxIterations=1;
    rejects([&]{solveSolid(c,s);},"did not converge");
}
void curved() {
    auto c=square();
    c.mesh.midpoints[{2,3}]={.5,1.1};
    auto s=extension();
    s.boundaries={{"origin","fixed"},{"bottom","roller"},{"all","pressure",{10}}};
    auto result=solveSolid(c,s);
    near(result.space.measure,16./15);
    for (const auto& t:result.stress) {
        near(t[0],-10);
        near(t[4],-10);
        near(t[1],0);
    }
    near(result.reaction[1],0);
    near(result.applied[1],0);
}
void expansionCrossBlock() {
    auto c=square();
    auto s=extension();
    s.mode="plane_strain";
    s.mixed=true;
    auto domain=buildDomain(c.mesh,Entity::Region);
    for(int degree:{1,2}) {
        ExpansionField heat;
        heat.reference=300;
        heat.space=buildSpace(c,domain,degree);
        heat.coefficient={1e-5,2e-5};
        heat.values.assign(heat.space.points.size(),315.);
        s.freeStrain=[&](Id cell,const Bary& b,const Point&){return heat.extension(cell,b);};
        const auto n=heat.values.size();
        const auto rows=linearizeSolid(c,s,{},{},{}).residual.size();
        std::vector<double> block(rows*n);
        auto emit=expansionBlock(heat,[&](Id i,Id j,double value){block.at(i*n+j)+=value;});
        linearizeSolid(c,s,{},{},{},emit);
        for(Id j=0;j<n;++j) {
            heat.values[j]+=1.;
            auto plus=linearizeSolid(c,s,{},{},{}).residual;
            heat.values[j]-=2.;
            auto minus=linearizeSolid(c,s,{},{},{}).residual;
            heat.values[j]+=1.;
            for(Id i=0;i<rows;++i) near(block[i*n+j],(plus[i]-minus[i])*.5,1e-11);
        }
    }
}
void couplingTangent() {
    const auto c=square();
    auto s=extension();
    double amplitude=.003;
    auto shape=[](Id cell,const Bary& b,const Point& x) {return 1+cell*.2+b[1]+x[0];};
    s.freeStrain=[&](Id cell,const Bary& b,const Point& x) {return amplitude*shape(cell,b,x);};
    for (auto model:{"linear_elastic","neo_hookean"}) for (bool mixed:{false,true}) {
        s.mode=mixed?"plane_strain":"plane_stress";
        s.mixed=mixed;
        s.regions[0].material.model=model;
        const auto initial=linearizeSolid(c,s,{},{},{});
        std::vector<Point> u;
        for (const auto& x:initial.space.points) u.push_back({.02*x[0]*(1+x[1]),-.01*x[1]});
        std::vector<double> p=mixed?std::vector<double>{10,-3,1,0}:std::vector<double>{};
        const auto n=initial.residual.size();
        std::vector<double> direction(n),Jv(n),cross(n);
        for (Id j=0;j<n;++j) direction[j]=.1*std::cos(double(j));
        const auto result=linearizeSolid(c,s,u,p,
            [&](Id i,Id j,double a) {Jv[i]+=a*direction[j];},
            [&](Id i,Id cell,const Bary& b,const Point& x,double a) {cross[i]+=a*shape(cell,b,x);});
        auto trial=[&](double h) {
            auto v=u;
            auto pressure=p;
            const auto nu=result.directions.size();
            for (Id i=0;i<nu;++i) {
                auto [node,axis]=result.directions[i];
                for (int j=0;j<3;++j) v[node][j]+=h*direction[i]*axis[j];
            }
            for (Id i=0;i<p.size();++i) pressure[i]+=h*direction[nu+i];
            return linearizeSolid(c,s,v,pressure,{}).residual;
        };
        // Centred differences are independent checks, never solver inputs.
        const double h=1e-6;
        const auto plus=trial(h),minus=trial(-h);
        amplitude+=h;
        const auto heated=trial(0);
        amplitude-=2*h;
        const auto cooled=trial(0);
        amplitude+=h;
        for (Id i=0;i<n;++i) {
            near(Jv[i],(plus[i]-minus[i])/(2*h),1e-6);
            near(cross[i],(heated[i]-cooled[i])/(2*h),1e-6);
        }
        if (mixed) require(std::abs(cross.back())>.01,"missing volumetric free-strain sensitivity");
        else require(std::abs(cross[0])>1,"missing displacement free-strain sensitivity");
    }
}
void errors() {
    auto c=square();
    auto s=extension();
    rejects([&]{solveSolid(c,s,[]{throw std::runtime_error("cancelled");});},"cancelled");
    s.limits.maxBytes=40;
    rejects([&]{solveSolid(c,s);},"budget");
    s.limits={};
    s.mixed=true;
    rejects([&]{solveSolid(c,s);},"Taylor-Hood");
    s.mixed=false;
    s.boundaries.push_back({"left","prescribed",{1},0});
    rejects([&]{solveSolid(c,s);},"Conflicting");
    s.boundaries={{"origin","fixed"}};
    rejects([&]{solveSolid(c,s);},"rigid");
    s.boundaries={{"all","roller"}};
    rejects([&]{solveSolid(c,s);},"planar orientation");
    s.boundaries={{"left","fixed"}};
    c.mesh.vertices.insert(c.mesh.vertices.end(),{{2,0},{3,0},{2,1}});
    c.mesh.cells.push_back({{4,5,6},1});
    rejects([&]{solveSolid(c,s);},"rigid");
}
} // namespace

int main() try {
    plane();
    mixed();
    expansion();
    heterogeneous();
    volume();
    nonlinear();
    cantilever();
    curved();
    expansionCrossBlock();
    couplingTangent();
    errors();
    std::cout<<"Solid mechanics checks passed.\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr<<"Solid mechanics check failed: "<<e.what()<<'\n';
    return 1;
}
