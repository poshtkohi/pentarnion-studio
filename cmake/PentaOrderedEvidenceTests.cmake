if(PENTA_BUILD_TESTS)
  add_executable(penta_ordered_evidence_tests tests/runtime/ordered_evidence_tests.cpp)
  target_link_libraries(penta_ordered_evidence_tests PRIVATE penta_runtime penta_warnings nlohmann_json::nlohmann_json)
  add_dependencies(penta_tests penta_ordered_evidence_tests)
  add_dependencies(penta_ordered_evidence_tests penta_science)
  add_test(NAME ordered_evidence_core COMMAND penta_ordered_evidence_tests
    "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/modules" "${CMAKE_CURRENT_BINARY_DIR}/no-lean-fixture" core)
  if(TARGET penta_lean_toolbox)
    add_dependencies(penta_ordered_evidence_tests penta_lean_toolbox)
    add_test(NAME ordered_evidence_bundled_lean COMMAND penta_ordered_evidence_tests
      "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/modules" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/tools/lean" lean)
    set_tests_properties(ordered_evidence_bundled_lean PROPERTIES TIMEOUT 600)
    if(WIN32)
      set(_penta_lean_binary "lean.exe")
    else()
      set(_penta_lean_binary "lean")
    endif()
    add_test(NAME ordered_lean_proof_fixtures COMMAND "${CMAKE_COMMAND}"
      "-DLEAN=${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/tools/lean/bin/${_penta_lean_binary}"
      "-DLEAN_IMPORTS=${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/tools/lean/proof/lib/lean"
      "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/proof-fixture-output"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/lean/RunProofFixtures.cmake")
    set_tests_properties(ordered_lean_proof_fixtures PROPERTIES TIMEOUT 600)
  endif()
  if(TARGET penta_ml_toolbox)
    set(_tree_example_work "${CMAKE_CURRENT_BINARY_DIR}/ml-tree-example")
    file(MAKE_DIRECTORY "${_tree_example_work}")
    configure_file(examples/machine-learning/ml-expression-tree-ranker/ordered-identity-ranker.p
      "${_tree_example_work}/ordered-identity-ranker.p" COPYONLY)
    add_test(NAME ml_tree_example COMMAND penta-run "${_tree_example_work}/ordered-identity-ranker.p")
  endif()
endif()

