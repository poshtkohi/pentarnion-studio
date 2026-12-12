#include "runtime/interactive_toolbox.hpp"
#include "runtime/interpreter.hpp"
#include "runtime/module_inventory.hpp"
#include <algorithm>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

namespace {
void check(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

auto toolboxInfo(const std::filesystem::path& directory = {})
{
    const auto inventory = penta::runtime::moduleInventory(directory);
    const auto toolbox = std::find_if(inventory.begin(), inventory.end(), [](const auto& item) {
        return item.name == penta::interactiveToolboxName;
    });
    check(toolbox != inventory.end(), "Toolbox is missing from the module catalogue.");
    return *toolbox;
}

template<class Action>
void rejects(Action action, const char* message)
{
    try {
        action();
    } catch (const std::runtime_error&) {
        return;
    }
    throw std::runtime_error(message);
}
}

int main(int argc, char** argv)
{
    try {
        check(argc == 4, "Expected enabled flag and two isolated search paths.");
        const bool built = std::string(argv[1]) == "ON";
        const auto initial = toolboxInfo();
        check(initial.available == built && !initial.loaded, "Unexpected initial catalogue status.");
        check(penta::interactiveToolboxAvailable() == built && !toolboxInfo().loaded,
              "Inert capability check loaded a provider.");
        const auto missing = std::filesystem::absolute(argv[3]);
        check(!penta::interactiveToolboxAvailable(missing), "An absent provider appeared available.");
        rejects([&] { penta::requireInteractiveToolbox(missing); }, "Missing provider was accepted.");
        const auto hasCapability = [](const std::filesystem::path& directory, bool available) {
            penta::runtime::ExecutionOptions execution;
            execution.numericModuleDirectory=directory;
            execution.uiGuiHost=true;
            const auto checked=penta::runtime::execute(available
                ? "record caps=uicapabilities(); assert(caps.trajectory_movies && caps.player);"
                : "record caps=uicapabilities(); assert(!caps.trajectory_movies && !caps.player);",
                {},execution);
            return checked.ok();
        };
        check(hasCapability({},built), "Unexpected trajectory capability for the desktop host.");
        check(hasCapability(missing,false), "A missing module advertised trajectory playback.");
        const auto bad = std::filesystem::absolute(argv[2]);
        check(toolboxInfo(bad).available && !toolboxInfo(bad).loaded, "Bad ABI fixture is missing.");
        rejects([&] { penta::requireInteractiveToolbox(bad); }, "Incompatible ABI was accepted.");
        rejects([&] { penta::runtime::loadModule(penta::interactiveToolboxName, bad); },
                "Explicit load accepted an incompatible ABI.");
        check(!toolboxInfo(bad).loaded, "ABI rejection retained the incompatible library.");
        if (built) {
            check(penta::interactiveSnap(0.75, 0, 2, 0.5) == 1, "Exact ties must choose the higher step.");
            check(penta::interactiveSnap(1.875, 0, 2, 1.75) == 2, "An off-grid maximum is selectable.");
            check(penta::interactiveSnap(-3, 0, 2, 1) == 0, "A user edit must land within its bounds.");
            check(toolboxInfo().loaded, "First use did not load the provider.");
            check(penta::runtime::loadModule(penta::interactiveToolboxName).abi ==
                    PENTA_INTERACTIVE_CONTROLS_ANIMATION_ABI_V1, "Module loader reported incorrect ABI.");
            check(penta::interactiveFrameDuration(24, 12) == 2, "Incorrect duration for 24 captured frames.");
            rejects([] { penta::interactiveSnap(0, 0, 1, 0); }, "A zero slider step was accepted.");
            rejects([] { penta::interactiveFrameDuration(24, std::numeric_limits<double>::infinity()); },
                    "A nonfinite frame rate was accepted.");
        } else {
            rejects([] { penta::requireInteractiveToolbox(); }, "Disabled toolbox loads a provider.");
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
