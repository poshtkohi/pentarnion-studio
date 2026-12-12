cmake_minimum_required(VERSION 3.24)
foreach(required IN ITEMS RUNNER CHECKER SOURCE_ROOT TEST_ROOT)
  if(NOT DEFINED ${required})
    message(FATAL_ERROR "Supply ${required} for the exception and filesystem checks.")
  endif()
endforeach()

file(MAKE_DIRECTORY "${TEST_ROOT}")
set(core_examples "${SOURCE_ROOT}/examples/core-programming")
function(run_case file)
  get_filename_component(working_directory "${file}" DIRECTORY)
  execute_process(COMMAND "${RUNNER}" "${file}"
    WORKING_DIRECTORY "${working_directory}" TIMEOUT 25
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE details)
  if(NOT status STREQUAL "0")
    message(FATAL_ERROR "Run failed for ${file} (${status})\n${output}\n${details}")
  endif()
endfunction()

function(run_example project source)
  set(example_dir "${core_examples}/${project}")
  set(run_dir "${TEST_ROOT}/${project}")
  file(READ "${example_dir}/project.pprj" manifest)
  string(JSON source_count LENGTH "${manifest}" sources)
  if(NOT source_count EQUAL 1)
    message(FATAL_ERROR "${project} must be an independent single-source example project.")
  endif()
  string(JSON project_source GET "${manifest}" sources 0)
  if(NOT project_source STREQUAL source)
    message(FATAL_ERROR "Expected ${source} in ${project}/project.pprj.")
  endif()
  file(MAKE_DIRECTORY "${run_dir}")
  file(COPY_FILE "${example_dir}/${project_source}" "${run_dir}/${project_source}" ONLY_IF_DIFFERENT)
  file(COPY_FILE "${example_dir}/project.pprj" "${run_dir}/project.pprj" ONLY_IF_DIFFERENT)
  run_case("${run_dir}/${project_source}")
endfunction()

run_example(exception-handling exceptions.p)
run_example(file-and-folder-operations files-and-folders.p)
set(files_results "${TEST_ROOT}/file-and-folder-operations/results/file-and-folder-example")
if(EXISTS "${TEST_ROOT}/exception-handling/results" OR
   NOT EXISTS "${files_results}/summary.txt" OR NOT EXISTS "${files_results}/samples.bin")
  message(FATAL_ERROR "The filesystem example must write its results in its own project directory.")
endif()

file(WRITE "${TEST_ROOT}/recover.p" [=[
boolean protected = false;
try {
    fs.read_text("results/file-and-folder-example/missing-input.txt");
} catch (error cause) {
    protected = cause.code == "R2871";
    assert(cause.line > 0 && cause.column > 0);
}
assert(protected);

path base = fs.project_root().join("results", "filesystem-tests");
path folder = base.join("source", "nested");
fs.create_directory(folder);
path original = folder.join("data-é.txt");
fs.write_text(original, "original", true);
assert(original.name() == "data-é.txt");
assert(original.stem() == "data-é" && original.extension() == ".txt");
assert(base.is_absolute());
assert(fs.canonical(original).is_absolute());

path copied = base.join("copied");
fs.remove(copied, true);
boolean rejected = false;
try {
    fs.copy(base.join("source"), copied);
} catch (error cause) {
    rejected = cause.code == "R2871";
}
assert(rejected && !fs.exists(copied));

fs.copy(base.join("source"), copied, true);
assert(seq_size(fs.list(copied, true)) == 2);
assert(fs.read_text(copied.join("nested", "data-é.txt")) == "original");
rejected = false;
try {
    fs.remove(copied);
} catch (error cause) {
    rejected = cause.code == "R2871";
}
assert(rejected && fs.is_directory(copied));
fs.remove(copied, true);
assert(!fs.exists(copied));
assert(fs.is_file(original));

rejected = false;
try {
    fs.write_text(original, "replacement");
} catch (error cause) {
    rejected = cause.code == "R2871";
}
assert(rejected && fs.read_text(original) == "original");

function integer choose_value() {
    try {
        return 3;
    } catch (error cause) {
        return 7;
    }
}
assert(choose_value() == 3);

integer seen = 0;
for (step_index=1:3) {
    try {
        if (step_index==1) { continue; }
        seen = seen + 1;
        if (step_index==2) { break; }
    } catch (error cause) {
        seen = -100;
    }
}
assert(seen == 1);
]=])
run_case("${TEST_ROOT}/recover.p")

function(reject name source)
  set(file "${TEST_ROOT}/${name}.p")
  file(WRITE "${file}" "${source}\n")
  execute_process(COMMAND "${CHECKER}" "${file}"
    WORKING_DIRECTORY "${TEST_ROOT}" TIMEOUT 10
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE details)
  if(NOT status STREQUAL "1" OR NOT details MATCHES "error E[0-9]+:")
    message(FATAL_ERROR "Missing checked failure for ${name} (${status})\n${output}\n${details}")
  endif()
endfunction()
reject(bare-rethrow "throw;")
reject(non-error "throw 7;")
reject(handler-scope "try { throw error(\"Example\", \"message\"); } catch (error local) {} display(local);")
reject(bad-path "path report = \"report.txt\";")
reject(bad-bytes "fs.write_bytes(\"file.bin\", \"not a byte buffer\");")

if(WITH_WORKSHEETS)
  file(COPY_FILE "${SOURCE_ROOT}/tests/runtime/fixtures/error-and-files-session.pw"
    "${TEST_ROOT}/error-and-files-session.pw" ONLY_IF_DIFFERENT)
  run_case("${TEST_ROOT}/error-and-files-session.pw")
endif()
