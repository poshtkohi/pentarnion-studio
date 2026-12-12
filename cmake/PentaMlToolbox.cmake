# The host stays on its normal toolchain. In particular, MinGW never links
# a C++ import library from the MSVC LibTorch distribution.
set(PENTA_ML_PROFILE "OFF" CACHE STRING "ML toolbox for this tree: OFF, CPU or CUDA")
set_property(CACHE PENTA_ML_PROFILE PROPERTY STRINGS OFF CPU CUDA)
set(PENTA_LIBTORCH_ROOT "" CACHE PATH "Extracted pinned LibTorch distribution")
set(PENTA_ML_TORCH_LICENSE "" CACHE FILEPATH "Original licence accompanying the pinned release")
set(PENTA_ML_MSVC_GENERATOR "" CACHE STRING "Override the automatically selected Visual Studio generator")
set(PENTA_ML_MSVC_INSTANCE "" CACHE PATH "Override the automatically selected Visual Studio instance")
set(PENTA_ML_MSVC_CRT_DIR "" CACHE PATH "Override the app-local x64 MSVC redistributable DLL directory")
option(PENTA_ML_STRICT_CUDA "Require actual CUDA execution in CTest" OFF)

if(NOT PENTA_ML_PROFILE MATCHES "^(OFF|CPU|CUDA)$")
  message(FATAL_ERROR "PENTA_ML_PROFILE must be OFF, CPU or CUDA")
endif()
if(PENTA_ML_STRICT_CUDA AND NOT PENTA_ML_PROFILE STREQUAL "CUDA")
  message(FATAL_ERROR "Strict CUDA testing requires the CUDA ML profile")
endif()

# Keep profile changes isolated. Installed profile changes use the release
# inventory and installer recovery protocol rather than mutating a build tree.
set(_ml_dir "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/modules/ml")
set(_ml_selection "${CMAKE_BINARY_DIR}/penta-ml-profile.txt")
if(EXISTS "${_ml_selection}")
  file(READ "${_ml_selection}" _ml_previous)
  string(STRIP "${_ml_previous}" _ml_previous)
  if(NOT _ml_previous STREQUAL PENTA_ML_PROFILE)
    message(FATAL_ERROR "Use a separate build directory for each ML profile (this directory is ${_ml_previous}).")
  endif()
endif()
if(PENTA_ML_PROFILE STREQUAL "OFF")
  if(EXISTS "${_ml_dir}")
    message(FATAL_ERROR "The OFF build tree contains an ML runtime. Use an empty build directory.")
  endif()
