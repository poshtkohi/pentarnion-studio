#pragma once
#include "penta/convergence.hpp"
#include "penta/refinement.hpp"
#include "penta/estimation.hpp"
#include <stdexcept>
namespace penta::mp::mesh_detail {
void validate(const SpatialOptions&,const SystemStudy&);
Component nextComponent(const Component&,const Refinement&,const Check&);
std::vector<double> energy(const SpatialIndicators&,const SpatialOptions&);
std::vector<std::size_t> mark(const std::vector<double>&,const SpatialOptions&);
std::string budgetStatus(const std::length_error&);
}
