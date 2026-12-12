cmake_minimum_required(VERSION 3.24)

foreach(required IN ITEMS RUNNER CHECKER SOURCE_ROOT TEST_ROOT)
  if(NOT DEFINED ${required})
    message(FATAL_ERROR "Supply ${required} for the object-oriented programming checks.")
  endif()
endforeach()

set(example_dir "${SOURCE_ROOT}/examples/core-programming/object-oriented-programming")
file(MAKE_DIRECTORY "${TEST_ROOT}")

function(run_example name)
  set(source "${example_dir}/${name}.p")
  foreach(tool IN ITEMS "${CHECKER}" "${RUNNER}")
    execute_process(COMMAND "${tool}" "${source}"
      WORKING_DIRECTORY "${TEST_ROOT}" TIMEOUT 20
      RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE details)
    if(NOT status STREQUAL "0")
      message(FATAL_ERROR "${tool} rejected ${source} (${status})\n${output}\n${details}")
    endif()
  endforeach()
endfunction()

function(check_rejected name diagnostic source)
  set(file "${TEST_ROOT}/${name}.p")
  file(WRITE "${file}" "display(\"unexpected execution before OOP rejection\");\n${source}\n")
  foreach(tool IN ITEMS "${CHECKER}" "${RUNNER}")
    execute_process(COMMAND "${tool}" "${file}"
      WORKING_DIRECTORY "${TEST_ROOT}" TIMEOUT 20
      RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE details)
    if(NOT status STREQUAL "1" OR NOT details MATCHES "error ${diagnostic}:")
      message(FATAL_ERROR "${tool} did not diagnose ${name} (${status})\n${output}\n${details}")
    endif()
    if(output MATCHES "unexpected execution before OOP rejection")
      message(FATAL_ERROR "${tool} ran statements before ${name} was rejected")
    endif()
  endforeach()
endfunction()

run_example(value-classes)
run_example(polymorphic-models)
run_example(operator-overloading)

check_rejected(missing-override E2850 [=[
class Kernel {
    constructor() {}
    public virtual real evaluate(real x) { return x; }
}
class Square extends Kernel {
    constructor() : super() {}
    public real evaluate(real x) { return x*x; }
}
]=])
check_rejected(no-override-target E2850 [=[
class Kernel {
    constructor() {}
    public override real evaluate(real x) { return x; }
}
]=])
check_rejected(nonvirtual-override E2850 [=[
class Kernel {
    constructor() {}
    public real evaluate(real x) { return x; }
}
class Square extends Kernel {
    constructor() : super() {}
    public override real evaluate(real x) { return x*x; }
}
]=])
check_rejected(final-method-override E2850 [=[
class Kernel {
    constructor() {}
    public virtual final real evaluate(real x) { return x; }
}
class Square extends Kernel {
    constructor() : super() {}
    public override real evaluate(real x) { return x*x; }
}
]=])
check_rejected(final-class-inheritance E2850 [=[
final class Kernel { constructor() {} }
class Square extends Kernel { constructor() : super() {} }
]=])
check_rejected(override-parameter-mismatch E2850 [=[
class Kernel {
    constructor() {}
    public virtual real evaluate(real x) { return x; }
}
class Square extends Kernel {
    constructor() : super() {}
    public override real evaluate(integer x) { return x*x; }
}
]=])
check_rejected(override-return-mismatch E2850 [=[
class Kernel {
    constructor() {}
    public virtual real evaluate(real x) { return x; }
}
class Square extends Kernel {
    constructor() : super() {}
    public override integer evaluate(real x) { return 0; }
}
]=])
check_rejected(incomplete-abstract-class E2850 [=[
abstract class Kernel {
    constructor() {}
    public abstract real evaluate(real x);
}
class Square extends Kernel {
    constructor() : super() {}
}
]=])
check_rejected(construct-abstract-class E2850 [=[
abstract class Kernel {
    constructor() {}
    public abstract real evaluate(real x);
}
Kernel model = Kernel();
]=])
check_rejected(construct-interface E2850 [=[
interface HasValue { real scalar_value(); }
HasValue model = HasValue();
]=])
check_rejected(incomplete-interface E2850 [=[
interface HasValue { real scalar_value(); }
class Kernel implements HasValue { constructor() {} }
]=])
check_rejected(incompatible-interface E2850 [=[
interface HasValue { real scalar_value(real x); }
class Kernel implements HasValue {
    constructor() {}
    public real scalar_value(integer x) { return x; }
}
]=])
check_rejected(interface-method-must-be-public E2850 [=[
interface HasValue { real scalar_value(); }
class Kernel implements HasValue {
    constructor() {}
    private real scalar_value() { return 2.0; }
}
]=])
check_rejected(private-field-access E2850 [=[
class Kernel {
    private real coefficient;
    constructor() : coefficient(2.0) {}
}
Kernel model = Kernel();
display(model.coefficient);
]=])
check_rejected(private-field-through-options E1204 [=[
class Kernel {
    private real coefficient;
    constructor() : coefficient(2.0) {}
}
Kernel model = Kernel();
get_option(model, "coefficient");
]=])
check_rejected(protected-field-assignment E2850 [=[
class Kernel {
    protected real coefficient;
    constructor() : coefficient(2.0) {}
}
Kernel model = Kernel();
model.coefficient = 3.0;
]=])
check_rejected(missing-base-initializer E2850 [=[
class Kernel {
    protected real coefficient;
    constructor(real c) : coefficient(c) {}
}
class Square extends Kernel {
    constructor() {}
}
]=])
check_rejected(missing-own-initializer E2850 [=[
class Kernel {
    public real coefficient;
    constructor() {}
}
]=])
check_rejected(two-base-classes "E[0-9]+" [=[
class Kernel { constructor() {} }
class Shift { constructor() {} }
class Square extends Kernel, Shift { constructor() : super() {} }
]=])
check_rejected(sibling-types-are-nominal "E[0-9]+" [=[
class Kernel { constructor() {} }
class Shift extends Kernel { constructor() : super() {} }
class Square extends Kernel { constructor() : super() {} }
Square model = Shift();
]=])

