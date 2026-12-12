if(PENTA_BUILD_TESTS AND TARGET penta_symbolic_workflow)
  set(_quad_dir "${CMAKE_CURRENT_BINARY_DIR}/exact-quadratic-example")
  file(MAKE_DIRECTORY "${_quad_dir}")
  foreach(_file exact-quadratic-algebra.p aster-quadratic-table.json aster-sheared-quadratic-table.json)
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/examples/algebra-and-identities/exact-quadratic-algebra/${_file}"
      "${_quad_dir}/${_file}" COPYONLY)
  endforeach()
  add_test(NAME exact_quadratic_algebra_example COMMAND "${CMAKE_COMMAND}"
    "-DPENTA_RUN=$<TARGET_FILE:penta-run>"
    "-DEXAMPLE=${_quad_dir}/exact-quadratic-algebra.p"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime/VerifyExactQuadraticExample.cmake")
  set_tests_properties(exact_quadratic_algebra_example PROPERTIES TIMEOUT 130)
endif()

