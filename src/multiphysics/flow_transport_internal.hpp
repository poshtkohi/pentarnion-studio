#pragma once
#include "penta/flow_transport.hpp"
#include <Eigen/SparseCore>

namespace penta::mp::flow_detail {
// Scalar unknowns precede any other fields in a coupled tangent.
void requireTransportAnchors(const Space&,std::span<const Eigen::Triplet<double>>,const Check&);
}
