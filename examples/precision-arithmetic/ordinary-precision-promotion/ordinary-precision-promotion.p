% Operators retain the precision of an explicitly created point.
integer exact_integer=9007199254740993;
symbolic anchor=vpa("9007199254740992",70);
symbolic sum_value=anchor+exact_integer;
symbolic low_bit=sum_value-2*anchor;
record held=ratapprox(low_bit,1);
assert(held.input_kind=="stored_mpfr" && evalf(low_bit)==1);

% A stored real contributes its actual binary64 bits.
real stored_real=0.1;
symbolic binary_gap=(anchor+stored_real)-(anchor+symexact("0.1"));
assert(evalf(binary_gap)>0);

% Working precision affects ordinary operations. Explicit vpa sets its own.
symbolic coarse=vpa("2^60",5);
symbolic advanced=coarse+1;
symbolic rounded_away=advanced-coarse;
assert(evalf(rounded_away)==0);
symbolic exact_route=vpa((coarse+1)-coarse,70);
assert(evalf(exact_route)==1);

% The more precise operand selects the policy. A conflicting tie is symmetric.
symbolic lower=vpa("1/3",5,"down");
symbolic upper=vpa("1/3",5,"up");
symbolic forward=lower+upper;
symbolic reversed=upper+lower;
symbolic expected_tie=vpa(lower+upper,5,"nearest_even");
assert(symtext(forward)==symtext(reversed) && symtext(forward)==symtext(expected_tie));
symbolic fine=vpa("1/11",70,"up");
symbolic mixed=fine+lower;
symbolic expected_high=vpa(fine+lower,70,"up");
assert(symtext(mixed)==symtext(expected_high));

% Mix a point matrix with a stored ordinary matrix and preserve indexed points.
symbolic_matrix pmat=vpa(symexactmatrix("[2^60,3;4,5]"),70);
matrix swap_cols=[0,1;1,0];
symbolic_matrix swapped=pmat*swap_cols;
symbolic recovered=swapped(1,2)+1;
symbolic increment=recovered-pmat(1,1);
record indexed=ratapprox(increment,1);
assert(indexed.input_kind=="stored_mpfr" && evalf(increment)==1);
assert(evalf(swapped(2,1))==5);

% The unresolved expression stays symbolic and can still be bound later.
syms x real;
symbolic unfixed=anchor+x-anchor;
assert(evalf(unfixed,options(x=7))==7);

mathdisplay(low_bit);
mathdisplay(binary_gap);
mathdisplay(increment);
