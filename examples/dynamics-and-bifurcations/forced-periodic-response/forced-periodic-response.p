% One forcing period starts at absolute time 1/4, where the exact sine response is 1.
ode seasonal_response(t, real y) {
    y'=-y+sin(6.283185307179586*t)+6.283185307179586*cos(6.283185307179586*t);
}
record driven=bvpsolve(seasonal_response,0,options(method="collocation",
    knots=[.25,.5,.75,1,1.25],left=-1,right=1,target=0,
    defect_tolerance=0.002,tolerance=1e-10));
assert(driven.converged==1 && driven.defect_checked==1 && driven.refinements>0);
assert(abs(driven.t(1)-.25)<1e-12 && abs(driven.t(end)-1.25)<1e-12);
assert(driven.boundary_residual<1e-10 && driven.defect_residual<=.002);
assert(abs(driven.states(1)-driven.states(end))<1e-10);
assert(abs(driven.states(1)-1)<.001);
matrix known=sin(6.283185307179586*driven.t);
assert(norm(driven.states-known)<.003);
display("Phase-anchored periodic response, sampled defect: ",driven.defect_residual);