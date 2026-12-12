# Linux builds and packages use the same project-local provider for BLAS and LAPACKE.
if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  message(FATAL_ERROR "Studio's Linux OpenMP OpenBLAS coordinator requires GNU C++ and libgomp.")
endif()
set(_penta_openblas_root "${PROJECT_SOURCE_DIR}/third-party/linux/openblas-openmp")
set(PENTA_OPENBLAS_INCLUDE_DIR "${_penta_openblas_root}/include")
set(PENTA_LAPACKE_INCLUDE_DIR "${PENTA_OPENBLAS_INCLUDE_DIR}")
set(PENTA_OPENBLAS_LIBRARY "${_penta_openblas_root}/lib/libopenblas.so.0")
set(PENTA_LAPACKE_LIBRARY "${PENTA_OPENBLAS_LIBRARY}")
if(NOT EXISTS "${PENTA_OPENBLAS_LIBRARY}" OR
   NOT EXISTS "${PENTA_OPENBLAS_INCLUDE_DIR}/cblas.h" OR
   NOT EXISTS "${PENTA_LAPACKE_INCLUDE_DIR}/lapacke.h")
  message(FATAL_ERROR "GNU OpenMP OpenBLAS SDK missing. Run bash tools/bootstrap-linux-openblas.sh from the source root.")
endif()

include(CheckCXXSourceRuns)
include(CMakePushCheckState)
cmake_push_check_state(RESET)
set(CMAKE_REQUIRED_INCLUDES "${PENTA_OPENBLAS_INCLUDE_DIR}")
set(CMAKE_REQUIRED_LIBRARIES "${PENTA_OPENBLAS_LIBRARY}")
# Recheck on configure because an SDK can be replaced at the same path.
unset(PENTA_OPENBLAS_OPENMP_LP64 CACHE)
check_cxx_source_runs([=[
  #include <cblas.h>
  #include <lapacke.h>
  #include <cstring>
  static_assert(sizeof(blasint) == 4 && sizeof(lapack_int) == 4);
  int main() {
    if (openblas_get_parallel() != OPENBLAS_OPENMP ||
        std::strstr(openblas_get_config(), "USE64BITINT")) return 1;
    double a = 2., b = 4.;
    lapack_int pivot = 0;
    return LAPACKE_dgesv(LAPACK_COL_MAJOR, 1, 1, &a, 1, &pivot, &b, 1) != 0 ||
           pivot != 1 || b != 2.;
  }
]=] PENTA_OPENBLAS_OPENMP_LP64)
cmake_pop_check_state()
if(NOT PENTA_OPENBLAS_OPENMP_LP64)
  message(FATAL_ERROR "The staged SDK must provide LP64 GNU OpenMP OpenBLAS with LAPACKE: ${PENTA_OPENBLAS_LIBRARY}")
endif()
get_filename_component(_penta_openblas_libdir "${PENTA_OPENBLAS_LIBRARY}" DIRECTORY)
list(PREPEND CMAKE_BUILD_RPATH "${_penta_openblas_libdir}")
message(STATUS "Studio Linux BLAS/LAPACKE: GNU OpenMP OpenBLAS (LP64) at ${PENTA_OPENBLAS_LIBRARY}")
