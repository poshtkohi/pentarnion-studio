if(PENTA_BUILD_TESTS)
  add_executable(penta_ml_training_language_tests tests/runtime/ml_training_language_tests.cpp)
  target_link_libraries(penta_ml_training_language_tests PRIVATE penta_runtime penta_warnings)
  add_dependencies(penta_tests penta_ml_training_language_tests)
  if(TARGET penta_ml_toolbox)
    add_dependencies(penta_ml_training_language_tests penta_ml_toolbox)
    add_test(NAME ml_training_cpu COMMAND penta_ml_training_language_tests cpu
      "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/modules")
    if(PENTA_ML_STRICT_CUDA)
      add_test(NAME ml_training_cuda_strict COMMAND penta_ml_training_language_tests cuda
        "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/modules")
    else()
      add_test(NAME ml_training_cuda_optional COMMAND penta_ml_training_language_tests cuda-optional
        "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/modules")
      set_tests_properties(ml_training_cuda_optional PROPERTIES SKIP_RETURN_CODE 77)
    endif()
    set(_ml_training_examples "${CMAKE_CURRENT_BINARY_DIR}/ml-training-examples")
    file(MAKE_DIRECTORY "${_ml_training_examples}")
    foreach(_example affine-regression nonlinear-custom-loss)
      configure_file("${CMAKE_CURRENT_SOURCE_DIR}/examples/machine-learning/ml-training/${_example}.p"
        "${_ml_training_examples}/${_example}.p" COPYONLY)
      add_test(NAME ml_training_example_${_example} COMMAND penta-run "${_ml_training_examples}/${_example}.p")
    endforeach()
  else()
    add_test(NAME ml_training_core_only COMMAND penta_ml_training_language_tests core
      "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/modules")
  endif()
endif()
