% In this nonnormal linear field, a suitable positive definite metric
% proves local stability even when the Euclidean symmetric part is indefinite.
syms x y real;
symbolic_matrix field=[-x+4*y;-2*y];
symbolic_matrix lower=symexact([-1;-1]);
symbolic_matrix upper=symexact([1;1]);
symbolic_matrix metric=symexact([1/2,2/3;2/3,19/12]);
record certificate=sympoly("certify_equilibrium",field,[x;y],options(
    lower=lower,upper=upper,lyapunov_p=metric,bits=192));
assert(certificate.evidence=="interval_certified");
mathdisplay(certificate);

% The permutation swaps the two axes and the positive clock factor is 3.
record equivalent=sympoly("search_flow_equivalence",[x;2*y;6*x;3*y],[x;y]);
assert(equivalent.has_value==1 && equivalent.evidence=="exact_identity_checked");
assert(symzero(equivalent.value(1,2)-1)=="proved");
assert(symzero(equivalent.value(2,1)-1)=="proved");
mathdisplay(equivalent);
