syms x n real;
% Use the exact Taylor coefficients of exp(x), reserving the final two.
symbolic_matrix samples=symexactmatrix("[1;1;1/2;1/6;1/24;1/120;1/720;1/5040]");
record fit=sympoly("reconstruct_recurrence",samples,n,options(max_order=2,max_degree=1,holdout=2));
assert(fit.outcome=="candidate_verified_on_samples" && fit.holdout_equations_checked==2);
assert(symzero(fit.value(1)+1)=="proved");
assert(symzero(fit.value(2)-n-1)=="proved");
mathdisplay(fit.value);

% The supplied ODE independently gives the same relation.
symbolic_matrix exponential_operator=symexactmatrix("[-1;1]");
record proved_relation=sympoly("operator_series_recurrence",exponential_operator,[x;n]);
assert(symzero(proved_relation.value(2)-fit.value(2))=="proved");

% Variable coefficients can give constraints before the shifted recurrence begins.
symbolic_matrix variable_operator=[x+x^2;1+x];
record shifted=sympoly("operator_series_recurrence",variable_operator,[x;n]);
assert(shifted.equation_offset==2 && shifted.recurrence_order==3);
assert(symzero(shifted.value(4)-n-3)=="proved");
assert(symzero(shifted.initial_constraints(2,3)-2)=="proved");
mathdisplay(shifted.initial_constraints);

% Changing an unseen coefficient invalidates the proposed extrapolation.
symbolic_matrix corrupted=symexactmatrix("[1;1;1/2;1/6;1/24;1/120;1/720;1/5000]");
record rejected=sympoly("reconstruct_recurrence",corrupted,n,options(holdout=2));
assert(rejected.outcome=="holdout_rejected" && rejected.first_failed_index==6);
