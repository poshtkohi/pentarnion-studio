#include "penta/nonlinear.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Input=std::span<const double>;
using Output=std::span<double>;
using Entries=std::vector<JacobianEntry>;
using Id=std::size_t;
void expect(bool ok,const char* reason) { if(!ok) throw std::runtime_error(reason); }
void near(double a,double b,double tolerance=1.e-8) {
    expect(std::abs(a-b)<=tolerance,"Incorrect nonlinear solution.");
}
template<class F> void rejects(F fn) {
    try {fn();}
    catch(const std::exception&) {return;}
    throw std::runtime_error("Missing nonlinear diagnostic.");
}
void coupled() {
    // Both coordinates are needed in both residual equations. Split the
    // diagonal into multiple additive contributions, as for FEM assembly.
    for(const std::string mode:{"newton","segregated","newton_krylov"}) {
        NonlinearPlan p;
        p.method=mode;
        p.offsets={0,1,2};
        p.tolerance=1.e-11;
        p.maxIterations=80;
        Id assemblies=0,actions=0;
        const auto residual=[&](Input x,Output r,Entries* j) {
            r[0]=x[0]*x[0]+x[1]-3;
            r[1]=x[0]+x[1]*x[1]-5;
            if(j) {
                ++assemblies;
                *j={{0,1,1},{0,0,x[0]},{1,1,2*x[1]},{1,0,1},{0,0,x[0]}};
            }
        };
        auto test=[&] {
            const auto solution=solveNonlinear(residual,{1.5,1.5},p);
            near(solution.values[0],1);
            near(solution.values[1],2);
            expect(solution.history.size()==solution.iterations+1 && solution.iterations &&
                   solution.linearIterations && solution.history.back()==solution.residual,
                   "Incomplete nonlinear diagnostics.");
            expect(solution.residual<1.e-9,"Nonlinear stopping tolerance failure.");
        };
        test();
        if(mode=="newton_krylov") {
            expect(assemblies==0,"Unexpected tangent matrix in a matrix-free solve.");
            p.product=[&](Input x,Input v,Output y) {
                ++actions;
                y[0]=2*x[0]*v[0]+v[1];
                y[1]=v[0]+2*x[1]*v[1];
            };
            p.preconditioner="none";
            test();
            expect(actions && !assemblies,"Exact direction was not used.");
            p.preconditioner="block";
            test();
            expect(assemblies>0,"Missing block preconditioner.");
        } else expect(assemblies>0,"Missing assembled tangent.");
    }
}
void diffusion() {
    // Discrete manufactured solution of -Laplace u + u^3 = g on a
    // 2D grid. Zero values outside the interior give Dirichlet data.
    constexpr int n=24;
    std::vector<double> exact(n*n);
    for(int j=0;j<n;++j) for(int i=0;i<n;++i)
        exact[j*n+i]=std::sin((i+1)*.13)*std::sin((j+1)*.13);
    auto laplace=[](Input v,int k) {
        const int i=k%n,j=k/n;
        return 4*v[k]-(i?v[k-1]:0)-(i+1<n?v[k+1]:0)-(j?v[k-n]:0)-(j+1<n?v[k+n]:0);
    };
    auto equation=[&](Input x,Output f,Entries* a) {
        for(int k=0;k<n*n;++k) {
            f[k]=laplace(x,k)+std::pow(x[k],3)-laplace(exact,k)-std::pow(exact[k],3);
            if(a) {
                a->push_back({Id(k),Id(k),4+3*x[k]*x[k]});
                if(k%n) a->push_back({Id(k),Id(k-1),-1});
                if(k%n+1<n) a->push_back({Id(k),Id(k+1),-1});
                if(k/n) a->push_back({Id(k),Id(k-n),-1});
                if(k/n+1<n) a->push_back({Id(k),Id(k+n),-1});
            }
        }
    };
    NonlinearPlan p;
    p.method="newton_krylov";
    p.product=[&](Input x,Input v,Output y) {
        for(int k=0;k<n*n;++k) y[k]=laplace(v,k)+3*x[k]*x[k]*v[k];
    };
    std::size_t rawSteps=0;
    for(std::string pc:{"none","amg"}) {
        p.preconditioner=pc;
        const auto solution=solveNonlinear(equation,std::vector<double>(n*n),p);
        for(int i=0;i<n*n;++i) near(solution.values[i],exact[i]);
        if(pc=="none") rawSteps=solution.linearIterations;
        else {
            expect(solution.linearIterations<rawSteps,"No multigrid improvement on diffusion.");
            std::cout<<"Diffusion GMRES steps before/after AMG "<<rawSteps<<"/"<<solution.linearIterations<<"\n";
        }
    }
}
void backtracking() {
    const auto equation=[](Input x,Output f,Entries* a) {
        if(x[0]<=0) throw std::domain_error("Log requires positive x.");
        f[0]=std::log(x[0]);
        if(a) a->push_back({0,0,1/x[0]});
    };
    NonlinearPlan p;
    for(std::string method:{"newton","newton_krylov"}) {
        p.method=method;
        const auto solution=solveNonlinear(equation,{100.},p);
        near(solution.values[0],1);
    }
}
void backend() {
    NonlinearPlan p;
    p.method="petsc";
    p.linearBackend=[](const LinearSystemView& v,Output y) {
        expect(v.rows.size()==3 && v.rows[0]==0 && v.rows[1]==2 && v.rows[2]==4 &&
               v.columns[0]==0 && v.columns[1]==1 && v.values[0]==2 && v.values[3]==4,
               "Invalid CSR block supplied to host.");
        y[0]=(4*v.rhs[0]-v.rhs[1])/7.;
        y[1]=(2*v.rhs[1]-v.rhs[0])/7.;
        return Id(1);
    };
    auto equation=[](Input x,Output f,Entries* a) {
        f[0]=2*x[0]+x[1]-4;
        f[1]=x[0]+4*x[1]-9;
        if(a) *a={{1,1,4},{0,1,1},{0,0,1},{1,0,1},{0,0,1}};
    };
    const auto solution=solveNonlinear(equation,{0.,0.},p);
    near(solution.values[0],1);
    near(solution.values[1],2);
    p.linearBackend=[](const LinearSystemView&,Output){return Id(1);};
    rejects([&]{solveNonlinear(equation,{0.,0.},p);});
}
void prescribedRows() {
    // Identity rows fix the two end values. Free rows retain the two
    // columns so the full tangent is nonsymmetric before elimination.
    NonlinearPlan p;
    p.method="newton_krylov";
    p.preconditioner="amg";
    auto residual=[](Input x,Output f,Entries* a) {
        const Id last=x.size()-1;
        f[0]=x[0]-1;
        f[last]=x[last]-3;
        if(a) *a={{0,0,1},{last,last,1}};
        for(Id i=1;i<last;++i) {
            f[i]=2*x[i]-x[i-1]-x[i+1];
            if(a) a->insert(a->end(),{{i,i-1,-1},{i,i,2},{i,i+1,-1}});
        }
    };
    const auto r=solveNonlinear(residual,std::vector<double>(65),p);
    for(Id i=0;i<65;++i) near(r.values[i],1+i/32.,1.e-7);
}
void validation() {
    auto equation=[](Input x,Output f,Entries* a) {
        f[0]=x[0]+x[1]-1;
        f[1]=2*x[0]+x[1]-1;
        if(a) *a={{0,0,1},{0,1,1},{1,0,2},{1,1,1}};
    };
    NonlinearPlan p;
    auto run=[&]{solveNonlinear(equation,{0.,0.},p);};
    p.offsets={0,0,2};
    rejects(run);
    p.offsets={};
    p.method="unknown";
    rejects(run);
    p.method="petsc";
    rejects(run);
    p.method="newton_krylov";
    p.preconditioner="amg";
    rejects(run); // nonsymmetric
    p={};
    p.limits.maxBytes=128;
    rejects(run);
    p={};
    Id called=0;
    rejects([&]{solveNonlinear(equation,{0.,0.},p,[&]{++called;throw std::runtime_error("stop");});});
    expect(called==1,"Cancellation ignored.");
    rejects([&]{solveNonlinear([](Input,Output f,Entries* a){ f[0]=1; if(a) *a={{0,1,1}}; },{0.},p);});
    rejects([&]{solveNonlinear([](Input,Output f,Entries* a){ f[0]=1; if(a) *a={{0,0,0}}; },{0.},p);});
    const std::vector<double> rhs{1,2};
    const LinearAction product=[](Input x,Output y){y[0]=2*x[0]; y[1]=4*x[1];};
    const auto r=solveKrylov(product,rhs,{});
    near(r.values[0],.5); near(r.values[1],.5);
    expect(r.iterations==2 && r.residual<1.e-10,"Incorrect Krylov result.");
    p.limits.maxIterations=1;
    rejects([&]{solveKrylov(product,rhs,p.limits);});
}
}
int main() try {
    coupled();
    diffusion();
    backtracking();
    backend();
    prescribedRows();
    validation();
    std::cout<<"Nonlinear solver checks passed.\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
