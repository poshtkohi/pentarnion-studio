#ifndef PENTA_INTERACTIVE_CONTROLS_ANIMATION_API_H
#define PENTA_INTERACTIVE_CONTROLS_ANIMATION_API_H

#include "numeric_api.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PENTA_INTERACTIVE_CONTROLS_ANIMATION_ABI_V1 0x00010000u

typedef struct penta_interactive_controls_animation_api_v1 {
    uint32_t struct_size;
    uint32_t abi_version;
    const char* module_name;
    /* Return zero for a valid request. All scalar values use Studio's binary64 ABI. */
    int (*snap_slider)(double value, double minimum, double maximum, double step,
                       double* snapped);
    int (*frame_duration)(uint64_t frame_count, double fps, double* seconds);
} penta_interactive_controls_animation_api_v1;

PENTA_NUMERIC_EXPORT const penta_interactive_controls_animation_api_v1*
penta_interactive_controls_animation_query_v1(uint32_t requested_abi);

#ifdef __cplusplus
}
#endif
#endif
