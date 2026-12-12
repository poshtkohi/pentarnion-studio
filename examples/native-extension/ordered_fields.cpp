#include "ordered_fields.hpp"
#include "penta_native_extension.hpp"

#include <algorithm>
#include <span>

namespace {

using ordered_fields::Algebra;
using ordered_fields::Pentarnion;
namespace sdk = penta::extension;

Pentarnion readPentarnion(std::span<const double> coordinates) {
    Pentarnion value{};
    std::copy_n(coordinates.begin(), value.size(), value.begin());
    return value;
}

struct Parameters {
    explicit Parameters(const PentaNativeCall& call)
        : a(readPentarnion(sdk::input(call.inputs[1], PENTA_NATIVE_PENTARNION))),
          b(readPentarnion(sdk::input(call.inputs[2], PENTA_NATIVE_PENTARNION))),
          eta(sdk::input(call.inputs[3], PENTA_NATIVE_REAL).front()) {}

    Pentarnion a;
    Pentarnion b;
    double eta;
};

void writeRhs(PentaNativeOutput& result, const Algebra& algebra, const Parameters& parameters, const Pentarnion& p) {
    const auto field = algebra.rhs(p, parameters.a, parameters.b, parameters.eta);
    auto out = sdk::output(result, PENTA_NATIVE_PENTARNION, 1, 1);
    std::copy(field.begin(), field.end(), out.begin());
}

void writeJacobian(PentaNativeOutput& result, const Algebra& algebra, const Parameters& parameters, const Pentarnion& p) {
    auto out = sdk::output(result, PENTA_NATIVE_REAL_MATRIX, 5, 5);
    for (std::size_t column = 0; column < 5; ++column) {
        Pentarnion basis{};
        basis[column] = 1.0;
        const auto entry = algebra.direction(p, basis, parameters.a, parameters.b, parameters.eta);
        std::copy(entry.begin(), entry.end(), out.subspan(5 * column, 5).begin());
    }
}

std::int32_t rhs(PentaNativeCall* request) {
    return sdk::invoke(request, 4, 1, [](PentaNativeCall& call) {
        const Algebra algebra(call.gamma);
        const Parameters parameters(call);
        const auto p = readPentarnion(sdk::input(call.inputs[0], PENTA_NATIVE_PENTARNION));
        writeRhs(call.outputs[0], algebra, parameters, p);
    });
}

std::int32_t jacobian(PentaNativeCall* request) {
    return sdk::invoke(request, 4, 1, [](PentaNativeCall& call) {
        const Algebra algebra(call.gamma);
        const Parameters parameters(call);
        const auto p = readPentarnion(sdk::input(call.inputs[0], PENTA_NATIVE_PENTARNION));
        writeJacobian(call.outputs[0], algebra, parameters, p);
    });
}

std::int32_t batch(PentaNativeCall* request) {
    return sdk::invoke(request, 4, 1, [](PentaNativeCall& call) {
        const Algebra algebra(call.gamma);
        const Parameters parameters(call);
        const auto& states = call.inputs[0];
        const auto coordinates = sdk::input(states, PENTA_NATIVE_PENTARNION_MATRIX);
        auto out = sdk::output(call.outputs[0], PENTA_NATIVE_PENTARNION_MATRIX, states.rows, states.columns);
        for (std::size_t offset = 0; offset < coordinates.size(); offset += 5) {
            const auto p = readPentarnion(coordinates.subspan(offset, 5));
            const auto field = algebra.rhs(p, parameters.a, parameters.b, parameters.eta);
            std::copy(field.begin(), field.end(), out.subspan(offset, 5).begin());
        }
    });
}

std::int32_t valueAndJacobian(PentaNativeCall* request) {
    return sdk::invoke(request, 4, 2, [](PentaNativeCall& call) {
        const Algebra algebra(call.gamma);
        const Parameters parameters(call);
        const auto p = readPentarnion(sdk::input(call.inputs[0], PENTA_NATIVE_PENTARNION));
        writeRhs(call.outputs[0], algebra, parameters, p);
        writeJacobian(call.outputs[1], algebra, parameters, p);
    });
}

const PentaNativeExport exports[] = {
    {"rhs", 4, 1, rhs},
    {"jacobian", 4, 1, jacobian},
    {"batch", 4, 1, batch},
    {"value_and_jacobian", 4, 2, valueAndJacobian}
};

const PentaNativeModule module{
    sizeof(PentaNativeModule), PENTA_NATIVE_EXTENSION_ABI_V1,
    "org.pentarnion.examples.ordered_fields", "1.0.0", 4, exports
};

} // namespace

extern "C" PENTA_NATIVE_EXTENSION_EXPORT const PentaNativeModule*
penta_native_extension_query_v1(std::uint32_t requested_abi) {
    return requested_abi == PENTA_NATIVE_EXTENSION_ABI_V1 ? &module : nullptr;
}
