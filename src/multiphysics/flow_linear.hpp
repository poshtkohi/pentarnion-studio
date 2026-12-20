#pragma once
#include "mechanics_internal.hpp"

namespace penta::mp::flow_detail {
// Pressure rows last. The leading block may include scalar fields coupled
// to velocity. Like solveBlock, this takes ownership of the matrix scaling.
solid_detail::Vector solveFlowBlock(solid_detail::Matrix& tangent,
    const solid_detail::Vector& rhs,const solid_detail::Vector& pressureMass,
    const SolidStudy& settings,std::size_t& iterations,const Check& check);
} // namespace penta::mp::flow_detail
