cmake_minimum_required(VERSION 3.24)

foreach(required IN ITEMS RUNNER CHECKER PACKAGE_DIR EXTENSION_LIBRARY TEST_ROOT)
  if(NOT DEFINED ${required})
    message(FATAL_ERROR "Supply ${required} for the native extension acceptance checks.")
  endif()
endforeach()

file(MAKE_DIRECTORY "${TEST_ROOT}/check-only" "${TEST_ROOT}/run")
set(manifest "ordered-fields.pnx.json")
set(source "ordered-fields.p")
set(expected "RHS, Jacobian and column-major batch verified")
foreach(directory IN ITEMS check-only run)
  foreach(file IN ITEMS "${manifest}" "${source}")
    file(COPY_FILE "${PACKAGE_DIR}/${file}" "${TEST_ROOT}/${directory}/${file}" ONLY_IF_DIFFERENT)
  endforeach()
endforeach()

function(expect_success tool input directory pattern)
  execute_process(COMMAND "${tool}" "${directory}/${input}" WORKING_DIRECTORY "${directory}"
    TIMEOUT 45 RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE details)
  if(NOT status STREQUAL "0" OR (pattern AND NOT output MATCHES "${pattern}"))
    message(FATAL_ERROR "${tool} failed while checking ${input} (${status})\n${output}\n${details}")
  endif()
endfunction()

function(expect_rejected tool input directory pattern)
  execute_process(COMMAND "${tool}" "${directory}/${input}" WORKING_DIRECTORY "${directory}"
    TIMEOUT 15 RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE details)
  if(status STREQUAL "0" OR NOT "${output}\n${details}" MATCHES "${pattern}")
    message(FATAL_ERROR "Expected a ${pattern} diagnostic for ${input} (${status})\n${output}\n${details}")
  endif()
endfunction()

set(check_dir "${TEST_ROOT}/check-only")
set(run_dir "${TEST_ROOT}/run")
expect_success("${CHECKER}" "${source}" "${check_dir}" "")
expect_rejected("${RUNNER}" "${source}" "${check_dir}" "[Ll]ibrary|[Bb]inary")
file(COPY "${EXTENSION_LIBRARY}" DESTINATION "${run_dir}")
expect_success("${RUNNER}" "${source}" "${run_dir}" "${expected}")

file(WRITE "${check_dir}/bad-argument.p" [=[
use_algebra("A_gamma", gamma=0.6);
import extension "./ordered-fields.pnx.json" as fields;
pentarnion bad = fields.rhs("p", i, j, 0.0);
]=])
expect_rejected("${CHECKER}" "bad-argument.p" "${check_dir}" "[Aa]rgument|[Tt]ype")

file(READ "${PACKAGE_DIR}/${manifest}" manifest_text)
if(WIN32)
  set(platform "windows")
else()
  set(platform "linux")
endif()
string(JSON strict_manifest SET "${manifest_text}" sha256 "{}")
string(JSON bad_manifest SET "${strict_manifest}" sha256 "${platform}"
  "\"0000000000000000000000000000000000000000000000000000000000000000\"")
file(SHA256 "${EXTENSION_LIBRARY}" actual_hash)
string(JSON pinned_manifest SET "${strict_manifest}" sha256 "${platform}" "\"${actual_hash}\"")
file(WRITE "${run_dir}/wrong-hash.pnx.json" "${bad_manifest}\n")
file(WRITE "${run_dir}/pinned.pnx.json" "${pinned_manifest}\n")
file(READ "${PACKAGE_DIR}/${source}" example_source)
string(REPLACE "./${manifest}" "./wrong-hash.pnx.json" untrusted_source "${example_source}")
string(REPLACE "./${manifest}" "./pinned.pnx.json" pinned_source "${example_source}")
file(WRITE "${run_dir}/wrong-hash.p" "${untrusted_source}")
file(WRITE "${run_dir}/pinned.p" "${pinned_source}")
expect_rejected("${RUNNER}" "wrong-hash.p" "${run_dir}" "[Hh]ash|SHA-256")
expect_success("${RUNNER}" "pinned.p" "${run_dir}" "${expected}")

string(JSON restricted_manifest SET "${manifest_text}" gamma minimum "0.8")
file(WRITE "${run_dir}/restricted.pnx.json" "${restricted_manifest}\n")
string(REPLACE "./${manifest}" "./restricted.pnx.json" restricted_source "${example_source}")
file(WRITE "${run_dir}/restricted.p" "${restricted_source}")
expect_rejected("${RUNNER}" "restricted.p" "${run_dir}" "[Gg]amma")

if(WITH_WORKSHEETS)
  file(WRITE "${run_dir}/extension-session.pw" [=[{
    "format": "PentarnionStudioWorksheet",
    "version": 1,
    "id": "native-extension-session",
    "language": "0.2",
    "settings": {"algebra": "A_gamma_v1", "gamma": 0.6},
    "cells": [
      {"id": "import-fields", "kind": "code", "source": "import extension \"./ordered-fields.pnx.json\" as fields;"},
      {"id": "verify-field", "kind": "code", "source": "pentarnion value = fields.rhs(i,1+i,j,0.0);\nassert(norm2(value-((1+i)*i+j*(i*i))) < 1e-24);\ndisplay(\"Worksheet extension namespace retained\");"}
    ]
  }]=])
  expect_success("${RUNNER}" "extension-session.pw" "${run_dir}" "Worksheet extension namespace retained")
endif()

if(DEFINED FAILURE_LIBRARY)
  get_filename_component(failure_filename "${FAILURE_LIBRARY}" NAME)
  file(COPY "${FAILURE_LIBRARY}" DESTINATION "${run_dir}")
  file(WRITE "${run_dir}/failures.pnx.json" "{
    \"format\":\"PentarnionNativeExtension\",\"version\":1,
    \"id\":\"org.pentarnion.tests.failures\",\"release\":\"1.0.0\",
    \"library\":{\"${platform}\":\"${failure_filename}\"},\"algebra\":\"A_gamma_v1\",
    \"timeout_ms\":1000,
    \"functions\":[
      {\"name\":\"crash\",\"parameters\":[],\"returns\":[{\"name\":\"value\",\"type\":\"real\"}]},
      {\"name\":\"bad_shape\",\"parameters\":[],\"returns\":[{\"name\":\"value\",\"type\":\"real\"}]},
      {\"name\":\"slow\",\"parameters\":[],\"returns\":[{\"name\":\"value\",\"type\":\"real\"}]}
    ]}")
  foreach(case IN ITEMS crash bad_shape slow)
    file(WRITE "${run_dir}/${case}.p" "import extension \"./failures.pnx.json\" as fixture;\ndisplay(fixture.${case}());\n")
  endforeach()
  expect_rejected("${RUNNER}" "crash.p" "${run_dir}" "[Cc]rash|[Ww]orker|[Pp]rocess")
  expect_rejected("${RUNNER}" "bad_shape.p" "${run_dir}" "[Oo]utput|[Ss]hape")
  expect_rejected("${RUNNER}" "slow.p" "${run_dir}" "[Tt]ime.?out|[Tt]imed out|[Dd]eadline")
endif()
