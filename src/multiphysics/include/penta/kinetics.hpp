#pragma once
#include "expression.hpp"
#include "mp.hpp"

namespace penta::mp {
// A compiled local rate or constraint. Coefficients, time and position
// are passive. All state partials are evaluated in the declared order.
class LocalLaw {
    int dimension_;
    std::size_t width_;
    std::vector<double> constants_;
    Expression expression_;
public:
    LocalLaw(std::string_view formula,int dimension,const std::vector<std::string>& states,
             const std::vector<Parameter>& parameters={});
    bool uses(std::size_t state) const;
    // Exact time derivative at fixed position and state, e.g. a prescribed trace.
    double timeDerivative(const Point&,double time,std::span<const double> state) const;
    double evaluate(const Point& x,double time,std::span<const double> state,
                    std::span<double> partials={}) const;
};
// Coefficients of the storage rate a*(u-u_prev)-b*(u_prev-u_older).
struct TimeWeights { double a=0,b=0; };
TimeWeights timeWeights(double step,bool secondOrder);
} // namespace penta::mp
