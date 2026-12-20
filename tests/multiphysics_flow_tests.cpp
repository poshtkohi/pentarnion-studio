#include "penta/flow.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <numeric>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Id=std::size_t;
void require(bool ok,const char* what) {
    if(!ok) throw std::runtime_error(what);
}
void near(double a,double b,double tol=1e-8) {
    if(!(std::abs(a-b)<=tol*std::max(1.,std::abs(b)))) {
        std::cerr<<"Expected "<<b<<" got "<<a<<'\n';
        throw std::runtime_error("Flow reference mismatch.");
    }
}
template<class F> void rejects(F f,std::string_view description) {
    try { f(); }
    catch(const std::exception& e) {
        if(std::string_view(e.what()).find(description)!=std::string_view::npos) return;
        throw;
    }
    throw std::runtime_error("Missing diagnostic.");
}
Component square(Id n=4) {
    Component c;
    c.mesh.dimension=2;
    for(Id y=0;y<=n;++y) for(Id x=0;x<=n;++x)
        c.mesh.vertices.push_back({double(x)/n,double(y)/n});
    for(Id y=0;y<n;++y) for(Id x=0;x<n;++x) {
        const Id a=y*(n+1)+x,b=a+1,d=a+n+1,e=d+1;
        c.mesh.cells.push_back({{a,b,e},1});
        c.mesh.cells.push_back({{a,e,d},2});
        if(!x) c.mesh.boundary.push_back({{a,d},1});
        if(x+1==n) c.mesh.boundary.push_back({{e,b},2});
        if(!y) c.mesh.boundary.push_back({{a,b},3});
        if(y+1==n) c.mesh.boundary.push_back({{d,e},4});
    }
    c.selections={{"left",Entity::Boundary,{1},{}},{"right",Entity::Boundary,{2},{}},
        {"bottom",Entity::Boundary,{3},{}},{"top",Entity::Boundary,{4},{}},
        {"all",Entity::Boundary,{},{}},{"a",Entity::Region,{1},{}},{"b",Entity::Region,{2},{}}};
    return c;
}
Component cube() {
    Component c;
    auto& m=c.mesh;
    constexpr Id n=2;
    for(Id z=0;z<=n;++z) for(Id y=0;y<=n;++y) for(Id x=0;x<=n;++x)
        m.vertices.push_back({double(x)/n,double(y)/n,double(z)/n});
    for(Id z=0;z<n;++z) for(Id y=0;y<n;++y) for(Id x=0;x<n;++x) {
        const Id a=(z*(n+1)+y)*(n+1)+x;
        std::array<Id,3> step{1,n+1,(n+1)*(n+1)};
        do {
            const auto [dx,dy,dz]=step;
            m.cells.push_back({{a,a+dx,a+dx+dy,a+dx+dy+dz}});
        } while(std::next_permutation(step.begin(),step.end()));
    }
    for(const auto& e:m.cells) for(int i=0;i<4;++i) {
        std::array<Id,3> ids{};
        int a=0;
        for(int j=0;j<4;++j) if(i!=j) ids[a++]=e.nodes[j];
        for(int k=0;k<3;++k) for(int edge:{0,1}) {
            bool match=true;
            for(auto index:ids) if(m.vertices[index][k]!=edge) match=false;
            if(match) m.boundary.push_back({ids,k*2+edge+1});
        }
    }
    c.selections=square().selections;
    c.selections.push_back({"sides",Entity::Boundary,{5,6},{}});
    return c;
}
FlowStudy channel() {
    FlowStudy s;
    s.regions={{"",1,2}};
    s.boundaries={{"left","normal_pressure",{7}},{"right","normal_pressure",{3}}};
    return s;
}
void poiseuille(const Component& c,FlowStudy s,double p0,double slope,double thickness) {
    const auto x=solveFlow(c,s);
    require(x.residual<=s.tolerance && x.iterations>0 && x.linearIterations>0,"bad convergence history");
    for(Id i=0;i<x.velocity.size();++i) {
        const auto& r=x.space.points[i];
        near(x.velocity[i][0],r[1]*(1-r[1]));
        near(x.velocity[i][1],0);
        near(x.velocity[i][2],0);
        if(i<x.pressure.size()) near(x.pressure[i],p0-slope*r[0]);
    }
    near(x.divergenceL2,0);
    near(x.divergenceMax,0);
    double net=0,left=0,drag=0;
    for(Id i=0;i<x.flowRate.size();++i) {
        net+=x.flowRate[i];
        if(c.mesh.boundary[i].tag==1) left+=x.flowRate[i];
        if(c.mesh.boundary[i].tag==4) {
            drag+=x.force[i][0];
            near(x.wallShear[i][0],2);
        }
    }
    near(net,0);
    near(left,-thickness/6);
    near(drag,2*thickness);
    for(Id i=0;i<x.stress.size();++i) {
        const auto& e=x.space.elements[i];
        Point center{};
        for(int j=0;j<=c.mesh.dimension;++j) for(int k=0;k<3;++k)
            center[k]+=x.space.points[e.nodes[j]][k]/(1+c.mesh.dimension);
        near(x.stress[i][0],slope*center[0]-p0);
        near(x.stress[i][1],2-4*center[1]);
        near(x.vorticity[i][2],2*center[1]-1);
    }
}
void channels() {
    auto c=square();
    c.thickness={{50},"mm"};
    c.lengthUnit="cm";
    for(auto& p:c.mesh.vertices) for(auto& v:p) v*=100;
    FlowStudy s=channel();
    s.stokes=true;
    poiseuille(c,s,7,4,.05);
    s.stokes=false;
    s.solver="gmres";
    poiseuille(c,s,7,4,.05);
    s.method="picard";
    s.continuation=3;
    poiseuille(c,s,7,4,.05);
    s=channel();
    s.regions={{"a",1,2},{"b",1,2}};
    s.boundaries={{"left","periodic",{},{},"right"}};
    s.bodyForce={4,0,0};
    poiseuille(c,s,0,0,.05);
    s=channel();
    const auto f=[](const Point& r,double) { return Point{r[1]*(1-r[1])}; };
    s.boundaries={{"left","velocity",{},f},{"right","velocity",{},f}};
    poiseuille(c,s,2,4,.05);
    s=channel();
    s.boundaries.push_back({"sides","slip"});
    poiseuille(cube(),s,7,4,1);
}
void couette() {
    auto c=square();
    auto s=channel();
    s.boundaries={{"left","periodic",{},{},"right"},{"top","velocity",{1}}};
    // mu=1+y, u=(y,0), div(sigma)=(1,0)
    s.regions[0].viscosityLaw=[](const Point& x,double) {return 1+x[1];};
    s.bodyForce={-1,0};
    auto x=solveFlow(c,s);
    require(x.pressureGauges==1,"missing pressure datum");
    for(Id i=0;i<x.velocity.size();++i) near(x.velocity[i][0],x.space.points[i][1]);
    for(auto p:x.pressure) near(p,0);
    auto sample=evaluateFlow(c,s,{},x.velocity,x.pressure);
    near(sample.wallShear[3][0],x.wallShear[3][0]);
}
void rate() {
    auto s=channel();
    s.boundaries[0]={"left","flow_rate",{.125}};
    auto c=square();
    c.thickness={{.25},"m"};
    const auto x=solveFlow(c,s);
    double inlet=0,outlet=0;
    for(Id i=0;i<x.flowRate.size();++i) {
        if(c.mesh.boundary[i].tag==1) inlet+=x.flowRate[i];
        if(c.mesh.boundary[i].tag==2) outlet+=x.flowRate[i];
    }
    near(inlet,-.125,1.e-12);
    near(outlet,.125,1.e-10);
    c.mesh.boundary.pop_back();
    rejects([&]{solveFlow(c,s);},"every exterior facet");
}

