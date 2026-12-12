#pragma once

#include <cstddef>
#include <functional>
#include <span>
#include <stdexcept>
#include <vector>

namespace penta::fem {
struct VolumeCellMesh {
    std::vector<double> tetrahedra;
    std::vector<double> parent;
    std::vector<double> cellVolume;
    std::size_t work = 0;
};

class VolumeCellError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

VolumeCellMesh tetrahedralizeCells(std::span<const double> vertices, std::span<const double> cells,
                                  std::size_t cellWidth, const std::function<void(std::size_t)>& charge);
}
