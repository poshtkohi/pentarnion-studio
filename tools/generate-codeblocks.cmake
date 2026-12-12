cmake_minimum_required(VERSION 3.24)

get_filename_component(repository "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
if(NOT DEFINED PENTA_CODEBLOCKS_OUTPUT)
  set(PENTA_CODEBLOCKS_OUTPUT "${repository}")
endif()

set(units)
foreach(area IN ITEMS src apps tests)
  file(GLOB_RECURSE area_units LIST_DIRECTORIES false RELATIVE "${repository}"
    "${repository}/${area}/*.cpp" "${repository}/${area}/*.hpp"
    "${repository}/${area}/*.inc" "${repository}/${area}/*.h")
  list(APPEND units ${area_units})
endforeach()
list(SORT units)

function(escape_attribute out value)
  string(REPLACE "&" "&amp;" value "${value}")
  string(REPLACE "<" "&lt;" value "${value}")
  string(REPLACE ">" "&gt;" value "${value}")
  string(REPLACE "\"" "&quot;" value "${value}")
  set("${out}" "${value}" PARENT_SCOPE)
endfunction()

file(MAKE_DIRECTORY "${PENTA_CODEBLOCKS_OUTPUT}")
foreach(platform IN ITEMS Windows Linux)
  string(TOLOWER "${platform}" platform_key)
  string(CONCAT document
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
    "<!DOCTYPE CodeBlocks_project_file>\n"
    "<CodeBlocks_project_file>\n"
    "  <FileVersion major=\"1\" minor=\"6\" />\n"
    "  <Project>\n"
    "    <Option title=\"Pentarnion Studio - ${platform}\" />\n"
    "    <Option makefile=\"CMakeLists.txt\" />\n"
    "    <Option makefile_is_custom=\"1\" />\n"
    "    <Option compiler=\"gcc\" />\n"
    "    <Build>\n")
  foreach(configuration IN ITEMS Release Debug)
    string(TOLOWER "${configuration}" config_key)
    set(build "build/${platform_key}-${config_key}")
    set(executable "${build}/bin/pentarnion-studio")
    if(platform STREQUAL "Windows")
      string(APPEND executable ".exe")
      set(base "powershell.exe -NoProfile -ExecutionPolicy Bypass -File \"$(PROJECT_DIR)tools/build.ps1\" -Configuration ${configuration} -Action")
      set(always_rebuild "cmd /c exit 1")
    else()
      set(base "sh \"$(PROJECT_DIR)tools/build.sh\" ${configuration}")
      set(always_rebuild "/bin/false")
    endif()
    string(APPEND document
      "      <Target title=\"${configuration}\">\n"
      "        <Option output=\"${executable}\" prefix_auto=\"0\" extension_auto=\"0\" />\n"
      "        <Option working_dir=\"${build}/bin\" />\n"
      "        <Option object_output=\"${build}\" />\n"
      "        <Option type=\"0\" />\n"
      "        <Option compiler=\"gcc\" />\n"
      "        <MakeCommands>\n")
    foreach(command IN ITEMS Build CompileFile Clean DistClean SilentBuild)
      if(command STREQUAL "Clean" OR command STREQUAL "DistClean")
        set(action Clean)
      else()
        set(action Build)
      endif()
      escape_attribute(encoded "${base} ${action}")
      string(APPEND document "          <${command} command=\"${encoded}\" />\n")
    endforeach()
    string(APPEND document
      "          <AskRebuildNeeded command=\"${always_rebuild}\" />\n"
      "        </MakeCommands>\n"
      "      </Target>\n")
  endforeach()
  string(APPEND document
    "    </Build>\n"
    "    <Compiler>\n"
    "      <Add option=\"-std=c++20\" />\n"
    "      <Add directory=\"src\" />\n"
    "      <Add directory=\"src/ide\" />\n")
  if(platform STREQUAL "Windows")
    foreach(suffix IN ITEMS "" "/QtCore" "/QtGui" "/QtWidgets")
      string(APPEND document "      <Add directory=\"third-party/windows-deps/ucrt64/include/qt6${suffix}\" />\n")
    endforeach()
  endif()
  string(APPEND document "    </Compiler>\n")
  foreach(unit IN LISTS units)
    escape_attribute(encoded "${unit}")
    string(APPEND document
      "    <Unit filename=\"${encoded}\">\n"
      "      <Option compile=\"0\" link=\"0\" />\n"
      "    </Unit>\n")
  endforeach()
  string(APPEND document "    <Extensions />\n  </Project>\n</CodeBlocks_project_file>\n")
  file(WRITE "${PENTA_CODEBLOCKS_OUTPUT}/Pentarnion-${platform}.cbp" "${document}")
endforeach()
list(LENGTH units unit_count)
message(STATUS "Generated two Code::Blocks projects with ${unit_count} navigation units each.")
