#include "penta/transient.hpp"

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

void close(double x,double expected,double tolerance=1e-8) {
    if (!(std::abs(x-expected)<=tolerance*(1+std::abs(expected))))
        throw std::runtime_error("Expected "+std::to_string(expected)+", got "+std::to_string(x));
}

void rejects(const TransientProblem& p,const std::string& message,const Check& check={}) {
    try { solveTransient(p,check); }
    catch (const std::exception& e) {
        if (std::string(e.what()).find(message)!=std::string::npos) return;
        throw std::runtime_error("Expected '"+message+"', got '"+e.what()+"'.");
    }
    throw std::runtime_error("Missing rejection of "+message);
}

void diffusion(std::size_t,const Point&,std::span<const Sample> u,std::span<Response> r) {
    for (std::size_t f=0; f<u.size(); ++f) for (int j=0; j<3; ++j) {
        r[f].flux[j]=-u[f].gradient[j];
        r[f].jac[f].fluxGradient[3*j+j]=-1;
    }
}

TransientProblem triangle() {
    TransientProblem p;
    Problem v;
    v.mesh.dimension=2;
    v.mesh.vertices={{0,0,0},{1,0,0},{0,1,0}};
    v.mesh.cells={{{0,1,2}}};
    v.mesh.boundary={{{0,1}},{{1,2}},{{2,0}}};
    p.volume.equations={v};
    p.volume.law=diffusion;
    p.capacity={{1}};
    return p;
}

void verify(const TransientSolution& s) {
    require(s.frames.size()>=2,"Lost initial or final frame.");
    const auto& final=s.final;
    require(final.history.size()==final.iterations+1 && final.history.back()<=1e-9,
            "Missing final Newton verification.");
    for (const auto& frame : s.frames) {
        for (auto defect : frame.balance) close(defect,0,1e-7);
        close(std::accumulate(frame.exchange.begin(),frame.exchange.end(),0.),0);
    }
    for (std::size_t f=0; f<final.fields.size(); ++f) {
        const auto& field=final.fields[f];
        require(field.values==s.frames.back().values[f],"Final field mismatch.");
        require(field.cellSource==final.sources[f],"Inconsistent cell-average sources.");
        close(field.integratedSource,final.integrals[f]);
        close(field.balance,0,1e-7);
    }
}

void timedLoad() {
    auto p=triangle();
    p.time.step=0.26;
    p.time.saveEvery=3;
    p.volume.equations[0].initial=1;
    p.volume.equations[0].thickness=2;
    p.capacity={{2}};
    p.volume.law={};
    p.law=[](double t,std::size_t cell,const Point& x,std::span<const Sample> u,std::span<Response> r) {
        diffusion(cell,x,u,r);
        r[0].source=t;
    };
    for (auto method : {TimeMethod::BackwardEuler,TimeMethod::BDF2}) {
        p.time.method=method;
        const auto s=solveTransient(p);
        verify(s);
        require(s.steps==4 && s.frames.size()==3,"Wrong step or output count.");
        close(s.frames[0].time,0);
        close(s.frames[1].time,0.75);
        close(s.frames[2].time,1);
        close(s.final.integrals[0],1);
        double older=1, previous=1;
        for (int i=1; i<=4; ++i) {
            const double t=0.25*i;
            const double next=i==1 || method==TimeMethod::BackwardEuler ?
                previous+0.125*t : (4*previous-older+0.25*t)/3;
            if (i>=3) {
                close(s.frames[i-2].stored[0],2*next);
                for (double x : s.frames[i-2].values[0]) close(x,next);
            }
            older=previous;
            previous=next;
        }
    }
    p.time.start=0.1;
    p.time.end=0.4;
    p.time.step=0.1;
    require(solveTransient(p).steps==3,"Near-integer step ratio rounded up.");
}

