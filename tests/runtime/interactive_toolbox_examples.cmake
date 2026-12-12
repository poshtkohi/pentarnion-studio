cmake_minimum_required(VERSION 3.24)
file(MAKE_DIRECTORY "${TEST_ROOT}")
set(example_root "${SOURCE_ROOT}/examples/visualization/interactive-controls-animation")

function(run_example path)
  execute_process(COMMAND "${RUNNER}" --headless-figures "${path}"
                  WORKING_DIRECTORY "${TEST_ROOT}" TIMEOUT 60
                  RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE diagnostics)
  if(NOT status STREQUAL "0")
    message(FATAL_ERROR "Example ${path} failed (${status})\n${output}\n${diagnostics}")
  endif()
endfunction()

foreach(stem IN ITEMS octonion-controls wave-movie)
  file(READ "${example_root}/${stem}.p" script)
  file(READ "${example_root}/${stem}.pw" worksheet)
  string(JSON group GET "${worksheet}" cells 1 source)
  string(REPLACE "\r\n" "\n" script "${script}")
  if(NOT group STREQUAL script)
    message(FATAL_ERROR "${stem} has different source in its script and worksheet")
  endif()
  foreach(extension IN ITEMS p pw)
    file(COPY_FILE "${example_root}/${stem}.${extension}" "${TEST_ROOT}/${stem}.${extension}" ONLY_IF_DIFFERENT)
    run_example("${TEST_ROOT}/${stem}.${extension}")
  endforeach()
endforeach()

file(WRITE "${TEST_ROOT}/restore-controls.pw" [=[
{
  "format":"PentarnionStudioWorksheet",
  "version":1,
  "id":"restored-toolbox-example",
  "language":"0.2",
  "settings":{"algebra":"A_gamma_v1","gamma":1},
  "cells":[
    {"id":"setup","kind":"code","source":"figure(41);\ninteger samples=101;\nrecord panel=uipanel(\"test\",41,options(persist=true));\nuislider(panel,\"samples\",samples,options(min=21,max=201,step=2,update=\"run\"));\nuishow(panel);\nassert(samples==41);\nuirun(panel);\nassert(samples==81);\n"}
  ],
  "interactive_controls":{"version":1,"panels":[
    {"key":"test","cell":"setup","figure":41,"inline":true,"controls":[
      {"key":"samples","label":"Previous label","binding":"samples","kind":0,"update":2,"run":false,
       "min":["integer","21"],"max":["integer","201"],"step":["integer","2"],
       "value":["integer","41"],"draft":["integer","81"]}
    ]}
  ]}
}
]=])
run_example("${TEST_ROOT}/restore-controls.pw")

file(READ "${example_root}/wave-movie.p" source)
string(REPLACE "boolean save_files=false;" "boolean save_files=true;" source "${source}")
string(REPLACE "format=\"avi\",width=960,height=540,fps=fps"
               "format=\"avi\",width=961,height=540,fps=fps,overwrite=true"
               source "${source}")
string(REPLACE "format=\"png\",width=960,height=540,fps=fps"
               "format=\"png\",width=960,height=540,fps=fps,overwrite=true"
               source "${source}")
string(REPLACE "format=\"mp4\",width=960,height=540,fps=fps"
               "format=\"mp4\",width=960,height=540,fps=fps,overwrite=true"
               source "${source}")
set(export "${TEST_ROOT}/export-wave.p")
file(WRITE "${export}" "${source}")
run_example("${export}")

set(avi "${TEST_ROOT}/wave-demo.avi")
file(READ "${avi}" header HEX LIMIT 224)
string(SUBSTRING "${header}" 0 8 riff)
string(SUBSTRING "${header}" 16 8 type)
string(SUBSTRING "${header}" 96 8 count)
string(SUBSTRING "${header}" 128 16 geometry)
if(NOT riff STREQUAL "52494646" OR NOT type STREQUAL "41564920" OR
   NOT count STREQUAL "18000000" OR NOT geometry STREQUAL "c10300001c020000")
  message(FATAL_ERROR "AVI headers do not describe 24 frames at 961 x 540")
endif()
file(SIZE "${avi}" bytes)
math(EXPR index_offset "${bytes} - (24 * 16 + 8)")
file(READ "${avi}" index OFFSET "${index_offset}" LIMIT 24 HEX)
if(NOT index MATCHES "^6964783180010000303064621000000004000000")
  message(FATAL_ERROR "AVI idx1 index is incomplete")
endif()
string(SUBSTRING "${index}" 40 8 frame_bytes)
# 961 * 3 bytes rounded up to a four-byte boundary, times 540 scanlines.
if(NOT frame_bytes STREQUAL "70c31700")
  message(FATAL_ERROR "AVI frame data does not include the required odd-width row padding")
endif()
file(GLOB frames "${TEST_ROOT}/wave-demo-frames/*.png")
list(LENGTH frames count)
if(NOT count EQUAL 24)
  message(FATAL_ERROR "Expected 24 exported PNG frames, found ${count}")
endif()
list(SORT frames)
list(GET frames 0 first)
list(GET frames -1 last)
file(READ "${first}" png HEX LIMIT 24)
if(NOT png MATCHES "^89504e470d0a1a0a0000000d49484452000003c00000021c")
  message(FATAL_ERROR "PNG IHDR does not describe a 960 x 540 frame")
endif()
file(SHA256 "${first}" first_hash)
file(SHA256 "${last}" last_hash)
if(first_hash STREQUAL last_hash)
  message(FATAL_ERROR "Movie did not retain different figure states")
endif()
