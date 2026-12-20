#pragma once
#include "constitutive.hpp"
#include "spaces.hpp"

namespace penta::mp {
// A field on the same reference mesh, sampled with its own shape functions.
// Coefficient can differ between materials, so no smoothing across bonds.
struct ExpansionField {
    Space space;
    std::vector<double> values, coefficient;
    double reference{};
    double extension(std::size_t cell,const Bary&) const;
};
struct MechanicsFields {
    std::vector<double> stress, strain, principalStress, principalStrain, directions;
    std::vector<double> mises, shear, hydrostatic, dilatation;
};
MechanicsFields deriveFields(std::span<const Tensor> stress,std::span<const Tensor> strain,const Check& check={});
Point supportForce(const Space&,const Domain& boundary,std::span<const Point> reactions);
enum class Section { Full, Cut, Below, Above };
struct ViewOptions {
    Section section=Section::Full;
    int axis=2;
    double position=0, scale=0;
    bool cellValues=false, original=false, cellArrows=false;
    std::size_t maxPoints=1000000, maxArrows=100;
};
struct FieldView {
    std::vector<Point> points;
    std::vector<double> scalars;
    std::vector<std::array<std::uint32_t,3>> triangles;
    std::vector<std::array<Point,2>> lines;
};
// Scalar values on reference nodes or cells. Displacement at nodes,
// optional arrows at nodes or cell centres. Sections in reference metres.
FieldView sampleField(const Space&,std::span<const double> scalars,const ViewOptions&,
                      std::span<const Point> displacement={},std::span<const Point> arrows={},
                      const Check& check={});
} // namespace penta::mp