// The manufactured profile u_x=y-y^3 has nonzero interior curvature.
// Compare velocity and explicitly integrated outward wall traction against
// the continuum solution rather than the discrete support reactions.
void refinement() {
    auto s=channel();
    s.stokes=true;
    s.regions[0].viscosity=1;
    s.boundaries[0].value={};
    s.boundaries[1].value={};
    s.extraForce=[](Id,const Bary&,const Point& x,double) {return Point{6*x[1]};};
    double lastError=1,lastDrag=10;
    for(Id n:{4,8,16}) {
        const auto c=square(n);
        const auto r=solveFlow(c,s);
        double error2=0,drag=0;
        for(const auto& e:r.space.elements) for(const auto& q:quadrature(2,7)) {
            const auto b=evaluateSpace(e,q.bary);
            const double y=b.point[1];
            double err=-(y-y*y*y);
            for(int j=0;j<e.count;++j) err+=b.values[j]*r.velocity[e.nodes[j]][0];
            error2+=q.weight*b.measure*err*err;
        }
        for(Id i=0;i<r.force.size();++i) if(c.mesh.boundary[i].tag==4) drag+=r.force[i][0];
        const double error=std::sqrt(error2),forceError=std::abs(drag-2);
        std::cout<<"Channel grid "<<n<<" x "<<n<<", L2 velocity error "<<error<<", drag error "<<forceError<<'\n';
        require(error<lastError/5 && forceError<lastDrag/3,"Velocity or wall force refinement failed.");
        lastError=error;lastDrag=forceError;
    }
}
void materials() {
    auto c=square();
    auto s=channel();
    s.stokes=true;
    s.boundaries={{"left","periodic",{},{},"right"},{"top","velocity",{1}}};
    auto& r=s.regions[0];
    r.regularization=.125;
    r.index=.7;
    r.timeConstant=.8;
    r.infiniteViscosity=.3;
    r.yieldStress=.4;
    const double rate=std::hypot(1.,r.regularization);
    for(auto [name,reference]:std::vector<std::pair<std::string,double>>{
        {"power_law",2*std::pow(rate,r.index-1)},
        {"bingham",2+r.yieldStress/rate},
        {"carreau",.3+1.7*std::pow(std::hypot(1.,r.timeConstant),r.index-1)}}) {
        r.rheology=name;
        const auto x=solveFlow(c,s);
        for(auto value:x.viscosity) near(value,reference,2e-7);
        for(auto sigma:x.stress) near(sigma[1],reference,2e-7);
    }
}
void nonlinear() {
    auto c=square(6);
    auto s=channel();
    s.regions[0].viscosity=.1;
    s.boundaries={{"top","velocity",{1}}};
    s.maxNewton=50;
    s.tolerance=1e-9;
    s.continuation=2;
    auto x=solveFlow(c,s);
    s.method="picard";
    s.solver="gmres";
    auto y=solveFlow(c,s);
    require(y.iterations>1 && y.linearIterations>y.iterations,"Missing nonlinear GMRES iterations.");
    for(Id i=0;i<x.velocity.size();++i) for(int j=0;j<2;++j)
        near(x.velocity[i][j],y.velocity[i][j],2.e-7);
    for(Id i=0;i<x.pressure.size();++i) near(x.pressure[i],y.pressure[i],2.e-7);
    s.limits.maxIterations=1;
    rejects([&]{solveFlow(c,s);},"GMRES");
}
void transient() {
    const auto c=square();
    auto s=channel();
    s.boundaries={{"left","periodic",{},{},"right"},{"bottom","slip"},{"top","slip"}};
    s.regions[0].density=2;
    constexpr Id nodes=9*9;
    std::vector<Point> previous(nodes),older(nodes);
    // Constant-in-space acceleration. Free-slip walls constrain normal velocity.
    // Periodic end traces permit the spatially uniform rigid velocity.
    s.extraForce=[](Id,const Bary&,const Point&,double t) {return Point{4*t};};
    for(auto method:{std::string("newton"),std::string("picard")}) {
        s.method=method;
        std::fill(previous.begin(),previous.end(),Point{1,0});
        auto x=solveFlow(c,s,{2,{1.5,-2,.5},previous,older});
        for(auto u:x.velocity) near(u[0],4);
        x=solveFlow(c,s,{2,{1,-1,0},previous,{}},x.velocity,x.pressure);
        for(auto u:x.velocity) near(u[0],5);
        x=solveFlow(c,s,{2,{1,-1,0},previous,{}},x.velocity,x.pressure);
        require(x.iterations==0 && x.residual<=s.tolerance,"failed to accept stationary history");
    }
    // Prescribed wall velocity and natural traction split on an open channel.
    s=channel();
    s.boundaries={{"left","traction",{1,0}},{"right","pressure",{}},
                  {"top","velocity",{},[](const Point&,double t) {return Point{t};}}};
    auto x=solveFlow(c,s,{2,{1,-1,0},older,{}});
    for(Id i=0;i<x.velocity.size();++i) if(x.space.points[i][1]==1) near(x.velocity[i][0],2);
    require(x.pressureGauges==0,"open flow must have no gauge");
}

