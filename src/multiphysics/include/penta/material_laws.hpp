#pragma once
#include "dynamics.hpp"
#include "expression.hpp"

namespace penta::mp {
// Choose one of (a) constant values, (b) temperature table, (c) scalar
// formula in x,y,z (metres) and T (kelvin). Constant and tabulated laws
// may provide a scalar or a row-major symmetric positive definite 2x2 or
// 3x3 tensor. Samples are prefixed by temperature row, then coordinate.
struct MaterialLaw {
    std::string name,unit="1",formula;
    std::vector<double> values,temperatures,samples;
    std::string temperatureUnit="K",interpolation="linear",extrapolation="error";
};

// A named mechanical material ready for the existing structural solvers.
// Units match ElasticMaterial, SI density, relaxation time in seconds.
struct MechanicalLaw {
    ElasticMaterial elastic;
    double density=0,relaxationFraction=0,relaxationTime=0;
};

// A copy shares compiled read-only property programs. No global registry.
// Use a separate library per material or qualify property names in a larger one.
class MaterialLibrary {
    struct Entry;
    std::map<std::string,std::shared_ptr<const Entry>> entries_;
    std::map<std::string,MechanicalLaw> mechanical_;
public:
    void add(const MaterialLaw&);
    std::size_t width(const std::string& name) const;
    // T in K. Result in expectedUnit. Optional tangent is per kelvin.
    // Coordinates are zero-based. At interior linear knots use the right
    // slope, at the final knot use the left slope.
    double evaluate(const std::string& name,const std::string& expectedUnit,
                    double T,Point x={},double* dT=nullptr,std::size_t coordinate=0) const;
    void addMechanical(const std::string& name,const MechanicalLaw&);
    const MechanicalLaw& mechanical(const std::string& name) const;
    void addRegion(DynamicStudy&,const std::string& name,
                   const std::string& selection={},double freeStrain=0) const;
};
} // namespace penta::mp
