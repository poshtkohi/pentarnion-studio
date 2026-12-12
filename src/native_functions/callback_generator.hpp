#pragma once
#include "native_function.hpp"
#include "ode/native_internal.hpp"
namespace penta::native_functions::detail {
enum class NativeKernelKind { Function, Callback, ThirdCallback };

ode::detail::Generated generateFunction(const language::FunctionDefinition&);
ode::detail::Generated generateCallback(const language::FunctionDefinition&);
ode::detail::Generated generateThirdCallback(const language::FunctionDefinition&);
std::string projectCallbackSlot(const language::FunctionDefinition&, NativeKernelKind);

// Resolve one bundled entry, reusing the loaded module within this evaluation.
std::pair<std::shared_ptr<ode::detail::Model>, bool> loadDocumentKernel(
    const language::FunctionDefinition&, NativeKernelKind, const ode::detail::Generated&, const Options&);
}
