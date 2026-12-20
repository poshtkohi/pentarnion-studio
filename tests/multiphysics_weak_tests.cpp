#include <penta/weak.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <numeric>
#include <limits>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Id=std::size_t;
using Vector=std::vector<double>;

void require(bool ok,const char* msg) {
    if(!ok) throw std::runtime_error(msg);
}
void close(double a,double b,double tol=1.e-11) {
    if(!(std::abs(a-b)<=tol*(1+std::abs(b))))
        throw std::runtime_error("Expected "+std::to_string(b)+", got "+std::to_string(a));
}
void rejects(auto fn,const std::string& reason) {
    try {fn();} catch(const std::exception& e) {
        if(std::string(e.what()).find(reason)!=std::string::npos) return;
        throw;
    }
    throw std::runtime_error("Expected failure: "+reason);
}

Component strip() {
    Component c;
    c.name="bar"; c.lengthUnit="mm"; c.thickness={{500},"mm"};
    c.mesh={2,{{0,0},{1000,0},{2000,0},{0,1000},{1000,1000},{2000,1000}},
            {{{0,1,4},1},{{0,4,3},1},{{1,2,5},2},{{1,5,4},2}},
            {{{0,3},1},{{2,5},2},{{0,1},3},{{1,2},3},{{3,4},3},{{4,5},3}},
            {{{4,1},4}}};
    c.selections={{"left",Entity::Region,{1},{}},{"right",Entity::Region,{2},{}},
                  {"inlet",Entity::Boundary,{1},{}},{"outlet",Entity::Boundary,{2},{}},
                  {"joint",Entity::Interface,{4},{}},{"origin",Entity::Vertex,{1},{}}};
    return c;
}

// Independently perturb the state and its time derivative in the ratio
// used by the time integrator. Compare with both AD assembly paths.
void tangent(const WeakSystem& m,double alpha,bool time=false) {
    const Id n=m.initial.size();
    Vector u=m.initial,v(time?n:0),d(n),res(n),a(n),b(n),direct(n);
    for(Id i=0;i<n;++i) {
        d[i]=std::sin(double(i)+.7);
        if(time) v[i]=.3+.01*i;
    }
    std::vector<JacobianEntry> jac;
    m.assemble(.45,u,v,alpha,res,&jac);
    m.product(.45,u,v,alpha,d,direct);
    Vector assembled(n);
    for(auto [r,c,x]:jac) assembled.at(r)+=x*d.at(c);
    const double h=1.e-5;
    auto perturb=[&](double step,Vector& result) {
        auto x=u,rate=v;
        for(Id i=0;i<n;++i) {
            x[i]+=step*d[i];
            if(time) rate[i]+=step*alpha*d[i];
        }
        m.assemble(.45,x,rate,0,result);
    };
    perturb(h,a); perturb(-h,b);
    for(Id i=0;i<n;++i) {
        close(direct[i],assembled[i]);
        close(direct[i],(a[i]-b[i])/(2*h),1.e-8);
    }
}

void interfaceBalance() {
    // Conduction through resistive layers. A Flux of 2 from left to right
    // gives a jump of 1 at contact conductance 2 with unit conductivity.
    auto c=strip();
    WeakPlan p;
    p.fields={{"A","6-2*x",Entity::Region,"left"},{"B","5-2*x",Entity::Region,"right"},
              {"g","0.5",Entity::Interface,"joint"}};
    p.fixed={{"A","inlet","6"},{"B","outlet","1"}};
    p.terms={{"A","0",{"A_x","A_y"},Entity::Region,"left"},
             {"B","0",{"B_x","B_y"},Entity::Region,"right"},
             {"A","4*g*(A-B)",{},Entity::Interface,"joint"},
             {"B","4*g*(B-A)",{},Entity::Interface,"joint"},
             {"g","2*g-(A-B)",{"g_x","g_y"},Entity::Interface,"joint"}};
    for(int reverse=0;reverse<2;++reverse) {
        WeakSystem m(c,p);
        require(m.offsets==std::vector<Id>{0,4,8,10},"Independent interface traces lost.");
        require(m.fixedRows.size()==4,"Two fixed nodes on each face.");
        close(m.spaces[0].measure,.5);
        close(m.spaces[2].measure,.5);
        Vector r(10);
        m.assemble(0,m.initial,{},0,r);
        for(double x:r) close(x,0);
        tangent(m,0);
        std::reverse(c.mesh.cells.begin(),c.mesh.cells.end());
        std::swap(c.mesh.interfaces[0].nodes[0],c.mesh.interfaces[0].nodes[1]);
    }
    p.terms[1].selection="left";
    rejects([&]{WeakSystem m(c,p);},"unavailable");
}

