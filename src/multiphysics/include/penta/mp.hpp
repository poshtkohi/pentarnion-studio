#pragma once

// Public host API. C++20 values only. All connectivity is zero-based.
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace penta::mp {
using Point = std::array<double,3>;
using Tensor = std::array<double,9>; // row-major 3x3, upper-left block in 2D
using Check = std::function<void()>; // throw to cancel
struct Cell { std::array<std::size_t,4> nodes{}; int tag=1; };
struct Facet { std::array<std::size_t,3> nodes{}; int tag=1; };
struct Mesh {
    int dimension=3;
    std::vector<Point> vertices;
    std::vector<Cell> cells;
    std::vector<Facet> boundary, interfaces;
    // Quadratic geometry control points in mesh units, sorted endpoint IDs.
    // Missing edge entries are affine. Connectivity remains corner based.
    std::map<std::array<std::size_t,2>,Point> midpoints{};
};
struct Limits {
    double tolerance=1e-10;
    std::size_t maxIterations=5000;
    std::size_t maxDofs=100000;
    std::size_t maxCells=100000;
    std::size_t maxBytes=512U*1024*1024;
};
enum class BoundaryType { Fixed, Flux, Robin, Insulated, Periodic };
struct Boundary {
    BoundaryType type=BoundaryType::Insulated;
    std::vector<std::size_t> facets, paired; // indices into mesh.boundary
    double value=0; // prescribed field, inward flux or ambient field
    double coefficient=0; // Robin conductance
};
struct Contact {
    std::vector<std::size_t> facets; // indices into mesh.interfaces
    double conductance=0; // finite transfer, zero insulates
};
struct Problem {
    Mesh mesh; // SI metres
    std::vector<Tensor> conductivity; // one SPD tensor per cell
    std::vector<double> source; // uniform per cell, SI
    std::vector<Boundary> boundaries;
    std::vector<Contact> contacts; // other interfaces have perfect continuity
    double thickness=1; // metres in 2D
    Limits limits;
    double initial=0; // uniform free-node PCG starting value in K or V
};
struct Solution {
    std::vector<Point> points; // coordinates of DOFs in metres
    std::vector<Cell> cells; // DOF connectivity, preserving input cell order
    std::vector<double> values;
    std::vector<Point> flux; // -K grad u by cell
    std::vector<double> reactions; // prescribed DOF supply, zero elsewhere
    std::size_t iterations=0;
    double residual=0; // recomputed free linear residual
    double balance=0; // signed net supply, including sources, Robin, flux and reactions
    double measure=0; // volume including thickness
    std::vector<double> cellSource{};
    double integratedSource=0;
    // Final resistive heating deposited in this domain, in watts.
    double jouleBulk=0, jouleContact=0;
    // Optional integrated outward constitutive flux by volume cell,
    // then by local opposite vertex. This is a one-sided trace.
    std::vector<std::array<double,4>> faceFlux{};
};
Solution solveStationary(const Problem&,const Check& check={});

enum class Entity { Region, Boundary, Interface, Vertex, Edge };
struct Selection {
    std::string name;
    Entity entity=Entity::Region;
    std::vector<int> tags; // group IDs, or one-based vertex IDs
    std::optional<std::array<double,6>> box; // xmin,ymin,zmin,xmax,ymax,zmax in mesh units
    std::vector<std::size_t> inherited{}; // exact descendant rows after nested refinement of a box selection
};
struct Quantity { std::vector<double> values; std::string unit; };
struct Property {
    std::string name;
    Quantity data;
    std::string expression{}; // alternative to data.values, output in data.unit
};
struct Material {
    std::string name, selection;
    std::vector<Property> properties;
};
enum class FieldType { Real, Complex, Vector, Tensor, Algebra };
struct Field {
    std::string name, physics, unit; // heat (K), electric (V) or equation
    FieldType type=FieldType::Real;
    std::size_t width=1;
    std::string algebra; // immutable host identity, if algebra-valued
    Entity location=Entity::Region;
    std::string selection; // optional support, empty covers all entities at location
    std::vector<double> initial;
    std::string sourceUnit{}; // required for equation, in coherent SI
    Quantity capacity{}; // time derivative coefficient, SI after compilation
    std::string initialExpression{}; // x,y[,z],t in SI
    std::string interfaceKind{}; // named physics interface, empty for low-level fields
};
struct Equation {
    std::string field, material; // empty material applies to all materials
    std::size_t coordinate=0; // 0 = all, 1..width = specific coordinate
    std::string diffusion, source;
    std::array<std::string,3> flux{}; // additive physical flux, SI
};
struct CouplingRule {
    std::string kind, from, to; // joule_heating or temperature_feedback
};
struct Condition {
    std::string field, selection;
    std::string type; // fixed, flux, insulated, robin, periodic, continuity, contact
    Quantity value; // scalar or one value per field coordinate
    Quantity coefficient;
    std::string paired;
    std::string valueLaw{}, coefficientLaw{}; // alternative to numeric data, in the specified units
};
struct Exchange {
    std::string volume, surface, rate, unit; // inward to surface per area and time
};
struct Transfer {
    std::string selection, from, to, rate, unit; // positive from -> to, per unit area
    std::size_t coordinate=0; // explicit 1-based pair for multicoordinate fields
};
struct KineticLaw {
    std::string field, formula; // source or local algebraic residual
    bool algebraic=false;
};
struct Parameter { std::string name; double value; std::string unit; };
struct Reaction {
    std::vector<std::string> fields;
    std::vector<double> stoichiometry;
    std::string rate, unit;
};
struct Component {
    std::string name;
    Mesh mesh;
    std::string lengthUnit="m";
    Quantity thickness{{1},"m"};
    std::vector<Selection> selections;
    std::vector<Material> materials;
    std::vector<Field> fields;
    std::vector<Condition> conditions;
    std::vector<Equation> equations{};
    std::vector<CouplingRule> couplings{};
    std::vector<Exchange> exchanges{};
    std::vector<Transfer> transfers{};
    std::vector<KineticLaw> kinetics{};
    std::vector<Parameter> parameters{};
    std::vector<Reaction> reactions{};
};
struct Model { std::string name; std::vector<Component> components; };
struct Study { std::string component, field; Limits limits; };
struct Unit { std::array<int,7> dimensions{}; double scale=1; };
Unit parseUnit(std::string_view);
double scaleToSI(std::string_view actual,std::string_view expected);
double convert(double value,std::string_view from,std::string_view to);
std::vector<std::size_t> select(const Mesh&,const Selection&,const Check& check={});
Problem compile(const Model&,const Study&,std::size_t coordinate=0,const Check& check={});
std::vector<Solution> solve(const Model&,const Study&,const Check& check={});
} // namespace penta::mp