set(constructor_failure "${TEST_ROOT}/constructor-validation.p")
file(WRITE "${constructor_failure}" [=[
class Kernel {
    private real coefficient;
    constructor(real x) : coefficient(1.0/x) {
        assert(x > 0.0, "positive input required");
    }
}
Kernel model = Kernel(0.0);
display("unexpected execution after constructor failure");
]=])
execute_process(COMMAND "${RUNNER}" "${constructor_failure}"
  WORKING_DIRECTORY "${TEST_ROOT}" TIMEOUT 20
  RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE details)
if(NOT status STREQUAL "1" OR NOT details MATCHES "error R1922:.*positive input required" OR
   output MATCHES "unexpected execution after constructor failure")
  message(FATAL_ERROR "Constructor validation did not stop initialization (${status})\n${output}\n${details}")
endif()

check_rejected(operator-without-overload E2850 [=[
class Value { constructor() {} }
Value sample = Value();
real result = sample + 1.0;
]=])

check_rejected(operator-invalid-operand E2850 [=[
class Value {
    constructor() {}
    public real operator+(real right) { return right; }
}
Value sample = Value();
real result = sample + "wrong type";
]=])

check_rejected(operator-left-operand-required E2850 [=[
class Value {
    constructor() {}
    public real operator+(real right) { return right; }
}
Value sample = Value();
real result = 1.0 + sample;
]=])

check_rejected(operator-invalid-comparison-result E2850 [=[
class Value {
    constructor() {}
    public real operator==(real right) { return right; }
}
]=])

check_rejected(operator-duplicate-alias E2850 [=[
class Value {
    constructor() {}
    public boolean operator!=(real right) { return right != 1.0; }
    public boolean operator~=(real right) { return right ~= 2.0; }
}
]=])

check_rejected(operator-static E2850 [=[
class Value {
    constructor() {}
    public static real operator+(real right) { return right; }
}
]=])

check_rejected(operator-short-circuit E2850 [=[
class Value {
    constructor() {}
    public boolean operator&&(boolean right) { return right; }
}
]=])

