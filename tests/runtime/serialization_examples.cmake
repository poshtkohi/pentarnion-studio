
cmake_minimum_required(VERSION 3.24)
foreach(required IN ITEMS RUNNER CHECKER SOURCE_ROOT TEST_ROOT)
  if(NOT DEFINED ${required})
    message(FATAL_ERROR "Supply ${required} for the serialization checks.")
  endif()
endforeach()
file(MAKE_DIRECTORY "${TEST_ROOT}")
set(example_dir "${SOURCE_ROOT}/examples/core-programming/serialization")

function(run_case file)
  execute_process(COMMAND "${RUNNER}" "${file}"
    WORKING_DIRECTORY "${TEST_ROOT}" TIMEOUT 25
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE details)
  if(NOT status STREQUAL "0")
    message(FATAL_ERROR "Run failed for ${file} (${status})\n${output}\n${details}")
  endif()
endfunction()

foreach(name IN ITEMS records-and-arrays class-checkpoint)
  file(COPY_FILE "${example_dir}/${name}.p" "${TEST_ROOT}/${name}.p" ONLY_IF_DIFFERENT)
  run_case("${TEST_ROOT}/${name}.p")
endforeach()

set(model [=[
class Calibration {
    private real offset;
    constructor(real value) : offset(value) {}
    public real correct(real raw) { return raw + this.offset; }
}
]=])
file(WRITE "${TEST_ROOT}/write-class.p" "${model}\n" [=[
path output = fs.project_root().join("restorable");
fs.create_directory(output);
Calibration corrector = Calibration(0.125);
serialize.save_json(output.join("calibration.json"), corrector, true);
serialize.save_binary(output.join("calibration.pbin"), corrector, true);
]=])
run_case("${TEST_ROOT}/write-class.p")

file(WRITE "${TEST_ROOT}/read-class.p" "${model}\n" [=[
path output = fs.project_root().join("restorable");
Calibration prototype = Calibration(0.0);
Calibration state1 = serialize.load_json(output.join("calibration.json"), prototype);
Calibration state2 = serialize.load_binary(output.join("calibration.pbin"), prototype);
assert(state1.correct(12.0) == 12.125);
assert(state2.correct(12.0) == 12.125 && prototype.correct(12.0) == 12.0);
class OtherCalibration {
    private real offset;
    constructor(real value) : offset(value) {}
}
boolean rejected = false;
try {
    serialize.load_binary(output.join("calibration.pbin"), OtherCalibration(0.0));
} catch (error problem) {
    rejected = problem.code == "R2890";
}
assert(rejected);

record archive = serialize.to_binary(17);
record bad_version = seq_set(archive, 9, 2);
rejected = false;
try {
    serialize.from_binary(bad_version, 0);
} catch (error problem) {
    rejected = problem.code == "R2890";
}
assert(rejected);
integer crc_byte = seq_get(archive,21);
integer changed_byte = 0;
if (crc_byte < 255) { changed_byte = crc_byte + 1; }
record bad_checksum = seq_set(archive, 21, changed_byte);
rejected = false;
try {
    serialize.from_binary(bad_checksum, 0);
} catch (error problem) {
    rejected = problem.code == "R2890";
}
assert(rejected);
assert(serialize.from_binary(archive, 0) == 17);

rejected = false;
try {
    serialize.save_json(output.join("calibration.json"), Calibration(99.0));
} catch (error problem) {
    rejected = problem.code == "R2890";
}
assert(rejected);
Calibration still_valid = serialize.load_json(output.join("calibration.json"), prototype);
assert(still_valid.correct(12.0) == 12.125);

record items = sequence("list", 0);
items = seq_push(items, 9007199254740993);
items = seq_push(items, -9);
record loaded = serialize.from_json(serialize.to_json(items), sequence("list",0));
assert(seq_size(loaded) == 2 && seq_get(loaded,1) == 9007199254740993);
]=])
run_case("${TEST_ROOT}/read-class.p")

if(WITH_WORKSHEETS)
  file(COPY_FILE "${SOURCE_ROOT}/tests/runtime/fixtures/serialization-session.pw"
    "${TEST_ROOT}/serialization-session.pw" ONLY_IF_DIFFERENT)
  run_case("${TEST_ROOT}/serialization-session.pw")
endif()
