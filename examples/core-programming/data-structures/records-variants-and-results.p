% Model configuration and checked outcome values
% Keep the old record when a replacement should preserve its own state.

record config_schema = struct_schema("SolverConfig", options(step=0.0, max_steps=0));
record initial_config = struct_new(config_schema, options(step=0.05, max_steps=40));
record fine_config = struct_set(initial_config, options(step=0.025));
assert(initial_config.value.step == 0.05);
assert(fine_config.value.step == 0.025 && fine_config.value.max_steps == 40);
display("Refined model step:", fine_config.value.step);

record stage_schema = enum_schema("JobStage", options(queued=0, running=0, complete=0));
record stage = enum_value(stage_schema, "running");
assert(enum_label(stage) == "running");

% Different modes have different checked payload types.
record output_schema = variant_schema("Output", options(sample=0.0, message=""));
record measured = variant_new(output_schema, "sample", 1.25);
record notice = variant_new(output_schema, "message", "measurement unavailable");
assert(variant_tag(measured) == "sample");
assert(variant_get(measured, "sample") == 1.25);
assert(variant_get(notice, "message") == "measurement unavailable");

% The prototype records the expected type even when the estimate is missing.
record no_estimate = option_none(0.0);
record measured_estimate = option_some(1.25);
assert(!option_has(no_estimate));
assert(option_has(measured_estimate) && option_get(measured_estimate) == 1.25);

% These two results share the same real success and string error types.
record best_fit = result_ok(1.25, "");
record failed_fit = result_error(0.0, "iteration budget reached");
assert(result_is_ok(best_fit) && result_get(best_fit) == 1.25);
assert(!result_is_ok(failed_fit));
assert(result_get_error(failed_fit) == "iteration budget reached");
display("Reported explanation:", result_get_error(failed_fit));
display("Named type and result checks passed.");
