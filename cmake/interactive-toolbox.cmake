option(PENTA_BUILD_INTERACTIVE_CONTROLS_ANIMATION "Build the optional Interactive Controls and Animation toolbox" ON)
target_sources(penta_runtime PRIVATE src/runtime/interactive_toolbox.cpp)
if(PENTA_BUILD_INTERACTIVE_CONTROLS_ANIMATION)
  add_library(penta_interactive_controls_animation MODULE src/modules/interactive_controls_animation_module.cpp)
  target_compile_definitions(penta_interactive_controls_animation PRIVATE PENTA_NUMERIC_MODULE_BUILD)
  target_link_libraries(penta_interactive_controls_animation PRIVATE penta_warnings)
  set_target_properties(penta_interactive_controls_animation PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/modules"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/modules")
  if(WIN32)
    set_target_properties(penta_interactive_controls_animation PROPERTIES PREFIX "")
  endif()
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    install(TARGETS penta_interactive_controls_animation LIBRARY DESTINATION bin/modules)
  endif()
  add_dependencies(penta_runtime penta_interactive_controls_animation)
endif()

if(PENTA_BUILD_TESTS)
  add_executable(penta_interactive_toolbox_tests tests/runtime/interactive_toolbox_tests.cpp)
  target_link_libraries(penta_interactive_toolbox_tests PRIVATE penta_runtime penta_warnings)
  add_library(penta_incompatible_interactive_fixture MODULE tests/runtime/incompatible_interactive_fixture.cpp)
  target_include_directories(penta_incompatible_interactive_fixture PRIVATE src)
  target_compile_definitions(penta_incompatible_interactive_fixture PRIVATE PENTA_NUMERIC_MODULE_BUILD)
  set_target_properties(penta_incompatible_interactive_fixture PROPERTIES
    OUTPUT_NAME penta_interactive_controls_animation
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/test-fixtures/interactive-incompatible"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/test-fixtures/interactive-incompatible")
  if(WIN32)
    set_target_properties(penta_incompatible_interactive_fixture PROPERTIES PREFIX "")
  endif()
  add_dependencies(penta_interactive_toolbox_tests penta_incompatible_interactive_fixture)
  add_executable(penta_interactive_controls_tests tests/runtime/interactive_controls_tests.cpp)
  target_link_libraries(penta_interactive_controls_tests PRIVATE penta_runtime penta_warnings)
  add_test(NAME interactive_controls_runtime COMMAND penta_interactive_controls_tests)
  add_test(NAME interactive_toolbox_module COMMAND penta_interactive_toolbox_tests
    "${PENTA_BUILD_INTERACTIVE_CONTROLS_ANIMATION}"
    "${CMAKE_BINARY_DIR}/test-fixtures/interactive-incompatible"
    "${CMAKE_BINARY_DIR}/test-fixtures/interactive-missing")
  if(PENTA_BUILD_INTERACTIVE_CONTROLS_ANIMATION AND PENTA_BUILD_WORKSHEETS)
    add_test(NAME interactive_toolbox_examples
      COMMAND "${CMAKE_COMMAND}"
        "-DRUNNER=$<TARGET_FILE:penta-run>"
        "-DSOURCE_ROOT=${CMAKE_SOURCE_DIR}"
        "-DTEST_ROOT=${CMAKE_BINARY_DIR}/test-examples/interactive-controls-animation"
        -P "${CMAKE_SOURCE_DIR}/tests/runtime/interactive_toolbox_examples.cmake")
  endif()
  if(PENTA_BUILD_INTERACTIVE_CONTROLS_ANIMATION)
    add_executable(penta_interactive_movie_decode tests/interactive_movie_decode.cpp)
    target_link_libraries(penta_interactive_movie_decode PRIVATE penta_warnings)
    add_test(NAME interactive_toolbox_movie
      COMMAND "${CMAKE_COMMAND}"
        "-DRUNNER=$<TARGET_FILE:penta-run>"
        "-DDECODER=$<TARGET_FILE:penta_interactive_movie_decode>"
        "-DTEST_ROOT=${CMAKE_BINARY_DIR}/test-examples"
        -P "${CMAKE_SOURCE_DIR}/tests/interactive_movie_smoke.cmake")
    set_tests_properties(interactive_toolbox_movie PROPERTIES TIMEOUT 180)
    if(WIN32)
      add_executable(penta_mp4_video_tests tests/runtime/mp4_video_tests.cpp)
      target_link_libraries(penta_mp4_video_tests PRIVATE penta_runtime penta_warnings)
      add_test(NAME interactive_toolbox_mp4 COMMAND penta_mp4_video_tests)
      set_tests_properties(interactive_toolbox_mp4 PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)
    endif()
  endif()
endif()