void jacobians() {
    auto c=square(3);
    auto s=channel();
    s.gradDiv=.4;
    s.boundaries={{"left","periodic",{},{},"right"},{"bottom","slip"}};
    std::vector<Point> u(49),prev(49),du(49);
    std::vector<double> p(16),dp(16);
    for(Id i=0;i<u.size();++i) u[i]={std::sin(i*.3),std::cos(i*.19)};
    for(Id i=0;i<p.size();++i) p[i]=std::sin(i*.63);
    auto& r=s.regions[0];
    r.viscosity=2;
    r.infiniteViscosity=.02;
    r.index=.75;
    r.yieldStress=.3;
    r.regularization=.12;
    double beta=.1;
    s.extraForce=[&](Id,const Bary&,const Point& x,double t){return Point{beta*x[0],-t*beta};};
    FlowStep step{.25,{2,-2,0},prev,{}};
    for(auto law:{"newtonian","power_law","bingham","carreau"}) {
        r.rheology=law;
        auto base=linearizeFlow(c,s,step,u,p,{});
        require(base.gauges.size()==1 && base.directions.size()>base.state.size()-base.pressure.size(),
                "Expected periodic directions and a gauge.");
        const Id n=base.state.size();
        std::vector<double> action(n),direction(n);
        for(Id i=0;i<n;++i) direction[i]=std::sin(i*1.3+.1);
        for(auto j:base.gauges) direction[j]=0;
        std::fill(du.begin(),du.end(),Point{});
        for(const auto& a:base.directions)
            for(int k=0;k<2;++k) du[a.node][k]+=a.axis[k]*direction[a.column];
        for(Id i=0;i<p.size();++i) dp[i]=direction[base.pressureColumns[i]];
        linearizeFlow(c,s,step,u,p,
            [&](Id i,Id j,double v) {action.at(i)+=v*direction.at(j);},
            [&](Id i,Id,const Bary&,const Point& x,const Point& df) {action.at(i)+=df[0]*x[0]-step.time*df[1];});
        auto shifted=[&](double h) {
            auto v=u;
            auto q=p;
            for(Id i=0;i<v.size();++i) for(int k=0;k<2;++k) v[i][k]+=h*du[i][k];
            for(Id i=0;i<q.size();++i) q[i]+=h*dp[i];
            beta=.1+h;
            auto result=linearizeFlow(c,s,step,v,q,{}).residual;
            beta=.1;
            return result;
        };
        constexpr double h=1e-6;
        const auto plus=shifted(h),minus=shifted(-h);
        for(Id j=0;j<n;++j) near((plus[j]-minus[j])/(2*h),action[j],3e-8);
    }
}
void diagnostics() {
    auto c=square();
    auto s=channel();
    rejects([&]{solveFlow(c,s,{}, {}, {},[]{throw std::runtime_error("cancelled");});},"cancelled");
    rejects([&]{solveFlow(c,s,{2,{1,-2,0},{},{}});},"time derivative");
    rejects([&]{solveFlow(c,s,{1,{1,-1,0},{},{}});},"history");
    s.boundaries={{"left","velocity",{1}}};
    rejects([&]{solveFlow(c,s);},"Net flux");
    s.boundaries={{"all","pressure",{1}}};
    rejects([&]{solveFlow(c,s);},"rigid");
    s.boundaries={{"left","periodic",{},{},"bottom"}};
    rejects([&]{solveFlow(c,s);},"Periodic");
    s=channel();
    s.boundaries.push_back({"left","slip"});
    rejects([&]{solveFlow(c,s);},"Overlapping");
    s=channel();
    s.regions[0].viscosity=0;
    rejects([&]{solveFlow(c,s);},"viscosity");
    s=channel();
    s.limits.maxBytes=64;
    rejects([&]{solveFlow(c,s);},"budget");
    s=channel();
    s.limits.maxDofs=100;
    rejects([&]{solveFlow(c,s);},"degrees of freedom");
    s=channel();
    s.regions[0].selection="a";
    rejects([&]{solveFlow(c,s);},"no material");
    s=channel();
    s.regions[0].viscosityLaw=[](const Point&,double) {return -1.;};
    rejects([&]{solveFlow(c,s);},"positive");
}
} // namespace
int main() {
    try {
        channels();
        couette();
        materials();
        nonlinear();
        transient();
        jacobians();
        diagnostics();
        rate();
        refinement();
        std::cout<<"Flow mechanics checks passed.\n";
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
