% Advance the P1 approximation on a tetrahedron using residual indicators.
matrix vertices=[0,0,0; 1,0,0; 0,1,0; 0,0,1];
matrix cells=[1,2,3,4];
matrix tags=[1,2,3,71; 1,2,4,71; 1,3,4,71; 2,3,4,71];

native function real forcing(real x, real y, real z) {
    return -6.0;
}
native function real reference_solution(real x, real y, real z) {
    return x*x+y*y+z*z;
}
record result=femsolve3(vertices,cells,@forcing,
    options(order=1,boundary=tags,dirichlet=@reference_solution,exact=@reference_solution,
            adaptive_tolerance=1e-9,max_refinements=4,mark_fraction=.6,max_elements=96));
assert(result.adaptive_status=="refinement_limit" && result.converged==1);
assert(result.refinement_cycles==4 && result.elements>1 && result.has_adaptive_indicator==1);
assert(size(result.cell_indicators,1)==result.elements);
assert(result.adaptive_indicator<result.adaptive_history(1,5));
assert(result.l2_error<.8*result.adaptive_history(1,7));

% Verify the cap returns the last completed level and original tags.
record cap=femsolve3(vertices,cells,@forcing,options(boundary=tags,dirichlet=@reference_solution,
    adaptive_tolerance=1e-9,max_elements=1));
assert(cap.adaptive_status=="element_limit" && cap.elements==1 && cap.boundary_faces(1,4)==71);
display("Initial and final L2 errors: ",result.adaptive_history(1,7)," ",result.l2_error);
display("Initial and final residual indicators: ",result.adaptive_history(1,5)," ",result.adaptive_indicator);
