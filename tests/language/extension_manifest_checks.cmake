if(NOT DEFINED CHECKER OR NOT DEFINED WORK)
  message(FATAL_ERROR "CHECKER and WORK are required for extension manifest checks")
endif()

file(MAKE_DIRECTORY "${WORK}/source" "${WORK}/source/package")
set(source "${WORK}/source")
set(valid [=[{
  "format":"PentarnionNativeExtension",
  "version":1,
  "id":"org.pentarnion.manifest_test",
  "release":"1.0.0",
  "library":{"windows":"fixture.dll","linux":"libfixture.so"},
  "algebra":"A_gamma_v1",
  "gamma":{"minimum":0,"maximum":1},
  "functions":[{"name":"measure","parameters":[{"name":"data","type":"matrix","shape":[2,2]}],
      "returns":[{"name":"ordered","type":"pentarnion"},{"name":"error","type":"real"}]}]
}]=])
file(WRITE "${source}/package/test.pnx.json" "${valid}")

function(check name expected code)
  set(path "${source}/${name}.p")
  file(WRITE "${path}" "${code}\n")
  execute_process(COMMAND "${CHECKER}" "${path}" WORKING_DIRECTORY "${source}"
                  RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(expected STREQUAL "success")
    if(NOT status EQUAL 0)
      message(FATAL_ERROR "${name} should be accepted without loading a library: ${out}${err}")
    endif()
  elseif(status EQUAL 0 OR NOT "${out}${err}" MATCHES "${expected}")
    message(FATAL_ERROR "${name} should fail with ${expected}: ${out}${err}")
  endif()
endfunction()

set(valid_call [=[import extension "./package/test.pnx.json" as ext;
matrix<2,2> data = [1,2;3,4];
function real score(matrix<2,2> values) { record part = ext.measure(values); return part.error; }
real result = score(data);
record output = ext.measure(data=data);
pentarnion first = output.ordered;
record meta = ext.info();
assert(meta.export_count == 1);
assert(meta.roles.measure == "");]=])
check(good success "${valid_call}")

check(wrong_shape "E2530" [=[import extension "./package/test.pnx.json" as ext;
matrix<2,1> data = [1;2];
record bad = ext.measure(data);]=])
check(missing_field "E1204" [=[import extension "./package/test.pnx.json" as ext;
matrix data = [1,2;3,4];
record result = ext.measure(data);
real wrong = result.undeclared;]=])
check(cannot_replace "E2860" [=[import extension "./package/test.pnx.json" as ext;
ext = options(fake=1);]=])
check(duplicate_import "already imported" [=[import extension "./package/test.pnx.json" as ext;
import extension "package/test.pnx.json" as other;]=])

file(WRITE "${WORK}/outside.pnx.json" "${valid}")
check(traversal "inside the importing source directory" [=[import extension "../outside.pnx.json" as ext;]=])
string(REPLACE "\"fixture.dll\"" "\"../fixture.dll\"" escaping "${valid}")
file(WRITE "${source}/escape.pnx.json" "${escaping}")
check(library_traversal "plain platform-specific filename" [=[import extension "escape.pnx.json" as ext;]=])

string(REPLACE "\"version\":1," "\"version\":1,\"version\":1," duplicate "${valid}")
file(WRITE "${source}/duplicate.pnx.json" "${duplicate}")
check(duplicate_key "Duplicate extension manifest field" [=[import extension "duplicate.pnx.json" as ext;]=])
string(REPLACE "\"maximum\":1" "\"maximum\":0.5" narrow_gamma "${valid}")
file(WRITE "${source}/restricted.pnx.json" "${narrow_gamma}")
check(gamma "does not support the current algebra and gamma" [=[use_algebra("A_gamma",gamma=0.9);
import extension "restricted.pnx.json" as ext;]=])

string(REPEAT " " 65537 over_limit)
file(WRITE "${source}/large.pnx.json" "${over_limit}")
check(large "between 1 and 65536 bytes" [=[import extension "large.pnx.json" as ext;]=])

string(REPLACE "\"name\":\"measure\"," "\"name\":\"measure\",\"role\":\"ode_jacobian\"," bad_role "${valid}")
file(WRITE "${source}/bad-role.pnx.json" "${bad_role}")
check(bad_role "ODE role needs an explicit state input and one output" [=[import extension "bad-role.pnx.json" as ext;]=])
