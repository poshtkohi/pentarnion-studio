struct MlBinding {
    enum class Role { Input, Parameter, Constant };
    std::string name, slot;
    Role role = Role::Input;
    language::MlTensorSchema descriptor;
    std::vector<std::size_t> prototype;
    MlTensorValue constant;
};
using MlTensorMap = std::map<std::string,MlTensorValue>;
struct MlOptimizer {
    std::uint32_t kind = PENTA_ML_SGD;
    double rate = .01, beta1 = .9, beta2 = .999, epsilon = 1e-8, momentum = 0;
};
struct MlSlot {
    std::uint64_t step = 0;
    MlTensorValue first, second;
};
using MlSlots = std::map<std::string,MlSlot>;
struct MlTrainingState {
    MlOptimizer optimizer;
    MlSlots slots;
    std::uint64_t steps=0, epoch=0, cursor=0, seed=0, batch=0, samples=0;
    bool shuffle=true;
    std::string loss, dataset;
};
struct MlModelData {
    FunctionValue forward;
    std::vector<MlBinding> bindings;
    MlTensorMap parameters;
    penta_ml_device_v1 device{};
    std::string architecture;
    std::string context;
    std::optional<MlTrainingState> trained;
    std::shared_ptr<const language::ValueSchema> schema;
};
using MlModelValue=std::shared_ptr<const MlModelData>;
