#pragma once
#include "penta/mp.hpp"

#include <Eigen/SparseCore>

// Internal data shared by the linear and coupled P1 assemblers.
namespace penta::mp::detail {
struct Simplex {
    Eigen::Matrix<double,3,4> gradient;
    double volume;
};
struct TraceSystem {
    Solution mesh; // physical points, trace connectivity and total measure
    std::vector<int> equation; // physical point to periodic equation
    std::vector<int> prescribed; // reaction owner, or -1 on free equations
    std::vector<int> unanchored; // connected component ID, or -1 if anchored
    Eigen::SparseMatrix<double,Eigen::RowMajor> boundary; // Robin and contact
    Eigen::VectorXd rhs, fixed;
};

// No volume operator, and no gauge on an unanchored component. The point
// law may remove its constant mode via a value or reaction derivative.
TraceSystem prepareTraces(const Problem&,std::vector<Simplex>* geometry,const Check&);
} // namespace penta::mp::detail
