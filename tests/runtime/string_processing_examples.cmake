cmake_minimum_required(VERSION 3.24)
foreach(required IN ITEMS RUNNER CHECKER SOURCE_ROOT TEST_ROOT)
  if(NOT DEFINED ${required})
    message(FATAL_ERROR "Supply ${required} for the string processing checks.")
  endif()
endforeach()

file(MAKE_DIRECTORY "${TEST_ROOT}")
set(example_dir "${SOURCE_ROOT}/examples/core-programming/string-processing")
function(run_case file)
  execute_process(COMMAND "${RUNNER}" "${file}"
    WORKING_DIRECTORY "${TEST_ROOT}" TIMEOUT 20
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE details)
  if(NOT status STREQUAL "0")
    message(FATAL_ERROR "Run failed for ${file} (${status})\n${output}\n${details}")
  endif()
endfunction()

foreach(name IN ITEMS text-processing regex-tokenizer)
  file(COPY_FILE "${example_dir}/${name}.p" "${TEST_ROOT}/${name}.p" ONLY_IF_DIFFERENT)
  run_case("${TEST_ROOT}/${name}.p")
endforeach()

file(WRITE "${TEST_ROOT}/string-regressions.p" [=[
assert(text.casefold("Straße") == "strasse");
assert(text.normalize(text.concat("e", text.from_codepoint(769))) == "é");
assert(text.from_codepoints(text.codepoints("β😀")) == "β😀");
assert(text.find("éβé", "é", 2) == 3);
assert(text.find("éβé", "z") == 0);
assert(text.copy("x😀z", 2, 2) == "😀");
assert(text.replace("aaaa", "aa", "b", 1) == "baa");
assert(text.replace("aaaa", "aa", "b", 0) == "aaaa");
record parts = text.split("a,,b", ",");
assert(seq_size(parts) == 3 && seq_get(parts,2) == "");
assert(text.join(parts, "/") == "a//b");
assert(seq_size(text.split("😀β","")) == 2);
assert(text.parse_integer("-9223372036854775808") == -9223372036854775808);
assert(text.parse_integer("ff",16) == 255);
assert(text.parse_real(text.format_real(0.1)) == 0.1);

assert(regex.is_match("aβc", "\\p{L}+"));
assert(regex.matches("σ","Σ","i"));
assert(!regex.matches("x2", "[0-9]+"));
assert(regex.matches("a+b", regex.escape("a+b")));
assert(regex.replace("x 24 y 35", "([0-9]+)", "<$1>", "", 1) == "x <24> y 35");
assert(regex.replace("abc","a","$$$0") == "$abc");
record split_parts = regex.split("alpha, beta; gamma", "[,;][ ]*");
assert(seq_size(split_parts) == 3 && seq_get(split_parts,3) == "gamma");
record locations = regex.find_all("αβ", "(?=.)");
assert(seq_size(locations) == 2);
record first = seq_get(locations,1);
record second = seq_get(locations,2);
assert(first.start == 1 && first.end == 0);
assert(second.start == 2 && second.end == 1);

boolean checked = false;
try { text.parse_integer("9223372036854775808"); } catch (error issue) { checked = issue.code == "R2872"; }
assert(checked);
checked = false;
try { text.from_bytes(bytes_from_hex("ff")); } catch (error issue) { checked = issue.code == "R2872"; }
assert(checked);
checked = false;
try { regex.is_match("test", "("); } catch (error issue) { checked = issue.code == "R2873"; }
assert(checked);
]=])
run_case("${TEST_ROOT}/string-regressions.p")

file(WRITE "${TEST_ROOT}/legacy-text-identifiers.p" "integer text=3; integer regex=4;\n")
foreach(version IN ITEMS 0.1 0.2)
  execute_process(COMMAND "${CHECKER}" --language-version "${version}" "${TEST_ROOT}/legacy-text-identifiers.p"
    WORKING_DIRECTORY "${TEST_ROOT}" TIMEOUT 10
    RESULT_VARIABLE status ERROR_VARIABLE details)
  if(NOT status STREQUAL "0")
    message(FATAL_ERROR "Legacy identifier regression in language ${version}\n${details}")
  endif()
endforeach()

if(WITH_WORKSHEETS)
  file(COPY_FILE "${SOURCE_ROOT}/tests/runtime/fixtures/string-processing-session.pw"
    "${TEST_ROOT}/string-processing-session.pw" ONLY_IF_DIFFERENT)
  run_case("${TEST_ROOT}/string-processing-session.pw")
endif()
