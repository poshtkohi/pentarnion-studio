#include "penta/coupled.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <string>

namespace {
using namespace penta::mp;

void require(bool ok,const char* text) {
    if (!ok) throw std::runtime_error(text);
}

void close(double actual,double expected,double tol=1e-7) {
    if (!(std::abs(actual-expected)<=tol*(1+std::abs(expected))))
        throw std::runtime_error("Expected "+std::to_string(expected)+", got "+std::to_string(actual));
}

void rejects(const SystemProblem& p,const std::string& expected,const Check& check={}) {
    try { solveCoupled(p,check); }
    catch (const std::exception& e) {
        if (std::string(e.what()).find(expected)!=std::string::npos) return;
        throw std::runtime_error("Expected "+expected+", got "+e.what());
    }
    throw std::runtime_error("Missing diagnosis of "+expected);
}

Problem strip(int d=2,int nx=2,double left=1,double right=3) {
    Problem p;
    auto& m = p.mesh;
    m.dimension=d;
    for (int z=0; z<d-1; ++z) for (int y=0; y<2; ++y) for (int x=0; x<=nx; ++x)
        m.vertices.push_back({2.*x/nx,double(y),double(z)});
    p.boundaries={{BoundaryType::Fixed,{},{},left},{BoundaryType::Fixed,{},{},right}};
    for (int i=0; i<nx; ++i) {
        std::array<int,3> axis{0,1,2};
        const int stride[]={1,nx+1,2*(nx+1)};
        do {
            Cell cell;
            cell.nodes[0]=i;
            for (int j=0; j<d; ++j) cell.nodes[j+1]=cell.nodes[j]+stride[axis[j]];
            m.cells.push_back(cell);
            for (int j=0; j<=d; ++j) {
                Facet face;
                int n=0;
                for (int k=0; k<=d; ++k) if (j!=k) face.nodes[n++]=cell.nodes[k];
                auto on=[&](int coord,double value) {
                    for (int a=0; a<d; ++a) if (m.vertices[face.nodes[a]][coord]!=value) return false;
                    return true;
                };
                if (on(0,1) && i<nx/2) m.interfaces.push_back(face);
                if (on(0,0) || on(0,2)) {
                    p.boundaries[on(0,2)].facets.push_back(m.boundary.size());
                    m.boundary.push_back(face);
                }
            }
        } while (std::next_permutation(axis.begin(),axis.begin()+d));
    }
    return p;
}

void diffusion(const Sample& u,Response& r,int field,double k=1) {
    for (int i=0; i<3; ++i) {
        r.flux[i]=-k*u.gradient[i];
        r.jac[field].fluxGradient[3*i+i]=-k;
    }
}

void linear(std::size_t,const Point&,std::span<const Sample> u,std::span<Response> r) {
    for (int i=0; i<int(u.size()); ++i) diffusion(u[i],r[i],i);
}

void verify(const SystemSolution& s) {
    require(s.history.size()==s.iterations+1 && s.history.back()<=1e-9,"Unverified residual history.");
    for (const auto& f : s.fields) {
        close(f.balance,0);
        close(f.residual,0);
    }
}

// u=1+x, v=1+2x. The flux includes cross-gradient and value couplings.
// The degree-two rule integrates both weak residuals exactly.
SystemProblem manufactured(int d) {
    SystemProblem p;
    p.equations={strip(d),strip(d,2,1,5)};
    p.equations[0].initial=1.4;
    p.equations[1].initial=2.2;
    p.law=[](std::size_t,const Point&,std::span<const Sample> state,std::span<Response> r) {
        const auto& u=state[0];
        const auto& v=state[1];
        diffusion(u,r[0],0,u.value*u.value);
        diffusion(v,r[1],1,3);
        for (int j=0; j<3; ++j) {
            r[0].flux[j]-=0.5*v.gradient[j];
            r[0].jac[0].fluxValue[j]=-2*u.value*u.gradient[j];
            r[0].jac[1].fluxGradient[3*j+j]=-0.5;
            r[1].flux[j]-=0.2*v.value*u.gradient[j];
            r[1].jac[1].fluxValue[j]=-0.2*u.gradient[j];
            r[1].jac[0].fluxGradient[3*j+j]=-0.2*v.value;
        }
        r[0].source=-u.value*v.gradient[0];
        r[0].jac[0].sourceValue=-v.gradient[0];
        r[0].jac[1].sourceGradient[0]=-u.value;
        r[1].source=-0.4;
    };
    return p;
}

void nonlinear() {
    for (int d : {2,3}) for (auto mode : {Coupling::FullyCoupled,Coupling::Segregated}) {
        auto p=manufactured(d);
        p.options.coupling=mode;
        p.options.scales={1,2};
        if (mode==Coupling::Segregated) p.options.relaxation=0.8;
        const auto s=solveCoupled(p);
        verify(s);
        close(s.integrals[0],-8);
        close(s.integrals[1],-0.8);
        for (int f=0; f<2; ++f) {
            const auto& field=s.fields[f];
            for (std::size_t i=0; i<field.values.size(); ++i)
                close(field.values[i],1+(f+1)*field.points[i][0]);
        }
        for (std::size_t i=0; i<s.fields[0].cells.size(); ++i) {
            double sum=0,squares=0;
            for (int j=0; j<=d; ++j) {
                double value=1+p.equations[0].mesh.vertices[p.equations[0].mesh.cells[i].nodes[j]][0];
                sum+=value;
                squares+=value*value;
            }
            close(s.sources[0][i],-2*sum/(d+1));
            close(s.fields[0].flux[i][0],-1-(sum*sum+squares)/((d+1)*(d+2)));
        }
    }
    auto p=manufactured(2);
    p.options.coupling=Coupling::OneWay;
    rejects(p,"One-way ordering");
}

void joule() {
    SystemProblem p;
    p.equations={strip(2,2,0,0),strip(2,2,0,0)};
    // Voltage is initially zero, then a current load establishes V=2-x.
    // Temperature has no initial load. Generation |grad V|^2 becomes 1.
    auto& terminal=p.equations[0].boundaries[0];
    terminal.type=BoundaryType::Flux;
    terminal.value=1;
    p.law=[](std::size_t,const Point&,std::span<const Sample> u,std::span<Response> r) {
        diffusion(u[0],r[0],0);
        diffusion(u[1],r[1],1);
        for (int j=0; j<2; ++j) {
            r[1].source+=u[0].gradient[j]*u[0].gradient[j];
            r[1].jac[0].sourceGradient[j]=2*u[0].gradient[j];
        }
    };
    for (auto mode : {Coupling::OneWay,Coupling::FullyCoupled,Coupling::Segregated}) {
        p.options.coupling=mode;
        const auto s=solveCoupled(p);
        verify(s);
        close(s.integrals[1],2);
        for (std::size_t i=0; i<s.fields[0].points.size(); ++i) {
            double x=s.fields[0].points[i][0];
            close(s.fields[0].values[i],2-x);
            close(s.fields[1].values[i],x*(2-x)/2);
        }
    }
}

void traces() {
    SystemProblem p;
    p.equations={strip(),strip()};
    auto& a=p.equations[0];
    a.contacts.push_back({{0},1});
    a.boundaries[1].type=BoundaryType::Robin;
    a.boundaries[1].coefficient=1;
    p.law=linear;
    const auto s=solveCoupled(p);
    verify(s);
    require(s.fields[0].points.size()==8 && s.fields[1].points.size()==6,"Lost field-specific traces.");
    for (auto q : s.fields[0].flux) close(q[0],-0.5);
    for (auto q : s.fields[1].flux) close(q[0],-1);
    p.initial={s.fields[0].values,s.fields[1].values};
    require(solveCoupled(p).iterations==0,"An exact initial guess should be accepted.");
    p.initial[0].pop_back();
    rejects(p,"trace points");
    // A translated periodic pair supplies opposite normal fluxes.
    auto b=strip();
    b.mesh.boundary.insert(b.mesh.boundary.end(),{{{0,1}},{{1,2}},{{3,4}},{{4,5}}});
    b.boundaries.push_back({BoundaryType::Periodic,{2,3},{5,4}});
    p.initial.clear();
    p.equations={b};
    p.law=[](std::size_t,const Point&,std::span<const Sample> u,std::span<Response> r) {
        diffusion(u[0],r[0],0);
        r[0].flux[1]+=0.5;
    };
    const auto paired=solveCoupled(p);
    verify(paired);
    for (auto q : paired.fields[0].flux) { close(q[0],-1); close(q[1],0.5); }
    p.initial={{1,2,3,1,2.1,3}};
    rejects(p,"periodic initial");
}

void damping() {
    SystemProblem p;
    auto b=strip();
    b.boundaries.clear();
    b.initial=8;
    p.equations={b};
    p.law=linear;
    rejects(p,"Unanchored");
    p.law=[](std::size_t,const Point&,std::span<const Sample> u,std::span<Response> r) {
        const double value=u[0].value;
        if (value<=0) throw std::domain_error("Positive concentration required.");
        diffusion(u[0],r[0],0);
        r[0].source=-std::log(value);
        r[0].jac[0].sourceValue=-1/value;
    };
    const auto s=solveCoupled(p);
    verify(s);
    require(s.backtracks>=2,"Expected invalid trials to be rejected.");
    for (double v : s.fields[0].values) close(v,1);
    p.options.maxBacktracks=0;
    rejects(p,"line search");
}

void limits() {
    SystemProblem p;
    auto b=strip(2,40);
    b.limits.maxBytes=500000; // sufficient for GMRES, below the LU fill estimate
    p.equations={b};
    p.law=linear;
    const auto s=solveCoupled(p);
    verify(s);
    for (auto q : s.fields[0].flux) close(q[0],-1);
    p.equations[0].limits.maxIterations=1;
    rejects(p,"GMRES iteration limit");
    p=manufactured(2);
    p.options.maxIterations=1;
    rejects(p,"iteration limit");
    p=manufactured(2);
    int calls=0;
    rejects(p,"cancelled",[&]{if (++calls==10) throw std::runtime_error("cancelled");});
    p.options.scales={1,0};
    rejects(p,"scale");
    p=manufactured(2);
    p.equations[0].limits.maxBytes=1;
    rejects(p,"memory limit");
    p=manufactured(2);
    p.equations[0].limits.maxDofs=8;
    rejects(p,"DOF limit");
    p=manufactured(2);
    p.equations[0].mesh.vertices[0][0]=0.1;
    rejects(p,"common mesh");
    p=manufactured(2);
    p.law=[](std::size_t,const Point&,std::span<const Sample>,std::span<Response> r) {
        r[0].jac[0].sourceValue=std::numeric_limits<double>::quiet_NaN();
    };
    rejects(p,"Nonfinite");
    p.law=[](std::size_t,const Point&,std::span<const Sample>,std::span<Response> r) {
        r[0].source=1;
    };
    rejects(p,"Singular");
    p.law=[](std::size_t,const Point&,std::span<const Sample>,std::span<Response> r) {
        r[0].jac.clear();
    };
    rejects(p,"Incomplete");
}

void constantPatch() {
    SystemProblem p;
    auto b=strip(3,2,300,300);
    b.initial=300;
    p.equations={b};
    p.law=[](std::size_t,const Point&,std::span<const Sample> u,std::span<Response> r) {
        require(u[0].value==300 && u[0].gradient==Point{},"Constant field was perturbed.");
        require(r[0].flux==Point{} && r[0].source==0 && r[0].jac.size()==1 &&
                r[0].jac[0].fluxGradient==Tensor{},"Stale response at quadrature point.");
        diffusion(u[0],r[0],0);
    };
    const auto s=solveCoupled(p);
    verify(s);
    require(s.iterations==0 && s.history.front()==0,"Constant patch required an update.");
}

void linearSources() {
    auto p=strip();
    p.thickness=0.5;
    p.conductivity.assign(4,{1,0,0,0,1,0,0,0,1});
    p.source={1,2,3,4};
    const auto s=solveStationary(p);
    require(s.cellSource==p.source,"Lost linear cell sources.");
    close(s.integratedSource,2.5);
}
} // namespace

int main() {
    try {
        nonlinear();
        joule();
        traces();
        damping();
        limits();
        constantPatch();
        linearSources();
        std::cout<<"Coupled stationary FEM checks passed.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
