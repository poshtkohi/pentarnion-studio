#include "penta/studies.hpp"

#include <cmath>
#include <numeric>
#include <set>
#include <utility>

namespace penta::mp {
namespace {
using Id=std::size_t;
constexpr Id maxDepth=64;

struct Budget {
    Id remaining;
    void take(Id count,Id width=1) {
        if (count>remaining/width) throw std::length_error("Parameter sweep exceeds the storage limit.");
        remaining-=count*width;
    }
};

void checkValues(const std::vector<double>& values,const Check& check) {
    for (Id i=0;i<values.size();++i) {
        if (check && i%1024==0) check();
        if (!std::isfinite(values[i])) throw std::invalid_argument("Nonfinite sweep value or metric.");
    }
}

Id pointCount(const std::vector<SweepAxis>& axes,const SweepOptions& o,const Check& check) {
    if (axes.empty() || axes.size()>96)
        throw std::invalid_argument("Use 1 to 96 sweep parameters.");
    if (!o.maxPoints || o.maxPoints>100000 || !o.maxAttempts || o.maxAttempts>1000000 ||
        o.maxBisections>maxDepth)
        throw std::invalid_argument("Invalid parameter sweep limits.");
    std::set<std::string_view> names;
    Id count=1;
    for (const auto& axis:axes) {
        if (axis.name.empty() || axis.name.size()>64 || !names.insert(axis.name).second)
            throw std::invalid_argument("Use distinct sweep parameter names of 1 to 64 bytes.");
        const Id n=axis.values.size();
        if (!n) throw std::invalid_argument("An empty sweep axis has no candidate values.");
        if (o.paired) {
            if (n!=axes.front().values.size())
                throw std::invalid_argument("Paired sweep axes must have equal lengths.");
            count=n;
        } else {
            if (n>o.maxPoints/count) throw std::length_error("Cartesian sweep exceeds the point limit.");
            count*=n;
        }
        if (count>o.maxPoints) throw std::length_error("Sweep exceeds the point limit.");
        checkValues(axis.values,check);
    }
    if (count>o.maxAttempts) throw std::length_error("Too few solve attempts for the requested sweep.");
    return count;
}

std::vector<double> target(const std::vector<SweepAxis>& axes,Id index,bool paired) {
    std::vector<double> point(axes.size());
    for (Id j=axes.size();j--;) {
        const auto& values=axes[j].values;
        point[j]=values[index%values.size()];
        if (!paired) index/=values.size();
    }
    return point;
}
} // namespace

SweepResult sweep(const std::vector<SweepAxis>& axes,const SweepOptions& o,
                  const SweepSolve& solve,const Check& check) {
    if (!solve) throw std::invalid_argument("Missing sweep solver.");
    const auto count=pointCount(axes,o,check);
    const Id pointBytes=axes.size()*sizeof(double);
    Budget space{o.maxBytes};
    space.take(count,sizeof(std::vector<double>)+sizeof(SweepValue)+pointBytes);
    SweepResult out;
    out.points.reserve(count);
    out.results.reserve(count);
    for (Id i=0;i<count;++i) {
        auto point=target(axes,i,o.paired);
        const bool warm=i && o.continuation;
        const auto* left=warm?&out.points.back():nullptr;
        const auto* previous=warm?&out.results.back().state:nullptr;

        // A stack of pending half-steps lets us retry a failed midpoint.
        // Keep only the last successful private state, preserving the
        // requested results for rollback and for use by the caller.
        std::array<std::vector<double>,maxDepth> pending;
        Id depth=0,extra=0;
        std::optional<SweepValue> bridge;
        std::vector<double> bridgePoint;
        for (;;) {
            if (check) check();
            if (out.attempts>=o.maxAttempts)
                throw std::length_error("Parameter sweep exhausted the solve attempt limit.");
            ++out.attempts;
            const auto& goal=depth?pending[depth-1]:point;
            SweepValue value;
            try {
                value=solve(goal,previous);
            } catch (const SweepRetry&) {
                if (!previous || extra>=o.maxBisections) throw;
                space.take(pointBytes);
                auto& middle=pending[depth];
                middle.resize(axes.size());
                for (Id j=0;j<axes.size();++j)
                    middle[j]=std::midpoint((*left)[j],goal[j]);
                if (middle==goal || middle==*left) throw;
                ++extra;
                ++depth;
                ++out.bisections;
                continue;
            }
            if (check) check();
            if (o.continuation && (depth || i+1<count) && !value.state.has_value())
                throw std::invalid_argument("Continuation requires a state for the next solve.");
            if (i && value.metrics.size()!=out.results.front().metrics.size())
                throw std::invalid_argument("Inconsistent number of sweep metrics.");
            space.take(value.bytes);
            space.take(value.metrics.capacity(),sizeof(double));
            checkValues(value.metrics,check);
            if (bridge) {
                space.remaining+=bridge->bytes+bridge->metrics.capacity()*sizeof(double)+pointBytes;
            }
            if (!depth) {
                out.points.push_back(std::move(point));
                out.results.push_back(std::move(value));
                break;
            }
            bridge=std::move(value);
            bridgePoint=std::move(pending[--depth]);
            previous=&bridge->state;
            left=&bridgePoint;
        }
    }
    return out;
}
} // namespace penta::mp
