#pragma once

#include "modules/interactive_controls_animation_api.h"
#include <filesystem>

namespace penta {
inline constexpr char interactiveToolboxName[] = "interactive_controls_animation";
inline constexpr char interactiveToolboxQuery[] = "penta_interactive_controls_animation_query_v1";

bool validInteractiveToolboxApi(const penta_interactive_controls_animation_api_v1* api) noexcept;
// Discovery is inert. An ABI can be checked once the provider has been loaded.
bool interactiveToolboxAvailable(const std::filesystem::path& directory = {});
const penta_interactive_controls_animation_api_v1&
requireInteractiveToolbox(const std::filesystem::path& directory = {});
double interactiveSnap(double value, double minimum, double maximum, double step,
                       const std::filesystem::path& directory = {});
double interactiveFrameDuration(std::uint64_t frames, double fps,
                                const std::filesystem::path& directory = {});
}
