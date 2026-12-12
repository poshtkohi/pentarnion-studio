# Replay development or final bundle proofs with the pinned external checker.
#
# Supply the path to the actual Lean executable and its combined import path.
# In a staged runtime, use its private proof/lib/lean as LEAN_IMPORTS.
cmake_minimum_required(VERSION 3.24)

if(NOT IS_ABSOLUTE "${LEAN}" OR NOT EXISTS "${LEAN}" OR NOT DEFINED LEAN_IMPORTS)
  message(FATAL_ERROR "Pass the absolute bundled Lean binary and LEAN_IMPORTS.")
endif()
if(NOT IS_ABSOLUTE "${OUTPUT_DIR}")
  message(FATAL_ERROR "Pass a writable, absolute OUTPUT_DIR for fixture artifacts.")
endif()
if(NOT DEFINED MAX_SECONDS)
  set(MAX_SECONDS 240)
endif()

file(MAKE_DIRECTORY "${OUTPUT_DIR}")
if(WIN32)
  set(_list_separator ";")
else()
  set(_list_separator ":")
endif()
set(_lean_path "${OUTPUT_DIR}${_list_separator}${LEAN_IMPORTS}")

function(run_proof source)
  if(source STREQUAL "Golden.lean")
    set(_emit -o "${OUTPUT_DIR}/Golden.olean")
  else()
    set(_emit "")
  endif()
  execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env "LEAN_PATH=${_lean_path}"
      "${LEAN}" "--root=${CMAKE_CURRENT_LIST_DIR}" ${_emit}
      "${CMAKE_CURRENT_LIST_DIR}/${source}"
    WORKING_DIRECTORY "${OUTPUT_DIR}"
    TIMEOUT "${MAX_SECONDS}"
    RESULT_VARIABLE _result
    OUTPUT_VARIABLE _stdout
    ERROR_VARIABLE _stderr
  )
  set(PROOF_STATUS "${_result}" PARENT_SCOPE)
  set(PROOF_OUTPUT "${_stdout}${_stderr}" PARENT_SCOPE)
endfunction()

run_proof(Golden.lean)
string(REGEX MATCHALL "PENTA_LEAN_AUDIT_OK_V1 axioms=" _audit_markers "${PROOF_OUTPUT}")
list(LENGTH _audit_markers _audits)
if(NOT PROOF_STATUS STREQUAL "0" OR NOT _audits EQUAL 6)
  message(FATAL_ERROR "Golden proof replay failed (${PROOF_STATUS})\n${PROOF_OUTPUT}")
endif()
message(STATUS "Verified six golden propositions, including both exact residuals.")

function(require_rejection source diagnostic)
  run_proof("${source}")
  if(NOT PROOF_STATUS MATCHES "^[1-9][0-9]*$" OR
     NOT PROOF_OUTPUT MATCHES "${diagnostic}" OR
     PROOF_OUTPUT MATCHES "PENTA_LEAN_AUDIT_OK_V1")
    message(FATAL_ERROR "Expected trusted rejection for ${source} (${PROOF_STATUS})\n${PROOF_OUTPUT}")
  endif()
  message(STATUS "Rejected ${source}")
endfunction()

require_rejection(WrongTarget.lean "type differs")
require_rejection(WrongBracketing.lean "type differs")
require_rejection(ExtraHypothesis.lean "type differs")
require_rejection(Placeholder.lean "unapproved axiom sorryAx")
require_rejection(CustomAxiom.lean "unapproved axiom trustedByNobody")
require_rejection(CompilerTrust.lean "unapproved axiom")
require_rejection(ZeroWitness.lean "Tactic .decide. (failed for|proved that the) proposition")
require_rejection(AlteredResidual.lean "Tactic .decide. (failed for|proved that the) proposition")
require_rejection(MissingCoverage.lean "Type mismatch")
require_rejection(RepeatedVariable.lean "Tactic .decide. (failed for|proved that the) proposition")

