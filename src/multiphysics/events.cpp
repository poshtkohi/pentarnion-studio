#include "penta/events.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <stdexcept>

namespace penta::mp {
namespace {
bool coincides(double a,double b) {
    return std::abs(a-b)<=8*std::numeric_limits<double>::epsilon()*std::max(std::abs(a),std::abs(b));
}
}

std::vector<ScheduledAction> scheduleEvents(const std::vector<TimeEvent>& events,const AdaptiveOptions& o) {
    if (!(o.end>o.start && std::isfinite(o.end-o.start)) || !o.maxEvents || o.maxEvents>100000)
        throw std::invalid_argument("Invalid event interval or limit.");
    if (events.size()>256) throw std::length_error("Use at most 256 event declarations.");
    std::vector<ScheduledAction> schedule;
    std::set<std::string> names;
    for (std::size_t i=0;i<events.size();++i) {
        const auto& e=events[i];
        if (e.name.empty() || !names.insert(e.name).second || !e.action)
            throw std::invalid_argument("Provide distinct event names and an action for every event.");
        if (e.direction<-1 || e.direction>1 || (!e.root && e.direction))
            throw std::invalid_argument("Use direction -1, 0 or 1 on state events only.");
        if (!(std::isfinite(e.time) && e.period>=0 && std::isfinite(e.period)) || (e.root && e.period))
            throw std::invalid_argument("Events require finite times and only scheduled events may repeat.");
        if (e.root || (e.time>o.end && !coincides(e.time,o.end))) continue;
        // Reconstruct each date directly from the original phase. A resumed
        // study jumps to the last possible occurrence preceding its start.
        double k=0;
        if (e.time<o.start && e.period>0) {
            k=std::floor((o.start-e.time)/e.period);
            if (!(k>=0 && k+1>k)) throw std::invalid_argument("Event period is below time resolution.");
        }
        double previous=-std::numeric_limits<double>::infinity();
        for (;;) {
            double t=std::fma(k,e.period,e.time);
            if (!(t>previous)) throw std::invalid_argument("Event period is below time resolution.");
            previous=t;
            if (!std::isfinite(t)) break;
            if (coincides(t,o.start)) t=o.start;
            else if (coincides(t,o.end)) t=o.end;
            if (t>o.end) break;
            if (t>o.start || (t==o.start && !e.skipStart)) {
                if (schedule.size()>=o.maxEvents)
                    throw std::length_error("Scheduled event count exceeds max_events.");
                schedule.push_back({t,i});
            }
            if (e.period==0 || t==o.end) break;
            ++k;
        }
    }
    std::stable_sort(schedule.begin(),schedule.end(),[](auto a,auto b){return a.time<b.time;});
    return schedule;
}
} // namespace penta::mp
