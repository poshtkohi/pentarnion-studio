#include "penta_native_extension.h"

#include <chrono>
#include <cstdlib>
#include <thread>

namespace {

int32_t crash(PentaNativeCall*) { std::abort(); }

int32_t badShape(PentaNativeCall* call) {
    // Exercise the worker's ABI validation without writing outside the output buffer.
    call->outputs[0].rows = 2;
    call->outputs[0].columns = 1;
    call->outputs[0].count = 2;
    return 0;
}

int32_t slow(PentaNativeCall*) {
    std::this_thread::sleep_for(std::chrono::seconds(8));
    return 0;
}

const PentaNativeExport exports[] = {
    {"crash", 0, 1, crash}, {"bad_shape", 0, 1, badShape}, {"slow", 0, 1, slow}
};
const PentaNativeModule module{
    sizeof(PentaNativeModule), PENTA_NATIVE_EXTENSION_ABI_V1,
    "org.pentarnion.tests.failures", "1.0.0", 3, exports
};

} // namespace

extern "C" PENTA_NATIVE_EXTENSION_EXPORT const PentaNativeModule*
penta_native_extension_query_v1(uint32_t requested_abi) {
    return requested_abi == PENTA_NATIVE_EXTENSION_ABI_V1 ? &module : nullptr;
}
