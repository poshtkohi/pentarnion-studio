#pragma once

#include "lazy_module.hpp"
#include "modules/ml_api.h"

namespace penta::runtime::detail {
inline std::filesystem::path mlModulePath(std::filesystem::path directory={}) {
    if(directory.empty())directory=nativeModuleDirectory();
    return nativeModulePath(directory/"ml","penta_ml");
}

inline bool validMlApi(const penta_ml_api_v1* api) noexcept {
    return api&&api->struct_size>=sizeof(penta_ml_api_v1)&&api->abi_version==PENTA_ML_ABI_V1&&
        (api->capabilities&PENTA_ML_CAP_TENSORS)&&api->backend&&api->devices&&api->create&&api->describe&&
        api->copy_to_host&&api->transfer&&api->execute&&api->sync&&api->release;
}

inline const penta_ml_api_v1& mlModule(const std::filesystem::path& directory={}) {
    const auto path=mlModulePath(directory);
    static std::mutex mutex;
    static std::filesystem::path installed;
    static const penta_ml_api_v1* loaded=nullptr;
    std::lock_guard guard(mutex);
    if(loaded) {
        std::error_code error;
        if(path==installed||std::filesystem::equivalent(path,installed,error))return *loaded;
        throw std::runtime_error("One ML provider is allowed per Studio process. Restart Studio to switch provider profiles.");
    }
    std::error_code error;
    if(!std::filesystem::is_regular_file(path,error))
        throw std::runtime_error("The optional ML toolbox is unavailable. Install the CPU or CUDA ML profile.");
    const auto& api=NativeModuleRegistry<penta_ml_api_v1>::get(path,"penta_ml_query_v1",PENTA_ML_ABI_V1,validMlApi);
    if(!validMlApi(&api))throw std::runtime_error("The optional ML provider has an incompatible tensor API.");
    installed=path;
    loaded=&api;
    return api;
}
}
