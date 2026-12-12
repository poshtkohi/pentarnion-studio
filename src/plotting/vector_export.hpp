#pragma once
#include "modules/vector_plot_api.h"
#include <atomic>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <vector>
namespace penta::plotting {
struct VectorCommand {penta_vector_command_v1 data{};std::string text;};
std::vector<unsigned char> renderVector(const std::vector<VectorCommand>&,int width,int height,int dpi,
    std::uint32_t format,const std::string& metadata,const std::filesystem::path& moduleDirectory,
    const std::shared_ptr<std::atomic_bool>& cancellation,
    std::span<const unsigned char> background={});
bool vectorPlotAvailable(const std::filesystem::path& moduleDirectory);
bool vectorPlotSupportsRgb24(const std::filesystem::path& moduleDirectory);
}
