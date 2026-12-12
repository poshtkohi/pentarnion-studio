cmake_minimum_required(VERSION 3.24)

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  project(PentarnionOrderedFields LANGUAGES CXX)
  set(_penta_package_default "${CMAKE_BINARY_DIR}/package")
else()
  set(_penta_package_default "${CMAKE_CURRENT_SOURCE_DIR}")
endif()

set(PENTA_NATIVE_EXTENSION_SDK "${CMAKE_CURRENT_LIST_DIR}/../../sdk/native-extensions"
    CACHE PATH "Pentarnion Native Extensions SDK root")
set(PENTA_ORDERED_FIELDS_PACKAGE_DIR "${_penta_package_default}"
    CACHE PATH "Output directory for the ordered fields extension package")
if(NOT EXISTS "${PENTA_NATIVE_EXTENSION_SDK}/include/penta_native_extension.h")
  message(FATAL_ERROR "Set PENTA_NATIVE_EXTENSION_SDK to the SDK directory containing include/penta_native_extension.h.")
endif()

add_library(penta_ordered_fields_extension MODULE ordered_fields.cpp)
target_compile_features(penta_ordered_fields_extension PRIVATE cxx_std_20)
target_include_directories(penta_ordered_fields_extension PRIVATE "${PENTA_NATIVE_EXTENSION_SDK}/include")
target_compile_definitions(penta_ordered_fields_extension PRIVATE PENTA_NATIVE_EXTENSION_BUILD)
set_target_properties(penta_ordered_fields_extension PROPERTIES
  OUTPUT_NAME ordered_fields
  CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN YES
  LIBRARY_OUTPUT_DIRECTORY "$<1:${PENTA_ORDERED_FIELDS_PACKAGE_DIR}>"
  RUNTIME_OUTPUT_DIRECTORY "$<1:${PENTA_ORDERED_FIELDS_PACKAGE_DIR}>")
if(WIN32)
  set_target_properties(penta_ordered_fields_extension PROPERTIES PREFIX "")
endif()

if(NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL PENTA_ORDERED_FIELDS_PACKAGE_DIR)
  foreach(file IN ITEMS CMakeLists.txt ordered_fields.cpp ordered_fields.hpp ordered-fields.p
                        ordered-fields.pnx.json project.pprj README.txt)
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/${file}" "${PENTA_ORDERED_FIELDS_PACKAGE_DIR}/${file}" COPYONLY)
  endforeach()
endif()
