% Sensor readings, active groups and ordered keys
% A key prototype is an integer or a string. Map values also have a prototype.

record gains = keyed("dict", "", 0.0);
gains = keyed_put(gains, "east", 1.5);
gains = keyed_put(gains, "west", 2.0);
record adjusted = keyed_put(gains, "east", 1.75);
assert(keyed_get(gains, "east") == 1.5);
assert(keyed_get(adjusted, "east") == 1.75);
adjusted = keyed_remove(adjusted, "west");
assert(!keyed_contains(adjusted, "west"));
display("Adjusted east gain:", keyed_get(adjusted, "east"));

% A sorted map supports closed key ranges for timestamped acquisition data.
record trace_index = keyed("sorted_map", 0, 0.0);
trace_index = keyed_put(trace_index, 20, 2.4);
trace_index = keyed_put(trace_index, 5, 1.2);
trace_index = keyed_put(trace_index, 10, 1.8);
record range_keys = keyed_range(trace_index, 6, 20);
assert(seq_size(range_keys) == 2);
assert(seq_get(range_keys, 1) == 10 && seq_get(range_keys, 2) == 20);
record all_keys = keyed_keys(trace_index);
assert(seq_get(all_keys, 1) == 5);

% A multimap keeps repeated entries under the same probe name.
record replicates = keyed("multimap", "", 0.0);
replicates = keyed_put(replicates, "east", 12.5);
replicates = keyed_put(replicates, "east", 12.75);
assert(keyed_count(replicates, "east") == 2);
record east_readings = keyed_values(replicates, "east");
assert(seq_get(east_readings, 1) == 12.5 && seq_get(east_readings, 2) == 12.75);

record planned = keyed("set", "");
planned = keyed_add(planned, "east");
planned = keyed_add(planned, "west");
record present = keyed("sorted_set", "");
present = keyed_add(present, "east");
present = keyed_add(present, "north");
record ready = set_combine(planned, present, "intersection");
record missing = set_combine(planned, present, "difference");
assert(ready.size == 1 && keyed_contains(ready, "east"));
assert(missing.size == 1 && keyed_contains(missing, "west"));
assert(set_combine(planned, present, "union").size == 3);

% A multiset also tracks multiplicity for each distinct key.
record arrivals = keyed("multiset", "");
arrivals = keyed_add(arrivals, "east");
arrivals = keyed_add(arrivals, "east");
arrivals = keyed_add(arrivals, "west");
assert(arrivals.size == 2 && keyed_count(arrivals, "east") == 2);
display("Keyed collection checks passed.");
