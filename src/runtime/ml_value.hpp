#pragma once

#include "language/frontend.hpp"
#include "modules/ml_api.h"
#include <atomic>
#include <memory>

namespace penta::runtime::detail {
inline constexpr std::size_t mlProcessBytes=256u*1024u*1024u;
inline std::atomic_size_t mlLiveBytes{0};

struct MlRetained {
    std::size_t bytes=0;
    ~MlRetained() { mlLiveBytes.fetch_sub(bytes,std::memory_order_relaxed); }
};

struct MlTensorData {
    const penta_ml_api_v1* api=nullptr;
    penta_ml_tensor_desc_v1 native{};
    std::vector<std::size_t> shape;
    std::shared_ptr<const language::ValueSchema> schema;
    double gamma=1;
    // Destroy the provider handle before returning its storage reservation.
    std::shared_ptr<const MlRetained> retained;
    std::shared_ptr<penta_ml_tensor_v1> value;
    const language::MlTensorSchema& type() const { return *schema->ml; }
};

using MlTensorValue=std::shared_ptr<const MlTensorData>;
}
