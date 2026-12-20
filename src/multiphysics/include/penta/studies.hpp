#pragma once

#include "mp.hpp"
#include <any>
#include <stdexcept>

namespace penta::mp {

struct SweepAxis {
    std::string name;
    std::vector<double> values;
};
struct SweepOptions {
    bool paired=false, continuation=false;
    std::size_t maxBisections=8; // extra midpoint solves per requested point
    std::size_t maxPoints=1000, maxAttempts=10000, maxBytes=512U*1024*1024;
};

// Return an independent snapshot or an immutable handle. The host reports
// the state storage in bytes, including any dynamically allocated data.
// Metrics have the same dimension at every point. No history is required.
struct SweepValue {
    std::any state;
    std::vector<double> metrics;
    std::size_t bytes=0;
};
struct SweepResult {
    std::vector<std::vector<double>> points; // one row per requested point
    std::vector<SweepValue> results;
    std::size_t attempts=0, bisections=0;
};

// Throw this only for a recoverable solve failure. Validation failures,
// resource limits and cancellation should throw their original exceptions.
struct SweepRetry : std::runtime_error {
    using std::runtime_error::runtime_error;
};
using SweepSolve = std::function<SweepValue(const std::vector<double>& point,
                                            const std::any* previous)>;

// The last axis varies fastest in Cartesian mode. Paired axes must have
// equal lengths. Continuation supplies the last successful state as a
// read-only initial guess. A failed trial cannot commit a replacement.
// Retry midpoints are private to the current step. No partial result is
// returned if any requested point fails. The callback owns its workspace.
SweepResult sweep(const std::vector<SweepAxis>& axes,const SweepOptions& options,
                  const SweepSolve& solve,const Check& check={});
} // namespace penta::mp
