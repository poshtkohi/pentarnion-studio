% A coupled strictly convex QP with duplicate active bounds.
symbolic_matrix Q=symexactmatrix("[2,1;1,2]");
symbolic_matrix c=symexactmatrix("[-4;-4]");
symbolic_matrix G=symexactmatrix("[1,0;2,0;0,1]");
symbolic_matrix h=symexactmatrix("[1;2;2]");
record solved=symadvanced("strict_convex_qp",Q,c,options(inequalities=G,bounds=h));
assert(solved.outcome=="unique_optimum" && solved.kkt_verified==1);
assert(solved.working_set=="[1]" && solved.tight_indices=="[1,2]");
assert(symzero(solved.value(1)-1)=="proved" && symzero(2*solved.value(2)-3)=="proved");
assert(symzero(4*solved.objective+21)=="proved" && symzero(2*solved.multipliers(1)-1)=="proved");
assert(symzero(solved.stationarity_residual(1))=="proved" && symzero(solved.stationarity_residual(2))=="proved");
mathdisplay(solved.value);
mathdisplay(solved.objective);

% An imposed work cap stops before the active boundary is reached.
record limited=symadvanced("strict_convex_qp",Q,c,options(inequalities=G,bounds=h,max_candidates=1));
assert(limited.outcome=="candidate_limit" && limited.search_complete==0 && limited.has_value==0);

% A search without a certificate reports only its own outcome.
record exhausted=symadvanced("strict_convex_qp",2,-6,
    options(inequalities=symexactmatrix("[1;-1]"),bounds=symexactmatrix("[0;-1]")));
assert(exhausted.outcome=="no_kkt_witness" && exhausted.search_complete==1 && exhausted.has_value==0);

% The unconstrained exact SPD problem uses the same checked solve.
record unconstrained=symadvanced("strict_convex_qp",2,-6);
assert(unconstrained.kkt_verified==1 && symzero(unconstrained.value(1)-3)=="proved");
