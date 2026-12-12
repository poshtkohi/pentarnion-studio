#pragma once

#include "runtime/galerkin_reduction.hpp"

namespace penta::reduction {

inline constexpr std::size_t diffusionCellLimit = 32768;

enum class BoundaryKind { Dirichlet, Neumann, Robin };
struct Boundary {
    BoundaryKind kind = BoundaryKind::Neumann;
    double leakage = 0;
};
struct DiffusionControl {
    std::size_t maximumWork = 40'000'000;
    std::function<bool()> cancelled;
    std::function<void(std::size_t)> charge;
};

struct DiffusionModel {
    std::vector<double> coordinates, mass, grounding, conductance, load;
    std::size_t work = 0;
};

DiffusionModel discretizeDiffusion(std::span<const double> faces,
    std::span<const double> storage, std::span<const double> diffusion,
    std::span<const double> reaction, std::span<const double> source,
    Boundary left, Boundary right, const DiffusionControl& control = {});

struct DiffusionKrylovRequest {
    std::span<const double> mass, grounding, conductance, ports; // Row-major ports.
    std::size_t portCount = 0;
    std::size_t rank = 0;
    double shift = 1;
    double tolerance = 1e-10;
    bool preserveMean = false;
    DiffusionControl control;
};

struct DiffusionKrylovResult {
    std::vector<double> mass, stiffness, input, A, B, C, lift, project, storageOutput;
    std::size_t rank = 0;
    std::size_t work = 0;
    double projectionError = 0;
    double shiftResidual = 0;
    bool meanPreserved = false;
};

DiffusionKrylovResult reduceDiffusion(const DiffusionKrylovRequest& request);

} // namespace penta::reduction
