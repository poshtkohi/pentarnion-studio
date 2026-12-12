#include "threshold_passage.hpp"

#include <boost/math/distributions/normal.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace penta::inference {

ThresholdPassageResult sampledThresholdPassage(const ThresholdPassageRequest& request) {
    if(request.time.empty()||!request.pathCount||!std::isfinite(request.level)||
       !std::isfinite(request.confidence)||request.confidence<=0||request.confidence>=1||
       (request.direction!=PassageDirection::Above&&request.direction!=PassageDirection::Below))
        throw std::invalid_argument("Use a nonempty common time grid and path matrix, finite threshold, above or below direction, and confidence in (0,1).");
    if(request.pathCount>100'000||request.time.size()>request.maximumSamples/request.pathCount)
        throw std::length_error("The sampled paths exceed the threshold-passage work limit.");
    if(request.paths.size()!=request.time.size()*request.pathCount)
        throw std::invalid_argument("The path matrix needs one row per time and one column per path.");

    if(request.poll)request.poll();
    for(std::size_t row=0;row<request.time.size();++row) {
        const double time=request.time[row];
        if(!std::isfinite(time)||(row&&time<=request.time[row-1]))
            throw std::invalid_argument("Sample times must be finite and strictly increasing.");
        if(request.poll&&row%2048==0)request.poll();
    }

    ThresholdPassageResult result;
    result.eventOrCensorTime.assign(request.pathCount,request.time.back());
    result.firstHitIndex.assign(request.pathCount,0);
    for(std::size_t i=0;i<request.paths.size();++i) {
        if(request.poll&&i%2048==0)request.poll();
        const double value=request.paths[i];
        if(!std::isfinite(value))throw std::invalid_argument("Every sampled path value must be finite.");
        const auto column=i%request.pathCount;
        if(result.firstHitIndex[column])continue;
        const bool hit=request.direction==PassageDirection::Above?value>=request.level:value<=request.level;
        if(!hit)continue;
        const auto row=i/request.pathCount;
        result.firstHitIndex[column]=row+1;
        result.eventOrCensorTime[column]=request.time[row];
        ++result.events;
    }

    // Use the upper normal tail directly, so a confidence near one does
    // not round its quantile probability to one before evaluation.
    const long double tail=(1-static_cast<long double>(request.confidence))/2;
    const boost::math::normal_distribution<long double> normal;
    const long double z=boost::math::quantile(boost::math::complement(normal,tail));
    const long double n=request.pathCount;
    const long double estimate=result.events/n;
    const long double z2=z*z;
    const long double denominator=1+z2/n;
    const long double center=(estimate+z2/(2*n))/denominator;
    const long double radius=z*std::sqrt((estimate*(1-estimate)+z2/(4*n))/n)/denominator;
    result.probability=static_cast<double>(estimate);
    result.lower=result.events==0?0:static_cast<double>(std::clamp(center-radius,0.0L,1.0L));
    result.upper=result.events==request.pathCount?1:static_cast<double>(std::clamp(center+radius,0.0L,1.0L));
    return result;
}

} // namespace penta::inference
