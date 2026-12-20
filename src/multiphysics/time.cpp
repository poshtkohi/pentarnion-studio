#include "penta/time.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace penta::mp {
std::vector<double> adaptiveTimes(const AdaptiveOptions& o,std::size_t dofs) {
    if (!dofs || dofs>100000)
        throw std::invalid_argument("Adaptive studies need 1..100000 degrees of freedom.");
    if (!(o.end>o.start && std::isfinite(o.end-o.start)))
        throw std::invalid_argument("Invalid adaptive study interval.");
    for (const double h:{o.minStep,o.initialStep,o.maxStep})
        if (!(h>=0 && std::isfinite(h)))
            throw std::invalid_argument("Adaptive step limits must be finite and nonnegative.");
    if ((o.maxStep && o.minStep>o.maxStep) ||
        (o.initialStep && (o.initialStep<o.minStep || (o.maxStep && o.initialStep>o.maxStep))))
        throw std::invalid_argument("Inconsistent minimum, initial and maximum step.");
    if (o.maxNewtonIterations<1 || o.maxNewtonIterations>1000 ||
        o.maxInitialIterations<1 || o.maxInitialIterations>1000)
        throw std::invalid_argument("Adaptive Newton limits must be in 1..1000.");
    if (!o.maxSteps || o.maxSteps>100000 || !o.maxEvents || o.maxEvents>100000)
        throw std::invalid_argument("Adaptive step and event limits must be in 1..100000.");
    if (!(o.rtol>0 && o.rtol<1) || (o.atol.size()!=1 && o.atol.size()!=dofs) ||
        !std::all_of(o.atol.begin(),o.atol.end(),[](double v){return v>0 && std::isfinite(v);}))
        throw std::invalid_argument("Use 0 < rtol < 1 and one positive atol or one per degree of freedom.");
    if (o.outputTimes.size()>10000) throw std::length_error("Adaptive output exceeds 10000 frames.");
    std::vector<double> times{o.start};
    for (std::size_t i=0;i<o.outputTimes.size();++i) {
        const double t=o.outputTimes[i];
        if (!(o.start<=t && t<=o.end && (!i || t>times.back())))
            throw std::invalid_argument("Output times must be strictly increasing and within the study interval.");
        if (t!=o.start) times.push_back(t);
    }
    if (times.back()!=o.end) times.push_back(o.end);
    if (times.size()>10000) throw std::length_error("Adaptive output exceeds 10000 frames including endpoints.");
    if (times.size()-1>o.maxSteps)
        throw std::length_error("Each strict output interval needs at least one adaptive step.");
    return times;
}
} // namespace penta::mp
