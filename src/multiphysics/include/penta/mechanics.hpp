#pragma once
#include "constitutive.hpp"
#include "spaces.hpp"

namespace penta::mp {
// Model lengths use Component::lengthUnit. All boundary and material inputs
// here are SI. The displacement field is continuous across material bonds.
struct SolidRegion {
    std::string selection; // empty for the entire component
    ElasticMaterial material;
    double density=0, freeStrain=0; // kg/m^3, uniform isotropic free extension
};
struct SolidBoundary {
    std::string selection, type;
    Point value{}; // m for displacement, Pa for traction or pressure (value[0])
    int axis=-1; // Cartesian component 0..d-1 or -1 for the full vector
};
struct SolidStudy {
    std::string mode{}, solver="auto"; // plane_stress, plane_strain, 3d
    std::vector<SolidRegion> regions;
    std::vector<SolidBoundary> boundaries;
    Point bodyForce{}, gravity{}; // N/m^3 and m/s^2
    // Additional free extension sampled on the reference mesh. Arguments:
    // original cell index, barycentric coordinates and SI position.
    std::function<double(std::size_t,const Bary&,const Point&)> freeStrain{};
    bool mixed=false; // P2 displacement with P1 pressure, positive in compression
    int order=2, quadrature=0;
    std::size_t loadSteps=1, maxNewton=30;
    double tolerance=1e-8;
    Limits limits;
    // Optional integrated external forces, indexed in displacement space.
    std::vector<Point> nodalLoads{};
};
struct SolidSolution {
    Space space;
    std::vector<Point> displacement, reactions;
    std::vector<double> pressure; // corner rows of space, mixed studies only
    // Reference-volume cell averages. Stress is Cauchy. Strain is infinitesimal
    // or Green-Lagrange according to the material law.
    std::vector<Tensor> stress, strain;
    std::vector<double> energyDensity, volumeRatio, history;
    Point reaction{}, moment{}, applied{}; // support totals, moment about origin, loads
    double energy=0, residual=0;
    std::size_t iterations=0, linearIterations=0, pressureGauges=0;
    std::vector<double> loadHistory; // load factor of each residual in history
    std::vector<double> cellMeasure; // reference volumes including thickness
};
SolidSolution solveSolid(const Component&,const SolidStudy&,const Check& check={});
} // namespace penta::mp
