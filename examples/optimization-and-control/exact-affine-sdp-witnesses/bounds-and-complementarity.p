% Minimize x with [x,1;1,x] positive semidefinite.
symbolic_matrix blocks=symexactmatrix("[0,1;1,0;1,0;0,1]");
symbolic_matrix Z=symexactmatrix("[1/2,-1/2;-1/2,1/2]");
record optimum=symadvanced("verify_affine_sdp",blocks,1,options(primal=1,dual=Z));
assert(optimum.outcome=="verified_optimum" && optimum.complementary==1);
assert(optimum.primal_feasible==1 && optimum.dual_feasible==1);
assert(optimum.primal_minors_checked==3 && optimum.dual_minors_checked==3);
assert(symzero(optimum.duality_gap)=="proved");
assert(symzero(optimum.upper_bound-1)=="proved" && symzero(optimum.lower_bound-1)=="proved");
mathdisplay(optimum.primal_slack);
mathdisplay(optimum.complementarity_product);

% A positive gap certifies two bounds.
record bracket=symadvanced("verify_affine_sdp",blocks,1,options(primal=2,dual=Z));
assert(bracket.outcome=="verified_bounds" && bracket.complementary==0);
assert(symzero(bracket.duality_gap-1)=="proved");

% The false primal witness has a negative two-by-two principal minor.
record lower=symadvanced("verify_affine_sdp",blocks,1,options(primal=0,dual=Z));
assert(lower.outcome=="verified_dual_bound" && lower.primal_feasible==0);
assert(lower.primal_negative_minor!="{}" && symzero(lower.lower_bound-1)=="proved");
display(lower.primal_negative_minor);

% Positive semidefiniteness alone does not make the dual affine equations hold.
symbolic_matrix wrong=symexactmatrix("[1,0;0,1]");
record upper=symadvanced("verify_affine_sdp",blocks,1,options(primal=1,dual=wrong));
assert(upper.outcome=="verified_primal_bound" && upper.dual_status=="affine_residual_nonzero");
assert(symzero(upper.dual_residual(1)-1)=="proved");
