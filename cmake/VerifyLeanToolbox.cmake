cmake_minimum_required(VERSION 3.24)

# Also run by the default target so a partially deleted staged image fails.
if(NOT EXISTS "${LEAN_BUNDLE}/penta-lean.json")
  message(FATAL_ERROR "The Lean bundle has no staging manifest.")
endif()
file(READ "${LEAN_BUNDLE}/penta-lean.json" _lean_manifest_json)
foreach(_key IN ITEMS format platform version toolchain_revision support_version lean_path file_count)
  string(JSON _verify_${_key} GET "${_lean_manifest_json}" "${_key}")
endforeach()
if(NOT _verify_format STREQUAL "Pentarnion Lean private runtime v1" OR
    NOT _verify_lean_path STREQUAL "proof/lib/lean" OR
    NOT _verify_support_version STREQUAL "1")
  message(FATAL_ERROR "The Lean bundle manifest has an unsupported format.")
endif()
set(_verify_lean_name "lean")
if(_verify_platform STREQUAL "Windows")
  set(_verify_lean_name "lean.exe")
endif()
set(_verify_lean "${LEAN_BUNDLE}/bin/${_verify_lean_name}")
foreach(_required IN ITEMS
    "${_verify_lean}"
    "${LEAN_BUNDLE}/lib/lean/Init.olean"
    "${LEAN_BUNDLE}/lib/lean/Lean.olean"
    "${LEAN_BUNDLE}/notices/lean/LICENSE"
    "${LEAN_BUNDLE}/notices/mathlib/LICENSE"
    "${LEAN_BUNDLE}/notices/mathlib/lake-manifest.json"
    "${LEAN_BUNDLE}/proof/source/PentarnionProof.lean"
    "${LEAN_BUNDLE}/proof/lib/lean/PentarnionProof.olean"
    "${LEAN_BUNDLE}/proof/lib/lean/Mathlib/LinearAlgebra/Multilinear/Basis.olean")
  if(NOT EXISTS "${_required}")
    message(FATAL_ERROR "The Lean bundle is incomplete: ${_required}")
  endif()
endforeach()
file(GLOB_RECURSE _verify_files LIST_DIRECTORIES FALSE RELATIVE "${LEAN_BUNDLE}" "${LEAN_BUNDLE}/*")
list(REMOVE_ITEM _verify_files "penta-lean.json")
list(LENGTH _verify_files _verify_actual_count)
if(NOT _verify_actual_count EQUAL _verify_file_count)
  message(FATAL_ERROR "The staged Lean file inventory size has changed.")
endif()
if(_verify_platform STREQUAL "Windows")
  # Only the bundle and the operating-system DLL directory participate in the
  # smoke. Developer tools and globally installed Lean cannot fill its gaps.
  set(ENV{PATH} "${LEAN_BUNDLE}/bin;$ENV{SystemRoot}/System32")
else()
  unset(ENV{LD_LIBRARY_PATH})
  unset(ENV{LD_PRELOAD})
endif()
set(_verify_env "${CMAKE_COMMAND}" -E env --unset=LEAN_SYSROOT --unset=LEAN_SRC_PATH
  "LEAN_PATH=${LEAN_BUNDLE}/proof/lib/lean")
execute_process(COMMAND ${_verify_env} "${_verify_lean}" --version
  TIMEOUT 15 RESULT_VARIABLE _verify_status OUTPUT_VARIABLE _verify_version_text ERROR_VARIABLE _verify_error
  OUTPUT_STRIP_TRAILING_WHITESPACE)
string(FIND "${_verify_version_text}" "version ${_verify_version}," _verify_version_match)
string(FIND "${_verify_version_text}" "commit ${_verify_toolchain_revision}," _verify_commit_match)
if(NOT _verify_status STREQUAL "0" OR _verify_version_match LESS 0 OR _verify_commit_match LESS 0)
  message(FATAL_ERROR "The staged Lean version check failed: ${_verify_version_text} ${_verify_error}")
endif()
execute_process(COMMAND ${_verify_env} "${_verify_lean}" --print-prefix
  TIMEOUT 15 RESULT_VARIABLE _verify_status OUTPUT_VARIABLE _verify_prefix ERROR_VARIABLE _verify_error
  OUTPUT_STRIP_TRAILING_WHITESPACE)
file(REAL_PATH "${_verify_prefix}" _verify_prefix)
file(REAL_PATH "${LEAN_BUNDLE}" _verify_root)
if(_verify_platform STREQUAL "Windows")
  string(TOLOWER "${_verify_prefix}" _verify_prefix)
  string(TOLOWER "${_verify_root}" _verify_root)
endif()
if(NOT _verify_status STREQUAL "0" OR NOT _verify_prefix STREQUAL _verify_root)
  message(FATAL_ERROR "Lean resolved outside the staged sysroot: ${_verify_prefix} ${_verify_error}")
endif()
execute_process(COMMAND ${_verify_env} "${_verify_lean}" "${LEAN_SMOKE}"
  TIMEOUT 35 RESULT_VARIABLE _verify_status OUTPUT_VARIABLE _verify_log ERROR_VARIABLE _verify_error)
if(NOT _verify_status STREQUAL "0")
  message(FATAL_ERROR "The staged Lean/Mathlib import proof failed: ${_verify_log} ${_verify_error}")
endif()
message(STATUS "${_verify_version_text}; offline Mathlib and PentarnionProof replay passed")

