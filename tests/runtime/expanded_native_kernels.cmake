cmake_minimum_required(VERSION 3.24)

file(MAKE_DIRECTORY "${WORK}")
file(COPY_FILE "${SOURCE_ROOT}/examples/core-programming/native-kernels/native-kernels.p" "${WORK}/kernel.p" ONLY_IF_DIFFERENT)

function(run tool file diagnostic)
  execute_process(COMMAND "${tool}" "${WORK}/${file}" WORKING_DIRECTORY "${WORK}"
    TIMEOUT 90 RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE errors)
  if(diagnostic)
    if(NOT status STREQUAL "1" OR NOT errors MATCHES "${diagnostic}")
      message(FATAL_ERROR "Expected ${diagnostic} from ${file} (${status})\n${output}\n${errors}")
    endif()
  elseif(NOT status STREQUAL "0")
    message(FATAL_ERROR "Unexpected failure in ${file} (${status})\n${output}\n${errors}")
  endif()
endfunction()

run("${CHECKER}" kernel.p "")
run("${RUNNER}" kernel.p "")

file(WRITE "${WORK}/rejected.p" [=[
native function real show_plot(real value) {plot([0,value]); return value;}
]=])
run("${CHECKER}" rejected.p E1960)

file(WRITE "${WORK}/rejected-sequence-elements.p" [=[
native function real nested_sequence(real value) {
    record inner = sequence("array", value, 16384);
    record outer = sequence("array", inner, 16384);
    return seq_size(outer)*1.0;
}
native function real matrix_sequence(matrix value) {
    record values = sequence("array", value, 16384);
    return seq_size(values)*1.0;
}
]=])
run("${CHECKER}" rejected-sequence-elements.p "Native sequence elements must be")

file(WRITE "${WORK}/interpreted-sequence-elements.p" [=[
record inner = sequence("array", 2.5, 3);
record outer = sequence("array", inner, 2);
record values = sequence("array", [1,2], 2);
record restored = seq_get(outer,1);
matrix result = seq_get(values,2);
assert(seq_get(restored,2)==2.5 && result(2)==2);
]=])
run("${RUNNER}" interpreted-sequence-elements.p "")

file(WRITE "${WORK}/sequence-memory.p" [=[
native function real collect_copies(pentarnion value) {
    record original = sequence("array", value, 16384);
    record a = original;
    record b = original;
    record c = original;
    record d = original;
    record e = original;
    record f = original;
    record g = original;
    return 1.0*(seq_size(a)+seq_size(b)+seq_size(c)+seq_size(d)+seq_size(e)+seq_size(f)+seq_size(g));
}
display(collect_copies(1+i));
]=])
run("${CHECKER}" sequence-memory.p "")
run("${RUNNER}" sequence-memory.p "Native sequences exceeded the 16 MiB allocation budget")

file(WRITE "${WORK}/out-of-bounds.p" [=[
native function real bad_index(matrix data, real unused) {
    integer position = numel(data) + 1;
    return data(position);
}
display(bad_index([1,2],0.0));
]=])
run("${RUNNER}" out-of-bounds.p "one-based bounds")