set(operator_order "${TEST_ROOT}/operator-evaluation-order.p")
file(WRITE "${operator_order}" [=[
class Sample {
    private real magnitude;
    constructor(real value) : magnitude(value) {}
    public real operator+(real shift) {
        display("enter operator");
        return this.magnitude + shift;
    }
    public real operator+() { return this.magnitude; }
    public boolean operator!() { return this.magnitude == 0.0; }
    public boolean operator!=(real reference) { return this.magnitude != reference; }
    public real operator^ (real exponent) { return this.magnitude^exponent; }
    public real operator.*(real scale) { return this.magnitude*scale; }
    public real operator\(real numerator) { return numerator/this.magnitude; }
}
function Sample receiver() {
    display("evaluate receiver");
    return Sample(3.0);
}
function real operand() {
    display("evaluate right operand");
    return 2.0;
}
assert(receiver() + operand() == 5.0);
Sample a = Sample(3.0);
assert(a ~= 2.0);
assert(!(a ~= 3.0));
assert(+a == 3.0);
assert(!(~a));
assert(~Sample(0.0));
assert(a^2.0 == 9.0);
assert(a.*2.0 == 6.0);
assert(a\12.0 == 4.0);
assert(2.0 + 3.0 * 4.0 == 14.0);
assert(norm2((i*j)*ell-i*(j*ell)) > 0.01);
]=])
execute_process(COMMAND "${RUNNER}" "${operator_order}"
  WORKING_DIRECTORY "${TEST_ROOT}" TIMEOUT 20
  RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE details)
string(REGEX MATCHALL "evaluate receiver|evaluate right operand|enter operator" events "${output}")
if(NOT status STREQUAL "0" OR
   NOT events STREQUAL "evaluate receiver;evaluate right operand;enter operator")
  message(FATAL_ERROR "The operator did not evaluate each operand once, in source order (${status})\n${output}\n${details}")
endif()

set(operator_failure "${TEST_ROOT}/operator-error-stack.p")
file(WRITE "${operator_failure}" [=[
class Limit {
    constructor() {}
    public real operator/(real divisor) {
        assert(divisor > 0.0, "positive divisor required");
        return 1.0 / divisor;
    }
}
Limit sample = Limit();
real result = sample / 0.0;
display("unexpected execution after operator failure");
]=])
execute_process(COMMAND "${RUNNER}" "${operator_failure}"
  WORKING_DIRECTORY "${TEST_ROOT}" TIMEOUT 20
  RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE details)
if(NOT status STREQUAL "1" OR NOT details MATCHES "error R1922:.*Limit[.]operator/.*positive divisor required" OR
   output MATCHES "unexpected execution after operator failure")
  message(FATAL_ERROR "The operator failure did not retain the method and diagnostic (${status})\n${output}\n${details}")
endif()

set(legacy "${TEST_ROOT}/legacy-identifiers.p")
file(WRITE "${legacy}" [=[
integer class = 3;
integer interface = 4;
integer virtual = class + interface;
integer abstract = 5;
integer override = virtual + abstract;
integer operator = override + 1;
]=])
foreach(version IN ITEMS 0.1 0.2)
  execute_process(COMMAND "${CHECKER}" --language-version "${version}" "${legacy}"
    WORKING_DIRECTORY "${TEST_ROOT}" TIMEOUT 20
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE details)
  if(NOT status STREQUAL "0")
    message(FATAL_ERROR "The OOP spellings broke Language ${version} identifiers (${status})\n${output}\n${details}")
  endif()
endforeach()

if(WITH_WORKSHEETS)
  foreach(session IN ITEMS oop-session-regression operator-dispatch-session)
    execute_process(COMMAND "${RUNNER}" "${SOURCE_ROOT}/tests/runtime/fixtures/${session}.pw"
      WORKING_DIRECTORY "${TEST_ROOT}" TIMEOUT 20
      RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE details)
    if(NOT status STREQUAL "0" OR NOT output MATCHES "multi-cell identity and dispatch passed")
      message(FATAL_ERROR "The worksheet ${session} failed (${status})\n${output}\n${details}")
    endif()
  endforeach()
endif()