else()
  if(PENTA_ML_PROFILE STREQUAL "CPU")
    set(_ml_distribution "2.10.0+cpu")
  else()
    set(_ml_distribution "2.10.0+cu128")
  endif()
  if(NOT IS_ABSOLUTE "${PENTA_LIBTORCH_ROOT}" OR NOT EXISTS "${PENTA_LIBTORCH_ROOT}/build-version")
    message(FATAL_ERROR "Point PENTA_LIBTORCH_ROOT at the extracted pinned LibTorch ${_ml_distribution} SDK.")
  endif()
  file(READ "${PENTA_LIBTORCH_ROOT}/build-version" _ml_version)
  string(STRIP "${_ml_version}" _ml_version)
  if(NOT _ml_version STREQUAL _ml_distribution)
    message(FATAL_ERROR "ML profile ${PENTA_ML_PROFILE} requires ${_ml_distribution}, found ${_ml_version}.")
  endif()
  if(NOT EXISTS "${PENTA_ML_TORCH_LICENSE}")
    message(FATAL_ERROR "Set PENTA_ML_TORCH_LICENSE to the original PyTorch v2.10.0 LICENSE.")
  endif()
  if(WIN32)
    set(_ml_generator "${PENTA_ML_MSVC_GENERATOR}")
    set(_ml_instance "${PENTA_ML_MSVC_INSTANCE}")
    if(NOT _ml_instance)
      set(_ml_vswhere "C:/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe")
      if(EXISTS "${_ml_vswhere}")
        execute_process(COMMAND "${_ml_vswhere}" -latest -prerelease -products *
          -find VC/Auxiliary/Build/vcvars64.bat
          OUTPUT_VARIABLE _ml_vcvars OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE _ml_where)
        if(_ml_where EQUAL 0 AND _ml_vcvars)
          get_filename_component(_ml_instance "${_ml_vcvars}/../../../.." ABSOLUTE)
          # vcvars64.bat sits below VC/Auxiliary/Build.
          if(NOT EXISTS "${_ml_instance}/VC/Tools/MSVC")
            message(FATAL_ERROR "Cannot locate the x64 MSVC toolset from the discovered Visual Studio instance.")
          endif()
        endif()
      endif()
    endif()
    if(NOT _ml_generator)
      if(_ml_instance MATCHES "[/\\\\]18[/\\\\]")
        set(_ml_generator "Visual Studio 18 2026")
      else()
        set(_ml_generator "Visual Studio 17 2022")
      endif()
    endif()
    set(_ml_configure -G "${_ml_generator}" -A x64)
    if(_ml_instance)
      file(TO_CMAKE_PATH "${_ml_instance}" _ml_instance)
      list(APPEND _ml_configure "-DCMAKE_GENERATOR_INSTANCE=${_ml_instance}")
    endif()
    set(_ml_crt "${PENTA_ML_MSVC_CRT_DIR}")
    if(NOT _ml_crt AND _ml_instance)
      file(GLOB _ml_crt_dir LIST_DIRECTORIES true
        "${_ml_instance}/VC/Redist/MSVC/*/x64/Microsoft.VC*.CRT")
      if(_ml_crt_dir)
        list(SORT _ml_crt_dir COMPARE NATURAL ORDER DESCENDING)
        list(GET _ml_crt_dir 0 _ml_crt)
      endif()
    endif()
    if(NOT EXISTS "${_ml_crt}/msvcp140.dll" OR NOT EXISTS "${_ml_crt}/vcruntime140.dll")
      message(FATAL_ERROR "Point PENTA_ML_MSVC_CRT_DIR at the x64 MSVC redistributable CRT DLLs.")
    endif()
    file(GLOB _ml_crt_files CONFIGURE_DEPENDS "${_ml_crt}/msvcp*.dll"
      "${_ml_crt}/vcruntime*.dll" "${_ml_crt}/concrt*.dll")
    set(_ml_library "penta_ml.dll")
    file(GLOB _ml_sdk_runtime CONFIGURE_DEPENDS "${PENTA_LIBTORCH_ROOT}/lib/*.dll")
  elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(_ml_configure -G "${CMAKE_GENERATOR}"
      "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}" -DCMAKE_BUILD_TYPE=Release)
    set(_ml_library "libpenta_ml.so")
    file(GLOB _ml_sdk_runtime CONFIGURE_DEPENDS "${PENTA_LIBTORCH_ROOT}/lib/*.so*")
  else()
    message(FATAL_ERROR "An enabled ML profile supports Windows x64 or Linux x86-64.")
  endif()
  if(NOT _ml_sdk_runtime)
    message(FATAL_ERROR "No shared libraries were found in the pinned LibTorch SDK.")
  endif()

  set(_ml_project "${CMAKE_CURRENT_SOURCE_DIR}/src/ml")
  set(_ml_child "${CMAKE_BINARY_DIR}/ml-provider-${PENTA_ML_PROFILE}")
  set(_ml_provider_install "${_ml_child}/installation")
  set(_ml_stamp "${_ml_dir}/ml-runtime.json")
  file(GLOB _ml_sources CONFIGURE_DEPENDS "${_ml_project}/*.cpp" "${_ml_project}/*.hpp"
    "${_ml_project}/*.inc" "${_ml_project}/CMakeLists.txt")
  add_custom_command(OUTPUT "${_ml_stamp}"
    BYPRODUCTS "${_ml_dir}/${_ml_library}"
    COMMAND "${CMAKE_COMMAND}" -S "${_ml_project}" -B "${_ml_child}"
      ${_ml_configure} "-DCMAKE_PREFIX_PATH=${PENTA_LIBTORCH_ROOT}"
      "-DPENTA_LIBTORCH_ROOT=${PENTA_LIBTORCH_ROOT}"
      "-DPENTA_ML_VARIANT=${PENTA_ML_PROFILE}" "-DPENTA_ML_EXPECTED_TORCH_VERSION=2.10.0"
    COMMAND "${CMAKE_COMMAND}" --build "${_ml_child}" --config Release --target penta_ml --parallel 2
    COMMAND "${CMAKE_COMMAND}" --install "${_ml_child}" --config Release --prefix "${_ml_provider_install}"
    COMMAND "${CMAKE_COMMAND}" "-DML_PROVIDER=${_ml_provider_install}/${_ml_library}"
      "-DML_SDK=${PENTA_LIBTORCH_ROOT}" "-DML_LICENSE=${PENTA_ML_TORCH_LICENSE}"
      "-DML_VARIANT=${PENTA_ML_PROFILE}" "-DML_DESTINATION=${_ml_dir}"
      "-DML_PLATFORM=${CMAKE_SYSTEM_NAME}" "-DML_CRT=${_ml_crt}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/StageMlRuntime.cmake"
    DEPENDS ${_ml_sources} ${_ml_sdk_runtime} ${_ml_crt_files} "${PENTA_LIBTORCH_ROOT}/build-version"
      "${PENTA_ML_TORCH_LICENSE}" "${CMAKE_CURRENT_SOURCE_DIR}/src/modules/ml_api.h"
      "${CMAKE_CURRENT_SOURCE_DIR}/cmake/StageMlRuntime.cmake" VERBATIM)
  add_custom_target(penta_ml_toolbox ALL DEPENDS "${_ml_stamp}")
  add_dependencies(penta-run penta_ml_toolbox)
  if(TARGET pentarnion-studio)
    add_dependencies(pentarnion-studio penta_ml_toolbox)
  endif()
  install(DIRECTORY "${_ml_dir}/" DESTINATION bin/modules/ml
    COMPONENT ml_toolbox)
