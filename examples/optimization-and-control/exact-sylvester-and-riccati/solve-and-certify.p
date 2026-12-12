% Exact rectangular Sylvester equation A*X + X*B = C.
symbolic_matrix A=symexactmatrix("[1,2;0,3]");
symbolic_matrix B=symexactmatrix("[-2,1,0;0,0,2;0,0,4]");
symbolic_matrix C=symexactmatrix("[7,13,31;4,19,52]");
record unique=symadvanced("sylvester",A,B,C);
assert(unique.solution_kind=="unique" && unique.operator_rank==6 && unique.free_count==0);
assert(symzero(unique.value(2,3)-6)=="proved");
mathdisplay(unique.value);

% Resonance admits an affine family only when the target is compatible.
symbolic_matrix S=symexactmatrix("[1,0;0,2]");
record affine=symadvanced("sylvester",S,-1,symexactmatrix("[0;3]"));
assert(affine.solution_kind=="affine_family" && affine.free_count==1);
assert(symzero(affine.value(2)-3)=="proved");
assert(symzero(affine.directions(1)-1)=="proved" && symzero(affine.directions(2))=="proved");
record impossible=symadvanced("sylvester",S,-1,symexactmatrix("[1;3]"));
assert(impossible.solution_kind=="inconsistent" && impossible.has_value==0);
assert(symzero(impossible.inconsistency_witness(1)-1)=="proved");
assert(symzero(impossible.witness_pairing-1)=="proved");

% Verify a rational CARE candidate with singular Q and positive definite R.
symbolic_matrix dynamics=symexactmatrix("[0,1;-1,-1]");
symbolic_matrix control=symexactmatrix("[0;1]");
symbolic_matrix Q=symexactmatrix("[0,0;0,5/2]");
symbolic_matrix P=symexactmatrix("[1,0;0,1]");
record stable=symadvanced("verify_continuous_riccati",dynamics,control,
    options(weight=Q,control_weight=2,candidate=P));
assert(stable.outcome=="stabilizing_solution" && stable.solution_verified==1);
assert(stable.stability=="hurwitz_certified" && symzero(stable.value(2,2))=="proved");
assert(symzero(2*stable.gain(1,2)-1)=="proved");
assert(symzero(2*stable.closed_loop(2,2)+3)=="proved");
mathdisplay(stable.lyapunov);

% Algebraic solution, stabilizing solution, and failed residual are distinct.
record unstable=symadvanced("verify_continuous_riccati",0,1,
    options(weight=4,control_weight=1,candidate=-2));
assert(unstable.outcome=="nonstabilizing_solution" && unstable.solution_verified==1);
record invalid=symadvanced("verify_continuous_riccati",0,1,
    options(weight=4,control_weight=1,candidate=1));
assert(invalid.outcome=="residual_nonzero" && invalid.stability=="not_checked");
assert(symzero(invalid.value(1)-3)=="proved");
