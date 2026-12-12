if(PENTA_BUILD_TESTS AND TARGET penta_symbolic_workflow)
  add_executable(penta_exact_quadratic_import_language_tests tests/runtime/exact_quadratic_import_language_tests.cpp)
  target_link_libraries(penta_exact_quadratic_import_language_tests PRIVATE penta_runtime penta_warnings nlohmann_json::nlohmann_json)
  add_dependencies(penta_tests penta_exact_quadratic_import_language_tests)
  add_test(NAME exact_quadratic_import_language COMMAND penta_exact_quadratic_import_language_tests
    "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/modules"
    "${CMAKE_CURRENT_SOURCE_DIR}/examples/algebra-and-identities/exact-quadratic-algebra/aster-quadratic-table.json")
endif()

