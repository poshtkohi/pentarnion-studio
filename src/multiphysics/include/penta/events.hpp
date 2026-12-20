#pragma once
#include "time.hpp"
#include <functional>
#include <string>

namespace penta::mp {
// Either give a scheduled time (optionally repeated every period) or a
// continuous scalar root function. direction is -1, 0 or 1. Actions run in
// declaration order and may update external model data before reinitialisation.
struct TimeEvent {
    std::string name;
    double time=0,period=0;
    int direction=0;
    std::function<double(double,StateView)> root;
    std::function<void(double)> action;
    bool skipStart=false;
};

struct ScheduledAction { double time; std::size_t index; };
std::vector<ScheduledAction> scheduleEvents(const std::vector<TimeEvent>&,const AdaptiveOptions&);
} // namespace penta::mp
