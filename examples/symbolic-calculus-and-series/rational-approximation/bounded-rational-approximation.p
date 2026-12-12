% Compare an exact decimal, the binary64 observation, and the closest fraction.
symbolic intended=symexact("0.1");
real observed=0.1;
record recovered=ratapprox(observed,10);
assert(recovered.input_kind=="stored_binary64");
assert(recovered.exact_for_input==0);
assert(symzero(recovered.value-intended)=="proved");
assert(symzero(recovered.input_value-exactbinary(observed))=="proved");
assert(symzero(recovered.absolute_error-symexact("1/180143985094819840"))=="proved");
record gear_ratio=ratapprox("3.141592653589793238462643383279",1000);
assert(gear_ratio.denominator==113);
assert(symzero(gear_ratio.value-symexact("355/113"))=="proved");
mathdisplay(recovered.input_value);
mathdisplay(recovered.absolute_error);
mathdisplay(gear_ratio.value);
