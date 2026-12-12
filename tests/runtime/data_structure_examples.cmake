cmake_minimum_required(VERSION 3.24)

if(NOT DEFINED RUNNER OR NOT DEFINED SOURCE_ROOT OR NOT DEFINED TEST_ROOT)
  message(FATAL_ERROR "Supply RUNNER, SOURCE_ROOT and TEST_ROOT for the data structure checks.")
endif()
set(example_dir "${SOURCE_ROOT}/examples/core-programming/data-structures")
file(MAKE_DIRECTORY "${TEST_ROOT}")

function(run_script filename diagnostic)
  execute_process(COMMAND "${RUNNER}" "${filename}"
    WORKING_DIRECTORY "${TEST_ROOT}" TIMEOUT 20
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE details)
  if(diagnostic STREQUAL "")
    if(NOT status STREQUAL "0")
      message(FATAL_ERROR "${filename} failed (${status})\n${output}\n${details}")
    endif()
  elseif(NOT status STREQUAL "1" OR NOT details MATCHES "error ${diagnostic}:")
    message(FATAL_ERROR "${filename} did not report ${diagnostic} (${status})\n${output}\n${details}")
  endif()
endfunction()

foreach(topic IN ITEMS sequences-and-buffers keyed-collections records-variants-and-results
    tables-and-hierarchies scientific-indexes)
  file(READ "${example_dir}/${topic}.p" script)
  file(READ "${example_dir}/${topic}.pw" worksheet)
  string(JSON worksheet_code GET "${worksheet}" cells 1 source)
  string(REPLACE "\r\n" "\n" script "${script}")
  if(NOT worksheet_code STREQUAL script)
    message(FATAL_ERROR "${topic} differs between its script and worksheet.")
  endif()
  run_script("${example_dir}/${topic}.p" "")
  if(WITH_WORKSHEETS)
    run_script("${example_dir}/${topic}.pw" "")
  endif()
endforeach()

function(check_source name diagnostic source)
  set(filename "${TEST_ROOT}/${name}.p")
  file(WRITE "${filename}" "${source}\n")
  run_script("${filename}" "${diagnostic}")
endfunction()

check_source(typed-prototype E2790 [=[
record work = sequence("queue", 0);
work = seq_push(work, "wrong type");
]=])
check_source(fixed-size-insert R2790 [=[
record samples = sequence("array", 0.0, 2);
samples = seq_push(samples, 1.0);
]=])
check_source(empty-option R2790 [=[
record estimate = option_none(0.0);
display(option_get(estimate));
]=])
check_source(typed-collection-parameter "" [=[
function integer list_total(record values=sequence("list",0)) {
    integer total=0;
    for (entry=1:seq_size(values)) {total=total+seq_get(values,entry);}
    return total;
}
record samples=sequence("list",0);
samples=seq_push(samples,4);
samples=seq_push(samples,6);
assert(list_total(samples)==10);
assert(list_total()==0);
]=])
check_source(foreign-tag R2790 [=[
record source_schema = variant_schema("Reading", options(value=0.0, description=""));
record sample = variant_new(source_schema, "value", 2.0);
display(variant_get(sample, "description"));
]=])
check_source(cyclic-tree R2821 [=[
record hierarchy = tree_create([0; 1; 2]);
hierarchy = tree_set_parent(hierarchy, 2, 3);
]=])
check_source(incompatible-column-sizes R2821 [=[
record xs = table_column("real", [1; 2]);
record labels = table_column("string", ("a", "b", "c"));
record combined = table_create(options(x=xs, label=labels));
]=])
check_source(incompatible-query-dimension R2821 [=[
record points = spatial_index([0,0; 2,3]);
record hits = spatial_query(points, [0,0,0], 1);
]=])
check_source(permuted-avl-mutations "" [=[
% Use two full modular permutations of a prime-sized set.
parlimits(options(operations=10000000));
record values = keyed("sorted_map", 0, 0);
integer key = 29;
for (turn = 1:257) {
    values = keyed_put(values, key, 4*key + 3);
    key = key + 73;
    if (key >= 257) { key = key - 257; }
}
assert(values.size == 257);
record sorted = keyed_keys(values);
for (index = 1:257) {
    assert(seq_get(sorted, index) == index - 1);
    assert(keyed_get(values, index - 1) == 4*(index - 1) + 3);
}

record snapshot = values;
key = 31;
for (turn = 1:129) {
    values = keyed_remove(values, key);
    assert(!keyed_contains(values, key));
    assert(keyed_contains(snapshot, key));
    key = key + 101;
    if (key >= 257) { key = key - 257; }
}
assert(values.size == 128 && snapshot.size == 257);
record survivors = keyed_range(values, 0, 256);
assert(seq_size(survivors) == 128);
integer previous = -1;
for (index = 1:128) {
    integer current = seq_get(survivors, index);
    assert(current > previous);
    assert(keyed_get(values, current) == 4*current + 3);
    previous = current;
}
]=])
check_source(priority-ties-across-pages "" [=[
parlimits(options(operations=10000000));
record jobs = sequence("priority_queue", 0, 192);
integer priority = 1;
for (id = 1:180) {
    jobs = seq_push(jobs, id, priority);
    priority = priority + 1;
    if (priority == 4) { priority = 1; }
}
record original = jobs;
for (lane = 1:3) {
    for (expected = lane:3:180) {
        assert(seq_peek(jobs) == expected);
        jobs = seq_pop(jobs);
    }
}
assert(seq_size(jobs) == 0);
assert(seq_size(original) == 180 && seq_peek(original) == 1);
]=])
check_source(persistent-structures "" [=[
parlimits(options(operations=10000000));
record pending = sequence("queue", 0, 160);
for (sample_id = 1:144) {
    pending = seq_push(pending, 9*sample_id);
}
record labels = trie_create();
labels = trie_insert(labels, "café");
record ids = table_column("integer", (9007199254740993, -5));
record results = table_create(options(identifier=ids));
record exact = keyed("sorted_map", 0, 0);
for (sample_id = 1:144) {
    exact = keyed_put(exact, sample_id, 11*sample_id);
}
save("structure-snapshots.pws", "pending", "labels", "results", "exact");
pending = seq_pop(pending);
pending = seq_set(pending, 129, 0);
labels = trie_remove(labels, "café");
results = table_set(results, "identifier", 1, 0);
exact = keyed_remove(exact, 128);
load("structure-snapshots.pws", "pending", "labels", "results", "exact");
assert(seq_peek(pending) == 9 && seq_size(pending) == 144);
assert(seq_get(pending, 128) == 1152 && seq_get(pending, 129) == 1161);
assert(trie_contains(labels, "café"));
record restored = table_get(results, "identifier", 1);
assert(restored.integer_value == 9007199254740993);
assert(exact.size == 144 && keyed_get(exact, 128) == 1408);
]=])
