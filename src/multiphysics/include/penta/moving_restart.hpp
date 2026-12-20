#pragma once
#include "moving_mesh.hpp"

namespace penta::mp {
// Recover the current geometry from the complete displacement vector in
// reference P2 node order (metres). Skip smoothing and return zero mesh
// velocities and sweep. The host supplies any required time histories.
MovedMesh restoreMesh(const Component& reference,const MotionStudy&,
                      std::span<const Point> p2Displacement,const Check& check={});

// Reconstruct a saved material reference and its last accepted mesh.
// Geometry only. Motion profiles must be deterministic and use the same
// law and parameters as the original study. The final accepted frame
// precedes any new remesh request: after restoring external P1 data,
// transfer it with remeshMoving if the trigger and budget allow, then
// advance with the returned reference and component.
struct MotionRestart {
    Component reference;
    MovedMesh accepted;
    std::size_t remeshes=0;
};
MotionRestart restoreMotion(const Component& reference,const MotionStudy&,
                            std::span<const double> times,std::size_t maxRemeshes,
                            const Check& check={});
} // namespace penta::mp