endif()
file(WRITE "${_ml_selection}" "${PENTA_ML_PROFILE}\n")

if(PENTA_BUILD_TESTS)
  add_executable(penta_ml_tensor_language_tests tests/runtime/ml_tensor_language_tests.cpp)
  target_link_libraries(penta_ml_tensor_language_tests PRIVATE penta_runtime penta_warnings)
  add_dependencies(penta_tests penta_ml_tensor_language_tests)
  if(TARGET penta_ml_toolbox)
    add_dependencies(penta_ml_tensor_language_tests penta_ml_toolbox)
    add_test(NAME ml_tensor_cpu COMMAND penta_ml_tensor_language_tests cpu "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/modules")
    if(PENTA_ML_STRICT_CUDA)
      add_test(NAME ml_tensor_cuda_strict
        COMMAND penta_ml_tensor_language_tests cuda "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/modules")
    elseif(PENTA_ML_PROFILE STREQUAL "CUDA")
      add_test(NAME ml_tensor_cuda_optional
        COMMAND penta_ml_tensor_language_tests cuda-optional "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/modules")
      set_tests_properties(ml_tensor_cuda_optional PROPERTIES SKIP_RETURN_CODE 77)
    else()
      # Demonstrate that a CPU-only release never silently runs a CUDA request.
      add_test(NAME ml_tensor_cuda_optional
        COMMAND penta_ml_tensor_language_tests cuda-optional "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/modules")
      set_tests_properties(ml_tensor_cuda_optional PROPERTIES SKIP_RETURN_CODE 77)
    endif()
  else()
    add_test(NAME ml_tensor_core_only COMMAND penta_ml_tensor_language_tests core "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/modules")
  endif()
endif()

