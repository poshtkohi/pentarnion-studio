    Value trajectoryDesignCall(const Expr& expression, const std::vector<Value>& arguments) {
        const auto span = expression.span;
        requireOutsideIterationObserver(span);
        const auto* options = chaosFields(arguments, 5,
            {"method", "transition_parameters", "observation_parameters"}, span);
        const auto* methodOption = chaosOption(options, "method");
        const auto* method = methodOption ? std::get_if<std::string>(methodOption) : nullptr;
        if (methodOption && (!method || (*method != "discrete" && *method != "rk4")))
            fail("R2663","Use method=\"discrete\" for a map or method=\"rk4\" for an ODE.",span);
        const bool continuous = method && *method == "rk4";
        const auto require = [&](bool condition, const char* message) {
            if (!condition) fail("R2663", message, span);
        };
        const auto array = [&](const Value& value) {
            auto result = numericArray(value, span);
            require(result.components == 1 && !result.logical && result.rows && result.columns &&
                    std::ranges::all_of(result.values, [](double x){ return std::isfinite(x); }),
                    "Trajectory design requires nonempty, finite real arrays.");
            return result;
        };
        const auto vector = [&](const Value& value) {
            auto result = array(value);
            require(result.rows == 1 || result.columns == 1, "Expected a real vector.");
            return std::move(result.values);
        };
        const auto theta = vector(arguments.at(2));
        const auto prior = array(arguments.at(3));
        const auto* group = std::get_if<TupleValue>(&arguments.at(4));
        require(theta.size() <= 12 && prior.rows == theta.size() && prior.columns == theta.size() &&
                group && !(*group)->values.empty() && (*group)->values.size() <= 64,
                "Supply a matching prior covariance and one to 64 trajectory candidates.");

        struct Candidate {
            std::vector<double> initial, grid;
            NumericArray inputs, schedule, noise;
            std::vector<double> sensitivity, mean;
        };
        std::vector<Candidate> candidates;
        std::size_t nodes = 0;
        for (const auto& value : (*group)->values) {
            const auto* fields = recordFields(value);
            require(fields && fields->size() == 5 && fields->contains("initial") &&
                    fields->contains("grid") && fields->contains("inputs") &&
                    fields->contains("schedule") && fields->contains("noise"),
                    "Each candidate needs initial, grid, inputs, schedule and noise.");
            Candidate candidate{vector(fields->at("initial")), vector(fields->at("grid")),
                array(fields->at("inputs")), array(fields->at("schedule")), array(fields->at("noise")), {}, {}};
            const auto steps = candidate.grid.size();
            require(steps >= 2 && steps <= 2049 && candidate.inputs.rows == steps - 1 &&
                    candidate.initial.size() <= 12 && candidate.inputs.columns <= 8 &&
                    candidate.schedule.columns == 2 && candidate.schedule.rows <= 64 &&
                    candidate.noise.rows == candidate.schedule.rows && candidate.noise.columns == candidate.schedule.rows,
                    "Invalid trajectory grid, protocol, observation schedule, or observation covariance dimensions.");
            if (!candidates.empty()) {
                require(candidate.initial.size() == candidates.front().initial.size() &&
                        candidate.inputs.columns == candidates.front().inputs.columns,
                        "All candidates must use the same state and input dimensions.");
            }
            for (std::size_t i = 1; i < steps; ++i) {
                const double step = candidate.grid[i] - candidate.grid[i-1];
                require(std::isfinite(step) && step > 0, "Each candidate grid must be strictly increasing.");
            }
            nodes += steps;
            require(nodes <= 16384, "Trajectory designs may contain at most 16384 grid nodes in total.");
            candidates.push_back(std::move(candidate));
        }

        const auto stateCount = candidates.front().initial.size();
        const auto inputCount = candidates.front().inputs.columns;
        const auto parameterCount = theta.size();
        const auto leading = 1 + stateCount + inputCount + parameterCount;
        std::uint64_t work = 0;
        const auto charge = [&](std::size_t amount) {
            if (amount > options_.maxNativeOperations - work)
                fail("R1005","Trajectory experiment design exceeded its native work allowance.",span);
            chargeNumericWork(amount,span);
            work += amount;
        };
        auto native = derivativeNativeOptions(span);
        native.chargeOperations = charge;
        struct Prepared {
            native_functions::Callback callback;
            std::vector<double> point;
        };
        const auto prepare = [&](const Value& value, const char* key) {
            const auto* function = std::get_if<FunctionValue>(&value);
            require(function && function->definition && function->definition->parameters.size() >= leading,
                    "Use typed native callbacks with time, state, input and parameter arguments.");
            for (std::size_t i = 0; i < leading; ++i)
                require(function->definition->parameters[i].type == Type::Real,
                        "Trajectory callback active arguments must be real scalars.");
            std::map<std::string,Value> bindings;
            if (const auto* fixed = chaosOption(options, key)) bindings.emplace("parameters", *fixed);
            const auto zero = numericResult(std::vector<double>(leading), 1, leading, 1, span);
            auto input = derivativeInput(value, zero, &bindings, span);
            Prepared prepared{native_functions::Callback(*input.definition, native), std::move(input.flat)};
            require(std::ranges::all_of(prepared.callback.outputTypes(),[](Type type){return type == Type::Real;}),
                    "Trajectory callback outputs must be real scalars or a tuple of real scalars.");
            return prepared;
        };

        try {
            auto transition = prepare(arguments[0], "transition_parameters");
            auto observation = prepare(arguments[1], "observation_parameters");
            require(transition.callback.outputCount() == stateCount &&
                    observation.callback.outputCount() >= 1 && observation.callback.outputCount() <= 32,
                    "The transition needs one output per state, and the observation needs one to 32 outputs.");
            const auto outputCount = observation.callback.outputCount();
            native_functions::DerivativeRequest request;
            request.requestedThreads = 1;
            for (std::size_t i = 0; i < stateCount; ++i) request.active.push_back(1+i);
            for (std::size_t j = 0; j < parameterCount; ++j) request.active.push_back(1+stateCount+inputCount+j);
            const auto evaluate = [&](Prepared& model, double time, std::span<const double> input,
                                      const std::vector<double>& augmented) {
                model.point[0] = time;
                std::copy_n(augmented.begin(), stateCount, model.point.begin()+1);
                std::copy(input.begin(), input.end(), model.point.begin()+1+stateCount);
                std::copy(theta.begin(), theta.end(), model.point.begin()+1+stateCount+inputCount);
                const auto result = model.callback.evaluate(context_.gamma(), model.point, request);
                const auto width = result.values.size();
                std::vector<double> propagated(width*(1+parameterCount));
                std::copy(result.values.begin(), result.values.end(), propagated.begin());
                charge(width*parameterCount*(stateCount+1));
                for (std::size_t a = 0; a < width; ++a)
                    for (std::size_t j = 0; j < parameterCount; ++j) {
                        const auto offset = a*result.columns;
                        double derivative = result.jacobian[offset+stateCount+j];
                        for (std::size_t i = 0; i < stateCount; ++i)
                            derivative += result.jacobian[offset+i] * augmented[stateCount+i*parameterCount+j];
                        require(std::isfinite(derivative), "A trajectory sensitivity overflowed.");
                        propagated[width+a*parameterCount+j] = derivative;
                    }
                return propagated;
            };
            const auto shifted = [](const std::vector<double>& base, const std::vector<double>& rate, double step) {
                auto next = base;
                for (std::size_t k = 0; k < next.size(); ++k) next[k] += step*rate[k];
                return next;
            };
            std::vector<inference::bayes::GaussianObservation> designs;
            for (auto& candidate : candidates) {
                const auto count = candidate.grid.size();
                std::vector<std::vector<std::pair<std::size_t,std::size_t>>> scheduled(count);
                for (std::size_t row = 0; row < candidate.schedule.rows; ++row) {
                    const double node = candidate.schedule.values[2*row];
                    const double channel = candidate.schedule.values[2*row+1];
                    require(node >= 1 && node <= static_cast<double>(count) && node == std::floor(node) &&
                            channel >= 1 && channel <= static_cast<double>(outputCount) && channel == std::floor(channel),
                            "Observation schedule rows must contain a valid one-based grid node and channel.");
                    scheduled[static_cast<std::size_t>(node)-1].emplace_back(row,static_cast<std::size_t>(channel)-1);
                }
                candidate.mean.resize(candidate.schedule.rows);
                candidate.sensitivity.resize(candidate.schedule.rows*parameterCount);
                auto augmented = candidate.initial;
                augmented.resize(stateCount*(1+parameterCount));
                for (std::size_t i = 0; i < count; ++i) {
                    charge(1);
                    require(std::ranges::all_of(augmented, [](double x){return std::isfinite(x);}),
                            "A candidate trajectory overflowed.");
                    const auto time = candidate.grid[i];
                    const auto input = std::span<const double>(candidate.inputs.values).subspan(
                        std::min(i,count-2)*inputCount,inputCount);
                    if (!scheduled[i].empty()) {
                        const auto predicted = evaluate(observation,time,input,augmented);
                        for (const auto& [row,channel] : scheduled[i]) {
                            candidate.mean[row] = predicted[channel];
                            std::copy_n(predicted.begin()+outputCount+channel*parameterCount, parameterCount,
                                candidate.sensitivity.begin()+row*parameterCount);
                        }
                    }
                    if (i+1 == count) break;
                    const auto k1 = evaluate(transition,time,input,augmented);
                    if (!continuous) {
                        augmented = k1;
                        continue;
                    }
                    const double step = candidate.grid[i+1]-time;
                    const double mid = time+step/2;
                    const auto k2 = evaluate(transition,mid,input,shifted(augmented,k1,step/2));
                    const auto k3 = evaluate(transition,mid,input,shifted(augmented,k2,step/2));
                    const auto k4 = evaluate(transition,candidate.grid[i+1],input,shifted(augmented,k3,step));
                    for (std::size_t k = 0; k < augmented.size(); ++k)
                        augmented[k] += step*(k1[k]+2*k2[k]+2*k3[k]+k4[k])/6;
                }
                designs.push_back({candidate.sensitivity,candidate.noise.values,candidate.schedule.rows});
            }
            inference::bayes::GaussianControl control;
            control.maximumWork = options_.maxNativeOperations - work;
            control.cancelled = [this]{return options_.cancellation && options_.cancellation->load(std::memory_order_relaxed);};
            control.charge = charge;
            const auto result = inference::bayes::gaussianDesign(prior.values,parameterCount,designs,control);
            const auto& best = candidates.at(result.bestIndex-1);
            return makeRecord({{"information_gain",numericResult(result.information,candidates.size(),1,1,span)},
                {"best_index",I(result.bestIndex)},{"native_operations",I(work)},{"best_schedule",numericResult(best.schedule.values,best.schedule.rows,2,1,span)},
                {"best_mean",numericResult(best.mean,best.mean.size(),1,1,span)},
                {"best_sensitivity",numericResult(best.sensitivity,best.schedule.rows,parameterCount,1,span)},
                {"method",std::string(continuous?"rk4_local_gaussian_design":"discrete_local_gaussian_design")}},span);
        } catch (const inference::bayes::Error& error) {
            using Kind = inference::bayes::ErrorKind;
            fail(error.kind == Kind::Resource ? "R1005" : error.kind == Kind::Cancelled ? "R1006" : "R2663", error.what(), span);
        }
    }