void exchange() {
    auto p=triangle();
    // On this equilateral triangle, the lumped volume and boundary
    // capacities agree at every node. The difference obeys d'=-2d.
    auto& v=p.volume.equations[0];
    v.mesh.vertices[2]={0.5,std::sqrt(3.)/2,0};
    v.initial=2;
    v.thickness=0.5;
    p.capacity={{4*std::sqrt(3.)}};
    SurfaceProblem skin;
    skin.facets={0,1,2};
    skin.law=[](double,const Point&,double s,std::span<const double> x,SurfaceResponse& q) {
        q.exchange=x[0]-s;
        q.exchangeVolume[0]=1;
        q.exchangeSurface=-1;
    };
    p.surfaces={skin};
    p.volume.options.scales={1,1};
    for (auto method : {TimeMethod::BackwardEuler,TimeMethod::BDF2}) {
        p.time.method=method;
        const auto s=solveTransient(p);
        verify(s);
        double older=2,previous=2;
        for (std::size_t k=0; k<s.frames.size(); ++k) {
            const auto& f=s.frames[k];
            double delta=2;
            if (k) delta=k==1 || method==TimeMethod::BackwardEuler ?
                previous/1.2 : (4*previous-older)/3.4;
            for (auto value : f.values[0]) close(value,1+delta/2);
            for (auto value : f.values[1]) close(value,1-delta/2);
            close(f.exchange[1],1.5*delta);
            close(f.stored[0]+f.stored[1],3);
            older=previous;
            previous=delta;
        }
        close(s.final.fields[1].measure,1.5);
        close(s.final.integrals[1],0);
    }

    // A unit regular tetrahedron has area sqrt(3) and volume sqrt(2)/12.
    // Equal integrated capacities again give u(t)=1+exp(-2t), s(t)=2-u(t).
    // Use a different facet order to test the face-to-cell trace mapping.
    v.mesh.dimension=3;
    v.mesh.vertices.push_back({0.5,std::sqrt(3.)/6,std::sqrt(2./3.)});
    v.mesh.cells={{{0,1,2,3}}};
    v.mesh.boundary={{{1,3,0}},{{2,1,0}},{{3,1,2}},{{0,3,2}}};
    v.thickness=1;
    p.capacity={{6*std::sqrt(6.)}};
    p.surfaces[0].facets={2,0,3,1};
    p.surfaces[0].diffusion=0.25;
    p.time={0,1,0.01,TimeMethod::BDF2,100,7};
    const auto solid=solveTransient(p);
    verify(solid);
    close(solid.final.fields[1].measure,std::sqrt(3.));
    for (const auto& frame : solid.frames) {
        close(frame.stored[0]+frame.stored[1],2*std::sqrt(3.),1e-12);
        close(frame.exchange[1],frame.stored[0]-frame.stored[1],1e-12);
    }
    for (double u : solid.final.fields[0].values) close(u,1+std::exp(-2.),1e-5);
    for (double s : solid.final.fields[1].values) close(s,1-std::exp(-2.),1e-5);
}

void interactingSurfaces() {
    auto p=triangle();
    auto& v=p.volume.equations[0];
    v.mesh.vertices[2]={0.5,std::sqrt(3.)/2,0};
    v.initial=2;
    auto second=v;
    second.initial=3;
    p.volume.equations.push_back(second);
    p.capacity={{4*std::sqrt(3.)},{4*std::sqrt(3.)}};
    p.time.end=0.1;
    SurfaceProblem a;
    a.facets={0,1,2};
    a.law=[](double,const Point&,double s,std::span<const double> u,SurfaceResponse& q) {
        q.exchange=(u[0]-s)*u[1];
        q.exchangeVolume[0]=u[1];
        q.exchangeVolume[1]=u[0]-s;
        q.exchangeSurface=-u[1];
        q.source=0.2*u[1];
        q.sourceVolume[1]=0.2;
    };
    SurfaceProblem b;
    b.facets=a.facets;
    b.volumeField=1;
    b.law=[](double,const Point&,double,std::span<const double> u,SurfaceResponse& q) {
        q.exchange=u[1];
        q.exchangeVolume[1]=1;
    };
    p.surfaces={a,b};
    p.volume.options.maxIterations=2;
    const auto s=solveTransient(p);
    verify(s);
    // The second bulk value sets both the transfer coefficient and
    // the external source in the first pair. Its own pair is conservative.
    const double y=3/1.1;
    const double sum=2+0.02*y, difference=(2-0.02*y)/(1+0.2*y);
    const double expected[]={(sum+difference)/2,y,(sum-difference)/2,3-y};
    for (int f=0; f<4; ++f)
        for (auto x : s.final.fields[f].values) close(x,expected[f]);
    close(s.final.integrals[2],3*0.2*y);
    close(s.final.integrals[3],0);
    close(s.frames.back().exchange[3],3*y);
}

