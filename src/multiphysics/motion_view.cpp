#include "penta/motion_view.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace penta::mp {
namespace {
Point add(Point x,Point v,double step) {
    for(int i=0;i<3;++i) x[i]+=step*v[i];
    return x;
}
double magnitude(const Point& v) {return std::hypot(v[0],v[1],v[2]);}
}
FlowPaths traceMoving(std::span<const MovingSample> f,std::span<const Point> seeds,
                      TraceOptions opts,const Check& check) {
    if(f.size()<2 || seeds.empty() || !opts.maxSteps || opts.maxSteps>10000 ||
       seeds.size()>100000/(opts.maxSteps+1) || !std::isfinite(opts.step) || opts.step<0)
        throw std::invalid_argument("Specify moving velocity frames, bounded seeds and a positive step.");
    const auto& first=f.front().space;
    if(first.elements.empty() || double(first.elements.size())*seeds.size()*opts.maxSteps>1.e8)
        throw std::length_error("Reduce seed count, trace length or mesh size.");
    for(std::size_t k=0;k<f.size();++k) {
        const auto& s=f[k].space;
        if(!std::isfinite(f[k].time) || (k && f[k].time<=f[k-1].time) ||
           s.points.size()!=first.points.size() || s.elements.size()!=first.elements.size() ||
           f[k].velocity.size()!=s.points.size() || s.domain.dimension!=first.domain.dimension)
            throw std::invalid_argument("Incompatible moving velocity frames.");
        for(std::size_t j=0;j<s.elements.size();++j) {
            const auto& a=s.elements[j]; const auto& b=first.elements[j];
            if(a.geometry.dim!=b.geometry.dim || 
               a.count!=b.count || a.nodes!=b.nodes || a.edgeSlots!=b.edgeSlots || a.count<3 || a.count>10)
                throw std::invalid_argument("Pathlines require unchanged material connectivity.");
        }
    }
    // Interpolate the geometry as well as the velocity. Locate particles
    // in physical space at each stage, including within a moving boundary.
    Space scratch=first;
    auto sample=[&](const MovingSample& a,const MovingSample& b,Point x,double t) {
        const double s=(t-a.time)/(b.time-a.time);
        const Space* space=&a.space;
        if(t==b.time) space=&b.space;
        else if(t!=a.time) {
            for(std::size_t j=0;j<scratch.elements.size();++j) {
                auto& g=scratch.elements[j].geometry;
                g.order=std::max(a.space.elements[j].geometry.order,b.space.elements[j].geometry.order);
                for(int i=0;i<10;++i) for(int l=0;l<3;++l)
                    g.nodes[i][l]=std::lerp(a.space.elements[j].geometry.nodes[i][l],b.space.elements[j].geometry.nodes[i][l],s);
            }
            space=&scratch;
        }
        auto [k,bary]=locate(*space,x,check);
        const auto& e=space->elements[k];
        auto shape=evaluateSpace(e,bary);
        Point v{};
        for(int i=0;i<e.count;++i) for(int l=0;l<3;++l)
            v[l]+=shape.values[i]*std::lerp(a.velocity.at(e.nodes[i])[l],b.velocity.at(e.nodes[i])[l],s);
        if(!std::isfinite(magnitude(v))) throw std::invalid_argument("Invalid moving velocity.");
        return v;
    };
    FlowPaths out;
    for(auto x:seeds) {
        out.offsets.push_back(out.points.size());
        std::size_t i=opts.backward?f.size()-1:0;
        double t=f[i].time;
        try {
            for(std::size_t k=0;k<=opts.maxSteps;++k) {
                if(check) check();
                const bool last=opts.backward?i==0:i+1==f.size();
                const auto next=last?(opts.backward?1:f.size()-2):(opts.backward?i-1:i+1);
                const auto& a=f[i]; const auto& b=f[next];
                auto u=sample(a,b,x,t);
                out.points.push_back(x); out.time.push_back(t); out.speed.push_back(magnitude(u));
                if(last || k==opts.maxSteps) break;
                const auto stop=opts.step && opts.step<std::abs(b.time-t)?t+std::copysign(opts.step,b.time-t):b.time;
                const double dt=stop-t;
                if(!dt) throw std::invalid_argument("Unrepresentable pathline step.");
                auto v=sample(a,b,add(x,u,dt),stop);
                x=add(add(x,u,dt*.5),v,dt*.5);
                t=stop;
                if(t==b.time) i=next;
            }
        } catch(const std::out_of_range&) {
            if(out.points.size()==out.offsets.back()) throw std::invalid_argument("Seed lies outside the moving domain.");
        }
    }
    out.offsets.push_back(out.points.size());
    return out;
}
void overlaySolid(FieldView& grid,const SolidSolution& solid,double scale,const Check& check) {
    ViewOptions opt;
    opt.scale=scale;
    std::vector<double> dummy(solid.space.points.size());
    auto layer=sampleField(solid.space,dummy,opt,solid.displacement,{},check);
    for(auto tri:layer.triangles) {
        for(int k=0;k<3;++k) grid.lines.push_back({layer.points.at(tri[k]),layer.points.at(tri[(k+1)%3])});
    }
}
} // namespace penta::mp
