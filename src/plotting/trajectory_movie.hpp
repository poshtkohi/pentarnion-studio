#pragma once

#include "movie_recording.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <iterator>
#include <utility>

namespace penta::plotting {

using TrajectoryPoint = std::array<double,3>;
using TrajectoryTracks = std::vector<std::vector<TrajectoryPoint>>;

// Read-only after construction. The desktop, frame slider and exporter can ask
// for arbitrary times independently, without replaying preceding frames.
class TrajectoryMovie {
public:
    TrajectoryMovie(std::vector<double> times, TrajectoryTracks tracks, const NativePanel& panel,
                    double trailDuration=8.5, TrajectoryTracks referenceTracks={},
                    std::vector<TrajectoryPoint> colors={})
        : times_(std::move(times)),tracks_(std::move(tracks)),base_(viewOf(panel)),
          duration_(trailDuration),colors_(std::move(colors)) {
        if(times_.size()<2 || tracks_.empty() || tracks_.size()>64)
            throw ExportError("Particle movies require at least two sample times and 1 to 64 particle tracks.");
        if(!std::isfinite(duration_) || duration_<0)
            throw ExportError("The highlighted trail duration must be finite and nonnegative.");
        for(std::size_t i=0;i<times_.size();++i)
            if(!std::isfinite(times_[i]) || (i && times_[i]<=times_[i-1]))
                throw ExportError("Particle sample times must be finite and strictly increasing.");
        if(!referenceTracks.empty() && referenceTracks.size()!=tracks_.size())
            throw ExportError("Supply one reference path per particle, or omit the reference paths.");
        if(colors_.empty()){
            // Blue, amber and violet, darkened for contrast on Studio's white figure.
            const TrajectoryPoint palette[]={{.10,.48,.76},{.84,.44,.075},{.56,.31,.74},
                                             {.04,.55,.40},{.79,.22,.36},{.17,.50,.55}};
            for(std::size_t b=0;b<tracks_.size();++b){
                if(b<panel.style.colors.size()){
                    colors_.push_back(panel.style.colors[b]);
                }else{
                    auto color=palette[b%std::size(palette)];
                    const double shade=1.-.045*static_cast<double>(b/std::size(palette));
                    for(auto& channel:color)channel*=shade;
                    colors_.push_back(color);
                }
            }
        }
        if(colors_.size()!=tracks_.size())throw ExportError("Supply one RGB color per particle.");
        for(const auto& color:colors_)for(double c:color)
            if(!std::isfinite(c)||c<0||c>1)throw ExportError("Particle RGB colors must lie in [0,1].");

        auto low=tracks_.front().empty()?TrajectoryPoint{}:tracks_.front().front();
        auto high=low;
        auto bounds=[&](const std::vector<TrajectoryPoint>& path){
            for(const auto& point:path)for(std::size_t d=0;d<3;++d){
                if(!std::isfinite(point[d]))throw ExportError("Particle positions must be finite.");
                low[d]=std::min(low[d],point[d]); high[d]=std::max(high[d],point[d]);
            }
        };
        for(const auto& path:tracks_){
            if(path.size()!=times_.size())throw ExportError("Each particle track needs one position per sample time.");
            bounds(path); levels_.emplace_back(buildLevels(path));
        }
        for(const auto& path:referenceTracks){
            if(path.size()<2)throw ExportError("Reference paths need at least two positions.");
            bounds(path);
            auto levels=buildLevels(path);
            references_.push_back(clipped(path,levels,path.front(),1,path.size()-1,path.back(),historyLimit));
        }
        for(std::size_t d=0;d<3;++d)if(!base_.style.limits[d]){
            // Multiplying each endpoint first keeps the margin finite for opposite large values.
            double margin=high[d]*.05-low[d]*.05;
            if(margin==0)margin=std::max(1.,std::abs(low[d]))*.05;
            const double a=low[d]-margin,b=high[d]+margin;
            base_.style.limits[d]=runtime::AxisLimits{std::isfinite(a)?a:low[d],std::isfinite(b)?b:high[d]};
        }
        runtime::validatePlotStyle(base_.style);
    }

