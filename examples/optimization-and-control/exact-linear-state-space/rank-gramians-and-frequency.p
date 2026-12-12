% A stable minimal two-state realization with nonzero feedthrough.
symbolic_matrix A=symexactmatrix("[-1,1;0,-2]");
symbolic_matrix B=symexactmatrix("[0;1]");
symbolic_matrix C=symexactmatrix("[1,0]");
record stable=symadvanced("linear_state_space",A,B,C,options(feedthrough=symexact("1/2"),frequency=1));
assert(stable.minimal==1 && stable.controllability_rank==2 && stable.observability_rank==2);
assert(stable.stability=="hurwitz_certified" && stable.gramian_status=="verified_infinite_horizon");
assert(symzero(12*stable.controllability_gramian(1,2)-1)=="proved");
assert(symzero(6*stable.observability_gramian(1,2)-1)=="proved");
assert(stable.frequency_status=="verified_frequency_response");
assert(symzero(5*stable.frequency_real(1)-3)=="proved");
assert(symzero(10*stable.frequency_imaginary(1)+3)=="proved");
mathdisplay(stable.controllability_gramian);
mathdisplay(stable.observability_gramian);

% A stable nonminimal realization still has singular infinite-horizon Gramians.
record nonminimal=symadvanced("linear_state_space",symexactmatrix("[-1,0;0,-2]"),
    symexactmatrix("[1;0]"),symexactmatrix("[0,1]"),options(frequency="1/2"));
assert(nonminimal.minimal==0 && nonminimal.controllability_rank==1 && nonminimal.observability_rank==1);
assert(nonminimal.gramian_status=="verified_infinite_horizon");
assert(symzero(nonminimal.controllability_gramian(2,2))=="proved");
assert(symzero(nonminimal.frequency_real(1))=="proved");

% A singular resolvent is separate from exact rank and stability verdicts.
record resonant=symadvanced("linear_state_space",symexactmatrix("[0,-1;1,0]"),B,C,options(frequency=1));
assert(resonant.minimal==1 && resonant.stability=="not_hurwitz");
assert(resonant.gramian_status=="requires_hurwitz" && resonant.frequency_status=="resolvent_singular");
display(resonant.frequency_status);
