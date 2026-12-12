% A common metric certifies every convex combination of both matrices.
symbolic_matrix vertices=symexactmatrix("[-2,1;0,-2;-1,0;1,-1]");
symbolic_matrix metric=symexactmatrix("[1,0;0,1]");
record proof=symadvanced("common_linear_lyapunov",vertices,options(metric=metric,rate="1/4"));
assert(proof.outcome=="common_certificate_verified" && proof.verified_vertices==2);
assert(proof.coverage=="convex_hull_of_supplied_vertices");
assert(symzero(proof.value(1,1)-1)=="proved");
record automatic=symadvanced("common_linear_lyapunov",vertices);
assert(automatic.outcome=="common_certificate_verified");
record too_fast=symadvanced("common_linear_lyapunov",vertices,options(metric=metric,rate=1));
assert(too_fast.outcome=="witness_rejected" && too_fast.failure_vertex==2);
mathdisplay(proof.value);