    [[nodiscard]] double firstTime() const noexcept {return times_.front();}
    [[nodiscard]] double lastTime() const noexcept {return times_.back();}
    [[nodiscard]] std::size_t retainedBytes() const noexcept {
        std::size_t bytes=sizeof(*this)+times_.capacity()*sizeof(double)+colors_.capacity()*sizeof(TrajectoryPoint);
        for(const auto* paths:{&tracks_,&references_}){
            bytes+=paths->capacity()*sizeof(TrajectoryTracks::value_type);
            for(const auto& path:*paths)bytes+=path.capacity()*sizeof(TrajectoryPoint);
        }
        bytes+=levels_.capacity()*sizeof(Levels);
        for(const auto& levels:levels_){
            bytes+=levels.capacity()*sizeof(Levels::value_type);
            for(const auto& level:levels)bytes+=level.capacity()*sizeof(std::size_t);
        }
        for(const auto* s:{&base_.title,&base_.xLabel,&base_.yLabel,&base_.zLabel,&base_.caption,
                           &base_.context,&base_.algebraId,&base_.style.fontFamily,
                           &base_.style.lineStyle,&base_.style.legendLocation})bytes+=s->capacity()+1;
        return bytes;
    }

    [[nodiscard]] MovieFrame frame(double time) const {
        if(!std::isfinite(time))throw ExportError("A particle frame requires a finite simulation time.");
        time=std::clamp(time,firstTime(),lastTime());
        const double cutoff=std::max(firstTime(),time-duration_);
        const auto head=locate(time), tail=locate(cutoff);
        MovieFrame result;
        result.layout.rows=1; result.layout.columns=1;
        auto& panel=result.panels.emplace_back(base_);
        auto curve=[&](std::vector<TrajectoryPoint> points,const TrajectoryPoint& color,double width,
                       std::string label){
            if(points.size()<2)return;
            panel.curves.push_back({std::move(points),std::move(label)});
            panel.style.colors.push_back(color);
            panel.curveWidths.push_back(width);
        };
        for(std::size_t b=0;b<references_.size();++b)
            curve(references_[b],{.84,.86,.88},.85,"Newtonian reference "+std::to_string(b+1));
        // Paint all subdued history before any of the highlighted tails.
        for(std::size_t b=0;b<tracks_.size();++b){
            const auto& path=tracks_[b];
            const auto end=pointAt(path,tail);
            auto faded=colors_[b];
            for(auto& channel:faded)channel=std::lerp(1.,channel,.36);
            if(cutoff>firstTime())
                curve(clipped(path,levels_[b],path.front(),1,tail.right,end,historyLimit),
                      faded,1.15,"History "+std::to_string(b+1));
        }
        for(std::size_t b=0;b<tracks_.size();++b){
            const auto& path=tracks_[b];
            const auto end=pointAt(path,head);
            if(time>cutoff)
                curve(clipped(path,levels_[b],pointAt(path,tail),tail.left+1,head.right,end,tailLimit),
                      colors_[b],2.8,"Particle "+std::to_string(b+1));
            panel.particleMarkers.push_back({end,colors_[b],7.0});
        }
        return result;
    }

private:
    using Levels=std::vector<std::vector<std::size_t>>;
    static constexpr std::size_t historyLimit=8192,tailLimit=512;
    struct Bracket {std::size_t left,right;double fraction;};

