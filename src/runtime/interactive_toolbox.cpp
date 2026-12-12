#include "interactive_toolbox.hpp"
#include "lazy_module.hpp"
#include "module_inventory.hpp"
#include <cstring>
#include <stdexcept>

namespace penta {
bool validInteractiveToolboxApi(const penta_interactive_controls_animation_api_v1* api) noexcept
{
    return api && api->struct_size >= sizeof(*api) &&
           api->abi_version == PENTA_INTERACTIVE_CONTROLS_ANIMATION_ABI_V1 &&
           api->module_name && std::strcmp(api->module_name, interactiveToolboxName) == 0 &&
           api->snap_slider && api->frame_duration;
}

bool interactiveToolboxAvailable(const std::filesystem::path& directory)
{
    for (const auto& info : runtime::moduleInventory(directory))
        if (info.name == interactiveToolboxName)
            return info.available && (!info.loaded ||
                info.abi == PENTA_INTERACTIVE_CONTROLS_ANIMATION_ABI_V1);
    return false;
}

const penta_interactive_controls_animation_api_v1&
requireInteractiveToolbox(const std::filesystem::path& directory)
{
    using runtime::detail::NativeModuleRegistry;
    using runtime::detail::nativeModulePath;
    const auto path = nativeModulePath(directory, "penta_interactive_controls_animation");
    try {
        if (!std::filesystem::is_regular_file(path))
            throw std::runtime_error("The provider library is missing.");
        return NativeModuleRegistry<penta_interactive_controls_animation_api_v1>::get(
            path, interactiveToolboxQuery, PENTA_INTERACTIVE_CONTROLS_ANIMATION_ABI_V1,
            validInteractiveToolboxApi);
    } catch (const std::exception& error) {
        throw std::runtime_error(std::string("Interactive Controls and Animation requires its ABI 1 module. ")
            + error.what() + " Build with PENTA_BUILD_INTERACTIVE_CONTROLS_ANIMATION=ON "
            "and place the compatible provider in the Studio modules directory.");
    }
}

double interactiveSnap(double value, double minimum, double maximum, double step,
                       const std::filesystem::path& directory)
{
    double snapped = 0;
    if (requireInteractiveToolbox(directory).snap_slider(value, minimum, maximum, step, &snapped))
        throw std::runtime_error("A slider needs finite ordered bounds and a positive finite step.");
    return snapped;
}

double interactiveFrameDuration(std::uint64_t frames, double fps, const std::filesystem::path& directory)
{
    double seconds = 0;
    if (requireInteractiveToolbox(directory).frame_duration(frames, fps, &seconds))
        throw std::runtime_error("Movie frame rate must be finite and between 1 and 60 fps.");
    return seconds;
}
}
