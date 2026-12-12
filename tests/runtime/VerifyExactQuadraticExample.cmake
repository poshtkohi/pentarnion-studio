if(NOT IS_ABSOLUTE "${PENTA_RUN}" OR NOT IS_ABSOLUTE "${EXAMPLE}")
  message(FATAL_ERROR "Supply absolute runner and example paths.")
endif()
execute_process(COMMAND "${PENTA_RUN}" "${EXAMPLE}"
  OUTPUT_VARIABLE result ERROR_VARIABLE diagnostic RESULT_VARIABLE status TIMEOUT 100)
message(STATUS "${result}")
if(NOT status STREQUAL "0")
  message(FATAL_ERROR "The quadratic algebra example failed (${status}).\n${diagnostic}")
endif()
foreach(fragment
    "Exact ordered basis pairs matching the independent canonical law 25 of 25"
    "Exact associator zero check disproved"
    "Within tolerance (field/Jacobian 1e-12 and trajectory 1e-8) 1")
  string(FIND "${result}" "${fragment}" begin)
  if(begin LESS 0)
    message(FATAL_ERROR "Missing expected example output: ${fragment}")
  endif()
endforeach()