    static NativePanel viewOf(const NativePanel& panel){
        // Take only view metadata. The source may hold a large graph or mesh.
        NativePanel out;
        out.dimensions=3; out.style=panel.style;
        std::vector<TrajectoryPoint>{}.swap(out.style.colors);
        std::vector<std::string>{}.swap(out.style.legendLabels);
        out.style.legendVisible=false;out.style.equalUnits=true;out.style.hold=false;
        out.style.lineStyle="solid";
        out.cameraAzimuth=panel.cameraAzimuth;out.cameraElevation=panel.cameraElevation;
        out.cameraRoll=panel.cameraRoll;out.cameraZoom=panel.cameraZoom;out.cameraFocus=panel.cameraFocus;
        out.title=panel.title;out.xLabel=panel.xLabel;
        out.yLabel=panel.yLabel;out.zLabel=panel.zLabel;
        out.caption=panel.caption;out.latex=panel.latex;
        return out;
    }
    [[nodiscard]] Bracket locate(double time) const {
        const auto right=static_cast<std::size_t>(std::lower_bound(times_.begin(),times_.end(),time)-times_.begin());
        if(time==times_[right])return {right,right,0};
        const auto left=right-1;
        const auto span=times_[right]-times_[left];
        const double u=std::isfinite(span)?(time-times_[left])/span:
            (time*.5-times_[left]*.5)/(times_[right]*.5-times_[left]*.5);
        return {left,right,u};
    }
    static TrajectoryPoint pointAt(const std::vector<TrajectoryPoint>& path,Bracket where){
        if(where.left==where.right)return path[where.left];
        TrajectoryPoint point{};
        for(std::size_t d=0;d<3;++d)point[d]=std::lerp(path[where.left][d],path[where.right][d],where.fraction);
        return point;
    }
    // Repeatedly coarsen pairs of samples. Retain the sample farther from the
    // line segment joining the adjacent retained endpoint and the next bucket.
    // The relative coordinates are scaled before distances are evaluated.
    static bool prefersFirst(const TrajectoryPoint& a,const TrajectoryPoint& b,
                             const TrajectoryPoint& c,const TrajectoryPoint& d){
        double scale=0;
        for(const auto* p:{&a,&b,&c,&d})for(double value:*p)scale=std::max(scale,std::abs(value));
        if(scale==0)return true;
        TrajectoryPoint direction{};
        double norm=0;
        for(std::size_t j=0;j<3;++j){direction[j]=d[j]/scale-a[j]/scale;norm+=direction[j]*direction[j];}
        auto error=[&](const TrajectoryPoint& p){
            TrajectoryPoint offset{};
            double dot=0;
            for(std::size_t j=0;j<3;++j){offset[j]=p[j]/scale-a[j]/scale;dot+=offset[j]*direction[j];}
            const double u=norm?std::clamp(dot/norm,0.,1.):0;
            double square=0;
            for(std::size_t j=0;j<3;++j){const double residual=offset[j]-u*direction[j];square+=residual*residual;}
            return square;
        };
        return error(b)>=error(c);
    }
    static Levels buildLevels(const std::vector<TrajectoryPoint>& path){
        Levels levels;
        if(path.size()<=tailLimit)return levels;
        std::vector<std::size_t> original(path.size());
        std::iota(original.begin(),original.end(),std::size_t{0});
        do {
            const auto& previous=levels.empty()?original:levels.back();
            std::vector<std::size_t> next;
            next.reserve(previous.size()/2+2);next.push_back(previous.front());
            for(std::size_t p=1;p+1<previous.size();p+=2){
                std::size_t pick=previous[p];
                if(p+2<previous.size() && !prefersFirst(path[next.back()],path[pick],
                        path[previous[p+1]],path[previous[p+2]]))pick=previous[p+1];
                next.push_back(pick);
            }
            next.push_back(previous.back());levels.push_back(std::move(next));
        }while(levels.back().size()>tailLimit-2);
        return levels;
    }
    // Sample indices [begin,end) are strictly inside the real-time endpoints.
    // Always include the exact, interpolated endpoints, even after simplification.
    static std::vector<TrajectoryPoint> clipped(const std::vector<TrajectoryPoint>& path,const Levels& levels,
                                                 TrajectoryPoint first,std::size_t begin,std::size_t end,
                                                 TrajectoryPoint last,std::size_t limit){
        std::vector<TrajectoryPoint> points;points.reserve(std::min(limit,end-begin+2));
        auto append=[&](const TrajectoryPoint& p){if(points.empty()||points.back()!=p)points.push_back(p);};
        append(first);
        if(end-begin<=limit-2){
            for(auto n=begin;n<end;++n)append(path[n]);
        }else{
            for(const auto& level:levels){
                const auto lo=std::lower_bound(level.begin(),level.end(),begin);
                const auto hi=std::lower_bound(lo,level.end(),end);
                if(static_cast<std::size_t>(hi-lo)>limit-2)continue;
                for(auto i=lo;i!=hi;++i)append(path[*i]);
                break;
            }
        }
        append(last);return points;
    }
    std::vector<double> times_;
    TrajectoryTracks tracks_;
    NativePanel base_;
    double duration_;
    std::vector<TrajectoryPoint> colors_;
    std::vector<Levels> levels_;
    TrajectoryTracks references_;
};

} // namespace penta::plotting
