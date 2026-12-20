#include "penta/kinetics.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace penta::mp {
namespace {
std::vector<std::string> symbols(int d,const std::vector<std::string>& fields,
                                 const std::vector<Parameter>& parameters) {
    if ((d!=2 && d!=3) || fields.size()>16 || parameters.size()>96)
        throw std::invalid_argument("Expected a planar or spatial law with at most 16 states and 96 parameters.");
    std::vector<std::string> result{"x","y"};
    if (d==3) result.push_back("z");
    result.push_back("t");
    for (const auto& p:parameters) result.push_back(p.name);
    result.insert(result.end(),fields.begin(),fields.end());
    return result;
}
}
LocalLaw::LocalLaw(std::string_view formula,int d,const std::vector<std::string>& states,
                   const std::vector<Parameter>& parameters)
    : dimension_(d),width_(states.size()),expression_(formula,symbols(d,states,parameters)) {
    for (const auto& p:parameters) {
        const double v=p.value*parseUnit(p.unit).scale;
        if (!std::isfinite(v)) throw std::invalid_argument("Nonfinite model parameter.");
        constants_.push_back(v);
    }
}
bool LocalLaw::uses(std::size_t state) const {
    if (state>=width_) throw std::out_of_range("State index out of range.");
    return expression_.uses(dimension_+1+constants_.size()+state);
}
double LocalLaw::evaluate(const Point& x,double time,std::span<const double> state,
                          std::span<double> partials) const {
    if (state.size()!=width_ || (!partials.empty() && partials.size()!=width_))
        throw std::invalid_argument("Local law state or Jacobian width mismatch.");
    std::array<double,128> args{},dx{};
    std::copy_n(x.begin(),dimension_,args.begin());
    args[dimension_]=time;
    std::copy(constants_.begin(),constants_.end(),args.begin()+dimension_+1);
    const auto start=dimension_+1+constants_.size(),end=start+width_;
    std::copy(state.begin(),state.end(),args.begin()+start);
    if (partials.empty()) return expression_.evaluate({args.data(),end});
    const auto value=expression_.evaluate({args.data(),end},{dx.data(),end},start,end);
    std::copy_n(dx.begin()+start,width_,partials.begin());
    return value;
}
double LocalLaw::timeDerivative(const Point& x,double time,std::span<const double> state) const {
    if (state.size()!=width_) throw std::invalid_argument("Local law state width mismatch.");
    if (!expression_.uses(dimension_)) return 0;
    std::array<double,128> args{},dx{};
    std::copy_n(x.begin(),dimension_,args.begin());
    args[dimension_]=time;
    std::copy(constants_.begin(),constants_.end(),args.begin()+dimension_+1);
    const auto start=dimension_+1+constants_.size(),end=start+width_;
    std::copy(state.begin(),state.end(),args.begin()+start);
    expression_.evaluate({args.data(),end},{dx.data(),end},dimension_,dimension_+1);
    return dx[dimension_];
}
TimeWeights timeWeights(double dt,bool second) {
    if (!(dt>0 && std::isfinite(dt) && std::isfinite(1.5/dt)))
        throw std::invalid_argument("Expected a representable positive time step.");
    return second?TimeWeights{1.5/dt,0.5/dt}:TimeWeights{1/dt,0};
}
} // namespace penta::mp
