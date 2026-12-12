% Exact literals, stored binary64 values, and explicit working precision.
symbolic third = symexact("1/3");
assert(symzero(third+symexact("1/6")-symexact("1/2"))=="proved");
symbolic large_integer = symexact("2^10000");
assert(symzero((large_integer+1)-large_integer-1)=="proved");
assert(symzero(exactbinary(0.1)-symexact("3602879701896397/36028797018963968"))=="proved");
assert(symzero(exactbinary(0.1)-symexact("0.1"))=="disproved");

% Compute the same radical at three independent working precisions.
mathdisplay(vpa("sqrt(2)",50));
mathdisplay(vpa("sqrt(2)",100));
mathdisplay(vpa("sqrt(2)",200));
mathdisplay(vpa("1.23456789012345678901234567890123456789",60));
mathdisplay(vpa("sqrt(1+1e-60)-1",50));
mathdisplay(vpa("sqrt(1+1e-60)-1",100));

% Exact coefficients and an exact solve are reusable before evaluation.
symbolic_matrix coefficients = symexact([2,1;1,1]);
symbolic_matrix right_side = symexact([1/3;1/6]);
symbolic_matrix exact_solution = symlinsolve(coefficients,right_side);
assert(symzero(exact_solution(1)-symexact("1/6"))=="proved");
assert(symzero(exact_solution(2))=="proved");
mathdisplay(exact_solution);
