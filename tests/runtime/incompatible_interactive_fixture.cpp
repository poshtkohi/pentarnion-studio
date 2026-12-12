#include "modules/interactive_controls_animation_api.h"

const penta_interactive_controls_animation_api_v1*
penta_interactive_controls_animation_query_v1(uint32_t)
{
    static const penta_interactive_controls_animation_api_v1 bad{
        sizeof(bad), PENTA_INTERACTIVE_CONTROLS_ANIMATION_ABI_V1 + 1,
        "interactive_controls_animation", nullptr, nullptr
    };
    return &bad;
}