void globalAndMaterial() {
    WeakPlan p;
    p.fields={{"T","x+y+t"},{"c","2+x"},{"lambda","3",Entity::Region,"",true}};
    p.parameters={{"K0",2300,"mW/(m*K)"}};
    p.startTime=.25;
    p.properties={{"K","T",[](Point x,double t,double T){
        return std::pair{t+x[0]+T*T,2*T};
    }}};
    p.terms={{"T","T_t*c+exp(T)-lambda+K0",{"K*T_x+c_y^2","K*T_y+c_x"}},
             {"c","c_t-T*c+lambda_t",{"c_x+T_y","c_y-T_x*c"}},
             {"lambda","T-1.75"}};
    p.fixed={{"T","origin","t",Entity::Vertex}};
    const WeakSystem m(strip(),p);
    require(m.offsets==std::vector<Id>{0,6,12,13},"Global coordinate count.");
    close(m.weights.back(),1);
    close(std::inner_product(m.weights.begin(),m.weights.begin()+6,m.initial.begin(),0.),1.75);
    Vector r(13);
    m.assemble(.45,m.initial,{},0,r);
    close(r.back(),0.);
    close(r.at(m.fixedRows.at(0)),-.2);
    tangent(m,0);
    tangent(m,3.5,true);
    rejects([&]{m.assemble(0,m.initial,{},0,r,nullptr,[]{throw std::runtime_error("Cancelled");});},"Cancelled");
}

void tetrahedron() {
    Component c;
    c.mesh={3,{{0,0,0},{1,0,0},{0,1,0},{0,0,1}},
            {{{0,1,2,3}}},{{{2,1,0}},{{1,2,3}},{{3,2,0}},{{0,1,3}}},{}};
    WeakPlan p;
    p.fields={{"u","2+x+2*y-3*z"},{"s","1+y",Entity::Boundary}};
    p.terms={{"u","u_z+3",{"u_x-1","u_y-2","u_z+3"}},
             {"u","2*u-s",{},Entity::Boundary},
             {"s","s-2*u",{"s_x","s_y","s_z"},Entity::Boundary}};
    WeakSystem m(c,p);
    Vector r(m.initial.size());
    m.assemble(0,m.initial,{},0,r);
    close(std::accumulate(r.begin(),r.end(),0.),0.);
    close(m.spaces[0].measure,1./6);
    close(m.spaces[1].measure,(3+std::sqrt(3.))/2);
    tangent(m,0.);
}

void transientDAE() {
    auto c=strip();
    WeakPlan p;
    p.fields={{"Va","1-0.5*x",Entity::Region,"left"},{"Vb","1-0.5*x",Entity::Region,"right"},
              {"Vm","0",Entity::Interface,"joint"}};
    p.terms={{"Va","",{"2*Va_x","2*Va_y"},Entity::Region,"left"},
             {"Vb","",{"2*Vb_x","2*Vb_y"},Entity::Region,"right"},
             {"Va","Vm_t+Vm",{},Entity::Interface,"joint"},
             {"Vb","-Vm_t-Vm",{},Entity::Interface,"joint"},
             {"Vm","Vm-Va+Vb",{},Entity::Interface,"joint"}};
    p.fixed={{"Va","inlet","1"},{"Vb","outlet","0"}};
    const WeakSystem m(c,p);
    Vector old=m.initial;
    NonlinearPlan solver;
    solver.offsets=m.offsets;
    // Only the membrane state evolves. Current depends on this rate,
    // so the off-diagonal mass block must enter the Newton tangent.
    for(int step=1;step<=40;++step) {
        auto state=solveNonlinear([&](auto u,auto out,auto* jac) {
            Vector rate(u.size());
            for(Id i=0;i<u.size();++i) rate[i]=(u[i]-old[i])/.05;
            m.assemble(step*.05,u,rate,20.,out,jac);
        },old,solver);
        old=state.values;
        const double exact=.5*(1.-std::pow(1.1,-step));
        for(Id i=m.offsets[2];i<old.size();++i) close(old[i],exact);
    }
}

