#pragma once

#include "nonlinear.hpp"
#include "spaces.hpp"
#include <memory>
#include <utility>

namespace penta::mp {

// Each field is one ordered real coordinate, including when its parent
// algebra has multiple coordinates. All formulas and results use SI.
// A global coordinate has one unknown and the constant test function 1.
struct WeakField {
    std::string name, initial="0";
    Entity location=Entity::Region;
    std::string selection{};
    bool global=false;
    std::string unit="1", algebra{};
};

// Integrate test * value + grad(test) dot gradient. On a surface use
// traces and tangential gradients. Terms add, including on global rows.
// Symbols: x,y,z,t, parameters, u,u_x,u_y,u_z,u_t for each coordinate,
// and named material properties. Global coordinates have no gradients.
struct WeakTerm {
    std::string field, value;
    std::array<std::string,3> gradient{};
    Entity location=Entity::Region;
    std::string selection{};
};
struct WeakFixed {
    std::string field, selection, value;
    Entity location=Entity::Boundary;
};
struct WeakProperty {
    std::string name, input; // name of an input field, x, y, z, t or parameter
    // Return the property and its derivative with respect to input.
    std::function<std::pair<double,double>(const Point&,double time,double input)> evaluate;
};
struct WeakPlan {
    std::vector<WeakField> fields;
    std::vector<WeakTerm> terms;
    std::vector<WeakFixed> fixed;
    std::vector<WeakProperty> properties;
    std::vector<Parameter> parameters;
    int degree=4;
    Limits limits;
    double startTime=0;
};

// One compiled problem on a conforming component. Geometry, formulas and
// callbacks are owned by value. Captured callback state is host-managed.
// Treat the public output vectors as read-only. Each field's slice is
// [offsets[i],offsets[i+1]). A global field has an empty Space and unit
// weight. Surface support nodes follow the parent mesh numbering map.
class WeakSystem {
    struct Impl;
    std::shared_ptr<const Impl> program;
public:
    std::vector<Space> spaces;
    std::vector<std::size_t> offsets, fixedRows;
    std::vector<double> initial, weights;

    WeakSystem(const Component&,const WeakPlan&,const Check& check={});
    // Supply empty velocity for stationary evaluation. alpha is the
    // integrator's coefficient d(velocity)/d(state). The Jacobian is
    // dR/d(state) + alpha*dR/d(velocity), in additive triplet format.
    // Fixed rows are u - prescribed(t). Evaluation replaces both outputs.
    void assemble(double time,std::span<const double> state,std::span<const double> velocity,
                  double alpha,std::span<double> out,std::vector<JacobianEntry>* jac=nullptr,
                  const Check& check={}) const;
    // Apply the same tangent directly to a direction without storing a matrix.
    void product(double time,std::span<const double> state,std::span<const double> velocity,
                 double alpha,std::span<const double> direction,std::span<double> out,
                 const Check& check={}) const;
};

} // namespace penta::mp