void surfaceDiffusion() {
    auto p=triangle();
    p.time.end=p.time.step=0.5;
    SurfaceProblem s;
    s.facets={0};
    s.initial={1,-1};
    s.diffusion=0.5;
    p.surfaces={s};
    auto r=solveTransient(p);
    verify(r);
    close(r.final.fields[1].values[0],0.5);
    close(r.final.fields[1].values[1],-0.5);
    close(r.final.fields[1].flux[0][0],0.5);

    // The mode (0,1,-1) on this tilted triangle has tangential
    // generalized eigenvalue 3, hence BE amplification 1/(1+0.5*2*3).
    const double t=std::sqrt(0.5);
    auto& m=p.volume.equations[0].mesh;
    m.dimension=3;
    m.vertices={{0,0,0},{1,0,0},{0,t,t},{0,-t,t}};
    m.cells={{{0,1,2,3}}};
    m.boundary={{{0,1,2},7}};
    p.surfaces[0].initial={0,1,-1};
    p.surfaces[0].diffusion=2;
    r=solveTransient(p);
    verify(r);
    const auto& f=r.final.fields[1];
    close(f.measure,0.5);
    require(f.cells[0].tag==7 && f.cells[0].nodes[2]==2,"Missing surface connectivity.");
    close(f.values[0],0);
    close(f.values[1],0.25);
    close(f.values[2],-0.25);
    close(f.flux[0][0],-0.5);
    close(f.flux[0][1],t/2);
    close(f.flux[0][2],t/2);
}

Problem square() {
    Problem v;
    v.mesh.dimension=2;
    v.mesh.vertices={{0,0,0},{1,0,0},{1,1,0},{0,1,0}};
    v.mesh.cells={{{0,1,2}},{{0,2,3}}};
    v.mesh.boundary={{{0,1}},{{1,2}},{{2,3}},{{3,0}}};
    v.mesh.interfaces={{{0,2}}};
    return v;
}

void contactTraces() {
    auto p=triangle();
    auto v=square();
    v.contacts={{{0},0}};
    v.boundaries={{BoundaryType::Fixed,{0,1},{},1},{BoundaryType::Fixed,{2,3},{},3}};
    p.volume.equations={v};
    SurfaceProblem skin;
    skin.facets={1,2};
    skin.law=[](double,const Point&,double,std::span<const double> u,SurfaceResponse& q) {
        q.exchange=u[0];
        q.exchangeVolume[0]=1;
    };
    p.surfaces={skin};
    p.time.end=0.1;
    const auto s=solveTransient(p);
    verify(s);
    close(s.frames.front().exchange[1],4);
    close(s.frames.back().stored[1],0.4);
    const auto& f=s.final.fields[0];
    require(f.points.size()==6,"Missing split volume points.");
    close(std::accumulate(f.reactions.begin(),f.reactions.end(),0.),4);
    // The shared endpoint receives half its load from each trace.
    for (int i=0; i<3; ++i) close(s.final.fields[1].values[i],0.1*(i+1));
}

