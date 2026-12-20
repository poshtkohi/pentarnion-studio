#include "penta/streamlines.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace penta::mp {
namespace {
double length(Point a) {return std::hypot(a[0],a[1],a[2]);}
Point cross(Point a,Point b) {
    return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
}
Point shift(Point a,double h,Point b) {
    for (int i=0;i<3;++i) a[i]+=h*b[i];
    return a;
}
Point unit(Point a) {
    const auto n=length(a);
    if (!(n>0)) return {};
    for (double& x:a) x/=n;
    return a;
}
}
FlowPaths traceFlow(const Space& s,std::span<const FlowSample> frames,std::span<const Point> seeds,
                    TraceOptions opts,const Check& check) {
    if ((s.domain.dimension!=2 && s.domain.dimension!=3) || frames.empty() || seeds.empty() || s.elements.empty() || opts.maxSteps<1 || opts.maxSteps>10000 ||
        seeds.size()>100000/(opts.maxSteps+1) || opts.step<0 || !std::isfinite(opts.step))
        throw std::invalid_argument("Specify bounded flow seeds, step and trace length.");
    if (double(seeds.size())*s.elements.size()*opts.maxSteps>1.e8)
        throw std::length_error("Reduce seed count, trace length or mesh size.");
    for (std::size_t i=0;i<frames.size();++i)
        if (frames[i].velocity.size()!=s.points.size() || !std::isfinite(frames[i].time) ||
            (i && frames[i].time<=frames[i-1].time))
            throw std::invalid_argument("Incompatible trajectory frames.");
    bool path=frames.size()>1;
    if (!opts.step) {
        Point lo=s.points.at(0),hi=lo;
        for (auto& p:s.points) for (int j=0;j<3;++j) {
            lo[j]=std::min(lo[j],p[j]); hi[j]=std::max(hi[j],p[j]);
        }
        opts.step=path?(frames.back().time-frames.front().time)/opts.maxSteps:length(shift(hi,-1,lo))/120;
    }
    const double start=opts.backward?frames.back().time:frames.front().time;
    const double end=opts.backward?frames.front().time:frames.back().time;
    const double sign=opts.backward?-1.:1.;
    auto sample=[&](Point x,double t) {
        const auto [k,b]=locate(s,x,check);
        const auto& e=s.elements.at(k);
        const auto shape=evaluateSpace(e,b);
        std::size_t i=0;
        double fraction=0;
        if (path) {
            const auto after=std::upper_bound(frames.begin(),frames.end(),t,
                [](double a,const auto& f){return a<f.time;});
            i=after==frames.begin()?0:std::min<std::size_t>(after-frames.begin()-1,frames.size()-2);
            fraction=std::clamp((t-frames[i].time)/(frames[i+1].time-frames[i].time),0.,1.);
        }
        Point v{};
        for (int j=0;j<e.count;++j) {
            auto n=e.nodes[j];
            if (n>=s.points.size()) throw std::invalid_argument("Invalid streamline element.");
            for (int a=0;a<s.domain.dimension;++a) {
                const auto value=frames[i].velocity[n][a];
                v[a]+=shape.values[j]*(path?std::lerp(value,frames[i+1].velocity[n][a],fraction):value);
            }
        }
        if (!std::isfinite(length(v))) throw std::invalid_argument("Nonfinite flow vector.");
        return v;
    };
    auto f=[&](Point x,double t){auto v=sample(x,t); return path?v:unit(v);};
    FlowPaths out;
    for (auto x:seeds) {
        out.offsets.push_back(out.points.size());
        double t=start;
        for (std::size_t step=0;step<=opts.maxSteps;++step) {
            if (check) check();
            try {
                auto v=sample(x,t);
                out.speed.push_back(length(v)); out.points.push_back(x); out.time.push_back(t);
                if (step==opts.maxSteps || (path?t==end:!length(v))) break;
                double h=sign*(path?std::min(std::abs(end-t),opts.step):opts.step);
                // Stop at each saved frame. Linear time interpolation can
                // change slope there even when velocity is smooth in space.
                if (path) {
                    if (opts.backward) {
                        auto next=std::lower_bound(frames.begin(),frames.end(),t,
                            [](const auto& a,double b){return a.time<b;});
                        if (next!=frames.begin()) h=std::max(h,(next-1)->time-t);
                    } else {
                        auto next=std::upper_bound(frames.begin(),frames.end(),t,
                            [](double a,const auto& b){return a<b.time;});
                        if (next!=frames.end()) h=std::min(h,next->time-t);
                    }
                }
                const double dt=path?h:0;
                auto a=path?v:unit(v);
                auto b=f(shift(x,.5*h,a),t+.5*dt);
                auto c=f(shift(x,.5*h,b),t+.5*dt);
                auto d=f(shift(x,h,c),t+dt);
                x=shift(shift(shift(shift(x,h/6,a),h/3,b),h/3,c),h/6,d);
                t+=dt;
            } catch (const std::out_of_range&) {
                if (out.points.size()==out.offsets.back()) throw std::invalid_argument("Seed lies outside the fluid.");
                break;
            }
        }
    }
    out.offsets.push_back(out.points.size());
    return out;
}
FieldView flowGeometry(const FlowPaths& paths,double r,const Check& check) {
    if (r<0 || !std::isfinite(r) || paths.points.size()>100000 ||
        paths.speed.size()!=paths.points.size() || paths.offsets.empty() || paths.offsets.front()!=0 ||
        paths.offsets.back()!=paths.points.size() || !std::is_sorted(paths.offsets.begin(),paths.offsets.end()))
        throw std::invalid_argument("Invalid path geometry.");
    FieldView view;
    constexpr std::uint32_t sides=8;
    for (std::size_t j=1;j<paths.offsets.size();++j) {
        const auto a=paths.offsets[j-1],b=paths.offsets[j];
        if (b-a<2) continue;
        Point n{};
        for (auto i=a;i<b;++i) {
            if (check && !(i%128)) check();
            const auto x=paths.points[i];
            if (!r) { if (i>a) view.lines.push_back({paths.points[i-1],x}); continue; }
            auto tangent=unit(shift(paths.points[std::min(b-1,i+1)],-1,paths.points[i>a?i-1:i]));
            if (tangent==Point{}) tangent={0,0,1};
            if (length(cross(tangent,n))<1.e-10)
                n=std::abs(tangent[2])<.9?Point{0,0,1}:Point{0,1,0};
            auto binormal=unit(cross(tangent,n));
            n=cross(binormal,tangent);
            auto base=std::uint32_t(view.points.size());
            for (std::uint32_t k=0;k<sides;++k) {
                double angle=2*std::numbers::pi*k/sides;
                view.points.push_back(shift(shift(x,r*std::cos(angle),n),r*std::sin(angle),binormal));
                view.scalars.push_back(paths.speed[i]);
                if (i>a) {
                    auto left=base+k,right=base+(k+1)%sides;
                    view.triangles.push_back({left-sides,right-sides,right});
                    view.triangles.push_back({left-sides,right,left});
                }
            }
        }
    }
    return view;
}
} // namespace penta::mp
