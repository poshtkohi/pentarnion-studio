syms x real;
% The formal adjoint of xD is -xD - 1.
symbolic_matrix coeffs=[0;x];
record dual_op=sympoly("operator_adjoint",coeffs,x);
assert(dual_op.result_order==1 && dual_op.self_adjoint==0);
assert(symzero(dual_op.value(1)+1)=="proved");
assert(symzero(dual_op.value(2)+x)=="proved");
mathdisplay(dual_op.value);
record double_dual=sympoly("operator_adjoint",dual_op.value,x);
assert(symzero(double_dual.value(1))=="proved" && symzero(double_dual.value(2)-x)=="proved");

% The Legendre differential expression is formally self-adjoint.
symbolic_matrix legendre_eq=[6;-2*x;1-x^2];
record legendre_check=sympoly("operator_adjoint",legendre_eq,x);
assert(legendre_check.result_order==2 && legendre_check.self_adjoint==1);
mathdisplay(legendre_check.value);
