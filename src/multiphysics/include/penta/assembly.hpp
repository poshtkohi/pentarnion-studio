#pragma once

#include "equations.hpp"
#include "expression.hpp"
#include <optional>

namespace penta::mp {

// A local SI expression. State derivatives are ordered as the study's
// real coordinates. Coordinates, time and parameters are passive.
class SpatialLaw {
    int dimension_=0;
    std::size_t width_=0;
    double factor_=0;
    bool gradients_=false;
    std::vector<double> constants_;
    std::optional<Expression> expression_;
    std::vector<std::size_t> dependencies_;
public:
    SpatialLaw()=default;
    explicit SpatialLaw(double constant);
    SpatialLaw(std::string_view text,int dimension,const std::vector<std::string>& names,
               const std::vector<Parameter>& parameters={},double factor=1,bool gradients=true);
    std::span<const std::size_t> inputs() const { return dependencies_; }
    double evaluate(const Point& point,double time,std::span<const Sample> values,
                    std::span<Sample> jac={}) const;
};

// F = -D grad(u) + extra, div F = source in the stationary case.
// The same constitutive law supplies the field residual and Joule load.
struct ConstitutiveLaw {
    SpatialLaw diffusion,source;
    std::array<SpatialLaw,3> flux;
    bool positiveDiffusion=false;
};
struct ElementResponse {
    double source=0, power=0;
    Point flux{};
    std::array<Partial,16> jac{};
    std::array<Sample,16> powerJac{};
};
void evaluateLaw(const ConstitutiveLaw&,int dimension,std::size_t coordinate,
                 const Point&,double time,std::span<const Sample>,bool derivatives,
                 bool calculatePower,ElementResponse&);

// Lower a vector or algebra field into a block of independent real DOFs
// while keeping explicit couplings, transfers and coordinate order.
struct CoordinateModel { Component component; SystemStudy study; };
CoordinateModel expandCoordinates(const Component&,const SystemStudy&);
} // namespace penta::mp