void electrothermal() {
    auto p=triangle();
    auto electric=square();
    electric.boundaries={{BoundaryType::Fixed,{3},{},0},{BoundaryType::Robin,{1},{},2,1},
                         {BoundaryType::Periodic,{0},{2}}};
    p.volume.equations={electric,square()};
    p.capacity={{0,0},{2,2}};
    p.volume.law=[](std::size_t cell,const Point& x,std::span<const Sample> u,std::span<Response> r) {
        diffusion(cell,x,u,r);
        for (int j=0; j<2; ++j) {
            r[1].source+=u[0].gradient[j]*u[0].gradient[j];
            r[1].jac[0].sourceGradient[j]=2*u[0].gradient[j];
        }
    };
    p.time.method=TimeMethod::BDF2;
    const auto s=solveTransient(p);
    verify(s);
    for (double value : s.final.fields[1].values) close(value,0.5);
    close(s.final.integrals[1],1);
    close(s.frames.back().stored[0],0);
    close(s.frames.back().stored[1],1);
}

void localODE() {
    auto p=triangle();
    SurfaceProblem skin;
    skin.facets={0};
    skin.initial={8,1};
    skin.law=[](double,const Point&,double s,std::span<const double>,SurfaceResponse& q) {
        if (s<=0) throw std::domain_error("Positive activity required.");
        q.source=-100*std::log(s);
        q.sourceSurface=-100/s;
    };
    p.surfaces={skin};
    p.time.step=1;
    const auto s=solveTransient(p);
    verify(s);
    require(s.backtracks>0,"A trial left the constitutive domain without backtracking.");
    const auto& field=s.final.fields[1];
    close(field.values[0]-8,-100*std::log(field.values[0]));
    close(field.values[1],1);
    close(field.integratedSource,s.frames.back().stored[1]-4.5);
    p.volume.options.maxBacktracks=0;
    rejects(p,"line search");
    p.volume.options.maxBacktracks=16;
    p.volume.options.maxIterations=1;
    rejects(p,"Newton iteration limit");
}

void failures() {
    auto p=triangle();
    p.capacity={{0}};
    rejects(p,"positive capacity");
    p.capacity={{-1}};
    rejects(p,"Negative");
    p=triangle();
    p.volume.options.coupling=Coupling::Segregated;
    rejects(p,"fully coupled");
    p=triangle();
    p.time.maxSteps=2;
    rejects(p,"step limit");
    p.time.maxSteps=100000;
    p.time.step=1e-5;
    rejects(p,"frame limit");
    p.time.saveEvery=0;
    rejects(p,"Invalid transient");
    p=triangle();
    p.volume.equations[0].limits.maxBytes=1;
    rejects(p,"memory limit");
    p=triangle();
    SurfaceProblem skin;
    skin.facets={0};
    p.surfaces={skin};
    p.volume.equations[0].limits.maxDofs=4;
    rejects(p,"surface DOF limit");
    p.volume.equations[0].limits.maxDofs=10;
    p.surfaces[0].initial={1,1,1};
    rejects(p,"Initial surface");
    p.surfaces[0].initial={1};
    p.surfaces[0].law=[](double,const Point&,double,std::span<const double>,SurfaceResponse& q) {
        q.sourceVolume.clear();
    };
    rejects(p,"Incomplete surface");
    p=triangle();
    p.volume.equations.push_back(p.volume.equations[0]);
    p.capacity={{0},{1}};
    rejects(p,"Unanchored");
    p=triangle();
    double seen=0;
    p.law=[&](double t,std::size_t cell,const Point& x,std::span<const Sample> u,std::span<Response> r) {
        seen=t;
        diffusion(cell,x,u,r);
    };
    rejects(p,"cancelled",[&] {if (seen>0.2) throw std::runtime_error("cancelled");});
}
} // namespace

int main() {
    try {
        timedLoad();
        exchange();
        interactingSurfaces();
        surfaceDiffusion();
        contactTraces();
        electrothermal();
        localODE();
        failures();
        std::cout<<"Transient volume and surface FEM checks passed.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