void pureNeumann() {
    WeakPlan p;
    p.fields={{"u","0"},{"lambda","0",Entity::Region,"",true}};
    p.terms={{"u","lambda-3",{"u_x","u_y"}},
             {"u","1",{},Entity::Boundary,"inlet"},
             {"u","-1",{},Entity::Boundary,"outlet"},
             {"lambda","u-2"}};
    const WeakSystem m(strip(),p);
    auto state=solveNonlinear([&](auto u,auto out,auto* jac) {
        m.assemble(0,u,{},0,out,jac);
    },m.initial,{});
    close(state.values.back(),3.);
    for(Id i=0;i<m.offsets[1];++i) close(state.values[i],1.+m.spaces[0].points[i][0]);
}

void invalid() {
    auto c=strip();
    WeakPlan p;
    p.fields={{"u","2"}};
    p.terms={{"u","u_z"}};
    rejects([&]{WeakSystem m(c,p);},"unavailable gradient");
    p.terms={{"u","v+3"}};
    rejects([&]{WeakSystem m(c,p);},"Unknown symbol");
    p.terms={{"u","u+3"}};
    p.fixed={{"u","inlet","1"},{"u","origin","2",Entity::Vertex}};
    rejects([&]{WeakSystem m(c,p);},"Conflicting fixed");
    p.fixed.clear();
    p.fields.push_back({"u_x","1"});
    rejects([&]{WeakSystem m(c,p);},"Duplicate or reserved");
    p.fields.pop_back();
    p.properties={{"K","u_x",[](Point,double,double){return std::pair{1.,0.};}}};
    rejects([&]{WeakSystem m(c,p);},"input must be a value");
    p.properties.clear();
    p.fields[0].global=true;
    p.fields[0].initial="x";
    rejects([&]{WeakSystem m(c,p);},"independent of position");
    p.fields[0].initial="0";
    p.terms[0].gradient[0]="u";
    rejects([&]{WeakSystem m(c,p);},"outside the test space");
    p.terms[0].gradient[0].clear();
    p.fields[0].global=false;
    p.fields[0].unit="mm";
    rejects([&]{WeakSystem m(c,p);},"coherent SI");
    p.fields[0].unit="1";
    p.limits.maxBytes=1;
    rejects([&]{WeakSystem m(c,p);},"storage");
    p.limits={};
    const WeakSystem m(c,p);
    Vector out(m.initial.size(),17.),bad=m.initial;
    bad[0]=std::numeric_limits<double>::infinity();
    rejects([&]{m.assemble(0,bad,{},0,out);},"Nonfinite");
    rejects([&]{m.product(0,m.initial,{},0,{},out);},"direction");
    bad.pop_back();
    rejects([&]{m.assemble(0,m.initial,bad,1,out);},"size");
    rejects([&]{m.product(0,m.initial,{},0,bad,out);},"size");
    for(double x:out) close(x,17.);
    p.terms[0].value="K";
    p.properties={{"K","u",[](Point,double,double){
        return std::pair{1.,std::numeric_limits<double>::quiet_NaN()};
    }}};
    const WeakSystem invalidSlope(c,p);
    std::vector<JacobianEntry> jac;
    rejects([&]{invalidSlope.assemble(0,m.initial,{},0,out,&jac);},"Nonfinite");
}
} // namespace

int main() {
    try {
        interfaceBalance();
        globalAndMaterial();
        tetrahedron();
        pureNeumann();
        transientDAE();
        invalid();
        std::cout<<"Weak form residual, trace, global, time and Jacobian checks passed.\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
