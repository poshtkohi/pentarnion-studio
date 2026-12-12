# This selection is independent of PENTA_ML_PROFILE and of the desktop target.
option(PENTA_BUILD_LEAN "Stage the optional bundled Lean 4 proof checker" OFF)
set(PENTA_LEAN_ARCHIVE "" CACHE FILEPATH "Use a local copy of the pinned official Lean archive")
set(PENTA_LEAN_TOOLCHAIN_ROOT "" CACHE PATH "Use an extracted official pinned Lean toolchain")
set(PENTA_LEAN_MATHLIB_ROOT "" CACHE PATH "Use a pinned Mathlib Git checkout with compiled imports")
set(PENTA_LEAN_DOWNLOAD_CACHE "" CACHE PATH "Override the Lean and Mathlib build-cache directory")

set(_lean_bundle "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/tools/lean")
set(_lean_selection "${CMAKE_BINARY_DIR}/penta-lean-profile.txt")
set(_lean_current OFF)
if(PENTA_BUILD_LEAN)
  set(_lean_current ON)
endif()
if(EXISTS "${_lean_selection}")
  file(READ "${_lean_selection}" _lean_previous)
  string(STRIP "${_lean_previous}" _lean_previous)
  # Adding the optional toolbox to an existing OFF build touches only its
  # previously unused private directory. An ON tree keeps its own profile so
  # deselection cannot leave stale tools in a nominally core-only build.
  if(NOT _lean_previous STREQUAL _lean_current AND
     NOT (_lean_previous STREQUAL "OFF" AND _lean_current STREQUAL "ON" AND
          NOT EXISTS "${_lean_bundle}/penta-lean.json"))
    message(FATAL_ERROR "Use a separate Lean build directory; this directory is already ${_lean_previous}.")
  endif()
endif()
if(NOT PENTA_BUILD_LEAN)
  if(EXISTS "${_lean_bundle}/penta-lean.json")
    message(FATAL_ERROR "The OFF build tree contains a Lean bundle. Use an empty build directory.")
  endif()
else()
  if(NOT CMAKE_SYSTEM_NAME MATCHES "^(Windows|Linux)$" OR
      NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64|x64)$" OR CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "The pinned Lean bundle supports native Windows and Linux x86-64 builds.")
  endif()
  if(PENTA_LEAN_ARCHIVE AND PENTA_LEAN_TOOLCHAIN_ROOT)
    message(FATAL_ERROR "Choose either PENTA_LEAN_ARCHIVE or PENTA_LEAN_TOOLCHAIN_ROOT.")
  endif()
  find_package(Git REQUIRED)
  set(_lean_cache "${PENTA_LEAN_DOWNLOAD_CACHE}")
  if(NOT _lean_cache)
    set(_lean_cache "${CMAKE_BINARY_DIR}/lean-inputs")
  endif()
  set(_lean_lock "${PROJECT_SOURCE_DIR}/third-party/lean.lock.json")
  set(_lean_support "${PROJECT_SOURCE_DIR}/tools/lean-support/PentarnionProof.lean")
  set(_lean_smoke "${PROJECT_SOURCE_DIR}/tools/lean-support/BundleSmoke.lean")
  set(_lean_stage "${CMAKE_CURRENT_LIST_DIR}/StageLeanToolbox.cmake")
  set(_lean_verify "${CMAKE_CURRENT_LIST_DIR}/VerifyLeanToolbox.cmake")
  set(_lean_manifest "${_lean_bundle}/penta-lean.json")
  set(_lean_stage_deps "${_lean_lock}" "${_lean_support}" "${_lean_smoke}" "${_lean_stage}" "${_lean_verify}")
  if(PENTA_LEAN_ARCHIVE)
    list(APPEND _lean_stage_deps "${PENTA_LEAN_ARCHIVE}")
  endif()
  if(PENTA_LEAN_TOOLCHAIN_ROOT)
    if(WIN32)
      list(APPEND _lean_stage_deps "${PENTA_LEAN_TOOLCHAIN_ROOT}/bin/lean.exe")
    else()
      list(APPEND _lean_stage_deps "${PENTA_LEAN_TOOLCHAIN_ROOT}/bin/lean")
    endif()
  endif()
  if(PENTA_LEAN_MATHLIB_ROOT)
    list(APPEND _lean_stage_deps "${PENTA_LEAN_MATHLIB_ROOT}/lake-manifest.json")
  endif()

  add_custom_command(OUTPUT "${_lean_manifest}"
    COMMAND "${CMAKE_COMMAND}"
      "-DLEAN_LOCK=${_lean_lock}" "-DLEAN_PLATFORM=${CMAKE_SYSTEM_NAME}"
      "-DLEAN_BUNDLE=${_lean_bundle}" "-DLEAN_WORK=${_lean_cache}"
      "-DLEAN_ARCHIVE=${PENTA_LEAN_ARCHIVE}" "-DLEAN_TOOLCHAIN=${PENTA_LEAN_TOOLCHAIN_ROOT}"
      "-DLEAN_MATHLIB=${PENTA_LEAN_MATHLIB_ROOT}" "-DLEAN_GIT=${GIT_EXECUTABLE}"
      "-DLEAN_SUPPORT=${_lean_support}" "-DLEAN_SMOKE=${_lean_smoke}"
      "-DLEAN_VERIFY=${_lean_verify}" -P "${_lean_stage}"
    DEPENDS ${_lean_stage_deps}
    VERBATIM
    COMMENT "Preparing the relocatable Lean 4 and Mathlib proof-checking toolbox")
  add_custom_target(penta_lean_toolbox ALL
    COMMAND "${CMAKE_COMMAND}" "-DLEAN_BUNDLE=${_lean_bundle}"
      "-DLEAN_SMOKE=${_lean_smoke}" -P "${_lean_verify}"
    DEPENDS "${_lean_manifest}" VERBATIM)
  add_dependencies(penta-run penta_lean_toolbox)
  if(TARGET pentarnion-studio)
    add_dependencies(pentarnion-studio penta_lean_toolbox)
  endif()
  install(DIRECTORY "${_lean_bundle}/" DESTINATION bin/tools/lean COMPONENT lean_toolbox)
  if(PENTA_BUILD_TESTS)
    add_test(NAME lean_bundle_offline_smoke COMMAND "${CMAKE_COMMAND}"
      "-DLEAN_BUNDLE=${_lean_bundle}" "-DLEAN_SMOKE=${_lean_smoke}" -P "${_lean_verify}")
    set_tests_properties(lean_bundle_offline_smoke PROPERTIES TIMEOUT 60)
  endif()
endif()
file(WRITE "${_lean_selection}" "${_lean_current}\n")

